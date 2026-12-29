// Per-item-type knowledge: rectangle, whether the game must draw the item itself, state as JSON,
// actions from the HTML. Sources: analysis\specs\slider_edit_misc.md, analysis\specs\list_pull.md,
// Documentation\MXBIKES-HTMLUI-ANALYSIS.md. Included by htmlui.cpp (uses rd<>, JsonStr, G, off::).
#pragma once

namespace items {

// ------------------------------------------------------------------ Helpers
template<class T> inline void Number(std::wstring& s, T value) {
    char b[32];
    auto r = std::to_chars(b, b + sizeof b, value);
    if (r.ec == std::errc{}) s.append(b, r.ptr); else s += L'0';
}
inline void Decimal(std::wstring& s, float v, int precision = 5) {
    if (!(v > -1e6f && v < 1e6f)) v = 0;
    char b[32];
    auto r = std::to_chars(b, b + sizeof b, v, std::chars_format::fixed, precision);
    if (r.ec == std::errc{}) s.append(b, r.ptr); else s += L'0';
}
inline void Coordinates(std::wstring& s, const float* r) {
    s += L'[';
    for (int j = 0; j < 4; ++j) { if (j) s += L','; Decimal(s, r[j]); }
    s += L']';
}
inline void Key(std::wstring& s, const wchar_t* key) { s += L",\""; s += key; s += L"\":"; }
inline void Num(std::wstring& s, const wchar_t* key, int v) { Key(s,key); Number(s,v); }
inline void Unum(std::wstring& s, const wchar_t* key, unsigned v) { Key(s,key); Number(s,v); }
inline void Flt(std::wstring& s, const wchar_t* key, float v) { Key(s,key); Decimal(s,v); }
inline bool Integer(const std::string& value, int& v) {
    auto end = value.data() + value.size();
    auto r = std::from_chars(value.data(), end, v);
    return r.ec == std::errc{} && r.ptr == end;
}
inline void Str(std::wstring& s, const wchar_t* key, const char* p, size_t max) {
    s += L",\""; s += key; s += L"\":"; JsonStr(s, p, max);
}
// Only read pointers from game memory if the page is actually readable (prevents crashes with a changed layout).
// Small cache per 4 KB page so lists with many rows do not need VirtualQuery every time.
inline bool Readable(uintptr_t p) {
    if (p < 0x10000 || p >= 0x7FFFFFFFFFFF) return false;
    static thread_local uintptr_t okPage[64] = {};
    static thread_local int frame = -1;
    if (frame != g_frame) { memset(okPage, 0, sizeof okPage); frame = g_frame; }
    uintptr_t page = p >> 12, slot = page & 63;
    if (okPage[slot] == page) return true;
    MEMORY_BASIC_INFORMATION mi;
    if (!VirtualQuery((void*)p, &mi, sizeof mi) || mi.State != MEM_COMMIT) return false;
    if (mi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return false;
    if ((mi.Protect & 0xff) == PAGE_EXECUTE) return false;
    okPage[slot] = page;
    return true;
}
inline bool Range(uintptr_t p, size_t bytes) {
    if (!bytes || bytes > 0x1000000 || !Readable(p)) return false;
    const auto end = p + bytes - 1;
    for (auto page = (p | uintptr_t(4095)) + 1; page <= end; page += 4096)
        if (!Readable(page)) return false;
    return true;
}
// Cache layout validation per type, but check accessibility for every instance.
inline bool Payload(int type, uintptr_t ptr) {
    // Bytes through the last field read by Rect, Json, CheckType or Act.
    static constexpr size_t span[] = {
        0, 0x27c, 0x230, 0x3e4, 0x418, 0x234, 0x23c,
        0x27c, 0x790, 0xbb8, 0x10c, 0x54, 0x14
    };
    return type >= 1 && type <= 12 && Range(ptr, span[type]);
}
inline bool Header(uintptr_t it) {
    return Range(it, 0x94) && memchr((const void*)(it + 4), 0, 52);
}
inline const char* Entry(uintptr_t buf, uintptr_t offsets, int i, int capacity) {
    if (i < 0 || i >= 100000 || !Readable(buf) || !Readable(offsets) || !Range(offsets + 4*i, 4)) return nullptr;
    int offset = rd<int>(offsets + 4*i);
    if (capacity < 5 || offset < 0 || offset > capacity - 5 || !Range(buf + offset, 4)) return nullptr;
    const int size = rd<int>(buf + offset);
    if (size < 5 || size > capacity - offset || size > 65536 || !Range(buf + offset, size) ||
        *(const char*)(buf + offset + size - 1) != 0) return nullptr;
    return (const char*)(buf + offset + 4);
}


// Text block from the .mnu (0xC0): +0x00 font, +0x44 fontsize (relative to height), +0x48/+0x4c pos, +0x54 align
inline void TextBlock(std::wstring& s, uintptr_t blk) {
    float fs = rd<float>(blk + 0x44);
    int al = rd<int>(blk + 0x54);
    if (!(fs >= 0 && fs < 1)) fs = 0;
    if (al < 0 || al > 2) al = 0;
    Flt(s, L"fs", fs);
    Num(s, L"align", al);
    Flt(s, L"px", rd<float>(blk + 0x48));
    Flt(s, L"py", rd<float>(blk + 0x4C));
    Str(s, L"font", (const char*)blk, 0x40);
}

// Sub-button (0x17C, e.g. spin/slider arrows): +0x08 hover, +0x0C pressed, +0x24/64/A4 sprite1..3, +0xE4 rect
inline void SubButton(std::wstring& s, const wchar_t* key, uintptr_t b) {
    const float* r = (const float*)(b + 0xE4);
    Key(s, key); s += L"{\"rect\":"; Coordinates(s, r);
    Num(s, L"hover", rd<int>(b + 8)); Num(s, L"down", rd<int>(b + 0xC));
    Str(s, L"s1", (const char*)(b + 0x24), 64); Str(s, L"s2", (const char*)(b + 0x64), 64); Str(s, L"s3", (const char*)(b + 0xA4), 64);
    s += L"}";
}

// Text style as a separate object (for items with several styles, e.g. list: cells + header)
inline void TextBlockObj(std::wstring& s, const wchar_t* key, uintptr_t blk) {
    s += L",\""; s += key; s += L"\":{\"_\":0";
    TextBlock(s, blk);
    s += L"}";
}
// Slider model (0x414) as an object: also used for list/editbox scrollbars
inline void SliderModel(std::wstring& s, const wchar_t* key, uintptr_t m) {
    const float* r = (const float*)(m + 4);
    Key(s, key); s += L"{\"rect\":"; Coordinates(s, r);
    Num(s, L"inactive", rd<int>(m)); Flt(s, L"knob", rd<float>(m + 0x30)); Flt(s, L"pos", rd<float>(m + 0x34));
    Str(s, L"s1", (const char*)(m + 0x3C), 64); Str(s, L"s2", (const char*)(m + 0x80), 64);
    if (rd<int>(m + 0x114)) { SubButton(s, L"b1", m + 0x11C); SubButton(s, L"b2", m + 0x298); }
    s += L"}";
}

// Rectangle (normalized 0..1) in game order x1, x2, y1, y2
inline bool Rect(uintptr_t item, float r[4]) {
    uintptr_t sub = rd<uintptr_t>(item + 0x88);
    if (!Payload(rd<int>(item + 0x38), sub)) return false;
    uint32_t o;
    switch (rd<int>(item + 0x38)) {
    case off::IT_BUTTON:   o = 0xE4; break;
    case off::IT_TAB:      o = 0x98; break;
    case off::IT_SPIN:     o = 0x00; break;
    case off::IT_SLIDER:   o = 0x04; break;
    case off::IT_CHECKBOX: o = 0xA4; break;
    case off::IT_RADIO:    o = 0xA4; break;
    case off::IT_EDITBOX:  o = 0x00; break;
    case off::IT_LIST:     o = 0xD0; break;
    case off::IT_PULL:     o = 0x08; break;
    case off::IT_TEXT:     o = 0x00; break;
    case off::IT_BITMAP:   o = 0x44; break;
    case off::IT_DARKBOX:  o = 0x00; break;
    default: return false;
    }
    const float* f = (const float*)(sub + o);
    for (int i = 0; i < 4; i++) r[i] = f[i];
    return true;
}

// Must the game keep drawing/handling this item itself?
//  - 3D view surfaces (item +0x90, set via API 0x106; drawn via msg 0x13), e.g. idd_home
//  - bitmaps without a sprite in the .mnu whose texture the game sets at runtime (API 0x10c)
// Custom (3D/drawn) surfaces that the HTML rebuilds itself when the required data is available
// Off since 2026-12-03: the input display is captured while drawing, like the key indicators (exact geometry
// of the original). If capturing fails, it stays native. The rebuild (monitor:"input") remains in the code as a fallback.
static const bool kHtmlMonitor = false;
inline bool HtmlMonitor(uintptr_t item) {
    return kHtmlMonitor && G.cmdInput && G.gInputHandles && _stricmp((const char*)(item + 4), "ID_CONTROLS") == 0;
}
// Self-drawn surfaces (item +0x90 without 3D), e.g. key indicators ID_*_STATE (Settings > Input 2/3):
// htmlui.cpp (DrawNativeItem/ApiSpy) records which engine commands the game issues while drawing. Fills, quads,
// texts or input reads -> 2D, the HTML redraws it (no cut-out). Only other commands (3D view) -> stays native.
struct Prim {                                              // one draw command, coordinates normalized (1600 x 900 = 1 x 1)
    char kind;                                             // 'f' fill (x1,y1,x2,y2), 'p' quad/line (4 points), 't' text (x,y,size)
    float v[8]; unsigned color; int align; std::string text;
};
struct Custom { int kind = 0; std::vector<Prim> prims; };   // kind 0 = unknown, 1 = 2D (HTML), 2 = native
inline std::unordered_map<std::string, Custom>& Customs() { static std::unordered_map<std::string, Custom> m; return m; }
inline Custom* CustomOf(uintptr_t item) {
    auto f = Customs().find((const char*)(item + 4));
    return f == Customs().end() ? nullptr : &f->second;
}
inline bool Custom2D(uintptr_t item) { Custom* c = rd<int>(item + 0x90) ? CustomOf(item) : nullptr; return c && c->kind == 1; }

inline bool NativeKeep(uintptr_t item) {
    if (rd<int>(item + 0x90)) return !HtmlMonitor(item) && !Custom2D(item);
    if (rd<int>(item + 0x38) == off::IT_BITMAP) {
        uintptr_t sub = rd<uintptr_t>(item + 0x88);
        if (Range(sub, 5) && *(const char*)(sub + 4) == 0 && rd<int>(sub) != 0) return true;
    }
    return false;
}

// Plausibility check of the hard-coded type offsets against real data (once per type, result is cached).
// 1 = match, -1 = mismatch (dialogs with this type stay in the original UI), 0 = not checked yet.
static int typeState[13] = {0};
inline bool In01(const float* r) { for (int i = 0; i < 4; i++) if (!(r[i] >= -0.01f && r[i] <= 1.01f)) return false; return r[1] >= r[0] && r[3] >= r[2]; }
inline bool Bool01(int v) { return v == 0 || v == 1; }
inline int CheckType(uintptr_t item) {
    int t = rd<int>(item + 0x38);
    if (t < 1 || t > 12) return -1;
    uintptr_t sub = rd<uintptr_t>(item + 0x88);
    if (!sub) return 0;
    if (!Payload(t, sub)) return -1;
    if (typeState[t]) return typeState[t];
    bool ok = true;
    float r[4];
    if (Rect(item, r) && !In01(r)) ok = false;
    switch (t) {
    case off::IT_TAB:      ok = ok && Bool01(rd<int>(sub + 0x130)); break;
    case off::IT_SLIDER: { int n = rd<int>(sub + 0x20), v = rd<int>(sub + 0x2C);
                           ok = ok && n >= 0 && n < 1000000 && v >= 0 && v <= n && Bool01(rd<int>(sub + 0x414)); break; }
    case off::IT_CHECKBOX: ok = ok && Bool01(rd<int>(sub + 0xA0)); break;
    case off::IT_RADIO:    ok = ok && Bool01(rd<int>(sub + 0xA0)) && rd<int>(sub + 0x140) == rd<int>(sub + 0xA0); break;
    case off::IT_EDITBOX: { uintptr_t tx = rd<uintptr_t>(sub + 0x158); int len = rd<int>(sub + 0x154);
                           ok = ok && len >= 1 && len < 1000000 && Range(tx, len) && (int)strnlen((const char*)tx, len) == len - 1; break; }
    case off::IT_LIST:   { int n = rd<int>(sub + 8), c = rd<int>(sub + 0x20);
                           ok = ok && n >= 0 && n < 100000 && c >= 0 && c <= 20 && Bool01(rd<int>(sub + 4)) && (n == 0 || Readable(rd<uintptr_t>(sub + 0x108))); break; }
    case off::IT_PULL:   { int n = rd<int>(sub + 0x4C8), s = rd<int>(sub + 0x4D0);
                           ok = ok && n >= 0 && n < 100000 && s >= 0 && s <= n && Bool01(rd<int>(sub + 4)) && (n == 0 || Readable(rd<uintptr_t>(sub + 0x4E0))); break; }
    default: break;
    }
    static int fails[13] = {0}; static ULONGLONG last[13] = {0};   // one odd item (e.g. caught while the game builds
    if (!ok && GetTickCount64() - last[t] < 1000) return -1;              // it) does not decide: 3 checks, 1 s apart
    if (!ok) last[t] = GetTickCount64();
    if (!ok && ++fails[t] < 3) { Log("Type %d: structure check odd (item %s, %d of 3) - original UI for now", t, (const char*)(item + 4), fails[t]); return -1; }
    typeState[t] = ok ? 1 : -1;
    Log("Type %d: structure check %s (item %s)", t, ok ? "ok" : "FAILED -> dialogs with this type stay in the original UI", (const char*)(item + 4));
    return typeState[t];
}
inline bool Supported(int type) { return type >= 1 && type <= 12 && typeState[type] >= 0; }

// ------------------------------------------------------------------ State
static const int MAX_LIST_ROWS = 3000;

// the sprite handles of the image cells seen in lists (a cell of a column with type bit 0 holds the game's sprite handle): the plugin reads
// their pictures from the game at the frame end (sprites.h) and sends them to the page once
inline std::vector<int>& SpriteWants() { static std::vector<int> v; return v; }
inline void ListJson(std::wstring& s, uintptr_t L) {
    int count = rd<int>(L + 8), cols = rd<int>(L + 0x20);
    if (count < 0 || count > 100000) count = 0;
    if (cols < 0 || cols > 20) cols = 0;
    Num(s, L"selectable", rd<int>(L + 4));
    Num(s, L"count", count);
    Num(s, L"scroll", rd<int>(L + 0xC));
    Num(s, L"visRows", rd<int>(L + 0xC8));
    Flt(s, L"rowH", rd<float>(L + 0xCC));
    Num(s, L"sortbar", rd<int>(L + 0x1EC));
    Flt(s, L"sortbarH", rd<float>(L + 0x1F8));
    Num(s, L"sortCol", rd<int>(L + 0x358) - 1);
    Num(s, L"sortDesc", rd<int>(L + 0x35C));
    Unum(s, L"c1", rd<unsigned>(L + 0x118)); Unum(s, L"c2", rd<unsigned>(L + 0x11C));
    Unum(s, L"c3", rd<unsigned>(L + 0x120)); Unum(s, L"back", rd<unsigned>(L + 0x124));
    Num(s, L"fit", rd<int>(L + 0x128)); Num(s, L"fitRows", rd<int>(L + 0xC4));   // background only as tall as the rows (FUN_1401ff770)
    TextBlock(s, L + 0x12C);                                                     // cell text style (fs, align, px, py, font)
    TextBlockObj(s, L"hs", L + 0x1FC);                                           // header text style
    Unum(s, L"hc1", rd<unsigned>(L + 0x2BC)); Unum(s, L"hc2", rd<unsigned>(L + 0x2C0)); Unum(s, L"hc3", rd<unsigned>(L + 0x2C4));
    Unum(s, L"hback", rd<unsigned>(L + 0x2C8)); Num(s, L"sortFlag", rd<int>(L + 0x2CC));
    if (rd<int>(L + 0x370)) { Flt(s, L"sbw", rd<float>(L + 0x374)); SliderModel(s, L"sb", L + 0x378); }
    uintptr_t order = rd<uintptr_t>(L + 0x108), offs = rd<uintptr_t>(L + 0x100), buf = rd<uintptr_t>(L + 0xF0);
    int selPos = rd<int>(L + 0x10) ? rd<int>(L + 0x14) : -1;
    int selRow = (selPos >= 0 && selPos < count && Readable(order) && Range(order + 4*selPos, 4)) ? rd<int>(order + 4 * selPos) : -1;
    Num(s, L"sel", selRow);
    s += L",\"cols\":[";
    for (int c = 0; c < cols; c++) {
        if (c) s += L',';
        s += L"{\"w\":"; Decimal(s, rd<float>(L + 0x24 + 4 * c));
        Num(s, L"type", rd<int>(L + 0x74 + 4 * c)); Key(s, L"head");
        uintptr_t heads = rd<uintptr_t>(L + 0x1F0);                       // pointer to char[20][32] (header text ids)
        JsonStr(s, Readable(heads) && Range(heads + 32*c, 32) ? (const char*)(heads + 32 * c) : "", 32);
        s += L"}";
    }
    s += L"],\"rows\":[";
    if (Readable(order) && Readable(offs) && Readable(buf)) {
        int n = count < MAX_LIST_ROWS ? count : MAX_LIST_ROWS;
        bool emitted = false;
        for (int pos = 0; pos < n; pos++) {
            if (!Range(order + 4*pos, 4)) break;
            int row = rd<int>(order + 4 * pos);
            if (row < 0 || row >= count) continue;
            if (!Range(offs + 4*row, 4)) continue;
            const int offset = rd<int>(offs + 4*row);
            const int capacity = rd<int>(L + 0xE8);
            if (capacity < 8 || offset < 0 || offset > capacity - 8 || !Range(buf + offset, 8)) continue;
            uintptr_t rec = buf + offset;
            int size = rd<int>(rec);
            if (size < 8 || size > capacity - offset || size >= 65536 || !Range(rec, size)) continue;
            if (emitted) s += L',';
            emitted = true;
            s += L"{\"i\":"; Number(s, row); Num(s, L"d", rd<int>(rec + 4)); s += L",\"c\":[";
            uintptr_t cell = rec + 8, end = rec + size;
            for (int c = 0; c < cols && cell + 8 < end; c++) {
                const char* t = (const char*)(cell + 8);
                const size_t available = end - cell - 8;
                const size_t length = strnlen(t, available);
                if (length == available) break;
                if (c) s += L',';
                s += L"{\"k\":"; Number(s, rd<unsigned>(cell)); Num(s, L"v", rd<int>(cell + 4)); Key(s, L"t");
                if ((rd<int>(L + 0x74 + 4 * c) & 1) && rd<unsigned>(cell) > 0 && rd<unsigned>(cell) < 100000 && SpriteWants().size() < 512) SpriteWants().push_back((int)rd<unsigned>(cell));
                JsonStr(s, t, length < 256 ? length : 256);
                s += L"}";
                cell += 8 + length + 1;
            }
            s += L"]}";
        }
    }
    s += L"]";
}

inline void PullJson(std::wstring& s, uintptr_t P) {
    int count = rd<int>(P + 0x4C8);
    if (count < 0 || count > 100000) count = 0;
    Num(s, L"open", rd<int>(P + 4));
    Num(s, L"noSel", rd<int>(P + 0x18));
    Num(s, L"search", rd<int>(P + 0x20));
    Num(s, L"sel", rd<int>(P + 0x4D0) - 1);
    Num(s, L"visRows", rd<int>(P + 0x3D0));
    Unum(s, L"color", rd<unsigned>(P + 0x3C8)); Unum(s, L"back", rd<unsigned>(P + 0x3CC));
    Unum(s, L"pullBack", rd<unsigned>(P + 0x3D8)); Unum(s, L"pullC1", rd<unsigned>(P + 0x3DC)); Unum(s, L"pullC2", rd<unsigned>(P + 0x3E0));
    { const float* r = (const float*)(P + 0x88); const float* a = (const float*)(P + 0x3E8);
      Key(s, L"box"); Coordinates(s, r); Key(s, L"arrowRect"); Coordinates(s, a); }
    if (rd<int>(P + 0x20)) {   // search dropdown: colors of the embedded edit box (E = P+0x98, colors E+0x260..)
        Unum(s, L"ec1", rd<unsigned>(P + 0x98 + 0x260)); Unum(s, L"ec2", rd<unsigned>(P + 0x98 + 0x264)); Unum(s, L"eback", rd<unsigned>(P + 0x98 + 0x268));
    }
    if (rd<int>(P + 0x92C)) {  // paging arrows ("spin" in the .mnu): +0x930 rectangle, +0x940 button width, +0x944 type, buttons +0x948 / +0xAC4
        SubButton(s, L"b1", P + 0x930 + 0x18); SubButton(s, L"b2", P + 0x930 + 0x194);
        Num(s, L"layout", rd<int>(P + 0x944));   // like spin.type: 0 = both arrows on the left, otherwise left/right outside
    }
    TextBlock(s, rd<int>(P + 0x20) ? P + 0x98 + 0x1A0 : P + 0x308);   // text style: search field or the pull's "text"
    uintptr_t disp = rd<int>(P + 0x20) ? rd<uintptr_t>(P + 0x1E0) : P + 0x364;
    Str(s, L"text", Readable(disp) ? (const char*)disp : "", 100);
    uintptr_t buf = rd<uintptr_t>(P + 0x4E0), offs = rd<uintptr_t>(P + 0x4F0);
    s += L",\"entries\":[";
    if (Readable(buf) && Readable(offs)) {
        int n = count < MAX_LIST_ROWS ? count : MAX_LIST_ROWS;
        for (int i = 0; i < n; i++) {
            if (i) s += L",";
            const char* entry = Entry(buf, offs, i, rd<int>(P + 0x4D8));
            JsonStr(s, entry ? entry : "", 256);
        }
    }
    s += L"]";
}

inline void Json(std::wstring& s, uintptr_t item) {
    int type = rd<int>(item + 0x38);
    uintptr_t sub = rd<uintptr_t>(item + 0x88);
    if (NativeKeep(item)) s += L",\"native\":true";
    // Tooltip text id (item +0x48, 32 chars; from the .mnu or set by the game at runtime) - text comes from the string table
    if (*(const char*)(item + 0x48)) Str(s, L"tooltip", (const char*)(item + 0x48), 32);
    if (*(const char*)(item + 0x68)) Str(s, L"guide", (const char*)(item + 0x68), 32);   // guide box (item +0x68)
    if (rd<int>(item + 0x90) && HtmlMonitor(item)) s += L",\"monitor\":\"input\"";
    if (Custom2D(item)) {   // captured drawing, relative to the element rectangle (0..1, may extend beyond it)
        float r[4] = {0, 1, 0, 1};
        Rect(item, r);
        float w = r[1] - r[0], h = r[3] - r[2];
        if (w < 1e-6f) w = 1;
        if (h < 1e-6f) h = 1;
        auto X = [&](float x) { return (x - r[0]) / w; };
        auto Y = [&](float y) { return (y - r[2]) / h; };
        s += L",\"draw\":[";
        const Custom* c = CustomOf(item);
        for (size_t i = 0; i < c->prims.size(); i++) {
            const Prim& p = c->prims[i];
            if (i) s += L',';
            s += L"[\""; s += (wchar_t)p.kind; s += L"\",";
            const int coords = p.kind == 't' ? 2 : p.kind == 'p' ? 8 : 4;
            for (int j = 0; j < coords; ++j) {
                Decimal(s, j % 2 ? Y(p.v[j]) : X(p.v[j]), 4); s += L',';
            }
            if (p.kind == 't') { Decimal(s, p.v[2] / h, 4); s += L','; }
            Number(s, p.color);
            if (p.kind == 't') { s += L','; Number(s, p.align); s += L','; JsonStr(s, p.text.c_str(), 128); }
            s += L']';
        }
        s += L"]";
    }    if (!sub) return;
    switch (type) {
    case off::IT_BUTTON:
        Str(s, L"text", (const char*)(sub + 0x1D8), 100);
        Str(s, L"textid", (const char*)(sub + 0x23C), 52);
        Num(s, L"on", rd<int>(sub + 4));
        Str(s, L"s1", (const char*)(sub + 0x24), 64); Str(s, L"s2", (const char*)(sub + 0x64), 64); Str(s, L"s3", (const char*)(sub + 0xA4), 64);
        Unum(s, L"c1", rd<unsigned>(sub + 0x270)); Unum(s, L"c2", rd<unsigned>(sub + 0x274)); Unum(s, L"c3", rd<unsigned>(sub + 0x278));
        TextBlock(s, sub + 0x17C);
        break;
    case off::IT_TAB:
        Num(s, L"group", rd<int>(sub + 0));
        Num(s, L"active", rd<int>(sub + 0x130));
        Str(s, L"text", (const char*)(sub + 0x1CC), 100);
        Str(s, L"s1", (const char*)(sub + 0x14), 64); Str(s, L"s2", (const char*)(sub + 0x54), 64);
        Unum(s, L"c1", rd<unsigned>(sub + 0x168)); Unum(s, L"c2", rd<unsigned>(sub + 0x16C));
        TextBlock(s, sub + 0x170);
        break;
    case off::IT_SPIN:
        Str(s, L"text", (const char*)(sub + 0x380), 100);
        SubButton(s, L"b1", sub + 0x28);
        SubButton(s, L"b2", sub + 0x1A4);
        Num(s, L"layout", rd<int>(sub + 0x24));
        Flt(s, L"btnSize", rd<float>(sub + 0x20));
        Unum(s, L"color", rd<unsigned>(sub + 0x320));
        TextBlock(s, sub + 0x324);
        break;
    case off::IT_SLIDER:
        Num(s, L"value", rd<int>(sub + 0x2C));
        Num(s, L"count", rd<int>(sub + 0x20));
        Flt(s, L"min", rd<float>(sub + 0x24));
        Flt(s, L"max", rd<float>(sub + 0x28));
        Num(s, L"readonly", rd<int>(sub + 0x414));
        Num(s, L"inactive", rd<int>(sub + 0));
        Num(s, L"vertical", rd<int>(sub + 0x1C));
        Num(s, L"arrows", rd<int>(sub + 0x114));
        Flt(s, L"knob", rd<float>(sub + 0x30));
        Flt(s, L"pos", rd<float>(sub + 0x34));
        Str(s, L"s1", (const char*)(sub + 0x3C), 64); Str(s, L"s2", (const char*)(sub + 0x80), 64);
        { const float* r = (const float*)(sub + 0xC0); Key(s, L"track"); Coordinates(s, r); }
        if (rd<int>(sub + 0x114)) { SubButton(s, L"b1", sub + 0x11C); SubButton(s, L"b2", sub + 0x298); }
        break;
    case off::IT_CHECKBOX:
        Num(s, L"checked", rd<int>(sub + 0xA0));
        Str(s, L"text", (const char*)(sub + 0x1D0), 100);
        Str(s, L"s1", (const char*)(sub + 0x20), 64); Str(s, L"s2", (const char*)(sub + 0x60), 64);
        Flt(s, L"spx", rd<float>(sub + 0x08)); Flt(s, L"spy", rd<float>(sub + 0x0C)); Flt(s, L"ssx", rd<float>(sub + 0x10)); Flt(s, L"ssy", rd<float>(sub + 0x14));
        Unum(s, L"color", rd<unsigned>(sub + 0x170));
        TextBlock(s, sub + 0x174);
        break;
    case off::IT_RADIO:
        Num(s, L"checked", rd<int>(sub + 0xA0));
        Num(s, L"group", rd<int>(sub + 0x13C));
        Str(s, L"text", (const char*)(sub + 0x1D8), 100);
        Str(s, L"s1", (const char*)(sub + 0x20), 64); Str(s, L"s2", (const char*)(sub + 0x60), 64);
        Flt(s, L"spx", rd<float>(sub + 0x08)); Flt(s, L"spy", rd<float>(sub + 0x0C)); Flt(s, L"ssx", rd<float>(sub + 0x10)); Flt(s, L"ssy", rd<float>(sub + 0x14));
        Unum(s, L"color", rd<unsigned>(sub + 0x178));
        TextBlock(s, sub + 0x17C);
        break;
    case off::IT_EDITBOX: {
        uintptr_t t = rd<uintptr_t>(sub + 0x158);
        const int length = rd<int>(sub + 0x154);
        const size_t limit = length > 0 && length < 1000000 ? (size_t)std::min(length, 4096) : 0;
        Str(s, L"text", Range(t, limit) ? (const char*)t : "", limit);
        Num(s, L"password", rd<int>(sub + 0x20));
        Num(s, L"focused", rd<int>(sub + 0x2C));
        Num(s, L"readonly", rd<int>(sub + 0x34));
        Num(s, L"multiline", rd<int>(sub + 0x38));
        // Multi-line fields (e.g. chat history, notes): line table {start in buffer, color} (sub+0x178, count sub+0x174).
        // The chat history appends colored lines (API 0x116); its buffer cannot be read as a single C string.
        if (rd<int>(sub + 0x38)) {
            int nl = rd<int>(sub + 0x174), len = rd<int>(sub + 0x154);
            uintptr_t tab = rd<uintptr_t>(sub + 0x178), b = rd<uintptr_t>(sub + 0x158);
            if (nl > 0 && nl < 2000 && len > 0 && len < 1000000 && Range(tab, 8*nl) && Range(b, len)) {
                s += L",\"lineText\":[";
                for (int i = 0; i < nl; i++) {
                    int st = rd<int>(tab + 8 * i), en = i + 1 < nl ? rd<int>(tab + 8 * (i + 1)) : len - 1;
                    if (st < 0 || en > len || en < st) { st = en = 0; }
                    std::string line;
                    for (int k = st; k < en; k++) { char ch = *(const char*)(b + k); if (ch && ch != '\n' && ch != '\r') line += ch; }
                    if (i) s += L',';
                    s += L'['; Number(s, rd<unsigned>(tab + 8 * i + 4)); s += L',';
                    JsonStr(s, line.c_str(), 512); s += L"]";
                }
                s += L"]";
            }
            Num(s, L"firstLine", rd<int>(sub + 0x48));
        }
        Num(s, L"maxlen", rd<int>(sub + 0x4C));
        Unum(s, L"c1", rd<unsigned>(sub + 0x270)); Unum(s, L"c2", rd<unsigned>(sub + 0x274)); Unum(s, L"back", rd<unsigned>(sub + 0x278));
        TextBlock(s, sub + 0x1B0);
        break;
    }
    case off::IT_LIST:
        ListJson(s, sub);
        break;
    case off::IT_PULL:
        PullJson(s, sub);
        break;
    case off::IT_TEXT:
        Str(s, L"text", (const char*)(sub + 0x6C), 100);
        Str(s, L"textid", (const char*)(sub + 0xD0), 52);
        Unum(s, L"color", rd<unsigned>(sub + 0x104)); Unum(s, L"back", rd<unsigned>(sub + 0x108));
        TextBlock(s, sub + 0x10);
        break;
    case off::IT_BITMAP:
        Str(s, L"sprite", (const char*)(sub + 4), 64);
        break;
    case off::IT_DARKBOX:
        Unum(s, L"color", rd<unsigned>(sub + 0x10));
        break;
    }
}

// ------------------------------------------------------------------ Actions
// Principle: do exactly what native input does for this interaction (engine API like the game code,
// or set state) and send the same event via post_event. Outside the native dispatch
// the dialog callback runs immediately. Return false = not possible.
typedef int (*FnPost)(int, int, int, uintptr_t);
typedef int (*FnApi)(int, ...);
inline int Post(uintptr_t item, int msg, int val) { return ((FnPost)(g_base + G.fnPostEvt))(rd<int>(item), msg, val, item); }
inline bool HaveApi() { return G.fnApi != 0 && G.uiCmdOk; }
inline FnApi Api() { return (FnApi)(g_base + G.fnApi); }
// UI command in Standalone beta21g numbering -> number for this build
inline int C(int standaloneCmd) { return standaloneCmd + G.uiCmdDelta; }

// UTF-8 (HTML) -> Windows-1252 (game)
inline std::string ToAnsi(const std::string& u8) {
    int n = MultiByteToWideChar(CP_UTF8, 0, u8.c_str(), (int)u8.size(), nullptr, 0);
    std::wstring w(n, 0);
    if (n) MultiByteToWideChar(CP_UTF8, 0, u8.c_str(), (int)u8.size(), &w[0], n);
    int m = WideCharToMultiByte(1252, 0, w.c_str(), (int)w.size(), nullptr, 0, "?", nullptr);
    std::string a(m, 0);
    if (m) WideCharToMultiByte(1252, 0, w.c_str(), (int)w.size(), &a[0], m, "?", nullptr);
    return a;
}

inline bool Act(uintptr_t item, int itemHandle, const std::string& action, const std::string& value) {
    int type = rd<int>(item + 0x38);
    uintptr_t sub = rd<uintptr_t>(item + 0x88);
    int v = 0;
    const bool numeric = Integer(value, v);
    if (!Payload(type, sub)) return false;
    if ((type == off::IT_LIST || type == off::IT_PULL || type == off::IT_CHECKBOX) && !numeric) return false;
    switch (type) {
    case off::IT_BUTTON:
        if (action == "click") { Post(item, 9, 0); return true; }                    // like FUN_1401fb050
        break;
    case off::IT_TAB:                                                                  // like a click: FUN_1401fb1f0 = API 0x10D
        if (action == "select" && HaveApi()) {
            if (rd<int>(sub + 0x130)) return true;                                     // already active: natively nothing happens
            {
                int r = Api()(C(0x10D), itemHandle, 1);                                   // sends 10/1 to the old tab, 10/0 to the new tab
                Log("  tab: API 0x10D(%08x,1) -> %d, active now %d", itemHandle, r, rd<int>(sub + 0x130));
            }
            return true;
        }
        break;
    case off::IT_SPIN:                                                                 // arrow left/right: msg 0xB 0/1
        if (action == "dec") { Post(item, 0xB, 0); return true; }
        if (action == "inc") { Post(item, 0xB, 1); return true; }
        break;
    case off::IT_SLIDER:                                                               // API 0x12D = arrow click: sets + msg 0xC/0
        if (action == "set" && HaveApi()) {
            if (rd<int>(sub + 0x414) || rd<int>(sub + 0) || rd<int>(sub + 0x18)) return false;
            const int limit = rd<int>(sub + 0x20);
            if (!numeric || limit < 0 || limit >= 1000000 || v < 0 || v > limit) return false;
            Api()(C(0x12D), itemHandle, v);
            // The replay timeline seeks on the drag / release messages (0xC/1, 0xC/2), not on the arrow message the API sends
            // (analysis: slider messages 0 arrow/API, 1 drag, 2 release) - so dragging it in the HTML did not move the replay.
            if (_stricmp((const char*)(item + 4), "id_replay_slider") == 0) { Post(item, 0xC, 1); Post(item, 0xC, 2); }
            return true;
        }
        break;
    case off::IT_CHECKBOX:                                                             // click: toggle state + msg 0xD new value
        if (action == "set" && HaveApi()) {
            int nv = v ? 1 : 0;
            if (rd<int>(sub + 0xA0) == nv) return true;
            Api()(C(0x10D), itemHandle, nv);
            Post(item, 0xD, nv);
            return true;
        }
        break;
    case off::IT_RADIO:                                                                // click: switch group + msg 0xE/0
        if (action == "select" && HaveApi()) {
            if (rd<int>(sub + 0xA0)) return true;
            Api()(C(0x10D), itemHandle, 1);
            Post(item, 0xE, 0);
            return true;
        }
        break;
    case off::IT_EDITBOX:                                                              // set text + msg 0x11 (1 Enter, 3 ongoing)
        // commit = Enter (msg 0x11/1), cancel = Esc (0x11/2, text reverted), input = ongoing typing (0x11/3),
        // blur = focus lost, text kept (0x11/4, e.g. do not send chat)
        if ((action == "commit" || action == "input" || action == "blur" || action == "cancel") && HaveApi()) {
            if (rd<int>(sub + 0x34)) return false;                                     // readonly
            *reinterpret_cast<int*>(sub + 0x2C) = 0;                                   // end native editing
            std::string a = ToAnsi(value);
            int maxlen = rd<int>(sub + 0x4C);
            if (maxlen > 2 && (int)a.size() > maxlen - 2) a.resize(maxlen - 2);
            int r = Api()(C(0x110), itemHandle, a.c_str());
            // Avoid reading the player text buffer again for diagnostics.
            Log("Edit box: text set (r=%d)", r);
            Post(item, 0x11, action == "commit" ? 1 : action == "cancel" ? 2 : action == "blur" ? 4 : 3);
            return true;
        }
        break;
    case off::IT_LIST:
        if ((action == "select" || action == "dbl") && HaveApi()) {                    // select row (row index)
            if (!rd<int>(sub + 4)) return false;                                       // not selectable
            int count = rd<int>(sub + 8);
            if (v < 0 || v >= count) return false;
            Api()(C(0x122), itemHandle, v);
            Post(item, 0xF, 0);
            if (action == "dbl") Post(item, 0xF, 1);
            return true;
        }
        if (action == "sort") { Post(item, 0x10, v); return true; }                   // game code sorts by itself (0x126)
        if (action == "scroll") {
            int count = rd<int>(sub + 8), vis = rd<int>(sub + 0xC8);
            if (count < 0 || count > 100000 || vis < 0) return false;
            const int mx = count - vis;
            if (v > mx) v = mx;
            if (v < 0) v = 0;
            *reinterpret_cast<int*>(sub + 0xC) = v;
            return true;
        }
        break;
    case off::IT_PULL:                                                                 // select entry (insertion index) + msg 0x12
        if (action == "step") {                                                        // paging arrows: step in display order
            int n = rd<int>(sub + 0x4F8);
            uintptr_t order = rd<uintptr_t>(sub + 0x500);
            if (n <= 0 || n >= 100000 || !Range(order, 4*n)) return false;
            int cur = rd<int>(sub + 0x4D0) - 1, pos = -1;
            for (int i = 0; i < n; i++) if (rd<int>(order + 4 * i) == cur) { pos = i; break; }
            int np = pos < 0 ? 0 : pos + (v < 0 ? -1 : 1);
            if (np < 0 || np >= n) return true;                                        // at the end: natively nothing happens
            return Act(item, itemHandle, "pick", std::to_string(rd<int>(order + 4 * np)));
        }
        if (action == "pick") {
            int count = rd<int>(sub + 0x4C8);
            if (v < 0 || v >= count) return false;
            *reinterpret_cast<int*>(sub + 4) = 0;                                      // close native dropdown
            if (rd<int>(sub + 0x4D0) == v + 1) return true;                            // same selection: natively no event
            uintptr_t buf = rd<uintptr_t>(sub + 0x4E0), offs = rd<uintptr_t>(sub + 0x4F0);
            const char* entry = Entry(buf, offs, v, rd<int>(sub + 0x4D8));
            if (!entry) return false;
            if (HaveApi()) Api()(C(0x129), itemHandle, entry);
            if (rd<int>(sub + 0x4D0) != v + 1) *reinterpret_cast<int*>(sub + 0x4D0) = v + 1;   // duplicate texts
            *reinterpret_cast<int*>(sub + 0x4D4) = v + 1;
            Post(item, 0x12, v);
            return true;
        }
        break;
    }
    return false;
}

}  // namespace items
