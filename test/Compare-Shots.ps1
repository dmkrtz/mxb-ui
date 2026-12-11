<#
.SYNOPSIS
  Pixel comparison of the HTML UI (<name>-webview.png) against the original UI in the same game state (<name>-native.png).
  Both images are produced by Live-Explore.ps1 -Compare. Result: <name>-diff.png = HTML | original | differences (red).
.DESCRIPTION
  A pixel only counts as a difference if the other image has no matching pixel within a 1 px radius (tolerance for
  anti-aliasing). That way real deviations (position, size, colour, missing parts) stay visible.
.EXAMPLE
  .\Compare-Shots.ps1 -Name c169-4          # one pair
  .\Compare-Shots.ps1 -Prefix c169          # all pairs c169-*
#>
param([string]$Name = '', [string]$Prefix = '', [int]$Tol = 48, [int]$Radius = 1)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
if (-not ('MxbDiff' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System; using System.Drawing; using System.Drawing.Imaging; using System.Runtime.InteropServices;
public static class MxbDiff {
    static byte[] Px(Bitmap b, int w, int h) {
        var r = b.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
        var a = new byte[w * h * 4];
        for (int y = 0; y < h; y++) Marshal.Copy(r.Scan0 + y * r.Stride, a, y * w * 4, w * 4);
        b.UnlockBits(r); return a;
    }
    static bool Near(byte[] o, byte[] p, int w, int h, int x, int y, int tol, int rad) {
        int i = (y * w + x) * 4;
        for (int dy = -rad; dy <= rad; dy++) for (int dx = -rad; dx <= rad; dx++) {
            int xx = x + dx, yy = y + dy; if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
            int j = (yy * w + xx) * 4;
            if (Math.Abs(o[i] - p[j]) + Math.Abs(o[i + 1] - p[j + 1]) + Math.Abs(o[i + 2] - p[j + 2]) <= tol) return true;
        }
        return false;
    }
    // Returns: share of differing pixels; out = HTML | original | differences
    public static double Run(string fa, string fb, string fout, int tol, int rad) {
        using (var A = new Bitmap(fa)) using (var B = new Bitmap(fb)) {
            int w = Math.Min(A.Width, B.Width), h = Math.Min(A.Height, B.Height);
            var a = Px(A, w, h); var b = Px(B, w, h); var d = new byte[w * h * 4]; long bad = 0;
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
                int i = (y * w + x) * 4;
                bool ok = Near(a, b, w, h, x, y, tol, rad) && Near(b, a, w, h, x, y, tol, rad);
                byte g = (byte)((b[i] + b[i + 1] + b[i + 2]) / 9);
                if (ok) { d[i] = g; d[i + 1] = g; d[i + 2] = g; } else { bad++; d[i] = 0; d[i + 1] = 0; d[i + 2] = 255; }
                d[i + 3] = 255;
            }
            using (var D = new Bitmap(w, h, PixelFormat.Format32bppArgb)) {
                var r = D.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
                for (int y = 0; y < h; y++) Marshal.Copy(d, y * w * 4, r.Scan0 + y * r.Stride, w * 4);
                D.UnlockBits(r);
                using (var O = new Bitmap(w * 3, h)) using (var g = Graphics.FromImage(O)) {
                    g.DrawImage(A, new Rectangle(0, 0, w, h), new Rectangle(0, 0, w, h), GraphicsUnit.Pixel);
                    g.DrawImage(B, new Rectangle(w, 0, w, h), new Rectangle(0, 0, w, h), GraphicsUnit.Pixel);
                    g.DrawImage(D, new Rectangle(w * 2, 0, w, h), new Rectangle(0, 0, w, h), GraphicsUnit.Pixel);
                    O.Save(fout, ImageFormat.Png);
                }
            }
            return 100.0 * bad / (w * h);
        }
    }
}
'@
}
$live = Join-Path $PSScriptRoot 'live'
$names = if ($Name) { @($Name) } else { Get-ChildItem -LiteralPath $live -Filter "$Prefix-*-native.png" | Sort-Object { [int](($_.BaseName -replace '-native$', '') -replace '^.*-', '') } | ForEach-Object { $_.BaseName -replace '-native$', '' } }
foreach ($n in $names) {
    $a = Join-Path $live "$n-webview.png"; $b = Join-Path $live "$n-native.png"
    if (-not ((Test-Path -LiteralPath $a) -and (Test-Path -LiteralPath $b))) { "  {0}: image pair incomplete" -f $n; continue }
    $p = [MxbDiff]::Run($a, $b, (Join-Path $live "$n-diff.png"), $Tol, $Radius)
    "  Compare {0}: {1:N2} % pixels differ" -f $n, $p
}
