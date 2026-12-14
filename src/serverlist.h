// Module "Online Services", part "share the server list" (settings page "Online"; modhost::onlineListOn): the server list the
// game gets from the master server when the server browser opens, and the answers of the servers to the browser's pings,
// go to servers.mxb-mods.com (POST /api/submit, format 2 - the same fields as the collector). Like the old MXB-WebUI, better:
// nothing extra is asked from any server - only what the game receives anyway is read.
//   - Packets: the game's recvfrom (calls from mxbikes.exe only) - copied into a queue, read on the game thread later.
//   - Key: every packet is Blowfish-ECB with the game's fixed key. The plugin carries no key: it finds the game's own key
//     state in memory (the key schedule function is found by the Blowfish start values it copies, its caller passes the
//     state - see Documentation\MXBIKES-MASTER-PROTOKOLL.md). The Steam version's code is encrypted on disk (Steam DRM) -
//     the search runs on the loaded game.
//   - Master LIST pages ("LIST\n<first>\n<last 0|1>\n" + records) and SERVERINFO (int32 1, nonce, name ...): formats as in
//     C:\mxb-collector\mxbquery.py. (The browser's pings are only "PING\n<n>" / "ECHO\n<n>" - the players come from the list.)
//   - At most one submit every 2 minutes (the API takes 3 per minute and IP), a few seconds after the last page.
// Included by htmlui.cpp after online.h (uses g_base, Log, racedata, online::Request, modhost).
#pragma once
#include <map>

namespace serverlist {

// ---------------------------------------------------------------- the game's key state (P[18] + S[4][256], 4168 bytes)
static uint32_t s_P[18], s_S[4][256];
static int s_keyState = 0;   // 0 not searched, 1 found, -1 not found
static bool FindKey() {
    if (s_keyState) return s_keyState > 0;
    s_keyState = -1;
    if (!g_base) return false;
    const auto* dos = (const IMAGE_DOS_HEADER*)g_base; const auto* nt = (const IMAGE_NT_HEADERS*)(g_base + dos->e_lfanew);
    const unsigned char* img = (const unsigned char*)g_base; const size_t size = nt->OptionalHeader.SizeOfImage;
    const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    const unsigned char* code = nullptr; size_t codeLen = 0;
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) if (!memcmp(sec[i].Name, ".text", 5)) { code = img + sec[i].VirtualAddress; codeLen = sec[i].Misc.VirtualSize; }
    if (!code) { Log("server list: no code section"); return false; }
    // 1. the Blowfish start values (P-array = digits of pi) in the game's data
    static const unsigned char pi[8] = {0x88, 0x6A, 0x3F, 0x24, 0xD3, 0x08, 0xA3, 0x85};
    const unsigned char* piAt = nullptr;
    for (size_t i = 0; i + 8 <= size && !piAt; i += 4) if (!memcmp(img + i, pi, 8)) piAt = img + i;
    if (!piAt) { Log("server list: Blowfish start values not found"); return false; }
    // 2. the code that loads them (rip-relative lea / mov) = the key schedule; its start = after the CC padding before it
    const unsigned char* ks = nullptr;
    for (size_t o = 0; o + 7 <= codeLen && !ks; o++) {
        const unsigned char* q = code + o;
        if ((q[0] == 0x48 || q[0] == 0x4C) && (q[1] == 0x8D || q[1] == 0x8B) && (q[2] & 0xC7) == 0x05 && q + 7 + *(const int32_t*)(q + 3) == piAt) {
            const unsigned char* s = q; while (s > code + 2 && !(s[-1] == 0xCC && s[-2] == 0xCC)) s--;
            ks = s;
        }
    }
    if (!ks) { Log("server list: key schedule not found"); return false; }
    // 3. its caller: lea rcx,[rip+state] shortly before call ks
    const unsigned char* state = nullptr;
    for (size_t o = 24; o + 5 <= codeLen && !state; o++) {
        const unsigned char* c = code + o;
        if (c[0] != 0xE8 || c + 5 + *(const int32_t*)(c + 1) != ks) continue;
        for (int k = 7; k <= 24 && !state; k++) {
            const unsigned char* l = c - k;
            if (l[0] == 0x48 && l[1] == 0x8D && l[2] == 0x0D) state = l + 7 + *(const int32_t*)(l + 3);
        }
    }
    if (!state || state < img || state + 4168 > img + size) { Log("server list: key state not found"); return false; }
    memcpy(s_P, state, sizeof s_P); memcpy(s_S, state + sizeof s_P, sizeof s_S);
    if (s_P[0] == 0x243F6A88 || !s_P[0]) { Log("server list: key state not ready"); s_keyState = 0; return false; }   // (try again later)
    s_keyState = 1; Log("server list: the game's key found");
    return true;
}
static inline uint32_t F(uint32_t x) { return ((s_S[0][x >> 24] + s_S[1][(x >> 16) & 255]) ^ s_S[2][(x >> 8) & 255]) + s_S[3][x & 255]; }
static void Decrypt(unsigned char* d, size_t n) {   // ECB, 32-bit words big endian (as in mxbquery.py)
    for (size_t o = 0; o + 8 <= n; o += 8) {
        uint32_t l = ((uint32_t)d[o] << 24) | ((uint32_t)d[o + 1] << 16) | ((uint32_t)d[o + 2] << 8) | d[o + 3];
        uint32_t r = ((uint32_t)d[o + 4] << 24) | ((uint32_t)d[o + 5] << 16) | ((uint32_t)d[o + 6] << 8) | d[o + 7];
        for (int i = 17; i > 1; i--) { l ^= s_P[i]; r ^= F(l); std::swap(l, r); }
        std::swap(l, r); r ^= s_P[1]; l ^= s_P[0];
        d[o] = l >> 24; d[o + 1] = l >> 16; d[o + 2] = l >> 8; d[o + 3] = l; d[o + 4] = r >> 24; d[o + 5] = r >> 16; d[o + 6] = r >> 8; d[o + 7] = r;
    }
}

