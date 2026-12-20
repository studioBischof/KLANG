#requires -Version 7
<#
KLANG local verification pipeline (headless).

Runs the KLANGRender regression checks after building KLANGRender.
"Silent success, verbose failure": each check only prints its output when
it fails; the script ends with a one-line summary and a non-zero exit code
if any gate check failed.

Usage (from anywhere):
  pwsh tools/run-checks.ps1              # build + full check suite
  pwsh tools/run-checks.ps1 -SkipBuild   # use the existing KLANGRender.exe
  pwsh tools/run-checks.ps1 -Quick       # smaller audio-safety matrix
  pwsh tools/run-checks.ps1 -SafetyOnly  # only --check-audio-safety

Checks listed in $quarantine are known to fail in the current tree
(--check-title-values, --check-numbers-mode) and are reported as
KNOWN-FAIL without gating the run. Remove them from $quarantine once fixed.
#>
param(
    [switch]$SkipBuild,
    [switch]$Quick,
    [switch]$SafetyOnly,
    [switch]$IncludeBench
)

$ErrorActionPreference = 'Stop'

$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo

$exe = Join-Path $repo 'build\KLANGRender_artefacts\Release\KLANGRender.exe'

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
    & $cmake --build build --config Release --target KLANGRender --parallel 8 *> $null
    if ($LASTEXITCODE -ne 0) {
        & $cmake --build build --config Release --target KLANGRender --parallel 8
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
# --check-title-values / --check-numbers-mode: stale (see NEXT-SESSION.md).
# --check-value-label: expects the old "value replaces title while dragging"
# behaviour, which was removed in 1.6.
$quarantine = New-Object 'System.Collections.Generic.List[object]'

if (-not $SafetyOnly) {
    foreach ($line in @('--check-title-values',
                        '--check-numbers-mode',
                        '--check-value-label')) {
        $quarantine.Add(@($line -split ' '))
    }
}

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

$sw.Stop()

Write-Host ("run-checks: pass={0} fail={1} known-fail={2} elapsed={3:n1}s" -f $pass, $fail, $knownFail, $sw.Elapsed.TotalSeconds)

if ($fail -gt 0) {
    Write-Host ('run-checks: FAILED: ' + ($failures -join ', '))
    exit 1
}

Write-Host 'run-checks: OK'
exit 0
