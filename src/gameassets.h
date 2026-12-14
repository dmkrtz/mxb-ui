// gameassets.h - the game's own UI graphics, fonts and texts for the HTML pages, made on the player's PC from the
// player's own ui.pkz (they are PiBoSo's: MXB-UI does not ship them). Included by htmlui.cpp (Log, W2U).
// A decision, not a necessity: anyone can open these files in their own game, but we do not redistribute them - so the plugin
// writes them on the player's PC. (A side effect: writing files is what a single antivirus heuristic on VirusTotal reported as
// "BehavesLike...Dropper" for mxbui_core.dll - documented on the Privacy & Safety page and in the MXB Facts notes.)
//
// <web>\img\ui\<name>.png        every ui\*.tga of ui.pkz (but the splash screens)
// <web>\img\fonts\<name>.png     glyph atlas of a game font (white, alpha from the .fnt)
// <web>\img\fonts\<name>.json    its metrics: size, atlas w/h, glyphs[code] = [left, width, right, x1, x2, y1, y2]
// <web>\img\fonts\<name>.otf     the same font as outlines (traced from the atlas): the browser draws it sharp at any size
// <web>\img\strings-<lang>.json  the language texts (ui.pkz, then loose ui\*.str in the game folder, which the game prefers)
// <web>\img\source.txt           what they were made from: made again when ui.pkz or a loose .str file changes
//
// .fnt: "FNT\0", name[0x104], int size, 256 x {int exists, left, width, right, x1, x2, y1, y2, a, b}, int kerncount,
// kerncount x 8 bytes, int w, int h, int len, len bytes (8-byte header + raw deflate, 8-bit alpha).
#pragma once
#include <wincodec.h>
#include <map>
#include <array>
#include <cmath>
#include <algorithm>
extern "C" {
#include "libdeflate.h"
}

namespace gameassets {

static const char* kVersion = "1";   // bump when the output changes: every installation makes its files again

static uint16_t Rd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t Rd32(const uint8_t* p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static int32_t RdI32(const std::vector<uint8_t>& b, size_t o) { return o + 4 <= b.size() ? (int32_t)Rd32(&b[o]) : 0; }

static bool ReadAll(const std::wstring& path, std::vector<uint8_t>& out) {
    FILE* f = _wfopen(path.c_str(), L"rb"); if (!f) return false;
    _fseeki64(f, 0, SEEK_END); long long n = _ftelli64(f); _fseeki64(f, 0, SEEK_SET);
    if (n < 0 || n > (512ll << 20)) { fclose(f); return false; }
    out.resize((size_t)n);
    const bool ok = n == 0 || fread(out.data(), 1, (size_t)n, f) == (size_t)n;
    fclose(f); return ok;
}
static bool WriteAll(const std::wstring& path, const std::string& s) {
    FILE* f = _wfopen(path.c_str(), L"wb"); if (!f) return false;
    const bool ok = fwrite(s.data(), 1, s.size(), f) == s.size(); fclose(f); return ok;
}
static std::string Lower(std::string s) { for (auto& c : s) c = (char)tolower((unsigned char)c); return s; }
static bool EndsWith(const std::string& s, const char* e) { size_t n = strlen(e); return s.size() >= n && Lower(s.substr(s.size() - n)) == e; }
static std::wstring Wide(const std::string& s) { int n = MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, nullptr, 0); std::wstring w(n > 0 ? n - 1 : 0, L'\0'); if (n > 1) MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, &w[0], n); return w; }
static std::string Cp1252ToUtf8(const std::string& s) {
    if (s.empty()) return s;
    int n = MultiByteToWideChar(1252, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0'); MultiByteToWideChar(1252, 0, s.data(), (int)s.size(), &w[0], n);
    int m = WideCharToMultiByte(CP_UTF8, 0, w.data(), n, nullptr, 0, nullptr, nullptr);
    std::string o(m, '\0'); WideCharToMultiByte(CP_UTF8, 0, w.data(), n, &o[0], m, nullptr, nullptr);
    return o;
}
static void JsonStr(std::string& o, const std::string& s) {
    o += '"';
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
        else if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += (char)c;
    }
    o += '"';
}

