param([Parameter(Mandatory)][string]$Original)
$ErrorActionPreference='Stop'
$source=Get-Content "$PSScriptRoot\..\src\update.h" -Raw -Encoding UTF8
$body=[regex]::Match($source,'(?s)LR"PS\((.*?)\)PS"').Groups[1].Value
if (!$body) {throw 'helper missing'}
[void][scriptblock]::Create($body)
$body=$body -replace '(?m)^    \$reply = .*$', '    $reply = $decision'
$game=Join-Path $env:TEMP ([guid]::NewGuid().ToString())
$p=New-Item -ItemType Directory -Path "$game\plugins"
$a="$p\mxbfix.dlo"
$b="$a.disabled"
Copy-Item -LiteralPath $Original -Destination $a
$decision=6
$script=[scriptblock]::Create($body)
& $script
if (Test-Path $b){throw 'missing Runtime Fixes'}
New-Item "$p\mxb_fixes.dlo" -ItemType File | Out-Null
foreach ($decision in -1,7){& $script; if (Test-Path $b){throw 'no consent'}}
$decision=6
& $script
if ((Test-Path $a) -or (Get-FileHash $b).Hash -ne (Get-FileHash $Original).Hash){throw 'switch'}
Copy-Item -LiteralPath $Original -Destination $a
& $script
if (!(Test-Path $a)){throw 'overwrite'}
Rename-Item $b saved
Set-Content $a unknown
& $script
if (!(Test-Path $a)){throw 'unknown version'}
$guard=[regex]::Match($source,'if \(Get-Process -Id \$gameId [^}]*\}').Value
if (!$guard){throw 'guard missing'}
$gameId=$PID
if (& ([scriptblock]::Create($guard+'; return 1'))){throw 'still alive'}
'PASS missing runtime, timeout, decline, accept, existing backup, unknown build, restart timeout'
