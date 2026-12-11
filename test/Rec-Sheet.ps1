# Overview of a dupcap recording: contact sheet of the saved (changed) frames with their time, and the gaps between
# presented frames (stutter). -From/-To limit the time range (ms), -Max the number of frames on the sheet.
param([Parameter(Mandatory)][string]$Dir, [int]$From = 0, [int]$To = 999999, [int]$Max = 48, [int]$Cols = 6, [string]$Out = '', [int]$GapMs = 40)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$Dir = (Resolve-Path -LiteralPath $Dir).Path
$rows = Import-Csv -LiteralPath (Join-Path $Dir 'frames.csv')
$prev = $null
foreach ($r in $rows) {
    $ms = [double]$r.ms
    if ($r.accumulated -notmatch '^\d+$') { "{0,8:N0} ms  {1} {2}" -f $ms, $r.accumulated, $r.file; continue }
    if ($null -ne $prev -and $ms -ge $From -and $ms -le $To -and ($ms - $prev) -gt $GapMs) { "{0,8:N0} ms  gap {1:N0} ms since the previous frame" -f $ms, ($ms - $prev) }
    $prev = $ms
}
$sel = @($rows | Where-Object { $_.saved -eq '1' -and [double]$_.ms -ge $From -and [double]$_.ms -le $To })
"{0} changed frames in range" -f $sel.Count
if ($sel.Count -gt $Max) { $step = $sel.Count / $Max; $sel = @(for ($i = 0; $i -lt $Max; $i++) { $sel[[int][Math]::Floor($i * $step)] }) }
if (-not $sel.Count) { return }
$first = [Drawing.Bitmap]::new((Join-Path $Dir $sel[0].file)); $w = $first.Width; $h = $first.Height; $first.Dispose()
$rowsN = [Math]::Ceiling($sel.Count / $Cols)
$o = New-Object Drawing.Bitmap ($w * $Cols), (($h + 16) * $rowsN)
$g = [Drawing.Graphics]::FromImage($o); $g.Clear([Drawing.Color]::Black)
$f = New-Object Drawing.Font 'Consolas', 9
for ($i = 0; $i -lt $sel.Count; $i++) {
    $x = ($i % $Cols) * $w; $y = [Math]::Floor($i / $Cols) * ($h + 16)
    $b = [Drawing.Bitmap]::new((Join-Path $Dir $sel[$i].file)); $g.DrawImage($b, $x, $y + 16, $w, $h); $b.Dispose()
    $g.DrawString(("{0:N0} ms" -f [double]$sel[$i].ms), $f, [Drawing.Brushes]::Yellow, $x + 2, $y + 1)
}
$g.Dispose()
if (-not $Out) { $Out = Join-Path $Dir 'sheet.png' }
$o.Save($Out, [Drawing.Imaging.ImageFormat]::Png); $o.Dispose()
"Sheet: $Out"
