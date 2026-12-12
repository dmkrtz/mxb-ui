// MXB-UI module "Better chat": chat lines with the rider's Steam avatar and Steam name; a click on the name opens
// the Steam profile in the Steam overlay. Included by htmlui.cpp (uses its helpers: rd, g_base, G, PostJs, Log, U2W, JsonStr).
//
// Riders with a Steam ID: the player (Steam tells the own ID) and the MXB-UI riders who show themselves through Online Services -
// each of them sends only his own ID (online.h). The game gives no other riders' IDs, and none are searched for in its memory
// (a test as a spectator on a full server, 2026-12-12: nothing found - the search was removed). Names and race numbers come
// from the plugin API (the event's entries); nothing of this is sent anywhere.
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

// the player's own SteamID - asked from Steam (ISteamUser), nothing is read from the game's memory
static uint64_t g_ownSid = 0;
static void DiagOwnId(bool = false) {
    static bool done = false; if (done || !Steam()) return; done = true;
    HMODULE sa = GetModuleHandleW(L"steam_api64.dll");
    typedef void* (__cdecl* FnGetUser)(void*, int, int, const char*); typedef uint64_t (__cdecl* FnSid)(void*);
    auto create = (FnCreateIf)GetProcAddress(sa, "SteamInternal_CreateInterface");
    auto getUser = (FnGetUser)GetProcAddress(sa, "SteamAPI_ISteamClient_GetISteamUser");
    auto sidFn = (FnSid)GetProcAddress(sa, "SteamAPI_ISteamUser_GetSteamID");
    auto hu = (FnHandle)GetProcAddress(sa, "SteamAPI_GetHSteamUser"); auto hp = (FnHandle)GetProcAddress(sa, "SteamAPI_GetHSteamPipe");
    void* client = create ? create("SteamClient017") : nullptr; void* u = nullptr;
    const char* vers[] = { "SteamUser020", "SteamUser019", "SteamUser018", "SteamUser017" };
    for (const char* v : vers) if (!u && client && getUser) u = getUser(client, hu(), hp(), v);
    if (!u || !sidFn) { Log("better chat: no ISteamUser - own Steam ID unknown"); return; }
    g_ownSid = sidFn(u);
}

static void Scan() {
    std::vector<Rider> found;
    std::vector<std::pair<int, std::string>> e; RaceEntries(e);
    DiagOwnId(true);
    if (g_ownSid && Steam()) {   // the player: the event entry with his Steam name (online the game shows the Steam name)
        const char* own = s_persona(s_friends, g_ownSid);
        if (own && *own) for (auto& x : e) if (x.second == own) { Rider r; r.sid = g_ownSid; r.num = x.first; r.name = x.second; found.push_back(r); break; }
    }
    {   // riders with a Steam ID from the online service (by race number): each MXB-UI rider sent his own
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
