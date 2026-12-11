<#
.SYNOPSIS
  Complete live test pass over all reachable areas of the game, per theme.
  For "original" with pixel comparison against the native UI (-Compare). Multiplayer ONLY via Race > Local (own LAN server).
  Result: test\live\pass-<theme>-<area>-*.png/state.json and a summary test\live\pass-summary.txt
.EXAMPLE
  .\Run-FullPass.ps1 -Themes original,original-mxbui,dark-mxbui
#>
param([string[]]$Themes = @('original', 'original-mxbui', 'dark-mxbui'), [string[]]$Areas = @())
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$t = $PSScriptRoot; $log = Join-Path $env:LOCALAPPDATA 'MXBikesHtmlUI\htmlui.log'
$summary = Join-Path $t 'live\pass-summary.txt'

# Area -> start button in the main menu + steps (see Live-Explore.ps1). Never "World".
$plan = [ordered]@{
    menu     = @{ Open = ''; Steps = @('id_profiles', 'ID_DONE', 'ID_BIKE', 'ID_INFO', 'ID_BACK', 'ID_DONE', 'ID_BESTLAPS', 'ID_CATEGORY:B2', 'ID_BACK', 'id_viewreplays', 'ID_BACK', 'id_exit', 'ID_NO') }
    settings = @{ Open = 'id_settings'; Steps = @('id_input_tab', 'ID_INPUT2_TAB', 'ID_INPUT3_TAB', 'id_gfx_tab', 'ID_ANTIALIAS:B2', 'id_bikesshadow', 'ID_SCREENRATIO', 'OPT:2', 'id_misc_tab', 'id_others_tab', 'id_done') }
    testing  = @{ Open = 'id_testing'; Steps = @('ID_BIKECHOOSE', 'ID_BACK', 'ID_START', 'wait:20', 'ID_LAPS', 'ID_TRACKINFO', 'ID_TRAINER', 'ID_EVENTINFO', 'ID_GARAGE', 'ID_SUSPENSIONS_TAB', 'ID_DRIVETRAIN_TAB', 'ID_OTHERS_TAB', 'ID_NOTES', 'ID_CANCEL', 'ID_DONE', 'ID_REPLAY', 'wait:6', 'ID_INFO', 'ID_DONE', 'ID_START', 'wait:15') }
    lanrace  = @{ Open = 'ID_MULTIPLAYER'; Steps = @('ID_LOCAL', 'ID_HOST', 'ID_CONTINUE', 'wait:2', 'ID_QUICKRACE', 'ID_START', 'wait:25', 'ID_CHAT', 'ID_CLIENTS', 'ID_RESULTS', 'ID_EVENTINFO', 'ID_TRACKINFO', 'ID_ADMIN', 'wait:2', 'ID_WARMUPSTART', 'wait:6', 'ID_RACE1START', 'wait:8', 'ID_RESULTS', 'ID_TOTRACK', 'wait:15', 'key:27', 'wait:3') }
}
if ($Areas) { foreach ($k in @($plan.Keys)) { if ($Areas -notcontains $k) { $plan.Remove($k) } } }

"Pass $(Get-Date -Format 'dd.MM.yyyy HH:mm')" | Set-Content $summary -Encoding UTF8
foreach ($th in $Themes) {
    foreach ($area in $plan.Keys) {
        $p = $plan[$area]; $prefix = "pass-$th-$area"
        Get-ChildItem (Join-Path $t 'live') -Filter "$prefix-*" -ErrorAction SilentlyContinue | Remove-Item
        $args2 = @{ Pages = '*'; Open = $p.Open; Steps = $p.Steps; Prefix = $prefix; Res = '528x297'; Theme = $(if ($th -eq 'original') { '' } else { $th }) }
        if ($th -eq 'original') { $args2.Compare = $true }
        $out = & (Join-Path $t 'Live-Explore.ps1') @args2 2>&1 | ForEach-Object { "$_" }
        $clicks = @($out | Where-Object { $_ -match '^\s+Click ' }).Count
        $missing = @($out | Where-Object { $_ -match 'no position' } | ForEach-Object { ($_ -replace '.*no position for\s*', '').Trim(' )') })
        $jsErr = @(Select-String -LiteralPath $log -Pattern 'JS error|TypeError|ReferenceError|SyntaxError' -ErrorAction SilentlyContinue).Count
        $rejected = @(Select-String -LiteralPath $log -Pattern 'rejected|not possible' -ErrorAction SilentlyContinue | ForEach-Object { $_.Line -replace '^\S+\s+', '' })
        $diff = @($out | Where-Object { $_ -match 'Compare' } | ForEach-Object { ($_ -replace '.*Compare\s+', '').Trim() })
        $line = "{0,-18} {1,-9} clicks {2,2}  JS errors {3}  no position: {4}  rejected: {5}" -f $th, $area, $clicks, $jsErr, ($missing -join ','), $rejected.Count
        $line | Add-Content $summary -Encoding UTF8; $line
        if ($rejected) { $rejected | Select-Object -Unique | ForEach-Object { "      $_" } | Add-Content $summary -Encoding UTF8 }
        if ($diff) { "      Pixel comparison: " + ($diff -join ' | ') | Add-Content $summary -Encoding UTF8 }
    }
}
& (Join-Path $t 'Coverage.ps1') | Select-Object -First 1 | Add-Content $summary -Encoding UTF8
