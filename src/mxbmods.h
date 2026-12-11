// Module "MXB-Mods" (no mod manager yet): the main menu
// shows the community's mods from https://mxb-mods.com (Trending 7 days / Popular / Newest, 5 each) - web/mxbmods.js draws it in
// the showcase themes (original-mxbui, dark-mxbui). A click opens the mod's page in the Steam overlay (stays in the game), without
// Steam in the default browser.
//   - The site's read-only developer API (GET https://mxb-mods.com/wp-json/dmkrtz-api/v1/...) with MXB-UI's own key: a
//     public, read-only key for all players (not a secret - it only tells the site which app asks, like the User-Agent
//     "MXB-UI/<version>"; the site counts requests per key and client).
//   - Only these requests: the three feeds + /categories; cached 5 min per feed (stale answers are kept when the site does not
//     answer), Retry-After on 429; one request at a time, in a worker thread; at most once a minute per feed from the page.
//   - Page protocol: page -> "mxbmods\t<feed>" / "mxbmods\topen\t<url>"; plugin -> {"type":"mxbmods","on":bool,"key":bool} and
//     {"type":"mxbmods","feed":"...","status":n,"data":<the site's JSON>}.
// Included by htmlui.cpp after betterchat.h (uses PostJs, Log, U2W, betterchat::OpenWeb, modhost::modsOn).
#pragma once
#include <map>
#include <mutex>
#include <atomic>
#include <shellapi.h>
#include "detached.h"
namespace mxbmods {

static const char kModsKey[] = "dmk_7dbc4f58786df2f48a53fde0190fe5f3902c3b85";   // "MXB-UI (in-game, public)" on mxb-mods.com
static std::string Key() { return kModsKey; }
static bool HaveKey() { return true; }

struct Entry { std::string body; int status = 0; ULONGLONG at = 0, asked = 0; };
static std::mutex s_mx;
static std::map<std::string, Entry> s_cache;          // feed -> last answer
static std::vector<std::string> s_out;                // answers for the page (posted on the game thread)
static std::atomic<int> s_busy{0};
static ULONGLONG s_pauseUntil = 0;                    // 429: Retry-After
static std::vector<std::string> s_pending;            // feeds asked while another request ran (started one after the other)

static const char* PathOf(const std::string& feed) {
    if (feed == "trending") return "/wp-json/dmkrtz-api/v1/popular?range=7d&limit=5";
    if (feed == "popular") return "/wp-json/dmkrtz-api/v1/popular?range=all&limit=5";
    if (feed == "newest") return "/wp-json/dmkrtz-api/v1/mods?orderby=date&order=desc&per_page=5";
    if (feed == "categories") return "/wp-json/dmkrtz-api/v1/categories";
    return nullptr;
}
static std::string Message(const std::string& feed, const Entry& e) {
    const bool json = !e.body.empty() && (e.body[0] == '{' || e.body[0] == '[');
    return "{\"type\":\"mxbmods\",\"feed\":\"" + feed + "\",\"status\":" + std::to_string(e.status) + ",\"data\":" + (json ? e.body : std::string("null")) + "}";
}
struct Job { std::string feed; };
static DWORD WINAPI Worker(void* p) {
    Job* j = (Job*)p; int status = 0; std::string body; DWORD retry = 0;
    const std::wstring path = U2W(PathOf(j->feed));
    const std::wstring ua = L"MXB-UI/" + U2W(MXBUI_VERSION);
    HINTERNET s = WinHttpOpen(ua.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    HINTERNET c = s ? WinHttpConnect(s, L"mxb-mods.com", INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr;
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    if (r) {
        WinHttpSetTimeouts(r, 3000, 3000, 5000, 5000);
        std::wstring hdr = L"Accept: application/json\r\nX-API-Key: " + U2W(Key()) + L"\r\n";
        if (WinHttpSendRequest(r, hdr.c_str(), (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr)) {
            DWORD code = 0, sz = sizeof code;
            WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &sz, WINHTTP_NO_HEADER_INDEX);
            status = (int)code;
            if (status == 429) { DWORD ra = 0; sz = sizeof ra; if (WinHttpQueryHeaders(r, WINHTTP_QUERY_RETRY_AFTER | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &ra, &sz, WINHTTP_NO_HEADER_INDEX)) retry = ra; }
            char buf[8192]; DWORD got = 0;
            while (WinHttpReadData(r, buf, sizeof buf, &got) && got && body.size() < 512 * 1024) body.append(buf, got);
        }
        hdr.assign(hdr.size(), L'\0');   // (the key does not stay in memory longer than needed)
    }
    if (r) WinHttpCloseHandle(r); if (c) WinHttpCloseHandle(c); if (s) WinHttpCloseHandle(s);
    {
        std::lock_guard<std::mutex> g(s_mx);
        Entry& e = s_cache[j->feed];
        if (status == 200) { e.body = body; e.status = 200; e.at = GetTickCount64(); }
        else if (e.status != 200) { e.body = (body.size() < 2048 ? body : ""); e.status = status; }   // (an old good answer stays)
        if (status == 429) s_pauseUntil = GetTickCount64() + (retry ? retry : 60) * 1000ULL;
        s_out.push_back(Message(j->feed, e));
    }
    static int lines = 0; if (lines < 8) { lines++; Log("mxb-mods: %s -> %d (%u bytes)", j->feed.c_str(), status, (unsigned)body.size()); }
    delete j; s_busy = 0; return 0;
}
// page -> "mxbmods\t<feed>": the cached answer at once, a new one when it is older than 5 min
static void Request(const std::string& feed) {
    if (!PathOf(feed)) return;
    if (!modhost::modsOn() || !HaveKey()) { std::lock_guard<std::mutex> g(s_mx); s_out.push_back(std::string("{\"type\":\"mxbmods\",\"on\":") + (modhost::modsOn() ? "true" : "false") + ",\"key\":" + (HaveKey() ? "true" : "false") + "}"); return; }
    const ULONGLONG now = GetTickCount64();
    bool ask = false;
    {
        std::lock_guard<std::mutex> g(s_mx);
        Entry& e = s_cache[feed];
        if (e.status) s_out.push_back(Message(feed, e));
        ask = (!e.at || now - e.at > 300000) && (!e.asked || now - e.asked > 60000) && now >= s_pauseUntil;
        if (ask) e.asked = now;
    }
    if (!ask) return;
    int z = 0;
    if (!s_busy.compare_exchange_strong(z, 1)) {   // (one at a time: this one waits for the running request - Frame starts it)
        std::lock_guard<std::mutex> g(s_mx); if (std::find(s_pending.begin(), s_pending.end(), feed) == s_pending.end()) s_pending.push_back(feed); return;
    }
    HANDLE h = CreateThread(nullptr, 0, Worker, new Job{feed}, 0, nullptr);
    if (h) CloseHandle(h); else s_busy = 0;
}
// page -> "mxbmods\topen\t<url>": only pages of https://mxb-mods.com/ - in the Steam overlay, else in the default browser
static void Open(const std::string& url) {
    if (url.rfind("https://mxb-mods.com/", 0) != 0 || url.size() > 512) return;
    for (unsigned char ch : url) if (ch <= 0x20 || ch == '"' || ch == '<' || ch == '>' || ch == '\\' || ch >= 0x7f) return;
    if (betterchat::OpenWeb(url)) { Log("mxb-mods: page opened in the Steam overlay"); return; }
    detached::Open(U2W(url));   // (outside the game: Steam must not count the browser as MX Bikes)
    Log("mxb-mods: page opened in the default browser");
}
static void FromPage(const std::string& s) {   // s = everything after "mxbmods\t"
    if (s.rfind("open\t", 0) == 0) Open(s.substr(5)); else Request(s);
}
// game thread, once per frame: answers to the page; the module switch
static void Frame(bool pageReady) {
    static int onWas = -1;
    const int on = (modhost::modsOn() ? 1 : 0) | (modhost::modsStyle() ? 2 : 0);   // (on + the look)
    if (pageReady && on != onWas) { onWas = on; PostJs(U2W(std::string("{\"type\":\"mxbmods\",\"on\":") + ((on & 1) ? "true" : "false") + ",\"key\":" + (HaveKey() ? "true" : "false") +
                                                         ",\"style\":\"" + ((on & 2) ? "window" : "menu") + "\"}").c_str()); }
    if (!pageReady) { onWas = -1; return; }
    std::vector<std::string> out; std::string next;
    { std::lock_guard<std::mutex> g(s_mx); out.swap(s_out); if (!s_busy && !s_pending.empty()) { next = s_pending.front(); s_pending.erase(s_pending.begin()); } }
    if (!next.empty()) { int z = 0; if (s_busy.compare_exchange_strong(z, 1)) { HANDLE h = CreateThread(nullptr, 0, Worker, new Job{next}, 0, nullptr); if (h) CloseHandle(h); else s_busy = 0; } }
    for (auto& m : out) PostJs(U2W(m).c_str());
}

}   // namespace mxbmods
