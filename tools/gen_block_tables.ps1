# Regenerates src/block_tables.inc from a Bedrock legacy id list and a
# Java-to-Bedrock conversion table.
#
#   powershell -ExecutionPolicy Bypass -File tools\gen_block_tables.ps1
#
# -BlockIdJson : array of {id, data, name} legacy Bedrock runtime ids (0..255).
# -BlocksJson  : MCCToolChest-style array of {Key, Value:{bedrock, java, name}}.
# Numeric placeholder names ("217") are replaced when BlocksJson has a real name.

param(
    [string]$BlockIdJson = "C:\Users\Max\Documents\GitHub\MCCToolChestPE\Modified\support\BlockID.json",
    [string]$BlocksJson = "C:\Users\Max\Documents\GitHub\MCCToolChestPE\Modified\support\blocks.json",
    [string]$OutFile = ""
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
if (-not $OutFile) { $OutFile = Join-Path $root "src\block_tables.inc" }

function Strip-Mc([string]$n) {
    if ($null -eq $n) { return $null }
    if ($n.StartsWith("minecraft:")) { return $n.Substring(10) }
    return $n
}
function Is-NumericName([string]$n) {
    return $n -match '^\d+$'
}

$pocket = New-Object string[] 256
$idRows = Get-Content -Raw -Encoding UTF8 $BlockIdJson | ConvertFrom-Json
foreach ($row in $idRows) {
    if ($null -eq $row.id) { continue }
    $id = [int]$row.id
    if ($id -lt 0 -or $id -gt 255) { continue }
    if ([int]$row.data -ne 0) { continue }
    $pocket[$id] = Strip-Mc ([string]$row.name)
}

$conv = Get-Content -Raw -Encoding UTF8 $BlocksJson | ConvertFrom-Json
$beNames = @{}
foreach ($e in $conv) {
    $b = $e.Value.bedrock
    if ($null -eq $b -or $null -eq $b.id) { continue }
    $id = [int]$b.id
    if ($id -lt 0 -or $id -gt 255) { continue }
    $name = Strip-Mc ([string]$b.name)
    if (-not $name -or (Is-NumericName $name)) { continue }
    if (-not $beNames.ContainsKey($id)) { $beNames[$id] = @{} }
    if (-not $beNames[$id].ContainsKey($name)) { $beNames[$id][$name] = 0 }
    $beNames[$id][$name]++
}
foreach ($id in 0..255) {
    $cur = $pocket[$id]
    $replace = (-not $cur) -or (Is-NumericName $cur)
    if ($replace -and $beNames.ContainsKey($id)) {
        $best = $null
        $bestN = -1
        foreach ($k in $beNames[$id].Keys) {
            if ($beNames[$id][$k] -gt $bestN) { $bestN = $beNames[$id][$k]; $best = $k }
        }
        $pocket[$id] = $best
    }
    if ($pocket[$id] -and (Is-NumericName $pocket[$id])) { $pocket[$id] = $null }
}

# javaId*16+data -> list of candidates
$slots = @{}
foreach ($e in $conv) {
    $b = $e.Value.bedrock
    $j = $e.Value.java
    if ($null -eq $b -or $null -eq $j) { continue }
    if ($null -eq $j.id -or $null -eq $j.data) { continue }
    if ($null -eq $b.name -or $null -eq $b.data) { continue }
    $jid = [int]$j.id
    $jd = [int]$j.data
    if ($jid -lt 0 -or $jid -gt 255) { continue }
    if ($jd -lt 0 -or $jd -gt 15) { continue }
    $bd = [int]$b.data
    if ($bd -lt 0 -or $bd -gt 255) { continue }
    $bn = Strip-Mc ([string]$b.name)
    if (-not $bn -or (Is-NumericName $bn)) { continue }
    $key = $jid * 16 + $jd
    $bid = 9999
    if ($null -ne $b.id) { $bid = [int]$b.id }
    if (-not $slots.ContainsKey($key)) { $slots[$key] = @() }
    $slots[$key] += [pscustomobject]@{ Name = $bn; Data = $bd; BeId = $bid }
}

function Pick-Candidate($list) {
    $best = $null
    foreach ($c in $list) {
        if ($null -eq $best) { $best = $c; continue }
        $cLegacy = ($c.BeId -ge 0 -and $c.BeId -le 255)
        $bLegacy = ($best.BeId -ge 0 -and $best.BeId -le 255)
        if ($cLegacy -and -not $bLegacy) { $best = $c; continue }
        if ($cLegacy -eq $bLegacy -and $c.BeId -lt $best.BeId) { $best = $c; continue }
        if ($c.BeId -eq $best.BeId -and $c.Data -lt $best.Data) { $best = $c }
    }
    return $best
}

$alphaExact = New-Object object[] 4096
for ($i = 0; $i -lt 4096; $i++) { $alphaExact[$i] = $null }
foreach ($key in $slots.Keys) {
    $alphaExact[$key] = Pick-Candidate $slots[$key]
}

# Fallback legacy name: bedrock id equals java id.
$fallback = New-Object string[] 256
foreach ($e in $conv) {
    $b = $e.Value.bedrock
    $j = $e.Value.java
    if ($null -eq $b -or $null -eq $j -or $null -eq $b.id -or $null -eq $j.id) { continue }
    if ([int]$b.id -ne [int]$j.id) { continue }
    $id = [int]$j.id
    if ($id -lt 0 -or $id -gt 255) { continue }
    $bn = Strip-Mc ([string]$b.name)
    if (-not $bn -or (Is-NumericName $bn)) { continue }
    if (-not $fallback[$id]) { $fallback[$id] = $bn }
}

$names = New-Object System.Collections.Generic.List[string]
$nameIndex = @{}
function Index-OfName([string]$n) {
    if ($nameIndex.ContainsKey($n)) { return [int]$nameIndex[$n] }
    $i = $names.Count
    $names.Add($n) | Out-Null
    $nameIndex[$n] = $i
    return $i
}
foreach ($n in $pocket) { if ($n) { Index-OfName $n | Out-Null } }
foreach ($s in $alphaExact) { if ($s) { Index-OfName $s.Name | Out-Null } }
foreach ($n in $fallback) { if ($n) { Index-OfName $n | Out-Null } }

$sb = New-Object System.Text.StringBuilder
[void]$sb.AppendLine("/* Generated by tools/gen_block_tables.ps1. Do not edit by hand. */")
[void]$sb.AppendLine("/* Pocket names: legacy Bedrock block id -> command name. nullptr = unmapped. */")
[void]$sb.AppendLine("static const char* const kPocketNames[256] = {")
for ($id = 0; $id -lt 256; $id++) {
    $n = $pocket[$id]
    if ($n) { [void]$sb.AppendLine("    `"$n`",") }
    else { [void]$sb.AppendLine("    nullptr,") }
}
[void]$sb.AppendLine("};")
[void]$sb.AppendLine("")
[void]$sb.AppendLine("static const char* const kNames[] = {")
foreach ($n in $names) { [void]$sb.AppendLine("    `"$n`",") }
[void]$sb.AppendLine("};")
[void]$sb.AppendLine("static const int kNameCount = $($names.Count);")
[void]$sb.AppendLine("")
[void]$sb.AppendLine("/* Alpha: index = javaId * 16 + (data & 15). name == 0xFFFF means no exact row. */")
[void]$sb.AppendLine("struct AlphaSlot { unsigned short name; unsigned char data; };")
[void]$sb.AppendLine("static const AlphaSlot kAlphaExact[4096] = {")
for ($i = 0; $i -lt 4096; $i++) {
    $s = $alphaExact[$i]
    if ($s) {
        $ni = Index-OfName $s.Name
        [void]$sb.AppendLine("    { $ni, $($s.Data) },")
    } else {
        [void]$sb.AppendLine("    { 0xFFFF, 0 },")
    }
}
[void]$sb.AppendLine("};")
[void]$sb.AppendLine("")
[void]$sb.AppendLine("/* Fallback when the exact Java data value is absent but the id is the same on both editions. */")
[void]$sb.AppendLine("static const unsigned short kAlphaFallback[256] = {")
for ($id = 0; $id -lt 256; $id++) {
    $n = $fallback[$id]
    if ($n) {
        $ni = Index-OfName $n
        [void]$sb.AppendLine("    $ni,")
    } else {
        [void]$sb.AppendLine("    0xFFFF,")
    }
}
[void]$sb.AppendLine("};")

$utf8 = New-Object System.Text.UTF8Encoding $false
[System.IO.File]::WriteAllText($OutFile, $sb.ToString(), $utf8)

function Show-Map($label, $name, $data) {
    Write-Host ("{0}: {1} data {2}" -f $label, $name, $data)
}
$missing = @()
for ($id = 0; $id -lt 256; $id++) { if (-not $pocket[$id]) { $missing += $id } }
Write-Host ("unmapped pocket ids: {0}" -f ($missing -join ", "))
Write-Host "Wrote $OutFile"
Write-Host ("pocket names {0}/256, shared strings {1}, exact alpha rows {2}" -f `
    (@($pocket | Where-Object { $_ }).Count), $names.Count, (@($alphaExact | Where-Object { $_ }).Count))
Show-Map "pocket 137" $pocket[137] 0
Show-Map "pocket 95" $pocket[95] 0
Show-Map "pocket 217" $pocket[217] 0
Show-Map "pocket 36" $pocket[36] 0
Show-Map "pocket 188" $pocket[188] 0
Show-Map "pocket 251" $pocket[251] 0
$s = $alphaExact[137 * 16 + 0]
Show-Map "alpha 137:0" $(if ($s) { $s.Name } else { "-" }) $(if ($s) { $s.Data } else { "-" })
$s = $alphaExact[126 * 16 + 0]
Show-Map "alpha 126:0" $(if ($s) { $s.Name } else { "-" }) $(if ($s) { $s.Data } else { "-" })
$s = $alphaExact[44 * 16 + 7]
Show-Map "alpha 44:7" $(if ($s) { $s.Name } else { "-" }) $(if ($s) { $s.Data } else { "-" })
$s = $alphaExact[95 * 16 + 0]
Show-Map "alpha 95:0" $(if ($s) { $s.Name } else { "-" }) $(if ($s) { $s.Data } else { "-" })
$s = $alphaExact[217 * 16 + 0]
Show-Map "alpha 217:0" $(if ($s) { $s.Name } else { "-" }) $(if ($s) { $s.Data } else { "-" })
Write-Host ("fallback 137 = {0}" -f $fallback[137])
Write-Host ("fallback 35 = {0}" -f $fallback[35])
