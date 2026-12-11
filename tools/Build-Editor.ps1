<#
.SYNOPSIS
  Builds the browser UI editor for the docs website (<siteRoot>\editor; tools\Publish-Site.ps1 publishes it).
  editor\*                 -> <Out>\               (editor app)
  web\ (without img\)      -> <Out>\runtime\       (the real plugin runtime used as live preview; no game assets)
  test\live recordings     -> <Out>\states\        (scrubbed: no input contents, names, GUIDs, chat)
.EXAMPLE
  .\tools\Build-Editor.ps1
#>
param([string]$Out = '')
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
. (Join-Path $root 'tools\LocalSettings.ps1')
$siteRoot = Get-LocalSetting siteRoot
if (-not $Out) { if (-not $siteRoot) { throw 'set the local setting siteRoot (local.settings.json) or pass -Out' }; $Out = Join-Path $siteRoot 'editor' }
# Node.js: from PATH, else the local setting "node" (tools\LocalSettings.ps1)
$nodeCmd = Get-Command node -ErrorAction SilentlyContinue | Select-Object -First 1
$node = if ($nodeCmd) { $nodeCmd.Source } else { Get-LocalSetting node }
$web = Join-Path $root 'web'
if (-not (Test-Path -LiteralPath (Join-Path $web 'editor-bridge.js'))) { throw 'web\editor-bridge.js missing' }
if (Test-Path -LiteralPath $Out) {
    if ((Resolve-Path -LiteralPath $Out).Path -notlike '*\editor') { throw "Refusing to clean unexpected folder $Out" }
    # (the web server may hold a file open for a moment: a few tries - a failed delete left the published editor half built, 2026-12-09)
    for ($try = 1; ; $try++) {
        try { Remove-Item -LiteralPath $Out -Recurse -Force -ErrorAction Stop; break }
        catch { if ($try -ge 5) { throw }; Start-Sleep -Milliseconds (400 * $try) }
    }
}
New-Item -ItemType Directory -Force -Path $Out | Out-Null
Copy-Item -Path (Join-Path $root 'editor\*') -Destination $Out -Recurse
$rt = Join-Path $Out 'runtime'
python (Join-Path $root 'tools\theme_index.py') | Out-Null
& $node (Join-Path $root 'tools\own_dialogs.js') | Out-Null   # template of the plugin's own dialogs (idd_mxbui_options)   # themes\index.json for the "Menus" page
Copy-Item -LiteralPath $web -Destination $rt -Recurse
# the plugin version for the sample "Updates" section of the Menus page (web/menus.js, editor only)
$verFile = Join-Path $root 'dist\plugins\mxb_htmlui_data\version.txt'
if (Test-Path -LiteralPath $verFile) { Copy-Item -LiteralPath $verFile -Destination (Join-Path $rt 'version.txt') }
foreach ($junk in @('img', '_preview-state.json', '_preview-bg.png')) { $p = Join-Path $rt $junk; if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Recurse -Force } }
# Cache busting: Cloudflare caches .js/.css/.png - give every published build its own URLs
$v = Get-Date -Format 'yyyyMMddHHmmss'
foreach ($f in @((Join-Path $Out 'index.html'), (Join-Path $rt 'index.html'))) {
    $h = [IO.File]::ReadAllText($f, [Text.Encoding]::UTF8)
    $h = [regex]::Replace($h, '(src|href)="([\w./-]+\.(js|css))"', ('$1="$2?v=' + $v + '"'))
    $h = $h.Replace("/theme.css"" onerror", "/theme.css?v=$v"" onerror")
    $h = $h.Replace('css" onerror="MXB_themeFail', 'css?v=' + $v + '" onerror="MXB_themeFail')   # the (flat) theme link of the runtime
    [IO.File]::WriteAllText($f, $h, (New-Object Text.UTF8Encoding $false))
}
# the theme chain (@import of the base theme) gets the stamp too - otherwise Cloudflare serves an old base theme
Get-ChildItem -LiteralPath (Join-Path $rt 'themes') -Filter 'theme.css' -Recurse | ForEach-Object {
    $c = [IO.File]::ReadAllText($_.FullName, [Text.Encoding]::UTF8)
    $c2 = [regex]::Replace($c, '(@import url\("[^"]*?theme\.css)("\))', ('$1?v=' + $v + '$2'))
    if ($c2 -ne $c) { [IO.File]::WriteAllText($_.FullName, $c2, (New-Object Text.UTF8Encoding $false)) }
}
# ... and the preview backgrounds in base.css (url("preview/....jpg")): browsers keep images for hours - a new picture
# under the old name was not shown (2026-12-07)
$bc = Join-Path $rt 'base.css'
$c = [IO.File]::ReadAllText($bc, [Text.Encoding]::UTF8)
$c2 = [regex]::Replace($c, '(url\("preview/[\w.-]+\.(?:jpg|png))("\))', ('$1?v=' + $v + '$2'))
if ($c2 -ne $c) { [IO.File]::WriteAllText($bc, $c2, (New-Object Text.UTF8Encoding $false)) }
# Original game graphics, fonts and texts for the preview and the resource manager.
# Source: the converted assets of an installed game (plugins\mxb_htmlui_data\web\img, older: plugins\htmlui\web\img), e.g. the Steam installation.
$steam = (Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 655500' -ErrorAction SilentlyContinue)
$srcImg = @(foreach ($g in @('C:\Program Files\MX Bikes', $(if ($steam) { $steam.InstallLocation }))) { if ($g) { Join-Path $g 'plugins\mxb_htmlui_data\web\img'; Join-Path $g 'plugins\htmlui\web\img' } }) |
    Where-Object { $_ -and (Test-Path -LiteralPath (Join-Path $_ 'ui')) } | Select-Object -First 1
if (-not $srcImg) { throw 'No installed game with converted assets found (run the mxb.htmlui switch or the installer first)' }
Copy-Item -LiteralPath $srcImg -Destination (Join-Path $rt 'img') -Recurse
$names = @(Get-ChildItem -LiteralPath (Join-Path $rt 'img\ui') -Filter *.png | ForEach-Object { $_.BaseName.ToLowerInvariant() } | Sort-Object)
[IO.File]::WriteAllText((Join-Path $rt 'img\ui\index.json'), (ConvertTo-Json @($names) -Compress), (New-Object Text.UTF8Encoding $false))
"Assets: $($names.Count) sprites, fonts: " + ((Get-ChildItem -LiteralPath (Join-Path $rt 'img\fonts') -Filter *.json | ForEach-Object BaseName) -join ',') + " (from $srcImg)"
# every dialog of the game gets a page: recordings where there are some, the others built from the game's templates
& python -I (Join-Path $PSScriptRoot 'template_states.py') | Select-Object -Last 1
if ($LASTEXITCODE) { throw "template_states.py failed ($LASTEXITCODE)" }
& python -I (Join-Path $PSScriptRoot 'editor_states.py') --src (Join-Path $root 'test\live') --out (Join-Path $Out 'states')
if ($LASTEXITCODE) { throw "editor_states.py failed ($LASTEXITCODE)" }
& $node (Join-Path $root 'tools\own_dialogs.js') --editor-states (Join-Path $Out 'states')   # editor page of the plugin's own dialog
if ($LASTEXITCODE) { throw "own_dialogs.js failed ($LASTEXITCODE)" }
"Editor published to $Out"