// ---------------------------------------------------------------- received packets (the game's recvfrom)
struct Pkt { uint32_t ip; uint16_t port; std::string data; };
static std::mutex s_qMx; static std::vector<Pkt> s_q; static std::atomic<bool> s_capture{false};
typedef int (WSAAPI* FnRecvFrom)(SOCKET, char*, int, int, sockaddr*, int*);
static FnRecvFrom s_recvOrig = nullptr; static void* s_recvTarget = nullptr;
static int WSAAPI HookRecvFrom(SOCKET s, char* buf, int len, int flags, sockaddr* from, int* fromlen) {
    const int n = s_recvOrig(s, buf, len, flags, from, fromlen);
    void* ret = __builtin_return_address(0);
    if (n >= 16 && n <= 4096 && (n & 7) == 0 && s_capture && !racedata::g_have && from && g_base && (uintptr_t)ret >= g_base && (uintptr_t)ret < g_base + 0x4000000) {
        uint32_t ip = 0; uint16_t port = 0;
        if (from->sa_family == AF_INET) { ip = ((sockaddr_in*)from)->sin_addr.s_addr; port = ntohs(((sockaddr_in*)from)->sin_port); }
        else if (from->sa_family == AF_INET6) {
            const unsigned char* b = ((sockaddr_in6*)from)->sin6_addr.s6_addr; bool m = b[10] == 0xff && b[11] == 0xff; for (int k = 0; k < 10; k++) if (b[k]) m = false;
            if (m) { memcpy(&ip, b + 12, 4); port = ntohs(((sockaddr_in6*)from)->sin6_port); }
        }
        if (ip) { std::lock_guard<std::mutex> g(s_qMx); if (s_q.size() < 4096) s_q.push_back({ip, port, std::string(buf, n)}); }
    }
    // the server the player is on: the source the game receives the most from (counted for online.h - no sendto watch needed)
    if (n > 0 && from && racedata::g_have) {   // (any caller while on a server - another plugin may sit between the game and recvfrom)
        uint32_t ip = 0; uint16_t port = 0;
        if (from->sa_family == AF_INET) { ip = ((sockaddr_in*)from)->sin_addr.s_addr; port = ntohs(((sockaddr_in*)from)->sin_port); }
        else if (from->sa_family == AF_INET6) {
            const unsigned char* b = ((sockaddr_in6*)from)->sin6_addr.s6_addr; bool m = b[10] == 0xff && b[11] == 0xff; for (int k = 0; k < 10; k++) if (b[k]) m = false;
            if (m) { memcpy(&ip, b + 12, 4); port = ntohs(((sockaddr_in6*)from)->sin6_port); }
        }
        if (ip) online::CountDest(ip, port);
    }
    return n;
}
static void Hook() {
    if (s_recvTarget) return;
    HMODULE w = GetModuleHandleW(L"ws2_32.dll"); if (!w) return;
    void* p = (void*)GetProcAddress(w, "recvfrom"); if (!p) return;
    if (MH_CreateHook(p, (void*)&HookRecvFrom, (void**)&s_recvOrig) == MH_OK && MH_EnableHook(p) == MH_OK) { s_recvTarget = p; Log("server list: reading the game's received packets"); }
    else Log("server list: could not read the game's received packets");
}
// only disabled, never removed: MH_RemoveHook frees the trampoline while a game thread may still be inside the hook (old core stays loaded)
static void Unhook() { s_capture = false; if (s_recvTarget) MH_DisableHook(s_recvTarget); }

