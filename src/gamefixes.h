// MXB-UI "Game fixes": known crashes of MX Bikes, fixed in the game's code in memory (nothing on disk changes).
//
// The fixes and their analysis come from mxbfix (github.com/xAmped/mxbfix, MIT licence - see THIRD-PARTY-NOTICES.md), whose crash
// fingerprints come from MXBMRP3's crash survey (github.com/thomas4f/mxbmrp3). mxbfix finds its spots by fixed addresses of one game
// build (Beta 21e); MXB-UI finds them by their BYTES (with the jump distances / addresses inside left open), so the same fix works on
// other builds - only if the code is still there:
//   - every spot must be found EXACTLY ONCE in the game's code (and a fix's partner spots exactly where they belong), else the fix
//     stays off and the log says why - nothing is written on a guess;
//   - a spot that already holds the fixed bytes (mxbfix or another plugin was first) is left alone: "already fixed";
//   - all spots of a fix are checked before any byte is written, then written together (all or nothing);
//   - every write has the length of the original instructions; addresses inside a rewritten block are worked out at the spot found.
// The fixes stay in the game's code until the game ends (a reloaded core finds them "already fixed"). Off in the settings: from the
// next game start.
// Included by htmlui.cpp (Log).
#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <cstring>
#include <cstdint>

namespace gamefixes {

struct Status { const char* id; const char* title; std::string state; bool active = false; };
static std::vector<Status> g_status;

// ---- the game's code section
static uint8_t* s_text = nullptr; static size_t s_textLen = 0;
static bool TextSection() {
    if (s_text) return true;
    auto* base = (uint8_t*)GetModuleHandleW(nullptr);
    auto* dos = (IMAGE_DOS_HEADER*)base; auto* nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; i++, sec++)
        if (!memcmp(sec->Name, ".text", 5)) { s_text = base + sec->VirtualAddress; s_textLen = sec->Misc.VirtualSize; return true; }
    return false;
}
// a pattern "0f 2f cb 0f 87 ?? ?? ?? ??": bytes and a mask (?? = any)
struct Pat { std::vector<uint8_t> b; std::vector<uint8_t> m; };
static Pat Parse(const char* s) {
    Pat p;
    for (const char* q = s; *q;) {
        while (*q == ' ') q++;
        if (!*q) break;
        if (q[0] == '?') { p.b.push_back(0); p.m.push_back(0); q += 2; continue; }
        unsigned v = 0; sscanf(q, "%2x", &v); p.b.push_back((uint8_t)v); p.m.push_back(1); q += 2;
    }
    return p;
}
static bool MatchAt(const uint8_t* at, const Pat& p) {
    if (!s_text || at < s_text || at + p.b.size() > s_text + s_textLen) return false;
    for (size_t i = 0; i < p.b.size(); i++) if (p.m[i] && at[i] != p.b[i]) return false;
    return true;
}
// the only place the pattern matches (nullptr: none or more than one)
static uint8_t* FindUnique(const char* pattern, int* count = nullptr) {
    const Pat p = Parse(pattern); uint8_t* hit = nullptr; int n = 0;
    if (!TextSection() || p.b.empty() || !p.m[0]) { if (count) *count = 0; return nullptr; }
    const uint8_t first = p.b[0];
    for (uint8_t* q = s_text; q + p.b.size() <= s_text + s_textLen; q++) {
        if (*q != first || !MatchAt(q, p)) continue;
        if (++n == 1) hit = q; else break;
    }
    if (count) *count = n;
    return n == 1 ? hit : nullptr;
}
static int32_t Rel32(const uint8_t* p) { int32_t v; memcpy(&v, p, 4); return v; }
static void PutRel32(std::vector<uint8_t>& out, size_t at, int64_t v) { int32_t x = (int32_t)v; memcpy(out.data() + at, &x, 4); }

