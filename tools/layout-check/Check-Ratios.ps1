# All recorded pages in the fluid themes: window shapes (16:9 reference, 4:3, 16:10, 3:2) and Display ratio settings (4:3 / 16:10 / Game 4:3
# in a 16:9 window, 16:9 in a 21:9 window): element positions + page area width + the layout audit -> <Out>\<theme>-<run>.txt; evaluate: node tools\layout-check\ratio-eval.js <Out>
param([string]$Out = (Join-Path $env:TEMP 'ratio-check'))
$ErrorActionPreference = 'Continue'
Set-Location (Split-Path (Split-Path $PSScriptRoot))
$n = if ($env:MXBUI_NODE) { $env:MXBUI_NODE } else { 'node' }   # (Node.js: on PATH or MXBUI_NODE)
$out = $Out; Remove-Item $out -Recurse -Force -ErrorAction SilentlyContinue; New-Item -ItemType Directory $out | Out-Null
$ev = "(function(){var p=document.createElement('div');p.style.cssText='position:fixed;left:0;top:0;height:1px;width:var(--mx-w,100vw)';document.body.appendChild(p);var pw=p.getBoundingClientRect().width;p.remove();var dims=[...document.querySelectorAll('#generic .w-dark')].filter(function(e){var r=e.getBoundingClientRect();return getComputedStyle(e).visibility!=='hidden'&&r.width*r.height>0.35*innerWidth*innerHeight&&(r.left>1||r.top>1||innerWidth-r.right>1||innerHeight-r.bottom>1)}).map(function(e){var r=e.getBoundingClientRect(),d=e.closest('.g-dlg');return (d&&d.dataset.name)+'/'+e.dataset.item+' '+Math.round(r.left)+','+Math.round(r.top)+' '+Math.round(r.width)+'x'+Math.round(r.height)});return JSON.stringify({pw:Math.round(pw),dims:dims,it:[...document.querySelectorAll('#generic .g-dlg .g-item')].filter(function(e){var r=e.getBoundingClientRect();return r.width>1&&r.height>1&&getComputedStyle(e).visibility!=='hidden'}).map(function(e){var r=e.getBoundingClientRect(),d=e.closest('.g-dlg');return [(d&&d.dataset.name)+'/'+e.dataset.item,Math.round(r.top),Math.round(innerHeight-r.bottom),Math.round(r.left),Math.round(innerWidth-r.right),Math.round(r.width)]})})})()"
$all = (& $n tools\mxbui-shot.js --list 2>$null) | Where-Object { $_ -match '\.json$' } | ForEach-Object { $_.Trim() -replace '\.json$', '' }
"pages: $($all.Count)"
$runs = @(
  @{ name = 'window'; size = '1920x1080,1600x1200,1920x1200,1500x1000'; ls = 'mxbui.ratio=auto' },
  @{ name = 'r43'; size = '1920x1080'; ls = 'mxbui.ratio=4:3' },
  @{ name = 'r1610'; size = '1920x1080'; ls = 'mxbui.ratio=16:10' },
  @{ name = 'game43'; size = '1920x1080'; ls = 'mxbui.ratio=game,mxbui.gameRatio=4:3' },
  @{ name = 'r169w'; size = '2560x1080'; ls = 'mxbui.ratio=16:9' }
)
foreach ($th in 'mxbui-original', 'mxbui-dark') {
  foreach ($r in $runs) {
    & $n tools\mxbui-shot.js --theme $th --state ($all -join ',') --size $r.size --out "$out\$th-$($r.name)" --jobs 8 --ls $r.ls --eval $ev 2>&1 | ForEach-Object { "$_" } | Set-Content "$out\$th-$($r.name).txt" -Encoding UTF8
    "$th $($r.name) done $(Get-Date -Format HH:mm:ss): $((Get-Content "$out\$th-$($r.name).txt" | Select-String '^shot ').Count) shots"
    Remove-Item "$out\$th-$($r.name)\*.png" -ErrorAction SilentlyContinue
  }
}
'step done'
