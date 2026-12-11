<#
.SYNOPSIS
  Installs MXB-UI into an MX Bikes installation (Standalone or Steam).
.DESCRIPTION
  Copies plugins\mxb_htmlui.dlo and plugins\mxb_htmlui_data\ into the game folder (an older plugins\htmlui\ is replaced). The original UI graphics and fonts are
  included in the package (web\img\, property of PiBoSo). With -FromGame they are converted again from the game's own
  ui.pkz instead (only needed if a future game version changes its UI graphics).
  An existing htmlui.ini keeps its values (new keys and pages of this version are added). MX Bikes must be closed.
.EXAMPLE
  .\Install-HtmlUi.ps1                      # all detected installations (Standalone default folder + Steam)
  .\Install-HtmlUi.ps1 -GameDir "D:\Games\MX Bikes"
  .\Install-HtmlUi.ps1 -FromGame            # graphics from this game's ui.pkz instead of the included ones
  .\Install-HtmlUi.ps1 -Uninstall
#>
[CmdletBinding()]
param([string[]]$GameDir = @(), [switch]$Uninstall, [switch]$FromGame)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot

function Find-Games {
    $list = @('C:\Program Files\MX Bikes', 'C:\Program Files (x86)\MX Bikes')
    $st = Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 655500' -ErrorAction SilentlyContinue
    if ($st -and $st.PSObject.Properties['InstallLocation'] -and $st.InstallLocation) { $list += [string]$st.InstallLocation }
    $list | Where-Object { Test-Path -LiteralPath (Join-Path $_ 'mxbikes.exe') } | Select-Object -Unique
}

# An existing htmlui.ini keeps the player's values; keys new in this version are added, and "pages" gets the pages
# this version handles in addition to the ones listed there (otherwise e.g. Settings in the pit stayed classic).
function Update-Ini([string]$path, [string]$newPath) {
    $cur = [Collections.Generic.List[string]](Get-Content -LiteralPath $path)
    $changed = @()
    foreach ($line in (Get-Content -LiteralPath $newPath)) {
        if ($line -notmatch '^\s*([A-Za-z_]+)\s*=(.*)$') { continue }
        $k = $Matches[1]; $v = $Matches[2].Trim()
        $i = -1; for ($j = 0; $j -lt $cur.Count; $j++) { if ($cur[$j] -match "^\s*$k\s*=") { $i = $j; break } }
        if ($i -lt 0) { $cur.Add("$k=$v"); $changed += $k; continue }
        if ($k -eq 'pages') {
            $have = @(($cur[$i] -replace '^\s*pages\s*=', '').Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ })
            if ($have -contains '*') { continue }
            $add = @($v.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ -and $have -notcontains $_ })
            if ($add) { $cur[$i] = 'pages=' + (($have + $add) -join ','); $changed += 'pages (+' + ($add -join ',') + ')' }
        }
    }
    if ($changed) { Set-Content -LiteralPath $path -Value $cur -Encoding ASCII; "  htmlui.ini kept, updated: $($changed -join '; ')" }
}
# Windows compatibility mode for mxbikes.exe (e.g. "Windows 7", sometimes set by another plugin): the HTML interface
# cannot run in it (WebView2 refuses its display layer; the game then keeps its classic menus). Warn with the fix.
function Test-CompatMode([string]$game) {
    $exe = Join-Path $game 'mxbikes.exe'
    foreach ($hive in 'HKCU', 'HKLM') {
        $k = "${hive}:\Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers"
        $v = (Get-ItemProperty -LiteralPath $k -ErrorAction SilentlyContinue).PSObject.Properties | Where-Object { $_.Name -ieq $exe }
        if ($v -and $v.Value -match 'WIN\d|VISTA|XP') {
            "  WARNING: Windows compatibility mode '$($v.Value.Trim())' is set for $exe ($hive). MXB-UI cannot run in it."
            "           Turn it off: right-click mxbikes.exe > Properties > Compatibility (and 'Change settings for all users')."
        }
    }
}
$games = if ($GameDir) { $GameDir } else { @(Find-Games) }
$games = @($games | Where-Object { Test-Path -LiteralPath (Join-Path $_ 'mxbikes.exe') })
if (-not $games) { throw 'No MX Bikes installation found. Run again with -GameDir "<folder that contains mxbikes.exe>".' }

foreach ($game in $games) {
    $running = Get-Process -Name mxbikes -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($game, [StringComparison]::OrdinalIgnoreCase) }
    if ($running) { throw "MX Bikes is running ($game). Please close it first." }
    $plug = Join-Path $game 'plugins'; $assets = Join-Path $plug 'mxb_htmlui_data'; $old = Join-Path $plug 'htmlui'   # old folder name
    if ($Uninstall) {
        Remove-Item -LiteralPath (Join-Path $plug 'mxb_htmlui.dlo') -Force -ErrorAction SilentlyContinue
        foreach ($d in @($assets, $old)) { if (Test-Path -LiteralPath (Join-Path $d 'WebView2Loader.dll')) { Remove-Item -LiteralPath $d -Recurse -Force } }
        $upd = Join-Path $env:LOCALAPPDATA 'MXBikesHtmlUI\versions'   # updates installed in the game (this Windows user)
        if (Test-Path -LiteralPath $upd) { Remove-Item -LiteralPath $upd -Recurse -Force -ErrorAction SilentlyContinue }
        "Removed from $game"
        continue
    }
    New-Item -ItemType Directory -Force -Path $assets | Out-Null
    if (Test-Path -LiteralPath (Join-Path $old 'WebView2Loader.dll')) {   # update from the old folder name: keep its htmlui.ini, remove it
        if ((Test-Path -LiteralPath (Join-Path $old 'htmlui.ini')) -and -not (Test-Path -LiteralPath (Join-Path $assets 'htmlui.ini'))) { Copy-Item -LiteralPath (Join-Path $old 'htmlui.ini') -Destination $assets }
        Remove-Item -LiteralPath $old -Recurse -Force
    }
    $hadIni = Test-Path -LiteralPath (Join-Path $assets 'htmlui.ini')
    Get-ChildItem -LiteralPath (Join-Path $here 'plugins\mxb_htmlui_data') | Where-Object { -not ($hadIni -and $_.Name -eq 'htmlui.ini') } |
        ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination $assets -Recurse -Force }
    if ($hadIni) { Update-Ini (Join-Path $assets 'htmlui.ini') (Join-Path $here 'plugins\mxb_htmlui_data\htmlui.ini') }
    Copy-Item -LiteralPath (Join-Path $here 'plugins\mxb_htmlui.dlo') -Destination $plug -Force
    Get-ChildItem -LiteralPath $assets -Recurse -File | Unblock-File -ErrorAction SilentlyContinue
    Unblock-File -LiteralPath (Join-Path $plug 'mxb_htmlui.dlo') -ErrorAction SilentlyContinue
    if ($FromGame) {
        try { & (Join-Path $here 'tools\Convert-MxbUiAssets.ps1') -Game $game -Out (Join-Path $assets 'web\img') | Out-Null; "Graphics converted from $game\ui.pkz" }
        catch { "Conversion failed ($($_.Exception.Message)) - the included graphics are used" }
    }
    "Installed into $game  (choose the theme in the game: Settings > Menus; toggle in game: F9)"
    Test-CompatMode $game
}