// ---------- ui.pkz: a plain zip (stored / deflate)
struct Entry { std::string name; std::vector<uint8_t> data; };
static bool ReadZip(const std::vector<uint8_t>& z, std::vector<Entry>& out) {
    if (z.size() < 22) return false;
    size_t e = (size_t)-1;
    for (size_t i = z.size() - 22, stop = z.size() > 65557 ? z.size() - 65557 : 0; ; --i) {
        if (Rd32(&z[i]) == 0x06054b50) { e = i; break; }
        if (i == stop) break;
    }
    if (e == (size_t)-1) return false;
    const unsigned n = Rd16(&z[e + 10]);
    size_t p = Rd32(&z[e + 16]);
    libdeflate_decompressor* d = libdeflate_alloc_decompressor();
    if (!d) return false;
    for (unsigned i = 0; i < n; ++i) {
        if (p + 46 > z.size() || Rd32(&z[p]) != 0x02014b50) break;
        const unsigned flags = Rd16(&z[p + 8]), method = Rd16(&z[p + 10]);
        const uint32_t csize = Rd32(&z[p + 20]), usize = Rd32(&z[p + 24]), loc = Rd32(&z[p + 42]);
        const unsigned fnl = Rd16(&z[p + 28]), exl = Rd16(&z[p + 30]), cml = Rd16(&z[p + 32]);
        if (p + 46 + fnl > z.size()) break;
        std::string name((const char*)&z[p + 46], fnl);
        p += 46 + fnl + exl + cml;
        const size_t slash = name.find_last_of("/\\");
        if (slash != std::string::npos) name = name.substr(slash + 1);
        if (!(EndsWith(name, ".tga") || EndsWith(name, ".fnt") || EndsWith(name, ".str"))) continue;
        if ((flags & 1) || usize > (64u << 20) || loc + 30ull > z.size() || Rd32(&z[loc]) != 0x04034b50) continue;
        const size_t data = (size_t)loc + 30 + Rd16(&z[loc + 26]) + Rd16(&z[loc + 28]);
        if (data + csize > z.size()) continue;
        Entry en; en.name = name; en.data.resize(usize);
        if (method == 0 && csize == usize) memcpy(en.data.data(), &z[data], usize);
        else if (method == 8) {
            if (libdeflate_deflate_decompress(d, &z[data], csize, en.data.data(), usize, nullptr) != LIBDEFLATE_SUCCESS) continue;
        } else continue;
        out.push_back(std::move(en));
    }
    libdeflate_free_decompressor(d);
    return true;
}

// ---------- PNG (WIC), pixels BGRA top-down, not premultiplied
static bool SavePng(IWICImagingFactory* f, const std::wstring& path, int w, int h, const uint32_t* px) {
    IWICStream* s = nullptr; IWICBitmapEncoder* e = nullptr; IWICBitmapFrameEncode* fr = nullptr; IPropertyBag2* pb = nullptr;
    bool ok = false;
    WICPixelFormatGUID pf = GUID_WICPixelFormat32bppBGRA;
    if (SUCCEEDED(f->CreateStream(&s)) && SUCCEEDED(s->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
        SUCCEEDED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &e)) && SUCCEEDED(e->Initialize(s, WICBitmapEncoderNoCache)) &&
        SUCCEEDED(e->CreateNewFrame(&fr, &pb)) && SUCCEEDED(fr->Initialize(pb)) && SUCCEEDED(fr->SetSize(w, h)) &&
        SUCCEEDED(fr->SetPixelFormat(&pf)) && IsEqualGUID(pf, GUID_WICPixelFormat32bppBGRA) &&
        SUCCEEDED(fr->WritePixels(h, w * 4, w * h * 4, (BYTE*)px)) && SUCCEEDED(fr->Commit()) && SUCCEEDED(e->Commit())) ok = true;
    if (pb) pb->Release(); if (fr) fr->Release(); if (e) e->Release(); if (s) s->Release();
    return ok;
}

// ---------- TGA (type 2/3/10/11, 8/24/32 bit) -> BGRA top-down
static bool DecodeTga(const std::vector<uint8_t>& b, int& w, int& h, std::vector<uint32_t>& out) {
    if (b.size() < 18) return false;
    const int idLen = b[0], cmap = b[1], type = b[2];
    w = b[12] | (b[13] << 8); h = b[14] | (b[15] << 8);
    const int bpp = b[16] / 8, desc = b[17];
    if (cmap || (type != 2 && type != 3 && type != 10 && type != 11) || (bpp != 1 && bpp != 3 && bpp != 4) || w <= 0 || h <= 0 || w > 16384 || h > 16384) return false;
    std::vector<uint32_t> px((size_t)w * h);
    size_t p = 18 + idLen, n = 0;
    const size_t total = px.size();
    auto get = [&](size_t o) -> uint32_t {
        if (o + bpp > b.size()) return 0;
        if (bpp == 1) { uint32_t g = b[o]; return 0xFF000000u | (g << 16) | (g << 8) | g; }
        const uint32_t a = bpp == 4 ? b[o + 3] : 255;
        return (a << 24) | ((uint32_t)b[o + 2] << 16) | ((uint32_t)b[o + 1] << 8) | b[o];
    };
    const bool rle = type >= 9;
    while (n < total && p < b.size()) {
        if (!rle) { px[n++] = get(p); p += bpp; continue; }
        const int c = b[p++], cnt = (c & 127) + 1;
        if (c & 128) { const uint32_t v = get(p); p += bpp; for (int i = 0; i < cnt && n < total; i++) px[n++] = v; }
        else for (int i = 0; i < cnt && n < total; i++) { px[n++] = get(p); p += bpp; }
    }
    out.resize(total);
    const bool topDown = (desc & 0x20) != 0;
    for (int y = 0; y < h; y++) memcpy(&out[(size_t)y * w], &px[(size_t)(topDown ? y : h - 1 - y) * w], (size_t)w * 4);
    return true;
}

