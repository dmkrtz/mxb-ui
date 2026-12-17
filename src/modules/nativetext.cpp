#include "nativetext.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <unordered_map>
#include <vector>

void logf(const char* fmt, ...);

namespace nativetext {
namespace {

struct Metric { int pre = 0, width = 0, post = 0; };  // pen: +pre, draw width, +post
struct Font {
    std::string name;
    int atlasW = 0;  // smallest power of two that holds all glyphs
    std::unordered_map<uint32_t, unsigned char> byTexel;  // (x0 << 16 | y0) -> char
    Metric metric[256];
    int spaceAdvance = 0;
};
std::vector<Font> g_fonts;

// Per GL texture: which font it is (-1 = not a font, -2 = undecided).
struct TexInfo { int font = -2; int tries = 0; std::vector<int> hits; };
std::unordered_map<unsigned, TexInfo> g_tex;

// window-normalized, top-left origin; origin/advance = pen position and advance (same units)
struct Glyph { unsigned char c; float x0, y0, x1, y1, origin, advance, space; };
std::vector<Glyph> g_cur;
std::mutex g_mx;
std::vector<Glyph> g_last;

// Every other textured quad (sprites: buttons, scrollbar thumbs ...), also when
// drawn invisibly. Window-normalized, top-left origin.
struct Quad { float x0, y0, x1, y1; };
std::vector<Quad> g_curQuads, g_lastQuads;

uint32_t key(int x, int y) { return (uint32_t)(x & 0xffff) << 16 | (uint32_t)(y & 0xffff); }

int lookup(const Font& f, int texW, int texH, float u, float v) {
    int x = (int)std::lround(u * texW), y = (int)std::lround(v * texH);
    auto it = f.byTexel.find(key(x, y));
    return it == f.byTexel.end() ? -1 : it->second;
}

std::string jsonEsc(const std::string& s) {
    std::string r;
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { r += '\\'; r += (char)c; }
        else if (c < 0x20) continue;
        else if (c < 0x80) r += (char)c;
        else { r += (char)(0xC0 | (c >> 6)); r += (char)(0x80 | (c & 0x3F)); }  // latin1 -> utf8
    }
    return r;
}

}  // namespace

unsigned fontTexture(const std::string& name) {
    for (auto& kv : g_tex)
        if (kv.second.font >= 0 && kv.second.font < (int)g_fonts.size() && g_fonts[kv.second.font].name == name) return kv.first;
    return 0;
}

void forgetTexture(unsigned tex) { g_tex.erase(tex); }

bool loadFont(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    std::vector<unsigned char> d;
    unsigned char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) d.insert(d.end(), buf, buf + n);
    fclose(f);
    if (d.size() < 0x10c + 256 * 40 || memcmp(d.data(), "FNT", 3) != 0) return false;
    Font font;
    font.name = path.substr(path.find_last_of("\\/") + 1);
    int maxX = 0, maxY = 0;
    for (int c = 0; c < 256; ++c) {
        const int* r = (const int*)(d.data() + 0x10c + c * 40);
        // record: [valid, pre, width, post, x0, x1, y0, y1, 0, 0] (atlas pixels)
        if (r[0] == 1) font.metric[c] = {r[1], r[2], r[3]};
        if (r[0] != 1 || r[5] <= r[4]) continue;  // invalid / no quad (e.g. space)
        font.byTexel[key(r[4], r[6])] = (unsigned char)c;
        maxX = std::max(maxX, r[5]); maxY = std::max(maxY, r[7]);
    }
    font.spaceAdvance = font.metric[' '].pre + font.metric[' '].width + font.metric[' '].post;
    font.atlasW = 1;
    while (font.atlasW < std::max(maxX, maxY)) font.atlasW <<= 1;
    logf("nativetext: font %s, %zu glyphs, atlas ~%d", font.name.c_str(), font.byTexel.size(), font.atlasW);
    g_fonts.push_back(std::move(font));
    return true;
}

bool wantsQuads() { return !g_fonts.empty(); }
void onGlyphQuad(unsigned tex, int texW, int texH, const float uv[4][2], const float xy[4][2]) {
    if (g_fonts.empty() || texW <= 0 || texH <= 0) return;
    TexInfo& ti = g_tex[tex];
    auto toWindow = [&](float& x0, float& y0, float& x1, float& y1) {
        float xs[4] = {xy[0][0], xy[1][0], xy[2][0], xy[3][0]}, ys[4] = {xy[0][1], xy[1][1], xy[2][1], xy[3][1]};
        x0 = (*std::min_element(xs, xs + 4) + 1) / 2; x1 = (*std::max_element(xs, xs + 4) + 1) / 2;
        y0 = (1 - *std::max_element(ys, ys + 4)) / 2; y1 = (1 - *std::min_element(ys, ys + 4)) / 2;
    };
    if (ti.font == -1) {  // not a font: remember as a sprite quad
        float x0, y0, x1, y1;
        toWindow(x0, y0, x1, y1);
        if (g_curQuads.size() < 8000) g_curQuads.push_back({x0, y0, x1, y1});
        return;
    }

    float u0 = std::min({uv[0][0], uv[1][0], uv[2][0], uv[3][0]});
    float v0 = std::min({uv[0][1], uv[1][1], uv[2][1], uv[3][1]});

    if (ti.font == -2) {  // learn whether this texture is one of our fonts
        if (ti.hits.empty()) ti.hits.assign(g_fonts.size(), 0);
        for (size_t i = 0; i < g_fonts.size(); ++i)
            if (lookup(g_fonts[i], texW, texH, u0, v0) >= 0) ++ti.hits[i];
        if (++ti.tries >= 12) {
            auto best = std::max_element(ti.hits.begin(), ti.hits.end());
            ti.font = (*best >= 11) ? (int)(best - ti.hits.begin()) : -1;
            if (ti.font >= 0) logf("nativetext: texture %u is font %s", tex, g_fonts[ti.font].name.c_str());
        }
        if (ti.font < 0) return;
    }
    int c = lookup(g_fonts[ti.font], texW, texH, u0, v0);
    if (c < 0) return;
    // GL clip space (-1..1, y up) -> window-normalized (0..1, y down)
    float xs[4] = {xy[0][0], xy[1][0], xy[2][0], xy[3][0]}, ys[4] = {xy[0][1], xy[1][1], xy[2][1], xy[3][1]};
    float x0 = (*std::min_element(xs, xs + 4) + 1) / 2, x1 = (*std::max_element(xs, xs + 4) + 1) / 2;
    float y0 = (1 - *std::max_element(ys, ys + 4)) / 2, y1 = (1 - *std::min_element(ys, ys + 4)) / 2;
    // Pen position / advance from the font metrics, so spaces (which have no
    // quad) and kerning can be told apart reliably.
    const Font& f = g_fonts[ti.font];
    const Metric& m = f.metric[c];
    if (m.width <= 0 || x1 <= x0) return;
    float s = (x1 - x0) / m.width;  // window units per atlas pixel
    float origin = x0 - m.pre * s;
    if (g_cur.size() < 20000)
        g_cur.push_back({(unsigned char)c, x0, y0, x1, y1, origin, (m.pre + m.width + m.post) * s, f.spaceAdvance * s});
}

