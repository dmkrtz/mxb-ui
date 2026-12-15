# Every recorded page: elements that overlap each other (overlap-probe.js: buttons, fields, lists, texts, pictures of one dialog that
# overlap partly). Window shapes 16:9 / 21:9 / 32:9 / 16:10 / 4:3 at UI scale 100, 125 and 200 % -> <Out>\<theme>-<run>.txt;
# evaluate: node tools\layout-check\overlap-eval.js <Out>
# (with the scroll bars shown: a page that scrolls has the theme's bar, which takes room - as in the game)
# (Check-Modals / Check-Ratios look at the window's edges and the modals' place - an overlap inside a page was not seen: 125 % in 21:9, 2026-12-15)
param([string]$Out = (Join-Path $env:TEMP 'overlap-check'), [string[]]$Themes = @('mxbui-original', 'mxbui-dark', 'original-html', 'original'), [int[]]$Scales = @(100))   # (UI scale is switched off - ratio.js OFFERED; with it on: -Scales 100,125,200)
$ErrorActionPreference = 'Continue'
Set-Location (Split-Path (Split-Path $PSScriptRoot))
$n = if ($env:MXBUI_NODE) { $env:MXBUI_NODE } else { 'node' }   # (Node.js: on PATH or MXBUI_NODE)
$out = $Out; Remove-Item $out -Recurse -Force -ErrorAction SilentlyContinue; New-Item -ItemType Directory $out | Out-Null
$ev = ((Get-Content (Join-Path $PSScriptRoot 'overlap-probe.js')) | Where-Object { $_ -notmatch '^//' }) -join ' '   # (one line: a multi-line argument arrived cut - every result was "undefined")
$all = (& $n tools\mxbui-shot.js --list 2>$null) | Where-Object { $_ -match '\.json$' } | ForEach-Object { $_.Trim() -replace '\.json$', '' }
$sizes = '1920x1080,2560x1080,3840x1080,1920x1200,1600x1200'
$runs = $Scales | ForEach-Object { @{ name = "s$_"; ls = "mxbui.ratio=auto,mxbui.ui.scale=$_" } }
foreach ($th in $Themes) {
  foreach ($r in $runs) {
    & $n tools\mxbui-shot.js --theme $th --state ($all -join ',') --size $sizes --out "$out\$th-$($r.name)" --jobs 8 --no-audit --scrollbars --ls $r.ls --eval $ev 2>&1 | ForEach-Object { "$_" } | Set-Content "$out\$th-$($r.name).txt" -Encoding UTF8
    "$th $($r.name) done $(Get-Date -Format HH:mm:ss)"
    Remove-Item "$out\$th-$($r.name)\*.png" -ErrorAction SilentlyContinue
  }
}
'step done'