// ---- writing: all spans of a fix together
struct Span { uint8_t* at; std::vector<uint8_t> bytes; };
static bool Write(const std::vector<Span>& spans) {
    std::vector<std::vector<uint8_t>> old;
    for (const Span& s : spans) old.emplace_back(s.at, s.at + s.bytes.size());
    size_t done = 0; bool ok = true;
    for (; done < spans.size() && ok; done++) {
        DWORD prot = 0;
        if (!VirtualProtect(spans[done].at, spans[done].bytes.size(), PAGE_EXECUTE_READWRITE, &prot)) { ok = false; break; }
        memcpy(spans[done].at, spans[done].bytes.data(), spans[done].bytes.size());
        VirtualProtect(spans[done].at, spans[done].bytes.size(), prot, &prot);
    }
    if (!ok) for (size_t i = 0; i < done; i++) {   // (back as it was)
        DWORD prot = 0;
        if (VirtualProtect(spans[i].at, old[i].size(), PAGE_EXECUTE_READWRITE, &prot)) { memcpy(spans[i].at, old[i].data(), old[i].size()); VirtualProtect(spans[i].at, old[i].size(), prot, &prot); }
    }
    FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
    return ok;
}
// a spot whose bytes only change in a few places (the jump distances inside stay): the original with those bytes replaced
static std::vector<uint8_t> Edited(const uint8_t* at, size_t len, std::initializer_list<std::pair<int, uint8_t>> edits) {
    std::vector<uint8_t> v(at, at + len);
    for (auto& e : edits) v[e.first] = e.second;
    return v;
}

