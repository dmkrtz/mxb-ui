// Module "Online Services" (on by default, public -; settings page "Online", modhost::onlineOn): presence heartbeat to servers.mxb-mods.com
// (POST /api/presence, docs: servers.mxb-mods.com/docs-..., section "Spieler-Anwesenheit"). On a multiplayer server only: about once a
// minute and at once when the server, the session or the rider list changes. It sends the own GUID ("FF" + SteamID64 in hex,
// from Steam - the game gives no other riders' IDs), the own rider name and number, the server (address, name, track,
// session, state) and the event's rider list (what every player sees). No positions, no chat.
// The server address is not in the plugin interface: it is the destination the game's own UDP packets go to most (sendto
// from mxbikes.exe, counted per address; the master server, DNS and private addresses do not count).
// Included by htmlui.cpp after RidePage (uses g_base, g_lastPage, Log, JsonStr, W2U, racedata, report, betterchat).
#pragma once
#include <atomic>
#include <mutex>

namespace serverlist { static std::string NameOf(const std::string& addr); }   // (serverlist.h, included after this)

namespace online {

static const wchar_t* kHost = L"servers.mxb-mods.com";

// ---------------------------------------------------------------- the server address (the game's sendto)
struct Dest { volatile uint32_t ip; volatile uint16_t port; volatile LONG n; };
static Dest s_dest[32];
static volatile LONG s_nDest = 0;
typedef int (WSAAPI* FnSendTo)(SOCKET, const char*, int, int, const sockaddr*, int);
static FnSendTo s_sendOrig = nullptr;
// one more packet to / from ip:port (the game's sendto, or - with the server list on - its recvfrom: serverlist.h)
static inline void CountDest(uint32_t ip, uint16_t port) {
    const LONG n = s_nDest < 32 ? s_nDest : 32; int i = 0;
    for (; i < n; i++) if (s_dest[i].ip == ip && s_dest[i].port == port) { InterlockedIncrement(&s_dest[i].n); return; }
    if (n < 32) { const LONG k = InterlockedIncrement(&s_nDest) - 1; if (k < 32) { s_dest[k].port = port; s_dest[k].n = 1; s_dest[k].ip = ip; } }
}
static void* s_sendTarget = nullptr;
static int WSAAPI HookSendTo(SOCKET s, const char* buf, int len, int flags, const sockaddr* to, int tolen) {
    void* ret = __builtin_return_address(0);
    uint32_t ip = 0; uint16_t port = 0;
    // (the game's own calls - or any while on a server: MXB TrackTalk patches the game's sendto import, so the game's packets
    // reach this hook from tracktalk_core.dll; the server is the busiest destination anyway)
    if (to && g_base && (((uintptr_t)ret >= g_base && (uintptr_t)ret < g_base + 0x4000000) || racedata::g_have)) {
        // the game's sockets are dual-stack (bound to "::"): IPv4 servers come as IPv4-mapped IPv6 addresses (::ffff:a.b.c.d)
        if (to->sa_family == AF_INET && tolen >= (int)sizeof(sockaddr_in)) { const sockaddr_in* a = (const sockaddr_in*)to; ip = a->sin_addr.s_addr; port = ntohs(a->sin_port); }
        else if (to->sa_family == AF_INET6 && tolen >= (int)sizeof(sockaddr_in6)) {
            const sockaddr_in6* a = (const sockaddr_in6*)to; const unsigned char* b = a->sin6_addr.s6_addr;
            bool mapped = b[10] == 0xff && b[11] == 0xff; for (int k = 0; k < 10; k++) if (b[k]) mapped = false;
            if (mapped) { memcpy(&ip, b + 12, 4); port = ntohs(a->sin6_port); }
        }
    }
    if (ip) CountDest(ip, port);
    return s_sendOrig(s, buf, len, flags, to, tolen);
}
static void Hook() {
    if (s_sendTarget) return;
    HMODULE w = GetModuleHandleW(L"ws2_32.dll"); if (!w) return;
    void* p = (void*)GetProcAddress(w, "sendto"); if (!p) return;
    if (MH_CreateHook(p, (void*)&HookSendTo, (void**)&s_sendOrig) == MH_OK && MH_EnableHook(p) == MH_OK) { s_sendTarget = p; Log("online: watching the game's UDP destinations (server address)"); }
    else Log("online: could not watch the game's UDP destinations");
}
// only disabled, never removed: MH_RemoveHook frees the trampoline while a game thread may still be inside the hook (old core stays loaded)
static void Unhook() { if (s_sendTarget) MH_DisableHook(s_sendTarget); }
static bool PublicIp(uint32_t nip, uint16_t port) {
    const uint32_t h = ntohl(nip); const unsigned a = h >> 24, b = (h >> 16) & 255;
    if (!h || a == 10 || a == 127 || a == 0 || a >= 224 || (a == 172 && b >= 16 && b < 32) || (a == 192 && b == 168) || (a == 169 && b == 254) || (a == 100 && b >= 64 && b < 128)) return false;
    return port != 53 && port != 54200;   // (DNS, the master server)
}
// every 5 s: the destination with the most packets since the last look (at least 1 per second, while in an event) = the server
static std::string s_srv;
static std::string s_listAddr;   // the address from the game's server list (serverlist.h, by server name + track) - preferred
static std::string s_joined;     // the server picked in the server browser (its name in the list - the page, retry.js): the address by that name
static bool (*s_listKnows)(const std::string&) = nullptr;   // serverlist.h: is ip:port in the game's server list
static void PickServer() {
    if (!s_listAddr.empty()) { if (s_srv != s_listAddr) { s_srv = s_listAddr; Log("online: on a server (address from the server list)"); } return; }
    static LONG prev[32] = {}; static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    {   // a new event (joined a server): start counting afresh - the server browser's pings to many servers filled the table
        static bool had = false;
        if (racedata::g_have != had) { had = racedata::g_have; if (had) { s_nDest = 0; memset(prev, 0, sizeof prev); next = now + 5000; return; } }
    }
    if (now < next) return; next = now + 5000;
    const LONG n = s_nDest < 32 ? s_nDest : 32; LONG best = 0, bestLan = 0; int bi = -1;
    for (int i = 0; i < n; i++) {
        const LONG c = s_dest[i].n, d = c - prev[i]; prev[i] = c;
        if (PublicIp(s_dest[i].ip, s_dest[i].port)) { if (d > best) { best = d; bi = i; } }
        else if (s_dest[i].port != 53 && s_dest[i].port != 54200 && d > bestLan) bestLan = d;
    }
    // a server in the player's own network (joined through "Local"): its public address only from the settings (lan_addr) -
    // the API knows servers by their public address
    if (bi < 0 && bestLan >= 5 && racedata::g_have) {
        const std::string lan = modhost::onlineLanAddr();
        if (!lan.empty()) { if (s_srv != lan) { s_srv = lan; Log("online: on a server in the own network (address from lan_addr)"); } return; }
    }
    {   // diagnosis (a few lines per session, no addresses): the busiest destination of the last 5 s
        static int lines = 0; static ULONGLONG nextDiag = 0;
        if (lines < 12 && now >= nextDiag && racedata::g_have) { nextDiag = now + 30000; lines++; Log("online: %d UDP destination(s) of the game, busiest public one %ld packet(s) in 5 s%s", (int)n, best, s_srv.empty() ? "" : " (server known)"); }
    }
    if (bi >= 0 && best >= 5 && racedata::g_have) {   // (in the pits the game sends only a few per second; in an event only)
        in_addr ia; ia.s_addr = s_dest[bi].ip; char t[64]; snprintf(t, sizeof t, "%s:%u", inet_ntoa(ia), (unsigned)s_dest[bi].port);
        if (s_srv != t) { s_srv = t; Log("online: on a server (address found%s)", s_listKnows && s_listKnows(t) ? ", in the server list" : ""); }
    } else if (!s_srv.empty() && !racedata::g_have) { s_srv.clear(); Log("online: no server any more"); }   // (kept for the whole event: loading the bikes is silent for a while)
}

// ---------------------------------------------------------------- own rider (profile: global.ini nickname, profile.ini race number)
static std::string s_nick, s_savePath; static int s_profileNum = -1;
static void SetSavePath(const char* p) { s_savePath = p ? p : ""; }
static void ReadProfile() {
    static ULONGLONG next = 0; if (GetTickCount64() < next) return; next = GetTickCount64() + 30000;
    if (s_savePath.empty()) return;
    std::string sp = s_savePath; if (sp.back() != '\\' && sp.back() != '/') sp += '\\';
    char b[256] = {};
    GetPrivateProfileStringA("profile", "nickname", "", b, sizeof b, (sp + "global.ini").c_str()); s_nick = b;
    GetPrivateProfileStringA("profile", "lastprofile", "", b, sizeof b, (sp + "global.ini").c_str());
    s_profileNum = *b ? (int)GetPrivateProfileIntA("info", "race_number", -1, (sp + "profiles\\" + b + "\\profile.ini").c_str()) : -1;
}

// The own rider moved backwards within the last `ms` (pushing / walking the bike back): quick chat on D-pad down stays closed then.
static bool OwnMovedBackwards(ULONGLONG ms) {
    ReadProfile();
    const racedata::Entry* me = nullptr;
    for (auto& kv : racedata::g_riders) if (!s_nick.empty() && !_stricmp(kv.second.name.c_str(), s_nick.c_str())) { me = &kv.second; break; }
    if (!me) for (auto& kv : racedata::g_riders) if (kv.second.num == s_profileNum) { me = &kv.second; break; }
    return me && me->backAt && GetTickCount64() - me->backAt <= ms;
}

// ---------------------------------------------------------------- HTTP (one request at a time, on its own thread)
static bool Request(const wchar_t* method, const std::wstring& path, const std::string& body, int& status, std::string& answer) {
    HINTERNET s = WinHttpOpen((L"MXB-UI/" + U2W(MXBUI_VERSION)).c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    HINTERNET c = s ? WinHttpConnect(s, kHost, INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr;
    HINTERNET r = c ? WinHttpOpenRequest(c, method, path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    bool ok = false; status = 0;
    if (r) {
        WinHttpSetTimeouts(r, 5000, 8000, 10000, 10000);
        WinHttpSetOption(r, WINHTTP_OPTION_CLIENT_CERT_CONTEXT, WINHTTP_NO_CLIENT_CERT_CONTEXT, 0);
        const wchar_t* hdr = L"Content-Type: application/json\r\n";
        if (WinHttpSendRequest(r, hdr, (DWORD)-1L, (LPVOID)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0) && WinHttpReceiveResponse(r, nullptr)) {
            DWORD code = 0, sz = sizeof code;
            WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &sz, WINHTTP_NO_HEADER_INDEX);
            status = (int)code;
            char buf[1024]; DWORD got = 0;
            while (WinHttpReadData(r, buf, sizeof buf, &got) && got && answer.size() < 4096) answer.append(buf, got);
            ok = true;
        }
    }
    if (r) WinHttpCloseHandle(r); if (c) WinHttpCloseHandle(c); if (s) WinHttpCloseHandle(s);
    return ok;
}
struct Job { std::wstring method, path; std::string body; int kind; std::wstring path2 = L""; int meNum = -1; };   // kind 0 heartbeat, 1 leave, 2 delete; path2: riders to fetch after
static std::atomic<int> s_busy{0};
static std::atomic<ULONGLONG> s_pauseUntil{0};
static std::mutex s_mx;
static std::string s_result;          // status line for the page (set by the worker, read on the game thread)
static DWORD WINAPI Worker(void* p) {
    Job* j = (Job*)p; int status = 0; std::string answer;
    const bool ok = Request(j->method.c_str(), j->path, j->body, status, answer);
    std::string res;
    if (!ok) res = "no connection to servers.mxb-mods.com";
    else if (status == 429) { s_pauseUntil = GetTickCount64() + 60000; res = "too many messages - waiting a minute"; }
    else if (status != 200) {
        std::string e; size_t a = answer.find("\"error\":\""); if (a != std::string::npos) { a += 9; size_t b = answer.find('"', a); if (b != std::string::npos && b - a < 60) e = answer.substr(a, b - a); }
        res = "the service answered " + std::to_string(status) + (e.empty() ? "" : " (" + e + ")");
        if (status >= 400 && status < 500) s_pauseUntil = GetTickCount64() + 120000;
    } else if (j->kind == 2) res = "your data was deleted";
    else if (j->kind == 1) res = "signed off";
    else if (answer.find("\"ignored\"") != std::string::npos) res = "your Steam ID is already reported by another installation - this one is not counted";
    else {
        if (!j->path2.empty()) {   // GET /api/servers/{addr}/riders: "num" + "guid" (only riders who show themselves)
            int st2 = 0; std::string a2;
            std::map<int, uint64_t> ids;
            if (Request(L"GET", j->path2, "", st2, a2) && st2 == 200) {
                for (size_t p = a2.find("\"num\":"); p != std::string::npos; p = a2.find("\"num\":", p + 6)) {
                    const int num = atoi(a2.c_str() + p + 6); const size_t end = a2.find('}', p);
                    const size_t g = a2.find("\"guid\":\"FF", p);
                    if (g != std::string::npos && g < end) { const uint64_t sid = strtoull(a2.c_str() + g + 10, nullptr, 16); if ((sid >> 32) == 0x01100001u) ids[num] = sid; }
                }
            }
            if (j->meNum >= 0 && betterchat::g_ownSid) ids[j->meNum] = betterchat::g_ownSid;   // (the own one always - known locally)
            std::lock_guard<std::mutex> g(betterchat::g_apiMx);
            if (ids != betterchat::g_apiSids) { betterchat::g_apiSids = ids; Log("online: %d Steam ID(s) of MXB-UI riders on this server", (int)ids.size()); }
        }
        res = "ok";
    }
    if (!ok || status != 200) { static int n = 0; if (++n <= 10) Log("online: %s", res.c_str()); }
    { std::lock_guard<std::mutex> g(s_mx); s_result = res; }
    delete j; s_busy = 0;
    return 0;
}
static bool Send(Job* j) {
    int z = 0; if (!s_busy.compare_exchange_strong(z, 1)) { delete j; return false; }
    HANDLE h = CreateThread(nullptr, 0, Worker, j, 0, nullptr);
    if (!h) { delete j; s_busy = 0; return false; }
    CloseHandle(h); return true;
}

// ---------------------------------------------------------------- heartbeat
static std::string GuidOf(uint64_t sid) { char t[32]; snprintf(t, sizeof t, "FF%016llX", (unsigned long long)sid); return t; }
static void JStr(std::wstring& j, const std::string& s) { JsonStr(j, s.c_str(), 100); }   // (game texts are Windows-1252)
static std::string s_lastSig, s_installId, s_sentGuid;
static int s_meNum = -1;   // the own race number of the last heartbeat (for the own avatar)
static std::string s_ridersPath;   // GET path of the riders of the server of the last heartbeat (worker)
static ULONGLONG s_lastSend = 0;
static bool s_wasOn = false, s_signedOn = false;
static std::string s_status = "Off";
static const char* StateOf(bool inList) {
    if (RidePage(g_lastPage)) return inList ? "track" : "spectate";
    return inList ? "pit" : "spectate";
}
static std::string Body(std::string& sig, std::string& guidOut) {
    betterchat::DiagOwnId(true);
    const uint64_t sid = betterchat::g_ownSid;
    // Anonymous: no Steam ID leaves the PC - the service counts the player by the random install id only
    const std::string guid = sid && modhost::onlineVisibility() ? GuidOf(sid) : std::string();
    guidOut = guid;
    const bool onServer = !s_srv.empty() && racedata::g_have && !racedata::g_riders.empty();
    // own entry: the profile nickname, else the profile's race number
    const racedata::Entry* me = nullptr;
    if (onServer) {
        for (auto& kv : racedata::g_riders) if (!s_nick.empty() && !_stricmp(kv.second.name.c_str(), s_nick.c_str())) { me = &kv.second; break; }
        if (!me) for (auto& kv : racedata::g_riders) if (kv.second.num == s_profileNum) { me = &kv.second; break; }
    }
    std::wstring j = L"{\"format\":1,\"install_id\":\"" + U2W(s_installId) + L"\",\"plugin\":\"" + U2W(MXBUI_VERSION) + L"\",\"me\":{";
    bool f = true;
    if (!guid.empty()) { j += L"\"guid\":\"" + U2W(guid) + L"\""; f = false; }
    if (me || !s_nick.empty()) { if (!f) j += L","; j += L"\"name\":"; JStr(j, me ? me->name : s_nick); f = false; }
    j += me ? L",\"num\":" + std::to_wstring(me->num) : std::wstring(L",\"num\":null");   // (spectator: null - the API needs the number for plugin:true)
    s_meNum = me ? me->num : -1;
    if (!f) j += L","; j += std::wstring(L"\"visibility\":\"") + (modhost::onlineVisibility() ? L"public" : L"anonymous") + L"\"},\"server\":";
    std::wstring w;
    if (!onServer) { j += L"null,\"riders\":[]"; w = L"menu"; }
    else {
        std::string sname = racedata::g_event; if (sname.empty()) sname = serverlist::NameOf(s_srv);   // (online the event name is empty: the name from the shared server list)
        j += L"{\"addr\":\"" + U2W(s_srv) + L"\",\"name\":"; JStr(j, sname); j += L",\"track\":"; JStr(j, racedata::g_track);
        j += L",\"session\":" + std::to_wstring(racedata::g_session) + L",\"session_state\":" + std::to_wstring(racedata::g_sessionState);
        j += std::wstring(L",\"state\":\"") + U2W(StateOf(me != nullptr)) + L"\"},\"riders\":[";
        int n = 0;
        for (auto& kv : racedata::g_riders) {
            if (n >= 64) break;
            const auto& e = kv.second;
            if (n++) j += L",";
            j += L"{\"num\":" + std::to_wstring(e.num) + L",\"name\":"; JStr(j, e.name); j += L",\"bike\":"; JStr(j, e.bike);
            j += L",\"category\":"; JStr(j, e.category); j += std::wstring(L",\"active\":") + (e.active ? L"true" : L"false");
            // live timing (RaceClassification / RaceLap; times in ms): only what the game gave
            std::wstring t;
            if (e.pos > 0) t += L",\"pos\":" + std::to_wstring(e.pos);
            if (e.pos > 0) t += L",\"laps\":" + std::to_wstring(e.laps);
            if (e.last > 0) { t += L",\"last_ms\":" + std::to_wstring(e.last); if (e.lastInvalid) t += L",\"last_invalid\":true"; }   // (a cut lap: can be faster than the best)
            if (e.best > 0) { t += L",\"best_ms\":" + std::to_wstring(e.best); if (e.bestLap >= 0) t += L",\"best_lap\":" + std::to_wstring(e.bestLap + 1); }   // (the game: lap index from 0)
            if (e.pos > 0) { if (e.gapLaps > 0) t += L",\"gap_laps\":" + std::to_wstring(e.gapLaps); else t += L",\"gap_ms\":" + std::to_wstring(e.pos == 1 ? 0 : (std::max)(0, e.gap)); }
            if (e.pos > 0) t += std::wstring(L",\"status\":\"") + (e.state == 1 ? L"dns" : e.state == 3 ? L"dnf" : e.state == 4 ? L"dq" : e.pit ? L"pit" : L"racing") + L"\"";
            j += t + L"}";
            w += std::to_wstring(e.num) + L"|" + U2W(e.name) + L"|" + (e.active ? L"1" : L"0") + L";";
        }
        j += L"]";
        w = U2W(s_srv) + L"/" + std::to_wstring(racedata::g_session) + L"/" + std::to_wstring(racedata::g_sessionState) + L"/" + U2W(StateOf(me != nullptr)) + L"/" + w;
    }
    j += L"}";
    sig = W2U(w) + "/" + std::to_string(modhost::onlineVisibility());
    return W2U(j);
}
// once per UI frame (game thread)
static void Frame() {
    const bool on = modhost::onlineOn() && !OnlineConsentPending();   // (a new installation: nothing before the welcome dialog's choice)
    if (modhost::onlineTakeDelete()) {
        betterchat::DiagOwnId(true);
        const std::string guid = !s_sentGuid.empty() ? s_sentGuid : (betterchat::g_ownSid ? GuidOf(betterchat::g_ownSid) : "");
        if (!guid.empty()) Send(new Job{L"DELETE", L"/api/players/" + U2W(guid), "{\"install_id\":\"" + modhost::onlineInstallId() + "\"}", 2});
        s_signedOn = false;
    }
    if (on != s_wasOn) {
        s_wasOn = on;
        // (the sendto watch always: the received packets alone - server list module - found nothing on some joins, issue #10)
        if (on) { Hook(); s_installId = modhost::onlineInstallId(); s_lastSig.clear(); s_lastSend = 0; s_status = "starting ..."; }
        else if (s_signedOn) { Send(new Job{L"POST", L"/api/presence/leave", "{\"install_id\":\"" + s_installId + "\"}", 1}); s_signedOn = false; }
    }
    std::string res; { std::lock_guard<std::mutex> g(s_mx); res = s_result; }
    if (!on) { modhost::onlineStatus(res.empty() || res == "ok" ? "Off" : "Off - " + res); return; }
    PickServer(); ReadProfile();
    { static int sentMe = -2; if (s_meNum != sentMe) { sentMe = s_meNum; wchar_t t[64]; swprintf(t, 64, L"{\"type\":\"players\",\"me\":%d}", s_meNum); PostJs(t); } }   // (the TAB view marks you)
    const ULONGLONG now = GetTickCount64();
    if (now < s_pauseUntil || s_busy) return;
    // only while the player is on a multiplayer server: in the menus nothing is sent (and the service is told, once, that the player left)
    if (s_srv.empty() || !racedata::g_have) {
        if (s_signedOn) { Send(new Job{L"POST", L"/api/presence/leave", "{\"install_id\":\"" + s_installId + "\"}", 1}); s_signedOn = false; s_lastSig.clear(); }
        { std::lock_guard<std::mutex> g(betterchat::g_apiMx); betterchat::g_apiSids.clear(); }
        modhost::onlineStatus(std::string("On - waiting for a multiplayer server") + (res.empty() || res == "ok" ? "" : " - " + res));
        return;
    }
    // (the service takes 4 per minute: one every 15 s - except right after the server became known: then at once, if fewer than 4
    // went out in the last minute - so the server list shows the player seconds after joining, not up to 15 s later)
    static ULONGLONG sends[4] = {}; static std::string srvWas;
    const bool srvNew = !s_srv.empty() && racedata::g_have && s_srv != srvWas;
    int lastMinute = 0; for (ULONGLONG t : sends) if (t && now - t < 60000) lastMinute++;
    if (now - s_lastSend < 15000 && !(srvNew && lastMinute < 4 && now - s_lastSend >= 2000)) return;
    static ULONGLONG nextBuild = 0; if (now < nextBuild) return; nextBuild = now + 1000;   // (the body once a second at most)
    std::string sig, guid; std::string body = Body(sig, guid);
    const bool srvNow = !s_srv.empty() && racedata::g_have;
    static ULONGLONG timingSent = 0;   // a new lap / classification: with the next send (15 s apart - 4 per minute)
    const bool timingNew = srvNow && racedata::g_timingAt > timingSent;
    if (sig == s_lastSig && !timingNew && now - s_lastSend < (srvNow ? 60000ull : 300000ull)) {
        const bool srv = !s_srv.empty() && racedata::g_have;
        modhost::onlineStatus(std::string("On - ") + (srv ? "on a server" : "in the menus") + (res.empty() || res == "ok" ? "" : " - " + res));
        return;
    }
    Job* hb = new Job{L"POST", L"/api/presence", body, 0};
    if (!s_srv.empty() && racedata::g_have) { hb->path2 = L"/api/servers/" + U2W(s_srv) + L"/riders"; hb->meNum = s_meNum; }
    else { std::lock_guard<std::mutex> g(betterchat::g_apiMx); betterchat::g_apiSids.clear(); }
    if (Send(hb)) {
        s_lastSig = sig; s_lastSend = now; s_signedOn = true; s_sentGuid = guid; timingSent = racedata::g_timingAt;
        { int o = 0; for (int i = 1; i < 4; i++) if (sends[i] < sends[o]) o = i; sends[o] = now; }   // (the oldest of the last four)
        if (srvNow) srvWas = s_srv;
    }
}
// the core stops (game exit, reload): sign off (waits up to 2 s), sendto watch off
static void Stop() {
    if (s_signedOn && !s_installId.empty()) {
        for (int i = 0; i < 20 && s_busy; i++) Sleep(100);
        if (Send(new Job{L"POST", L"/api/presence/leave", "{\"install_id\":\"" + s_installId + "\"}", 1})) for (int i = 0; i < 20 && s_busy; i++) Sleep(100);
        s_signedOn = false;
    }
    Unhook();
}

}  // namespace online
