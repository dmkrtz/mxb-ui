# Starts the Steam version (-Edition standalone: the standalone version; not -Game: PowerShell names are case-insensitive, $game is the folder) in windowed mode, clicks -Open (e.g. ID_SETTINGS) in the HTML main menu and
# captures the page (HTML layer + OpenGL image + composite). -Pages controls which pages the HTML takes over.
# -Steps: further clicks "ITEM" (position from the self-test report) one after another, each with a shot.
# Settings are always restored at the end, the game is closed via WM_CLOSE.
param([string]$Pages = 'home/*', [string]$Open = 'ID_SETTINGS', [string[]]$Steps = @(), [string]$Prefix = 'x', [switch]$KeepRunning, [switch]$StepTimes, [string]$Res = '', [switch]$Compare, [string]$Theme = '', [ValidateSet('steam','standalone')][string]$Edition = 'steam', [switch]$NoHtml, [int]$FullscreenValue = 0, [double]$Pause = 5, [double]$OpenWait = 9, [int]$RecordStart = 0, [string]$RecordScale = '', [string[]]$RecordCmds = @(), [int]$SlowCpu = 0, [switch]$PadServe, [switch]$FirstRun, [int]$EarlyShots = 0)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$t = $PSScriptRoot; $out = Join-Path $t 'live'; $data = Join-Path $env:LOCALAPPDATA 'MXBikesHtmlUI'; $log = Join-Path $data 'htmlui.log'
New-Item -ItemType Directory -Force $out | Out-Null
Add-Type -AssemblyName System.Drawing
function Tool([string]$a) { & (Join-Path $t 'Run-InSession.ps1') -Exe (Join-Path $t 'wintool.exe') -Arguments $a -TimeoutSec 20 | Out-Null }
function LogHas([string]$pat, [int]$sec = 15) {
    for ($i = 0; $i -lt $sec * 2; $i++) { if ((Test-Path $log) -and (Select-String -LiteralPath $log -Pattern $pat -Quiet)) { return $true }; Start-Sleep -Milliseconds 500 }
    return $false
}
function LogCount([string]$pat) { if (Test-Path $log) { @(Select-String -LiteralPath $log -Pattern $pat).Count } else { 0 } }
function GlShot([string]$dest) {
    $gl = Join-Path $data 'gl-shot.bmp'; Remove-Item $gl -ErrorAction SilentlyContinue
    Set-Content (Join-Path $data 'shot.req') 'x'
    for ($i = 0; $i -lt 20 -and -not (Test-Path $gl); $i++) { Start-Sleep -Milliseconds 250 }
    Start-Sleep -Milliseconds 300
    if (Test-Path $gl) { $b = [Drawing.Bitmap]::new($gl); $b.Save($dest, [Drawing.Imaging.ImageFormat]::Png); $b.Dispose(); return $true }
    return $false
}
function SetUiMode([string]$m) {
    $n = LogCount "mode.req -> $m"
    Set-Content (Join-Path $data 'mode.req') $m -Encoding ASCII
    for ($i = 0; $i -lt 20 -and (LogCount "mode.req -> $m") -le $n; $i++) { Start-Sleep -Milliseconds 250 }
    Tool 'move mxbikes.exe 521 441'; Start-Sleep -Milliseconds 1200   # let a few frames render
}
# -Compare: capture the same game state once in the classic (original) UI and put it next to the HTML view (*-webview.png).
# Result: <name>-native.png, <name>-diff.png (HTML | original | differences in red) and a line with the share.
function Compare-Native([string]$name) {
    $webview = Join-Path $out "$name-webview.png"; if (-not (Test-Path $webview)) { "  (no HTML shot for comparison)"; return }
    SetUiMode 'native'
    $nat = Join-Path $out "$name-native.png"; $ok = GlShot $nat
    SetUiMode 'html'
    if (-not $ok) { "  (no original shot)"; return }
    $a = [Drawing.Bitmap]::new($webview); $b = [Drawing.Bitmap]::new($nat)
    $w = [Math]::Min($a.Width, $b.Width); $h = [Math]::Min($a.Height, $b.Height)
    $o = New-Object Drawing.Bitmap ($w * 3), $h
    $g = [Drawing.Graphics]::FromImage($o); $g.DrawImage($a, 0, 0, $a.Width, $a.Height); $g.DrawImage($b, $w, 0, $b.Width, $b.Height); $g.Dispose()
    $ra = $a.LockBits((New-Object Drawing.Rectangle 0, 0, $w, $h), 'ReadOnly', 'Format32bppArgb'); $rb = $b.LockBits((New-Object Drawing.Rectangle 0, 0, $w, $h), 'ReadOnly', 'Format32bppArgb')
    $n = $ra.Stride * $h; $pa = New-Object byte[] $n; $pb = New-Object byte[] $n
    [Runtime.InteropServices.Marshal]::Copy($ra.Scan0, $pa, 0, $n); [Runtime.InteropServices.Marshal]::Copy($rb.Scan0, $pb, 0, $n)
    $a.UnlockBits($ra); $b.UnlockBits($rb)
    $d = New-Object Drawing.Bitmap $w, $h; $rd = $d.LockBits((New-Object Drawing.Rectangle 0, 0, $w, $h), 'WriteOnly', 'Format32bppArgb'); $pd = New-Object byte[] ($rd.Stride * $h)
    $bad = 0
    for ($i = 0; $i -lt $n; $i += 4) {
        $diff = [Math]::Abs($pa[$i] - $pb[$i]) + [Math]::Abs($pa[$i + 1] - $pb[$i + 1]) + [Math]::Abs($pa[$i + 2] - $pb[$i + 2])
        $grey = [byte](($pb[$i] + $pb[$i + 1] + $pb[$i + 2]) / 9)
        if ($diff -gt 60) { $bad++; $pd[$i] = 0; $pd[$i + 1] = 0; $pd[$i + 2] = 255 } else { $pd[$i] = $grey; $pd[$i + 1] = $grey; $pd[$i + 2] = $grey }
        $pd[$i + 3] = 255
    }
    [Runtime.InteropServices.Marshal]::Copy($pd, 0, $rd.Scan0, $pd.Length); $d.UnlockBits($rd)
    $g = [Drawing.Graphics]::FromImage($o); $g.DrawImage($d, $w * 2, 0, $w, $h); $g.Dispose()
    $o.Save((Join-Path $out "$name-diff.png"), [Drawing.Imaging.ImageFormat]::Png)
    $o.Dispose(); $d.Dispose(); $a.Dispose(); $b.Dispose()
    "  Compare {0}: {1:N1} % pixels differ" -f $name, (100.0 * $bad / ($w * $h))
}
$script:burstN = 0
function Burst([int]$n, [string]$tag) {   # n quick OpenGL pictures in a row (one every ~0.4 s, half size): <tag>-<nn>-<ms>.png - what the menu scene looks like while it builds up / changes
    Add-Type -AssemblyName System.Drawing
    $sw = [Diagnostics.Stopwatch]::StartNew()
    for ($i = 0; $i -lt $n; $i++) {
        $gl = Join-Path $data 'gl-shot.bmp'; Remove-Item $gl -ErrorAction SilentlyContinue
        $ms = [int]$sw.ElapsedMilliseconds
        Set-Content (Join-Path $data 'shot.req') 'x'
        for ($j = 0; $j -lt 40 -and -not (Test-Path $gl); $j++) { Start-Sleep -Milliseconds 50 }
        Start-Sleep -Milliseconds 120
        if (Test-Path $gl) { try { $b = [Drawing.Bitmap]::new($gl); $sm = New-Object Drawing.Bitmap ([int]($b.Width / 2)), ([int]($b.Height / 2)); $g = [Drawing.Graphics]::FromImage($sm); $g.DrawImage($b, 0, 0, $sm.Width, $sm.Height); $g.Dispose(); $sm.Save((Join-Path $out ("{0}-{1:00}-{2}.png" -f $tag, $i, $ms)), [Drawing.Imaging.ImageFormat]::Png); $sm.Dispose(); $b.Dispose() } catch { } }
    }
}
function Rect([string]$item) {
    $m = Select-String -LiteralPath $log -Pattern ("js: RECT " + [regex]::Escape($item) + " (\d+) (\d+)$") | Select-Object -Last 1
    if ($m) { return "$($m.Matches[0].Groups[1].Value) $($m.Matches[0].Groups[2].Value)" }
}
function Shot([string]$name) {
    Copy-Item (Join-Path $data 'state.json') (Join-Path $out "$name-state.json") -Force -ErrorAction SilentlyContinue
    Tool 'move mxbikes.exe 520 440'; Start-Sleep -Milliseconds 800   # input wakes up WebView frame production (disconnected session)
    $hb = Join-Path $out "$name-html.bmp"; Tool "shot mxbikes.exe `"$hb`""
    $gl = Join-Path $data 'gl-shot.bmp'; Remove-Item $gl -ErrorAction SilentlyContinue
    Set-Content (Join-Path $data 'shot.req') 'x'
    for ($i = 0; $i -lt 20 -and -not (Test-Path $gl); $i++) { Start-Sleep -Milliseconds 250 }
    Start-Sleep -Milliseconds 300
    $h = [Drawing.Bitmap]::new($hb); $g = if (Test-Path $gl) { [Drawing.Bitmap]::new($gl) } else { $null }
    $h.Save((Join-Path $out "$name-html.png"), [Drawing.Imaging.ImageFormat]::Png)
    if ($g) {
        $g.Save((Join-Path $out "$name-gl.png"), [Drawing.Imaging.ImageFormat]::Png)
        # composite: HTML pixels over GL pixels. CAUTION: PrintWindow delivers the HTML layer on black - semi-transparent
        # black areas (e.g. bars top/bottom, 50 % black) cannot be told apart from it and are missing in the image.
        # For such areas check the state in the browser: web\index.html?state=<state.json>
        $o = New-Object Drawing.Bitmap $g.Width, $g.Height
        $rh = $h.LockBits((New-Object Drawing.Rectangle 0, 0, $h.Width, $h.Height), 'ReadOnly', 'Format32bppArgb')
        $rg = $g.LockBits((New-Object Drawing.Rectangle 0, 0, $g.Width, $g.Height), 'ReadOnly', 'Format32bppArgb')
        $ro = $o.LockBits((New-Object Drawing.Rectangle 0, 0, $o.Width, $o.Height), 'WriteOnly', 'Format32bppArgb')
        $n = $g.Width * $g.Height * 4; $bh = New-Object byte[] $n; $bg = New-Object byte[] $n
        [Runtime.InteropServices.Marshal]::Copy($rh.Scan0, $bh, 0, [Math]::Min($n, $h.Width * $h.Height * 4)); [Runtime.InteropServices.Marshal]::Copy($rg.Scan0, $bg, 0, $n)
        for ($i = 0; $i -lt $n; $i += 4) { if (($bh[$i] + $bh[$i + 1] + $bh[$i + 2]) -gt 6) { $bg[$i] = $bh[$i]; $bg[$i + 1] = $bh[$i + 1]; $bg[$i + 2] = $bh[$i + 2] }; $bg[$i + 3] = 255 }
        [Runtime.InteropServices.Marshal]::Copy($bg, 0, $ro.Scan0, $n)
        $h.UnlockBits($rh); $g.UnlockBits($rg); $o.UnlockBits($ro)
        $o.Save((Join-Path $out "$name-composite.png"), [Drawing.Imaging.ImageFormat]::Png); $o.Dispose(); $g.Dispose()
    }
    $h.Dispose()
    # Page content directly from WebView2 (reliable even in a disconnected session) + laid over the GL image.
    # The file is created (empty) right at the request - only the log line "html-shot saved" means done.
    $hs = Join-Path $data 'html-shot.png'; Remove-Item $hs -ErrorAction SilentlyContinue
    $nShot = LogCount 'html-shot saved'
    Set-Content (Join-Path $data 'html.req') 'x'
    for ($i = 0; $i -lt 40 -and (LogCount 'html-shot saved') -le $nShot; $i++) { Start-Sleep -Milliseconds 250 }
    Start-Sleep -Milliseconds 300
    if ((Test-Path $hs) -and (Get-Item $hs).Length -gt 1000 -and (Test-Path (Join-Path $out "$name-gl.png"))) { try {
        $gb = [Drawing.Bitmap]::new((Join-Path $out "$name-gl.png")); $wb = [Drawing.Image]::FromFile($hs)
        $gg = [Drawing.Graphics]::FromImage($gb); $gg.DrawImage($wb, 0, 0, $gb.Width, $gb.Height); $gg.Dispose(); $wb.Dispose()
        $gb.Save((Join-Path $out "$name-webview.png"), [Drawing.Imaging.ImageFormat]::Png); $gb.Dispose()
        # this one has the page's real alpha (black stays black): it IS the composite. The PrintWindow composite above
        # (black = transparent) only stays when the WebView capture failed (a black
        # headings / title bars "transparent" in the images)
        Copy-Item -LiteralPath (Join-Path $out "$name-webview.png") -Destination (Join-Path $out "$name-composite.png") -Force
    } catch { "  (html-shot unusable)" } }
    if ($Compare) { Compare-Native $name }
    "  Shot $name"
}

$game = if ($env:MXBUI_TEST_GAME) { $env:MXBUI_TEST_GAME } elseif ($Edition -eq 'standalone') { 'C:\Program Files\MX Bikes' } else { 'C:\Program Files (x86)\Steam\steamapps\common\MX Bikes' }
function Get-MyGame { Get-Process mxbikes -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path -like ($game.TrimEnd('\') + '\*') } }   # only the game of this edition (not a dedicated server, not another installation)
if (Get-MyGame) { throw 'MX Bikes (' + $game + ') is already running' }
$env:MXBUI_TEST_PID = ''
$gIni = Join-Path $game 'mxbikes.ini'; $hIni = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'PiBoSo\MX Bikes\mxb-ui\htmlui.ini'   # (since 0.10.28 in the save folder, like settings.ini)
$gOrig = [IO.File]::ReadAllBytes($gIni); $hOrig = if (Test-Path -LiteralPath $hIni) { [IO.File]::ReadAllBytes($hIni) } else { $null }   # (htmlui.ini: written by the plugin itself since 0.10.26 - may be missing)
# Back up game settings (the test may change values, everything is restored at the end)
$docs = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'PiBoSo\MX Bikes'
$bak = Join-Path $out ('settings-backup-' + (Get-Date -Format 'HHmmss'))
New-Item -ItemType Directory -Force $bak | Out-Null
Copy-Item (Join-Path $docs 'global.ini') $bak -ErrorAction SilentlyContinue
Copy-Item (Join-Path $docs 'profiles') $bak -Recurse -ErrorAction SilentlyContinue
# also on disk (a crashed/aborted run can then be restored by hand from $bak)
Copy-Item -LiteralPath $gIni (Join-Path $bak 'mxbikes.ini'); Copy-Item -LiteralPath $hIni (Join-Path $bak 'htmlui.ini') -ErrorAction SilentlyContinue
# the player's choices of the plugin (theme ...): <save folder>\mxb-ui\settings.ini - wins over htmlui.ini
# other plugins' settings that a test may change through the Plugins page (e.g. MXBMRP3)
$pIni = Join-Path $docs 'mxbmrp3\mxbmrp3_settings.ini'
$pOrig = if (Test-Path -LiteralPath $pIni) { [IO.File]::ReadAllBytes($pIni) } else { $null }
if ($null -ne $pOrig) { Copy-Item -LiteralPath $pIni (Join-Path $bak 'mxbmrp3_settings.ini') }
$uIni = Join-Path $docs 'mxb-ui\settings.ini'
# the optional modules' settings (camera, idle showcase ...): a step mod:{...} may change them
$mIni = Join-Path $docs 'mxb-ui\modules\config.ini'
$mOrig = if (Test-Path -LiteralPath $mIni) { [IO.File]::ReadAllBytes($mIni) } else { $null }
if ($null -ne $mOrig) { Copy-Item -LiteralPath $mIni (Join-Path $bak 'modules-config.ini') }
$uOrig = if (Test-Path -LiteralPath $uIni) { [IO.File]::ReadAllBytes($uIni) } else { $null }
if ($null -ne $uOrig) { Copy-Item -LiteralPath $uIni (Join-Path $bak 'settings.ini') }
if ($Theme) { New-Item -ItemType Directory -Force (Split-Path $uIni) | Out-Null; Set-Content -LiteralPath $uIni "[htmlui]`r`ntheme=$Theme`r`nwelcome=0" -Encoding ASCII }
(Get-Content $gIni) -replace '^fullscreen=\d', ('fullscreen=' + $FullscreenValue) | Set-Content $gIni -Encoding ASCII   # -FullscreenValue: 0 windowed (default), 2 borderless (test), 1 fullscreen
if ($Res -match '^(\d+)x(\d+)$') { (Get-Content $gIni) -replace '^x=\d+', ('x=' + $Matches[1]) -replace '^y=\d+', ('y=' + $Matches[2]) | Set-Content $gIni -Encoding ASCII }   # window size (restored at the end)
# -FirstRun: the plugin's own first start - htmlui.ini and the plugin's settings are not touched (no self-test: click with at:x,y)
if (-not $FirstRun) {
if (-not (Test-Path -LiteralPath $hIni)) { New-Item -ItemType Directory -Force (Split-Path $hIni) | Out-Null; Copy-Item -LiteralPath (Join-Path (Split-Path $PSScriptRoot -Parent) 'htmlui.ini') -Destination $hIni }   # (no htmlui.ini yet: the defaults, removed again at the end)
(Get-Content $hIni) -replace '^url=.*', 'url=https://mxbui.example/index.html?selftest' -replace '^pages=.*', "pages=$Pages" -replace '^theme=.*', "theme=$Theme" | Set-Content $hIni -Encoding ASCII
if ($SlowCpu -gt 1) { Add-Content -LiteralPath $hIni "slowcpu=$SlowCpu" -Encoding ASCII }   # -SlowCpu N: the HTML runs N times slower (like a slow PC; restored at the end)
}
if ($Theme -and -not (Select-String -LiteralPath $hIni -Pattern '^theme=' -Quiet)) { Add-Content -LiteralPath $hIni "theme=$Theme" -Encoding ASCII }   # older INI without a theme line
$padCmd = Join-Path $env:TEMP 'mxbui-padtool.cmd'
if ($PadServe) {   # -PadServe: a virtual Xbox 360 pad plugged in BEFORE the game starts (the game looks for controllers only then); steps xp:<presses>
    Remove-Item $padCmd -ErrorAction SilentlyContinue
    Start-Process -FilePath (Join-Path $t 'padtool.exe') -ArgumentList @('plug:500', "serve:$padCmd") -WindowStyle Hidden; Start-Sleep 2
}
try {
    Remove-Item $log -ErrorAction SilentlyContinue
    $startCmd = Join-Path $t $(if ($env:MXBUI_TEST_GAME) { 'start-hide-mxb.cmd' } elseif ($Edition -eq 'standalone') { 'start-standalone-mxb.cmd' } else { 'start-steam-mxb.cmd' })
    if ($RecordStart -gt 0) {   # -RecordStart <ms>: record the screen (dupcap, every frame) from just before the game starts (paths without spaces);
        # -RecordScale '/2' = half size, -RecordCmds 'ms=command line' run at those times during the recording (e.g. padtool)
        $rd = Join-Path $out "rec-$Prefix-start"; Remove-Item $rd -Recurse -Force -ErrorAction SilentlyContinue
        & (Join-Path $t 'Run-InSession.ps1') -Exe (Join-Path $t 'dupcap.exe') -Arguments ("$rd $RecordStart$RecordScale 300 `"cmd /c $startCmd`" " + (($RecordCmds | ForEach-Object { $d = $_.Split('=', 2); $d[0] + ' "' + $d[1] + '"' }) -join ' ')) -TimeoutSec ([int]($RecordStart / 1000) + 30) | Select-Object -Last 1
    } else { & (Join-Path $t 'Run-InSession.ps1') -Exe $startCmd -TimeoutSec 10 | Out-Null }
    $gp = $null; for ($i = 0; $i -lt 180 -and -not $gp; $i++) { $gp = @(Get-MyGame); if ($gp.Count -eq 0) { $gp = $null; Start-Sleep -Milliseconds 500 } }
    if (-not $gp) { throw 'The game did not start' }
    if ($gp.Count -ne 1) { throw 'More than one MX Bikes of this installation - not guessing which one to use' }
    $env:MXBUI_TEST_PID = [string]$gp[0].Id; "  Game: PID $($gp[0].Id) $($gp[0].Path)"
    if ($Edition -eq 'standalone') {
        # an unregistered standalone starts with "Login" (nickname / license key): continue with "Demo", enter nothing
        # "Demo" sits at 50 % / 63.6 % of the client area (measured in a 528x297 window: 264,189) - computed from the real
        # window size, so it works on any screen (the fixed 264,189 missed on the 1920x1080 test screen)
        if (LogHas 'Page: login' 60) {
            Start-Sleep 2
            $inf = & (Join-Path $t 'Run-InSession.ps1') -Exe (Join-Path $t 'wintool.exe') -Arguments 'info mxbikes.exe' -TimeoutSec 20
            $cw = 528; $ch = 297; if ("$inf" -match 'client=(\d+)x(\d+)') { $cw = [int]$Matches[1]; $ch = [int]$Matches[2] }
            $sh = [Math]::Min($ch, $cw * 9 / 16); $dx = [int]($cw * 0.5); $dy = [int](($ch - $sh) / 2 + $sh * 189 / 297)   # (the login page is the 16:9 stage, centred: taller windows (5:4) have bars above and below)
            Tool "move mxbikes.exe $dx $dy"; Tool "click mxbikes.exe $dx $dy"; "  Standalone login -> Demo (client ${cw}x$ch, click $dx $dy)"
        }
    }
    if ($EarlyShots -gt 0) { Burst $EarlyShots "early-$Prefix" }
    if ($NoHtml) { if (-not (LogHas 'Page: home/main_menu' 60)) { throw 'Main menu not reached' }; Start-Sleep 2 }   # -NoHtml: the HTML layer is not expected (e.g. compatibility mode test)