// ---------- .str: line pairs id / text (code page 1252) -> {"id": "text"} (ids in lower case, the last one wins)
static std::string StrToJson(const std::vector<uint8_t>& b) {
    std::vector<std::string> lines; std::string cur;
    for (uint8_t c : b) { if (c == '\n') { if (!cur.empty() && cur.back() == '\r') cur.pop_back(); lines.push_back(cur); cur.clear(); } else cur += (char)c; }
    if (!cur.empty() && cur.back() == '\r') cur.pop_back();
    lines.push_back(cur);
    std::vector<std::pair<std::string, std::string>> order; std::map<std::string, size_t> at;
    for (size_t i = 0; i + 1 < lines.size(); i += 2) {
        std::string id = lines[i];
        while (!id.empty() && isspace((unsigned char)id.back())) id.pop_back();
        size_t s = 0; while (s < id.size() && isspace((unsigned char)id[s])) ++s;
        id = Lower(id.substr(s));
        if (id.empty()) continue;
        auto it = at.find(id);
        if (it != at.end()) order[it->second].second = lines[i + 1];
        else { at[id] = order.size(); order.push_back({id, lines[i + 1]}); }
    }
    std::string j = "{";
    for (auto& kv : order) { if (j.size() > 1) j += ','; JsonStr(j, Cp1252ToUtf8(kv.first)); j += ':'; JsonStr(j, Cp1252ToUtf8(kv.second)); }
    return j + "}";
}

// ---------- fonts
struct Font {
    std::string name; int size = 0, w = 0, h = 0;
    std::map<int, std::array<int, 7>> glyphs;   // code -> left, width, right, x1, x2, y1, y2
    std::vector<uint8_t> alpha;
};
static bool ReadFnt(const std::vector<uint8_t>& b, Font& f) {
    if (b.size() < 4 + 0x104 + 4 + 256 * 40 + 16 || memcmp(b.data(), "FNT", 3)) return false;
    size_t o = 4;
    f.name.assign((const char*)&b[o], strnlen((const char*)&b[o], 0x104)); o += 0x104;
    f.size = RdI32(b, o); o += 4;
    for (int c = 0; c < 256; c++) {
        const size_t p = o + c * 40;
        if (!RdI32(b, p)) continue;
        std::array<int, 7> g; for (int k = 0; k < 7; k++) g[k] = RdI32(b, p + 4 + k * 4);
        f.glyphs[c] = g;
    }
    o += 256 * 40;
    const int kc = RdI32(b, o); o += 4;
    if (kc < 0 || kc > 100000) return false;
    o += (size_t)kc * 8;
    f.w = RdI32(b, o); f.h = RdI32(b, o + 4); const int len = RdI32(b, o + 8); o += 12;
    if (f.w <= 0 || f.h <= 0 || f.w > 8192 || f.h > 8192 || len < 8 || o + len > b.size() || f.size <= 0 || f.size > 1000) return false;
    f.alpha.resize((size_t)f.w * f.h);
    libdeflate_decompressor* d = libdeflate_alloc_decompressor(); if (!d) return false;
    size_t got = 0;
    const bool ok = libdeflate_deflate_decompress(d, &b[o + 8], len - 8, f.alpha.data(), f.alpha.size(), &got) == LIBDEFLATE_SUCCESS && got == f.alpha.size();
    libdeflate_free_decompressor(d);
    return ok;
}
static std::string FontJson(const Font& f) {
    std::string j = "{\"name\":"; JsonStr(j, Cp1252ToUtf8(f.name));
    j += ",\"size\":" + std::to_string(f.size) + ",\"w\":" + std::to_string(f.w) + ",\"h\":" + std::to_string(f.h) + ",\"glyphs\":{";
    bool first = true;
    for (auto& kv : f.glyphs) {
        if (!first) j += ','; first = false;
        j += "\"" + std::to_string(kv.first) + "\":[";
        for (int k = 0; k < 7; k++) { if (k) j += ','; j += std::to_string(kv.second[k]); }
        j += ']';
    }
    return j + "}}";
}

