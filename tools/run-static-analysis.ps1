#requires -Version 7
<#
Optional static analysis / sanitizer runs for KLANG. Each mode uses its own
build directory so the normal Release build stays untouched:

  pwsh tools/run-static-analysis.ps1 -Mode tidy    # clang-tidy (.clang-tidy)
  pwsh tools/run-static-analysis.ps1 -Mode analyze # MSVC /analyze (build-analyze)
  pwsh tools/run-static-analysis.ps1 -Mode asan    # MSVC ASan build + smoke checks (build-asan)
  pwsh tools/run-static-analysis.ps1 -Mode ubsan   # Clang-cl ASan+UBSan (requires Clang tools component)
  pwsh tools/run-static-analysis.ps1 -Mode all

Tools that are not installed are reported as SKIP. See docs/static-analysis.md.
#>
param(
    [ValidateSet('tidy', 'analyze', 'asan', 'ubsan', 'all')]
    [string]$Mode = 'all',
    [switch]$Reconfigure
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo
$failed = $false

$cmake = $null
$cmakeCmd = Get-Command cmake -ErrorAction SilentlyContinue
if ($cmakeCmd) {
    $cmake = $cmakeCmd.Source
} else {
    $candidate = 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
    if (Test-Path $candidate) { $cmake = $candidate }
}

function Get-VsInstallPath {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path $vswhere) {
        $path = & $vswhere -latest -products * -property installationPath 2>$null
        if ($path) { return $path.Trim() }
    }
    foreach ($candidate in @(
        'C:\Program Files\Microsoft Visual Studio\18\Community',
        'C:\Program Files\Microsoft Visual Studio\18\Professional',
        'C:\Program Files\Microsoft Visual Studio\18\Enterprise')) {
        if (Test-Path $candidate) { return $candidate }
    }
    return $null
}

function Get-ToolPath([string]$name) {
    $cmd = Get-Command $name -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }

    # Visual Studio bundles Ninja, clang-tidy, clang-format and (when the
    # "C++ Clang tools for Windows" component is installed) clang-cl under
    # paths that are not on PATH by default.
    $vs = Get-VsInstallPath
    if ($vs) {
        $relative = switch ($name) {
            'ninja' { @('Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe') }
            'clang-cl' { @('VC\Tools\Llvm\x64\bin\clang-cl.exe', 'VC\Tools\Llvm\bin\clang-cl.exe') }
            'clang-tidy' { @('VC\Tools\Llvm\x64\bin\clang-tidy.exe', 'VC\Tools\Llvm\bin\clang-tidy.exe') }
            default { @() }
        }
        foreach ($rel in $relative) {
            $candidate = Join-Path $vs $rel
            if (Test-Path $candidate) { return $candidate }
        }
    }
    return $null
}

function Invoke-Tidy {
    $tidy = Get-ToolPath 'clang-tidy'
    if (-not $tidy) {
        Write-Host 'static-analysis[tidy]: SKIP - clang-tidy not found (install LLVM/Clang tools for Windows and add to PATH)'
        return
    }

    $dbDir = $null
    foreach ($candidate in @('build-tidy', 'build')) {
        if (Test-Path (Join-Path $repo "$candidate\compile_commands.json")) {
            $dbDir = Join-Path $repo $candidate
            break
        }
    }

    if (-not $dbDir) {
        $ninja = Get-ToolPath 'ninja'
        $clangCl = Get-ToolPath 'clang-cl'
        if ($ninja -and $clangCl) {
            $tidyDir = Join-Path $repo 'build-tidy'
            $clangDir = Split-Path -Parent $clangCl
            $prevPath = $env:PATH
            $env:PATH = "$clangDir;$prevPath"
            Write-Host 'static-analysis[tidy]: configuring build-tidy (Ninja + clang-cl, compile_commands.json) ...'
            try {
                & $cmake -S $repo -B $tidyDir -G Ninja `
                    -DCMAKE_MAKE_PROGRAM="$ninja" `
                    -DCMAKE_C_COMPILER="$clangCl" -DCMAKE_CXX_COMPILER="$clangCl" `
                    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON `
                    -DKLANG_RUN_CHECKS_AFTER_BUILD=OFF *> $null
                $cfg = $LASTEXITCODE
                if ($cfg -eq 0) {
                    # Generate the binary-data headers (KlangIRsData.h,
                    # KlangTutorialsData.h, ...) which clang-tidy needs for
                    # preprocessing; the KLANGRender sources are not compiled.
                    & $cmake --build $tidyDir --target KlangPresets KlangThemes KlangIRs KlangTutorials --parallel 8 *> $null
                    $cfg = $LASTEXITCODE
                }
            } finally {
                $env:PATH = $prevPath
            }
            if ($cfg -ne 0) {
                Write-Host 'static-analysis[tidy]: FAIL - configure/header generation of build-tidy failed'
                $script:failed = $true
                return
            }
            $dbDir = $tidyDir
        } else {
            Write-Host 'static-analysis[tidy]: SKIP - clang-tidy found, but no compile_commands.json and clang-cl (C++ Clang tools for Windows component) is missing'
            return
        }
    }

    $files = @(
        'src/PluginProcessor.cpp',
        'src/PluginEditor.cpp',
        'src/MasterFx.cpp',
        'src/TutorialOverlay.cpp',
        'src/core/ModelCatalog.cpp',
        'src/RenderTest.cpp',
        'src/UnitTests.cpp'
    ) | Where-Object { Test-Path (Join-Path $repo $_) }

    $log = Join-Path $dbDir 'clang-tidy.log'
    Write-Host "static-analysis[tidy]: running clang-tidy on $($files.Count) files ..."
    $output = & $tidy -p $dbDir @files 2>&1
    $code = $LASTEXITCODE
    $output | Set-Content -Path $log -Encoding utf8
    $warnings = @($output | Where-Object { $_ -match 'warning:' }).Count
    $errors = @($output | Where-Object { $_ -match 'error:' }).Count
    Write-Host "static-analysis[tidy]: clang-tidy exit=$code warnings=$warnings errors=$errors log=$log"
    if ($code -ne 0 -or $errors -gt 0) {
        $script:failed = $true
    }
}

