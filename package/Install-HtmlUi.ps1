<#
.SYNOPSIS
  Installs or removes MXB-UI (with MXB TrackTalk and MXB Runtime Fixes) in an MX Bikes installation (Standalone or Steam).
.DESCRIPTION
  INSTALL (default): copies the ZIP's "plugins" folder into <game>\plugins\ - mxb_htmlui.dlo + mxb_htmlui_data\ (MXB-UI),
  mxb_tracktalk.dlo + mxb_tracktalk_data\ (MXB TrackTalk) and mxb_fixes.dlo (MXB Runtime Fixes). Nothing else in the game folder is
  touched. The game's own graphics are NOT in the ZIP: MXB-UI makes them from your own ui.pkz at the first start.
  A game in a protected folder (C:\Program Files ...) needs administrator rights for the copy: Windows asks (UAC) - this script is the
  only part of MXB-UI that ever asks; the plugins themselves never do.
  UNINSTALL (-Uninstall): removes all three plugins and their data folders from the game folder, and MXB-UI's / TrackTalk's caches in
  %LOCALAPPDATA% (logs, browser profiles, installed updates). Your settings stay unless you add -RemoveSettings:
  Documents\PiBoSo\MX Bikes\mxb-ui (settings, favourites ..., server history, Spotify login), \tracktalk (settings), and the
  folders music and downloads are then removed as well (music and downloads only when empty).
  MX Bikes must be closed.
.EXAMPLE
  .\Install-HtmlUi.ps1                          # every detected installation (Standalone default folder + Steam)
  .\Install-HtmlUi.ps1 -GameDir "D:\Games\MX Bikes"
  .\Install-HtmlUi.ps1 -Uninstall               # remove the plugins, keep your settings
  .\Install-HtmlUi.ps1 -Uninstall -RemoveSettings
#>
[CmdletBinding()]
param([string[]]$GameDir = @(), [switch]$Uninstall, [switch]$RemoveSettings, [switch]$Elevated)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot

function Find-Games {
    $list = @('C:\Program Files\MX Bikes', 'C:\Program Files (x86)\MX Bikes')
    $st = Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 655500' -ErrorAction SilentlyContinue
    if ($st -and $st.PSObject.Properties['InstallLocation'] -and $st.InstallLocation) { $list += [string]$st.InstallLocation }
    $list | Where-Object { Test-Path -LiteralPath (Join-Path $_ 'mxbikes.exe') } | Select-Object -Unique
}
# Windows compatibility mode for mxbikes.exe (e.g. "Windows 7", sometimes set by another plugin): the HTML interface
# cannot run in it. Warn with the fix.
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
function Remove-IfOurs([string]$path, [string]$marker) {   # a folder is removed only if it holds the file that proves it is ours
    if ((Test-Path -LiteralPath $path) -and (Test-Path -LiteralPath (Join-Path $path $marker))) { Remove-Item -LiteralPath $path -Recurse -Force; "  removed $path" }
}

$games = if ($GameDir) { $GameDir } else { @(Find-Games) }
$games = @($games | Where-Object { Test-Path -LiteralPath (Join-Path $_ 'mxbikes.exe') })
if (-not $games) { throw 'No MX Bikes installation found. Run again with -GameDir "<folder that contains mxbikes.exe>".' }
if (-not $Uninstall -and -not (Test-Path -LiteralPath (Join-Path $here 'plugins\mxb_htmlui.dlo'))) { throw 'The "plugins" folder of the download is not next to this script.' }