// --- outlines: each glyph cell is enlarged (bicubic), its 50 % alpha edge is traced (marching squares), simplified, and
// stored as a TrueType font with the game's metrics: advance = A + B + C, bitmap at pen + A; the line box (ascent +
// descent) is exactly the atlas cell, so a CSS line with line-height 1 puts the text where the game draws its cell.
typedef std::vector<std::pair<double, double>> Loop;
// rounding like Python's round() (half to even): the same metrics as the fonts made before
static int Rnd(double v) { return (int)std::nearbyint(v); }
static double Cubic(double x) {   // a = -0.5 (as the bicubic resize the earlier tool used)
    x = fabs(x); const double a = -0.5;
    if (x < 1) return ((a + 2) * x - (a + 3)) * x * x + 1;
    if (x < 2) return (((x - 5) * x + 8) * x - 4) * a;
    return 0;
}
static std::vector<double> Enlarge(const std::vector<double>& a, int w, int h, int up, int& W, int& H) {
    W = w * up; H = h * up;
    auto weights = [&](int outN, int inN, std::vector<int>& first, std::vector<std::vector<double>>& wt) {
        first.resize(outN); wt.resize(outN);
        for (int o = 0; o < outN; o++) {
            const double c = (o + 0.5) / up;
            const int j0 = (int)floor(c - 2), j1 = (int)ceil(c + 2);
            double sum = 0; std::vector<double> ws;
            const int lo = std::max(j0, 0), hi = std::min(j1, inN - 1);
            for (int j = lo; j <= hi; j++) { const double k = Cubic(j + 0.5 - c); ws.push_back(k); sum += k; }
            if (sum != 0) for (auto& v : ws) v /= sum;
            first[o] = lo; wt[o] = ws;
        }
    };
    std::vector<int> fx, fy; std::vector<std::vector<double>> wx, wy;
    weights(W, w, fx, wx); weights(H, h, fy, wy);
    std::vector<double> tmp((size_t)W * h), out((size_t)W * H);
    for (int y = 0; y < h; y++) for (int x = 0; x < W; x++) {
        double s = 0; for (size_t k = 0; k < wx[x].size(); k++) s += wx[x][k] * a[(size_t)y * w + fx[x] + k];
        tmp[(size_t)y * W + x] = std::min(255.0, std::max(0.0, std::round(s)));
    }
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        double s = 0; for (size_t k = 0; k < wy[y].size(); k++) s += wy[y][k] * tmp[(size_t)(fy[y] + k) * W + x];
        out[(size_t)y * W + x] = std::min(255.0, std::max(0.0, std::round(s)));
    }
    return out;
}
// marching squares on a grid with a ring of zeros around it: closed loops, every one with the ink on the same side
static std::vector<Loop> Trace(const std::vector<double>& v, int W, int H) {
    const int GW = W + 2, GH = H + 2;
    const double iso = 127.5;
    auto val = [&](int i, int j) -> double { return (i <= 0 || j <= 0 || i > W || j > H) ? 0.0 : v[(size_t)(j - 1) * W + (i - 1)]; };
    auto key = [&](int i, int j, int vert) -> long long { return ((long long)j * GW + i) * 2 + vert; };
    std::map<long long, std::pair<double, double>> pos;
    std::map<long long, long long> next;
    auto cross = [&](int ia, int ja, int ib, int jb, long long k) {
        if (!pos.count(k)) {
            const double va = val(ia, ja), vb = val(ib, jb), t = (iso - va) / (vb - va);
            pos[k] = { ia - 1 + 0.5 + (ib - ia) * t, ja - 1 + 0.5 + (jb - ja) * t };
        }
    };
    for (int j = 0; j < GH - 1; j++) for (int i = 0; i < GW - 1; i++) {
        // clockwise (y down): top TL->TR, right TR->BR, bottom BR->BL, left BL->TL
        const int ci[5] = { i, i + 1, i + 1, i, i }, cj[5] = { j, j, j + 1, j + 1, j };
        const long long ek[4] = { key(i, j, 0), key(i + 1, j, 1), key(i, j + 1, 0), key(i, j, 1) };
        long long ks[4]; bool enter[4]; int n = 0;
        for (int e = 0; e < 4; e++) {
            const bool ina = val(ci[e], cj[e]) > iso, inb = val(ci[e + 1], cj[e + 1]) > iso;
            if (ina == inb) continue;
            cross(ci[e], cj[e], ci[e + 1], cj[e + 1], ek[e]);
            ks[n] = ek[e]; enter[n] = !ina; n++;
        }
        if (n == 2) { if (enter[0]) next[ks[0]] = ks[1]; else next[ks[1]] = ks[0]; }
        else if (n == 4) {
            const bool center = (val(i, j) + val(i + 1, j) + val(i + 1, j + 1) + val(i, j + 1)) / 4 > iso;
            for (int k = 0; k < 4; k++) if (enter[k]) next[ks[k]] = ks[center ? (k + 3) % 4 : (k + 1) % 4];
        }
    }
    std::vector<Loop> loops; std::map<long long, bool> used;
    for (auto& kv : next) {
        if (used[kv.first]) continue;
        Loop l; long long k = kv.first;
        for (int guard = 0; guard < 1000000; guard++) {
            used[k] = true; l.push_back(pos[k]);
            auto it = next.find(k); if (it == next.end()) break;
            k = it->second; if (k == kv.first) break;
        }
        if (l.size() >= 3) loops.push_back(l);
    }
    return loops;
}
static void Dp(const Loop& l, size_t a, size_t b, double tol, std::vector<bool>& keep) {
    if (b <= a + 1) return;
    const double ax = l[a].first, ay = l[a].second, bx = l[b % l.size()].first, by = l[b % l.size()].second;
    const double dx = bx - ax, dy = by - ay, len = sqrt(dx * dx + dy * dy);
    double best = -1; size_t bi = a;
    for (size_t i = a + 1; i < b; i++) {
        const double px = l[i].first - ax, py = l[i].second - ay;
        const double d = len > 1e-9 ? fabs(px * dy - py * dx) / len : sqrt(px * px + py * py);
        if (d > best) { best = d; bi = i; }
    }
    if (best > tol) { keep[bi] = true; Dp(l, a, bi, tol, keep); Dp(l, bi, b, tol, keep); }
}
static Loop Simplify(const Loop& l, double tol) {
    const size_t n = l.size(); size_t farI = 0; double fd = -1;
    for (size_t i = 1; i < n; i++) { const double dx = l[i].first - l[0].first, dy = l[i].second - l[0].second, d = dx * dx + dy * dy; if (d > fd) { fd = d; farI = i; } }
    std::vector<bool> keep(n, false); keep[0] = keep[farI] = true;
    Dp(l, 0, farI, tol, keep); Dp(l, farI, n, tol, keep);
    Loop o; for (size_t i = 0; i < n; i++) if (keep[i]) o.push_back(l[i]);
    return o;
}
static double Area(const Loop& l) { double a = 0; for (size_t i = 0; i < l.size(); i++) { auto& p = l[i]; auto& q = l[(i + 1) % l.size()]; a += p.first * q.second - q.first * p.second; } return a / 2; }
static bool Inside(const Loop& l, double x, double y) {
    bool c = false;
    for (size_t i = 0, j = l.size() - 1; i < l.size(); j = i++) {
        if (((l[i].second > y) != (l[j].second > y)) && (x < (l[j].first - l[i].first) * (y - l[i].second) / (l[j].second - l[i].second) + l[i].first)) c = !c;
    }
    return c;
}

