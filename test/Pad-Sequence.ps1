<#
.SYNOPSIS
  Presses gamepad buttons through the plugin's test input (pad.req, test mode only) in a timed sequence - no virtual
  controller is plugged in, so Windows shows no Game Bar prompt (recordings for videos).
.EXAMPLE
  .\Pad-Sequence.ps1 -Seq 'DOWN DOWN wait:500 A wait:3000 B'
#>
param([Parameter(Mandatory)][string]$Seq, [int]$Gap = 400)
$ErrorActionPreference = 'Stop'
$req = Join-Path $env:LOCALAPPDATA 'MXBikesHtmlUI\pad.req'
$bits = @{ UP = 0x1; DOWN = 0x2; LEFT = 0x4; RIGHT = 0x8; START = 0x10; A = 0x1000; B = 0x2000; X = 0x4000; Y = 0x8000; LB = 0x100; RB = 0x200 }
foreach ($t in ($Seq -split '\s+' | Where-Object { $_ })) {
    if ($t -like 'wait:*') { Start-Sleep -Milliseconds ([int]$t.Substring(5)); continue }
    if (-not $bits.ContainsKey($t)) { throw "unknown button $t" }
    Set-Content -LiteralPath $req -Value $bits[$t] -Encoding ASCII
    Start-Sleep -Milliseconds $Gap
}
