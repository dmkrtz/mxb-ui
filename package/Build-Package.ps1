<#
.SYNOPSIS
  Builds the downloadable package (playable plugin + installer) into the docs website.
  The original game graphics and fonts (converted from ui.pkz, property of PiBoSo) are included, so the standard theme
  works right after unpacking. Source: the converted assets of an installed game (-Assets, default: Standalone, then Steam).
.EXAMPLE
  .\package\Build-Package.ps1            # -> <siteRoot>\download\mxb-htmlui-<date>.zip (+ mxb-htmlui-latest.zip)
#>
param([string]$Out = '', [string]$Assets = '', [string]$Notes = '', [switch]$NoUpdate, [ValidateSet('preview', 'stable')][string]$Channel = 'preview')
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
. (Join-Path $root 'tools\LocalSettings.ps1')
if (-not $Out) { $Out = Join-Path (Get-LocalSetting siteRoot) 'download' }
if ($Out -eq 'download') { throw 'set the local setting siteRoot (local.settings.json) or pass -Out' }
# the update prompt in the game shows these notes (a short changelog, one or two lines): an update without them is not built
if (-not $NoUpdate -and -not $Notes.Trim()) { throw 'pass -Notes "<short changelog for the update prompt>" (shown in the game when the update is offered)' }
$dist = Join-Path $root 'dist\plugins'
if (-not (Test-Path -LiteralPath (Join-Path $dist 'mxb_htmlui.dlo'))) { throw 'Plugin not built: run build.ps1 first' }
$sig = Get-AuthenticodeSignature -LiteralPath (Join-Path $dist 'mxb_htmlui_data\WebView2Loader.dll')
if ($sig.Status -ne 'Valid' -or $sig.SignerCertificate.Subject -notlike 'CN=Microsoft Corporation*') { throw 'WebView2Loader.dll is not validly signed by Microsoft' }
if (-not $Assets) {
    $Assets = @('C:\Program Files\MX Bikes\plugins\mxb_htmlui_data\web\img', 'C:\Program Files (x86)\Steam\steamapps\common\MX Bikes\plugins\mxb_htmlui_data\web\img', 'C:\Program Files\MX Bikes\plugins\htmlui\web\img', 'C:\Program Files (x86)\Steam\steamapps\common\MX Bikes\plugins\htmlui\web\img') |
        Where-Object { Test-Path -LiteralPath (Join-Path $_ 'ui\button1.png') } | Select-Object -First 1
}
if (-not $Assets -or -not (Test-Path -LiteralPath (Join-Path $Assets 'ui\button1.png'))) { throw 'Converted game assets not found: install the plugin into a game once or pass -Assets <...\web\img>' }
$stage = Join-Path ([IO.Path]::GetTempPath()) ('mxbui-pkg-' + [guid]::NewGuid().ToString('N'))
try {
    # (the download holds only the "plugins" folder - extracted into the game folder it is installed; no installer,
    # no tools; the SDK for plugin authors is its own download, mxb-ui-sdk.zip)
    New-Item -ItemType Directory -Force -Path (Join-Path $stage 'plugins') | Out-Null
    Copy-Item -LiteralPath (Join-Path $dist 'mxb_htmlui.dlo') -Destination (Join-Path $stage 'plugins')
    Copy-Item -LiteralPath (Join-Path $dist 'mxb_htmlui_data') -Destination (Join-Path $stage 'plugins') -Recurse
# MXB Runtime Fixes: a plugin of its own, in the same download
if (Test-Path -LiteralPath (Join-Path $dist 'mxb_fixes.dlo')) { Copy-Item -LiteralPath (Join-Path $dist 'mxb_fixes.dlo') -Destination (Join-Path $stage 'plugins') }
# Proximity Voice: a plugin of its own, in the same download (experimental)
if (Test-Path -LiteralPath (Join-Path $dist 'mxb_tracktalk.dlo')) {
    Copy-Item -LiteralPath (Join-Path $dist 'mxb_tracktalk.dlo') -Destination (Join-Path $stage 'plugins')
    Copy-Item -LiteralPath (Join-Path $dist 'mxb_tracktalk_data') -Destination (Join-Path $stage 'plugins') -Recurse
}
    $img = Join-Path $stage 'plugins\mxb_htmlui_data\web\img'
    if (Test-Path -LiteralPath $img) { Remove-Item -LiteralPath $img -Recurse -Force }
    Copy-Item -LiteralPath $Assets -Destination $img -Recurse   # original graphics/fonts (property of PiBoSo), see README
    if (-not (Test-Path -LiteralPath (Join-Path $img 'fonts\main.otf'))) { Write-Warning 'No vector fonts (fonts\*.otf) in the assets - run Deploy.ps1 first; the bitmap fonts are used' }
    $n = @(Get-ChildItem -LiteralPath (Join-Path $img 'ui') -Filter *.png).Count
    if ($n -lt 100) { throw "Only $n sprites in $Assets - incomplete conversion?" }
    "Game assets: $n sprites from $Assets"
    Get-ChildItem -LiteralPath (Join-Path $stage 'plugins\mxb_htmlui_data\web') -Filter '_preview*' -ErrorAction SilentlyContinue | Remove-Item -Force
    # web\preview: backgrounds of the browser preview / UI editor only (body.preview) - the game never shows them
    Remove-Item -LiteralPath (Join-Path $stage 'plugins\mxb_htmlui_data\web\preview') -Recurse -Force -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force -Path $Out | Out-Null
    # for plugin authors (separate download): the settings interface (page "Plugins") and the example plugin
    $sdkStage = Join-Path ([IO.Path]::GetTempPath()) ('mxbui-sdk-' + [guid]::NewGuid().ToString('N'))
    try {
        New-Item -ItemType Directory -Force -Path $sdkStage | Out-Null
        Copy-Item -LiteralPath (Join-Path $root 'src\mxbui_plugin_api.h'), (Join-Path $root 'examples\settings-plugin\mxbui_example.c'), (Join-Path $root 'examples\settings-plugin\mxbui_example.dlo') -Destination $sdkStage
        $sdkZip = Join-Path $Out 'mxb-ui-sdk.zip'
        if (Test-Path -LiteralPath $sdkZip) { Remove-Item -LiteralPath $sdkZip }
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        [IO.Compression.ZipFile]::CreateFromDirectory($sdkStage, $sdkZip, 'Optimal', $false)
        Get-Item -LiteralPath $sdkZip | Select-Object Name, Length
    } finally { Remove-Item -LiteralPath $sdkStage -Recurse -Force -ErrorAction SilentlyContinue }
    $name = 'mxb-htmlui-' + (Get-Date -Format 'yyyy.MM.dd') + '.zip'
    $zip = Join-Path $Out $name
    if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.Compression.ZipFile]::CreateFromDirectory($stage, $zip, 'Optimal', $false)
    Copy-Item -LiteralPath $zip -Destination (Join-Path $Out 'mxb-htmlui-latest.zip') -Force
    $h = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLower()
    "$h  $name" | Set-Content (Join-Path $Out 'SHA256SUMS.txt') -Encoding ASCII
    Get-Item -LiteralPath $zip | Select-Object Name, Length
    "SHA256 $h"
    # update for installed copies (hot reload in the game): core + web\ without the game graphics (each installation
    # has its own, the core takes them over), signed: update.json + update.json.sig (tools\Sign-Update.ps1)
    if (-not $NoUpdate) {
        $ver = (Get-Content -LiteralPath (Join-Path $dist 'mxb_htmlui_data\version.txt') -Raw).Trim()
        $ustage = Join-Path $env:TEMP ('mxbui-update-' + [guid]::NewGuid().ToString('N'))
        New-Item -ItemType Directory -Force -Path $ustage | Out-Null
        try {
            Copy-Item -LiteralPath (Join-Path $dist 'mxb_htmlui_data\mxbui_core.dll') -Destination $ustage
    if (Test-Path -LiteralPath (Join-Path $dist 'mxb_tracktalk.dlo')) {   # MXB TrackTalk rides along: the updater copies plugins\ into the game's plugins folder (src\update.h)
        New-Item -ItemType Directory -Force -Path (Join-Path $ustage 'plugins') | Out-Null
        Copy-Item -LiteralPath (Join-Path $dist 'mxb_tracktalk.dlo') -Destination (Join-Path $ustage 'plugins')
        Copy-Item -LiteralPath (Join-Path $dist 'mxb_htmlui.dlo') -Destination (Join-Path $ustage 'plugins')   # (the loader: version 5 knows the new folder name mxb_htmlui_data)
        Copy-Item -LiteralPath (Join-Path $dist 'mxb_tracktalk_data') -Destination (Join-Path $ustage 'plugins') -Recurse
    }
    if (Test-Path -LiteralPath (Join-Path $dist 'mxb_fixes.dlo')) {   # MXB Runtime Fixes rides along the same way (used from the next game start)
        New-Item -ItemType Directory -Force -Path (Join-Path $ustage 'plugins') | Out-Null
        Copy-Item -LiteralPath (Join-Path $dist 'mxb_fixes.dlo') -Destination (Join-Path $ustage 'plugins')
    }
            Copy-Item -LiteralPath (Join-Path $dist 'mxb_htmlui_data\web') -Destination $ustage -Recurse
            # third-party licences (MinHook BSD-2: the notice travels with the binary)
            if (Test-Path -LiteralPath (Join-Path $dist 'mxb_htmlui_data\licenses')) { Copy-Item -LiteralPath (Join-Path $dist 'mxb_htmlui_data\licenses') -Destination $ustage -Recurse }
            Remove-Item -LiteralPath (Join-Path $ustage 'web\img') -Recurse -Force -ErrorAction SilentlyContinue
            Get-ChildItem -LiteralPath (Join-Path $ustage 'web') -Filter '_preview*' -ErrorAction SilentlyContinue | Remove-Item -Force
            Remove-Item -LiteralPath (Join-Path $ustage 'web\preview') -Recurse -Force -ErrorAction SilentlyContinue   # (editor / browser preview only)
            $uzip = Join-Path $Out "mxb-ui-update-$ver.zip"
            if (Test-Path -LiteralPath $uzip) { Remove-Item -LiteralPath $uzip }
            [IO.Compression.ZipFile]::CreateFromDirectory($ustage, $uzip, 'Optimal', $false)
            # min_loader = the loader this core was built with (src\version.h): older installations are told to use the full installer
            $vh = Get-Content -Raw (Join-Path $root 'src\version.h')   # (MXBUI_MIN_LOADER: the oldest loader the core runs with - else the loader it was built with)
            $mm = [regex]::Match($vh, '#define MXBUI_MIN_LOADER (\d+)'); $minLoader = [int]$(if ($mm.Success) { $mm.Groups[1].Value } else { [regex]::Match($vh, '#define MXBUI_LOADER_VERSION (\d+)').Groups[1].Value })
            # update channels: every release goes to Preview (update-preview.json); a release that was
            # tested and confirmed goes out with -Channel stable and then also to Stable (update.json - what installations
            # read by default). Promote an earlier preview later with tools\Promote-Stable.ps1.
            & (Join-Path $root 'tools\Sign-Update.ps1') -Zip $uzip -Version $ver -Notes $Notes -MinLoader $minLoader -Name 'update-preview' | Select-Object -Last 1
            if ($Channel -eq 'stable') { & (Join-Path $root 'tools\Sign-Update.ps1') -Zip $uzip -Version $ver -Notes $Notes -MinLoader $minLoader -Name 'update' | Select-Object -Last 1 }
            "Channel: $Channel"
            # MXB TrackTalk alone (players without MXB-UI): its own package and descriptions - its core updates itself from them
            # (voice\src\ttupdate.h); with MXB-UI installed MXB-UI updates it (the package above)
            if (Test-Path -LiteralPath (Join-Path $dist 'mxb_tracktalk.dlo')) {
                $ttVer = [regex]::Match((Get-Content -Raw (Join-Path $root 'voice\src\tracktalk.cpp')), '#define PV_VERSION "([0-9.]+)"').Groups[1].Value
                $tstage = Join-Path $env:TEMP ('tracktalk-update-' + [guid]::NewGuid().ToString('N'))
                New-Item -ItemType Directory -Force -Path $tstage | Out-Null
                try {
                    Copy-Item -LiteralPath (Join-Path $dist 'mxb_tracktalk.dlo') -Destination $tstage
                    Copy-Item -LiteralPath (Join-Path $dist 'mxb_tracktalk_data') -Destination $tstage -Recurse
                    $tzip = Join-Path $Out "tracktalk-update-$ttVer.zip"
                    if (Test-Path -LiteralPath $tzip) { Remove-Item -LiteralPath $tzip }
                    [IO.Compression.ZipFile]::CreateFromDirectory($tstage, $tzip, 'Optimal', $false)
                    $ttNotes = "MXB TrackTalk $ttVer - see the MXB-UI changelog"
                    & (Join-Path $root 'tools\Sign-Update.ps1') -Zip $tzip -Version $ttVer -Notes $ttNotes -Name 'tracktalk-update-preview' -CoreEntry 'mxb_tracktalk_data/tracktalk_core.dll' | Select-Object -Last 1
                    if ($Channel -eq 'stable') { & (Join-Path $root 'tools\Sign-Update.ps1') -Zip $tzip -Version $ttVer -Notes $ttNotes -Name 'tracktalk-update' -CoreEntry 'mxb_tracktalk_data/tracktalk_core.dll' | Select-Object -Last 1 }
                    Get-Item -LiteralPath $tzip | Select-Object Name, Length
                } finally { Remove-Item -LiteralPath $tstage -Recurse -Force -ErrorAction SilentlyContinue }
            }
            Get-Item -LiteralPath $uzip | Select-Object Name, Length
        } finally { Remove-Item -LiteralPath $ustage -Recurse -Force -ErrorAction SilentlyContinue }
    }
} finally { Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue }
