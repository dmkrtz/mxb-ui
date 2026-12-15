<#
.SYNOPSIS
  Builds the installer MXB-UI-Setup.exe (NSIS, package\MXB-UI.nsi): the wizard version of the download ZIP - the same plugin files,
  with the choice of MXB TrackTalk / MXB Runtime Fixes, the game folder found automatically, and "Uninstall MXB-UI.exe" placed in the plugins folder.
  Run build.ps1 first. NSIS 3.x (makensis): winget install NSIS.NSIS (the package is checked against its hash by winget).
  -Product tracktalk / fixes: the setups of MXB TrackTalk (MXB-TrackTalk-Setup.exe) and MXB Runtime Fixes (MXB-Runtime-Fixes-Setup.exe) -
  that plugin required, MXB-UI and the third one as options (owner 2026-12-14). Same script, PRODUCT in MXB-UI.nsi.
.EXAMPLE
  .\package\Build-Installer.ps1 -Out C:\tmp\setup
  .\package\Build-Installer.ps1 -Out C:\tmp\setup -Product tracktalk
#>
[CmdletBinding()]
param([string]$Out = '', [string]$Makensis = 'C:\Program Files (x86)\NSIS\makensis.exe', [ValidateSet('mxbui', 'tracktalk', 'fixes')][string]$Product = 'mxbui')
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
. (Join-Path $root 'tools\LocalSettings.ps1')
if (-not $Out) { $Out = Join-Path (Get-LocalSetting siteRoot) 'download' }
if (-not (Test-Path -LiteralPath $Makensis)) { throw "makensis not found ($Makensis): winget install NSIS.NSIS" }
$dist = Join-Path $root 'dist\plugins'
if (-not (Test-Path -LiteralPath (Join-Path $dist 'mxb_htmlui.dlo'))) { throw 'Plugin not built: run build.ps1 first' }
$sig = Get-AuthenticodeSignature -LiteralPath (Join-Path $dist 'mxb_htmlui_data\WebView2Loader.dll')
if ($sig.Status -ne 'Valid' -or $sig.SignerCertificate.Subject -notlike 'CN=Microsoft Corporation*') { throw 'WebView2Loader.dll is not validly signed by Microsoft' }
switch ($Product) {
    'tracktalk' { $ver = [regex]::Match((Get-Content -Raw (Join-Path $root 'voice\src\tracktalk.cpp')), '#define PV_VERSION "([0-9.]+)"').Groups[1].Value; $lic = Join-Path $root 'voice\LICENSE'; $exeName = 'MXB-TrackTalk-Setup.exe' }
    'fixes'     { $ver = [regex]::Match((Get-Content -Raw (Join-Path $root 'fixes\src\common.h')), '#define MXB_FIXES_VERSION "([0-9.]+)"').Groups[1].Value; $lic = Join-Path $root 'fixes\LICENSE'; $exeName = 'MXB-Runtime-Fixes-Setup.exe' }
    default     { $ver = [regex]::Match((Get-Content -Raw (Join-Path $root 'src\version.h')), '#define MXBUI_VERSION "([0-9.]+)"').Groups[1].Value; $lic = Join-Path $root 'LICENSE'; $exeName = 'MXB-UI-Setup.exe' }
}
if ($ver -notmatch '^\d+\.\d+\.\d+$') { throw "no version found for $Product" }
$stage = Join-Path ([IO.Path]::GetTempPath()) ('mxbui-setup-' + [guid]::NewGuid().ToString('N'))
try {
    # the same files as the download ZIP (package\Build-Package.ps1): no game graphics, no preview backgrounds of the editor
    $p = Join-Path $stage 'plugins'; New-Item -ItemType Directory -Force -Path $p | Out-Null
    foreach ($f in 'mxb_htmlui.dlo', 'mxb_tracktalk.dlo', 'mxb_fixes.dlo') { Copy-Item -LiteralPath (Join-Path $dist $f) -Destination $p }
    foreach ($d in 'mxb_htmlui_data', 'mxb_tracktalk_data') { Copy-Item -LiteralPath (Join-Path $dist $d) -Destination $p -Recurse }
    # MXB Runtime Fixes' notices and licences next to it (plugins\mxb_fixes\licenses - like its own release ZIP; also without MXB-UI)
    $fl = Join-Path $p 'mxb_fixes\licenses'; New-Item -ItemType Directory -Force -Path $fl | Out-Null
    Copy-Item -LiteralPath (Join-Path $root 'fixes\THIRD-PARTY-NOTICES.md') -Destination $fl
    Copy-Item -LiteralPath (Join-Path $root 'fixes\LICENSE') -Destination (Join-Path $fl 'LICENSE.txt')
    Copy-Item -LiteralPath (Join-Path $root 'fixes\third_party\mxbfix\LICENSE.txt') -Destination (Join-Path $fl 'mxbfix-LICENSE.txt')
    Copy-Item -LiteralPath (Join-Path $root 'fixes\third_party\minhook\LICENSE.txt') -Destination (Join-Path $fl 'MinHook-LICENSE.txt')
    Copy-Item -LiteralPath (Join-Path $root 'fixes\third_party\zlib\LICENSE') -Destination (Join-Path $fl 'zlib-LICENSE.txt')
    Copy-Item -LiteralPath (Join-Path $root 'fixes\third_party\libdeflate\COPYING') -Destination (Join-Path $fl 'libdeflate-LICENSE.txt')
    Copy-Item -Path (Join-Path $root 'fixes\third_party\mingw-runtime\*.txt') -Destination $fl
    Remove-Item -LiteralPath (Join-Path $p 'mxb_htmlui_data\web\img') -Recurse -Force -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath (Join-Path $p 'mxb_htmlui_data\web\preview') -Recurse -Force -ErrorAction SilentlyContinue
    Get-ChildItem -LiteralPath (Join-Path $p 'mxb_htmlui_data\web') -Filter '_preview*' -ErrorAction SilentlyContinue | Remove-Item -Force
    if (@(Get-ChildItem -LiteralPath (Join-Path $p 'mxb_htmlui_data') -Recurse -File | Where-Object { $_.Name -match '\.(tga|fnt|str)$|^strings-.*\.json$' }).Count) { throw 'game files in the installer staging (PiBoSo content)' }
    New-Item -ItemType Directory -Force -Path $Out | Out-Null
    $exe = Join-Path $Out $exeName
    & $Makensis /V2 "/DPRODUCT=$Product" "/DVERSION=$ver" "/DSTAGE=$stage" "/DLICENSE_FILE=$lic" "/DOUTFILE=$exe" (Join-Path $PSScriptRoot 'MXB-UI.nsi')
    if ($LASTEXITCODE -ne 0) { throw "makensis failed ($LASTEXITCODE)" }
    $h = (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash.ToLower()
    "$exeName  $((Get-Item $exe).Length) bytes  SHA256 $h"
} finally { Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue }
