# Live test with the real game (Steam version) in the logged-on desktop session.
# Requirements: plugin installed, htmlui.ini url with ?selftest (reports button positions), windowed mode.
# Images: <Name>-html.png (PrintWindow: HTML layer) and <Name>-gl.png (OpenGL image from the game, without HTML).
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$t = $PSScriptRoot
$out = Join-Path $t 'live'
$data = Join-Path $env:LOCALAPPDATA 'MXBikesHtmlUI'
$log = Join-Path $data 'htmlui.log'
New-Item -ItemType Directory -Force $out | Out-Null
Add-Type -AssemblyName System.Drawing
function Tool([string]$a) { & (Join-Path $t 'Run-InSession.ps1') -Exe (Join-Path $t 'wintool.exe') -Arguments $a -TimeoutSec 20 | Out-Null }
function ToPng([string]$bmp, [string]$png) { $b = [Drawing.Bitmap]::new($bmp); $b.Save($png, [Drawing.Imaging.ImageFormat]::Png); $b.Dispose() }
function Shot([string]$name) {
    $bmp = Join-Path $out "$name-html.bmp"
    Tool "shot mxbikes.exe `"$bmp`""
    ToPng $bmp ($bmp -replace 'bmp$', 'png')
    $gl = Join-Path $data 'gl-shot.bmp'
    Remove-Item $gl -ErrorAction SilentlyContinue
    Set-Content (Join-Path $data 'shot.req') 'x'
    for ($i = 0; $i -lt 20 -and -not (Test-Path $gl); $i++) { Start-Sleep -Milliseconds 250 }
    Start-Sleep -Milliseconds 300
    if (Test-Path $gl) { ToPng $gl (Join-Path $out "$name-gl.png") }
}
function LogHas([string]$pat, [int]$sec = 15) {
    for ($i = 0; $i -lt $sec * 2; $i++) { if ((Test-Path $log) -and (Select-String -LiteralPath $log -Pattern $pat -Quiet)) { return $true }; Start-Sleep -Milliseconds 500 }
    return $false
}
function Rect([string]$item) {
    $m = Select-String -LiteralPath $log -Pattern "js: RECT $item (\d+) (\d+)" | Select-Object -Last 1
    if ($m) { return "$($m.Matches[0].Groups[1].Value) $($m.Matches[0].Groups[2].Value)" }
}
$script:fails = 0
function Check([bool]$ok, [string]$what) { if (-not $ok) { $script:fails++ }; "{0}  {1}" -f $(if ($ok) { 'OK  ' } else { 'FAIL' }), $what }

if (Get-Process mxbikes -ErrorAction SilentlyContinue) { throw 'MX Bikes is already running' }
# Apply test settings (windowed mode, self-test page) and ALWAYS restore them at the end
$game = 'C:\Program Files (x86)\Steam\steamapps\common\MX Bikes'
$gIni = Join-Path $game 'mxbikes.ini'; $hIni = Join-Path $game 'plugins\mxb-ui_data\htmlui.ini'
$gOrig = [IO.File]::ReadAllBytes($gIni); $hOrig = [IO.File]::ReadAllBytes($hIni)
(Get-Content $gIni) -replace '^fullscreen=1', 'fullscreen=0' | Set-Content $gIni -Encoding ASCII
(Get-Content $hIni) -replace '^url=.*', 'url=https://mxbui.example/index.html?selftest' -replace '^pages=.*', 'pages=home/main_menu' | Set-Content $hIni -Encoding ASCII   # the test also checks the fallback to the original UI
try {
Remove-Item $log -ErrorAction SilentlyContinue
& (Join-Path $t 'Run-InSession.ps1') -Exe (Join-Path $t 'start-steam-mxb.cmd') -TimeoutSec 10 | Out-Null
Check (LogHas 'Signature scan complete' 30) 'Plugin loaded, signature scan complete (version independent)'
Check (LogHas 'HTML layer ON' 60) 'Main menu reached, HTML layer ON'
Tool 'restore mxbikes.exe'
Start-Sleep 4
Shot '1-main-menu'

$r = Rect 'ID_EXIT'
if ($r) { Tool "click mxbikes.exe $r" }
Check (LogHas 'click id_exit' 10) "Mouse click on HTML button Exit ($r) -> engine event 9"
Check (LogHas 'dialogs \[[^\]]*exit_confirm' 10) 'Game opens exit_confirm, HTML shows it'
Start-Sleep 2
Shot '2-exit'
$r = Rect 'ID_NO'
if ($r) { Tool "click mxbikes.exe $r" }
Check (LogHas 'click id_no' 10) "Click on No ($r) -> dialog closed"
Start-Sleep 2

$r = Rect 'ID_TESTING'
if ($r) { Tool "click mxbikes.exe $r" }
Check (LogHas 'Page: home/testing_setup' 10) "Click on Testing ($r) -> page home/testing_setup"
Check (LogHas 'HTML layer off' 10) 'unsupported page -> automatically classic UI'
Start-Sleep 4
Shot '3-testing-native'

Tool 'close mxbikes.exe'
Start-Sleep 8
Check (-not (Get-Process mxbikes -ErrorAction SilentlyContinue)) 'Game closed cleanly'
Check (LogHas 'Hooks removed' 5) 'Plugin restored the original bytes on exit'
} finally {
    if (Get-Process mxbikes -ErrorAction SilentlyContinue) { Tool 'close mxbikes.exe'; Start-Sleep 8 }
    [IO.File]::WriteAllBytes($gIni, $gOrig); [IO.File]::WriteAllBytes($hIni, $hOrig)
    'Test settings restored'
}
"{0} ({1} failures)" -f $(if ($script:fails) { 'FAILED' } else { 'PASSED' }), $script:fails
