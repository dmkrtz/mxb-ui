// MXB-UI loader: plugins\mxb_htmlui.dlo - what the game loads. Small and stable on purpose:
//  * picks the core: the installed one (plugins\mxb_htmlui_data\mxbui_core.dll, formerly mxb-ui_data) or a newer, signed update
//    (%LOCALAPPDATA%\MXBikesHtmlUI\versions\<x.y.z>\, see updsig.h), and loads a private copy of it
//  * replaces the core while the game runs (update or development reload) at a safe point: the start of a UI frame.
//    The old core undoes everything (hooks, window, WebView) but stays loaded - late WebView2 callbacks or a window
//    procedure chained by someone else can then never jump into freed code. Costs about 1 MB per reload.
//  * holds the registry of other plugins' settings (mxbui_plugin_api.h), so their handles survive a reload.
#include <windows.h>
#include <cmath>
#include <shlobj.h>
#include <psapi.h>
#include <string>
#include <vector>
#include <deque>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include "version.h"
#include "host.h"
#include "updsig.h"

static HMODULE g_self = nullptr;
static std::wstring g_pluginDir, g_installDir, g_dataDir, g_coreDir;
static std::string g_savePath;
static MXBUI_Host g_host;
static MXBUI_CoreStopFn g_coreStop = nullptr;
// loader 4: the race data of the game (player list / track map of the core). What a newly loaded core must know at once (hot reload,
// update) is kept here and handed on again: the event, the session, the centerline and the riders of the event.
static MXBUI_CoreGameFn g_coreGame = nullptr;
static std::vector<char> g_rdEvent, g_rdSession, g_rdLine, g_rdLineExtra; static int g_rdLineN = 0, g_rdLineSize = 0;
static std::vector<std::vector<char>> g_rdEntries;
static void GameToCore(int id, const void* a, int an, const void* b, int bn, int c) { if (g_coreGame) g_coreGame(id, a, an, b, bn, c); }
static void ReplayRaceData() {
    if (!g_coreGame) return;
    if (!g_rdEvent.empty()) GameToCore(MXBUI_GAME_EVENT, g_rdEvent.data(), (int)g_rdEvent.size(), nullptr, 0, 0);
    if (g_rdLineN) GameToCore(MXBUI_GAME_CENTERLINE, g_rdLineExtra.empty() ? nullptr : g_rdLineExtra.data(), (int)g_rdLineExtra.size(), g_rdLine.data(), g_rdLineSize, g_rdLineN);
    for (auto& e : g_rdEntries) GameToCore(MXBUI_GAME_ADDENTRY, e.data(), (int)e.size(), nullptr, 0, 0);
    if (!g_rdSession.empty()) GameToCore(MXBUI_GAME_SESSION, g_rdSession.data(), (int)g_rdSession.size(), nullptr, 0, 0);
}
static bool g_reloadReq = false; static std::wstring g_reloadDir;
static int g_loads = 0;

// ---- log: into the core's log while one runs, otherwise kept until one does
static void (*g_logger)(const char*) = nullptr;
static std::vector<std::string> g_pending;
static void LogL(const char* fmt, ...) {
    char b[1024]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    std::string s = std::string("loader: ") + b;
    if (g_logger) g_logger(s.c_str()); else if (g_pending.size() < 200) g_pending.push_back(s);
}
static void SetLogger(void (*log)(const char*)) {
    g_logger = log;
    if (log) { for (auto& s : g_pending) log(s.c_str()); g_pending.clear(); }
}
static std::string W2U(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0'); if (n > 1) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &s[0], n, nullptr, nullptr);
    return s;
}
static std::wstring U2W(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, L'\0'); if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    return w;
}
static bool Exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

