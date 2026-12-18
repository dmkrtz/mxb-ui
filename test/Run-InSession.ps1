# Runs a command once in the logged-on desktop session (scheduled task as the logged-on user),
# waits for it to finish and returns the output. The task is removed afterwards.
param([Parameter(Mandatory)][string]$Exe, [string]$Arguments = '', [int]$TimeoutSec = 120)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
# Live-Explore.ps1 sets MXBUI_TEST_PID to the game it started: wintool then addresses exactly that process (pid:<n>), not whichever
# mxbikes.exe has the biggest window (another MX Bikes - a dedicated server or a development game - may be running)
if ($Exe -like '*wintool.exe' -and $env:MXBUI_TEST_PID) { $Arguments = $Arguments -replace 'mxbikes\.exe', ('pid:' + $env:MXBUI_TEST_PID) }
$user = (Get-CimInstance Win32_ComputerSystem).UserName
if (-not $user) {   # RDP: owner of explorer.exe
    $ex = Get-CimInstance Win32_Process -Filter "Name='explorer.exe'" | Select-Object -First 1
    if ($ex) { $o = Invoke-CimMethod -InputObject $ex -MethodName GetOwner; $user = $o.Domain + '\' + $o.User }
}
if (-not $user) { throw 'No user logged on at the console' }
$out = Join-Path $env:TEMP ('mxbui-run-' + [guid]::NewGuid().ToString('N') + '.txt')
$cmdArgs = '/c ""' + $Exe + '" ' + $Arguments + ' > "' + $out + '" 2>&1"'
$name = 'MXB-HtmlUI-Run'
# conhost --headless: no console window - on Windows 11 cmd.exe would open in Windows Terminal and take the foreground
# from the game (key presses would then go to the terminal)
$a = New-ScheduledTaskAction -Execute 'C:\Windows\System32\conhost.exe' -Argument ('--headless C:\Windows\System32\cmd.exe ' + $cmdArgs) -WorkingDirectory (Split-Path $Exe)
$p = New-ScheduledTaskPrincipal -UserId $user -LogonType Interactive -RunLevel Limited
$s = New-ScheduledTaskSettingsSet -ExecutionTimeLimit (New-TimeSpan -Seconds ($TimeoutSec + 30)) -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries
Register-ScheduledTask -TaskPath '\MXB-UI-Test\' -TaskName $name -Action $a -Principal $p -Settings $s -Force | Out-Null
try {
    Start-ScheduledTask -TaskPath '\MXB-UI-Test\' -TaskName $name
    $t0 = Get-Date
    do { Start-Sleep -Milliseconds 500; $st = (Get-ScheduledTask -TaskPath '\MXB-UI-Test\' -TaskName $name).State }
    while ($st -eq 'Running' -and ((Get-Date) - $t0).TotalSeconds -lt $TimeoutSec)
    if (Test-Path -LiteralPath $out) { Get-Content -LiteralPath $out; Remove-Item -LiteralPath $out -ErrorAction SilentlyContinue }
} finally {
    Unregister-ScheduledTask -TaskPath '\MXB-UI-Test\' -TaskName $name -Confirm:$false -ErrorAction SilentlyContinue
}
