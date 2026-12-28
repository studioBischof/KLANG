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
  pwsh tools/run-checks.ps1 -SkipBench               # skip advisory benchmark
  pwsh tools/run-checks.ps1 -UpdateBenchBaseline     # rewrite bench baseline

The nulltest stage renders the deterministic cases in
tools/reference-hashes.json and compares their SHA-256 against the stored
hashes. Use -UpdateReferenceHashes only for intentional sound changes.
The benchmark stage is advisory: it warns above 1.35x baseline and fails
only on a gross regression above 2.0x (tools/bench-baseline.json).

Checks listed in $quarantine are known to fail in the current tree and are
reported as KNOWN-FAIL without gating the run (currently empty).
#>
param(
    [switch]$SkipBuild,
    [switch]$Quick,
    [switch]$SafetyOnly,
    [switch]$SkipBench,
    [switch]$UpdateBenchBaseline,
    [double]$BenchSeconds = 0.5,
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
$filmThemeOn = $false
$cacheFile = Join-Path $buildRoot 'CMakeCache.txt'
if (Test-Path $cacheFile) {
    $filmThemeOn = @(Select-String -Path $cacheFile `
        -Pattern '^KLANG_FILM_THEME:BOOL=ON$').Count -gt 0
}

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

# Global user-state guard: no check may permanently change the user's GUI
# state (e.g. ui/gui-state.json). Backed up before the checks and restored
# before the script exits.
$guiStateFile = Join-Path $env:USERPROFILE 'Documents\KLANG\ui\gui-state.json'
$hadGuiState = Test-Path $guiStateFile
$savedGuiState = if ($hadGuiState) { [System.IO.File]::ReadAllBytes($guiStateFile) } else { $null }

function Restore-KlangGuiState {
    if ($hadGuiState) {
        [System.IO.File]::WriteAllBytes($guiStateFile, $savedGuiState)
    } elseif (Test-Path $guiStateFile) {
        Remove-Item -Force $guiStateFile -ErrorAction SilentlyContinue
    }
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
        '--unit-tests',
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
        '--check-mcp',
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
        '--audit-interaction',
        '--validate-content'
    )

    foreach ($line in $gateLines) {
        $gates.Add(@($line -split ' '))
    }

    if ($filmThemeOn) {
        $gates.Add(@('--check-film-theme'))
        $gates.Add(@('--check-film-cpu'))
    }

    $gates.Add($safetyArgs)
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

# --- Docs sync: generated safety-limits block must match the JSON source ----
if (-not $SafetyOnly) {
    $docSyncScript = Join-Path $repo 'tools\sync-safety-docs.ps1'
    $docOut = & pwsh -NoProfile -ExecutionPolicy Bypass -File $docSyncScript -Check 2>&1
    if ($LASTEXITCODE -eq 0) {
        $pass++
    } else {
        $fail++
        $failures.Add('docs-safety-sync')
        Write-Host 'FAIL docs-safety-sync'
        $docOut | Select-Object -Last 10 | ForEach-Object { Write-Host "    $_" }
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

# --- Benchmark: advisory performance report --------------------------------
$benchWarn = 0
$benchFail = 0
$benchRan = $false
$benchSummary = ''

if (-not $SafetyOnly -and -not $SkipBench) {
    $benchRan = $true
    $baselinePath = Join-Path $repo 'tools\bench-baseline.json'
    $benchOut = & $exe --bench ([string]$BenchSeconds) 512 2>&1
    $entries = @{}
    $lastLabel = $null

    foreach ($line in $benchOut) {
        $s = [string]$line
        $m = [regex]::Match($s,
            '^\s{4}mean=([0-9.]+)us cycles=([0-9]+) min=([0-9.]+)us median=([0-9.]+)us')
        if ($m.Success -and $lastLabel) {
            $entries[$lastLabel] = @{
                min = [double]$m.Groups[3].Value
                median = [double]$m.Groups[4].Value
                cycles = [double]$m.Groups[2].Value
            }
            $lastLabel = $null
            continue
        }

        if ($s -match '^\s{2}(\S.*)$') {
            $lastLabel = $Matches[1].Trim()
        }
    }

    if ($UpdateBenchBaseline) {
        $doc = [ordered]@{
            blockSize = 512
            secondsPerCase = $BenchSeconds
            cases = [ordered]@{}
        }
        foreach ($k in ($entries.Keys | Sort-Object)) {
            $doc.cases[$k] = [ordered]@{
                minUs = $entries[$k].min
                medianUs = $entries[$k].median
                cycles = [int64]$entries[$k].cycles
            }
        }
        $doc | ConvertTo-Json -Depth 6 | Set-Content -Path $baselinePath -Encoding utf8
        Write-Host "bench: updated $($entries.Count) cases -> $baselinePath"
        $benchSummary = 'updated'
    } elseif (-not (Test-Path $baselinePath)) {
        Write-Host "WARN bench: baseline missing ($baselinePath); use -UpdateBenchBaseline"
        $benchSummary = 'no-baseline'
    } else {
        $base = Get-Content -Raw $baselinePath | ConvertFrom-Json
        $baseProps = @($base.cases.PSObject.Properties)
        $worstRatio = 0.0
        $worstLabel = ''
        $compared = 0

        foreach ($k in ($entries.Keys | Sort-Object)) {
            $prop = $baseProps | Where-Object { $_.Name -ceq $k } | Select-Object -First 1
            if (-not $prop) { continue }
            $baseMin = [double]$prop.Value.minUs
            if ($baseMin -le 0) { continue }

            $ratio = $entries[$k].min / $baseMin
            $compared++

            if ($ratio -gt $worstRatio) {
                $worstRatio = $ratio
                $worstLabel = $k
            }

            if ($ratio -gt 2.0) {
                $benchFail++
                $failures.Add("bench:$k")
                Write-Host ("FAIL bench: {0} min={1:n1}us baseline={2:n1}us ({3:n2}x)" -f $k, $entries[$k].min, $baseMin, $ratio)
            } elseif ($ratio -gt 1.35) {
                $benchWarn++
                Write-Host ("WARN bench: {0} min={1:n1}us baseline={2:n1}us ({3:n2}x)" -f $k, $entries[$k].min, $baseMin, $ratio)
            }
        }

        $benchSummary = ("{0}/{1} worst={2:n2}x" -f $compared, $entries.Count, $worstRatio)
        if ($worstLabel) { $benchSummary += " ($worstLabel)" }
    }
}

Restore-KlangGuiState

$sw.Stop()

if ($nullTestRan -and -not $UpdateReferenceHashes) {
    $fail += $nullFail
}
if ($benchRan -and -not $UpdateBenchBaseline) {
    $fail += $benchFail
}

$summary = "run-checks: pass={0} fail={1} known-fail={2}" -f $pass, $fail, $knownFail
if ($nullTestRan -and -not $UpdateReferenceHashes) {
    $summary += " nulltest=$nullPass/$($nullPass + $nullFail)"
}
if ($benchRan -and -not $UpdateBenchBaseline) {
    $summary += " bench=$benchSummary"
    if ($benchWarn -gt 0) { $summary += " warns=$benchWarn" }
}
$summary += (" elapsed={0:n1}s" -f $sw.Elapsed.TotalSeconds)
Write-Host $summary

if ($fail -gt 0) {
    Write-Host ('run-checks: FAILED: ' + ($failures -join ', '))
    exit 1
}

Write-Host 'run-checks: OK'
exit 0
