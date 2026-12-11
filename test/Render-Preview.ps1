<#
.SYNOPSIS
  Renders a page of the HTML UI without the game as PNG (Edge headless), e.g. to check a theme.
.EXAMPLE
  .\Render-Preview.ps1 -State live\set-3-state.json -Out screens\grafik.png
  .\Render-Preview.ps1 -State state-mp.json -Theme dark -Out screens\serverliste-dark.png
#>
[CmdletBinding()]
param(
  [Parameter(Mandatory)] [string]$State,      # recorded state (Live-Explore.ps1 saves *-state.json)
  [Parameter(Mandatory)] [string]$Out,
  [string]$Theme = '',
  [string]$Background = '',   # image behind the UI, e.g. live\x-0-gl.png (3D image of the game)
  [int]$Width = 1920, [int]$Height = 1080
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$web = Join-Path $PSScriptRoot '..\web' | Resolve-Path
$stateFile = Resolve-Path -LiteralPath (Join-Path $PSScriptRoot $State)
$outFile = Join-Path $PSScriptRoot $Out
$edge = Join-Path ${env:ProgramFiles(x86)} 'Microsoft\Edge\Application\msedge.exe'
if (-not (Test-Path -LiteralPath $edge)) { throw "Edge not found: $edge" }

# Put the state temporarily next to index.html (file:// may only read there)
$tmp = Join-Path $web '_preview-state.json'
Copy-Item -LiteralPath $stateFile -Destination $tmp -Force
try {
  $q = 'clean&state=_preview-state.json' + $(if ($Theme) { "&theme=$Theme" } else { '' })
  $bgTmp = Join-Path $web '_preview-bg.png'
  if ($Background) { Copy-Item -LiteralPath (Join-Path $PSScriptRoot $Background) -Destination $bgTmp -Force; $q += '&bg=_preview-bg.png' }
  $url = 'file:///' + ($web.Path -replace '\\', '/') + '/index.html?' + $q
  if (Test-Path -LiteralPath $outFile) { Remove-Item -LiteralPath $outFile }
  $profileDir = Join-Path $env:TEMP 'mxbui-edge-preview'
  $p = Start-Process -FilePath $edge -PassThru -Wait -ArgumentList @('--headless', '--disable-gpu', '--allow-file-access-from-files',
    '--hide-scrollbars', "--window-size=$Width,$Height", '--virtual-time-budget=4000', "--user-data-dir=$profileDir", "--screenshot=$outFile", $url)
  if (-not (Test-Path -LiteralPath $outFile)) { throw "No image produced (Edge exit code $($p.ExitCode))" }
  Get-Item -LiteralPath $outFile
} finally {
  Remove-Item -LiteralPath $tmp -ErrorAction SilentlyContinue
  Remove-Item -LiteralPath (Join-Path $web '_preview-bg.png') -ErrorAction SilentlyContinue
}
