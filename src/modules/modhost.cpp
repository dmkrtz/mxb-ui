// Optional modules host: installs the hooks the old UI's scene code needs (MinHook: OpenGL capture, SwapBuffers,
// DirectInput mouse, the rider rig), feeds it MXB-UI's events, and describes its settings for the "MXB-UI" plugin
// pages. The per-frame order is the old overlay's (overlay.cpp 754-756): graphics::endFrame, glcap::onSwap,
// camhack::tick. Hooks are installed only once a module is switched on; all are removed on stop (hot reload).
#include <windows.h>
#include <bcrypt.h>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <map>
#include <mutex>
#include <string>
#include "MinHook.h"
#include "modhost.h"
#include "modglue.h"
#include "camhack.h"
#include "glcap.h"
#include "graphics.h"
#include "skeleton.h"
#include "life.h"
#include "music.h"
#include "headingmod.h"

namespace dimouse { void install(bool (*blocked)()); void setCapture(bool on); }
namespace scenecore {
void setPaths(const std::string& dataDir, const std::string& savePath);
void start(bool reloaded);
bool module(const char* key); bool anyModule(); void setModule(const char* key, bool on);
bool riderWalkMode(); void setRiderWalkMode(bool on);
void onScreen(const std::string& screen); void onTrack(bool on); void prepare(int to); void prepareBack();
bool showcaseOn(); void showcase(bool on, bool closeup);
void pluginFocus(bool on, float x, float y, float z, float radius, float height);
void focusArea(float l, float t, float r, float b);
void focusField(const std::string& item);
void fieldClosed(const std::string& item);
bool padStick(float x, float y, bool r3, bool l3);
int autoHome(); void setAutoHome(int s); int showcaseAuto(); void setShowcaseAuto(int s);
bool riderHidden(); void setRiderHidden(bool hidden, bool animate);
std::string background(); void setBackground(const std::string& rrggbb); bool customMenuBackground();
void orbit(float dax, float day, float distFactor, float dsx, float dsy); void sun(float del, float daz, float k);
void reset(bool cam, bool sunToo); bool sunValue(float& el, float& az, float& k); int group();
void tick(); void riderBack(bool on); void resetStandard(); void restoreGame();
}
void sceneFocusPublic(const std::string& part);   // scenecore.cpp
void sceneIntroAgain();                            // scenecore.cpp

static modhost::Host H;
static std::string g_cfgIni;   // <modules dir>\config.ini (shared with the old code)
static std::string g_modSavePath;   // the game's save folder (profiles, global.ini)
static std::atomic<bool> g_started{false}, g_hooked{false}, g_stopping{false};

// ---------------------------------------------------------------- glue for the old code (modglue.h)
void logf(const char* fmt, ...) {
    char b[1024]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    if (H.log) H.log(b);
}
static std::mutex g_postMx;
static std::map<std::string, std::string> g_keep;   // last kept message per type (sent again to a reloaded page)
static std::vector<std::string> g_queue;            // messages from other threads, posted on the game thread
namespace server {
void broadcast(const std::string& type, const std::string& json, bool keep) {
    std::lock_guard<std::mutex> lk(g_postMx);
    if (keep) g_keep[type] = json;
    if (g_queue.size() < 256) g_queue.push_back(json);
}
}  // namespace server
static std::atomic<unsigned> g_lastInput{0};
static std::atomic<bool> g_curtain{false};
namespace overlay {
void setVignette(float s, float r, float g, float b) {
    char j[160]; snprintf(j, sizeof j, "{\"type\":\"vignette\",\"k\":%.3f,\"r\":%.3f,\"g\":%.3f,\"b\":%.3f}", s, r, g, b);
    server::broadcast("vignette", j, true);
}
void setCurtain(bool on) { g_curtain = on; server::broadcast("curtain", on ? "{\"type\":\"curtain\",\"on\":true}" : "{\"type\":\"curtain\",\"on\":false}", true); }
bool curtainOn() { return g_curtain; }
void setCursorHidden(bool v) { server::broadcast("cursor", v ? "{\"type\":\"cursor\",\"hidden\":true}" : "{\"type\":\"cursor\",\"hidden\":false}", true); }
bool visible() { return true; }
unsigned lastUserInput() { return g_lastInput; }
static std::atomic<unsigned> g_padMoveAt{0};
void padMoved() { g_padMoveAt = GetTickCount(); g_lastInput = GetTickCount(); }
unsigned lastGameDrag() { const unsigned m = H.lastGameDrag ? H.lastGameDrag() : 0, p = g_padMoveAt; return (int)(p - m) > 0 ? p : m; }
}  // namespace overlay

// ---------------------------------------------------------------- hooks
// (the SwapBuffers hook is the core's - src/htmlui.cpp OnSwap: it calls modhost::swapFrame once per frame)
static void onSwap() {
    if (g_hooked) {
        life::Inside in;
        graphics::endFrame();   // finish the 3D image before any 2D drawing
        glcap::onSwap();        // frame boundary for the GL capture
        camhack::tick(false);   // glide / hold the game's menu camera
    }
}
static bool mouseBlocked() { return H.mouseOnUi && H.mouseOnUi(); }

static std::string g_glcapFile;   // <modules dir>\glcap.txt: the game's backdrop pixels are kept next to it
static void installHooks() {
    if (g_hooked) return;
    { const MH_STATUS st = MH_Initialize(); if (st != MH_OK && st != MH_ERROR_ALREADY_INITIALIZED) { logf("modules: MH_Initialize failed"); return; } }
    glcap::install(g_glcapFile);              // OpenGL capture (camera measurement, objects, sun, background)
    skeleton::installNativeAnimation();       // the rider's rig (walk out / in)
    dimouse::install(mouseBlocked);
    g_hooked = true;
    logf("modules: hooks installed");
}

