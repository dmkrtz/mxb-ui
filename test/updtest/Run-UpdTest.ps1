# Offline test of the plugin update logic in src\update.h (compiled into a small program with stand-ins for htmlui.cpp).
#   .\Run-UpdTest.ps1           helper checks only (no network)
#   .\Run-UpdTest.ps1 -Net      also the network part: makes signed / unsigned descriptions with the update tool's own code
#                               (tools\update-tool\update-core.js), puts them in a TEMPORARY pre-release "updtest-tmp" of the repository,
#                               runs ScanPlugins / CheckPlugins / InstallPlugin against it (signature ok / wrong, unsigned, wrong SHA,
#                               host change, key pinned before) and deletes the release again.
param([switch]$Net, [string]$Repo = 'dmkrtz/mxb-ui')
Set-StrictMode -Version Latest; $ErrorActionPreference = 'Stop'
$here = $PSScriptRoot; $root = Split-Path (Split-Path $here -Parent) -Parent
. (Join-Path $root 'tools\LocalSettings.ps1')
$gxx = Get-LocalSetting gxx; if (-not $gxx) { $gxx = (Get-Command g++).Source }
$node = (Get-Command node -ErrorAction SilentlyContinue); $node = if ($node) { $node.Source } else { Get-LocalSetting node }
& $gxx -std=c++20 -O0 -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -Wno-unused-function -o (Join-Path $here 'updtest.exe') (Join-Path $here 'updtest.cpp') -lwinhttp -lbcrypt -lcrypt32 -lshell32 -lole32 -luuid -lpsapi -static
if ($LASTEXITCODE -ne 0) { throw 'compile failed' }
if (-not $Net) { & (Join-Path $here 'updtest.exe'); exit $LASTEXITCODE }
$work = Join-Path $env:TEMP ('updtest-' + [guid]::NewGuid().ToString('N')); New-Item -ItemType Directory $work | Out-Null
$gh = (Get-Command gh -ErrorAction SilentlyContinue); $gh = if ($gh) { $gh.Source } else { 'C:\Program Files\GitHub CLI\gh.exe' }
$skel = Join-Path $root 'test\docs-only-plugin\skeleton.dlo'
$assets = Join-Path $work 'assets'
& $node (Join-Path $here 'gen-assets.js') $assets "https://github.com/$Repo/releases/download/updtest-tmp/" $skel
try {
    & $gh release create updtest-tmp --repo $Repo --prerelease --title 'temporary test files (deleted again)' --notes 'Temporary files of test/updtest, deleted right after the test.' @(Get-ChildItem $assets -File | Where-Object { $_.Name -match '^upt-.*\.(zip|json)$' } | ForEach-Object FullName)
    if ($LASTEXITCODE -ne 0) { throw 'could not create the temporary release' }
    & (Join-Path $here 'updtest.exe') $assets $skel (Join-Path $work 'run'); $rc = $LASTEXITCODE
} finally {
    & $gh release delete updtest-tmp --repo $Repo --yes --cleanup-tag | Out-Null
    Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue
}
exit $rc
