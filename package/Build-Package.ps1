<#
.SYNOPSIS
  Builds the downloadable package (playable plugin + installer) into the docs website.
  The game's own graphics, fonts and texts (property of PiBoSo) are not included: the plugin makes them at its first
  start from the player's own ui.pkz (src\gameassets.h). (-Assets is no longer used.)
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
# the update notes of a plugin: the points of its version in its own CHANGELOG.md ("## <version> - <date>" and the "- " lines
# below it, up to the next heading) - one line each, without Markdown emphasis; a version without a section is not packaged
function Get-ChangeNotes([string]$File, [string]$Version) {
    $lines = [IO.File]::ReadAllLines($File, [Text.Encoding]::UTF8)
    $at = -1; for ($i = 0; $i -lt $lines.Count; $i++) { if ($lines[$i] -match ('^## ' + [regex]::Escape($Version) + '(\s|$)')) { $at = $i; break } }
    if ($at -lt 0) { throw "$File has no section for $Version - write its changelog first" }
    $pts = @(); for ($i = $at + 1; $i -lt $lines.Count -and $lines[$i] -notmatch '^#'; $i++) { if ($lines[$i] -match '^- (.+)$') { $pts += ($Matches[1] -replace '\*\*', '' -replace '`', '').Trim() } }
    if (-not $pts) { throw "$File : the section $Version has no points" }
    $pts -join "`n"
}
if (-not $NoUpdate -and -not $Notes.Trim()) { throw 'pass -Notes "<short changelog for the update prompt>" (shown in the game when the update is offered)' }
$dist = Join-Path $root 'dist\plugins'
if (-not (Test-Path -LiteralPath (Join-Path $dist 'mxb_htmlui.dlo'))) { throw 'Plugin not built: run build.ps1 first' }
$sig = Get-AuthenticodeSignature -LiteralPath (Join-Path $dist 'mxb_htmlui_data\WebView2Loader.dll')
if ($sig.Status -ne 'Valid' -or $sig.SignerCertificate.Subject -notlike 'CN=Microsoft Corporation*') { throw 'WebView2Loader.dll is not validly signed by Microsoft' }
$stage = Join-Path ([IO.Path]::GetTempPath()) ('mxbui-pkg-' + [guid]::NewGuid().ToString('N'))
try {
    # (the download holds only the "plugins" folder - copied into the game folder it is installed; no installer script, no tools.
    # MXB-UI removes itself: Settings > Plugins > MXB-UI > Uninstall. The SDK for plugin authors is its own download, mxb-ui-sdk.zip)
    New-Item -ItemType Directory -Force -Path (Join-Path $stage 'plugins') | Out-Null
    Copy-Item -LiteralPath (Join-Path $dist 'mxb_htmlui.dlo') -Destination (Join-Path $stage 'plugins')
    Copy-Item -LiteralPath (Join-Path $dist 'mxb_htmlui_data') -Destination (Join-Path $stage 'plugins') -Recurse
    # (MXB TrackTalk and MXB Runtime Fixes are NOT in this download: they are plugins of their own with their own releases and
    # downloads - the setup offers them as options, not ticked for a new installation; owner 2026-12-14)
    $img = Join-Path $stage 'plugins\mxb_htmlui_data\web\img'
    if (Test-Path -LiteralPath $img) { Remove-Item -LiteralPath $img -Recurse -Force }
    # no game graphics, fonts or texts in the download (PiBoSo's): the plugin makes them from the player's own ui.pkz
    # (TrackTalk's own textures and fonts are its own - mxb_tracktalk_data\licenses)
    if (@(Get-ChildItem -LiteralPath (Join-Path $stage 'plugins\mxb_htmlui_data') -Recurse -File | Where-Object { $_.Name -match '\.(tga|fnt|str)$|^strings-.*\.json$' }).Count) { throw 'game files in the package' }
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
    # (the loader comes along: the updater copies plugins\ into the game's plugins folder - src\update.h. MXB TrackTalk and
    # MXB Runtime Fixes no longer ride along: they have packages of their own below, and MXB-UI's update window offers them
    # separately - the player ticks what to install)
    New-Item -ItemType Directory -Force -Path (Join-Path $ustage 'plugins') | Out-Null
    Copy-Item -LiteralPath (Join-Path $dist 'mxb_htmlui.dlo') -Destination (Join-Path $ustage 'plugins')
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
            # MXB TrackTalk: its own package and descriptions - MXB-UI's update window offers it (its MXBUI_UpdateInfo); updates only
            # through MXB-UI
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
                    $ttNotes = Get-ChangeNotes (Join-Path $root 'voice\CHANGELOG.md') $ttVer   # (the plugin's own changelog: the update window lists these points)
                    & (Join-Path $root 'tools\Sign-Update.ps1') -Zip $tzip -Version $ttVer -Notes $ttNotes -Name 'tracktalk-update-preview' -CoreEntry 'mxb_tracktalk_data/tracktalk_core.dll' | Select-Object -Last 1
                    if ($Channel -eq 'stable') { & (Join-Path $root 'tools\Sign-Update.ps1') -Zip $tzip -Version $ttVer -Notes $ttNotes -Name 'tracktalk-update' -CoreEntry 'mxb_tracktalk_data/tracktalk_core.dll' | Select-Object -Last 1 }
                    # the plugin's own channel (its repo, its own signing key - what the plugin checks from its version on)
                    $ttRepo = Join-Path $Out ('plugin-repos\tracktalk'); New-Item -ItemType Directory -Force -Path $ttRepo | Out-Null
                    Copy-Item -LiteralPath $tzip -Destination $ttRepo -Force
                    $ttOwn = Join-Path $ttRepo (Split-Path $tzip -Leaf)
                    $ttKey = Join-Path (Get-LocalSetting secrets) 'tracktalk-update-signing.key'
                    & (Join-Path $root 'tools\Sign-Update.ps1') -Zip $ttOwn -Version $ttVer -Notes $ttNotes -Name 'tracktalk-update-preview' -CoreEntry 'mxb_tracktalk_data/tracktalk_core.dll' -Key $ttKey | Select-Object -Last 1
                    if ($Channel -eq 'stable') { & (Join-Path $root 'tools\Sign-Update.ps1') -Zip $ttOwn -Version $ttVer -Notes $ttNotes -Name 'tracktalk-update' -CoreEntry 'mxb_tracktalk_data/tracktalk_core.dll' -Key $ttKey | Select-Object -Last 1 }
                    Get-Item -LiteralPath $tzip | Select-Object Name, Length
                } finally { Remove-Item -LiteralPath $tstage -Recurse -Force -ErrorAction SilentlyContinue }
            }
            # MXB Runtime Fixes: the same way (fixes-update(-preview).json + its ZIP with mxb_fixes.dlo at the top)
            if (Test-Path -LiteralPath (Join-Path $dist 'mxb_fixes.dlo')) {
                $fxVer = [regex]::Match((Get-Content -Raw (Join-Path $root 'fixes\src\common.h')), '#define MXB_FIXES_VERSION "([0-9.]+)"').Groups[1].Value
                $fstage = Join-Path $env:TEMP ('fixes-update-' + [guid]::NewGuid().ToString('N'))
                New-Item -ItemType Directory -Force -Path $fstage | Out-Null
                try {
                    Copy-Item -LiteralPath (Join-Path $dist 'mxb_fixes.dlo') -Destination $fstage
                    $fzip = Join-Path $Out "fixes-update-$fxVer.zip"
                    if (Test-Path -LiteralPath $fzip) { Remove-Item -LiteralPath $fzip }
                    [IO.Compression.ZipFile]::CreateFromDirectory($fstage, $fzip, 'Optimal', $false)
                    $fxNotes = Get-ChangeNotes (Join-Path $root 'fixes\CHANGELOG.md') $fxVer
                    & (Join-Path $root 'tools\Sign-Update.ps1') -Zip $fzip -Version $fxVer -Notes $fxNotes -Name 'fixes-update-preview' -CoreEntry 'mxb_fixes.dlo' | Select-Object -Last 1
                    if ($Channel -eq 'stable') { & (Join-Path $root 'tools\Sign-Update.ps1') -Zip $fzip -Version $fxVer -Notes $fxNotes -Name 'fixes-update' -CoreEntry 'mxb_fixes.dlo' | Select-Object -Last 1 }
                    # the plugin's own channel (its repo, its own signing key - what the plugin checks from its version on)
                    $fxRepo = Join-Path $Out ('plugin-repos\fixes'); New-Item -ItemType Directory -Force -Path $fxRepo | Out-Null
                    Copy-Item -LiteralPath $fzip -Destination $fxRepo -Force
                    $fxOwn = Join-Path $fxRepo (Split-Path $fzip -Leaf)
                    $fxKey = Join-Path (Get-LocalSetting secrets) 'runtime-fixes-update-signing.key'
                    & (Join-Path $root 'tools\Sign-Update.ps1') -Zip $fxOwn -Version $fxVer -Notes $fxNotes -Name 'fixes-update-preview' -CoreEntry 'mxb_fixes.dlo' -Key $fxKey | Select-Object -Last 1
                    if ($Channel -eq 'stable') { & (Join-Path $root 'tools\Sign-Update.ps1') -Zip $fxOwn -Version $fxVer -Notes $fxNotes -Name 'fixes-update' -CoreEntry 'mxb_fixes.dlo' -Key $fxKey | Select-Object -Last 1 }
                    Get-Item -LiteralPath $fzip | Select-Object Name, Length
                } finally { Remove-Item -LiteralPath $fstage -Recurse -Force -ErrorAction SilentlyContinue }
            }
            Get-Item -LiteralPath $uzip | Select-Object Name, Length
        } finally { Remove-Item -LiteralPath $ustage -Recurse -Force -ErrorAction SilentlyContinue }
    }
} finally { Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue }
