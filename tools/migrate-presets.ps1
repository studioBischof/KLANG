param(
    [string]$RepoRoot = "C:\Users\bjoern\Documents\OpenCode\polyMutable",
    [string]$OutDir = "C:\Users\bjoern\Documents\OpenCode\KLANG\presets"
)

$ErrorActionPreference = "Stop"

# Old Braids choice index (sorted alphabetically in polyBraids 1.0.4) -> new
# KLANG choice index (fixed grouped table in PluginProcessor.cpp).
$braidsDestMap = @{
    0 = 0;   1 = 14;  2 = 16;  3 = 15;  4 = 12;  5 = 13;  6 = 19;
    7 = 20;  8 = 17;  9 = 18; 10 = 25; 11 = 26; 12 = 27; 13 = 28;
    14 = 29; 15 = 30; 16 = 31; 17 = 32; 18 = 33; 19 = 34; 20 = 35;
    21 = 36; 22 = 1;  23 = 4;  24 = 10; 25 = 5;  26 = 2;  27 = 8;
    28 = 3;  29 = 11; 30 = 21; 31 = 22; 32 = 23; 33 = 24; 34 = 37;
    35 = 38; 36 = 39; 37 = 40; 38 = 41; 39 = 42; 40 = 43; 41 = 44;
    42 = 45; 43 = 46; 44 = 47
}

$braidsRoots = @(
    (Join-Path $env:USERPROFILE "Documents\polyBraids\Presets"),
    (Join-Path $RepoRoot "polyBraids\presets"),
    (Join-Path $RepoRoot "release\presets-stage\polyBraids-presets")
)
$plaitsRoots = @(
    (Join-Path $env:USERPROFILE "Documents\polyPlaits\Presets"),
    (Join-Path $RepoRoot "polyPlaits\presets")
)

function Get-Corpus([string[]]$roots)
{
    $found = [ordered]@{}

    foreach ($root in $roots)
    {
        if (-not (Test-Path -LiteralPath $root))
        {
            continue
        }

        foreach ($file in Get-ChildItem -LiteralPath $root -Filter *.xml -File)
        {
            if (-not $found.Contains($file.Name))
            {
                $found[$file.Name] = $file.FullName
            }
        }
    }

    return $found
}

function Invoke-Migration([string]$source, [string]$destination, [string]$product)
{
    $text = Get-Content -LiteralPath $source -Raw
    $values = [ordered]@{}

    foreach ($match in [regex]::Matches(
                 $text, '<PARAM id="([^"]+)" value="([^"]+)"/>'))
    {
        $values[$match.Groups[1].Value] = [double]::Parse(
            $match.Groups[2].Value,
            [System.Globalization.CultureInfo]::InvariantCulture)
    }

    # Model index: 0..46 Braids, 47..62 Plaits.
    if ($product -eq "Plaits")
    {
        $values["shape"] = [Math]::Min(62.0, [Math]::Max(0.0, $values["shape"] + 47.0))
    }

    # Braids timbre used to be 0..1; KLANG uses -1..1 for both families.
    if ($product -eq "Braids" -and $values.Contains("timbre"))
    {
        $values["timbre"] = [Math]::Max(-1.0, [Math]::Min(1.0,
                                   $values["timbre"] * 2.0 - 1.0))
    }

    # Braids presets carry leftover Plaits-only macros; reset them so a family
    # switch starts neutral.
    if ($product -eq "Braids")
    {
        $values["harmonics"] = 0.0
        $values["morph"] = 0.0
    }

    # Old bipolar noise -> level + noise filter cutoff (1 = open white).
    if ($values.Contains("noise"))
    {
        $oldNoise = $values["noise"]
        $values["noiseLevel"] = [Math]::Min([Math]::Abs($oldNoise), 0.5) * 2.0
        $values["noiseTilt"] = if ($oldNoise -lt 0.0) { 0.55 } else { 1.0 }
        $values.Remove("noise")
    }
    else
    {
        if (-not $values.Contains("noiseLevel")) { $values["noiseLevel"] = 0.0 }
        if (-not $values.Contains("noiseTilt")) { $values["noiseTilt"] = 1.0 }
    }

    # Mod-matrix destinations: only Braids presets use non-None targets.
    if ($product -eq "Braids")
    {
        for ($slot = 1; $slot -le 10; $slot++)
        {
            $key = "mod${slot}Dest"

            if (-not $values.Contains($key))
            {
                continue
            }

            $oldIndex = [int][Math]::Round($values[$key])

            if ($braidsDestMap.ContainsKey($oldIndex))
            {
                $values[$key] = [double]$braidsDestMap[$oldIndex]
            }
            else
            {
                $values[$key] = 0.0
            }
        }
    }

    $presetName = [System.IO.Path]::GetFileName($destination)
    $builder = [System.Text.StringBuilder]::new()
    [void]$builder.AppendLine('<?xml version="1.0" encoding="UTF-8"?>')
    [void]$builder.AppendLine('')
    [void]$builder.AppendLine("<PARAMETERS preset=""$presetName"">")

    foreach ($key in $values.Keys)
    {
        $value = $values[$key].ToString(
            "R", [System.Globalization.CultureInfo]::InvariantCulture)
        [void]$builder.AppendLine("  <PARAM id=""$key"" value=""$value""/>")
    }

    [void]$builder.AppendLine('</PARAMETERS>')

    $directory = [System.IO.Path]::GetDirectoryName($destination)
    [System.IO.Directory]::CreateDirectory($directory) | Out-Null
    [System.IO.File]::WriteAllText(
        $destination, $builder.ToString(), [System.Text.UTF8Encoding]::new($false))
}

$braids = Get-Corpus $braidsRoots
$plaits = Get-Corpus $plaitsRoots

foreach ($name in $braids.Keys)
{
    if ($name -ieq "Init.xml")
    {
        continue
    }

    Invoke-Migration $braids[$name] (Join-Path $OutDir "Braids\$name") "Braids"
}

foreach ($name in $plaits.Keys)
{
    if ($name -ieq "Init.xml")
    {
        continue
    }

    Invoke-Migration $plaits[$name] (Join-Path $OutDir "Plaits\$name") "Plaits"
}

Write-Output ("migrated Braids: " + ($braids.Count - 1))
Write-Output ("migrated Plaits: " + ($plaits.Count - 1))
