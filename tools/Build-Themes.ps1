<#
.SYNOPSIS
  Regenerates all bundled themes from the game's menu files (tools\mnu2html.py).
  original          = pure 1:1 translation (pixel-exact, basis for everything) incl. ui.html
  <theme>           = only changed dialogs, from tools\fixes-<theme>.json if there is one (missing dialogs: theme chain down to original)
  (MXB-UI's own themes mxbui-original / mxbui-dark have hand-built dialogs - nothing generated for them)
.EXAMPLE
  .\tools\Build-Themes.ps1
#>
param([string]$Standalone = 'C:\Program Files\MX Bikes', [string]$Steam = '')
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
. (Join-Path $root 'tools\LocalSettings.ps1')
# Node.js: from PATH, else the local setting "node" (tools\LocalSettings.ps1)
$nodeCmd = Get-Command node -ErrorAction SilentlyContinue | Select-Object -First 1
$node = if ($nodeCmd) { $nodeCmd.Source } else { Get-LocalSetting node }
if (-not $Steam) { $Steam = (Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 655500' -ErrorAction SilentlyContinue).InstallLocation }
$games = @($Standalone, $Steam) | Where-Object { $_ -and (Test-Path -LiteralPath (Join-Path $_ 'ui.pkz')) }
if (-not $games) { throw 'No game folder with ui.pkz found' }
$gameArgs = foreach ($g in $games) { '--game'; $g }
$py = Join-Path $PSScriptRoot 'mnu2html.py'
& python -I $py @gameArgs --out (Join-Path $root 'web\themes\original\dialogs')
if ($LASTEXITCODE) { throw "mnu2html (original) exit code $LASTEXITCODE" }
Get-ChildItem -LiteralPath $PSScriptRoot -Filter 'fixes-*.json' | ForEach-Object {
    $name = $_.BaseName.Substring(6)   # fixes-<theme>.json -> web\themes\<theme>
    $out = Join-Path $root "web\themes\$name\dialogs"
    New-Item -ItemType Directory -Force $out | Out-Null
    Get-ChildItem -LiteralPath $out -Filter '*.html' | Remove-Item   # only generated dialog files, theme.css stays
    & python -I $py @gameArgs --fixes $_.FullName --only-fixed --out $out
    if ($LASTEXITCODE) { throw "mnu2html ($name) exit code $LASTEXITCODE" }
    "  $name from $($_.Name)"
}

# the plugin's own dialogs (idd_mxbui_options) - the html cleanup above removed their template
& $node (Join-Path $root 'tools\own_dialogs.js')