struct Be { std::string b; void u8(int v) { b += (char)(v & 255); } void u16(int v) { u8(v >> 8); u8(v); } void u32(uint32_t v) { u16((int)(v >> 16)); u16((int)(v & 0xFFFF)); } void pad4() { while (b.size() % 4) b += '\0'; } };
static uint32_t Checksum(const std::string& s) {
    uint32_t sum = 0; const size_t n = (s.size() + 3) & ~(size_t)3;
    for (size_t i = 0; i < n; i += 4) { uint32_t v = 0; for (int k = 0; k < 4; k++) v = (v << 8) | (i + k < s.size() ? (uint8_t)s[i + k] : 0); sum += v; }
    return sum;
}

static std::string MakeFont(const Font& f, const std::string& family) {
    const int UPM = 1000, up = 4;
    const double s = (double)UPM / f.size;
    int base = Rnd(f.size * 0.78);
    auto H = f.glyphs.find(72);
    if (H != f.glyphs.end()) {
        const auto& g = H->second; int last = -1;
        for (int y = g[5]; y < g[6] && y < f.h; y++) for (int x = g[3]; x < g[4] && x < f.w; x++) if (x >= 0 && y >= 0 && f.alpha[(size_t)y * f.w + x] > 128) last = y - g[5];
        if (last >= 0) base = last + 1;
    }
    const int ascent = Rnd(base * s), descent = Rnd((f.size - base) * s);

    struct G { int adv = 0; std::vector<std::vector<std::pair<int, int>>> contours; int xMin = 0, yMin = 0, xMax = 0, yMax = 0; };
    std::vector<G> glyphs(1); glyphs[0].adv = Rnd(f.size * 0.5 * s);
    std::vector<std::pair<int, int>> cmap;   // unicode -> glyph id
    for (auto& kv : f.glyphs) {
        const int code = kv.first; const auto& g = kv.second;
        const int A = g[0], B = g[1], C = g[2], x0 = g[3], x1 = g[4], y0 = g[5], y1 = g[6];
        G out; out.adv = std::max(0, Rnd((A + B + C) * s));
        if (x1 > x0 && y1 > y0 && x0 >= 0 && y0 >= 0 && x1 <= f.w && y1 <= f.h) {
            const int cw = x1 - x0, ch = y1 - y0;
            std::vector<double> cell((size_t)cw * ch);
            for (int y = 0; y < ch; y++) for (int x = 0; x < cw; x++) cell[(size_t)y * cw + x] = f.alpha[(size_t)(y0 + y) * f.w + x0 + x];
            int W, Hh; const std::vector<double> big = Enlarge(cell, cw, ch, up, W, Hh);
            std::vector<Loop> loops;
            for (auto& l : Trace(big, W, Hh)) if (fabs(Area(l)) >= 2.0 * up * up) { Loop sl = Simplify(l, 0.35); if (sl.size() >= 3) loops.push_back(sl); }
            for (size_t li = 0; li < loops.size(); li++) {
                std::vector<std::pair<int, int>> c;
                for (auto& p : loops[li]) {
                    const int X = Rnd((A + p.first / up) * s), Y = Rnd((base - p.second / up) * s);
                    if (c.empty() || c.back() != std::make_pair(X, Y)) c.push_back({X, Y});
                }
                while (c.size() > 1 && c.front() == c.back()) c.pop_back();
                if (c.size() < 3) continue;
                // TrueType: outer contours clockwise, holes counter-clockwise (y up)
                int depth = 0;
                for (size_t lj = 0; lj < loops.size(); lj++) if (lj != li && Inside(loops[lj], loops[li][0].first, loops[li][0].second)) depth++;
                double a = 0; for (size_t i = 0; i < c.size(); i++) { auto& p = c[i]; auto& q = c[(i + 1) % c.size()]; a += (double)p.first * q.second - (double)q.first * p.second; }
                const bool clockwise = a < 0;
                if (clockwise != (depth % 2 == 0)) std::reverse(c.begin(), c.end());
                out.contours.push_back(c);
            }
        }
        bool any = false;
        for (auto& c : out.contours) for (auto& p : c) {
            if (!any) { out.xMin = out.xMax = p.first; out.yMin = out.yMax = p.second; any = true; }
            out.xMin = std::min(out.xMin, p.first); out.xMax = std::max(out.xMax, p.first);
            out.yMin = std::min(out.yMin, p.second); out.yMax = std::max(out.yMax, p.second);
        }
        int uni = code;
        if (code >= 128) { char ch = (char)code; wchar_t wc = 0; if (MultiByteToWideChar(1252, MB_ERR_INVALID_CHARS, &ch, 1, &wc, 1) == 1) uni = wc; }
        cmap.push_back({uni, (int)glyphs.size()});
        glyphs.push_back(out);
    }
    std::sort(cmap.begin(), cmap.end());
    cmap.erase(std::unique(cmap.begin(), cmap.end(), [](auto& a, auto& b) { return a.first == b.first; }), cmap.end());

    // glyf + loca
    Be glyf; std::vector<uint32_t> loca;
    int maxPts = 0, maxCont = 0, gxMin = 0, gyMin = 0, gxMax = 0, gyMax = 0, advMax = 0, minLsb = 0, minRsb = 0, xMaxExt = 0; bool anyBox = false;
    for (auto& g : glyphs) {
        loca.push_back((uint32_t)glyf.b.size());
        advMax = std::max(advMax, g.adv);
        if (g.contours.empty()) continue;
        if (!anyBox) { gxMin = g.xMin; gyMin = g.yMin; gxMax = g.xMax; gyMax = g.yMax; minLsb = g.xMin; minRsb = g.adv - g.xMax; xMaxExt = g.xMax; anyBox = true; }
        gxMin = std::min(gxMin, g.xMin); gyMin = std::min(gyMin, g.yMin); gxMax = std::max(gxMax, g.xMax); gyMax = std::max(gyMax, g.yMax);
        minLsb = std::min(minLsb, g.xMin); minRsb = std::min(minRsb, g.adv - g.xMax); xMaxExt = std::max(xMaxExt, g.xMax);
        int pts = 0; for (auto& c : g.contours) pts += (int)c.size();
        maxPts = std::max(maxPts, pts); maxCont = std::max(maxCont, (int)g.contours.size());
        glyf.u16((int)g.contours.size()); glyf.u16(g.xMin); glyf.u16(g.yMin); glyf.u16(g.xMax); glyf.u16(g.yMax);
        int end = -1; for (auto& c : g.contours) { end += (int)c.size(); glyf.u16(end); }
        glyf.u16(0);   // no instructions
        for (int i = 0; i < pts; i++) glyf.u8(0x01);   // on curve, 16-bit x and y deltas
        int px = 0, py = 0;
        for (auto& c : g.contours) for (auto& p : c) { glyf.u16(p.first - px); px = p.first; }
        for (auto& c : g.contours) for (auto& p : c) { glyf.u16(p.second - py); py = p.second; }
        glyf.pad4();
    }
    loca.push_back((uint32_t)glyf.b.size());
    const int ng = (int)glyphs.size();

    Be head; head.u32(0x00010000); head.u32(0x00010000); head.u32(0); head.u32(0x5F0F3CF5); head.u16(0x0003); head.u16(UPM);
    head.u32(0); head.u32(0); head.u32(0); head.u32(0); head.u16(gxMin); head.u16(gyMin); head.u16(gxMax); head.u16(gyMax);
    head.u16(0); head.u16(8); head.u16(2); head.u16(1); head.u16(0);
    Be hhea; hhea.u32(0x00010000); hhea.u16(ascent); hhea.u16(-descent); hhea.u16(0); hhea.u16(advMax); hhea.u16(minLsb); hhea.u16(minRsb); hhea.u16(xMaxExt);
    hhea.u16(1); hhea.u16(0); hhea.u16(0); for (int i = 0; i < 4; i++) hhea.u16(0); hhea.u16(0); hhea.u16(ng);
    Be maxp; maxp.u32(0x00010000); maxp.u16(ng); maxp.u16(maxPts); maxp.u16(maxCont); maxp.u16(0); maxp.u16(0); maxp.u16(2);
    for (int i = 0; i < 8; i++) maxp.u16(0);   // (maxp 1.0: 32 bytes)
    Be hmtx; for (auto& g : glyphs) { hmtx.u16(g.adv); hmtx.u16(g.contours.empty() ? 0 : g.xMin); }
    long long sumAdv = 0; int nAdv = 0; for (auto& g : glyphs) if (g.adv > 0) { sumAdv += g.adv; nAdv++; }
    Be os2; os2.u16(4); os2.u16(nAdv ? (int)(sumAdv / nAdv) : 0); os2.u16(400); os2.u16(5); os2.u16(0);
    os2.u16(650); os2.u16(600); os2.u16(0); os2.u16(75); os2.u16(650); os2.u16(600); os2.u16(0); os2.u16(350); os2.u16(50); os2.u16(300); os2.u16(0);
    for (int i = 0; i < 10; i++) os2.u8(0);
    os2.u32(3); os2.u32(0); os2.u32(0); os2.u32(0); os2.b += "    ";
    os2.u16(0x00C0);   // REGULAR, USE_TYPO_METRICS
    os2.u16(cmap.empty() ? 0 : std::min(cmap.front().first, 0xFFFF)); os2.u16(cmap.empty() ? 0 : std::min(cmap.back().first, 0xFFFF));
    os2.u16(ascent); os2.u16(-descent); os2.u16(0); os2.u16(ascent); os2.u16(descent); os2.u32(1); os2.u32(0);
    os2.u16(0); os2.u16(0); os2.u16(0); os2.u16(32); os2.u16(1);
    Be cm; {
        std::vector<std::pair<int, int>> segs; for (auto& c : cmap) if (c.first < 0xFFFF) segs.push_back(c);
        const int segCount = (int)segs.size() + 1;
        int sr = 1, es = 0; while (sr * 2 <= segCount) { sr *= 2; es++; } sr *= 2;
        Be t; t.u16(4); t.u16(0); t.u16(0); t.u16(segCount * 2); t.u16(sr); t.u16(es); t.u16(segCount * 2 - sr);
        for (auto& c : segs) t.u16(c.first); t.u16(0xFFFF); t.u16(0);
        for (auto& c : segs) t.u16(c.first); t.u16(0xFFFF);
        for (auto& c : segs) t.u16((c.second - c.first) & 0xFFFF); t.u16(1);
        for (size_t i = 0; i <= segs.size(); i++) t.u16(0);
        t.b[2] = (char)(t.b.size() >> 8); t.b[3] = (char)(t.b.size() & 255);
        cm.u16(0); cm.u16(1); cm.u16(3); cm.u16(1); cm.u32(12); cm.b += t.b;
    }
    Be name; {
        std::string ps; for (char c : family) if (isalnum((unsigned char)c)) ps += c;
        const std::pair<int, std::string> recs[] = { {1, family}, {2, "Regular"}, {3, family}, {4, family}, {6, ps} };
        Be strs; name.u16(0); name.u16(5); name.u16(6 + 5 * 12);
        for (auto& r : recs) {
            const int off = (int)strs.b.size();
            for (char c : r.second) strs.u16((unsigned char)c);
            name.u16(3); name.u16(1); name.u16(0x0409); name.u16(r.first); name.u16((int)r.second.size() * 2); name.u16(off);
        }
        name.b += strs.b;
    }
    Be post; post.u32(0x00030000); post.u32(0); post.u16(-100); post.u16(50); post.u32(0); post.u32(0); post.u32(0); post.u32(0); post.u32(0);
    Be loc; for (auto v : loca) loc.u32(v);

    const std::pair<const char*, std::string*> tables[] = { {"OS/2", &os2.b}, {"cmap", &cm.b}, {"glyf", &glyf.b}, {"head", &head.b}, {"hhea", &hhea.b},
                                                             {"hmtx", &hmtx.b}, {"loca", &loc.b}, {"maxp", &maxp.b}, {"name", &name.b}, {"post", &post.b} };
    const int nt = 10;
    Be file; file.u32(0x00010000); file.u16(nt); file.u16(128); file.u16(3); file.u16(nt * 16 - 128);
    size_t off = 12 + nt * 16; size_t headAt = 0;
    for (auto& t : tables) {
        file.b += std::string(t.first, 4); file.u32(Checksum(*t.second)); file.u32((uint32_t)off); file.u32((uint32_t)t.second->size());
        if (!strcmp(t.first, "head")) headAt = off;
        off += (t.second->size() + 3) & ~(size_t)3;
    }
    for (auto& t : tables) { file.b += *t.second; file.pad4(); }
    const uint32_t adj = 0xB1B0AFBAu - Checksum(file.b);
    for (int k = 0; k < 4; k++) file.b[headAt + 8 + k] = (char)((adj >> (24 - 8 * k)) & 255);
    return file.b;
}