// ---- the fixes. Each returns its state for the log and the settings page.
// ground-nan-guard (physics contact blow-up, crash mxbikes.exe+0x1f1ba3 on 21g): a rider position that is NaN passes the terrain
// lookups' "outside the map" checks (comiss + ja) and the height grid is read gigabytes away. Each lookup's "below the map" checks
// for x and z become comiss (swapped) + jb: NaN takes the lookup's own "off the map" exit; every ordinary value gives the same result.
static std::string GroundNanGuard(bool apply) {
    const char* hx = "0f 10 89 64 07 00 00 0f 29 bc 24 f0 00 00 00 44 0f 29 84 24 e0 00 00 00 0f 2f cb 0f 87 ?? ?? ?? ??";
    const char* bx = "48 8d 1c 92 0f 28 fb f3 0f 10 04 df 41 0f 2f c0 0f 87 ?? ?? ?? ??";
    const char* sx = "45 0f 2f d6 44 0f 29 64 24 30 44 0f 29 6c 24 20 44 0f 29 3c 24 0f 87 ?? ?? ?? ??";
    // already fixed (the same anchors with the fixed bytes)
    const char* hxF = "0f 10 89 64 07 00 00 0f 29 bc 24 f0 00 00 00 44 0f 29 84 24 e0 00 00 00 0f 2f d9 0f 82 ?? ?? ?? ??";
    uint8_t* h = FindUnique(hx); uint8_t* b = FindUnique(bx); uint8_t* s = FindUnique(sx);
    if (!h && !b && !s && FindUnique(hxF)) return "already fixed (another plugin, or MXB-UI before a reload)";
    if (!h || !b || !s) return "off - not found exactly once in this game version";
    h += 24; b += 12;
    uint8_t *hz = h + 0x33, *bz = b + 0x1c, *sz = s + 0x4a;
    if (!MatchAt(hz, Parse("41 0f 2f d0 0f 87 ?? ?? ?? ??")) || !MatchAt(bz, Parse("0f 2f c7 0f 87 ?? ?? ?? ??")) || !MatchAt(sz, Parse("45 0f 2f df 0f 87 ?? ?? ?? ??")))
        return "off - a partner spot differs in this game version";
    if (!apply) return "found (switched off)";
    std::vector<Span> sp = {
        {h,  Edited(h, 9,   {{2, 0xd9}, {4, 0x82}})},               // comiss xmm1,xmm3 ; ja  ->  comiss xmm3,xmm1 ; jb
        {hz, Edited(hz, 10, {{0, 0x44}, {3, 0xc2}, {5, 0x82}})},    // comiss xmm2,xmm8 ; ja  ->  comiss xmm8,xmm2 ; jb
        {b,  Edited(b, 10,  {{0, 0x44}, {5, 0x82}})},               // comiss xmm0,xmm8 ; ja  ->  comiss xmm8,xmm0 ; jb
        {bz, Edited(bz, 9,  {{2, 0xf8}, {4, 0x82}})},               // comiss xmm0,xmm7 ; ja  ->  comiss xmm7,xmm0 ; jb
        {s,  Edited(s, 27,  {{3, 0xf2}, {22, 0x82}})},              // comiss xmm10,xmm14 ... ja  ->  comiss xmm14,xmm10 ... jb
        {sz, Edited(sz, 10, {{3, 0xfb}, {5, 0x82}})},               // comiss xmm11,xmm15 ; ja  ->  comiss xmm15,xmm11 ; jb
    };
    return Write(sp) ? "active" : "off - could not write";
}
// gate-vertex-pointer (crash right after riding out, 21g +0x240adc): a render batch without a GPU buffer has 64-bit addresses in four
// fields that are read with 32-bit loads - above 4 GB the address loses its top half. The block reads them as 64-bit.
static std::string GateVertexPointer(bool apply) {
    const char* orig = "49 8b 54 fd 00 33 f6 8b 8a c8 00 00 00 48 03 c8 48 89 8a 80 00 00 00 49 8b 54 fd 00 8b 8a d8 00 00 00 48 03 c8 48 89 8a 88 00 00 00 "
                       "49 8b 54 fd 00 8b 8a d0 00 00 00 48 03 c8 48 89 8a 90 00 00 00 49 8b 54 fd 00 8b 8a f8 00 00 00 48 03 c8 48 89 8a 98 00 00 00";
    const char* fixed = "49 8b 54 fd 00 33 f6 48 8b 8a c8 00 00 00 48 03 c8 48 89 8a 80 00 00 00 48 8b 8a d8 00 00 00 48 03 c8 48 89 8a 88 00 00 00 "
                        "48 8b 8a d0 00 00 00 48 03 c8 48 89 8a 90 00 00 00 48 8b 8a f8 00 00 00 48 03 c8 48 89 8a 98 00 00 00 0f 1f 84 00 00 00 00 00 0f 1f 00";
    uint8_t* at = FindUnique(orig);
    if (!at) return FindUnique(fixed) ? "already fixed (another plugin, or MXB-UI before a reload)" : "off - not found exactly once in this game version";
    if (!apply) return "found (switched off)";
    const Pat f = Parse(fixed);
    return Write({{at, f.b}}) ? "active" : "off - could not write";
}
// fence-contact-nan (bike blow-up at a thin fence): the sphere-vs-track contact divides 0 by 0 and the NaN depth passes "skip if
// negative" (comiss + ja). Swapped comparison + jb: NaN is skipped like a negative value.
static std::string FenceContactNan(bool apply) {
    uint8_t* at = FindUnique("f3 44 0f 5e d0 45 0f 2f ca 77 ??");
    if (!at) return FindUnique("f3 44 0f 5e d0 45 0f 2f d1 72 ??") ? "already fixed (another plugin, or MXB-UI before a reload)" : "off - not found exactly once in this game version";
    if (!apply) return "found (switched off)";
    return Write({{at, Edited(at, 11, {{8, 0xd1}, {9, 0x72}})}}) ? "active" : "off - could not write";
}
// trainer-series-lookup (track-load crash in msvcr90.dll+0x36ede): a damaged trainer file's junk series name is looked up, the failed
// lookup is ignored and an uninitialised index is used. Rewritten so the lookup's result decides; not found = the game's "no series".
static std::string TrainerSeriesLookup(bool apply) {
    uint8_t* at = FindUnique("48 8d 35 ?? ?? ?? ?? 48 8d 3d ?? ?? ?? ?? b9 01 00 00 00 f3 a6 75 05 49 8b fd eb ?? 48 8d 15 ?? ?? ?? ?? 48 8d 8c 24 b8 00 00 00 e8 ?? ?? ?? ?? 48 8b 05 ?? ?? ?? ??");
    if (!at) return FindUnique("48 8d 15 ?? ?? ?? ?? 48 8d 8c 24 b8 00 00 00 e8 ?? ?? ?? ?? 85 c0 74 08 49 8b fd e9 ?? ?? ?? ?? 48 8b 05 ?? ?? ?? ?? 0f 1f 84 00 00 00 00 00 0f 1f 84 00 00 00 00 00")
                   ? "already fixed (another plugin, or MXB-UI before a reload)" : "off - not found exactly once in this game version";
    if (!apply) return "found (switched off)";
    const uint8_t* name = at + 7 + Rel32(at + 3);            // lea rsi, [series name]
    const uint8_t* noSeries = at + 28 + (int8_t)at[27];      // jmp rel8 -> the "no series" path
    const uint8_t* lookup = at + 48 + Rel32(at + 44);        // call lookup
    const uint8_t* table = at + 55 + Rel32(at + 51);         // mov rax, [series table]
    std::vector<uint8_t> p = Parse("48 8d 15 00 00 00 00 48 8d 8c 24 b8 00 00 00 e8 00 00 00 00 85 c0 74 08 49 8b fd e9 00 00 00 00 48 8b 05 00 00 00 00 "
                                   "0f 1f 84 00 00 00 00 00 0f 1f 84 00 00 00 00 00").b;
    PutRel32(p, 3, name - (at + 7));          // lea rdx, [series name]
    PutRel32(p, 16, lookup - (at + 20));      // call lookup
    PutRel32(p, 28, noSeries - (at + 32));    // jmp "no series"
    PutRel32(p, 35, table - (at + 39));       // found: mov rax, [series table]
    return Write({{at, p}}) ? "active" : "off - could not write";
}
// trainer-cleanup-reset (session teardown crash, 21g +0x11d6d3 - cancelling a server join after riding offline): the trainer cleanup
// never clears its "trainer loaded" flag and runs again on destroyed objects. (1) the flag is read and cleared in one xchg; (2) the
// "destroy object" step skips an already empty entry.
static std::string TrainerCleanupReset(bool apply) {
    uint8_t* st = FindUnique("48 83 ec 28 83 3d ?? ?? ?? ?? 00 75 0a b8 01 00 00 00 48 83 c4 28 c3 83 3d ?? ?? ?? ?? 00 48 89 5c 24 30 48 89 74 24 38 48 89 7c 24 20 74 ?? 8b 15 ?? ?? ?? ?? b9 ?? ?? 00 00 ff 15");
    uint8_t* de = FindUnique("48 8b 0c df 48 8b 49 10 e8 ?? ?? ?? ?? 48 8b 0c df e8 ?? ?? ?? ?? 48 c7 04 df 00 00 00 00");
    if (!st && !de && FindUnique("48 8b 0c df e3 12 48 8b 49 10 e8 ?? ?? ?? ?? 48 8b 0c df e8 ?? ?? ?? ?? 48 83 24 df 00 90"))
        return "already fixed (another plugin, or MXB-UI before a reload)";
    if (!st || !de) return "off - not found exactly once in this game version";
    if (!apply) return "found (switched off)";
    st += 4;
    const uint8_t* flag = st + 7 + Rel32(st + 2);                        // cmp dword [flag], 0
    std::vector<uint8_t> a = Parse("31 c0 87 05 00 00 00 00 85 c0 75 07 ff c0 48 83 c4 28 c3").b;
    PutRel32(a, 4, flag - (st + 8));                                     // xchg [flag], eax
    const uint8_t* free1 = de + 13 + Rel32(de + 9), * free2 = de + 22 + Rel32(de + 18);
    std::vector<uint8_t> b = Parse("48 8b 0c df e3 12 48 8b 49 10 e8 00 00 00 00 48 8b 0c df e8 00 00 00 00 48 83 24 df 00 90").b;
    PutRel32(b, 11, free1 - (de + 15)); PutRel32(b, 20, free2 - (de + 24));
    return Write({{st, a}, {de, b}}) ? "active" : "off - could not write";
}

