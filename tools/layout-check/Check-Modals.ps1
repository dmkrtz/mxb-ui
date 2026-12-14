# Every recorded page: the modal dialogs (game popups, own popups, own modal windows) - their box (without the dim and the outside parts:
# page title, logo) must lie inside the window and be centred in it. Window shapes, Display ratios and UI scale 200 % -> <Out>\<theme>-<run>.txt; evaluate: node tools\layout-check\modal-eval.js <Out>
param([string]$Out = (Join-Path $env:TEMP 'modal-check'))
$ErrorActionPreference = 'Continue'
Set-Location (Split-Path (Split-Path $PSScriptRoot))
$n = if ($env:MXBUI_NODE) { $env:MXBUI_NODE } else { 'node' }   # (Node.js: on PATH or MXBUI_NODE)
$out = $Out; Remove-Item $out -Recurse -Force -ErrorAction SilentlyContinue; New-Item -ItemType Directory $out | Out-Null
$ev = "(function(){var W=innerWidth,H=innerHeight,res=[];document.querySelectorAll('#generic .g-dlg').forEach(function(d){var cs=getComputedStyle(d);if(!(d.matches('.pop-mode,.own-modal,.mx-modal,.mx-popdlg,.mx-popup')||+cs.zIndex>=900))return;var l=1e9,t=1e9,r=-1e9,b=-1e9,n=0;d.querySelectorAll('.g-item').forEach(function(e){if(e.closest('.pop-outside')||e.matches('.mx-ab-screen,.screen')||e.closest('.mx-ab-screen'))return;var q=e.getBoundingClientRect();if(q.width<2||q.height<2||getComputedStyle(e).visibility==='hidden')return;if(q.bottom<=H*0.2&&q.top<H*0.06)return;l=Math.min(l,q.left);t=Math.min(t,q.top);r=Math.max(r,q.right);b=Math.max(b,q.bottom);n++});if(n)res.push([d.dataset.name,Math.round(l),Math.round(t),Math.round(r),Math.round(b)])});return JSON.stringify({W:W,H:H,m:res})})()"
$all = (& $n tools\mxbui-shot.js --list 2>$null) | Where-Object { $_ -match '\.json$' } | ForEach-Object { $_.Trim() -replace '\.json$', '' }
$runs = @(
  @{ name = 'base'; size = '1920x1080'; ls = 'mxbui.ratio=auto,mxbui.ui.scale=100' },
  @{ name = 'small200'; size = '1280x720'; ls = 'mxbui.ratio=auto,mxbui.ui.scale=200' },
  @{ name = 'tall200'; size = '1600x1200,1500x1000'; ls = 'mxbui.ratio=auto,mxbui.ui.scale=200' },
  @{ name = 'wide200'; size = '2560x1080,3440x1440'; ls = 'mxbui.ratio=auto,mxbui.ui.scale=200' },
  @{ name = 'wide169'; size = '2560x1080'; ls = 'mxbui.ratio=16:9,mxbui.ui.scale=200' }
)
foreach ($th in 'mxbui-original', 'mxbui-dark', 'original-html') {
  foreach ($r in $runs) {
    & $n tools\mxbui-shot.js --theme $th --state ($all -join ',') --size $r.size --out "$out\$th-$($r.name)" --jobs 8 --no-audit --ls $r.ls --eval $ev 2>&1 | ForEach-Object { "$_" } | Set-Content "$out\$th-$($r.name).txt" -Encoding UTF8
    "$th $($r.name) done $(Get-Date -Format HH:mm:ss)"
    Remove-Item "$out\$th-$($r.name)\*.png" -ErrorAction SilentlyContinue
  }
}
'step done'
