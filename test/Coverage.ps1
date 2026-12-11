<#
.SYNOPSIS
  Which dialogs of the templates (themes\original\dialogs) have already run live through the HTML UI?
  Evaluates all recorded states (live\*-state.json with active=true).
#>
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$seen = @{}
Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot 'live') -Filter '*-state.json' | ForEach-Object {
    try { $s = Get-Content -LiteralPath $_.FullName -Raw | ConvertFrom-Json } catch { return }
    if (-not $s.active) { return }
    foreach ($d in @($s.dialogs | Where-Object { $_.visible })) { $seen[$d.name.ToLower()] = $_.Name }
}
$idx = Get-Content -LiteralPath (Join-Path $PSScriptRoot '..\web\themes\original\dialogs\index.json') -Raw | ConvertFrom-Json
$all = $idx.PSObject.Properties | ForEach-Object { [pscustomobject]@{ Name = $_.Name; File = $_.Value } }
"seen live: $(@($all | Where-Object { $seen[$_.Name] }).Count) of $($all.Count) dialogs"
$all | Group-Object File | Sort-Object Name | ForEach-Object {
    $miss = @($_.Group | Where-Object { -not $seen[$_.Name] } | ForEach-Object Name)
    "{0,-20} {1,2}/{2,2}  open: {3}" -f $_.Name, ($_.Count - $miss.Count), $_.Count, ($miss -join ' ')
}