elseif (-not (LogHas 'HTML layer ON' 60)) { throw 'Main menu/HTML not reached' }
    Tool 'restore mxbikes.exe'; Start-Sleep 6
    if ($Open) {   # empty = stay in the main menu
        $r = Rect $Open
        "  $Open at $r"
        if (-not $r) { throw "No position for $Open" }
        Tool "click mxbikes.exe $r"; Start-Sleep $OpenWait
    }
    (Select-String -LiteralPath $log -Pattern 'Page:|state:' | Select-Object -Last 2).Line
    Shot "$Prefix-0"
    $k = 1
    foreach ($s in $Steps) {
        $noShot = $s.StartsWith('~'); if ($noShot) { $s = $s.Substring(1) }   # ~step: no screenshot after it (quick sequences)
        if ($StepTimes) { "  [{0}] {1}" -f (Get-Date -Format 'HH:mm:ss.fff'), $s }   # -StepTimes: when each step starts (e.g. to match audiopeak series)
        if ($s -like 'key:*') { Tool ("key mxbikes.exe " + $s.Substring(4)) }
        elseif ($s -like 'spyat:*') {   # mouse to x,y, wait for the tooltip, then record one native frame completely (log "spy")
            $xy = $s.Substring(6).Split(','); Tool "move mxbikes.exe $($xy[0]) $($xy[1])"; Start-Sleep 3
            Set-Content (Join-Path $data 'spy.req') 'x'; Start-Sleep 2
            GlShot (Join-Path $out "$Prefix-spy-$($xy[0])-$($xy[1]).png") | Out-Null
        }
        elseif ($s -like 'tipat:*') {   # HTML: mouse to x,y, wait for the tooltip (1 s), HTML layer + GL image without further mouse movement
            $xy = $s.Substring(6).Split(','); Tool "move mxbikes.exe $($xy[0]) $($xy[1])"; Start-Sleep -Milliseconds 1800
            $nm = "$Prefix-tip-$($xy[0])-$($xy[1])"; $glp = Join-Path $out "$nm-gl.png"; GlShot $glp | Out-Null
            $hs = Join-Path $data 'html-shot.png'; Remove-Item $hs -ErrorAction SilentlyContinue; $nShot = LogCount 'html-shot saved'
            Set-Content (Join-Path $data 'html.req') 'x'
            for ($i = 0; $i -lt 40 -and (LogCount 'html-shot saved') -le $nShot; $i++) { Start-Sleep -Milliseconds 250 }
            Start-Sleep -Milliseconds 300
            if ((Test-Path $hs) -and (Test-Path $glp)) { $gb = [Drawing.Bitmap]::new($glp); $wb = [Drawing.Image]::FromFile($hs); $gg = [Drawing.Graphics]::FromImage($gb); $gg.DrawImage($wb, 0, 0, $gb.Width, $gb.Height); $gg.Dispose(); $wb.Dispose(); $gb.Save((Join-Path $out "$nm-webview.png"), [Drawing.Imaging.ImageFormat]::Png); $gb.Dispose(); "  Tooltip shot $nm" }
        }
        elseif ($s -like 'burst:*') { $q = $s.Substring(6).Split(':'); $script:burstN++; Burst ([int]$q[0]) ("burst-$Prefix-" + $script:burstN) }   # burst:N = N quick GL pictures in a row (no pause)
        elseif ($s -like 'mode:*') { SetUiMode $s.Substring(5) }   # mode:native / mode:html (classic UI or HTML, same game state)
        elseif ($s -like 'mod:*') { Set-Content (Join-Path $data 'modules.req') $s.Substring(4) -Encoding ASCII; Start-Sleep -Milliseconds 700 }   # an event of the MXB-UI settings page (optional modules), e.g. mod:{"type":"step","id":"cam_rot","dir":1}
        elseif ($s -like 'float:*') { Set-Content (Join-Path $data 'float.req') $s.Substring(6) -Encoding ASCII; "  Floating window $($s.Substring(6))"; Start-Sleep 2 }   # open (1) / close (0) the floating plugin window like its key
        elseif ($s -like 'final:*') {   # the game's picture after the HTML layer was drawn into it (in-frame): final:name -> name.png
            $fb = Join-Path $data 'final-shot.bmp'; Remove-Item $fb -ErrorAction SilentlyContinue
            Set-Content (Join-Path $data 'final.req') 'x'
            for ($i = 0; $i -lt 40 -and -not (Test-Path $fb); $i++) { Start-Sleep -Milliseconds 250 }
            Start-Sleep -Milliseconds 300
            if (Test-Path $fb) { $b = [Drawing.Bitmap]::new($fb); $b.Save((Join-Path $out ($s.Substring(6) + '.png')), [Drawing.Imaging.ImageFormat]::Png); $b.Dispose(); "  Final " + $s.Substring(6) + '.png' } else { Write-Warning 'no final-shot (not a test build / the game did not draw?)' }
        }
        elseif ($s -like 'at:*') { $xy = $s.Substring(3).Split(','); "  Click at $($xy[0]) $($xy[1])"; Tool "click mxbikes.exe $($xy[0]) $($xy[1])" }   # click at a fixed window position (e.g. in the classic UI)
        elseif ($s -like 'size:*') { Set-Content (Join-Path $data 'size.req') $s.Substring(5) -Encoding ASCII; Start-Sleep -Milliseconds 1500 }   # resize the game window (client area), also beyond the screen, e.g. size:1920x1080
        elseif ($s -like 'pad:*') { Set-Content (Join-Path $data 'pad.req') $s.Substring(4) -Encoding ASCII; Start-Sleep -Milliseconds 900 }   # gamepad buttons via the plugin's test input (bit mask, e.g. pad:4096 = A)
        elseif ($s -like 'screen:*') { $bmp = Join-Path $out ($s.Substring(7) + '.bmp'); Tool "screen mxbikes.exe $bmp"; if (Test-Path $bmp) { $sb = [Drawing.Bitmap]::new($bmp); $sb.Save([IO.Path]::ChangeExtension($bmp, '.png'), [Drawing.Imaging.ImageFormat]::Png); $sb.Dispose(); Remove-Item $bmp; "  Screen $($s.Substring(7)).png" } }   # real screen capture (incl. what the engine draws last; needs the test screen)
    elseif ($s -like 'place:*') { $xy = $s.Substring(6).Split(','); Tool "place mxbikes.exe $($xy[0]) $($xy[1])" }   # move the game window (screen position)
    elseif ($s -like 'away:*') { Tool "away mxbikes.exe $($s.Substring(5))" }   # another window in front for ms, then back to the game (Alt+Tab away and back)
    elseif ($s -like 'rec:*') {   # rec:<name>:<ms>[:<delay>=<wintool args>;...] - record the screen for ms; wintool commands at their delays (!<command line> = any command)
        $q = $s.Substring(4).Split(':', 3); $rd = Join-Path $out "rec-$Prefix-$($q[0])"; Remove-Item $rd -Recurse -Force -ErrorAction SilentlyContinue
        $ca = @($rd, $q[1]); if ($q.Count -gt 2) { foreach ($c in $q[2].Split(';')) { $d = $c.Split('=', 2); $ca += $d[0]; $ca += '"' + $(if ($d[1].StartsWith('!')) { $d[1].Substring(1) } else { (Join-Path $t 'wintool.exe') + ' ' + $d[1] }) + '"' } }
        & (Join-Path $t 'Run-InSession.ps1') -Exe (Join-Path $t 'dupcap.exe') -Arguments ($ca -join ' ') -TimeoutSec ([int]([int]$q[1].Split('/')[0] / 1000) + 30) | Select-Object -Last 1
    }
    elseif ($s -eq 'reload') { Set-Content (Join-Path $data 'reload.req') 'x'; Start-Sleep 3 }   # load the core again (development hot reload)
    elseif ($s -like 'api:*') { Set-Content (Join-Path $data 'api.req') $s.Substring(4) -Encoding ASCII; Start-Sleep -Milliseconds 1200 }   # call the game API once (standalone numbering), e.g. api:0x13 1 3
    elseif ($s -like 'xpad:*') { $pt = Join-Path $t 'padtool.exe'; $a = @($s.Substring(5).Split(' ') | Where-Object { $_ }); $r = & $pt @a; "  Virtual pad: $($a -join ' ')"; if ($LASTEXITCODE) { $r } }   # real (virtual) Xbox 360 pad via ViGEmBus + padtool.exe, e.g. xpad:RIGHT DOWN:120 B
    elseif ($s -like 'cursor:*') { $xy = $s.Substring(7).Split(','); "  " + ((& (Join-Path $t 'Run-InSession.ps1') -Exe (Join-Path $t 'wintool.exe') -Arguments "cursor mxbikes.exe $($xy[0]) $($xy[1])" -TimeoutSec 20) -join ' '); continue }   # real mouse to x,y: which Windows pointer is shown (hardware pointer)
    elseif ($s -like 'xp:*') { Set-Content $padCmd $s.Substring(3) -Encoding ASCII; "  Pad: $($s.Substring(3))"; for ($i = 0; $i -lt 100 -and (Test-Path $padCmd); $i++) { Start-Sleep -Milliseconds 50 } }   # -PadServe: presses on the plugged-in pad, e.g. xp:START:150 or xp:START:900 (held)
    elseif ($s -like 'copy:*') { $q = $s.Substring(5).Split('>', 2); Copy-Item -LiteralPath $q[0] -Destination $q[1] -Force; "  Copied $($q[0])" }   # copy a file during the run (e.g. the profile's controls.txt before it is restored), copy:<from>><to>
    elseif ($s -like 'req:*') { $q = $s.Substring(4).Split('=', 2); Set-Content (Join-Path $data ($q[0] + '.req')) $q[1] -Encoding ASCII; "  Request $($q[0]) = $($q[1])"; Start-Sleep -Milliseconds 1200 }   # a test request file of the plugin, e.g. req:padmask=16
    elseif ($s -like 'wait:*') { Start-Sleep ([int]$s.Substring(5)) }   # wait, e.g. until the track has loaded
        elseif ($s -like 'skey:*') { $k2 = $s.Substring(5).Split(':'); Tool ("sendkey mxbikes.exe " + $k2[0] + ' ' + $(if ($k2.Count -gt 1) { $k2[1] } else { '120' })) }   # real key press (SendInput), skey:VK:ms
        elseif ($s -like 'sdrag:*') { $c = $s.Substring(6).Split(','); "  Drag $($c -join ' ')"; Tool ("sdrag mxbikes.exe " + ($c -join ' ')) }   # drag with the real mouse (SendInput): sdrag:x1,y1,x2,y2 in client pixels
        elseif ($s -like 'hover:*') { $r = Rect $s.Substring(6); if ($r) { Tool ("move mxbikes.exe " + $r) } }
        elseif ($s -like 'at:*') { $xy = $s.Substring(3).Split(','); "  Click at $($xy[0]) $($xy[1])"; Tool "click mxbikes.exe $($xy[0]) $($xy[1])" }   # click at client pixels (window message)
        elseif ($s -like 'stype:*') { $r = & (Join-Path $t 'Run-InSession.ps1') -Exe (Join-Path $t 'wintool.exe') -Arguments ("stype mxbikes.exe " + $s.Substring(6)) -TimeoutSec 20; "  " + (($r | Out-String).Trim()); if ("$r" -match 'fg=0') { Write-Warning 'typing went nowhere: the game was not in the foreground (console session not active? testConsole-Session.ps1 -Attach)' } }   # type with real key presses (SendInput) + Enter - the result (fg=1: the game had the keyboard) is shown
        elseif ($s -like 'type:*') { & (Join-Path $t 'Run-InSession.ps1') -Exe (Join-Path $t 'wintool.exe') -Arguments ("type mxbikes.exe " + $s.Substring(5)) -TimeoutSec 20 }
        else { $r = Rect $s; if ($r) { "  Click $s at $r"; Tool "click mxbikes.exe $r" } else { "  (no position for $s)" } }
        if ($noShot) { Start-Sleep -Milliseconds 300; continue }
        Start-Sleep $Pause   # after each step (the game needs a moment); -Pause 1.5 for quick runs
        @(Select-String -LiteralPath $log -Pattern 'act |click |rejected|not possible' | Select-Object -Last 1 | ForEach-Object Line)
        Shot "$Prefix-$k"; $k++
    }
} finally {
    if ($PadServe) { Set-Content $padCmd 'quit' -Encoding ASCII }
    if (-not $KeepRunning) {
        $mine = @(Get-MyGame); if ($mine.Count -eq 1) { $env:MXBUI_TEST_PID = [string]$mine[0].Id; Tool 'close mxbikes.exe'; Start-Sleep 8 } elseif ($mine.Count -gt 1) { 'More than one MX Bikes of this installation - not closed' }
        [IO.File]::WriteAllBytes($gIni, $gOrig); if ($FirstRun) { } elseif ($null -ne $hOrig) { [IO.File]::WriteAllBytes($hIni, $hOrig) } else { Remove-Item -LiteralPath $hIni -ErrorAction SilentlyContinue }
        if ($null -ne $pOrig) { [IO.File]::WriteAllBytes($pIni, $pOrig) }
        if ($null -ne $mOrig) { [IO.File]::WriteAllBytes($mIni, $mOrig) }
        if ($null -ne $uOrig) { [IO.File]::WriteAllBytes($uIni, $uOrig) } elseif ($Theme) { Remove-Item -LiteralPath $uIni -ErrorAction SilentlyContinue }
        Copy-Item (Join-Path $bak 'global.ini') $docs -Force -ErrorAction SilentlyContinue
        if (Test-Path (Join-Path $bak 'profiles')) { Copy-Item (Join-Path $bak 'profiles\*') (Join-Path $docs 'profiles') -Recurse -Force }
        'Settings restored (game INI, plugin INI, plugin settings.ini, module settings, MXBMRP3 settings, profile, global.ini)'
    }
}
