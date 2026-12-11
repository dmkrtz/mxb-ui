# Converts the UI graphics and fonts of an MX Bikes installation for MXB-UI.
#   -Game <game folder>  (reads ui.pkz)   -Out <...\plugins\mxb_htmlui_data\web\img>
# Result:
#   img\ui\<name>.png     graphics from ui/*.tga (arrows, icons, logo, background ...). The plain color fills
#                         (dialog*.tga) are not needed by the HTML (CSS), they are converted anyway for comparisons.
#   img\fonts\<name>.png  glyph atlas of the game font (white, alpha from the .fnt)
#   img\fonts\<name>.json metrics: size, atlas w/h, glyphs[code] = [left, width, right, x1, x2, y1, y2]
# .fnt format (loader FUN_140209640): "FNT\0", name[0x104], int size, 256 x {int exists, left, width, right,
#   x1, x2, y1, y2, a, b}, int kerncount, kerncount x 8 bytes, int w, int h, int len, len bytes (8-byte header + deflate, 8-bit alpha).
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Game, [Parameter(Mandatory)][string]$Out)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
Add-Type -AssemblyName System.Drawing

$pkz = Join-Path $Game 'ui.pkz'
if (-not (Test-Path -LiteralPath $pkz)) { throw "ui.pkz missing in $Game" }
$tga2png = Join-Path $PSScriptRoot 'tga2png.exe'
if (-not (Test-Path -LiteralPath $tga2png)) { throw "tga2png.exe missing next to the script" }

