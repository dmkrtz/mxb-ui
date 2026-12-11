// MXB-UI module "Better chat": chat lines with the rider's Steam avatar and Steam name; a click on the name opens
// the Steam profile in the Steam overlay. Included by htmlui.cpp (uses its helpers: rd, g_base, G, PostJs, Log, U2W, JsonStr).
//
// Riders: the game keeps one entry per rider in its data section (also for the other riders on a server):
//   -168 name (char[40]), -128 bike name (char[64]), -64 short bike name (char[32]), -32 bike model (char[32]),
//   0 SteamID64 (uint64; the MX Bikes GUID is "FF" + this number in hex), +28 race number (int).
// Found by the SteamID itself: individual Steam accounts have 0x01100001 in the upper 32 bits. Only the name, the bike and the ID
// are read; they go to the page only (nothing is sent anywhere else).
// Steam: steam_api64.dll of the game (SteamClient017 / SteamFriends015 / SteamUtils009, flat API) - name, avatar (64x64 RGBA),
// overlay profile. Without Steam (standalone edition) the chat shows the plain lines.
#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <algorithm>
#include <unordered_map>

#include <mutex>
#include <map>
namespace betterchat {

// Steam IDs by race number from the module "Online Services" (online.h): riders who use MXB-UI and show themselves (public), and
// the player himself - the game gives no other riders' IDs (Documentation\MXBIKES-MASTER-PROTOKOLL.md sections 8/9)
static std::mutex g_apiMx; static std::map<int, uint64_t> g_apiSids;
struct Rider { std::string name, bike; uint64_t sid = 0; int num = 0; std::string persona; bool avatarSent = false; ULONGLONG nextAvatarTry = 0; int tries = 0; };
static std::vector<Rider> g_riders;
static ULONGLONG g_nextScan = 0;
static bool g_listDirty = false, g_on = false;
static bool g_want = false;   // the player view is open: riders, names and avatars are needed also with the chat module off
static int g_cfgVer = 0; static std::string g_cfg = "{}";   // settings (page "Chat")

// ---- Steam (flat API of the SDK the game ships with; the interface pointer is the first argument)
typedef void* (__cdecl* FnCreateIf)(const char*);
typedef int (__cdecl* FnHandle)();
typedef void* (__cdecl* FnGetFriends)(void*, int, int, const char*);
typedef void* (__cdecl* FnGetUtils)(void*, int, const char*);
typedef const char* (__cdecl* FnPersona)(void*, uint64_t);
typedef bool (__cdecl* FnRequestInfo)(void*, uint64_t, bool);
typedef int (__cdecl* FnAvatar)(void*, uint64_t);
typedef bool (__cdecl* FnImgSize)(void*, int, uint32_t*, uint32_t*);
typedef bool (__cdecl* FnImgRGBA)(void*, int, uint8_t*, int);
typedef void (__cdecl* FnOverlayUser)(void*, const char*, uint64_t);
static void* s_friends = nullptr; static void* s_utils = nullptr; static int s_steamState = 0;   // 0 untried, 1 ready, -1 none
static FnPersona s_persona; static FnRequestInfo s_request; static FnAvatar s_avatar; static FnImgSize s_imgSize; static FnImgRGBA s_imgRgba; static FnOverlayUser s_overlay;

static bool Steam() {
    if (s_steamState) return s_steamState > 0;
    s_steamState = -1;
    HMODULE sa = GetModuleHandleW(L"steam_api64.dll");
    if (!sa) { Log("better chat: no steam_api64.dll (standalone) - plain chat"); return false; }
    auto create = (FnCreateIf)GetProcAddress(sa, "SteamInternal_CreateInterface");
    auto user = (FnHandle)GetProcAddress(sa, "SteamAPI_GetHSteamUser");
    auto pipe = (FnHandle)GetProcAddress(sa, "SteamAPI_GetHSteamPipe");
    auto getFriends = (FnGetFriends)GetProcAddress(sa, "SteamAPI_ISteamClient_GetISteamFriends");
    auto getUtils = (FnGetUtils)GetProcAddress(sa, "SteamAPI_ISteamClient_GetISteamUtils");
    s_persona = (FnPersona)GetProcAddress(sa, "SteamAPI_ISteamFriends_GetFriendPersonaName");
    s_request = (FnRequestInfo)GetProcAddress(sa, "SteamAPI_ISteamFriends_RequestUserInformation");
    s_avatar = (FnAvatar)GetProcAddress(sa, "SteamAPI_ISteamFriends_GetMediumFriendAvatar");
    s_imgSize = (FnImgSize)GetProcAddress(sa, "SteamAPI_ISteamUtils_GetImageSize");
    s_imgRgba = (FnImgRGBA)GetProcAddress(sa, "SteamAPI_ISteamUtils_GetImageRGBA");
    s_overlay = (FnOverlayUser)GetProcAddress(sa, "SteamAPI_ISteamFriends_ActivateGameOverlayToUser");
    if (!create || !user || !pipe || !getFriends || !getUtils || !s_persona || !s_request || !s_avatar || !s_imgSize || !s_imgRgba || !s_overlay) {
        Log("better chat: steam_api64.dll lacks a function - plain chat"); return false;
    }
    void* client = create("SteamClient017");
    const int hu = user(), hp = pipe();
    if (!client || !hu || !hp) { Log("better chat: Steam not running - plain chat"); return false; }
    s_friends = getFriends(client, hu, hp, "SteamFriends015");
    s_utils = getUtils(client, hp, "SteamUtils009");
    if (!s_friends || !s_utils) { Log("better chat: Steam interfaces missing - plain chat"); return false; }
    s_steamState = 1;
    Log("better chat: Steam ready");
    return true;
}

// diagnosis (once, when the scan finds nobody although Steam runs - a laptop: 0 riders on a full server): where
// is the player's own SteamID in the game's memory, and what lies before it? Logs up to 6 places (module data or heap) with 192
// bytes in front as text - so the rider structure can be found again for this game version. No other data is read or sent.
static uint64_t g_ownSid = 0;   // the player's own SteamID (Steam's ISteamUser; DiagOwnId)
static void DiagOwnId(bool quiet = false) {
    static bool done = false, idDone = false; if ((quiet ? idDone : done) || !Steam()) return; if (quiet) idDone = true; else done = true;
    HMODULE sa = GetModuleHandleW(L"steam_api64.dll");
    typedef void* (__cdecl* FnGetUser)(void*, int, int, const char*); typedef uint64_t (__cdecl* FnSid)(void*);
    auto create = (FnCreateIf)GetProcAddress(sa, "SteamInternal_CreateInterface");
    auto getUser = (FnGetUser)GetProcAddress(sa, "SteamAPI_ISteamClient_GetISteamUser");
    auto sidFn = (FnSid)GetProcAddress(sa, "SteamAPI_ISteamUser_GetSteamID");
    auto hu = (FnHandle)GetProcAddress(sa, "SteamAPI_GetHSteamUser"); auto hp = (FnHandle)GetProcAddress(sa, "SteamAPI_GetHSteamPipe");
    void* client = create ? create("SteamClient017") : nullptr; void* u = nullptr;
    const char* vers[] = { "SteamUser020", "SteamUser019", "SteamUser018", "SteamUser017" };
    for (const char* v : vers) if (!u && client && getUser) u = getUser(client, hu(), hp(), v);
    if (!u || !sidFn) { Log("better chat diag: no ISteamUser"); return; }
    const uint64_t me = sidFn(u); g_ownSid = me;
    if (quiet) return;
    Log("better chat diag: own SteamID found by Steam (upper 32 bits %08x)", (unsigned)(me >> 32));
    int hits = 0; MEMORY_BASIC_INFORMATION mi; uintptr_t a = 0x10000;
    while (hits < 6 && VirtualQuery((void*)a, &mi, sizeof mi) == sizeof mi) {
        const uintptr_t b = (uintptr_t)mi.BaseAddress, e = b + mi.RegionSize;
        if (mi.State == MEM_COMMIT && (mi.Protect & (PAGE_READWRITE | PAGE_WRITECOPY)) && !(mi.Protect & PAGE_GUARD) && mi.RegionSize < (512u << 20)) {
            for (uintptr_t p = (b + 7) & ~(uintptr_t)7; p + 8 <= e && hits < 6; p += 8) {
                if (*(const uint64_t*)p != me) continue;
                hits++;
                std::string txt; for (uintptr_t q = (p >= b + 192 ? p - 192 : b); q < p; q++) { const unsigned char c = *(const unsigned char*)q; txt += (c >= 32 && c < 127) ? (char)c : '.'; }
                const bool inExe = p >= g_base && p < g_base + 0x2000000;
                Log("better chat diag: hit %d %s +%llx  before: %s", hits, inExe ? "exe" : "heap", (unsigned long long)(inExe ? p - g_base : p - b), txt.c_str());
            }
        }
        a = e; if (a < b) break;
    }
    if (!hits) Log("better chat diag: own SteamID not in the game's memory");
}

// ---- riders on the heap (a test log, beta21g as a client on a foreign server: the data-section entries are empty -
// the riders live on the heap, the own ID in the data section has another layout). Version-tolerant search: the names of the event
// (plugin API) are looked for near Steam IDs in the game's private memory; the distance name -> ID that most names share wins (the
// own name + own ID count as well). Runs on a worker thread and reads with ReadProcessMemory (memory freed meanwhile cannot crash
// the game). Only names and IDs are taken; nothing leaves the PC.
struct HeapHit { std::string name; uint64_t sid; };
static std::atomic<int> s_hmState{ 0 };   // 0 idle, 1 running, 2 result ready
static std::vector<std::string> s_hmNames; static std::vector<HeapHit> s_hmResult; static int s_hmDelta = 0, s_hmLastDelta = 0, s_hmCands = 0; static unsigned s_hmMb = 0;
static int s_hmIds = 0, s_hmGuids = 0;   // (diagnosis: binary Steam IDs / GUID texts seen in the search)
// every Steam ID the search saw (a test log: 37 IDs on a server of 37, but never near a name) - matched by their Steam name:
// online the Steam version shows the Steam name as the rider name, so Steam's persona name of an ID = the name in the event entries
static std::vector<uint64_t> s_hmPool; static std::vector<uint64_t> g_idPool; static std::unordered_map<uint64_t, std::string> g_idPersona;
// a GUID as text: "FF" + the SteamID64 in hex (18 characters, e.g. FF011000010xxxxxxx) - a test log (client on a server, Windows
// on ARM): no other rider's Steam ID as a number near the names, so the text form is searched as well
static bool GuidText(const unsigned char* q, size_t left, uint64_t& sid) {
    if (left < 18 || !((q[0] == 'F' && q[1] == 'F') || (q[0] == 'f' && q[1] == 'f'))) return false;
    uint64_t v = 0;
    for (int i = 2; i < 18; i++) { const unsigned char c = q[i]; int d = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; if (d < 0) return false; v = (v << 4) | (uint64_t)d; }
    if ((uint32_t)(v >> 32) != 0x01100001u || !(uint32_t)v) return false;
    if (left > 18 && isxdigit(q[18])) return false;   // (longer hex run: not a GUID)
    sid = v; return true;
}
static std::vector<HeapHit> g_heapRiders; static ULONGLONG g_nextHeap = 0; static std::string g_heapKey;
static DWORD WINAPI HeapMatchThread(void*) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    const int W = 512;   // window before / after an ID
    struct Cand { int name; uint64_t sid; int delta; };
    std::vector<Cand> c; std::vector<unsigned char> buf; int ids = 0, guids = 0; std::unordered_map<uint64_t, char> pool;
    // names within the window around position pos (bytes in buf), a candidate per name; kind 1 = GUID text (own distances, + 100000)
    auto names = [&](size_t pos, size_t len, uint64_t v, int kind) {
        const size_t f = pos > (size_t)W ? pos - W : 0, t = pos + len + W < buf.size() ? pos + len + W : buf.size();
        for (size_t k = f; k < t; k++) {
            if (k && buf[k - 1]) continue;   // (a string starts after a 0)
            for (int n = 0; n < (int)s_hmNames.size(); n++) {
                const std::string& nm = s_hmNames[n];
                if (k + nm.size() < t && buf[k] == (unsigned char)nm[0] && !memcmp(&buf[k], nm.data(), nm.size()) && !buf[k + nm.size()])
                    c.push_back({ n, v, (int)((intptr_t)k - (intptr_t)pos) + kind * 100000 });
            }
        }
    };
    MEMORY_BASIC_INFORMATION mi; uintptr_t a = 0x10000; size_t total = 0;
    while (VirtualQuery((void*)a, &mi, sizeof mi) == sizeof mi && c.size() < 20000) {
        const uintptr_t b = (uintptr_t)mi.BaseAddress, e = b + mi.RegionSize;
        if (mi.State == MEM_COMMIT && mi.Type == MEM_PRIVATE && (mi.Protect & PAGE_READWRITE) && !(mi.Protect & PAGE_GUARD) && total < (6ull << 30)) {
            for (uintptr_t q = b; q < e; q += (4u << 20)) {   // 4 MB pieces (the window reaches into the neighbours inside the region)
                const uintptr_t lo = q > b + W ? q - W : b, hi = q + (4u << 20) + W < e ? q + (4u << 20) + W : e;
                buf.resize(hi - lo); SIZE_T got = 0;
                if (!ReadProcessMemory(GetCurrentProcess(), (void*)lo, buf.data(), buf.size(), &got) || got != buf.size()) continue;
                total += got;
                const uintptr_t pe = q + (4u << 20) < e ? q + (4u << 20) : e;
                for (uintptr_t p = (q + 7) & ~(uintptr_t)7; p + 8 <= pe; p += 8) {
                    uint64_t v; memcpy(&v, &buf[p - lo], 8);
                    if ((uint32_t)(v >> 32) != 0x01100001u || !(uint32_t)v) continue;
                    ids++; if (pool.size() < 4096) pool[v] = 1; names(p - lo, 8, v, 0);
                }
                // the same IDs as GUID text ("FF0110000..."), at any byte
                for (size_t k = q - lo; k + 18 <= pe - lo; ) {
                    const void* hit = memchr(&buf[k], 'F', (pe - lo) - k); size_t k2 = hit ? (const unsigned char*)hit - buf.data() : (size_t)-1;
                    const void* hit2 = memchr(&buf[k], 'f', (pe - lo) - k); size_t k3 = hit2 ? (const unsigned char*)hit2 - buf.data() : (size_t)-1;
                    size_t at = k2 < k3 ? k2 : k3; if (at == (size_t)-1 || at + 18 > pe - lo) break;
                    uint64_t v;
                    if ((!at || !isxdigit(buf[at - 1])) && GuidText(&buf[at], buf.size() - at, v)) { guids++; if (pool.size() < 4096) pool[v] = 1; names(at, 18, v, 1); k = at + 18; }
                    else k = at + 1;
                }
            }
        }
        a = e; if (a < b) break;
    }
    // vote: the distance shared by the most different names (a remembered distance wins ties)
    std::unordered_map<int, std::vector<char>> by;
    for (auto& x : c) { auto& v = by[x.delta]; v.resize(s_hmNames.size()); v[x.name] = 1; }
    int best = 0, bestN = 0;
    for (auto& kv : by) { int n = 0; for (char f : kv.second) n += f; if (n > bestN || (n == bestN && kv.first == s_hmLastDelta)) { bestN = n; best = kv.first; } }
    s_hmResult.clear(); s_hmDelta = 0;
    if (bestN >= 2 || (bestN == 1 && s_hmNames.size() == 1) || (bestN >= 1 && best == s_hmLastDelta && best)) {
        s_hmDelta = best;
        for (auto& x : c) if (x.delta == best) {
            bool dup = false; for (auto& h : s_hmResult) if (h.name == s_hmNames[x.name]) dup = true;   // (first ID per name)
            if (!dup) s_hmResult.push_back({ s_hmNames[x.name], x.sid });
        }
    }
    s_hmCands = (int)c.size(); s_hmMb = (unsigned)(total >> 20); s_hmIds = ids; s_hmGuids = guids;
    s_hmPool.clear(); for (auto& kv : pool) s_hmPool.push_back(kv.first);
    s_hmState = 2;
    return 0;
}
// game thread: start a search when event names lack a Steam ID (at most every 15 s, again when the entries change); take results
static void HeapMatch(const std::vector<std::pair<int, std::string>>& e) {
    if (s_hmState == 2) {
        g_heapRiders = s_hmResult; if (s_hmDelta) s_hmLastDelta = s_hmDelta;
        Log("better chat: heap search - %d candidate(s), %d of %d name(s) matched, distance %d%s, %u MB read (Steam IDs seen: %d as numbers, %d as GUID text)",
            s_hmCands, (int)s_hmResult.size(), (int)s_hmNames.size(), s_hmDelta % 100000, s_hmDelta >= 50000 ? " (GUID text)" : "", s_hmMb, s_hmIds, s_hmGuids);
        { size_t before = g_idPool.size(); for (uint64_t v : s_hmPool) if (std::find(g_idPool.begin(), g_idPool.end(), v) == g_idPool.end()) g_idPool.push_back(v);
          if (g_idPool.size() != before) Log("better chat: %d Steam ID(s) known - matched by their Steam names", (int)g_idPool.size()); }
        s_hmState = 0; g_listDirty = true;
        // nothing found five times in a row: off for this session - each search reads several GB of memory (a test log: 4.5 GB
        // every 15 s, never a hit), the riders without an avatar stay as they are
        static int misses = 0;
        if (s_hmResult.empty() && g_idPool.empty()) { if (++misses == 5) Log("better chat: heap search off for this session (5 searches without a hit)"); } else misses = 0;
        if (misses >= 5) s_hmState = 3;
    }
    if (s_hmState != 0) return;
    std::vector<std::string> names; std::string key;
    for (auto& x : e) { if (x.second.size() < 2) continue; names.push_back(x.second); key += x.second; key += '\n'; }
    bool missing = false;
    for (auto& n : names) {
        bool known = false; for (auto& r : g_riders) if (r.name == n) known = true;
        if (!known) missing = true;
    }
    const ULONGLONG now = GetTickCount64();
    static ULONGLONG wait = 15000;   // (the same entries again: 15 s, 30 s, 60 s ... 2 min - riders without Steam stay unmatched)
    if (!missing || names.empty() || (key == g_heapKey && now < g_nextHeap)) return;
    wait = key == g_heapKey ? (wait * 2 > 120000 ? 120000 : wait * 2) : (g_idPool.empty() ? 15000 : 60000);   // (IDs known: new ones only with new riders)
    g_heapKey = key; g_nextHeap = now + wait;
    s_hmNames = names; s_hmState = 1;
    HANDLE h = CreateThread(nullptr, 0, HeapMatchThread, nullptr, 0, nullptr);
    if (h) CloseHandle(h); else s_hmState = 0;
}

