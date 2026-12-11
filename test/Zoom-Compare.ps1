param([string]$Name, [int]$X, [int]$Y, [int]$W, [int]$H, [int]$S = 4, [string]$Out)
# Crop of HTML (top) against original (bottom), magnified
Add-Type -AssemblyName System.Drawing
$live = Join-Path $PSScriptRoot 'live'
$a = [Drawing.Bitmap]::FromFile((Join-Path $live "$Name-webview.png")); $b = [Drawing.Bitmap]::FromFile((Join-Path $live "$Name-native.png"))
$o = New-Object Drawing.Bitmap ($W * $S), ($H * $S * 2 + 6); $g = [Drawing.Graphics]::FromImage($o)
$g.InterpolationMode = 'NearestNeighbor'; $g.PixelOffsetMode = 'Half'; $g.Clear([Drawing.Color]::Magenta)
$g.DrawImage($a, (New-Object Drawing.Rectangle 0, 0, ($W * $S), ($H * $S)), (New-Object Drawing.Rectangle $X, $Y, $W, $H), [Drawing.GraphicsUnit]::Pixel)
$g.DrawImage($b, (New-Object Drawing.Rectangle 0, ($H * $S + 6), ($W * $S), ($H * $S)), (New-Object Drawing.Rectangle $X, $Y, $W, $H), [Drawing.GraphicsUnit]::Pixel)
$g.Dispose(); $o.Save((Join-Path $PSScriptRoot $Out)); $o.Dispose(); $a.Dispose(); $b.Dispose()