try {
    foreach ($game in $games) {
        $running = Get-Process -Name mxbikes -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($game, [StringComparison]::OrdinalIgnoreCase) }
        if ($running) { throw "MX Bikes is running ($game). Please close it first." }
        $plug = Join-Path $game 'plugins'
        if ($Uninstall) {
            "Removing from $game"
            foreach ($n in 'mxb_htmlui.dlo', 'mxb_tracktalk.dlo', 'mxb_fixes.dlo') {
                foreach ($f in @($n, "$n.old")) { $p = Join-Path $plug $f; if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Force; "  removed $p" } }
            }
            Remove-IfOurs (Join-Path $plug 'mxb_htmlui_data') 'WebView2Loader.dll'
            Remove-IfOurs (Join-Path $plug 'mxb-ui_data') 'WebView2Loader.dll'      # (older name)
            Remove-IfOurs (Join-Path $plug 'htmlui') 'WebView2Loader.dll'           # (oldest name)
            Remove-IfOurs (Join-Path $plug 'mxb_tracktalk_data') 'tracktalk_core.dll'
            Remove-IfOurs (Join-Path $plug 'tracktalk_data') 'tracktalk_core.dll'   # (older name)
            Remove-IfOurs (Join-Path $plug 'mxb_fixes') 'mxb_fixes.ini'             # (the fixes' config and logs)
            continue
        }
        New-Item -ItemType Directory -Force -Path $plug | Out-Null
        Copy-Item -Path (Join-Path $here 'plugins\*') -Destination $plug -Recurse -Force
        foreach ($n in 'mxb_htmlui.dlo', 'mxb_tracktalk.dlo', 'mxb_fixes.dlo') { Unblock-File -LiteralPath (Join-Path $plug $n) -ErrorAction SilentlyContinue }
        foreach ($n in 'mxb_htmlui_data', 'mxb_tracktalk_data') { Get-ChildItem -LiteralPath (Join-Path $plug $n) -Recurse -File -ErrorAction SilentlyContinue | Unblock-File -ErrorAction SilentlyContinue }
        "Installed into $game  (choose the theme in the game: Settings > Interface; switch to the classic menus: F9)"
        Test-CompatMode $game
    }
    if ($Uninstall) {
        # what MXB-UI / TrackTalk left outside the game folder: caches, logs, browser profiles, installed updates (nothing of yours)
        foreach ($d in (Join-Path $env:LOCALAPPDATA 'MXBikesHtmlUI'), (Join-Path $env:LOCALAPPDATA 'MXBTrackTalk')) {
            if (Test-Path -LiteralPath $d) { Remove-Item -LiteralPath $d -Recurse -Force -ErrorAction SilentlyContinue; "  removed $d" }
        }
        $save = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'PiBoSo\MX Bikes'
        $mine = @('mxb-ui', 'tracktalk') | ForEach-Object { Join-Path $save $_ } | Where-Object { Test-Path -LiteralPath $_ }
        if ($RemoveSettings) {
            foreach ($d in $mine) { Remove-Item -LiteralPath $d -Recurse -Force; "  removed $d" }
            foreach ($n in 'music', 'downloads') { $d = Join-Path $save $n; if ((Test-Path -LiteralPath $d) -and -not (Get-ChildItem -LiteralPath $d -Force)) { Remove-Item -LiteralPath $d -Force; "  removed (empty) $d" } }
        } elseif ($mine) {
            ''; 'Your settings stay (run again with -RemoveSettings to delete them as well):'
            $mine | ForEach-Object { "  $_" }
            "  $(Join-Path $save 'music') and $(Join-Path $save 'downloads') hold your own files - never removed"
        }
    }
} catch [System.UnauthorizedAccessException] {
    if ($Elevated) { throw }
    # a game in a protected folder: Windows asks once (UAC), the same command runs again as administrator
    $a = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$PSCommandPath`"", '-Elevated')
    if ($GameDir) { $a += '-GameDir'; $a += ($GameDir | ForEach-Object { "`"$_`"" }) -join ',' }
    if ($Uninstall) { $a += '-Uninstall' }
    if ($RemoveSettings) { $a += '-RemoveSettings' }
    Write-Host 'The game folder is protected - Windows will ask for administrator rights.'
    $p = Start-Process powershell -Verb RunAs -ArgumentList $a -Wait -PassThru
    exit $p.ExitCode
}
if ($Elevated) { Read-Host 'Done - press Enter to close this window' | Out-Null }