// the event's names without a Steam ID: the known IDs by their Steam (persona) name - asked once per ID (name only), answered by Steam
// within a few frames; game thread
static void PersonaMatch(const std::vector<std::pair<int, std::string>>& e) {
    if (e.empty() || !Steam()) return;
    DiagOwnId(true);   // (the own ID from Steam - certain; always in the pool)
    if (g_ownSid && std::find(g_idPool.begin(), g_idPool.end(), g_ownSid) == g_idPool.end()) g_idPool.push_back(g_ownSid);
    if (g_idPool.empty()) return;
    static std::unordered_map<uint64_t, char> asked;
    for (uint64_t id : g_idPool) {
        if (!asked.count(id)) { asked[id] = 1; s_request(s_friends, id, true); }
        auto it = g_idPersona.find(id);
        if (it == g_idPersona.end() || it->second.empty()) { const char* pn = s_persona(s_friends, id); if (pn && *pn && strcmp(pn, "[unknown]")) g_idPersona[id] = pn; }
    }
    int added = 0;
    for (auto& x : e) {
        if (x.second.size() < 2) continue;
        bool known = false;
        for (auto& h : g_heapRiders) if (h.name == x.second) known = true;
        for (auto& r : g_riders) if (r.name == x.second && r.sid) known = true;
        if (known) continue;
        for (auto& kv : g_idPersona) if (kv.second == x.second || _stricmp(kv.second.c_str(), x.second.c_str()) == 0) { g_heapRiders.push_back({ x.second, kv.first }); added++; break; }
    }
    if (added) { g_listDirty = true; Log("better chat: %d rider(s) found by their Steam name", added); }
    {   // diagnosis (a test log: 20 IDs known, no name matched): how many IDs Steam named, is the own ID among them, does the own
        // Steam name stand in the event - a few lines per session, no names in the log
        static ULONGLONG next = 0; static int lines = 0;
        if (lines < 6 && GetTickCount64() >= next) {
            next = GetTickCount64() + 30000; lines++;
            DiagOwnId(true);
            int named = 0; for (auto& kv : g_idPersona) if (!kv.second.empty()) named++;
            const bool ownKnown = g_ownSid && std::find(g_idPool.begin(), g_idPool.end(), g_ownSid) != g_idPool.end();
            const char* ownName = g_ownSid ? s_persona(s_friends, g_ownSid) : nullptr; bool ownInEvent = false;
            for (auto& x : e) if (ownName && *ownName && _stricmp(ownName, x.second.c_str()) == 0) ownInEvent = true;
            int matched = 0; for (auto& x : e) for (auto& kv : g_idPersona) if (_stricmp(kv.second.c_str(), x.second.c_str()) == 0) { matched++; break; }
            Log("better chat diag: %d of %d Steam ID(s) named by Steam, %d of %d event name(s) match one; own ID among them: %s, own Steam name in the event: %s",
                named, (int)g_idPool.size(), matched, (int)e.size(), ownKnown ? "yes" : "no", ownInEvent ? "yes" : "no");
        }
    }
}

