// tga2png <input.tga> <output.png> [...]   - converts TGA (type 2/3/10/11, 8/24/32 bit) to PNG (GDI+)
// For MXB-UI: graphics from ui.pkz of the installed MX Bikes version.
#include <windows.h>
#include <gdiplus.h>
#include <stdio.h>
#include <vector>
using namespace Gdiplus;

static bool PngClsid(CLSID* c) {
    UINT n = 0, sz = 0; GetImageEncodersSize(&n, &sz);
    std::vector<BYTE> buf(sz); ImageCodecInfo* ici = (ImageCodecInfo*)buf.data();
    GetImageEncoders(n, sz, ici);
    for (UINT i = 0; i < n; i++) if (!wcscmp(ici[i].MimeType, L"image/png")) { *c = ici[i].Clsid; return true; }
    return false;
}

static bool Convert(const wchar_t* in, const wchar_t* out, const CLSID& png) {
    FILE* f = _wfopen(in, L"rb"); if (!f) return false;
    std::vector<unsigned char> b; unsigned char tmp[65536]; size_t r;
    while ((r = fread(tmp, 1, sizeof tmp, f)) > 0) b.insert(b.end(), tmp, tmp + r);
    fclose(f);
    if (b.size() < 18) return false;
    int idLen = b[0], cmap = b[1], type = b[2];
    int w = b[12] | (b[13] << 8), h = b[14] | (b[15] << 8), bpp = b[16] / 8, desc = b[17];
    if (cmap || (type != 2 && type != 3 && type != 10 && type != 11) || (bpp != 1 && bpp != 3 && bpp != 4) || w <= 0 || h <= 0) return false;
    std::vector<unsigned> px((size_t)w * h);
    size_t p = 18 + idLen, n = 0, total = px.size();
    auto get = [&](size_t o) -> unsigned {
        if (o + bpp > b.size()) return 0;
        if (bpp == 1) { unsigned g = b[o]; return 0xFF000000u | (g << 16) | (g << 8) | g; }
        unsigned a = bpp == 4 ? b[o + 3] : 255;
        return (a << 24) | (b[o + 2] << 16) | (b[o + 1] << 8) | b[o];
    };
    bool rle = type >= 9;
    while (n < total && p < b.size()) {
        if (!rle) { px[n++] = get(p); p += bpp; continue; }
        int c = b[p++], cnt = (c & 127) + 1;
        if (c & 128) { unsigned v = get(p); p += bpp; for (int i = 0; i < cnt && n < total; i++) px[n++] = v; }
        else for (int i = 0; i < cnt && n < total; i++) { px[n++] = get(p); p += bpp; }
    }
    Bitmap bmp(w, h, PixelFormat32bppARGB);
    BitmapData bd; Rect rc(0, 0, w, h);
    bmp.LockBits(&rc, ImageLockModeWrite, PixelFormat32bppARGB, &bd);
    bool topDown = (desc & 0x20) != 0;
    for (int y = 0; y < h; y++) {
        int src = topDown ? y : (h - 1 - y);
        memcpy((BYTE*)bd.Scan0 + (size_t)y * bd.Stride, &px[(size_t)src * w], (size_t)w * 4);
    }
    bmp.UnlockBits(&bd);
    return bmp.Save(out, &png, nullptr) == Ok;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 3 || (argc - 1) % 2) { fwprintf(stderr, L"tga2png in.tga out.png [...]\n"); return 1; }
    GdiplusStartupInput si; ULONG_PTR tok; GdiplusStartup(&tok, &si, nullptr);
    CLSID png; if (!PngClsid(&png)) return 2;
    int bad = 0;
    for (int i = 1; i + 1 < argc; i += 2) if (!Convert(argv[i], argv[i + 1], png)) { fwprintf(stderr, L"Error: %ls\n", argv[i]); bad++; }
    GdiplusShutdown(tok);
    return bad ? 3 : 0;
}