// ---------------------------------------------------------------------------
// Settings of other plugins (mxbui_plugin_api.h). The page "Plugins" shows them; the core passes the page's events in
// and fetches the messages for the page every frame (ExtFlush).
// ---------------------------------------------------------------------------
struct ExtBarBtn { std::string id, tip, icon; bool on = false; };   // API 5: a button of the main menu's top bar
static bool g_barDirty = false;
static bool g_slotDirty = false;   // API 6: the slot blocks changed
static int g_focusH = 0; static float g_focusPt[5]; // API 5: the plugin that asked for the depth of field (handle, 0 = none) and its point (ExtLock)
struct ExtPlugin { int h; std::string id, name, version, author, json; bool dirty; std::deque<std::string> events; MXBUI_EventFn fn; void* user; HMODULE mod; std::string win; bool winReq = false; bool winPending = false; std::string langReq; bool openReq = false, closeReq = false; std::string openPage; std::vector<ExtBarBtn> bar; std::vector<std::pair<std::string, std::string>> slots; };   // slots: API 6, (slot, json)
static CRITICAL_SECTION g_extCs; static bool g_extCsInit = false;
static std::vector<ExtPlugin> g_ext; static int g_extNext = 1, g_extShown = 0; static bool g_extListDirty = false;
static volatile LONG g_uiHidden = 0;   // API 3: the interface switch (Ctrl+Shift+I / a plugin) - lives here so it survives a core reload
struct UiListener { MXBUI_UiFn fn; void* user; };
static std::vector<UiListener> g_uiListeners;                        // (ExtLock) plugins that listen without registering (AddUiListener)
static std::deque<std::pair<int, std::string>> g_uiChanges;          // (ExtLock) changes not yet reported to the listeners: hidden, by
// API 4: the plugin window, the input capture and the settings key. The core reports them (host.h WindowState / InputCapture / SettingsKey), the
// plugins' calls answer from here - so the answers survive a core reload. The window's plugin and page come from the page's own events
// (preview on / off, page) - the page sends them for the floating window only, never for Settings > Plugins.
static volatile LONG g_inCap = 0;     // MXBUI_CAPTURE_* | MXBUI_HOSTCAP_CAN_OPEN, from the core (every frame)
static volatile LONG g_setVk = VK_F8; // the key of the plugin window (0 = none): the default until the core says
static bool g_winOpen = false, g_winSide = false; static int g_winH = 0; static std::string g_winPage;   // (ExtLock) the window now
struct WinSent { bool open = false, side = false; int h = 0; std::string page; } g_winSent;               // (ExtLock) what the plugins were told last
struct ExtLock { ExtLock() { EnterCriticalSection(&g_extCs); } ~ExtLock() { LeaveCriticalSection(&g_extCs); } };
static ExtPlugin* ExtFind(int h) { for (auto& e : g_ext) if (e.h == h) return &e; return nullptr; }
static std::string ExtText(const char* s, size_t maxLen) {   // printable UTF-8, length limited
    std::string r; if (!s) return r;
    for (size_t i = 0; s[i] && r.size() < maxLen; i++) if ((unsigned char)s[i] >= 0x20) r += s[i];
    return r;
}
static void JsonStr(std::string& out, const std::string& s) {   // UTF-8 stays UTF-8, quotes/backslashes/controls escaped
    out += '"';
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { out += '\\'; out += (char)c; }
        else if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); out += b; }
        else out += (char)c;
    }
    out += '"';
}
static int ExtRegister(const char* id, const char* name, const char* version, const char* author) {
    if (!g_extCsInit || !id) return 0;
    HMODULE caller = nullptr;   // the plugin that registers: the version badge lists it once, with these details
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)__builtin_return_address(0), &caller);
    size_t n = strlen(id); if (n < 1 || n > 32) return 0;
    for (size_t i = 0; i < n; i++) { char c = id[i]; if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return 0; }
    ExtLock l;
    for (auto& e : g_ext) if (e.id == id) { e.name = ExtText(name, 64); e.version = ExtText(version, 32); e.author = ExtText(author, 64); e.mod = caller; g_extListDirty = true; return e.h; }
    ExtPlugin e; e.h = g_extNext++; e.id = id; e.name = ExtText(name && *name ? name : id, 64); e.version = ExtText(version, 32); e.author = ExtText(author, 64); e.dirty = false; e.fn = nullptr; e.user = nullptr; e.mod = caller;
    g_ext.push_back(e); g_extListDirty = true;
    LogL("plugin settings: \"%s\" registered (%s %s)", id, e.name.c_str(), e.version.c_str());
    return e.h;
}
static void ExtPublish(int h, const char* json) {
    if (!g_extCsInit || !json) return;
    size_t n = strnlen(json, 2u << 20); if (n >= (2u << 20)) { LogL("plugin settings: description too large, ignored"); return; }
    ExtLock l; ExtPlugin* e = ExtFind(h); if (!e) return;
    if (e->json.size() == n && memcmp(e->json.data(), json, n) == 0) return;   // unchanged
    e->json.assign(json, n); e->dirty = true;
}
static int ExtPoll(int h, char* buf, int size) {
    if (!g_extCsInit) return 0;
    ExtLock l; ExtPlugin* e = ExtFind(h); if (!e || e->events.empty()) return 0;
    const std::string& ev = e->events.front();
    if (!buf || size < (int)ev.size() + 1) return -((int)ev.size() + 1);
    memcpy(buf, ev.c_str(), ev.size() + 1); int r = (int)ev.size(); e->events.pop_front(); return r;
}
static int ExtIsShown(int h) { return g_extShown == h && h > 0 ? 1 : 0; }
static void ExtUnregister(int h) {
    if (!g_extCsInit) return;
    ExtLock l;
    for (size_t i = 0; i < g_ext.size(); i++) if (g_ext[i].h == h) { LogL("plugin settings: \"%s\" unregistered", g_ext[i].id.c_str()); g_ext.erase(g_ext.begin() + i); g_extListDirty = true; g_barDirty = true; g_slotDirty = true; if (g_focusH == h) g_focusH = 0; break; }
}
// The module that holds a callback stays loaded until the game exits (one extra reference): a plugin the game unloads
// after registering (e.g. Startup returned -1) can then not make us call into freed memory.
static void ExtPin(const void* addr) {
    HMODULE m = nullptr;
    if (addr && GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)addr, &m) && m == g_self) FreeLibrary(m);   // never pin ourselves
}
static void ExtSetCallback(int h, MXBUI_EventFn fn, void* user) {
    if (!g_extCsInit) return;
    ExtLock l; ExtPlugin* e = ExtFind(h); if (!e) return;
    if (fn && fn != e->fn) ExtPin((const void*)fn);
    e->fn = fn; e->user = user;
}
// API 2: the plugin asks for MXB-UI's plugin window on one of its pages (the page opens it in the main menu when nothing is in front)
static int ExtShowWindow(int h, const char* page) {
    if (!g_extCsInit) return 0;
    std::string pg = page ? page : "";
    if (pg.size() > 64) return 0;
    for (char c : pg) if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return 0;
    ExtLock l; ExtPlugin* e = ExtFind(h); if (!e) return 0;
    e->win = pg; e->winReq = true; e->winPending = true;   // (kept until the window is open - a page reload meanwhile re-sends it)
    LogL("plugin settings: \"%s\" asks for the plugin window (page \"%s\")", e->id.c_str(), pg.c_str());
    return 1;
}
// API 4: OpenWindow / CloseWindow: the request goes to the page (plugopen / plugclose, in ExtFlush), which opens the window like the player's
// key does; the core answers with its own state (WindowState). Refused while the core says the window cannot open (HTML layer off, page not ready).
static bool ExtPageId(const char* page, std::string& out) {   // the page id: [A-Za-z0-9_-], up to 64 characters ("" = the first page)
    out = page ? page : "";
    if (out.size() > 64) return false;
    for (char c : out) if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
    return true;
}
static int ExtOpenWindow(int h, const char* page) {
    if (!g_extCsInit) return 0;
    std::string pg; if (!ExtPageId(page, pg)) return 0;
    ExtLock l; ExtPlugin* e = ExtFind(h); if (!e) return 0;
    if (!(g_inCap & MXBUI_HOSTCAP_CAN_OPEN)) return 0;
    e->openPage = pg; e->openReq = true; e->closeReq = false;
    LogL("plugin window: \"%s\" opens it (page \"%s\")", e->id.c_str(), pg.c_str());
    return 1;
}
static int ExtCloseWindow(int h) {
    if (!g_extCsInit) return 0;
    ExtLock l; ExtPlugin* e = ExtFind(h); if (!e) return 0;
    if (!g_winOpen || g_winH != h) return 0;   // only the window that shows this plugin
    e->closeReq = true; e->openReq = false;
    return 1;
}
static int ExtGetWindowState(int h, MXBUI_WindowState* out) {
    if (!out || out->size < (int)offsetof(MXBUI_WindowState, plugin) || out->size > 4096) return 0;
    MXBUI_WindowState s; memset(&s, 0, sizeof s); s.size = (int)sizeof s;
    if (g_extCsInit) {
        ExtLock l;
        s.open = g_winOpen ? 1 : 0; s.side = g_winOpen && g_winSide ? 1 : 0;
        if (g_winOpen) {
            s.shown = g_winH; s.mine = h > 0 && g_winH == h ? 1 : 0;
            if (ExtPlugin* e = ExtFind(g_winH)) { snprintf(s.plugin, sizeof s.plugin, "%s", e->id.c_str()); snprintf(s.page, sizeof s.page, "%s", g_winPage.c_str()); }
        }
    }
    const int n = out->size < (int)sizeof s ? out->size : (int)sizeof s;   // (a header older than ours: only what fits)
    const int sz = out->size; memcpy(out, &s, n); out->size = sz;
    return 1;
}
static int ExtGetInputCapture(void) { return (int)(g_inCap & (MXBUI_CAPTURE_KEYS | MXBUI_CAPTURE_PAD)); }
static int ExtGetSettingsKey(char* name, int size) {
    const int vk = (int)g_setVk;
    if (name && size > 0) {
        char b[16] = "";
        if (vk >= VK_F1 && vk <= VK_F24) snprintf(b, sizeof b, "F%d", vk - VK_F1 + 1);
        else if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) { b[0] = (char)vk; b[1] = 0; }
        snprintf(name, (size_t)size, "%s", b);
    }
    return vk;
}
// API 5: SetMenuButton - the buttons go to the page ({"type":"barbtns"}), which draws them in the main menu's top bar; a press comes back as a plugin event
static int ExtSetMenuButton(int h, const char* id, const char* tooltip, const char* iconPath, int on) {
    if (!g_extCsInit || !id) return 0;
    std::string bid = id; if (bid.empty() || bid.size() > 32) return 0;
    for (char c : bid) if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return 0;
    ExtLock l; ExtPlugin* e = ExtFind(h); if (!e) return 0;
    for (size_t i = 0; i < e->bar.size(); i++) if (e->bar[i].id == bid) {
        if (!tooltip) { e->bar.erase(e->bar.begin() + i); g_barDirty = true; return 1; }
        break;
    }
    if (!tooltip) return 1;   // nothing to remove
    std::string icon = iconPath ? iconPath : "";
    if (icon.size() > 1024) return 0;
    for (char c : icon) if (!((c >= '0' && c <= '9') || c == ' ' || c == ',' || c == '.' || c == '-' || c == '+' || (c >= 'A' && c <= 'Z' && strchr("MLHVCSQTAZ", c)) || (c >= 'a' && c <= 'z' && strchr("mlhvcsqtaz", c)))) return 0;
    ExtBarBtn b; b.id = bid; b.tip = ExtText(tooltip, 96); b.icon = icon; b.on = on != 0;
    for (auto& x : e->bar) if (x.id == bid) { if (x.tip != b.tip || x.icon != b.icon || x.on != b.on) { x = b; g_barDirty = true; } return 1; }
    if (e->bar.size() >= 4) return 0;
    e->bar.push_back(b); g_barDirty = true;
    return 1;
}
// API 6: SetSlot - a block of the plugin's settings inside a page of the game; goes to the page ({"type":"slots"}), events come back with "slot"
static int ExtSetSlot(int h, const char* slot, const char* json) {
    if (!g_extCsInit || !slot) return 0;
    std::string sl = slot;
    if (sl != "bikes") return 0;   // (the slots MXB-UI knows)
    std::string js = json ? json : "";
    if (js.size() > 65536) return 0;
    if (!js.empty()) {
        size_t a = 0; while (a < js.size() && (unsigned char)js[a] <= 0x20) a++;
        if (a >= js.size() || js[a] != '{') return 0;
    }
    ExtLock l; ExtPlugin* e = ExtFind(h); if (!e) return 0;
    for (size_t i = 0; i < e->slots.size(); i++) if (e->slots[i].first == sl) {
        if (js.empty()) { e->slots.erase(e->slots.begin() + i); g_slotDirty = true; }
        else if (e->slots[i].second != js) { e->slots[i].second = js; g_slotDirty = true; }
        return 1;
    }
    if (js.empty()) return 1;
    if (e->slots.size() >= 8) return 0;
    e->slots.push_back({ sl, js }); g_slotDirty = true;
    return 1;
}
// the window's plugin and page from the page's events (called with the lock held, h = the plugin the event is for)
static std::string EvPage(const std::string& ev) {
    size_t a = ev.find("\"page\":\""); if (a == std::string::npos) return "";
    a += 8; std::string r;
    for (size_t i = a; i < ev.size() && ev[i] != '"' && ev[i] != '\\' && r.size() < 64; i++) r += ev[i];
    return r;
}
static void WinTrack(int h, const std::string& ev) {
    if (ev.rfind("{\"type\":\"preview\",\"on\":true", 0) == 0) { g_winH = h; g_winPage = EvPage(ev); }
    else if (ev.rfind("{\"type\":\"preview\",\"on\":false", 0) == 0) { if (g_winH == h) { g_winH = 0; g_winPage.clear(); } }
    else if (ev.rfind("{\"type\":\"page\"", 0) == 0) { if (g_winOpen && g_winH == h) g_winPage = EvPage(ev); }
}
// the core: the window opened / closed (side = docked in the menus)
static void HostWindowState(int open, int side) {
    if (!g_extCsInit) return;
    ExtLock l; g_winOpen = open != 0; g_winSide = side != 0;
    if (!g_winOpen) { g_winH = 0; g_winPage.clear(); }
}
static void HostInputCapture(int flags) { InterlockedExchange(&g_inCap, flags); }
static void HostSettingsKey(int vk) { InterlockedExchange(&g_setVk, vk); }
// the core stops (reload, game exit): what it reported is no longer true
static void CoreGone() {
    InterlockedExchange(&g_inCap, 0);
    if (g_extCsInit) { ExtLock l; g_winOpen = false; g_winH = 0; g_winPage.clear(); for (auto& e : g_ext) { e.openReq = false; e.closeReq = false; } }
}
// before the plugins get their events: tell them when the window's state changed (one event for all the changes of a frame)
static void WinNotify() {   // (ExtLock held)
    const std::string pl = g_winOpen && g_winH ? [&] { ExtPlugin* e = ExtFind(g_winH); return e ? e->id : std::string(); }() : std::string();
    const std::string pg = pl.empty() ? std::string() : g_winPage;
    const int hh = pl.empty() ? 0 : g_winH;
    // opened, but the page has not yet said whose page it shows (its "preview on" follows within a few frames): wait for it, so the plugins get one
    // complete event - after 400 ms without an answer (MXB-UI's own pages) the event goes out with "plugin":""
    static ULONGLONG waitSince = 0;
    if (g_winOpen && pl.empty() && !(g_winSent.open && g_winSent.h == 0)) {
        if (!waitSince) waitSince = GetTickCount64();
        if (GetTickCount64() - waitSince < 400) return;
    } else waitSince = 0;
    if (g_winSent.open == g_winOpen && g_winSent.side == (g_winOpen && g_winSide) && g_winSent.h == hh && g_winSent.page == pg) return;
    g_winSent.open = g_winOpen; g_winSent.side = g_winOpen && g_winSide; g_winSent.h = hh; g_winSent.page = pg;
    std::string ev = std::string("{\"type\":\"window\",\"on\":") + (g_winOpen ? "true" : "false") + ",\"side\":" + (g_winSent.side ? "true" : "false") + ",\"plugin\":"; JsonStr(ev, pl);
    ev += ",\"page\":"; JsonStr(ev, pg); ev += "}";
    for (auto& e : g_ext) if (e.events.size() < 256) e.events.push_back(ev);
    LogL("plugin window %s%s%s%s", g_winOpen ? (g_winSent.side ? "open (docked)" : "open") : "closed", pl.empty() ? "" : ": ", pl.c_str(), pg.empty() ? "" : (" / " + pg).c_str());
}
// API 3: the interface switch. One state (g_uiHidden); a change is queued as an event for EVERY registered plugin (callback or Poll).
// by: "key" (the player's key, from the core) or the id of the plugin that asked ("" = no handle).
static int UiSet(int hidden, const std::string& by) {
    if (!g_extCsInit) return hidden ? 1 : 0;
    hidden = hidden ? 1 : 0;
    ExtLock l;
    if ((g_uiHidden ? 1 : 0) == hidden) return hidden;   // already so: no event
    InterlockedExchange(&g_uiHidden, hidden);
    std::string ev = std::string("{\"type\":\"ui\",\"hidden\":") + (hidden ? "true" : "false") + ",\"by\":"; JsonStr(ev, by); ev += "}";
    for (auto& e : g_ext) if (e.events.size() < 256) e.events.push_back(ev);
    if (!g_uiListeners.empty() && g_uiChanges.size() < 64) g_uiChanges.push_back({ hidden, by });
    LogL("interface %s (by %s)", hidden ? "hidden" : "shown", by.empty() ? "-" : by.c_str());
    return hidden;
}
static int ExtSetSceneFocus(int h, int on, float x, float y, float z, float radius, float height) {
    if (!g_extCsInit) return 0;
    ExtLock l; if (!ExtFind(h)) return 0;
    if (!on) { if (g_focusH == h) g_focusH = 0; return 1; }
    if (!(std::isfinite(x) && std::isfinite(y) && std::isfinite(z)) || fabsf(x) > 1e5f || fabsf(y) > 1e5f || fabsf(z) > 1e5f) return 0;
    g_focusH = h; g_focusPt[0] = x; g_focusPt[1] = y; g_focusPt[2] = z; g_focusPt[3] = std::isfinite(radius) && radius > 0 && radius < 100 ? radius : 0;
    g_focusPt[4] = std::isfinite(height) && height > 0 && height < 100 ? height : g_focusPt[3];
    return 1;
}
static int HostSceneFocus(float* xyz) {
    if (!g_extCsInit || !xyz) return 0;
    ExtLock l; if (!g_focusH) return 0;
    xyz[0] = g_focusPt[0]; xyz[1] = g_focusPt[1]; xyz[2] = g_focusPt[2]; xyz[3] = g_focusPt[3]; xyz[4] = g_focusPt[4]; return 1;
}
static std::string UiCaller(int h) {
    if (h <= 0 || !g_extCsInit) return "";
    ExtLock l; ExtPlugin* e = ExtFind(h); return e ? e->id : std::string();
}
static int ExtGetUiHidden(void) { return g_uiHidden ? 1 : 0; }
static int ExtAddUiListener(MXBUI_UiFn fn, void* user) {
    if (!g_extCsInit || !fn) return 0;
    ExtLock l;
    for (auto& u : g_uiListeners) if (u.fn == fn && u.user == user) return 1;
    if (g_uiListeners.size() >= 16) return 0;
    ExtPin((const void*)fn);   // (the module stays loaded, like with SetCallback)
    g_uiListeners.push_back({ fn, user });
    return 1;
}
static void ExtRemoveUiListener(MXBUI_UiFn fn, void* user) {
    if (!g_extCsInit) return;
    ExtLock l;
    for (size_t i = 0; i < g_uiListeners.size(); i++) if (g_uiListeners[i].fn == fn && g_uiListeners[i].user == user) { g_uiListeners.erase(g_uiListeners.begin() + i); break; }
    if (g_uiListeners.empty()) g_uiChanges.clear();
}
static int ExtSetUiHidden(int h, int hidden) { return UiSet(hidden, UiCaller(h)); }
static int ExtToggleUiHidden(int h) { return UiSet(g_uiHidden ? 0 : 1, UiCaller(h)); }
static int HostUiHidden(void) { return g_uiHidden ? 1 : 0; }
static void HostSetUiHidden(int hidden, const char* by) { UiSet(hidden, by ? std::string(by).substr(0, 32) : std::string()); }
static const MXBUI_Api g_extApi = { MXBUI_API_VERSION, ExtRegister, ExtPublish, ExtPoll, ExtIsShown, ExtUnregister, ExtSetCallback, ExtShowWindow, ExtGetUiHidden, ExtSetUiHidden, ExtToggleUiHidden, ExtAddUiListener, ExtRemoveUiListener, ExtOpenWindow, ExtCloseWindow, ExtGetWindowState, ExtGetInputCapture, ExtGetSettingsKey, ExtSetMenuButton, ExtSetSceneFocus, ExtSetSlot };