// ---------------------------------------------------------------- settings page description
static std::atomic<bool> g_dirty{true};
static std::string g_desc;
static std::string esc(const std::string& s) { std::string o; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; o += c; } return o; }
static std::string toggle(const char* id, const char* label, bool v, const char* tip, bool en = true) {
    return std::string("{\"type\":\"toggle\",\"id\":\"") + id + "\",\"label\":\"" + label + "\",\"value\":" + (v ? "true" : "false") +
           ",\"enabled\":" + (en ? "true" : "false") + ",\"tooltip\":\"" + esc(tip) + "\"}";
}
static std::string stepper(const char* id, const char* label, const std::string& text, bool en, const char* tip) {
    return std::string("{\"type\":\"stepper\",\"id\":\"") + id + "\",\"label\":\"" + label + "\",\"text\":\"" + esc(text) +
           "\",\"enabled\":" + (en ? "true" : "false") + ",\"tooltip\":\"" + esc(tip) + "\"}";
}
static std::string button(const char* id, const char* label, bool en, const char* tip = "") {
    return std::string("{\"type\":\"button\",\"id\":\"") + id + "\",\"label\":\"" + label + "\",\"enabled\":" + (en ? "true" : "false") + ",\"tooltip\":\"" + esc(tip) + "\"}";
}
static std::string choice(const char* id, const char* label, int v, const std::vector<std::string>& opts, bool en, const char* tip) {
    std::string o = std::string("{\"type\":\"choice\",\"id\":\"") + id + "\",\"label\":\"" + label + "\",\"value\":" + std::to_string(v) + ",\"options\":[";
    for (size_t i = 0; i < opts.size(); i++) o += (i ? ",\"" : "\"") + esc(opts[i]) + "\"";
    return o + "],\"enabled\":" + (en ? "true" : "false") + ",\"tooltip\":\"" + esc(tip) + "\"}";
}
static std::string note(const std::string& t) { return "{\"type\":\"note\",\"text\":\"" + esc(t) + "\"}"; }
static std::string heading(const char* t) { return std::string("{\"type\":\"heading\",\"label\":\"") + t + "\"}"; }
static const int kIdle[] = {0, 5, 15, 30, 60};
static const int kHome[] = {0, 3, 5, 10, 20};
static const char* kBgName[] = {"Game default (grey)", "Black", "Graphite", "Night blue", "Warm dark"};
static const char* kBgCode[] = {"", "000000", "16181c", "0b1424", "1e130c"};
static int indexOf(const int* a, int n, int v) { for (int i = 0; i < n; i++) if (a[i] == v) return i; return 0; }
// ---- module "Heading dead zone" (headingmod.h): a dead zone / linearity / smoothing for the axis Heading is bound to.
// config.ini [heading]: enabled (default 0 - off), dz 0..50 (%), lin 0..200 (%), sp / sr 0..100 (smooth press / release in %, 0 = off).
// The values are edited on Settings > Input (web/heading.js: "Heading" in the Advanced dropdown) and reach us as "heading\t<key>\t<value>".
static int g_hOn = 0, g_hDz = 0, g_hLin = 100, g_hSp = 0, g_hSr = 0;
static void headingApply() { headingmod::configure(g_hOn != 0, g_hDz / 100.f, g_hLin / 100.f, (float)g_hSp, (float)g_hSr); }
static void headingPost() {
    char j[160]; snprintf(j, sizeof j, "{\"type\":\"heading\",\"on\":%d,\"dz\":%d,\"lin\":%d,\"sp\":%d,\"sr\":%d}", g_hOn, g_hDz, g_hLin, g_hSp, g_hSr);
    server::broadcast("heading", j, true);
}
static void headingLoad() {
    if (g_cfgIni.empty()) return;
    const char* c = g_cfgIni.c_str();
    auto rd = [&](const char* k, int d, int lo, int hi) { const int v = (int)GetPrivateProfileIntA("heading", k, d, c); return v < lo ? lo : v > hi ? hi : v; };
    g_hOn = rd("enabled", 0, 0, 1) != 0; g_hDz = rd("dz", 0, 0, 50); g_hLin = rd("lin", 100, 0, 200); g_hSp = rd("sp", 0, 0, 100); g_hSr = rd("sr", 0, 0, 100);
}
static void headingSave(const char* key, int v) { if (!g_cfgIni.empty()) WritePrivateProfileStringA("heading", key, std::to_string(v).c_str(), g_cfgIni.c_str()); }
static std::string headingNote() {
    switch (headingmod::status()) {
        case 1: return "Heading is not on a stick or trigger axis (Settings > Input) - nothing to filter.";
        case 2: return "Filtering the axis Heading is bound to. Set the dead zone on Settings > Input > Advanced > Heading.";
        case 3: return "Heading shares its axis with another control (e.g. Lean) - a dead zone would change that one too, so nothing is filtered. Bind Heading to its own axis.";
        default: return "";
    }
}
// ---- module "Online Services" (config.ini [online]; src/online.h sends): on (public) by default like the other modules - can be switched off
static std::string g_onlineStatus = "Off";
static std::atomic<bool> g_onlineDelete{false};
// (the online switches kept in memory - asked every frame and by MXB TrackTalk ten times a second: config.ini was read each time)
static std::atomic<int> g_onOnline{-1}, g_onVis{-1}, g_onList{-1};
static int iniBit(std::atomic<int>& c, const char* key, int def) { int v = c.load(); if (v < 0) { v = g_cfgIni.empty() ? def : (GetPrivateProfileIntA("online", key, def, g_cfgIni.c_str()) != 0 ? 1 : 0); c = v; } return v; }
bool modhost::onlineOn() { return !g_cfgIni.empty() && iniBit(g_onOnline, "enabled", 1) != 0; }   // (on unless switched off)
void modhost::setOnlineOn(bool on) { if (g_cfgIni.empty()) return; WritePrivateProfileStringA("online", "enabled", on ? "1" : "0", g_cfgIni.c_str()); g_onOnline = on ? 1 : 0; logf("module online %s", on ? "on" : "off"); g_dirty = true; }
void modhost::setOnlineVisibility(bool pub) { if (!g_cfgIni.empty()) { WritePrivateProfileStringA("online", "visibility", pub ? "1" : "0", g_cfgIni.c_str()); g_onVis = pub ? 1 : 0; g_dirty = true; } }
int modhost::onlineVisibility() { return g_cfgIni.empty() ? 1 : iniBit(g_onVis, "visibility", 1); }   // (public unless changed)
std::string modhost::onlineInstallId() {
    if (g_cfgIni.empty()) return "";
    char b[64] = {};
    GetPrivateProfileStringA("online", "install_id", "", b, sizeof b, g_cfgIni.c_str());
    std::string id = b; bool ok = id.size() == 32; for (char c : id) if (!isxdigit((unsigned char)c)) ok = false;
    if (!ok) {
        unsigned char r[16] = {};   // random per installation (no relation to the person)
        if (BCryptGenRandom(nullptr, r, sizeof r, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) for (auto& x : r) x = (unsigned char)(rand() ^ GetTickCount());
        static const char* hx = "0123456789abcdef"; id.clear(); for (unsigned char x : r) { id += hx[x >> 4]; id += hx[x & 15]; }
        WritePrivateProfileStringA("online", "install_id", id.c_str(), g_cfgIni.c_str());
    }
    return id;
}
bool modhost::onlineTakeDelete() { return g_onlineDelete.exchange(false); }
static std::string g_onlineListStatus = "not yet";
void modhost::setOnlineListOn(bool on) { if (g_cfgIni.empty()) return; WritePrivateProfileStringA("online", "serverlist", on ? "1" : "0", g_cfgIni.c_str()); g_onList = on ? 1 : 0; logf("server list sharing %s", on ? "on" : "off"); g_dirty = true; }
bool modhost::onlineListOn() { return !g_cfgIni.empty() && iniBit(g_onList, "serverlist", 1) != 0; }
void modhost::onlineListStatus(const std::string& t) { if (t != g_onlineListStatus) { g_onlineListStatus = t; g_dirty = true; } }
std::string modhost::onlineLanAddr() { if (g_cfgIni.empty()) return ""; char b[64] = {}; GetPrivateProfileStringA("online", "lan_addr", "", b, sizeof b, g_cfgIni.c_str()); return b; }
void modhost::onlineStatus(const std::string& t) { if (t != g_onlineStatus) { g_onlineStatus = t; g_dirty = true; } }
static std::string onlinePage() {
    using namespace modhost;
    const bool on = onlineOn();
    std::string j = "{\"id\":\"online\",\"label\":\"Online\",\"items\":[";
    j += heading("Server list") + ",";
    j += toggle("online_list", "Share the server list", modhost::onlineListOn(), "When you open the server browser, the list the game gets (only public server data: name, address, track, players, rules) goes to servers.mxb-mods.com - so the online server browser stays complete") + ",";
    j += note("Server list: " + g_onlineListStatus) + ",";
    j += heading("Me as a player") + ",";
    j += toggle("online_on", "Online Services", on, "What it is for: the live server list on servers.mxb-mods.com and in the game (which riders are on which "
                "server, live values of the events) and the Steam avatars of MXB-UI riders in chat and player view") + ",";
    j += choice("online_vis", "Show me as", onlineVisibility(), {"Anonymous (no Steam ID sent)", "Public (name and Steam avatar)"}, on,
                "Public: others see your name on the server list and your Steam avatar. Anonymous: your Steam ID is not sent - your rider name and number "
                "still are, because they are part of the event's rider list every player sees; others get no avatar of yours") + ",";
    j += note("Status: " + g_onlineStatus) + ",";
    j += heading("What is sent") + ",";
    j += note("While you are on a multiplayer server about once a minute (every 15 s while lap times change): your Steam ID (the game GUID), "
              "your rider name and number, the server (address, name, track, session) and the event's rider list and timing that every "
              "player sees in the game (names, numbers, bikes, race positions, laps, lap times, gaps). Nothing about your PC, no positions "
              "on the track, no chat. Anonymous: no Steam ID is sent - only a random id of this installation.") + ",";
    j += note("The service keeps it only in memory: it ends 3 minutes after the last message. Public players: for 24 hours only the time "
              "'last seen'. Details: servers.mxb-mods.com") + ",";
    j += button("online_delete", "Delete my data now", on || g_onlineStatus != "Off", "Removes everything about you from the service at once and switches Online Services off");
    return j + "]}";
}

// ---- better chat settings (page "Chat"; config.ini [chat]; sent to the page with the rider list, see betterchat.h / betterchat.js)
static const char* kChatColName[] = {"Yellow", "Red", "Green", "Orange", "Cyan", "Blue", "Purple", "Pink", "White", "Grey"};
static const char* kChatColHex[]  = {"#ffd23f", "#ff5a4e", "#5be37a", "#ff9f40", "#4fd6ff", "#5b8cff", "#c77dff", "#ff6fb5", "#ffffff", "#b0b0b0"};
static const int kChatColN = 10;
// quick chat: short messages to pick from (index), the last ten are the game's own auto chat messages (Settings > Misc)
static const char* kQcMsg[] = {   // motocross: what riders say on a server
    "Go ahead!", "Ready?", "Waiting at the gate", "One more moto?", "Hi all!", "Good luck!", "GG!", "See you!", "Lag...", "Pitting",          //  0- 9
    "Nice pass!", "Nice save!", "Sick whip!", "Great moto!", "Nice line!", "Thanks!", "Nice scrub!", "Clean racing!",                         // 10-17
    "Holeshot!", "Send it!", "Close one!", "Big air!", "Ouch...", "Wow!", "Watch your line!", "Brake check?!",                                // 18-25
    "Sorry!", "My bad", "Didn't see you", "No worries", "Crashed...", "Rematch!",                                                            // 26-31
    "Auto chat 1", "Auto chat 2", "Auto chat 3", "Auto chat 4", "Auto chat 5", "Auto chat 6", "Auto chat 7", "Auto chat 8", "Auto chat 9", "Auto chat 10"};
static const int kQcMsgN = sizeof kQcMsg / sizeof kQcMsg[0], kQcAuto0 = kQcMsgN - 10;
struct ChatKey { const char* key; int def, lo, hi; };
static const ChatKey kChatKeys[] = {
    {"names", 0, 0, 5}, {"avatars", 1, 0, 1}, {"steamname", 0, 0, 1}, {"ridercolors", 0, 0, 2}, {"syscolor", 1, 0, 1},
    {"sys", 0, 0, 9}, {"bad", 1, 0, 9}, {"good", 2, 0, 9}, {"gap", 6, 0, 30}, {"size", 100, 70, 180}, {"back", 45, 0, 100},
    {"wrap", 1, 0, 1}, {"width", 760, 300, 1600}, {"radius", 4, 0, 20}, {"shape", 1, 0, 2}, {"pos", 0, 0, 4}, {"mx", 16, 0, 600}, {"my", 16, 0, 400}, {"design", 0, 0, 2},
    {"pad", 6, 0, 20}, {"lh", 130, 90, 180}, {"full", 0, 0, 1}, {"poll", 1, 0, 3},
    {"qc", 1, 0, 1}, {"qcbtn", 1, 0, 3}, {"qchold", 800, 300, 2000}, {"qckb", 0, 0, 1}, {"qcstyle", 0, 0, 2},
    // text per part: size %, weight (0 normal, 1 bold), italic - names, messages, server messages; quick chat size
    {"nsize", 100, 60, 200}, {"nweight", 1, 0, 1}, {"nital", 0, 0, 1}, {"msize", 100, 60, 200}, {"mweight", 1, 0, 1}, {"mital", 0, 0, 1},
    {"ssize", 100, 60, 200}, {"sweight", 1, 0, 1}, {"sital", 0, 0, 1}, {"qcsize", 100, 60, 200}, {"font", 0, 0, 9},
    // quick chat slots: group up = Racing, left = Props, right = Reactions, down = Sorry; each [up, left, right, down]
    {"qu0", 0, 0, 41}, {"qu1", 1, 0, 41}, {"qu2", 2, 0, 41}, {"qu3", 3, 0, 41},
    {"ql0", 10, 0, 41}, {"ql1", 11, 0, 41}, {"ql2", 12, 0, 41}, {"ql3", 13, 0, 41},
    {"qr0", 18, 0, 41}, {"qr1", 19, 0, 41}, {"qr2", 20, 0, 41}, {"qr3", 21, 0, 41},
    {"qd0", 26, 0, 41}, {"qd1", 27, 0, 41}, {"qd2", 28, 0, 41}, {"qd3", 29, 0, 41},
    // online player view (page "Players"): on, key (0 Tab, 1 none), pad button (0 View, 1 none), map, avatars, size %
    {"pv", 1, 0, 1}, {"pvpad", 0, 0, 3}, {"pvmap", 1, 0, 1}, {"pvavatars", 1, 0, 1}, {"pvsize", 100, 70, 150},
    {"pvpause", 0, 0, 1},   // the riders and the map also below the pause menu (off: a tap = the plain pause menu, hold = the view)
    {"logx", -9999, -9999, 6000}, {"logy", -9999, -9999, 6000}, {"logw", -9999, -9999, 6000}, {"logh", -9999, -9999, 6000}};
// start values of the classic design (the game's own chat look: plain lines at x 5 / y 0, 20 px per line, no background); the table above
// holds those of the modern design. Only what the player changed is stored (config.ini [chat]) - everything else follows the design.
struct ChatDef { const char* key; int v; };
static const ChatDef kChatClassic[] = {{"gap", 0}, {"back", 50}, {"radius", 0}, {"shape", 0}, {"width", 1600}, {"wrap", 0}, {"mx", 0}, {"my", 0}, {"pad", 0}, {"lh", 100}, {"full", 1}, {"poll", 0}};
static const int kChatKeyN = sizeof kChatKeys / sizeof kChatKeys[0];
static int g_chat[kChatKeyN]; static bool g_chatOwn[kChatKeyN]; static bool g_chatRead = false; static int g_chatVer = 1;
// Per theme: every theme keeps its own chat settings - [chat.<theme>] holds what the player changed in that theme,
// [chatstart.<theme>] what the theme itself says (design + --bc-start-* values, reported by the page while the theme is active; needed to
// copy the look of a theme that is not active). Switching the theme switches the chat look.
static int g_chatThemeDesign = 2;   // what the active theme says (:root --bc-design): 1 classic, 2 modern
static std::string g_chatTheme;     // the active theme (reported by the page); "" until then
static int g_chatThemeStart[kChatKeyN]; static bool g_chatThemeHas[kChatKeyN];   // the theme's own start values (--bc-start-<key>)
static int g_chatCopyFrom = 0;      // page "Chat": the theme picked in "Copy the chat design of"
static int chatIdx(const std::string& k) { for (int i = 0; i < kChatKeyN; i++) if (k == kChatKeys[i].key) return i; return -1; }
static std::string chatSection(const std::string& theme) { return theme.empty() ? std::string("chat") : "chat." + theme; }
static void chatRead() {
    if (g_chatRead || g_cfgIni.empty()) return;
    const std::string sec = chatSection(g_chatTheme);
    for (int i = 0; i < kChatKeyN; i++) {
        const int v = GetPrivateProfileIntA(sec.c_str(), kChatKeys[i].key, -99999, g_cfgIni.c_str());
        g_chatOwn[i] = v != -99999; g_chat[i] = g_chatOwn[i] ? v : kChatKeys[i].def;
    }
    g_chatRead = true;
}
static int chatDesign() { chatRead(); const int d = g_chatOwn[chatIdx("design")] ? g_chat[chatIdx("design")] : 0; return d == 1 || d == 2 ? d : g_chatThemeDesign; }
static int chatStart(int i) {   // start value: the theme's own, else that of the design in use
    if (g_chatThemeHas[i] && chatDesign() == g_chatThemeDesign) return g_chatThemeStart[i];
    if (chatDesign() == 1) for (const ChatDef& c : kChatClassic) if (!strcmp(c.key, kChatKeys[i].key)) return c.v;
    return kChatKeys[i].def;
}
// the effective value of key i in another theme: what the player changed there, else what that theme said, else its design's start value
static int chatValueOf(const std::string& theme, int i) {
    const int own = GetPrivateProfileIntA(chatSection(theme).c_str(), kChatKeys[i].key, -99999, g_cfgIni.c_str());
    if (own != -99999) return own;
    const std::string ss = "chatstart." + theme;
    const int dOwn = GetPrivateProfileIntA(chatSection(theme).c_str(), "design", 0, g_cfgIni.c_str());
    const int dTheme = GetPrivateProfileIntA(ss.c_str(), "design", 2, g_cfgIni.c_str());
    const int d = dOwn == 1 || dOwn == 2 ? dOwn : dTheme;
    if (d == dTheme) { const int ts = GetPrivateProfileIntA(ss.c_str(), kChatKeys[i].key, -99999, g_cfgIni.c_str()); if (ts != -99999) return ts; }
    if (d == 1) for (const ChatDef& c : kChatClassic) if (!strcmp(c.key, kChatKeys[i].key)) return c.v;
    return kChatKeys[i].def;
}
// the themes whose chat look is known (they were active once), without the active one
static std::vector<std::string> chatKnownThemes() {
    std::vector<std::string> o; if (g_cfgIni.empty()) return o;
    std::vector<char> buf(16384); const DWORD n = GetPrivateProfileSectionNamesA(buf.data(), (DWORD)buf.size(), g_cfgIni.c_str());
    for (const char* p = buf.data(); p < buf.data() + n && *p; p += strlen(p) + 1)
        if (!strncmp(p, "chatstart.", 10) && g_chatTheme != p + 10) o.push_back(p + 10);
    return o;
}
static int chatGet(const char* k) { chatRead(); const int i = chatIdx(k); if (i < 0) return 0; return g_chatRead && g_chatOwn[i] ? g_chat[i] : chatStart(i); }
static bool chatOwn(const char* k) { chatRead(); const int i = chatIdx(k); return i >= 0 && g_chatRead && g_chatOwn[i]; }
static void chatSet(const std::string& k, int v) {
    chatRead(); const int i = chatIdx(k); if (i < 0) return;
    if (v < kChatKeys[i].lo) v = kChatKeys[i].lo; if (v > kChatKeys[i].hi) v = kChatKeys[i].hi;
    g_chat[i] = v; g_chatOwn[i] = true; g_chatVer++;
    char b[16]; snprintf(b, sizeof b, "%d", v); WritePrivateProfileStringA(chatSection(g_chatTheme).c_str(), kChatKeys[i].key, b, g_cfgIni.c_str());
}
static void chatResetAll() {   // back to the theme's look (nothing of the player's left in this theme)
    chatRead();
    for (int i = 0; i < kChatKeyN; i++) { g_chatOwn[i] = false; g_chat[i] = kChatKeys[i].def; }
    WritePrivateProfileStringA(chatSection(g_chatTheme).c_str(), nullptr, nullptr, g_cfgIni.c_str());
    g_chatVer++;
}
// "Copy": the whole chat look of another theme becomes this theme's own settings (marked *)
static void chatCopyFrom(const std::string& theme) {
    if (theme.empty() || theme == g_chatTheme) return;
    int vals[kChatKeyN]; for (int i = 0; i < kChatKeyN; i++) vals[i] = chatValueOf(theme, i);
    const std::string ss = "chatstart." + theme;
    const int dOwn = GetPrivateProfileIntA(chatSection(theme).c_str(), "design", 0, g_cfgIni.c_str());
    vals[chatIdx("design")] = dOwn == 1 || dOwn == 2 ? dOwn : GetPrivateProfileIntA(ss.c_str(), "design", 2, g_cfgIni.c_str());
    for (int i = 0; i < kChatKeyN; i++) chatSet(kChatKeys[i].key, vals[i]);
    logf("chat: look of theme %s copied to %s", theme.c_str(), g_chatTheme.c_str());
}
// an item of the page marked as changed by the player ("* " in front of the label, like the game's own settings)
static std::string own(std::string item, bool o) { if (o && !item.empty() && item.back() == '}') item.insert(item.size() - 1, ",\"modified\":true"); return item; }
static std::vector<std::string> chatColors() { std::vector<std::string> o; for (int i = 0; i < kChatColN; i++) o.push_back(kChatColName[i]); return o; }
// page "Players": the online player view (TAB) - list of the riders with lap times and a track map (players.js)
static std::string playersPage() {
    const bool on = chatGet("pv") != 0;
    char t[32];
    std::string j = "{\"id\":\"players\",\"label\":\"Players\",\"items\":[";
    j += own(toggle("chat_pv", "Online player view", on, "On a multiplayer track: the riders with bike, lap times, position and penalties, a track map - and a quick way to the game's private message (@#number)"), chatOwn("pv")) + ",";
    j += note("Tab (keyboard, always) or the gamepad button below opens and closes it while riding online. Up / down chooses a rider - he is highlighted on the map; Enter writes him a private message.") + ",";
    j += heading("Open with the gamepad") + ",";
    j += own(choice("chat_pvpad", "Button", chatGet("pvpad"), {"Hold Menu / Options", "Xbox / PS button", "Hold View / Create", "Off"}, on,
                    "Hold the button 1.5 s - a short press stays the game's (Menu / Options: the pause menu as always; held, it does not open and the view comes). The Xbox / PS button also opens the Steam overlay unless Steam > Settings > Controller > \"Guide button focuses Steam\" is off, and maybe the Xbox Game Bar (Windows > Gaming > Xbox Game Bar: controller button off)"), chatOwn("pvpad")) + ",";
    j += own(toggle("chat_pvpause", "Also in the pause menu", chatGet("pvpause") != 0, "The pause menu of a multiplayer track shows the riders and the map below it", on), chatOwn("pvpause")) + ",";
    j += heading("Look") + ",";
    j += own(toggle("chat_pvmap", "Track map", chatGet("pvmap") != 0, "The track with every rider's position (drawn only while the view is open)", on), chatOwn("pvmap")) + ",";
    j += own(toggle("chat_pvavatars", "Steam avatars", chatGet("pvavatars") != 0, "Your own, and those of riders who use MXB-UI with Online Services (the game gives no other riders' Steam IDs)", on), chatOwn("pvavatars")) + ",";
    snprintf(t, sizeof t, "%d %%", chatGet("pvsize"));
    j += own(stepper("chat_pvsize", "Size", t, on, ""), chatOwn("pvsize")) + ",";
    j += note("Private messages: Enter (or the @ button) opens the game's chat with \"@#<race number> \" in front - the game sends it only to that rider. With a gamepad: A and the on-screen keyboard.") + ",";
    j += note("Inspired by MXBMRP3 by Thomas - its track map and standings showed the way.");
    return j + "]}";
}
static std::string chatPage() {
    const bool on = scenecore::module("chat");
    char t[32];
    std::string j = "{\"id\":\"chat\",\"label\":\"Chat\",\"items\":[";
    j += toggle("mod_chat", "Better chat", on, "Chat designs: a feed at the top of the screen, coloured server messages, quick chat. Steam avatars and names: yours and those of MXB-UI riders with Online Services") + ",";
    j += "{\"type\":\"chatpreview\",\"height\":200},";   // live preview (betterchat.js), changes with every setting
    j += heading("Riders") + ",";
    j += own(choice("chat_names", "Show riders as", chatGet("names"), {"Name #42", "Name #42 (Steam name)", "Name (Steam name)", "#42 Name", "Name", "Steam name"}, on, "In front of each message. Steam names are known only for you and MXB-UI riders with Online Services - the others keep their game name"), chatOwn("names")) + ",";
    j += own(toggle("chat_avatars", "Steam avatars", chatGet("avatars") != 0, "The rider's Steam picture in front of the name - yours and those of MXB-UI riders with Online Services", on), chatOwn("avatars")) + ",";
    j += own(choice("chat_ridercolors", "Rider colours", chatGet("ridercolors"), {"Like the game", "Own colour per rider (name)", "Own colour per rider (whole line)"}, on, "Own colours: every rider of the server gets a different colour - no two the same"), chatOwn("ridercolors")) + ",";
    j += heading("Server messages") + ",";
    j += own(toggle("chat_syscolor", "Colour server messages", chatGet("syscolor") != 0, "Messages that are not from a rider", on), chatOwn("syscolor")) + ",";
    const bool sc = on && chatGet("syscolor") != 0;
    j += own(choice("chat_sys", "Normal messages", chatGet("sys"), chatColors(), sc, ""), chatOwn("sys")) + ",";
    j += own(choice("chat_bad", "Kick / ban / eject / disqualification", chatGet("bad"), chatColors(), sc, ""), chatOwn("bad")) + ",";
    j += own(choice("chat_good", "Session / race starts", chatGet("good"), chatColors(), sc, ""), chatOwn("good")) + ",";
    j += heading("Text") + ",";
    // one font and one size for the whole chat (lines at the top, chat window, quick chat); a style per part
    j += own(choice("chat_font", "Font", chatGet("font"), {"Game chat font", "Game menu font", "Arial", "Arial Black", "Segoe UI", "Verdana", "Tahoma", "Trebuchet MS", "Impact", "Consolas"}, on,
                    "For the chat lines, the chat window and the quick chat"), chatOwn("font")) + ",";
    snprintf(t, sizeof t, "%d %%", chatGet("size")); j += own(stepper("chat_size", "Text size", t, on, "5 % per click"), chatOwn("size")) + ",";
    {
        const char* part[] = {"Names", "Messages", "Server messages"}; const char* pk[] = {"n", "m", "s"};
        for (int k = 0; k < 3; k++) {
            char kw[12], ki[12], id[24];
            snprintf(kw, sizeof kw, "%sweight", pk[k]); snprintf(ki, sizeof ki, "%sital", pk[k]); snprintf(id, sizeof id, "chat_%s", kw);
            j += own(choice(id, (std::string(part[k]) + ": style").c_str(), chatGet(kw) * 2 + chatGet(ki), {"Normal", "Italic", "Bold", "Bold italic"}, on, ""), chatOwn(kw) || chatOwn(ki)) + ",";
        }
    }
    j += heading("Layout") + ",";
    j += note(std::string("Settings of the theme ") + (g_chatTheme.empty() ? "in use" : g_chatTheme) + " - every theme keeps its own chat look. Start values come from the theme (" +
              (g_chatThemeDesign == 1 ? "classic" : "modern") + " chat); what you change is marked with * and stays; \"Standard values\" goes back to the theme.") + ",";
    {
        const std::vector<std::string> known = chatKnownThemes();
        if (!known.empty()) {
            if (g_chatCopyFrom >= (int)known.size()) g_chatCopyFrom = 0;
            j += choice("chat_copyfrom", "Copy the chat design of", g_chatCopyFrom, known, on, "Themes you have used - their chat look (with your changes there)") + ",";
            j += button("chat_copy", "Copy into this theme", on, "The chat look of that theme becomes this theme's own settings") + ",";
        }
    }
    j += own(choice("chat_design", "Design (start values)", chatGet("design"), {"Like the theme", "Classic (like the game)", "Modern"}, on,
                "Classic: lines like the game's own chat. Modern: messages with a background, own position and shape. Only the start values - every setting below can still be changed"), chatOwn("design")) + ",";
    snprintf(t, sizeof t, "%d px", chatGet("gap")); j += own(stepper("chat_gap", "Space between messages", t, on, "1 per click, 5 with right click / Shift+click"), chatOwn("gap")) + ",";
    snprintf(t, sizeof t, "%d %%", chatGet("back")); j += own(stepper("chat_back", "Background of the messages (top)", t, on, "0 % = no background"), chatOwn("back")) + ",";
    j += own(toggle("chat_full", "Background over the whole width", chatGet("full") != 0, "Like the game's own chat lines: a bar across the screen", on), chatOwn("full")) + ",";
    j += own(choice("chat_shape", "Shape of the messages", chatGet("shape"), {"Square", "Rounded", "Pill (round avatars)"}, on, "The background of each message at the top and the avatars"), chatOwn("shape")) + ",";
    snprintf(t, sizeof t, "%d px", chatGet("radius")); j += own(stepper("chat_radius", "Corner radius (rounded)", t, on && chatGet("shape") == 1, ""), chatOwn("radius")) + ",";
    snprintf(t, sizeof t, "%d px", chatGet("width")); j += own(stepper("chat_width", "Width of the messages (top)", t, on, "20 px per click, 100 with right click / Shift+click"), chatOwn("width")) + ",";
    j += own(choice("chat_pos", "Position of the messages", chatGet("pos"), {"Top left", "Top centre", "Top right", "Bottom left", "Bottom right"}, on, "Where the chat messages appear while riding"), chatOwn("pos")) + ",";
    snprintf(t, sizeof t, "%d px", chatGet("mx")); j += own(stepper("chat_mx", "Distance from the side", t, on && chatGet("pos") != 1, "2 per click, 20 with right click / Shift+click"), chatOwn("mx")) + ",";
    snprintf(t, sizeof t, "%d px", chatGet("my")); j += own(stepper("chat_my", chatGet("pos") >= 3 ? "Distance from the bottom" : "Distance from the top", t, on, "2 per click, 20 with right click / Shift+click"), chatOwn("my")) + ",";
    snprintf(t, sizeof t, "%d px", chatGet("pad")); j += own(stepper("chat_pad", "Inner space of the messages", t, on, "Space between the background and the text / avatar"), chatOwn("pad")) + ",";
    snprintf(t, sizeof t, "%d %%", chatGet("lh")); j += own(stepper("chat_lh", "Line height", t, on, "5 % per click"), chatOwn("lh")) + ",";
    j += own(choice("chat_wrap", "Long messages", chatGet("wrap"), {"Cut at the edge (like the original)", "Wrap onto the next line"}, on, ""), chatOwn("wrap")) + ",";
    j += heading("Polls") + ",";
    j += own(choice("chat_poll", "Poll design", chatGet("poll"), {"Like the game", "Card (top centre)", "Compact (one line under the chat)", "Banner (wide, top centre)"}, on,
                    "How a vote of the server looks (\"Poll: Start Race2\" ... F2 Yes / F4 No) - on the track and in the pit, in the colours and shape of the chat messages"), chatOwn("poll")) + ",";
    j += heading("Quick chat (gamepad)") + ",";
    j += own(choice("chat_qcstyle", "Quick chat design", chatGet("qcstyle"), {"Adapt to the theme", "Center cross", "Floating"}, on && chatGet("qc") != 0,
                    "Adapt to the theme: like its menus. Center cross: the messages where the D-pad points, a D-pad in the middle. Floating: theme buttons on a veil as transparent as the chat lines"), chatOwn("qcstyle")) + ",";
    j += own(toggle("chat_qc", "Quick chat", chatGet("qc") != 0, "Hold a D-pad direction on a multiplayer track: a small menu with chat messages (Cool / Friendly / Salty / Auto chat), Y = type with the on-screen keyboard", on), chatOwn("qc")) + ",";
    j += own(choice("chat_qcbtn", "Open with: hold D-pad", chatGet("qcbtn"), {"Up", "Down", "Left", "Right"}, on && chatGet("qc") != 0, "Pick one you do not hold long while riding (bike push / look around / tear-offs)"), chatOwn("qcbtn")) + ",";
    snprintf(t, sizeof t, "%.1f s", chatGet("qchold") / 1000.0); j += own(stepper("chat_qchold", "Hold for", t, on && chatGet("qc") != 0, "0.1 s per click"), chatOwn("qchold")) + ",";
    j += own(toggle("chat_qckb", "Also with the keyboard: hold the arrow key", chatGet("qckb") != 0,
                    "The arrow key of the same direction, held as long. Off by default: when you steer with the arrow keys it would open while riding. Inside the quick chat the arrows, X, PgUp / PgDn and Esc always work", on && chatGet("qc") != 0), chatOwn("qckb")) + ",";
    {
        std::vector<std::string> opts; for (int i = 0; i < kQcMsgN; i++) opts.push_back(kQcMsg[i]);
        const bool qon = on && chatGet("qc") != 0;
        j += "{\"type\":\"qcpreview\",\"height\":250},";   // the overview (quickchat.js draws it)
        const char* gname[] = {"Racing (up)", "Props (left)", "Reactions (right)", "Sorry (down)"};
        const char* gkey[] = {"qu", "ql", "qr", "qd"};
        const char* dname[] = {"Up", "Left", "Right", "Down"};
        for (int g = 0; g < 4; g++) {
            j += note(gname[g]) + ",";
            for (int d = 0; d < 4; d++) {
                char id[16], k[8]; snprintf(k, sizeof k, "%s%d", gkey[g], d); snprintf(id, sizeof id, "chat_%s", k);
                j += own(choice(id, dname[d], chatGet(k), opts, qon, ""), chatOwn(k)) + ",";
            }
        }
    }
    j += button("chat_logback", "Chat window (F5): back to its place", on && chatOwn("logx"), "The chat window is moved / resized with the bar at its top and its lower right corner") + ",";
    j += button("chat_reset", "Standard values", on, "All chat settings back to their start values") + ",";
    j.pop_back();
    return j + "]}";
}
// the "Scene" button of the 3D menus shows while a scene feature is on
static void sceneButton() { server::broadcast("scenebtn", std::string("{\"type\":\"scenebtn\",\"on\":") + (scenecore::anyModule() ? "true" : "false") + "}", true); }
static std::string build() {
    using namespace scenecore;
    const bool cam = module("camera"), scn = module("scene"), rid = module("rider"), gr = module("graphics");
    const int g = group();
    const char* gname = g == 0 ? "main menu" : g == 1 ? "bike selection" : g == 2 ? "viewer" : "";
    char t[64];
    std::string j = "{\"pages\":[";
    // ---- page "Scene": everything about the picture of the menu you are in
    camhack::Orbit o{};
    const int set = g == 1 ? 1 : 0;
    const bool have = g >= 0 && camhack::get(set, o);
    const bool camOk = cam && have;
    j += "{\"id\":\"scene\",\"label\":\"Scene\",\"menu\":1,\"items\":[";
    // (whole sentences per menu - the page translates a note as a whole, a sentence put together at run time stayed English)
    j += note(g < 0 ? "Open the main menu, the bike selection or the viewer to change its scene." :
              g == 1 ? "The scene of the bike selection: every change shows at once and is saved for this menu." :
              g == 2 ? "The scene of the viewer: every change shows at once and is saved for this menu." :
                       "The scene of the main menu: every change shows at once and is saved for this menu.") + ",";
    j += heading("Camera") + ",";
    snprintf(t, sizeof t, "%.0f deg", fmodf(fmodf(o.ax, 360.f) + 360.f, 360.f)); j += stepper("cam_rot", "Rotate", t, camOk, "1 degree per click, 10 with right click / Shift+click (Ctrl+Shift+wheel)") + ",";
    snprintf(t, sizeof t, "%.1f deg", o.ay);  j += stepper("cam_height", "Height", t, camOk, "1 degree per click, 10 with right click / Shift+click (Ctrl+Shift+Page Up / Page Down)") + ",";
    snprintf(t, sizeof t, "%.2f m", o.dist);  j += stepper("cam_dist", "Distance", t, camOk, "Ctrl+Shift + / -") + ",";
    snprintf(t, sizeof t, "%+.2f", o.sx);     j += stepper("cam_x", "Move sideways", t, camOk, "Ctrl+Shift+left / right") + ",";
    snprintf(t, sizeof t, "%+.2f", o.sy);     j += stepper("cam_y", "Move up / down", t, camOk, "Ctrl+Shift+up / down") + ",";
    j += button("cam_reset", "Back to own view", camOk) + ",";
    j += button("cam_standard", "Standard views (all menus)", cam, "The game's standard camera of every menu; own views are forgotten") + ",";
    if (g == 1) {
        j += heading("Views") + ",";
        j += button("view_front", "Front", camOk) + "," + button("view_left", "Left", camOk) + "," + button("view_right", "Right", camOk) + "," +
             button("view_rear", "Rear", camOk) + "," + button("view_top", "Top", camOk) + ",";
    }
    j += heading("Smart camera") + ",";
    j += choice("cam_home", "Back to own view after", indexOf(kHome, 5, autoHome()), {"never", "3 s", "5 s", "10 s", "20 s"}, cam, "Bike selection: after a close-up of a part") + ",";
    j += choice("cam_idle", "Main menu: circle the bike when idle for", indexOf(kIdle, 5, showcaseAuto()), {"never", "5 s", "15 s", "30 s", "60 s"}, cam, "Hides the menu and circles the bike with close-ups; any input ends it") + ",";
    j += button("cam_showcase", "Hide UI and circle the bike now", cam && g == 0) + ",";
    j += button("cam_intro", "Start intro", cam && g == 0) + ",";
    // sun + background
    float el = 0, az = 0, k = 1; const bool sunOwn = sunValue(el, az, k);
    j += heading("Sun and background") + ",";
    // no own sun: the scene's own values, marked (default)
    if (!sunOwn && camhack::sunFound()) { const camhack::Sun d = camhack::sunInitial(); el = d.el; az = d.az; k = d.strength; }
    const bool known = sunOwn || camhack::sunFound();
    const char* tag = sunOwn ? "" : " (default)";
    if (known) snprintf(t, sizeof t, "%.0f deg%s", el, tag); else snprintf(t, sizeof t, "-");
    j += stepper("sun_height", "Sun height", t, scn, "1 degree per click, 10 with right click / Shift+click (Ctrl+Alt+up / down)") + ",";
    if (known) snprintf(t, sizeof t, "%.0f deg%s", az, tag); else snprintf(t, sizeof t, "-");
    j += stepper("sun_dir", "Sun direction", t, scn, "1 degree per click, 10 with right click / Shift+click (Ctrl+Alt+left / right)") + ",";
    if (known) snprintf(t, sizeof t, "%.2fx%s", k, tag); else snprintf(t, sizeof t, "-");
    j += stepper("sun_k", "Sun strength", t, scn, "0.01 per click, 0.10 with right click / Shift+click (Ctrl+Alt + / -)") + ",";
    j += button("sun_reset", "Default", scn && sunOwn, "Back to the scene's own sun") + ",";
    int bg = 0; const std::string b = background(); for (int i = 0; i < 5; i++) if (!_stricmp(kBgCode[i], b.c_str())) bg = i;
    if (customMenuBackground()) j += choice("bg", "Menu background", 0, {"Your own (misc\\bg)"}, false, "An own menu background is installed (misc\\bg) - MXB-UI leaves it as it is") + ",";
    else j += choice("bg", "Menu background", bg, {kBgName[0], kBgName[1], kBgName[2], kBgName[3], kBgName[4]}, scn, "Colour of the sky dome and floor in the menus") + ",";
    // rider
    j += heading("Rider") + ",";
    const bool walkMode = riderWalkMode();
    j += toggle("rider_hide", "Hide the rider in the main menu", riderHidden(), "Also in the other menus with the 3D scene - never in the bike selection", rid) + ",";
    j += choice("rider_mode", "He goes and comes", walkMode ? 1 : 0, {"Disappear / appear", "Walk out / in (experimental)"}, rid, "Walking: he walks out of / into the picture") + ",";
    if (walkMode) j += button("rider_out", "Walk out", rid && g >= 0) + "," + button("rider_in", "Walk in", rid && g >= 0) + ",";
    // depth of field
    j += heading("Depth of field") + ",";
    snprintf(t, sizeof t, "%d %%", GetPrivateProfileIntA("graphics", "dofStrength", 55, g_cfgIni.c_str()));
    j += stepper("dof_strength", "Blur of the background", t, gr, "1 per click, 10 with right click / Shift+click. Only while the camera looks at a part of the rider or the bike; off by itself with ReShade / ENB") + ",";
    j.pop_back();
    j += "]},";
    // ---- page "Music"
    j += music::page() + ",";
    // ---- page "Chat" (better chat)
    j += chatPage() + ",";
    // ---- page "Players" (online player view)
    j += playersPage() + ",";
    // ---- page "Online" (Online Services)
    j += onlinePage() + ",";
    // ---- page "MXB-Mods" (its own page - on / off and the look: like the main menu or the theme's window)
    j += std::string("{\"id\":\"mods\",\"label\":\"MXB-Mods\",\"menu\":1,\"items\":[") +
         toggle("mod_mods", "MXB-Mods in the main menu", module("mods"), "Trending, popular and new mods from mxb-mods.com; a click opens the mod's page in the game's browser") + "," +
         choice("mods_style", "Look", modhost::modsStyle(), {"Like the main menu (attached to it)", "Window (the theme's dialogs)"}, module("mods"),
                "Like the main menu: the same dark panel, attached to the menu at the bottom. Window: the theme's dialog look - fits every theme, also own main menus") + "]},";
    // ---- page "Features": what is on (everything, until you switch it off)
    j += "{\"id\":\"features\",\"label\":\"Features\",\"menu\":1,\"items\":[" +
         note("Everything is on. Switch off what you do not need.") + "," +
         toggle("mod_camera", "Camera", cam, "Own view per menu, smart camera in the bike selection, showcase when idle, start intro") + "," +
         toggle("mod_scene", "Sun and background", scn, "Sun height / direction / strength and the menu background colour") + "," +
         toggle("mod_rider", "Rider", rid, "Hide the rider in the main menu (appear / disappear, or walk out / in - experimental)") + "," +
         toggle("mod_graphics", "Depth of field", gr, "Blurs the background when the camera looks at a part of the rider or the bike (smart camera, showcase close-ups)") + "," +
         toggle("mod_music", "Music", module("music"), "Your own music files, YouTube or Spotify in the menus (page Music)") + "," +
         toggle("mod_chat", "Better chat", module("chat"), "Chat designs, coloured server messages, quick chat; Steam avatars and names of MXB-UI riders (Online Services) - click one for the Steam profile") + "," +
         toggle("mod_mods", "MXB-Mods", module("mods"), "Trending, popular and new mods from mxb-mods.com in the main menu (page MXB-Mods: its look)") + "," +
         toggle("mod_heading", "Heading dead zone", g_hOn != 0, "Adds Heading to the Advanced list on Settings > Input with its own dead zone, linearity and smoothing - for Heading on a stick axis (e.g. right stick left / right) that reacts while you lean forward / back. Off by default") + "," +
         (g_hOn && !headingNote().empty() ? note(headingNote()) + "," : std::string()) +
         // (the module's main switch: off = nothing is sent - neither you as a player nor the server list; page Online has the single parts)
         toggle("mod_online", "Online Services", modhost::onlineOn() || modhost::onlineListOn(), "Live server list with the riders, the Steam avatars of MXB-UI riders and sharing the server list - off: nothing is sent (page Online: the single parts)") + "," +
         choice("crash_reports", "Crash reports", modhost::crashReports(), {"Ask after a crash", "Send automatically", "Off"}, true,
                "Only crashes in which MXB-UI or MXB TrackTalk took part: an anonymous report (where it crashed, versions, the plugin's log - no names, no IP addresses) becomes a public issue on GitHub (dmkrtz/mxb-ui, label report: crash)") + "]}";
    return j + "]}";
}

// ---------------------------------------------------------------- MXB-UI entry points
namespace modhost {
void start(const Host& host, const Addresses& a, const char* dataDir, const char* savePath, bool reloaded) {
    H = host;
    life::g_quit = false;
    camhack::setAddresses((float*)a.cam0, (float*)a.cam1, (float*)a.lights, (float*)a.lightsEnd);
    scenecore::setPaths(dataDir, savePath);
    g_glcapFile = std::string(dataDir) + "\\glcap.txt";
    g_cfgIni = std::string(dataDir) + "\\config.ini";
    g_modSavePath = savePath ? savePath : "";
    headingmod::setSavePath(g_modSavePath); headingLoad(); headingApply(); headingPost();
    scenecore::start(reloaded);
    music::start(g_cfgIni, savePath, scenecore::module("music"));
    if (!reloaded) music::gameStart();
    if (scenecore::anyModule()) installHooks();
    graphics::settings(scenecore::module("graphics") ? "enabled=1&ao=0&bloom=0&menuAO=0&dof=1" : "enabled=0");   // depth of field only
    g_stopping = false;
    g_started = true;
    g_dirty = true;
    sceneButton();
}
void stop() {
    if (!g_started) return;
    g_stopping = true;   // (hot reload: the music keeps playing - no exit fade)
    gameExit();
    music::stop();
    g_started = false;
    life::g_quit = true;
    dimouse::setCapture(false);
    headingmod::configure(false, 0, 1, 0, 0);   // (the core ends: the axis is left alone)
    const ULONGLONG t0 = GetTickCount64();
    while ((life::g_running > 0 || life::g_inside > 0) && GetTickCount64() - t0 < 3000) Sleep(5);   // threads end, no hook running
    if (g_hooked) {
        graphics::release();
        skeleton::stopNativeAnimation();
        MH_DisableHook(MH_ALL_HOOKS);
        // No MH_Uninitialize: it frees the trampolines, and a game thread that is inside a hook at that moment (or returns
        // through a trampoline) would jump into freed memory - a rare, hard crash. The old core stays loaded anyway, so the
        // disabled hooks and their trampolines simply stay. (g_hooked stays true: stop() only runs when the core ends.)
    }
    logf("modules stopped (%d threads still running)", (int)life::g_running);
}
void swapFrame() { onSwap(); }
void pageReady() {
    {
        std::lock_guard<std::mutex> lk(g_postMx);
        for (auto& kv : g_keep) g_queue.push_back(kv.second);
    }
    music::pageReady();
}
// "heading	<key>	<value>" from the page (web/heading.js: a slider of Heading on Settings > Input): dz / lin / sp / sr
void headingFromPage(const char* s) {
    char k[8] = ""; int v = 0;
    if (!g_started || sscanf(s, "%7[a-z]	%d", k, &v) != 2) return;
    if (!strcmp(k, "dz")) { g_hDz = v < 0 ? 0 : v > 50 ? 50 : v; headingSave("dz", g_hDz); }
    else if (!strcmp(k, "lin")) { g_hLin = v < 0 ? 0 : v > 200 ? 200 : v; headingSave("lin", g_hLin); }
    else if (!strcmp(k, "sp")) { g_hSp = v < 0 ? 0 : v > 100 ? 100 : v; headingSave("sp", g_hSp); }
    else if (!strcmp(k, "sr")) { g_hSr = v < 0 ? 0 : v > 100 ? 100 : v; headingSave("sr", g_hSr); }
    else return;
    headingApply();
}
void musicState(const char* json) { if (g_started) { music::fromPage(json); g_dirty = true; } }
bool audible() { return g_started && music::audible(); }
void frame() {
    if (!g_started) return;
    scenecore::tick();
    std::vector<std::string> q;
    { std::lock_guard<std::mutex> lk(g_postMx); q.swap(g_queue); }
    for (auto& m : q) if (H.post) H.post(m.c_str());
    static ULONGLONG last = 0;   // the page shows live values (camera / sun text): describe again now and then
    if (GetTickCount64() - last > 500) { last = GetTickCount64(); g_dirty = true; }
}
// viewer with the camera module on: a line at the bottom explains the camera keys
static std::string g_top;
static void viewerHint() {
    const bool on = scenecore::module("camera") && !_stricmp(g_top.c_str(), "idd_viewer");
    server::broadcast("modhint", on ? "{\"type\":\"modhint\",\"lines\":["
        "\"Camhack enabled - finer camera than the game's mouse (saved as the main menu's view)\","
        "\"Ctrl+Shift + arrows: move   + / -: distance   Page Up / Down: height   wheel: turn   R: reset\","
        "\"Ctrl+Alt + arrows / + / -: sun   Pad: right stick turn, R3 + stick zoom / sideways, L3 + stick up / down   Button Scene / F8: all settings\"]}"
        : "{\"type\":\"modhint\",\"lines\":[]}", true);
}
void screen(const char* top) {
    if (!g_started) return;
    if (scenecore::anyModule()) logf("modules: screen %s", top ? top : "");
    g_top = top ? top : "";
    scenecore::onScreen(g_top); g_dirty = true;
    music::screen(top);
    viewerHint();
}
void track(bool on) { if (g_started) scenecore::onTrack(on); }
// the music plays in the menus only: away = on a server (connecting, pit, track) or on any track / in a replay
void musicAway(bool away) { if (g_started) music::track(away); }
// plugin API 5: SetSceneFocus (also while the module is off). The plugin gives the game's world coordinates; the smart camera and the depth of field
// work in the reference frame (glcap refFrame: x = the game's z, along the bike to the rear; z = the game's x)
void pluginFocus(bool on, float x, float y, float z, float radius, float height) { graphics::pluginFocus(on, z, y, x); if (g_started) scenecore::pluginFocus(on, z, y, x, radius, height); }
void focusArea(float l, float t, float r, float b) { scenecore::focusArea(l, t, r, b); }
void beforeClick(const char* dialog, const char* item) {
    if (!g_started || !dialog || !item) return;
    // old app.js SCENE_NEXT / bikes.js: the camera set handoff before the game switches the 3D menu
    if (!_stricmp(dialog, "exit_confirm") && !_stricmp(item, "id_yes")) gameExit();   // the game saves the profile on exit
    else if (!_stricmp(dialog, "main_menu") && !_stricmp(item, "ID_BIKE")) scenecore::prepare(1);
    else if (!_stricmp(dialog, "main_menu") && !_stricmp(item, "ID_HOME")) scenecore::prepare(2);
    else if (!_stricmp(dialog, "idd_viewer") && !_stricmp(item, "id_back")) scenecore::prepare(0);
    else if (!_stricmp(dialog, "idd_bikechoose2") && !_stricmp(item, "id_done")) scenecore::prepare(0);
    else if (!_stricmp(dialog, "idd_bikechoose") && !_stricmp(item, "id_done")) scenecore::prepare(0);
}
void escape() { if (g_started) scenecore::prepareBack(); }
void gameExit() {
    if (g_started && !g_stopping) music::gameExit();
    if (g_started && g_hooked) { logf("modules: game exits - camera values of the profile back"); scenecore::restoreGame(); } }
void field(const char* item) { if (g_started && item) { logf("modules: field %s", item); scenecore::focusField(item); } }
void fieldClosed(const char* item) { if (g_started && item) scenecore::fieldClosed(item); }
bool padStick(float x, float y, bool r3, bool l3) { return g_started && scenecore::padStick(x, y, r3, l3); }
void nativeUi(bool on) { graphics::nativeUi(on); }
bool input(bool real) {
    if (!g_started || !real) return false;
    g_lastInput = GetTickCount();
    if (scenecore::showcaseOn()) { scenecore::showcase(false, false); return true; }   // ends it - and does nothing else
    return false;
}
bool showcaseOn() { return g_started && scenecore::showcaseOn(); }
bool curtain() { return g_started && g_curtain && glcap::menu3dSeen(); }
bool curtainWanted() { return g_started && g_curtain; }   // (the core also draws it once the game opens its main menu - the 3D scene can be seen one frame before glcap knows it)   // (old overlay: black once the 3D menu is drawn)
void riderBack(bool on) { if (g_started) scenecore::riderBack(on); }
bool hotkey(int vk, bool ctrl, bool shift, bool alt, int wheel) {   // (overlay.cpp 200-236, 326-331)
    if (!g_started || !ctrl) return false;
    using namespace scenecore;
    if (wheel && shift && !alt) { if (!module("camera")) return false; orbit(wheel * 5.f, 0, 1, 0, 0); g_dirty = true; return true; }
    if (alt && !shift && module("scene")) {
        switch (vk) {
            case VK_UP: sun(3, 0, 1); break;
            case VK_DOWN: sun(-3, 0, 1); break;
            case VK_LEFT: sun(0, -10, 1); break;
            case VK_RIGHT: sun(0, 10, 1); break;
            case VK_OEM_PLUS: case VK_ADD: sun(0, 0, 1.1f); break;
            case VK_OEM_MINUS: case VK_SUBTRACT: sun(0, 0, 1 / 1.1f); break;
            default: return false;
        }
        g_dirty = true; return true;
    }
    if (shift && !alt && module("camera")) {
        switch (vk) {
            case VK_LEFT: orbit(0, 0, 1, 0.03f, 0); break;
            case VK_RIGHT: orbit(0, 0, 1, -0.03f, 0); break;
            case VK_UP: orbit(0, 0, 1, 0, -0.03f); break;
            case VK_DOWN: orbit(0, 0, 1, 0, 0.03f); break;
            case VK_OEM_PLUS: case VK_ADD: orbit(0, 0, 1 / 1.05f, 0, 0); break;
            case VK_OEM_MINUS: case VK_SUBTRACT: orbit(0, 0, 1.05f, 0, 0); break;
            case 'R': reset(true, true); break;
            case VK_PRIOR: orbit(0, 2.5f, 1, 0, 0); break;
            case VK_NEXT: orbit(0, -2.5f, 1, 0, 0); break;
            default: return false;
        }
        g_dirty = true; return true;
    }
    return false;
}
bool chatOn() { return scenecore::module("chat"); }
bool modsOn() { return scenecore::module("mods"); }
int crashReports() { const int v = g_cfgIni.empty() ? 0 : GetPrivateProfileIntA("crash", "reports", 0, g_cfgIni.c_str()); return v == 1 || v == 2 ? v : 0; }   // 0 ask, 1 send, 2 off
void setCrashReports(int v) { if (!g_cfgIni.empty()) WritePrivateProfileStringA("crash", "reports", std::to_string(v == 1 || v == 2 ? v : 0).c_str(), g_cfgIni.c_str()); g_dirty = true; }
// (kept in memory: mxbmods.h asks every frame - it read config.ini hundreds of times a second)
static int g_modsStyle = -1;
int modsStyle() { if (g_modsStyle < 0) g_modsStyle = g_cfgIni.empty() ? 0 : (GetPrivateProfileIntA("mods", "style", 0, g_cfgIni.c_str()) == 1 ? 1 : 0); return g_modsStyle; }   // 0 like the main menu, 1 a window
// welcome dialog (htmlui.cpp): the menu background - own one installed / index of the colour (kBgCode)
bool customBackground() { return scenecore::customMenuBackground(); }
int backgroundIndex() { const std::string b = scenecore::background(); for (int i = 0; i < 5; i++) if (!_stricmp(kBgCode[i], b.c_str())) return i; return 0; }
void setBackgroundIndex(int i) { if (i >= 0 && i < 5 && !scenecore::customMenuBackground()) { scenecore::setBackground(kBgCode[i]); g_dirty = true; } }
int chatValue(const char* key) { return chatGet(key); }
// the game's 10 auto chat messages (Settings > Misc; profile.ini of the active profile, keys autochat_01..10) as a JSON array (UTF-8)
// The game's chat key (Settings > Controls "Chat"): profiles\<lastprofile>\controls.txt, line "CTRL_CHAT KEY <DirectInput key code>"
// (default 20 = T). 0 = not on a keyboard key (a pad button or nothing).
int chatKeyDik() {
    char prof[128] = ""; GetPrivateProfileStringA("profile", "lastprofile", "", prof, sizeof prof, (g_modSavePath + "\\global.ini").c_str());
    FILE* f = fopen((g_modSavePath + "\\profiles\\" + prof + "\\controls.txt").c_str(), "r");
    if (!f) return 20;   // (no controls file yet: the game's default)
    char line[256]; int dik = 0; bool found = false;
    while (fgets(line, sizeof line, f)) {
        char kind[16] = ""; int code = 0;
        if (strncmp(line, "CTRL_CHAT ", 10) == 0) { found = true; if (sscanf(line + 10, "%15s %d", kind, &code) == 2 && strcmp(kind, "KEY") == 0) dik = code; break; }
    }
    fclose(f);
    return found ? dik : 20;
}
static int chatProfileStamp();   // (below: changes when profile.ini of the active profile was written - Settings left with Done)
std::string chatAutoJson() {
    // read again only after the profile was saved (or another profile became active), otherwise the texts read last
    static std::string cache; static int cacheStamp = -1;
    const int stamp = chatProfileStamp();
    if (stamp == cacheStamp && !cache.empty()) return cache;
    char prof[128] = "";
    GetPrivateProfileStringA("profile", "lastprofile", "", prof, sizeof prof, (g_modSavePath + "\\global.ini").c_str());
    const std::string ini = g_modSavePath + "\\profiles\\" + prof + "\\profile.ini";
    // the game's auto chat texts (Settings > Misc): profile.ini of the active profile (global.ini [profile] lastprofile), section
    // [autochat], keys autochat_01 .. autochat_10 = fields 1 .. 10 (checked in the game 2026-12-08: autochat_00 is not used)
    // (the game writes them when Settings is left with Done - checked 2026-12-08)
    auto read = [&](int n, char* v, int size) { char key[16]; snprintf(key, sizeof key, "autochat_%02d", n); GetPrivateProfileStringA("autochat", key, "", v, size, ini.c_str()); };
    const int first = 1;
    std::string j = "[";
    for (int i = 1; i <= 10; i++) {
        char v[256] = ""; read(first + i - 1, v, sizeof v);
        wchar_t w[256]; const int n = MultiByteToWideChar(1252, 0, v, -1, w, 256);
        char u[768]; WideCharToMultiByte(CP_UTF8, 0, w, n > 0 ? n : 1, u, sizeof u, nullptr, nullptr);
        std::string s; for (const char* c = u; *c; c++) { if (*c == '"' || *c == '\\') s += '\\'; if ((unsigned char)*c >= 32) s += *c; }
        j += std::string(i > 1 ? "," : "") + "\"" + s + "\"";
    }
    cache = j + "]"; cacheStamp = stamp;
    return cache;
}
void chatLog(int x, int y, int w, int h) { chatSet("logx", x); chatSet("logy", y); chatSet("logw", w); chatSet("logh", h); g_dirty = true; }
void chatTheme(const char* spec) {
    std::string name; int design = 2; int start[kChatKeyN]; bool has[kChatKeyN] = {};
    for (const char* p = spec; *p;) {
        const char* e = strchr(p, ';'); std::string kv(p, e ? e - p : strlen(p)); p = e ? e + 1 : p + strlen(p);
        const size_t eq = kv.find('='); if (eq == std::string::npos) continue;
        const std::string k = kv.substr(0, eq), v = kv.substr(eq + 1);
        if (k == "name") { for (char c : v) if (isalnum((unsigned char)c) || c == '-' || c == '_') name += c; }
        else if (k == "design") design = v == "classic" ? 1 : 2;
        else { const int i = chatIdx(k); if (i >= 0) { start[i] = atoi(v.c_str()); has[i] = true; } }
    }
    if (g_cfgIni.empty()) return;
    // first time per theme: the settings of before (one [chat] for all themes) go to the theme in use
    char probe[8] = "";
    if (!name.empty() && GetPrivateProfileSectionA("chat", probe, sizeof probe, g_cfgIni.c_str()) > 0) {
        std::vector<char> old(8192); const DWORD n = GetPrivateProfileSectionA("chat", old.data(), (DWORD)old.size(), g_cfgIni.c_str());
        for (const char* q = old.data(); q < old.data() + n && *q; q += strlen(q) + 1) {
            std::string kv = q; const size_t eq = kv.find('=');
            if (eq != std::string::npos) WritePrivateProfileStringA(chatSection(name).c_str(), kv.substr(0, eq).c_str(), kv.substr(eq + 1).c_str(), g_cfgIni.c_str());
        }
        WritePrivateProfileStringA("chat", nullptr, nullptr, g_cfgIni.c_str());
        logf("chat: settings moved to theme %s", name.c_str());
    }
    // remember what this theme says (for "Copy the chat design of")
    if (!name.empty()) {
        const std::string ss = "chatstart." + name;
        WritePrivateProfileStringA(ss.c_str(), nullptr, nullptr, g_cfgIni.c_str());
        WritePrivateProfileStringA(ss.c_str(), "design", design == 1 ? "1" : "2", g_cfgIni.c_str());
        for (int i = 0; i < kChatKeyN; i++) if (has[i]) { char b[16]; snprintf(b, sizeof b, "%d", start[i]); WritePrivateProfileStringA(ss.c_str(), kChatKeys[i].key, b, g_cfgIni.c_str()); }
    }
    g_chatTheme = name; g_chatThemeDesign = design;
    for (int i = 0; i < kChatKeyN; i++) { g_chatThemeHas[i] = has[i]; if (has[i]) g_chatThemeStart[i] = start[i]; }
    g_chatRead = false; g_chatCopyFrom = 0; g_chatVer++; g_dirty = true;
}
// the auto chat texts live in profile.ini of the active profile and change with every save of the settings: a changed file = new
// settings for the page (the quick chat slots that show auto chat texts)
static int chatProfileStamp() {
    static ULONGLONG next = 0; static int stamp = 0; static FILETIME last = {};
    const ULONGLONG now = GetTickCount64(); if (now < next || g_modSavePath.empty()) return stamp; next = now + 2000;
    char prof[128] = ""; GetPrivateProfileStringA("profile", "lastprofile", "", prof, sizeof prof, (g_modSavePath + "\\global.ini").c_str());
    WIN32_FILE_ATTRIBUTE_DATA a; if (GetFileAttributesExA((g_modSavePath + "\\profiles\\" + prof + "\\profile.ini").c_str(), GetFileExInfoStandard, &a) &&
        CompareFileTime(&a.ftLastWriteTime, &last) != 0) { last = a.ftLastWriteTime; stamp++; }
    return stamp;
}
int chatConfigVersion() { chatRead(); return g_chatVer + chatProfileStamp() * 1000 + (scenecore::module("chat") ? 0 : 100000); }
std::string chatConfigJson() {   // {"names":0,"avatars":1,...,"sysColor":"#ffd23f",...}
    chatRead();
    std::string j = "{";
    for (int i = 0; i < kChatKeyN; i++) j += std::string(i ? "," : "") + "\"" + kChatKeys[i].key + "\":" + std::to_string(chatGet(kChatKeys[i].key));
    auto col = [](int i) { return std::string(kChatColHex[i >= 0 && i < kChatColN ? i : 0]); };
    {   // quick chat: the texts of the 16 slots (auto chat n -> the game's text)
        std::string a = chatAutoJson();   // ["..",..] - pick element n
        std::vector<std::string> autos; { size_t p = 1; while (p < a.size() && a[p] == '"') { size_t e = p + 1; while (e < a.size() && !(a[e] == '"' && a[e - 1] != '\\')) e++; autos.push_back(a.substr(p + 1, e - p - 1)); p = e + 2; } }
        j += ",\"qcText\":[";
        const char* gkey[] = {"qu", "ql", "qr", "qd"};
        for (int g = 0; g < 4; g++) for (int d = 0; d < 4; d++) {
            char k[8]; snprintf(k, sizeof k, "%s%d", gkey[g], d);
            const int m = chatGet(k);
            std::string t = m >= kQcAuto0 && m < kQcMsgN ? (m - kQcAuto0 < (int)autos.size() ? autos[m - kQcAuto0] : "") : (m >= 0 && m < kQcMsgN ? esc(kQcMsg[m]) : "");
            j += std::string(g || d ? "," : "") + "\"" + t + "\"";
        }
        j += "]";
    }
    j += std::string(",\"designNow\":\"") + (chatDesign() == 1 ? "classic" : "modern") + "\"";
    j += ",\"sysColor\":\"" + col(chatGet("sys")) + "\",\"badColor\":\"" + col(chatGet("bad")) + "\",\"goodColor\":\"" + col(chatGet("good")) + "\"}";
    return j;
}
bool wantsFloat() { return g_started && (scenecore::anyModule() || scenecore::module("music")) && scenecore::group() >= 0; }
const char* describe() { g_desc = build(); g_dirty = false; return g_desc.c_str(); }
bool dirty() { return g_dirty || music::takeDirty(); }
static std::string jstr(const char* ev, const char* key) {
    std::string k = std::string("\"") + key + "\":\"";
    const char* p = strstr(ev, k.c_str()); if (!p) return "";
    p += k.size(); const char* e = strchr(p, '"'); return e ? std::string(p, e - p) : "";
}
static double jnum(const char* ev, const char* key, double def) {
    std::string k = std::string("\"") + key + "\":";
    const char* p = strstr(ev, k.c_str()); if (!p) return def;
    p += k.size(); if (!strncmp(p, "true", 4)) return 1; if (!strncmp(p, "false", 5)) return 0;
    return atof(p);
}
void event(const char* ev) {
    if (!g_started || !ev) return;
    const std::string type = jstr(ev, "type"), id = jstr(ev, "id");
    const double v = jnum(ev, "value", 0), dir = jnum(ev, "dir", 0);
    // steps: click = fine (1 deg, 0.01), right click / Shift+click = coarse (10 deg, 0.10); additive,
    // so the start value is always reached again (the old factors ended at 0.98x / 1.02x)
    const bool big = jnum(ev, "big", 0) != 0;
    const float sg = dir > 0 ? 1.f : -1.f;
    auto camNow = [](camhack::Orbit& o) { const int g = scenecore::group(); return g >= 0 && camhack::get(g == 1 ? 1 : 0, o); };
    using namespace scenecore;
    if (music::event(type, id, v, dir, big, jstr(ev, "value"))) { g_dirty = true; return; }   // page "Music"
    if (id.rfind("chat_", 0) == 0) {   // page "Chat"
        if (type == "set" && id == "chat_copyfrom") g_chatCopyFrom = (int)v;
        else if (type == "set" && id.size() > 11 && id.compare(id.size() - 6, 6, "weight") == 0) {   // chat_<p>weight: 0 normal, 1 italic, 2 bold, 3 bold italic
            const std::string p = id.substr(5, id.size() - 11);
            chatSet(p + "weight", ((int)v >> 1) & 1); chatSet(p + "ital", (int)v & 1);
        }
        else if (type == "press" && id == "chat_copy") { const auto known = chatKnownThemes(); if (g_chatCopyFrom >= 0 && g_chatCopyFrom < (int)known.size()) chatCopyFrom(known[g_chatCopyFrom]); }
        else if (type == "set") chatSet(id.substr(5), (int)v);
        else if (type == "step") {
            const std::string k = id.substr(5);
            const int st = (k == "nsize" || k == "msize" || k == "ssize" || k == "qcsize" || k == "pvsize") ? 5 : k == "qchold" ? 100 : k == "width" ? (big ? 100 : 20) : (k == "size" || k == "lh") ? 5 : k == "back" ? (big ? 25 : 5) : (k == "mx" || k == "my") ? (big ? 20 : 2) : (big ? 5 : 1);
            chatSet(k, chatGet(k.c_str()) + (dir > 0 ? st : -st));
        } else if (type == "press" && id == "chat_reset") chatResetAll();
        else if (type == "press" && id == "chat_logback") { for (const char* k : {"logx", "logy", "logw", "logh"}) chatSet(k, -9999); }
        g_dirty = true; return;
    }
    if (type == "set" && id == "mod_heading") { g_hOn = v != 0; headingSave("enabled", g_hOn); headingApply(); headingPost(); g_dirty = true; return; }
    if (type == "set" && id == "mod_chat") { setModule("chat", v != 0); g_chatVer++; g_dirty = true; return; }   // (no hooks needed)
    if (type == "set" && id == "online_on") { setOnlineOn(v != 0); return; }
    if (type == "set" && id == "mod_online") { setOnlineOn(v != 0); setOnlineListOn(v != 0); g_dirty = true; return; }   // (Features: the main switch - both parts)
    if (type == "set" && id == "online_list") { WritePrivateProfileStringA("online", "serverlist", v != 0 ? "1" : "0", g_cfgIni.c_str()); g_onList = v != 0 ? 1 : 0; logf("server list sharing %s", v != 0 ? "on" : "off"); g_dirty = true; return; }
    if (type == "set" && id == "online_vis") { WritePrivateProfileStringA("online", "visibility", v != 0 ? "1" : "0", g_cfgIni.c_str()); g_onVis = v != 0 ? 1 : 0; g_dirty = true; return; }
    if (type == "press" && id == "online_delete") { g_onlineDelete = true; setOnlineOn(false); onlineStatus("Deleting ..."); return; }   // (switched off too - else the next heartbeat sends again)
    if (type == "set" && id == "mod_mods") { setModule("mods", v != 0); g_dirty = true; return; }   // (no hooks needed; the core tells the page)
    if (type == "set" && id == "crash_reports") { setCrashReports((int)v); return; }
    if (type == "set" && id == "mods_style") { WritePrivateProfileStringA("mods", "style", v != 0 ? "1" : "0", g_cfgIni.c_str()); g_modsStyle = v != 0 ? 1 : 0; g_dirty = true; return; }   // (mxbmods.h tells the page)
    if (type == "set" && id == "mod_music") { setModule("music", v != 0); music::setOn(v != 0); g_dirty = true; return; }   // (no hooks needed)
    if (type == "set" && id.rfind("mod_", 0) == 0) {
        const bool on = v != 0;
        if (on) installHooks();
        setModule(id.substr(4).c_str(), on);
        viewerHint();
        sceneButton();
        if (id == "mod_graphics") graphics::settings(on ? "enabled=1&ao=0&bloom=0&menuAO=0&dof=1" : "enabled=0");   // depth of field only
    }
    // the old scene panel's steps (scene.js / index.html data-cam / data-sun)
    else if (type == "step" && id == "cam_rot") orbit(sg * (big ? 10.f : 1.f), 0, 1, 0, 0);
    else if (type == "step" && id == "cam_height") orbit(0, sg * (big ? 10.f : 1.f), 1, 0, 0);
    else if (type == "step" && id == "cam_dist") {
        camhack::Orbit o;
        if (camNow(o) && o.dist > 0.1f) { const float d = roundf((o.dist + sg * (big ? 0.5f : 0.05f)) * 100.f) / 100.f; if (d >= 0.8f) orbit(0, 0, d / o.dist, 0, 0); }
    }
    else if (type == "step" && id == "cam_x") orbit(0, 0, 1, sg * (big ? 0.1f : 0.01f), 0);
    else if (type == "step" && id == "cam_y") orbit(0, 0, 1, 0, sg * (big ? 0.1f : 0.01f));
    else if (type == "press" && id == "cam_reset") reset(true, false);
    else if (type == "press" && id == "cam_standard") resetStandard();
    else if (type == "press" && id.rfind("view_", 0) == 0) sceneFocusPublic(id.substr(5));
    else if (type == "set" && id == "cam_home") setAutoHome(kHome[(int)v % 5]);
    else if (type == "set" && id == "cam_idle") setShowcaseAuto(kIdle[(int)v % 5]);
    else if (type == "press" && id == "cam_showcase") showcase(true, false);
    else if (type == "press" && id == "cam_intro") sceneIntroAgain();
    else if (type == "step" && id == "dof_strength") {
        int k = GetPrivateProfileIntA("graphics", "dofStrength", 55, g_cfgIni.c_str()) + (dir > 0 ? 1 : -1) * (big ? 10 : 1);
        k = k < 5 ? 5 : k > 100 ? 100 : k;
        graphics::settings("dofStrength=" + std::to_string(k));
    }
    else if (type == "step" && id == "sun_height") sun(sg * (big ? 10.f : 1.f), 0, 1);
    else if (type == "step" && id == "sun_dir") sun(0, sg * (big ? 10.f : 1.f), 1);
    else if (type == "step" && id == "sun_k") {
        float el = 0, az = 0, k = 1;
        if (!sunValue(el, az, k) && camhack::sunFound()) k = camhack::sunInitial().strength;
        const float t = roundf((k + sg * (big ? 0.1f : 0.01f)) * 100.f) / 100.f;
        if (k > 0.001f && t >= 0.05f && t <= 5.f) sun(0, 0, t / k);
    }
    else if (type == "press" && id == "sun_reset") reset(false, true);
    else if (type == "set" && id == "bg") setBackground(kBgCode[(int)v % 5]);
    else if (type == "set" && id == "rider_hide") setRiderHidden(v != 0, true);
    else if (type == "set" && id == "rider_mode") setRiderWalkMode(v != 0);
    else if (type == "press" && id == "rider_out") setRiderHidden(true, true);
    else if (type == "press" && id == "rider_in") setRiderHidden(false, true);
    g_dirty = true;
}
}  // namespace modhost
