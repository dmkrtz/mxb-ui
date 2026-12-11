<#
.SYNOPSIS
  Theme previews: main menu, settings and bike selection of every theme, rendered by the real runtime at 1600 x 900
  (tools\make_previews.js) -> web\themes\<theme>\preview-1..3.jpg (+ preview.png). Uses the published UI editor's runtime
  (run tools\Build-Editor.ps1 first so it has the current web\ files) and a headless Edge.
.EXAMPLE
  .\tools\Make-ThemePreviews.ps1                     # all themes
  .\tools\Make-ThemePreviews.ps1 -Themes dark-mxbui  # one theme
#>
param([string[]]$Themes = @(), [string]$Runtime = 'http://localhost:8080/mxb-ui/editor/runtime/', [int]$Port = 9334)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
. (Join-Path $root 'tools\LocalSettings.ps1')
$nodeCmd = Get-Command node -ErrorAction SilentlyContinue | Select-Object -First 1
$node = if ($nodeCmd) { $nodeCmd.Source } else { Get-LocalSetting node }
$edge = @("${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe", "$env:ProgramFiles\Microsoft\Edge\Application\msedge.exe") | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if (-not $edge) { throw 'Microsoft Edge not found' }
$profileDir = Join-Path $env:TEMP ('mxbui-previews-' + [guid]::NewGuid().ToString('N'))
$p = Start-Process -FilePath $edge -ArgumentList @('--headless=new', "--remote-debugging-port=$Port", "--user-data-dir=$profileDir", '--disable-gpu', '--hide-scrollbars', 'about:blank') -PassThru
try {
    for ($i = 0; $i -lt 40; $i++) { try { Invoke-RestMethod "http://127.0.0.1:$Port/json/version" | Out-Null; break } catch { Start-Sleep -Milliseconds 250 } }
    & $node (Join-Path $PSScriptRoot 'make_previews.js') $Runtime $Port @Themes
    if ($LASTEXITCODE) { throw "make_previews.js failed ($LASTEXITCODE)" }
} finally {
    # only the Edge started here (its own profile folder): every process of it
    Get-CimInstance Win32_Process -Filter "Name='msedge.exe'" | Where-Object { $_.CommandLine -like "*$profileDir*" } | ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
    Start-Sleep -Milliseconds 500
    Remove-Item -LiteralPath $profileDir -Recurse -Force -ErrorAction SilentlyContinue
}
