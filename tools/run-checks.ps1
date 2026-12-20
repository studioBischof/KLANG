#requires -Version 7
<#
KLANG local verification pipeline (headless).

Runs the KLANGRender regression checks after building KLANGRender.
"Silent success, verbose failure": each check only prints its output when
it fails; the script ends with a one-line summary and a non-zero exit code
if any gate check failed.

Usage (from anywhere):
  pwsh tools/run-checks.ps1              # build + check suite + nulltest
  pwsh tools/run-checks.ps1 -SkipBuild   # use the existing KLANGRender.exe
  pwsh tools/run-checks.ps1 -Quick       # smaller audio-safety matrix
  pwsh tools/run-checks.ps1 -SafetyOnly  # only --check-audio-safety
  pwsh tools/run-checks.ps1 -SkipNulltest
  pwsh tools/run-checks.ps1 -UpdateReferenceHashes   # rewrite the manifest
  pwsh tools/run-checks.ps1 -SkipBuild -BuildDir build-clap

The nulltest stage renders the deterministic cases in
tools/reference-hashes.json and compares their SHA-256 against the stored
hashes. Use -UpdateReferenceHashes only for intentional sound changes.

Checks listed in $quarantine are known to fail in the current tree and are
reported as KNOWN-FAIL without gating the run (currently empty).
#>
param(
    [switch]$SkipBuild,
    [switch]$Quick,
    [switch]$SafetyOnly,
    [switch]$IncludeBench,
    [switch]$SkipNulltest,
    [switch]$UpdateReferenceHashes,
    [string]$BuildDir = ''
)

$ErrorActionPreference = 'Stop'

$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo

if ([string]::IsNullOrWhiteSpace($BuildDir)) {
    $buildRoot = Join-Path $repo 'build'
} elseif ([System.IO.Path]::IsPathRooted($BuildDir)) {
    $buildRoot = $BuildDir
} else {
    $buildRoot = Join-Path $repo $BuildDir
}

$exe = Join-Path $buildRoot 'KLANGRender_artefacts\Release\KLANGRender.exe'

# CMake lookup: PATH first, then the Visual Studio 18 bundled path used by
# the project docs.
$cmake = $null
$cmakeCmd = Get-Command cmake -ErrorAction SilentlyContinue
if ($cmakeCmd) {
    $cmake = $cmakeCmd.Source
} else {
    $candidate = 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
    if (Test-Path $candidate) { $cmake = $candidate }
}

if (-not $SkipBuild) {
    if (-not $cmake) {
        Write-Host 'run-checks: cmake not found (use -SkipBuild to use an existing KLANGRender.exe)'
        exit 2
    }

    Write-Host 'run-checks: building KLANGRender ...'
    & $cmake --build $buildRoot --config Release --target KLANGRender --parallel 8 *> $null
    if ($LASTEXITCODE -ne 0) {
        & $cmake --build $buildRoot --config Release --target KLANGRender --parallel 8
        Write-Host 'run-checks: BUILD FAILED'
        exit 1
    }
}

if (-not (Test-Path $exe)) {
    Write-Host "run-checks: KLANGRender.exe not found: $exe"
    exit 2
}

if ($Quick) {
    $safetyArgs = @('--check-audio-safety', 'quick')
} else {
    $safetyArgs = @('--check-audio-safety')
}

# Gate checks: each entry is the argument list passed to KLANGRender.
# Use a List so nested arrays are never flattened by PowerShell.
$gates = New-Object 'System.Collections.Generic.List[object]'

if ($SafetyOnly) {
    $gates.Add($safetyArgs)
} else {
    $gateLines = @(
        '--check-default',
        '--check-model-defaults',
        '--check-osc-trim',
        '--check-string-stereo',
        '--check-ir',
        '--check-bipolar',
        '--check-fullscreen',
        '--check-latch',
        '--check-free-lfo',
        '--check-noise-params',
        '--check-lfo-fixes',
        '--check-internal-spread',
        '--check-aux-osc',
        '--check-modmatrix',
        '--check-theme',
        '--check-preset-theme',
        '--check-preset-fade',
        '--check-undo',
        '--check-preset-undo',
        '--check-preset-title',
        '--check-preset presets/Init.xml',
        '--check-value-label',
        '--check-title-values',
        '--check-numbers-mode',
        '--check-lfo3-ui',
        '--check-lfo3',
        '--check-scope-clock',
        '--check-scope-switch',
        '--osc-switch-test',
        '--check-comp-modes',
        '--check-tape-autogain',
        '--audit-interaction'
    )

    foreach ($line in $gateLines) {
        $gates.Add(@($line -split ' '))
    }

    $gates.Add($safetyArgs)

    if ($IncludeBench) {
        $gates.Add(@('--bench', '2', '512'))
    }
}

# Known-broken checks: executed and reported, but do not gate the run.
# Empty: all former quarantine entries (--check-title-values,
# --check-numbers-mode, --check-value-label) are repaired and now gate the run.
$quarantine = New-Object 'System.Collections.Generic.List[object]'

# Optional layout verification when the expected-geometry spec is present.
$layoutSpec = Join-Path $repo 'tools\spacing-expect.json'
if (-not $SafetyOnly -and (Test-Path $layoutSpec) -and -not $Quick) {
    $gates.Add(@('--verify-layout', $layoutSpec))
}

$pass = 0
$fail = 0
$knownFail = 0
$failures = New-Object System.Collections.Generic.List[string]

