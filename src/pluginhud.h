// Live status floats of other plugins over the game (first user: MXB TrackTalk's "TrackTalk" card).
// A plugin calls the core's export MXBUI_PluginHud(id, json) (found with GetProcAddress, like MXBUI_KeysBusy) a few times a
// second while its state changes, at least every 2 s while it wants to be seen; the return value says whether MXB-UI draws
// it (1) - then the plugin draws nothing of its own - or not (0: MXB-UI's HTML layer is off / failed, or htmlui.ini
// plugin_huds=0), then the plugin draws its own. web/pluginhud.js renders the card in the active theme (base.css
// #mx-pluginhud: the theme's panel colours, rounding, shadow, accent). A card that is not refreshed for 3 s disappears.
// JSON (UTF-8, < 16 KB): {"visible":true,"title":"Proximity Chat","icon":"mic","badge":{"text":"ON","tone":"on|warn|off"},
//   "slider":{"label":"Voice range","value":50,"min":10,"max":300,"unit":"m"},
//   "key":{"key":"V","text":"Hold to talk","active":false,"icon":""}, "rows":[{"icon":"speaker","text":"#57 Name"}],
//   "hint":"F7 hide  +/- range"}
// Included by htmlui.cpp after online.h (uses PostJs, U2W, RidePage, g_lastPage, Log).
#pragma once
#include <map>
#include <mutex>
#include <atomic>
#include <string>

namespace pluginhud {

struct Hud { std::string json; ULONGLONG at = 0; bool visible = false, changed = false; };
static std::mutex s_mx;
static std::map<std::string, Hud> s_huds;
static std::atomic<bool> s_canDraw{false};   // MXB-UI can draw floats now (set every frame)
static std::atomic<bool> s_hidden{false};    // a plugin asked for the HUDs to be hidden (MXBUI_HideHuds, the event Local\MXB_HideHuds)
static std::atomic<bool> s_cover{false};     // MXB-UI shows a full view over the game (TAB player view, F8 window): plugins hide their own

// any thread
static int Set(const char* id, const char* json) {
    if (!id || !json) return 0;
    const size_t n = strlen(id); if (n < 1 || n > 32) return 0;
    for (size_t i = 0; i < n; i++) { const char c = id[i]; if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return 0; }
    const size_t len = strnlen(json, 16384); if (len >= 16384 || json[0] != '{') return 0;
    std::lock_guard<std::mutex> g(s_mx);
    Hud& h = s_huds[id];
    const bool vis = strstr(json, "\"visible\":true") != nullptr;
    if (h.json.size() != len || memcmp(h.json.data(), json, len)) { h.json.assign(json, len); h.changed = true; }
    h.visible = vis; h.at = GetTickCount64();
    return s_canDraw ? 1 : s_cover ? 2 : 0;   // 2: draw nothing now (MXB-UI covers the screen), 0: draw your own
}
static void Esc(std::string& o, const std::string& s) {
    o += '"';
    for (unsigned char c : s) { if (c == '"' || c == '\\') { o += '\\'; o += (char)c; } else if (c < 0x20) { char t[8]; snprintf(t, sizeof t, "\\u%04x", c); o += t; } else o += (char)c; }
    o += '"';
}
// game thread, once per frame: host state, expired cards, changes to the page
// host: MXB-UI may draw cards now (plugin_huds on, HTML layer up, on the track); data: the page gets the cards anyway (on the
// track) - the TAB view's voice range ring needs them also when the plugin draws its card itself (plugin_huds=0)
static void Frame(bool host, bool data, bool pageReady, bool cover) {
    static bool hostWas = false, dataWas = false;
    {   // another plugin hides all plugin HUDs (the named event of MXBUI_HideHuds, e.g. a drone view): like a cover - nothing is drawn, the cards come back by themselves
        static ULONGLONG at = 0; static bool hiddenWas = false;
        const ULONGLONG t = GetTickCount64();
        if (t - at >= 100) {   // (10 times a second is enough)
            at = t; const bool hid = MXBUI_HudsHidden() != 0;
            if (hid != hiddenWas) { hiddenWas = hid; s_hidden = hid; Log("%s", hid ? "HUDs hidden by a plugin" : "HUDs shown again"); }
        }
    }
    if (s_hidden) { host = false; data = false; cover = true; }
    s_canDraw = host; s_cover = cover;
    std::vector<std::string> out;
    {
        const ULONGLONG now = GetTickCount64();
        std::lock_guard<std::mutex> g(s_mx);
        if (host != hostWas || data != dataWas) for (auto& kv : s_huds) kv.second.changed = true;   // (again, with the new "draw")
        for (auto it = s_huds.begin(); it != s_huds.end();) {
            Hud& h = it->second;
            const bool gone = now - h.at > 3000;   // the plugin stopped (or left the track)
            if ((gone || !data) && pageReady && (dataWas || gone)) { std::string j = "{\"type\":\"pluginhud\",\"id\":"; Esc(j, it->first); j += ",\"hud\":\"\"}"; out.push_back(j); }
            if (gone) { it = s_huds.erase(it); continue; }
            if (h.changed && data && pageReady) {
                std::string j = "{\"type\":\"pluginhud\",\"id\":"; Esc(j, it->first); j += ",\"draw\":"; j += host ? "true" : "false"; j += ",\"hud\":"; Esc(j, h.json); j += "}";
                out.push_back(j); h.changed = false;
            }
            if (!data) h.changed = true;
            ++it;
        }
    }
    hostWas = host; dataWas = data;
    for (auto& j : out) PostJs(U2W(j).c_str());
}
static void PageReady() { std::lock_guard<std::mutex> g(s_mx); for (auto& kv : s_huds) kv.second.changed = true; }
// a card wants to be seen (fresh and visible) - the HTML layer is shown for it while riding
static bool Visible() {
    if (!s_canDraw) return false;
    const ULONGLONG now = GetTickCount64();
    std::lock_guard<std::mutex> g(s_mx);
    for (auto& kv : s_huds) if (kv.second.visible && now - kv.second.at <= 3000) return true;
    return false;
}

}  // namespace pluginhud
