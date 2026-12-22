#requires -Version 7
<#
Reproducible release package for KLANG.

Builds out/KLANG-<version>-win64.zip from the Release artifacts and the
docs/screenshots that ship with the release:

  KLANG.vst3/...                              (from build)
  KLANG.clap                                  (from build-clap)
  KLANG-Manual.md
  Clap+Mod-Matrix-Desitinations.md
  screenshot-dark.png / screenshot-light.png / screenshot-middark.png

Usage:
  pwsh tools/release.ps1
  pwsh tools/release.ps1 -Version 1.6.8 -BuildDir build -ClapBuildDir build-clap
  pwsh tools/release.ps1 -SkipClap        # VST3-only package

The script prints the archive size and SHA-256. It does not build anything;
build KLANG_VST3 and KLANG_CLAP first (the CLAP target needs
-DKLANG_CLAP_PROTOTYPE=ON in its build directory).
#>
param(
    [string]$Version = '',
    [string]$BuildDir = 'build',
    [string]$ClapBuildDir = 'build-clap',
    [string]$OutFile = '',
    [switch]$SkipClap
)

$ErrorActionPreference = 'Stop'

$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo

function Fail([string]$message) {
    Write-Host "release: FAIL - $message"
    exit 1
}

if ([string]::IsNullOrWhiteSpace($Version)) {
    $cmakeFile = Join-Path $repo 'CMakeLists.txt'
    $match = Select-String -Path $cmakeFile -Pattern 'project\s*\(\s*KLANG\s+VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)' |
        Select-Object -First 1
    if ($null -eq $match) {
        Fail 'could not read KLANG VERSION from CMakeLists.txt (pass -Version)'
    }
    $Version = $match.Matches[0].Groups[1].Value
}

if ([string]::IsNullOrWhiteSpace($OutFile)) {
    $OutFile = Join-Path $repo "out\KLANG-$Version-win64.zip"
} elseif (-not [System.IO.Path]::IsPathRooted($OutFile)) {
    $OutFile = Join-Path $repo $OutFile
}

$vst3Source = Join-Path $repo "$BuildDir\KLANG_artefacts\Release\VST3\KLANG.vst3"
$clapSource = Join-Path $repo "$ClapBuildDir\KLANG_artefacts\Release\CLAP\KLANG.clap"

$requiredFiles = @(
    @{ Source = (Join-Path $repo 'docs\KLANG-Manual.md'); Name = 'KLANG-Manual.md' },
    @{ Source = (Join-Path $repo 'docs\klang-logo.svg'); Name = 'klang-logo.svg' },
    @{ Source = (Join-Path $repo 'docs\Clap+Mod-Matrix-Desitinations.md'); Name = 'Clap+Mod-Matrix-Desitinations.md' },
    @{ Source = (Join-Path $repo 'docs\screenshot-dark.png'); Name = 'screenshot-dark.png' },
    @{ Source = (Join-Path $repo 'docs\screenshot-light.png'); Name = 'screenshot-light.png' },
    @{ Source = (Join-Path $repo 'docs\screenshot-middark.png'); Name = 'screenshot-middark.png' }
)

if (-not (Test-Path -LiteralPath $vst3Source)) {
    Fail "VST3 bundle not found: $vst3Source (build KLANG_VST3 first)"
}

if (-not $SkipClap -and -not (Test-Path -LiteralPath $clapSource)) {
    Fail "CLAP binary not found: $clapSource (build KLANG_CLAP first, or pass -SkipClap)"
}

foreach ($entry in $requiredFiles) {
    if (-not (Test-Path -LiteralPath $entry.Source)) {
        Fail "required file not found: $($entry.Source)"
    }
}

$outDir = Split-Path -Parent $OutFile
if (-not [string]::IsNullOrWhiteSpace($outDir)) {
    New-Item -ItemType Directory -Force -Path $outDir | Out-Null
}

$staging = Join-Path ([System.IO.Path]::GetTempPath()) ("klang-release-" + [System.Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $staging | Out-Null

try {
    foreach ($entry in $requiredFiles) {
        Copy-Item -LiteralPath $entry.Source -Destination (Join-Path $staging $entry.Name)
    }

    Copy-Item -LiteralPath $vst3Source -Destination (Join-Path $staging 'KLANG.vst3') -Recurse

    if (-not $SkipClap) {
        Copy-Item -LiteralPath $clapSource -Destination (Join-Path $staging 'KLANG.clap')
    }

    if (Test-Path -LiteralPath $OutFile) {
        Remove-Item -LiteralPath $OutFile -Force
    }

    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [System.IO.Compression.ZipFile]::CreateFromDirectory(
        $staging, $OutFile, [System.IO.Compression.CompressionLevel]::Optimal, $false)

    $zip = [System.IO.Compression.ZipFile]::OpenRead($OutFile)
    try {
        $entryCount = $zip.Entries.Count
        if ($entryCount -lt 6) {
            Fail "archive has only $entryCount entries"
        }
    } finally {
        $zip.Dispose()
    }

    $hash = (Get-FileHash -LiteralPath $OutFile -Algorithm SHA256).Hash
    $size = (Get-Item -LiteralPath $OutFile).Length
    Write-Host "release: wrote $OutFile"
    Write-Host "release: version=$Version entries=$entryCount bytes=$size"
    Write-Host "release: sha256=$hash"
} finally {
    if (Test-Path -LiteralPath $staging) {
        Remove-Item -LiteralPath $staging -Recurse -Force
    }
}
