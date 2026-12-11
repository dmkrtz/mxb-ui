<#
.SYNOPSIS
  Test screen for MX Bikes: the logged-on (disconnected) desktop session is attached to the console, so it is the
  active session and real key presses (SendInput, DirectInput in the game, Steam overlay Shift+Tab, Ctrl+V ...) arrive.
.DESCRIPTION
  -Attach  tscon <session> /dest:console, run once as SYSTEM (a scheduled task that is removed again; tscon needs no
           password then). The session is then unlocked on the physical console (headless box, no monitor attached).
  -Detach  tsdiscon <session>: the session is disconnected again - reconnecting needs the password, as before.
  -Status  query session.
  For debugging and testing on a machine without a monitor (key presses only reach a session on the console).
  Nothing is changed permanently; always -Detach after the tests.
#>
param([switch]$Attach, [switch]$Detach, [switch]$Status)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
function Get-UserSession {
    foreach ($l in (query session 2>$null)) {
        if ($l -match '^\s*>?\s*(\S*)\s+(\S+)\s+(\d+)\s+(\S+)') { if ($Matches[2] -eq $env:USERNAME) { return [int]$Matches[3] } }
        if ($l -match '^\s*>?\s+(\S+)\s+(\d+)\s+(\S+)') { if ($Matches[1] -eq $env:USERNAME) { return [int]$Matches[2] } }
    }
    return $null
}
$id = Get-UserSession
if ($Status -or (-not $Attach -and -not $Detach)) { query session; "session of $($env:USERNAME): $id"; return }
if ($null -eq $id) { throw "no session of $($env:USERNAME)" }
if ($Attach) {
    $name = 'MXB-Test-Console'
    $a = New-ScheduledTaskAction -Execute 'C:\Windows\System32\tscon.exe' -Argument "$id /dest:console"
    $p = New-ScheduledTaskPrincipal -UserId 'S-1-5-18' -LogonType ServiceAccount -RunLevel Highest
    Register-ScheduledTask -TaskPath '\MXB-UI-Test\' -TaskName $name -Action $a -Principal $p -Force | Out-Null
    try {
        Start-ScheduledTask -TaskPath '\MXB-UI-Test\' -TaskName $name
        Start-Sleep 3
        $r = (Get-ScheduledTaskInfo -TaskPath '\MXB-UI-Test\' -TaskName $name).LastTaskResult
        "tscon $id -> console: result $r"
    } finally { Unregister-ScheduledTask -TaskPath '\MXB-UI-Test\' -TaskName $name -Confirm:$false -ErrorAction SilentlyContinue }
} elseif ($Detach) {
    & tsdiscon.exe $id
    "session $id disconnected (exit $LASTEXITCODE)"
}
query session
