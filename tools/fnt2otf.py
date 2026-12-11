"""Converts an MX Bikes bitmap font into a vector font (.otf): the game's .fnt file itself, or its converted atlas
(img/fonts/<name>.png + .json, made by Convert-MxbUiAssets.ps1).

Each glyph is cut out of the atlas, enlarged, traced (potrace) and stored as CFF outlines with the game's metrics:
advance = A + B + C, bitmap at pen + A (negative A/C = the italic overhang). The line box (ascent + descent) is exactly
the atlas cell, so a CSS line with line-height 1 puts the text where the game draws its cell.

Usage: python -I fnt2otf.py <font.fnt | atlas.json> <out.otf> [--upscale 4] [--threshold 128]
"""
import argparse
import json
import os
import struct
import zlib

from fontTools.fontBuilder import FontBuilder
from fontTools.pens.t2CharStringPen import T2CharStringPen
from PIL import Image
import potrace

UPM = 1000


def read_fnt(path):
    """.fnt: "FNT\0", name[0x104], int size, 256 x {int exists, left, width, right, x1, x2, y1, y2, a, b},
    int kerncount, kerncount x 8 bytes, int w, int h, int len, len bytes (8-byte header + raw deflate, 8-bit alpha)."""
    b = open(path, "rb").read()
    if b[:3] != b"FNT":
        raise SystemExit("%s is not an FNT file" % path)
    o = 4
    name = b[o:o + 0x104].split(b"\0")[0].decode("latin-1"); o += 0x104
    size, = struct.unpack_from("<i", b, o); o += 4
    glyphs = {}
    for c in range(256):
        v = struct.unpack_from("<10i", b, o + c * 40)
        if v[0]:
            glyphs[str(c)] = list(v[1:8])
    o += 256 * 40
    kc, = struct.unpack_from("<i", b, o); o += 4 + kc * 8
    w, h, n = struct.unpack_from("<3i", b, o); o += 12
    alpha = zlib.decompress(b[o + 8:o + n], -15)
    if len(alpha) != w * h:
        raise SystemExit("%s: atlas %d bytes instead of %d" % (path, len(alpha), w * h))
    img = Image.new("RGBA", (w, h), (255, 255, 255, 0))
    img.putalpha(Image.frombytes("L", (w, h), alpha))
    return {"name": name, "size": size, "w": w, "h": h, "glyphs": glyphs}, img


def baseline_of(img, meta):
    """Baseline in cell pixels: bottom ink row of 'H' (fallback: 78 % of the cell)."""
    g = meta["glyphs"].get("72")
    if not g:
        return round(meta["size"] * 0.78)
    a = img.crop((g[3], g[5], g[4], g[6])).getchannel("A")
    w, h = a.size
    px = a.load()
    rows = [y for y in range(h) if any(px[x, y] > 128 for x in range(w))]
    return rows[-1] + 1 if rows else round(meta["size"] * 0.78)


def trace(cell, up, threshold):
    """Outline curves of one glyph cell (alpha), coordinates in enlarged pixels (y down)."""
    a = cell.getchannel("A")
    if up > 1:
        a = a.resize((a.width * up, a.height * up), Image.BICUBIC)
    px = a.load()
    data = [[px[x, y] < threshold for x in range(a.width)] for y in range(a.height)]   # potracer: False = ink
    bm = potrace.Bitmap(data)
    return bm.trace(turdsize=2 * up * up, alphamax=1.0, opticurve=True, opttolerance=0.2)


def glyph_name(code):
    return "uni%04X" % code


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("source", help=".fnt file or atlas .json (with .png next to it)")
    ap.add_argument("out")
    ap.add_argument("--upscale", type=int, default=4)
    ap.add_argument("--threshold", type=int, default=128)
    ap.add_argument("--family", default=None)
    o = ap.parse_args()

    if o.source.lower().endswith(".fnt"):
        meta, img = read_fnt(o.source)
    else:
        meta = json.load(open(o.source, encoding="utf-8"))
        img = Image.open(os.path.splitext(o.source)[0] + ".png").convert("RGBA")
    size = meta["size"]
    s = UPM / size                       # cell pixels -> font units
    base = baseline_of(img, meta)
    ascent, descent = round(base * s), round((size - base) * s)

    order, cmap, metrics, charstrings = [".notdef"], {}, {".notdef": (round(size * 0.5 * s), 0)}, {}
    pen = T2CharStringPen(metrics[".notdef"][0], None)
    charstrings[".notdef"] = pen.getCharString()

    for key, g in sorted(meta["glyphs"].items(), key=lambda kv: int(kv[0])):
        code = int(key)
        A, B, C, x0, x1, y0, y1 = g
        adv = round((A + B + C) * s)
        name = glyph_name(code)
        pen = T2CharStringPen(adv, None)
        if x1 > x0 and y1 > y0:
            up = o.upscale
            for curve in trace(img.crop((x0, y0, x1, y1)), up, o.threshold):
                def P(p):   # enlarged cell pixels (y down) -> font units (y up, baseline 0)
                    return (round((A + p.x / up) * s), round((base - p.y / up) * s))
                pen.moveTo(P(curve.start_point))
                for seg in curve.segments:
                    if seg.is_corner:
                        pen.lineTo(P(seg.c))
                        pen.lineTo(P(seg.end_point))
                    else:
                        pen.curveTo(P(seg.c1), P(seg.c2), P(seg.end_point))
                pen.closePath()
        charstrings[name] = pen.getCharString()
        order.append(name)
        metrics[name] = (adv, 0)
        # the atlas is the game's code page (Windows-1252); map to Unicode
        try:
            uni = ord(bytes([code]).decode("cp1252")) if code >= 128 else code
        except UnicodeDecodeError:
            uni = code
        cmap[uni] = name

    family = o.family or ("MXB " + os.path.splitext(os.path.basename(o.source))[0].capitalize())
    fb = FontBuilder(UPM, isTTF=False)
    fb.setupGlyphOrder(order)
    fb.setupCharacterMap(cmap)
    fb.setupCFF(family.replace(" ", ""), {"FullName": family}, charstrings, {})
    lsb = {}
    for n in order:   # left side bearing = xMin of the outline
        b = fb.font["CFF "].cff.topDictIndex[0].CharStrings[n].calcBounds(fb.font["CFF "].cff.topDictIndex[0].CharStrings)
        lsb[n] = (metrics[n][0], b[0] if b else 0)
    fb.setupHorizontalMetrics(lsb)
    fb.setupHorizontalHeader(ascent=ascent, descent=-descent, lineGap=0)
    fb.setupNameTable({"familyName": family, "styleName": "Regular"})
    fb.setupOS2(version=4, sTypoAscender=ascent, sTypoDescender=-descent, sTypoLineGap=0, usWinAscent=ascent, usWinDescent=descent,
                fsSelection=0x80)   # USE_TYPO_METRICS
    fb.setupPost()
    fb.save(o.out)
    print("%s: %d glyphs, baseline %d/%d px -> %s" % (family, len(order) - 1, base, size, o.out))


if __name__ == "__main__":
    main()