// ---- all of them, at the core's start: on(id) = the setting (on unless switched off)
template <class On> static void Apply(On on) {
    struct F { const char* id; const char* title; std::string (*fn)(bool); };
    static const F kFixes[] = {
        {"ground-nan-guard", "Physics: broken rider position (crash while riding)", GroundNanGuard},
        {"gate-vertex-pointer", "Graphics: crash right after riding out", GateVertexPointer},
        {"fence-contact-nan", "Physics: bike blow-up at a thin fence", FenceContactNan},
        {"trainer-series-lookup", "Track loading: damaged trainer (ghost lap) file", TrainerSeriesLookup},
        {"trainer-cleanup-reset", "Leaving / cancelling a server join after riding offline", TrainerCleanupReset},
    };
    g_status.clear();
    auto* nt = (IMAGE_NT_HEADERS*)((uint8_t*)GetModuleHandleW(nullptr) + ((IMAGE_DOS_HEADER*)GetModuleHandleW(nullptr))->e_lfanew);
    for (const F& f : kFixes) {
        Status st; st.id = f.id; st.title = f.title;
        const bool want = on(f.id);
        st.state = f.fn(want);
        st.active = st.state == "active" || st.state.rfind("already", 0) == 0;
        Log("game fixes: %s - %s", f.id, st.state.c_str());
        g_status.push_back(st);
    }
    Log("game fixes: game build 0x%08lx", (unsigned long)nt->FileHeader.TimeDateStamp);
}

}  // namespace gamefixes