$uiDir = Join-Path $Out 'ui'; $fontDir = Join-Path $Out 'fonts'
$tmp = Join-Path ([IO.Path]::GetTempPath()) ('mxbui-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $uiDir, $fontDir, $tmp | Out-Null
try {
    $zip = [IO.Compression.ZipFile]::OpenRead($pkz)
    $fonts = @()
    try {
        foreach ($e in $zip.Entries) {
            if ($e.Name -like '*.str') {   # language texts (line pairs id / text) -> strings-<language>.json
                $r = New-Object IO.StreamReader($e.Open(), [Text.Encoding]::GetEncoding(1252))
                $lines = $r.ReadToEnd() -split "`r?`n"; $r.Dispose()
                $map = [ordered]@{}
                for ($i = 0; $i + 1 -lt $lines.Count; $i += 2) { $id = $lines[$i].Trim(); if ($id) { $map[$id.ToLowerInvariant()] = $lines[$i + 1] } }
                [IO.File]::WriteAllText((Join-Path $Out ("strings-" + [IO.Path]::GetFileNameWithoutExtension($e.Name) + ".json")), ($map | ConvertTo-Json -Compress), (New-Object Text.UTF8Encoding $false))
                "Texts $($e.Name): $($map.Count)"
            }
            if ($e.Name -like '*.tga' -or $e.Name -like '*.fnt') {
                $dst = Join-Path $tmp $e.Name
                [IO.Compression.ZipFileExtensions]::ExtractToFile($e, $dst, $true)
                if ($e.Name -like '*.fnt') { $fonts += $dst }
            }
        }
    } finally { $zip.Dispose() }

    # --- loose language files in the game folder (ui\<language>.str, take precedence over ui.pkz in the game)
    Get-ChildItem -LiteralPath (Join-Path $Game 'ui') -Filter *.str -ErrorAction SilentlyContinue | ForEach-Object {
        $lines = [IO.File]::ReadAllText($_.FullName, [Text.Encoding]::GetEncoding(1252)) -split "`r?`n"
        $map = [ordered]@{}
        for ($i = 0; $i + 1 -lt $lines.Count; $i += 2) { $id = $lines[$i].Trim(); if ($id) { $map[$id.ToLowerInvariant()] = $lines[$i + 1] } }
        [IO.File]::WriteAllText((Join-Path $Out ("strings-" + $_.BaseName + ".json")), ($map | ConvertTo-Json -Compress), (New-Object Text.UTF8Encoding $false))
        "Texts $($_.Name) (loose file): $($map.Count)"
    }

    # --- Graphics
    $argList = @()
    Get-ChildItem -LiteralPath $tmp -Filter *.tga | Where-Object { $_.Name -notlike 'splash*' } | ForEach-Object {
        $argList += $_.FullName; $argList += (Join-Path $uiDir ($_.BaseName + '.png'))
    }
    if ($argList.Count) { & $tga2png @argList; if ($LASTEXITCODE -ne 0) { Write-Warning "tga2png reports errors ($LASTEXITCODE)" } }

    # --- Fonts
    foreach ($f in $fonts) {
        $b = [IO.File]::ReadAllBytes($f)
        if ([Text.Encoding]::ASCII.GetString($b, 0, 3) -ne 'FNT') { Write-Warning "$f is not an FNT file"; continue }
        $name = [Text.Encoding]::ASCII.GetString($b, 4, 0x104).Split([char]0)[0]
        $o = 4 + 0x104
        $size = [BitConverter]::ToInt32($b, $o); $o += 4
        $glyphs = @{}
        for ($c = 0; $c -lt 256; $c++) {
            $p = $o + $c * 40
            if ([BitConverter]::ToInt32($b, $p) -ne 0) {
                $glyphs["$c"] = @(1..7 | ForEach-Object { [BitConverter]::ToInt32($b, $p + $_ * 4) })
            }
        }
        $o += 256 * 40
        $kc = [BitConverter]::ToInt32($b, $o); $o += 4 + $kc * 8
        $w = [BitConverter]::ToInt32($b, $o); $h = [BitConverter]::ToInt32($b, $o + 4); $len = [BitConverter]::ToInt32($b, $o + 8); $o += 12
        $sub = New-Object byte[] ($len - 8)
        [Array]::Copy($b, $o + 8, $sub, 0, $len - 8)
        $ds = New-Object IO.Compression.DeflateStream((New-Object IO.MemoryStream -ArgumentList @(, $sub)), [IO.Compression.CompressionMode]::Decompress)
        $ms = New-Object IO.MemoryStream; $ds.CopyTo($ms); $alpha = $ms.ToArray()
        if ($alpha.Length -ne $w * $h) { Write-Warning "$f : atlas $($alpha.Length) bytes instead of $($w*$h)"; continue }
        $argb = New-Object byte[] ($w * $h * 4)
        for ($i = 0; $i -lt $alpha.Length; $i++) { $j = $i * 4; $argb[$j] = 255; $argb[$j + 1] = 255; $argb[$j + 2] = 255; $argb[$j + 3] = $alpha[$i] }
        $bmp = New-Object Drawing.Bitmap $w, $h, ([Drawing.Imaging.PixelFormat]::Format32bppArgb)
        $bd = $bmp.LockBits((New-Object Drawing.Rectangle 0, 0, $w, $h), [Drawing.Imaging.ImageLockMode]::WriteOnly, [Drawing.Imaging.PixelFormat]::Format32bppArgb)
        for ($y = 0; $y -lt $h; $y++) { [Runtime.InteropServices.Marshal]::Copy($argb, $y * $w * 4, [IntPtr]($bd.Scan0.ToInt64() + $y * $bd.Stride), $w * 4) }
        $bmp.UnlockBits($bd)
        $base = [IO.Path]::GetFileNameWithoutExtension($f)
        $bmp.Save((Join-Path $fontDir "$base.png"), [Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
        $json = [ordered]@{ name = $name; size = $size; w = $w; h = $h; glyphs = $glyphs } | ConvertTo-Json -Depth 4 -Compress
        [IO.File]::WriteAllText((Join-Path $fontDir "$base.json"), $json, (New-Object Text.UTF8Encoding $false))
        "Font $base ($name): $($glyphs.Count) glyphs, atlas ${w}x$h"
    }
    "Graphics: $((Get-ChildItem -LiteralPath $uiDir -Filter *.png).Count) PNG"
} finally {
    Remove-Item -LiteralPath $tmp -Recurse -Force -ErrorAction SilentlyContinue
}