// ---------- the whole job
static std::wstring Stamp(const std::wstring& game) {
    std::wstring s = L"mxbui-assets " + Wide(kVersion);
    WIN32_FILE_ATTRIBUTE_DATA a;
    auto add = [&](const std::wstring& p, const std::wstring& label) {
        if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &a)) return;
        wchar_t b[96]; swprintf(b, 96, L" %lu:%lu:%lu", a.nFileSizeLow, a.ftLastWriteTime.dwHighDateTime, a.ftLastWriteTime.dwLowDateTime);
        s += L"\n" + label + b;
    };
    add(game + L"ui.pkz", L"ui.pkz");
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((game + L"ui\\*.str").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) { do add(game + L"ui\\" + fd.cFileName, std::wstring(L"ui\\") + fd.cFileName); while (FindNextFileW(h, &fd)); FindClose(h); }
    return s;
}
static std::string ReadText(const std::wstring& p) { std::vector<uint8_t> b; if (!ReadAll(p, b)) return ""; return std::string(b.begin(), b.end()); }

// Makes <img> from the game's files if they are missing or were made from other files. Returns true when it wrote them.
static bool Ensure(const std::wstring& game, const std::wstring& img) {
    const std::wstring st = Stamp(game);
    const std::string stamp = W2U(st);
    if (ReadText(img + L"source.txt") == stamp && GetFileAttributesW((img + L"ui\\button1.png").c_str()) != INVALID_FILE_ATTRIBUTES) return false;
    const ULONGLONG t0 = GetTickCount64();
    std::vector<uint8_t> pkz;
    if (!ReadAll(game + L"ui.pkz", pkz)) { Log("game graphics: ui.pkz not found in %s", W2U(game).c_str()); return false; }
    std::vector<Entry> files;
    if (!ReadZip(pkz, files)) { Log("game graphics: ui.pkz could not be read"); return false; }
    pkz.clear(); pkz.shrink_to_fit();
    CreateDirectoryW(img.substr(0, img.size() - 1).c_str(), nullptr);
    CreateDirectoryW((img + L"ui").c_str(), nullptr); CreateDirectoryW((img + L"fonts").c_str(), nullptr);
    const HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IWICImagingFactory* f = nullptr;
    int pngs = 0, fonts = 0, texts = 0, bad = 0;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f)))) {
        for (auto& e : files) {
            const std::string base = e.name.substr(0, e.name.size() - 4);
            if (EndsWith(e.name, ".str")) { if (WriteAll(img + L"strings-" + Wide(base) + L".json", StrToJson(e.data))) texts++; continue; }
            if (EndsWith(e.name, ".tga")) {
                if (Lower(base).rfind("splash", 0) == 0) continue;
                int w, h; std::vector<uint32_t> px;
                if (DecodeTga(e.data, w, h, px) && SavePng(f, img + L"ui\\" + Wide(base) + L".png", w, h, px.data())) pngs++; else bad++;
                continue;
            }
            Font fn;
            if (!ReadFnt(e.data, fn)) { bad++; continue; }
            std::vector<uint32_t> px(fn.alpha.size());
            for (size_t i = 0; i < px.size(); i++) px[i] = ((uint32_t)fn.alpha[i] << 24) | 0x00FFFFFF;
            const std::wstring fb = img + L"fonts\\" + Wide(base);
            std::string fam = "MXB " + base; if (fam.size() > 4) fam[4] = (char)toupper((unsigned char)fam[4]);
            if (SavePng(f, fb + L".png", fn.w, fn.h, px.data()) && WriteAll(fb + L".json", FontJson(fn)) && WriteAll(fb + L".otf", MakeFont(fn, fam))) fonts++; else bad++;
        }
        f->Release();
    }
    if (SUCCEEDED(co)) CoUninitialize();
    // loose language files in the game folder (ui\<language>.str): the game prefers them to ui.pkz
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((game + L"ui\\*.str").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            std::vector<uint8_t> b; std::wstring n = fd.cFileName;
            if (ReadAll(game + L"ui\\" + n, b) && WriteAll(img + L"strings-" + n.substr(0, n.size() - 4) + L".json", StrToJson(b))) texts++;
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    Log("game graphics made from ui.pkz: %d images, %d fonts, %d text files%s (%llu ms)", pngs, fonts, texts, bad ? " - some files could not be read" : "",
        (unsigned long long)(GetTickCount64() - t0));
    if (pngs) WriteAll(img + L"source.txt", stamp);
    return pngs > 0;
}

}  // namespace gameassets