std::atomic<uint64_t> g_frameNo{0};
uint64_t frameNumber() { return g_frameNo; }

// Frame times, to tell a running game from one that hangs (e.g. loading a model).
std::mutex g_timeMx;
ULONGLONG g_frameTimes[256] = {};
size_t g_frameHead = 0;

std::string frameJson() {
    ULONGLONG now = GetTickCount64(), last = 0;
    int recent = 0;
    {
        std::lock_guard<std::mutex> lk(g_timeMx);
        for (ULONGLONG t : g_frameTimes) {
            if (t > last) last = t;
            if (t && now - t <= 500) ++recent;
        }
    }
    char b[96];
    snprintf(b, sizeof b, "{\"frame\":%llu,\"fps\":%d,\"age\":%llu}",
             (unsigned long long)g_frameNo.load(), recent * 2, (unsigned long long)(last ? now - last : 999999));
    return b;
}

void onFrameEnd() {
    ++g_frameNo;  // lets callers tell a frozen game (no frames) from a quiet one
    { std::lock_guard<std::mutex> lk(g_timeMx); g_frameTimes[g_frameHead++ % 256] = GetTickCount64(); }
    std::lock_guard<std::mutex> lk(g_mx);
    g_last.swap(g_cur);
    g_cur.clear();
    g_lastQuads.swap(g_curQuads);
    g_curQuads.clear();
}

std::string quadsJson(float x0, float y0, float x1, float y1) {
    std::vector<Quad> qs;
    { std::lock_guard<std::mutex> lk(g_mx); qs = g_lastQuads; }
    std::string out = "[";
    char b[96];
    for (const Quad& q : qs) {
        if (q.x1 < x0 || q.x0 > x1 || q.y1 < y0 || q.y0 > y1) continue;  // outside the region
        snprintf(b, sizeof b, "%s[%.5f,%.5f,%.5f,%.5f]", out.size() > 1 ? "," : "", q.x0, q.y0, q.x1 - q.x0, q.y1 - q.y0);
        out += b;
    }
    return out + "]";
}

std::string snapshotJson() {
    std::vector<Glyph> gs;
    { std::lock_guard<std::mutex> lk(g_mx); gs = g_last; }
    // Glyphs come in draw order: one string after another. Split where the
    // next glyph is on another baseline or far to the right / left.
    struct Line { std::string text; float x0, y0, x1, y1, pen; };
    std::vector<Line> lines;
    for (const Glyph& g : gs) {
        float h = g.y1 - g.y0;
        bool cont = false;
        if (!lines.empty()) {
            Line& l = lines.back();
            // How many spaces fit between where the pen was and where this glyph starts?
            float sp = g.space > 0 ? (g.origin - l.pen) / g.space : 0;
            cont = std::fabs(g.y0 - l.y0) < h * 0.3f && sp > -0.6f && sp < 3.5f;
            if (cont) for (int i = (int)std::lround(sp); i > 0; --i) l.text += ' ';  // spaces have no quad
        }
        if (cont) {
            Line& l = lines.back();
            l.text += (char)g.c;
            l.x1 = std::max(l.x1, g.x1); l.y1 = std::max(l.y1, g.y1);
            l.pen = g.origin + g.advance;
        } else {
            lines.push_back({std::string(1, (char)g.c), g.x0, g.y0, g.x1, g.y1, g.origin + g.advance});
        }
    }
    std::sort(lines.begin(), lines.end(), [](const Line& a, const Line& b) {
        return std::fabs(a.y0 - b.y0) > 0.004f ? a.y0 < b.y0 : a.x0 < b.x0;
    });
    std::string out = "[";
    char num[128];
    for (size_t i = 0; i < lines.size(); ++i) {
        const Line& l = lines[i];
        snprintf(num, sizeof num, "\",\"x\":%.4f,\"y\":%.4f,\"w\":%.4f,\"h\":%.4f}", l.x0, l.y0, l.x1 - l.x0, l.y1 - l.y0);
        out += (i ? ",{\"text\":\"" : "{\"text\":\"") + jsonEsc(l.text) + num;
    }
    return out + "]";
}

}  // namespace nativetext