// ---------------------------------------------------------------- the list
static std::string AddrOf(const std::string& name, const std::string& track);
struct Rec {
    std::string name, location, track, layout, categories, bikes, eventType, raceJson, weatherJson, rulesJson;
    int players = 0, max = 0, rating = 0; bool password = false, dedicated = false, live = false;
};
static std::map<std::string, Rec> s_list;          // "ip:port" -> server
static ULONGLONG s_lastPage = 0, s_completeAt = 0, s_lastSubmit = 0;
static int s_pages = 0;
static std::atomic<int> s_busy{0};
static std::string s_status = "not yet";
struct Rd {
    const unsigned char* b; size_t p, end; bool bad = false;
    bool need(size_t n) { if (p + n > end) bad = true; return !bad; }
    int u8() { return need(1) ? b[p++] : 0; }
    int u16() { if (!need(2)) return 0; int v = b[p] | (b[p + 1] << 8); p += 2; return v; }
    uint32_t u32() { if (!need(4)) return 0; uint32_t v; memcpy(&v, b + p, 4); p += 4; return v; }
    std::string str(char t = 0) { size_t e = p; while (e < end && (char)b[e] != t) e++; if (e >= end) { bad = true; return ""; } std::string s((const char*)b + p, e - p); p = e + 1; return s; }
};
static std::string Utf8(const std::string& s) {   // the game's texts: UTF-8, else Windows-1252
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), (int)s.size(), nullptr, 0) > 0 || s.empty()) return s;
    const int n = MultiByteToWideChar(1252, 0, s.data(), (int)s.size(), nullptr, 0); std::wstring w(n, 0); MultiByteToWideChar(1252, 0, s.data(), (int)s.size(), &w[0], n);
    return W2U(w);
}
static void Esc(std::string& o, const std::string& s) {
    o += '"';
    for (unsigned char c : Utf8(s.size() > 200 ? s.substr(0, 200) : s)) { if (c == '"' || c == '\\') { o += '\\'; o += (char)c; } else if (c < 0x20) { char t[8]; snprintf(t, sizeof t, "\\u%04x", c); o += t; } else o += (char)c; }
    o += '"';
}
static const char* kFormats[] = {"prequalify+qualify_race", "qualify_practice"};
static const char* kLenFmt[] = {"percent+2laps", "minutes+extralaps", "laps"};
static const char* kCond[] = {"sunny", "cloudy", "rainy"};
static void ParseBlob(Rd r, Rec& x) {   // event block (same in SERVERINFO and LIST)
    x.dedicated = r.u8() != 0; x.track = r.str(); x.layout = r.str(); x.categories = r.str(); x.bikes = r.str();
    const int et = r.u8(); x.eventType = et == 1 ? "open_practice" : et == 2 ? "race_weekend" : "";
    if (r.bad) return;
    if (et == 2 && r.need(8)) {
        const unsigned char* q = r.b + r.p; r.p += 8;
        const int fmt = q[0], prac = q[1], qual = q[2], warm = q[3], flags = q[4], length = q[5], lfmt = q[6], extra = q[7];
        char t[96];
        if (lfmt == 0) snprintf(t, sizeof t, "%d min + 2 laps (%d%%)", 30 * length / 100, length); else if (lfmt == 1) snprintf(t, sizeof t, "%d min + %d laps", length, extra); else snprintf(t, sizeof t, "%d laps", length);
        char j[512];
        snprintf(j, sizeof j, "{\"format\":\"%s\",\"practice_min\":%d,\"qualify_min\":%d,\"warmup_min\":%d,\"sighting_lap\":%s,\"race_length_format\":\"%s\",\"race_length\":%d,\"race_extralaps\":%d,\"race_length_text\":\"%s\",\"races\":2}",
                 fmt < 2 ? kFormats[fmt] : "?", prac, qual, warm, (flags & 2) ? "true" : "false", lfmt < 3 ? kLenFmt[lfmt] : "?", length, lfmt == 1 ? extra : (lfmt == 0 ? 2 : 0), t);
        x.raceJson = j;
    } else if (et != 1) return;
    if (r.need(6)) {
        const unsigned char* q = r.b + r.p; r.p += 6;
        char j[200];
        snprintf(j, sizeof j, "{\"realistic\":%s,\"conditions\":\"%s\"}", q[1] ? "true" : "false", q[2] < 3 ? kCond[q[2]] : "?"); x.weatherJson = j;
        snprintf(j, sizeof j, "{\"force_cockpit\":%s,\"no_aids\":%s,\"limited_tyre_sets\":%s}", q[3] ? "true" : "false", q[4] ? "true" : "false", q[5] ? "true" : "false"); x.rulesJson = j;
    }
}
static std::string Ip16(const unsigned char* b) {   // IPv4-mapped only (the API takes IPv4)
    bool m = b[10] == 0xff && b[11] == 0xff; for (int k = 0; k < 10; k++) if (b[k]) m = false;
    if (!m) return ""; char t[20]; snprintf(t, sizeof t, "%u.%u.%u.%u", b[12], b[13], b[14], b[15]); return t;
}
static void OnList(const unsigned char* d, size_t n) {
    // "LIST\n<first>\n<last>\n" + records
    size_t p = 5; int nl = 0; size_t body = 0; std::string last;
    for (size_t i = 5; i < n && i < 64; i++) if (d[i] == '\n' && ++nl == 2) { body = i + 1; break; }
    if (!body) return;
    { size_t e = 5; while (e < n && d[e] != '\n') e++; size_t f = e + 1, g = f; while (g < n && d[g] != '\n') g++; last = std::string((const char*)d + f, g - f); (void)p; }
    Rd r{d, body, n};
    while (!r.bad && r.end - r.p >= 8) {
        Rec x; x.name = r.str('\n'); r.u8(); unsigned char a[16] = {}; if (r.need(16)) { memcpy(a, r.b + r.p, 16); r.p += 16; }
        int port = 0; if (r.need(2)) { port = (r.b[r.p] << 8) | r.b[r.p + 1]; r.p += 2; }
        r.u8(); if (r.need(18)) r.p += 18;   // (the host's own LAN address: never used)
        x.players = r.u8(); x.max = r.u8(); x.password = r.u8() != 0; x.location = r.str('\n'); x.rating = (int)r.u32();
        const int bl = r.u16(); if (!r.need(bl) || r.bad) break;
        Rd br{r.b, r.p, r.p + bl}; ParseBlob(br, x); r.p += bl;
        const std::string ip = Ip16(a);
        if (ip.empty() || !port || x.name.empty()) continue;
        s_list[ip + ":" + std::to_string(port)] = x;
    }
    s_pages++; s_lastPage = GetTickCount64();
    if (last == "1") s_completeAt = s_lastPage;
}
static void OnServerInfo(uint32_t ip, uint16_t port, const unsigned char* d, size_t n) {
    in_addr ia; ia.s_addr = ip; char k[40]; snprintf(k, sizeof k, "%s:%u", inet_ntoa(ia), (unsigned)port);
    auto it = s_list.find(k); if (it == s_list.end()) return;   // (only servers of the list)
    Rd r{d, 8, n}; Rec& x = it->second;
    const std::string name = r.str(); const int mx = r.u8(), pl = r.u8(); r.u8();
    if (r.bad || name.empty()) return;
    x.name = name; x.max = mx; x.players = pl; x.live = true;
}
static std::string Body(int& count) {
    std::string j = "{\"source\":\"plugin\",\"format\":2,\"servers\":["; count = 0;
    for (auto& kv : s_list) {
        const Rec& x = kv.second; const size_t c = kv.first.rfind(':');
        if (count) j += ",";
        j += "{\"name\":"; Esc(j, x.name); j += ",\"addr\":\"" + kv.first + "\",\"players\":" + std::to_string(x.players) + ",\"max\":" + std::to_string(x.max);
        j += ",\"location\":"; Esc(j, x.location); j += ",\"track\":"; Esc(j, x.track); j += ",\"categories\":"; Esc(j, x.categories);
        j += ",\"details\":{\"ip\":\"" + kv.first.substr(0, c) + "\",\"port\":" + kv.first.substr(c + 1) + ",\"password\":" + (x.password ? "true" : "false") + ",\"dedicated\":" + (x.dedicated ? "true" : "false");
        static const char* rc[] = {"null", "\"D\"", "\"C\"", "\"B\"", "\"A\""};
        j += std::string(",\"rating_class\":") + (x.rating >= 0 && x.rating <= 4 ? rc[x.rating] : "null") + ",\"layout\":"; Esc(j, x.layout);
        auto list = [&](const char* key, const std::string& s) {
            j += std::string(",\"") + key + "\":["; int n = 0; size_t a = 0;
            while (a <= s.size() && n < 64) { size_t e = s.find('/', a); if (e == std::string::npos) e = s.size(); if (e > a) { if (n++) j += ","; Esc(j, s.substr(a, e - a)); } a = e + 1; }
            j += "]";
        };
        list("categories", x.categories); list("bikes", x.bikes);
        if (!x.eventType.empty()) { j += ",\"event_type\":\"" + x.eventType + "\""; }
        if (!x.raceJson.empty()) j += ",\"race\":" + x.raceJson;
        if (!x.weatherJson.empty()) j += ",\"weather\":" + x.weatherJson + ",\"rules\":" + x.rulesJson;
        j += ",\"online\":true}}";
        count++;
    }
    return j + "]}";
}
static DWORD WINAPI SubmitWorker(void* p) {   // p: the body; a body that starts with '1' is the own server only (status line stays)
    std::string* body = (std::string*)p; int status = 0; std::string answer;
    const bool one = !body->empty() && (*body)[0] == '1'; if (one) body->erase(0, 1);
    const bool ok = online::Request(L"POST", L"/api/submit", *body, status, answer);
    delete body;
    int acc = -1; { size_t a = answer.find("\"accepted\":"); if (a != std::string::npos) acc = atoi(answer.c_str() + a + 11); }
    SYSTEMTIME t; GetLocalTime(&t); char tm[16]; snprintf(tm, sizeof tm, "%02d:%02d", t.wHour, t.wMinute);
    std::string st = !ok ? "no connection to servers.mxb-mods.com" : status == 200 ? std::string("shared ") + std::to_string(acc) + " server(s) at " + tm : "the service answered " + std::to_string(status);
    if (!one) { std::lock_guard<std::mutex> g(s_qMx); s_status = st; }
    Log("server list: %s%s", one ? "(own server) " : "", st.c_str());
    s_busy = 0; return 0;
}
// MXB TrackTalk riders per server for the server browser: GET /api/voice/counts
// ({"servers":{"ip:port":n}} - aggregated numbers only) at most once a minute while the browser is open; the page gets
// [[name, track, n], ...] for the servers of the list (voicecounts in pluginhud.js, drawn in the name column by widgets.js)
static std::mutex s_vcMx; static std::map<std::string, int> s_vc; static std::atomic<int> s_vcBusy{0}; static std::atomic<bool> s_vcNew{false};
static DWORD WINAPI VoiceCountsWorker(void*) {
    int status = 0; std::string a;
    std::map<std::string, int> m;
    if (online::Request(L"GET", L"/api/voice/counts", "", status, a) && status == 200) {
        size_t p = a.find("\"servers\":{");
        if (p != std::string::npos) {
            p += 11; const size_t end = a.find('}', p);
            while (p < end && m.size() < 2000) {
                const size_t q1 = a.find('"', p); if (q1 == std::string::npos || q1 >= end) break;
                const size_t q2 = a.find('"', q1 + 1); if (q2 == std::string::npos || q2 >= end) break;
                const size_t c = a.find(':', q2); if (c == std::string::npos || c >= end) break;
                const int n = atoi(a.c_str() + c + 1); if (n > 0 && n < 1000 && q2 - q1 < 64) m[a.substr(q1 + 1, q2 - q1 - 1)] = n;
                p = c + 1;
            }
        }
        static bool told = false; if (!told) { told = true; Log("server list: TrackTalk riders known on %d server(s)", (int)m.size()); }
    } else { static int n = 0; if (++n <= 3) Log("server list: TrackTalk riders per server - the service answered %d", status); }
    { std::lock_guard<std::mutex> g(s_vcMx); s_vc.swap(m); }
    s_vcNew = true; s_vcBusy = 0; return 0;
}
static void VoiceCounts() {   // game thread, from Frame
    static ULONGLONG next = 0; static std::string lastJson; static size_t listWas = 0;
    const ULONGLONG now = GetTickCount64();
    const bool browser = g_lastPage == "home/multisetup";
    if (browser && now >= next && !s_vcBusy) {
        int z = 0;
        if (s_vcBusy.compare_exchange_strong(z, 1)) {
            HANDLE h = CreateThread(nullptr, 0, VoiceCountsWorker, nullptr, 0, nullptr);
            if (h) { CloseHandle(h); next = now + 60000; } else s_vcBusy = 0;
        }
    }
    if (!s_vcNew && s_list.size() == listWas) return;
    s_vcNew = false; listWas = s_list.size();
    std::string j = "{\"type\":\"voicecounts\",\"list\":[";
    { std::lock_guard<std::mutex> g(s_vcMx); bool f = true;
      for (auto& kv : s_vc) { auto it = s_list.find(kv.first); if (it == s_list.end()) continue;
          j += f ? "[" : ",["; f = false; Esc(j, Utf8(it->second.name)); j += ","; Esc(j, Utf8(it->second.track)); j += "," + std::to_string(kv.second) + "]"; } }
    j += "]}";
    if (j != lastJson) { lastJson = j; PostJs(U2W(j).c_str()); }
}
// once per UI frame (game thread)
static void Frame() {
    const bool on = modhost::onlineListOn() && !OnlineConsentPending();   // (a new installation: nothing before the welcome dialog's choice)
    static bool was = false;
    if (on != was) { was = on; if (on) Hook(); s_capture = on; }
    std::string st; { std::lock_guard<std::mutex> g(s_qMx); st = s_status; }
    modhost::onlineListStatus(on ? st : "off");
    if (!on) return;
    VoiceCounts();
    // the own server's address for the presence heartbeat (online.h): from the list, by the event's name and track
    online::s_listAddr = racedata::g_have ? AddrOf(racedata::g_event, racedata::g_track) : std::string();
    // ... else by the server the player picked in the browser: the list shows the SERVER's name ("dmkrtz"), the event has its own
    // ("Test") and the track may be named differently ("Club" / "MXB Club") - a server in the own network was "waiting" for ever
    if (online::s_listAddr.empty() && racedata::g_have && !online::s_joined.empty()) online::s_listAddr = AddrOf(online::s_joined, "");
    online::s_listKnows = [](const std::string& a) { return s_list.count(a) > 0; };
    {   // diagnosis + fallback: in an event without a match in the list (once per event; server names are public)
        static bool had = false; static ULONGLONG since = 0; static bool told = false;
        if (racedata::g_have != had) { had = racedata::g_have; since = GetTickCount64(); told = false; }
        if (had && online::s_listAddr.empty() && !told && GetTickCount64() - since > 10000) {
            told = true;
            int byName = 0; std::string tracks;
            for (auto& kv : s_list) if (kv.second.name == racedata::g_event) { byName++; if (tracks.size() < 120) tracks += "'" + kv.second.track + "' "; }
            Log("server list: event '%s' (track '%s') not found in the list of %d server(s) - same name: %d %s- the address comes from the packets the game receives",
                racedata::g_event.c_str(), racedata::g_track.c_str(), (int)s_list.size(), byName, tracks.c_str());
        }
    }
    std::vector<Pkt> q; { std::lock_guard<std::mutex> g(s_qMx); q.swap(s_q); }
    for (auto& k : q) {
        if (!FindKey()) break;
        Decrypt((unsigned char*)&k.data[0], k.data.size());
        const unsigned char* d = (const unsigned char*)k.data.data(); const size_t n = k.data.size();
        if (k.port == 54200 && n > 8 && !memcmp(d, "LIST\n", 5)) OnList(d, n);
        else if (k.port != 54200 && n >= 16 && *(const int32_t*)d == 1) OnServerInfo(k.ip, k.port, d, n);
        else if (k.port != 54200 && n >= 20 && *(const int32_t*)d == -1 && *(const int32_t*)(d + 4) == 1) OnServerInfo(k.ip, k.port, d + 4, n - 4);

    }
    const ULONGLONG now = GetTickCount64();
    {   // on a server of the list: its players right now (active riders of the event) - the master list is from before the join
        static ULONGLONG lastCur = 0; static std::string lastAddr; static int lastCount = -1;
        const std::string a = online::s_srv; auto it = a.empty() || !racedata::g_have ? s_list.end() : s_list.find(a);
        if (it != s_list.end()) {
            int active = 0; for (auto& kv : racedata::g_riders) if (kv.second.active) active++;
            const bool changed = a != lastAddr || active != lastCount;
            // only when the event has more riders than the list says (the list counts spectators too - a lower number would be worse)
            if (active > it->second.players && !s_busy && (lastCur == 0 || now - lastCur > 120000 || (changed && now - lastCur > 30000))) {
                Rec x = it->second; x.players = active < 255 ? active : 255;
                std::map<std::string, Rec> one; one[a] = x; one.swap(s_list); int count = 0; std::string* body = new std::string("1" + Body(count)); one.swap(s_list);
                int z = 0;
                if (s_busy.compare_exchange_strong(z, 1)) {
                    HANDLE h = CreateThread(nullptr, 0, SubmitWorker, body, 0, nullptr);
                    if (h) { CloseHandle(h); lastCur = now; lastAddr = a; lastCount = active; it->second.players = x.players; Log("server list: the server I am on - %d player(s) now", active); }
                    else { delete body; s_busy = 0; }
                } else delete body;
            }
        }
    }
    // after the last page: 8 s for the pings' answers; without a last page: 20 s after the last one
    const bool due = s_pages && ((s_completeAt && now - s_completeAt > 8000) || (!s_completeAt && now - s_lastPage > 20000));
    if (due && !s_busy && (s_lastSubmit == 0 || now - s_lastSubmit > 120000) && !s_list.empty()) {
        int count = 0; std::string* body = new std::string(Body(count));
        int z = 0;
        if (s_busy.compare_exchange_strong(z, 1)) {
            HANDLE h = CreateThread(nullptr, 0, SubmitWorker, body, 0, nullptr);
            if (h) { CloseHandle(h); s_lastSubmit = now; Log("server list: sending %d server(s) (%d page(s))", count, s_pages); s_pages = 0; s_completeAt = 0; }
            else { delete body; s_busy = 0; }
        } else delete body;
    }
}
// for lookups (declared above): the address of a server by its name and track (when the player opened the browser)
static std::string AddrOf(const std::string& name, const std::string& track) {
    std::string hit; int n = 0;
    for (auto& kv : s_list) if (kv.second.name == name && (track.empty() || !_stricmp(kv.second.track.c_str(), track.c_str()))) { hit = kv.first; n++; }
    return n == 1 ? hit : "";
}
// the name of a server by its address (online.h: the event name is empty online)
static std::string NameOf(const std::string& addr) { auto it = s_list.find(addr); return it == s_list.end() ? std::string() : it->second.name; }   // (raw game text, JsonStr converts)
static void Stop() { Unhook(); for (int i = 0; i < 30 && s_busy; i++) Sleep(100); }

}  // namespace serverlist
