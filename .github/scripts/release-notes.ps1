# Extracts the CHANGELOG.md section of one version (French and English parts)
# so that every GitHub release carries its changelog.
param([Parameter(Mandatory)][string]$Version, [Parameter(Mandatory)][string]$Output)
$lines = Get-Content -LiteralPath CHANGELOG.md -Encoding UTF8
$start = -1
for ($i = 0; $i -lt $lines.Count; $i++) {
    if ($lines[$i] -match "^## \[?$([regex]::Escape($Version))\]?") { $start = $i + 1; break }
}
if ($start -lt 0) { throw "Version $Version is missing from CHANGELOG.md" }
$end = $lines.Count
for ($i = $start; $i -lt $lines.Count; $i++) {
    if ($lines[$i] -match '^## ') { $end = $i; break }
}
$lines[$start..($end - 1)] -join "`n" | Set-Content -LiteralPath $Output -Encoding UTF8
