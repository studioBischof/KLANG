#requires -Version 7
<#
Optional static analysis / sanitizer runs for KLANG. Each mode uses its own
build directory so the normal Release build stays untouched:

  pwsh tools/run-static-analysis.ps1 -Mode tidy    # clang-tidy (.clang-tidy)
  pwsh tools/run-static-analysis.ps1 -Mode analyze # MSVC /analyze (build-analyze)
  pwsh tools/run-static-analysis.ps1 -Mode asan    # ASan build + smoke checks (build-asan)
  pwsh tools/run-static-analysis.ps1 -Mode all

Tools that are not installed are reported as SKIP. See docs/static-analysis.md.
#>
param(
    [ValidateSet('tidy', 'analyze', 'asan', 'all')]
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

function Get-ToolPath([string]$name) {
    $cmd = Get-Command $name -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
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
            Write-Host 'static-analysis[tidy]: configuring build-tidy (Ninja + clang-cl, compile_commands.json) ...'
            & $cmake -S $repo -B $tidyDir -G Ninja `
                -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl `
                -DCMAKE_EXPORT_COMPILE_COMMANDS=ON `
                -DKLANG_RUN_CHECKS_AFTER_BUILD=OFF *> $null
            if ($LASTEXITCODE -ne 0) {
                Write-Host 'static-analysis[tidy]: FAIL - configure of build-tidy failed'
                $script:failed = $true
                return
            }
            $dbDir = $tidyDir
        } else {
            Write-Host 'static-analysis[tidy]: SKIP - no compile_commands.json (configure a Ninja/clang-cl or Makefile build with -DCMAKE_EXPORT_COMPILE_COMMANDS=ON)'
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
    $output = & $cmake --build $dir --config Release --target KLANGRender --parallel 8 2>&1
    $code = $LASTEXITCODE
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

switch ($Mode) {
    'tidy' { Invoke-Tidy }
    'analyze' { Invoke-MsvcAnalyze }
    'asan' { Invoke-Asan }
    'all' {
        Invoke-Tidy
        Invoke-MsvcAnalyze
        Invoke-Asan
    }
}

if ($failed) {
    Write-Host 'static-analysis: FAILED'
    exit 1
}
Write-Host 'static-analysis: OK'
exit 0