// page -> plugin: "plugin\t<handle>\t<event json>" (the page builds the JSON; only size and target are checked)
static void HostExtFromPage(const char* msg) {
    if (!msg || !g_extCsInit) return;
    std::string s(msg);
    size_t a = s.find('\t', 7); if (a == std::string::npos) return;
    int h = atoi(s.c_str() + 7); std::string ev = s.substr(a + 1);
    if (ev.size() > 65536 || ev.empty() || ev[0] != '{') return;
    ExtLock l; ExtPlugin* e = ExtFind(h); if (!e) return;
    WinTrack(h, ev);   // (API 4)
    if (ev.rfind("{\"type\":\"open\"", 0) == 0) { g_extShown = h; e->dirty = true; e->winPending = false; }   // send the description again
    // {"type":"lang","code":"de"}: the page's interface language - answered from the plugin's own language file (ExtLangFile, below);
    // the plugin gets the event too (it may want to know the language)
    else if (ev.rfind("{\"type\":\"lang\",\"code\":\"", 0) == 0) {
        std::string c; for (size_t i = 23; i < ev.size() && ev[i] != '"' && c.size() < 8; i++) c += ev[i];
        bool ok = c.size() >= 2; for (char ch : c) if (!((ch >= 'a' && ch <= 'z') || ch == '-')) ok = false;
        if (ok) e->langReq = c;
    }
    else if (ev.rfind("{\"type\":\"close\"", 0) == 0 && g_extShown == h) g_extShown = 0;
    if (e->events.size() < 256) e->events.push_back(ev);
}
// A plugin's own translations: language files it ships in its data folder - lang\<code>.json, { "English text": "translation" }
// (documentation: Plugins, "Translations"). Looked for next to the module that registered: <folder>\lang\ (a module inside its data
// folder), <folder>\<module name>_data\lang\ and <folder>\<module name>\lang\ (a .dlo in plugins\). At most 512 KB, UTF-8, a JSON
// object; anything else is ignored. Returns the file's text ("" = none).
static std::string ExtLangFile(HMODULE mod, const std::string& code) {
    wchar_t path[MAX_PATH] = L""; if (!mod || !GetModuleFileNameW(mod, path, MAX_PATH)) return "";
    std::wstring full = path; const size_t sl = full.find_last_of(L"\\/"); if (sl == std::wstring::npos) return "";
    const std::wstring dir = full.substr(0, sl + 1); std::wstring stem = full.substr(sl + 1);
    const size_t dot = stem.find_last_of(L'.'); if (dot != std::wstring::npos) stem.resize(dot);
    const std::wstring file = L"lang\\" + std::wstring(code.begin(), code.end()) + L".json";
    const std::wstring tries[] = { dir + file, dir + stem + L"_data\\" + file, dir + stem + L"\\" + file };
    for (const auto& t : tries) {
        HANDLE f = CreateFileW(t.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (f == INVALID_HANDLE_VALUE) continue;
        std::string out; LARGE_INTEGER sz; sz.QuadPart = 0;
        if (GetFileSizeEx(f, &sz) && sz.QuadPart > 1 && sz.QuadPart <= 512 * 1024) { out.resize((size_t)sz.QuadPart); DWORD rd = 0; if (!ReadFile(f, &out[0], (DWORD)out.size(), &rd, nullptr) || rd != out.size()) out.clear(); }
        CloseHandle(f);
        if (out.size() >= 3 && (unsigned char)out[0] == 0xEF && (unsigned char)out[1] == 0xBB && (unsigned char)out[2] == 0xBF) out.erase(0, 3);
        size_t a = 0; while (a < out.size() && (unsigned char)out[a] <= 0x20) a++;
        size_t b = out.size(); while (b > a && (unsigned char)out[b - 1] <= 0x20) b--;
        if (b - a >= 2 && out[a] == '{' && out[b - 1] == '}') return out.substr(a, b - a);
        return "";
    }
    return "";
}
static void HostExtPageReady() { if (!g_extCsInit) return; ExtLock l; g_extListDirty = true; g_barDirty = true; g_slotDirty = true; g_extShown = 0; for (auto& e : g_ext) { e.dirty = true; if (e.winPending) e.winReq = true; } }   // (a window request not yet open: asked again on the new page)
static void HostExtFlush(int pageReady, void (*post)(const char*, void*), void (*dump)(const char*, const char*, size_t, void*), void* ctx) {
    if (!g_extCsInit) return;
    // events to plugins with a callback (game thread; outside the lock - the callback may publish)
    struct Call { int h; MXBUI_EventFn fn; void* user; std::string ev; };
    std::vector<Call> calls;
    struct UiCall { MXBUI_UiFn fn; void* user; int hidden; std::string by; };
    std::vector<UiCall> uiCalls;
    {
        ExtLock l;
        WinNotify();   // (API 4: a change of the plugin window)
        for (auto& e : g_ext) if (e.fn) for (int k = 0; k < 64 && !e.events.empty(); k++) { calls.push_back({ e.h, e.fn, e.user, e.events.front() }); e.events.pop_front(); }
        for (auto& ch : g_uiChanges) for (auto& u : g_uiListeners) uiCalls.push_back({ u.fn, u.user, ch.first, ch.second });   // (API 3: the interface switch)
        g_uiChanges.clear();
    }
    for (auto& c : calls) c.fn(c.h, c.ev.c_str(), c.user);
    for (auto& c : uiCalls) c.fn(c.hidden, c.by.c_str(), c.user);
    if (!pageReady || !post) return;
    std::vector<std::string> out;
    {
        ExtLock l;
        if (g_extListDirty) {
            std::string js = "{\"type\":\"plugins\",\"list\":[";
            for (size_t i = 0; i < g_ext.size(); i++) {
                const ExtPlugin& e = g_ext[i];
                js += (i ? ",{\"h\":" : "{\"h\":") + std::to_string(e.h) + ",\"id\":"; JsonStr(js, e.id);
                js += ",\"name\":"; JsonStr(js, e.name); js += ",\"version\":"; JsonStr(js, e.version);
                js += ",\"author\":"; JsonStr(js, e.author); js += "}";
            }
            js += "]}"; out.push_back(js); g_extListDirty = false;
        }
        if (g_barDirty) {   // API 5: the buttons of all plugins (the whole list every time)
            std::string js = "{\"type\":\"barbtns\",\"list\":["; bool first = true;
            for (auto& e : g_ext) for (auto& b : e.bar) {
                js += first ? "{\"h\":" : ",{\"h\":"; first = false; js += std::to_string(e.h) + ",\"id\":"; JsonStr(js, b.id);
                js += ",\"tip\":"; JsonStr(js, b.tip); js += ",\"icon\":"; JsonStr(js, b.icon); js += std::string(",\"on\":") + (b.on ? "true" : "false") + "}";
            }
            js += "]}"; out.push_back(js); g_barDirty = false;
        }
        if (g_slotDirty) {   // API 6: the slot blocks of all plugins (the whole list every time)
            std::string js = "{\"type\":\"slots\",\"list\":["; bool first = true;
            for (auto& e : g_ext) for (auto& b : e.slots) {
                js += first ? "{\"h\":" : ",{\"h\":"; first = false; js += std::to_string(e.h) + ",\"slot\":"; JsonStr(js, b.first);
                js += ",\"json\":"; JsonStr(js, b.second); js += "}";
            }
            js += "]}"; out.push_back(js); g_slotDirty = false;
        }
        for (auto& e : g_ext) if (e.dirty) {
            std::string js = "{\"type\":\"plugin\",\"h\":" + std::to_string(e.h) + ",\"json\":"; JsonStr(js, e.json); js += "}";
            if (dump) dump(e.id.c_str(), e.json.data(), e.json.size(), ctx);
            out.push_back(js); e.dirty = false;
        }
        for (auto& e : g_ext) if (!e.langReq.empty()) {   // the plugin's language file for the page's language ("texts": null = none)
            const std::string txt = ExtLangFile(e.mod, e.langReq);
            std::string js = "{\"type\":\"pluglang\",\"h\":" + std::to_string(e.h) + ",\"id\":"; JsonStr(js, e.id); js += ",\"code\":"; JsonStr(js, e.langReq);
            js += ",\"texts\":" + (txt.empty() ? std::string("null") : txt) + "}";
            out.push_back(js); e.langReq.clear();
        }
        for (auto& e : g_ext) if (e.winReq) {   // (after the description: the page knows the plugin's pages when it opens the window)
            std::string js = "{\"type\":\"plugwin\",\"h\":" + std::to_string(e.h) + ",\"id\":"; JsonStr(js, e.id); js += ",\"page\":"; JsonStr(js, e.win); js += "}";
            out.push_back(js); e.winReq = false;
        }
        for (auto& e : g_ext) {   // API 4: OpenWindow / CloseWindow
            if (e.openReq) {
                std::string js = "{\"type\":\"plugopen\",\"h\":" + std::to_string(e.h) + ",\"id\":"; JsonStr(js, e.id); js += ",\"page\":"; JsonStr(js, e.openPage); js += "}";
                out.push_back(js); e.openReq = false;
            }
            if (e.closeReq) { out.push_back("{\"type\":\"plugclose\"}"); e.closeReq = false; }
        }
    }
    for (auto& js : out) post(js.c_str(), ctx);
}
// Version badge: every plugin of the game once, with name and version - from (1) its registration (settings),
// (2) the export MXBUI_PluginInfoData (MXBUI_PLUGIN_INFO in mxbui_plugin_api.h) or (3) its Windows version resource
// (ProductName + ProductVersion). Plugins without any of these are left out. Cached per module.
struct ModInfo { std::string name, version; };
static std::vector<std::pair<HMODULE, ModInfo>> g_modCache;
static ModInfo ReadModInfo(HMODULE m, const std::wstring& path) {
    ModInfo r;
    auto* pi = (const MXBUI_PluginInfo*)(void*)GetProcAddress(m, "MXBUI_PluginInfoData");
    if (pi && pi->size >= (int)sizeof(MXBUI_PluginInfo) && pi->name) { r.name = ExtText(pi->name, 64); r.version = ExtText(pi->version, 32); return r; }
    DWORD dummy = 0, n = GetFileVersionInfoSizeW(path.c_str(), &dummy);
    if (!n) return r;
    std::vector<BYTE> b(n);
    if (!GetFileVersionInfoW(path.c_str(), 0, n, b.data())) return r;
    struct { WORD lang, cp; } *tr = nullptr; UINT len = 0;
    if (!VerQueryValueW(b.data(), L"\\VarFileInfo\\Translation", (void**)&tr, &len) || len < 4) return r;
    auto get = [&](const wchar_t* key) {
        wchar_t q[128]; swprintf(q, 128, L"\\StringFileInfo\\%04x%04x\\%ls", tr->lang, tr->cp, key);
        wchar_t* v = nullptr; UINT l = 0;
        return VerQueryValueW(b.data(), q, (void**)&v, &l) && v && l ? ExtText(W2U(v).c_str(), 64) : std::string();
    };
    r.name = get(L"ProductName"); r.version = get(L"ProductVersion");
    if (r.version.empty()) r.version = get(L"FileVersion");
    if (r.name.empty()) r.version.clear();
    return r;
}
static void HostExtVersions(char* out, int size) {
    if (!out || size < 1) return;
    std::string s;
    std::vector<HMODULE> listed;
    auto add = [&](const std::string& name, const std::string& version) {
        if (name.empty()) return;
        if (!s.empty()) s += " - ";
        s += name; if (!version.empty()) s += " " + version;
    };
    HMODULE mods[512]; DWORD need = 0;
    if (EnumProcessModules(GetCurrentProcess(), mods, sizeof mods, &need)) {
        size_t cnt = need / sizeof(HMODULE); if (cnt > 512) cnt = 512;
        for (size_t i = 0; i < cnt; i++) {
            if (mods[i] == g_self) continue;
            wchar_t path[MAX_PATH]; if (!GetModuleFileNameW(mods[i], path, MAX_PATH)) continue;
            std::wstring p = path, lp = p; for (auto& c : lp) c = towlower(c);
            std::wstring dir = g_pluginDir; for (auto& c : dir) c = towlower(c);
            if (lp.compare(0, dir.size(), dir) != 0 || lp.size() < 4 || lp.compare(lp.size() - 4, 4, L".dlo") != 0) continue;   // only the game's plugins
            if (lp.find(L'\\', dir.size()) != std::wstring::npos) continue;   // directly in plugins\, not in sub folders
            bool reg = false;
            if (g_extCsInit) { ExtLock l; for (auto& e : g_ext) if (e.mod == mods[i]) { add(e.name, e.version); reg = true; break; } }
            if (!reg) {
                const ModInfo* mi = nullptr;
                for (auto& c : g_modCache) if (c.first == mods[i]) mi = &c.second;
                if (!mi) { g_modCache.push_back({ mods[i], ReadModInfo(mods[i], p) }); mi = &g_modCache.back().second; }
                add(mi->name, mi->version);
            }
            listed.push_back(mods[i]);
        }
    }
    if (g_extCsInit) {   // registered from somewhere else (not a .dlo in plugins\)
        ExtLock l;
        for (auto& e : g_ext) { bool seen = false; for (HMODULE m : listed) if (m == e.mod) seen = true; if (!seen) add(e.name, e.version); }
    }
    snprintf(out, (size_t)size, "%s", s.c_str());
}

// ---------------------------------------------------------------------------
// Core: choose, load, replace
// ---------------------------------------------------------------------------
static std::string InstalledVersion() {   // written by build.ps1 next to the installed core
    std::vector<unsigned char> b;
    if (!upd::ReadFile(g_installDir + L"version.txt", b, 64)) return "";
    std::string v(b.begin(), b.end()); while (!v.empty() && (v.back() == '\n' || v.back() == '\r' || v.back() == ' ')) v.pop_back();
    return v;
}
static std::string ActiveUpdate() {   // versions\active.txt: the update the player installed
    std::vector<unsigned char> b;
    if (!upd::ReadFile(g_dataDir + L"versions\\active.txt", b, 64)) return "";
    std::string v(b.begin(), b.end()); while (!v.empty() && (v.back() == '\n' || v.back() == '\r' || v.back() == ' ')) v.pop_back();
    return v;
}
// the newest usable core: a verified update if it is newer than the installation, otherwise the installation
static std::wstring ChooseCore(std::string& version) {
    std::string inst = InstalledVersion(), act = ActiveUpdate();
    version = inst;
    if (!act.empty() && upd::VersionKey(act) > upd::VersionKey(inst)) {
        std::wstring dir = g_dataDir + L"versions\\" + U2W(act) + L"\\";
        std::string why;
        if (upd::CheckVersionFolder(dir, act, &why)) { version = act; return dir; }
        LogL("update %s not used: %s", act.c_str(), why.c_str());
    }
    return g_installDir;
}
static void CleanRunCopies() {   // private copies of earlier sessions (the ones in use cannot be deleted - fine)
    WIN32_FIND_DATAW fd; std::wstring dir = g_dataDir + L"run\\";
    HANDLE h = FindFirstFileW((dir + L"mxbui_core-*.dll").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do DeleteFileW((dir + fd.cFileName).c_str()); while (FindNextFileW(h, &fd));
    FindClose(h);
}
static bool LoadCore(const std::wstring& dir, bool reload) {
    std::wstring src = dir + L"mxbui_core.dll";
    if (!Exists(src)) { LogL("no core in %s", W2U(dir).c_str()); return false; }
    // a private copy: the file in the installation/version folder stays free (Deploy, updates), and every load is a
    // new module with fresh state even for the same version
    std::wstring run = g_dataDir + L"run\\";
    CreateDirectoryW(run.c_str(), nullptr);
    std::wstring copy = run + L"mxbui_core-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(++g_loads) + L".dll";
    if (!CopyFileW(src.c_str(), copy.c_str(), FALSE)) { LogL("could not copy the core (%lu)", GetLastError()); return false; }
    HMODULE m = LoadLibraryExW(copy.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!m) { LogL("could not load the core (%lu)", GetLastError()); return false; }
    auto start = (MXBUI_CoreStartFn)GetProcAddress(m, "MXBUICore_Start");
    auto stop = (MXBUI_CoreStopFn)GetProcAddress(m, "MXBUICore_Stop");
    auto ver = (MXBUI_CoreVersionFn)GetProcAddress(m, "MXBUICore_Version");
    if (!start || !stop) { LogL("not a core: %s", W2U(src).c_str()); return false; }   // stays loaded, unused
    g_coreDir = dir;
    g_host.coreDir = g_coreDir.c_str();
    g_host.reloaded = reload ? 1 : 0;
    int r = start(&g_host);
    g_coreStop = stop;   // also after a failed start: Stop undoes what was done
    g_coreGame = r == 0 ? (MXBUI_CoreGameFn)GetProcAddress(m, "MXBUICore_Game") : nullptr;   // (older cores: none)
    ReplayRaceData();
    LogL("core %s from %s %s", ver ? ver() : "?", W2U(dir).c_str(), r == 0 ? "running" : "passive");
    return true;
}
static void HostRequestReload(const wchar_t* dir) { g_reloadReq = true; g_reloadDir = dir ? dir : L""; }
static int HostSafePoint() {
    if (!g_reloadReq) return 0;
    g_reloadReq = false;
    std::wstring prev = g_coreDir, dir = g_reloadDir;
    std::string v;
    if (dir.empty()) dir = ChooseCore(v);
    else if (dir != g_installDir) {   // an installed update: checked again right before loading (signature, core hash)
        std::wstring d = dir.substr(0, dir.size() - 1); std::string name = W2U(d.substr(d.find_last_of(L'\\') + 1)), why;
        if (!upd::CheckVersionFolder(dir, name, &why)) { LogL("reload: %s not used: %s", W2U(dir).c_str(), why.c_str()); dir = ChooseCore(v); }
    }
    LogL("reload: core from %s", W2U(dir).c_str());
    g_coreGame = nullptr;
    if (g_coreStop) { MXBUI_CoreStopFn s = g_coreStop; g_coreStop = nullptr; s(); }
    CoreGone();
    SetLogger(nullptr);
    if (!LoadCore(dir, true) && dir != prev) { LogL("reload failed - back to %s", W2U(prev).c_str()); LoadCore(prev, true); }
    return 1;
}

extern "C" {
__declspec(dllexport) const MXBUI_Api* MXBUI_GetApi(int version) { return version >= 1 && g_extCsInit ? &g_extApi : nullptr; }

// MX Bikes plugin interface (interface 9, data version 8, ModID "mxbikes")
__declspec(dllexport) const char* GetModID() { return "mxbikes"; }
__declspec(dllexport) int GetModDataVersion() { return 8; }
__declspec(dllexport) int GetInterfaceVersion() { return 9; }

// Return -1 = do not load plugin; 0 = no telemetry wanted
__declspec(dllexport) int Startup(char* savePath) {
    wchar_t p[MAX_PATH];
    GetModuleFileNameW(g_self, p, MAX_PATH);
    g_pluginDir = p; g_pluginDir = g_pluginDir.substr(0, g_pluginDir.find_last_of(L"\\/") + 1);
    // what the installation brings, named like the plugin (mxb_htmlui.dlo + mxb_htmlui_data, like MXBMRP3's
    // mxbmrp3.dlo + mxbmrp3_data); the old name of 0.11.3 and before (mxb-ui_data) until the core has moved it (update.h)
    g_installDir = g_pluginDir + L"mxb_htmlui_data\\";
    if (!Exists(g_installDir + L"mxbui_core.dll") && Exists(g_pluginDir + L"mxb-ui_data\\mxbui_core.dll")) g_installDir = g_pluginDir + L"mxb-ui_data\\";
    if (!Exists(g_installDir + L"mxbui_core.dll") && Exists(g_pluginDir + L"htmlui\\mxbui_core.dll")) g_installDir = g_pluginDir + L"htmlui\\";
    PWSTR la = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &la))) { g_dataDir = std::wstring(la) + L"\\MXBikesHtmlUI\\"; CoTaskMemFree(la); }
    CreateDirectoryW(g_dataDir.c_str(), nullptr);
    g_savePath = savePath ? savePath : "";
    memset(&g_host, 0, sizeof g_host);
    g_host.size = sizeof g_host; g_host.version = MXBUI_HOST_VERSION; g_host.loaderVersion = MXBUI_LOADER_VERSION;
    g_host.pluginDir = g_pluginDir.c_str(); g_host.installDir = g_installDir.c_str(); g_host.savePath = g_savePath.c_str();
    g_host.SetLogger = SetLogger;
    g_host.ExtFromPage = HostExtFromPage; g_host.ExtPageReady = HostExtPageReady; g_host.ExtFlush = HostExtFlush; g_host.ExtVersions = HostExtVersions;
    g_host.RequestReload = HostRequestReload; g_host.SafePoint = HostSafePoint;
    g_host.UiHidden = HostUiHidden; g_host.SetUiHidden = HostSetUiHidden;
    g_host.WindowState = HostWindowState; g_host.InputCapture = HostInputCapture; g_host.SettingsKey = HostSettingsKey; g_host.SceneFocus = HostSceneFocus;
    CleanRunCopies();
    std::string v;
    std::wstring dir = ChooseCore(v);
    LogL("MXB-UI loader %d, core %s", MXBUI_LOADER_VERSION, v.c_str());
    if (!LoadCore(dir, false) && dir != g_installDir) LoadCore(g_installDir, false);
    return 0;
}
// race data (optional functions of the plugin interface): kept where needed, handed on to the core
static std::vector<char> Bytes(const void* p, int n) { return p && n > 0 ? std::vector<char>((const char*)p, (const char*)p + n) : std::vector<char>(); }
__declspec(dllexport) void RaceEvent(void* d, int n) { g_rdEvent = Bytes(d, n); g_rdEntries.clear(); g_rdSession.clear(); GameToCore(MXBUI_GAME_EVENT, d, n, nullptr, 0, 0); }
__declspec(dllexport) void RaceDeinit() { g_rdEvent.clear(); g_rdEntries.clear(); g_rdSession.clear(); g_rdLineN = 0; GameToCore(MXBUI_GAME_DEINIT, nullptr, 0, nullptr, 0, 0); }
__declspec(dllexport) void RaceAddEntry(void* d, int n) {
    if (d && n >= 4) { const int num = *(const int*)d; for (auto it = g_rdEntries.begin(); it != g_rdEntries.end(); ++it) if (it->size() >= 4 && *(const int*)it->data() == num) { g_rdEntries.erase(it); break; } g_rdEntries.push_back(Bytes(d, n)); }
    GameToCore(MXBUI_GAME_ADDENTRY, d, n, nullptr, 0, 0);
}
__declspec(dllexport) void RaceRemoveEntry(void* d, int n) {
    if (d && n >= 4) { const int num = *(const int*)d; for (auto it = g_rdEntries.begin(); it != g_rdEntries.end(); ++it) if (it->size() >= 4 && *(const int*)it->data() == num) { g_rdEntries.erase(it); break; } }
    GameToCore(MXBUI_GAME_REMOVEENTRY, d, n, nullptr, 0, 0);
}
__declspec(dllexport) void RaceSession(void* d, int n) { g_rdSession = Bytes(d, n); GameToCore(MXBUI_GAME_SESSION, d, n, nullptr, 0, 0); }
__declspec(dllexport) void RaceSessionState(void* d, int n) { GameToCore(MXBUI_GAME_SESSIONSTATE, d, n, nullptr, 0, 0); }
__declspec(dllexport) void RaceLap(void* d, int n) { GameToCore(MXBUI_GAME_LAP, d, n, nullptr, 0, 0); }
__declspec(dllexport) void RaceCommunication(void* d, int n) { GameToCore(MXBUI_GAME_COMMUNICATION, d, n, nullptr, 0, 0); }
__declspec(dllexport) void RaceClassification(void* d, int n, void* arr, int elem) { GameToCore(MXBUI_GAME_CLASSIFICATION, d, n, arr, elem, 0); }
__declspec(dllexport) void RaceTrackPosition(int num, void* arr, int elem) { GameToCore(MXBUI_GAME_TRACKPOSITION, nullptr, 0, arr, elem, num); }
__declspec(dllexport) void TrackCenterline(int num, void* seg, void* raceData) {
    // segments: SPluginsTrackSegment_t, 28 bytes (type, length, radius, angle, start x/y, height); raceData: floats (start/finish, splits, holeshot)
    g_rdLineN = num; g_rdLineSize = 28; g_rdLine = Bytes(seg, num * 28); g_rdLineExtra = Bytes(raceData, raceData ? 4 * sizeof(float) : 0);
    GameToCore(MXBUI_GAME_CENTERLINE, raceData, raceData ? 4 * (int)sizeof(float) : 0, seg, 28, num);
}
__declspec(dllexport) void Shutdown() {
    g_coreGame = nullptr;
    if (g_coreStop) { MXBUI_CoreStopFn s = g_coreStop; g_coreStop = nullptr; s(); }
    CoreGone();
    SetLogger(nullptr);
}
}

extern "C" BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) { g_self = h; DisableThreadLibraryCalls(h); InitializeCriticalSection(&g_extCs); g_extCsInit = true; }
    return TRUE;
}