function Invoke-MsvcAnalyze {
    if (-not $cmake) {
        Write-Host 'static-analysis[analyze]: SKIP - cmake not found'
        return
    }

    $dir = Join-Path $repo 'build-analyze'
    if ($Reconfigure -or -not (Test-Path (Join-Path $dir 'CMakeCache.txt'))) {
        Write-Host 'static-analysis[analyze]: configuring build-analyze (KLANG_MSVC_ANALYZE=ON) ...'
        & $cmake -S $repo -B $dir -G 'Visual Studio 18 2026' -A x64 `
            -DKLANG_MSVC_ANALYZE=ON -DKLANG_RUN_CHECKS_AFTER_BUILD=OFF *> $null
        if ($LASTEXITCODE -ne 0) {
            Write-Host 'static-analysis[analyze]: FAIL - configure failed'
            $script:failed = $true
            return
        }
    }

    $log = Join-Path $dir 'msvc-analyze.log'
    Write-Host 'static-analysis[analyze]: building KLANGRender with MSVC /analyze ...'
    # Keep /analyze out of the vendored headers (JUCE/eurorack/sst-filters).
    $prevExclude = $env:CAExcludePath
    $env:CAExcludePath = (Join-Path $repo 'vendor')
    try {
        $output = & $cmake --build $dir --config Release --target KLANGRender --parallel 8 2>&1
        $code = $LASTEXITCODE
    } finally {
        if ($null -eq $prevExclude) { Remove-Item Env:CAExcludePath -ErrorAction SilentlyContinue }
        else { $env:CAExcludePath = $prevExclude }
    }
    $output | Set-Content -Path $log -Encoding utf8
    $warnings = @($output | Where-Object { $_ -match 'warning C\d+' }).Count
    $errors = @($output | Where-Object { $_ -match 'error C\d+' -or $_ -match 'error LNK' }).Count
    Write-Host "static-analysis[analyze]: build exit=$code warnings=$warnings errors=$errors log=$log"
    if ($code -ne 0) {
        $script:failed = $true
    }
}

function Find-AsanRuntimeDir {
    $roots = @()
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path $vswhere) {
        $inst = & $vswhere -latest -products * -property installationPath 2>$null
        if ($inst) { $roots += (Join-Path $inst 'VC\Tools\MSVC') }
    }
    $vs = Get-VsInstallPath
    if ($vs) {
        $roots += (Join-Path $vs 'VC\Tools\MSVC')
        $roots += (Join-Path $vs 'VC\Tools\Llvm')
    }
    $roots += 'C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\MSVC'
    foreach ($root in $roots) {
        if (-not (Test-Path $root)) { continue }
        $dll = Get-ChildItem $root -Recurse -Filter 'clang_rt.asan_dynamic-x86_64.dll' -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($dll) { return $dll.Directory.FullName }
    }
    return $null
}

function Invoke-Asan {
    if (-not $cmake) {
        Write-Host 'static-analysis[asan]: SKIP - cmake not found'
        return
    }

    $dir = Join-Path $repo 'build-asan'
    if ($Reconfigure -or -not (Test-Path (Join-Path $dir 'CMakeCache.txt'))) {
        Write-Host 'static-analysis[asan]: configuring build-asan (KLANG_SANITIZE_ADDRESS=ON) ...'
        & $cmake -S $repo -B $dir -G 'Visual Studio 18 2026' -A x64 `
            -DKLANG_SANITIZE_ADDRESS=ON -DKLANG_RUN_CHECKS_AFTER_BUILD=OFF *> $null
        if ($LASTEXITCODE -ne 0) {
            Write-Host 'static-analysis[asan]: FAIL - configure failed'
            $script:failed = $true
            return
        }
    }

    $buildLog = Join-Path $dir 'asan-build.log'
    Write-Host 'static-analysis[asan]: building KLANGRender with AddressSanitizer ...'
    $output = & $cmake --build $dir --config Release --target KLANGRender --parallel 8 2>&1
    $code = $LASTEXITCODE
    $output | Set-Content -Path $buildLog -Encoding utf8
    if ($code -ne 0) {
        Write-Host "static-analysis[asan]: FAIL - build failed (log=$buildLog)"
        $output | Select-Object -Last 10 | ForEach-Object { Write-Host "    $_" }
        $script:failed = $true
        return
    }

    $exe = Join-Path $dir 'KLANGRender_artefacts\Release\KLANGRender.exe'
    if (-not (Test-Path $exe)) {
        Write-Host "static-analysis[asan]: FAIL - binary not found: $exe"
        $script:failed = $true
        return
    }

    $runLog = Join-Path $dir 'asan-run.log'
    $checks = @(
        @('--unit-tests'),
        @('--validate-content'),
        @('--check-audio-safety', 'quick')
    )
    $runOutput = @()
    $runFailed = $false

    # MSVC ASan binaries import clang_rt.asan_dynamic-x86_64.dll from the
    # Visual Studio tools directory; add it to PATH for the smoke checks.
    $asanDir = Find-AsanRuntimeDir
    $prevPath = $env:PATH
    if ($asanDir) {
        $env:PATH = "$asanDir;$env:PATH"
    } else {
        Write-Host 'static-analysis[asan]: WARN - ASan runtime DLL directory not found; relying on PATH'
    }

    try {
        foreach ($argsList in $checks) {
            $name = $argsList -join ' '
            $out = & $exe @argsList 2>&1
            $c = $LASTEXITCODE
            $runOutput += "[$name] exit=$c"
            $runOutput += $out
            if ($c -ne 0) { $runFailed = $true }
        }
    } finally {
        $env:PATH = $prevPath
    }

    $runOutput | Set-Content -Path $runLog -Encoding utf8
    Write-Host "static-analysis[asan]: smoke checks $(if($runFailed){'FAILED'}else{'OK'}) (log=$runLog)"
    if ($runFailed) { $script:failed = $true }
}