// ---- riders from the game's data section
static bool Printable(uintptr_t p, size_t maxLen, size_t minLen) {
    size_t n = 0;
    for (; n < maxLen; n++) { unsigned char c = rd<unsigned char>(p + n); if (!c) break; if (c < 32 || c == 127) return false; }
    return n >= minLen && n < maxLen;
}
static void Scan() {
    std::vector<Rider> found;
    auto* dos = (IMAGE_DOS_HEADER*)g_base;
    auto* nt = (IMAGE_NT_HEADERS64*)(g_base + dos->e_lfanew);
    IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    for (int s = 0; s < nt->FileHeader.NumberOfSections; s++) {
        if (!(sec[s].Characteristics & IMAGE_SCN_MEM_WRITE)) continue;
        uintptr_t a = g_base + sec[s].VirtualAddress, e = a + sec[s].Misc.VirtualSize;
        for (uintptr_t p = (a + 7) & ~(uintptr_t)7; p + 8 <= e; p += 8) {
            const uint64_t v = *(const uint64_t*)p;
            if ((uint32_t)(v >> 32) != 0x01100001u || !(uint32_t)v || p - a < 176) continue;
            if (!Printable(p - 168, 40, 1) || !Printable(p - 128, 64, 2)) continue;
            if (strstr((const char*)(p - 168), "@@") || strstr((const char*)(p - 128), "@@") || *(const char*)(p - 168) == '.') continue;   // (class names of the code)
            Rider r; r.sid = v; r.name.assign((const char*)(p - 168)); r.bike.assign((const char*)(p - 128));
            { const int n = *(const int*)(p + 28); r.num = n > 0 && n < 10000 ? n : 0; }   // race number (+28; -176 is something else: 1 while the profile said 2)
            bool dup = false; for (auto& f : found) if (f.sid == r.sid) dup = true;
            if (!dup) found.push_back(r);
        }
    }
    {   // riders found on the heap (by name, see HeapMatch); the number comes from the event entries
        std::vector<std::pair<int, std::string>> e; RaceEntries(e);
        PersonaMatch(e);
        for (auto& h : g_heapRiders) {
            bool dup = false; for (auto& f : found) if (f.sid == h.sid || f.name == h.name) dup = true;
            if (dup) continue;
            Rider r; r.sid = h.sid; r.name = h.name; for (auto& x : e) if (x.second == h.name) r.num = x.first;
            found.push_back(r);
        }
        HeapMatch(e);
    }
    {   // riders with a Steam ID from the online service (by race number)
        std::vector<std::pair<int, std::string>> e; RaceEntries(e);
        std::lock_guard<std::mutex> g(g_apiMx);
        for (auto& kv : g_apiSids) {
            bool dup = false; for (auto& f : found) if (f.sid == kv.second) dup = true;
            if (dup) continue;
            for (auto& x : e) if (x.first == kv.first) { Rider r; r.sid = kv.second; r.num = x.first; r.name = x.second; found.push_back(r); break; }
        }
    }
    // keep what is known already (Steam name, avatar sent)
    for (auto& f : found) for (auto& o : g_riders) if (o.sid == f.sid) { f.persona = o.persona; f.avatarSent = o.avatarSent; f.nextAvatarTry = o.nextAvatarTry; f.tries = o.tries; }
    bool changed = found.size() != g_riders.size();
    {   // the event's entries (plugin API) count as well: their names go to the page even without a Steam ID (see SendList)
        static std::string lastEntries; std::vector<std::pair<int, std::string>> e; RaceEntries(e);
        std::string k; for (auto& x : e) { k += std::to_string(x.first); k += '|'; k += x.second; k += '\n'; }
        if (k != lastEntries) { lastEntries = k; changed = true; }
    }
    for (size_t i = 0; !changed && i < found.size(); i++) changed = found[i].sid != g_riders[i].sid || found[i].num != g_riders[i].num || found[i].name != g_riders[i].name || found[i].persona != g_riders[i].persona;
    g_riders.swap(found);
    if (changed) { g_listDirty = true; Log("better chat: %d rider(s) in this session", (int)g_riders.size()); }
    static bool once = false; if (!once) { once = true; Log("better chat: first rider scan - %d rider(s)", (int)g_riders.size()); }
    if (g_riders.empty()) { static int empties = 0; if (++empties == 3) DiagOwnId(); }   // (nobody found three times: where is the own ID?)
}