$sw = [System.Diagnostics.Stopwatch]::StartNew()

foreach ($argsList in $gates) {
    $name = $argsList -join ' '
    $out = & $exe @argsList 2>&1
    $code = $LASTEXITCODE

    if ($code -eq 0) {
        $pass++
    } else {
        $fail++
        $failures.Add($name)
        Write-Host "FAIL [$code] $name"
        $out | Select-Object -Last 40 | ForEach-Object { Write-Host "    $_" }
    }
}

foreach ($argsList in $quarantine) {
    $name = $argsList -join ' '
    $out = & $exe @argsList 2>&1
    $code = $LASTEXITCODE

    if ($code -eq 0) {
        $pass++
        Write-Host "NOTE $name now passes - remove it from the quarantine list"
    } else {
        $knownFail++
        Write-Host "KNOWN-FAIL [$code] $name"
    }
}

# --- Nulltest: deterministic renders compared by SHA-256 -------------------
$nullPass = 0
$nullFail = 0
$nullTestRan = $false

if (-not $SafetyOnly -and -not $SkipNulltest) {
    $manifestPath = Join-Path $repo 'tools\reference-hashes.json'

    if (-not (Test-Path $manifestPath)) {
        $fail++
        $failures.Add('reference-hashes.json missing')
        Write-Host "FAIL nulltest: manifest not found: $manifestPath"
    } else {
        $nullTestRan = $true
        $manifest = Get-Content -Raw -Path $manifestPath | ConvertFrom-Json
        $seed = [string]$manifest.seed
        $tempRoot = Join-Path ([System.IO.Path]::GetTempPath()) ('klang-nulltest-' + [Guid]::NewGuid().ToString('N'))
        New-Item -ItemType Directory -Path $tempRoot -Force | Out-Null

        $prevSeed = $env:KLANG_RANDOM_SEED
        $env:KLANG_RANDOM_SEED = $seed

        try {
            foreach ($case in $manifest.cases) {
                $name = [string]$case.name
                $caseDir = Join-Path $tempRoot $name
                New-Item -ItemType Directory -Path $caseDir -Force | Out-Null

                $outPath = if ($case.PSObject.Properties.Name -contains 'output' -and $case.output) {
                    Join-Path $caseDir ([string]$case.output)
                } else {
                    Join-Path $caseDir ($name + '.wav')
                }

                $cwd = if ($case.PSObject.Properties.Name -contains 'cwd' -and $case.cwd -eq 'temp') {
                    $caseDir
                } else {
                    $repo
                }

                $resolved = @()
                foreach ($a in $case.args) {
                    $resolved += if ($a -eq '{out}') { $outPath } else { [string]$a }
                }

                $savedEnv = @{}
                if ($case.PSObject.Properties.Name -contains 'env' -and $case.env) {
                    foreach ($prop in $case.env.PSObject.Properties) {
                        $savedEnv[$prop.Name] = [Environment]::GetEnvironmentVariable($prop.Name)
                        [Environment]::SetEnvironmentVariable($prop.Name, [string]$prop.Value)
                    }
                }

                $outText = @()
                $code = 1
                Push-Location $cwd
                try {
                    $outText = & $exe @resolved 2>&1
                    $code = $LASTEXITCODE
                } finally {
                    Pop-Location
                }

                foreach ($key in $savedEnv.Keys) {
                    [Environment]::SetEnvironmentVariable($key, $savedEnv[$key])
                }

                if ($code -ne 0 -or -not (Test-Path $outPath)) {
                    $nullFail++
                    $failures.Add("nulltest:$name")
                    Write-Host "FAIL nulltest:$name (exit $code, output missing)"
                    $outText | Select-Object -Last 10 | ForEach-Object { Write-Host "    $_" }
                    continue
                }

                $actual = (Get-FileHash -Algorithm SHA256 -Path $outPath).Hash.ToLowerInvariant()

                if ($UpdateReferenceHashes) {
                    $case | Add-Member -NotePropertyName sha256 -NotePropertyValue $actual -Force
                    $nullPass++
                    continue
                }

                $expected = ([string]$case.sha256).ToLowerInvariant()

                if ($expected -eq $actual) {
                    $nullPass++
                } else {
                    $nullFail++
                    $failures.Add("nulltest:$name")
                    Write-Host "FAIL nulltest:$name expected=$expected actual=$actual"
                }
            }

            if ($UpdateReferenceHashes) {
                $manifest | ConvertTo-Json -Depth 8 | Set-Content -Path $manifestPath -Encoding utf8
                Write-Host "nulltest: updated $($manifest.cases.Count) hashes -> $manifestPath"
            }
        } finally {
            $env:KLANG_RANDOM_SEED = $prevSeed
            Remove-Item -Recurse -Force $tempRoot -ErrorAction SilentlyContinue
        }
    }
}

$sw.Stop()

if ($nullTestRan -and -not $UpdateReferenceHashes) {
    $fail += $nullFail
}

$summary = "run-checks: pass={0} fail={1} known-fail={2}" -f $pass, $fail, $knownFail
if ($nullTestRan -and -not $UpdateReferenceHashes) {
    $summary += " nulltest=$nullPass/$($nullPass + $nullFail)"
}
$summary += (" elapsed={0:n1}s" -f $sw.Elapsed.TotalSeconds)
Write-Host $summary

if ($fail -gt 0) {
    Write-Host ('run-checks: FAILED: ' + ($failures -join ', '))
    exit 1
}

Write-Host 'run-checks: OK'
exit 0
