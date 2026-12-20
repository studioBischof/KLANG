#requires -Version 7
<#
Synchronises the numeric safety-limits table in docs/audio-safety.md with the
single source of truth tools/audio-safety-limits.json.

Usage:
  pwsh tools/sync-safety-docs.ps1        # rewrite the generated block
  pwsh tools/sync-safety-docs.ps1 -Check # verify only (exit 1 on drift)
#>
param(
    [switch]$Check
)

$ErrorActionPreference = 'Stop'

$repo = Split-Path -Parent $PSScriptRoot
$jsonPath = Join-Path $repo 'tools\audio-safety-limits.json'
$docPath = Join-Path $repo 'docs\audio-safety.md'

$limits = Get-Content -Raw -Path $jsonPath | ConvertFrom-Json
$out = $limits.outputStage
$checks = $limits.checks

$inv = [System.Globalization.CultureInfo]::InvariantCulture
function Fmt([double]$value, [string]$format = '0.######') {
    return $value.ToString($format, $inv)
}

$ceilingDb = 20.0 * [math]::Log10([double]$out.ceilingLinear)

$lines = @(
    '<!-- SAFETY-LIMITS:BEGIN (generated from tools/audio-safety-limits.json - do not edit) -->',
    '### Ausgangsstufe',
    '',
    '| Parameter | Wert |',
    '|---|---:|',
    "| Hochpass / Subsonik-Guard | $(Fmt $out.hpfHz) Hz |",
    "| Post-Ceiling-LPF | $(Fmt $out.postLpHz) Hz |",
    "| Soft-Ceiling Knee-Start | $(Fmt $out.kneeStart) |",
    "| Soft-Ceiling Ceiling | $(Fmt $out.ceilingLinear) (ca. $(Fmt $ceilingDb '0.00') dBFS) |",
    "| DC-Guard Schwellwert | $(Fmt $out.dcGuardThreshold) |",
    "| DC-Guard Release | $(Fmt $out.dcGuardRelease) |",
    '',
    '### Pruef-Grenzwerte (`--check-audio-safety`)',
    '',
    '| Metrik | Limit |',
    '|---|---:|',
    "| Peak | $(Fmt $checks.maxPeak) |",
    "| 100-ms-RMS | $(Fmt $checks.maxRms100) |",
    "| DC-Offset | $(Fmt $checks.maxDc) |",
    "| Sample-Slew | $(Fmt $checks.maxSlew) FS/Sample |",
    "| Subsonik (<20 Hz RMS) | $(Fmt $checks.maxSubRms) |",
    "| Ultraschall (>20 kHz RMS) | $(Fmt $checks.maxUltraRms) |",
    "| Idle-Peak | $(Fmt $checks.idlePeak) |",
    "| Sustained-Tail-RMS (Fall F) | $(Fmt $checks.sustainedTailMinRms) |",
    '<!-- SAFETY-LIMITS:END -->'
)
$block = $lines -join "`n"

$raw = [System.IO.File]::ReadAllText($docPath)
$newline = if ($raw.Contains("`r`n")) { "`r`n" } else { "`n" }
$pattern = '(?s)<!-- SAFETY-LIMITS:BEGIN.*?<!-- SAFETY-LIMITS:END -->'
$match = [regex]::Match($raw, $pattern)

if (-not $match.Success) {
    Write-Host "sync-safety-docs: marker block not found in $docPath"
    exit 1
}

$current = ($match.Value -replace "`r`n", "`n").TrimEnd()

if ($Check) {
    if ($current -ne $block) {
        Write-Host 'docs-safety-sync: FAIL - docs/audio-safety.md limits differ from tools/audio-safety-limits.json'
        Write-Host '  Run: pwsh tools/sync-safety-docs.ps1'
        exit 1
    }
    exit 0
}

$replacement = $block -replace "`n", $newline
$updated = $raw.Substring(0, $match.Index) + $replacement + $raw.Substring($match.Index + $match.Length)
[System.IO.File]::WriteAllText($docPath, $updated, [System.Text.UTF8Encoding]::new($false))
Write-Host "sync-safety-docs: updated $docPath"
exit 0