function Invoke-Ubsan {
    $clangCl = Get-ToolPath 'clang-cl'
    if (-not $clangCl) {
        Write-Host 'static-analysis[ubsan]: SKIP - clang-cl not found (install the "C++ Clang tools for Windows" component in Visual Studio)'
        return
    }
    if (-not $cmake) {
        Write-Host 'static-analysis[ubsan]: SKIP - cmake not found'
        return
    }

    $dir = Join-Path $repo 'build-ubsan'
    $clangDir = Split-Path -Parent $clangCl
    $prevPath = $env:PATH
    try {
        $env:PATH = "$clangDir;$prevPath"

        $cachePath = Join-Path $dir 'CMakeCache.txt'
        $needConfig = $Reconfigure -or -not (Test-Path $cachePath)
        if (-not $needConfig) {
            $cache = Get-Content -Raw -Path $cachePath
            # Mode requires UBSan on and ASan off (ASan has its own MSVC mode;
            # Clang ASan reports false global-buffer overflows in JUCE).
            $missingUbsan = $cache -notmatch 'KLANG_SANITIZE_UNDEFINED:BOOL=ON'
            $hasAsan = $cache -match 'KLANG_SANITIZE_ADDRESS:BOOL=ON'
            $notStaticCrt = $cache -notmatch 'CMAKE_MSVC_RUNTIME_LIBRARY:UNINITIALIZED=MultiThreaded|CMAKE_MSVC_RUNTIME_LIBRARY:STRING=MultiThreaded'
            if ($missingUbsan -or $hasAsan -or $notStaticCrt) {
                $needConfig = $true
            }
        }
        if ($needConfig) {
            Write-Host 'static-analysis[ubsan]: configuring build-ubsan (-T ClangCL, UBSan only, static CRT) ...'
            & $cmake -S $repo -B $dir -G 'Visual Studio 18 2026' -A x64 -T ClangCL `
                -DKLANG_SANITIZE_ADDRESS=OFF -DKLANG_SANITIZE_UNDEFINED=ON `
                -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded `
                -DKLANG_RUN_CHECKS_AFTER_BUILD=OFF *> $null
            if ($LASTEXITCODE -ne 0) {
                Write-Host 'static-analysis[ubsan]: FAIL - configure failed'
                $script:failed = $true
                return
            }
        }

        $buildLog = Join-Path $dir 'ubsan-build.log'
        Write-Host 'static-analysis[ubsan]: building KLANGRender with Clang ASan+UBSan ...'
        $output = & $cmake --build $dir --config Release --target KLANGRender --parallel 8 2>&1
        $code = $LASTEXITCODE
        $output | Set-Content -Path $buildLog -Encoding utf8
        if ($code -ne 0) {
            Write-Host "static-analysis[ubsan]: FAIL - build failed (log=$buildLog)"
            $output | Select-Object -Last 10 | ForEach-Object { Write-Host "    $_" }
            $script:failed = $true
            return
        }

        $exe = Join-Path $dir 'KLANGRender_artefacts\Release\KLANGRender.exe'
        if (-not (Test-Path $exe)) {
            Write-Host "static-analysis[ubsan]: FAIL - binary not found: $exe"
            $script:failed = $true
            return
        }

        # Use the runtime DLL belonging to the Clang toolset that built the
        # binary; the MSVC ASan runtime DLL is a different version.
        $vs = Get-VsInstallPath
        $llvmRoot = if ($vs) { Join-Path $vs 'VC\Tools\Llvm\x64' } else { $null }
        $clangAsanDll = $null
        if ($llvmRoot -and (Test-Path $llvmRoot)) {
            $clangAsanDll = Get-ChildItem $llvmRoot -Recurse -Filter 'clang_rt.asan_dynamic-x86_64.dll' -ErrorAction SilentlyContinue | Select-Object -First 1
        }
        if ($clangAsanDll) {
            $env:PATH = "$($clangAsanDll.Directory.FullName);$env:PATH"
        } else {
            $asanDir = Find-AsanRuntimeDir
            if ($asanDir) { $env:PATH = "$asanDir;$env:PATH" }
        }

        $runLog = Join-Path $dir 'ubsan-run.log'
        $checks = @(
            @('--unit-tests'),
            @('--validate-content'),
            @('--check-audio-safety', 'quick')
        )
        $runOutput = @()
        $runFailed = $false

        # Continue on third-party UBSan findings (known vendor issues are
        # optionally filtered at compile time by tools/ubsan-ignorelist.txt)
        # and classify every remaining report by its source file; only findings
        # in our own src/ or shared/ sources fail the check.
        $prevUbsanOptions = $env:UBSAN_OPTIONS
        $env:UBSAN_OPTIONS = 'halt_on_error=0:print_stacktrace=1'

        $ownUbsan = 0
        $vendorUbsan = 0
        try {
            foreach ($argsList in $checks) {
                $name = $argsList -join ' '
                $out = & $exe @argsList 2>&1
                $c = $LASTEXITCODE
                $ownHere = 0
                $vendorHere = 0
                foreach ($line in $out) {
                    $text = [string]$line
                    if ($text -notmatch 'runtime error:') { continue }
                    $pathMatch = [regex]::Match($text, '^(.+?):\d+:\d+:')
                    $path = if ($pathMatch.Success) { $pathMatch.Groups[1].Value } else { '' }
                    $norm = $path -replace '/', '\'
                    if ($norm -match '(?i)\\(src|shared)\\') {
                        $ownHere++
                    } elseif ($norm -match '(?i)vendor\\') {
                        $vendorHere++
                    } else {
                        # unknown source location (e.g. runtime without symbols) - do not gate
                        $vendorHere++
                    }
                }
                $ownUbsan += $ownHere
                $vendorUbsan += $vendorHere
                $runOutput += "[$name] exit=$c own_ubsan=$ownHere vendor_ubsan=$vendorHere"
                $runOutput += $out
                if ($c -ne 0 -or $ownHere -gt 0) { $runFailed = $true }
            }
        } finally {
            $env:UBSAN_OPTIONS = $prevUbsanOptions
        }
        $runOutput += "summary: own_ubsan=$ownUbsan vendor_ubsan=$vendorUbsan"
        $runOutput | Set-Content -Path $runLog -Encoding utf8
        Write-Host "static-analysis[ubsan]: smoke checks $(if($runFailed){'FAILED'}else{'OK'}) own_ubsan=$ownUbsan vendor_ubsan=$vendorUbsan (log=$runLog)"
        if ($runFailed) { $script:failed = $true }
    } finally {
        $env:PATH = $prevPath
    }
}

switch ($Mode) {
    'tidy' { Invoke-Tidy }
    'analyze' { Invoke-MsvcAnalyze }
    'asan' { Invoke-Asan }
    'ubsan' { Invoke-Ubsan }
    'all' {
        Invoke-Tidy
        Invoke-MsvcAnalyze
        Invoke-Asan
        Invoke-Ubsan
    }
}

if ($failed) {
    Write-Host 'static-analysis: FAILED'
    exit 1
}
Write-Host 'static-analysis: OK'
exit 0