static const char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static void B64(std::wstring& out, const uint8_t* d, size_t n) {
    for (size_t i = 0; i < n; i += 3) {
        uint32_t v = d[i] << 16 | (i + 1 < n ? d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        out += kB64[v >> 18 & 63]; out += kB64[v >> 12 & 63];
        out += i + 1 < n ? kB64[v >> 6 & 63] : L'='; out += i + 2 < n ? kB64[v & 63] : L'=';
    }
}
static void JsonU8(std::wstring& out, const std::string& s) {   // UTF-8 text (Steam names) -> JSON string
    out += L'"';
    for (wchar_t c : U2W(s)) {
        if (c == L'"' || c == L'\\') { out += L'\\'; out += c; }
        else if (c < 0x20) { wchar_t b[8]; swprintf(b, 8, L"\\u%04x", (unsigned)c); out += b; }
        else out += c;
    }
    out += L'"';
}

static void SendList() {
    std::wstring j = L"{\"type\":\"chatRiders\",\"on\":";
    j += g_on ? L"true" : L"false";
    j += L",\"cfg\":"; j += U2W(g_cfg);
    j += L",\"list\":[";
    for (size_t i = 0; i < g_riders.size(); i++) {
        const Rider& r = g_riders[i];
        if (i) j += L',';
        wchar_t id[32]; swprintf(id, 32, L"\"%llu\"", (unsigned long long)r.sid);
        j += L"{\"sid\":"; j += id;
        { wchar_t nb[24]; swprintf(nb, 24, L",\"num\":%d", r.num); j += nb; }
        j += L",\"name\":"; JsonStr(j, r.name.c_str(), 40);
        j += L",\"bike\":"; JsonStr(j, r.bike.c_str(), 64);
        j += L",\"persona\":"; JsonU8(j, r.persona);
        j += L'}';
    }
    // riders of the event that the scan did not find with a Steam ID (e.g. on some servers): name and number from the plugin API -
    // the chat still knows them (one line per message, colours); no avatar / Steam name (sid "n<number>")
    {
        std::vector<std::pair<int, std::string>> e; RaceEntries(e);
        bool first = g_riders.empty();
        for (auto& x : e) {
            bool known = false; for (auto& r : g_riders) if (r.name == x.second) known = true;
            if (known || x.second.empty()) continue;
            if (!first) j += L','; first = false;
            wchar_t id[48]; swprintf(id, 48, L"{\"sid\":\"n%d\",\"num\":%d,\"name\":", x.first, x.first); j += id;
            JsonStr(j, x.second.c_str(), 100); j += L",\"bike\":\"\",\"persona\":\"\"}";
        }
    }
    j += L"]}";
    PostJs(j.c_str());
}

// once per frame (game thread)
static void Frame(bool moduleOn, int cfgVer, const std::string& page, bool pageReady) {
    const ULONGLONG now = GetTickCount64();
    if (moduleOn != g_on) { g_on = moduleOn; g_listDirty = true; }
    if (cfgVer != g_cfgVer) { g_cfgVer = cfgVer; g_cfg = modhost::chatConfigJson(); g_listDirty = true; }
    const bool multi = page.rfind("mtrackm", 0) == 0 || page.rfind("chat/", 0) == 0;
    if ((!g_on && !g_want) || !multi || !pageReady) { if (g_listDirty && pageReady) { g_listDirty = false; SendList(); } return; }
    if (now >= g_nextScan) { g_nextScan = now + 2000; Scan(); }
    if (Steam()) {
        for (auto& r : g_riders) {
            if (r.persona.empty() || r.persona == "[unknown]") {
                if (r.tries == 0) s_request(s_friends, r.sid, false);   // (name + avatar of riders who are not friends)
                const char* pn = s_persona(s_friends, r.sid);
                if (pn && *pn && strcmp(pn, "[unknown]")) { r.persona = pn; g_listDirty = true; }
            }
            if (!r.avatarSent && now >= r.nextAvatarTry && r.tries < 30) {
                r.tries++; r.nextAvatarTry = now + 1000;
                int img = s_avatar(s_friends, r.sid);   // 0 = none, -1 = still loading
                uint32_t w = 0, h = 0;
                if (img > 0 && s_imgSize(s_utils, img, &w, &h) && w && h && w <= 256 && h <= 256) {
                    std::vector<uint8_t> px((size_t)w * h * 4);
                    if (s_imgRgba(s_utils, img, px.data(), (int)px.size())) {
                        wchar_t head[96]; swprintf(head, 96, L"{\"type\":\"chatAvatar\",\"sid\":\"%llu\",\"w\":%u,\"h\":%u,\"rgba\":\"", (unsigned long long)r.sid, w, h);
                        std::wstring j = head; B64(j, px.data(), px.size()); j += L"\"}";
                        PostJs(j.c_str());
                        r.avatarSent = true;
                        Log("better chat: avatar %ux%u sent", w, h);
                    }
                }
            }
        }
    }
    if (g_listDirty) { g_listDirty = false; SendList(); }
}
// the page was (re)loaded: send everything again
static void PageReloaded() { g_listDirty = true; for (auto& r : g_riders) { r.avatarSent = false; r.tries = 0; r.nextAvatarTry = 0; } }

// "steamprofile\t<sid>" from the page: open the profile in the Steam overlay (only for riders of this session)
static void OpenProfile(const std::string& sidText) {
    const uint64_t sid = strtoull(sidText.c_str(), nullptr, 10);
    bool known = false; for (auto& r : g_riders) if (r.sid == sid) known = true;
    if (!known || !Steam()) { Log("better chat: profile request ignored (unknown rider or no Steam)"); return; }
    s_overlay(s_friends, "steamid", sid);
    Log("better chat: Steam profile opened in the overlay");
}
// a web page in the Steam overlay (mxbmods.h: a mod's page) - false without Steam or with the overlay switched off (the caller
// opens the default browser then). Mode 1 = modal: the overlay closes again when the page is closed.
static bool OpenWeb(const std::string& url) {
    if (!Steam()) return false;
    HMODULE sa = GetModuleHandleW(L"steam_api64.dll"); if (!sa) return false;
    typedef bool (*FnOverlayOn)(void*); typedef void (*FnWebPage)(void*, const char*, int);
    auto on = (FnOverlayOn)GetProcAddress(sa, "SteamAPI_ISteamUtils_IsOverlayEnabled");
    auto web = (FnWebPage)GetProcAddress(sa, "SteamAPI_ISteamFriends_ActivateGameOverlayToWebPage");
    if (!on || !web || !on(s_utils)) return false;
    web(s_friends, url.c_str(), 1);
    return true;
}

}  // namespace betterchat
