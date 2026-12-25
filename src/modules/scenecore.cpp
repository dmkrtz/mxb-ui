// Scene module core: the 3D menus' camera, sun and rider, taken over from the old UI (handoff 0.6.294, plugin.cpp)
// with as few changes as possible - see scene_old.inc. What the old core got from its HTTP server, overlay and
// config.ini comes from MXB-UI here (modhost.cpp): log, messages to the page, user input, curtain / vignette.
#include <windows.h>
#include <functional>
#include <cstdarg>
#include <cstdio>
#include <string>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <thread>
#include <map>
#include <vector>

#include "camhack.h"
#include "skeleton.h"
#include "focus_queue.h"
#include "graphics.h"
#include "showcase_rider.h"
#include "gamescan.h"
#include "glcap.h"
namespace dimouse { void noDeviceScan(bool on); }
#include "life.h"
#include "safemem.h"
#include "modglue.h"

// ---- what the old core provided around the scene code
static std::string g_dataDir;    // here: <save path>\mxb-ui\modules (config.ini, ui\scene.json)
static std::string g_savePath;   // Documents\PiBoSo\MX Bikes
static void musicOnTrack(bool) {}     // (music module: later)
static void musicGameStart() {}

static DWORD g_camTraceUntil = 0, g_camTraceFrom = 0;   // (test only: see tick())
static bool g_camTrace = false;
#include "scene_old.inc"
static bool sceneCameraBusy() { return !g_focusPart.empty() || g_focusBusy || g_partOrbiting || g_showcaseSet >= 0 || g_introRunning || g_plugRun; }

// ---- entry points for MXB-UI (modhost.cpp) - what the old core's Startup, overlay and HTTP routes did
namespace scenecore {
static std::string ini() { return g_dataDir + "\\config.ini"; }
// (test only: %LOCALAPPDATA%\MXBikesHtmlUI\scene-test.ini [test] nocurtain / camtrace / hiderider - kept apart from config.ini, which test runs restore)
static int testFlag(const char* key) {
    char la[MAX_PATH] = "";
    if (!GetEnvironmentVariableA("LOCALAPPDATA", la, sizeof la)) return 0;
    return GetPrivateProfileIntA("test", key, 0, (std::string(la) + "\\MXBikesHtmlUI\\scene-test.ini").c_str());
}
void setPaths(const std::string& dataDir, const std::string& savePath) {
    g_dataDir = dataDir; g_savePath = savePath;
    CreateDirectoryA(g_dataDir.c_str(), nullptr);
    CreateDirectoryA((g_dataDir + "\\ui").c_str(), nullptr);
}
// old Startup (plugin.cpp 2729-2775), scene part; modules default OFF in MXB-UI
void start(bool reloaded) {
    graphics::init(ini());
    loadScene();
    g_riderWalkMode = GetPrivateProfileIntA("scene", "riderwalk", 0, ini().c_str()) != 0;
    for (const Module& m : kModules) *m.on = GetPrivateProfileIntA("modules", m.key, 1, ini().c_str()) != 0;   // (all on until switched off)
    // A replacement OpenGL (Dirtworks RTX): the scene module (sun, menu background colour) breaks the menu's lighting (tested alone: scene on = wrong
    // light; camera and rider alone are fine). Off for this run (config.ini is not changed; [modules] replacement_ok=1 keeps it on).
    if (glcap::detectReplacedGl() && GetPrivateProfileIntA("modules", "replacement_ok", 0, ini().c_str()) == 0) {
        g_modScene = false;
        dimouse::noDeviceScan(true);   // (and no scan of the game's DirectInput devices, see dimouse.cpp)
        logf("modules: a replacement OpenGL (e.g. Dirtworks RTX) is loaded - scene module off for this run (camera and rider stay on)");
    }
    g_showcaseAuto = GetPrivateProfileIntA("scene", "showcase_auto", 15, ini().c_str());
    char bg[16] = "", hide[4] = "0";
    GetPrivateProfileStringA("scene", "background", "", bg, sizeof bg, ini().c_str());
    GetPrivateProfileStringA("scene", "hiderider", "0", hide, sizeof hide, ini().c_str());
    g_menuBg = bg;
    updateMenuBackground();
    if (testFlag("hiderider")) hide[0] = '1';   // (test only)
    g_hideRider = hide[0] == '1' && g_modRider;
    g_riderMenuHidden = hide[0] == '1';
    glcap::setFrameStart(frameStart);
    void startReset(); startReset();
    // (Windows on ARM: the scene is recognised through the game's swapped driver pointers - glcap::swapExt; if that finds
    // nothing, introSwing() lifts the curtain at once)
    const bool noScene = false;
    if (reloaded || !g_modCamera || noScene) g_introDone = true;   // (the start intro only at a real game start, module on)
    // (test only, scene-test.ini nocurtain=1: the intro runs, but the screen is not black before it - to see the menu scene early)
    g_camTrace = testFlag("camtrace") != 0;
    const bool noCurtain = testFlag("nocurtain") != 0;
    if (!reloaded && !noScene && (g_modCamera || g_modScene)) {      // game start: black until the menu looks right
        if (!noCurtain) setCurtainAll(true);
        g_introT0 = GetTickCount();
        logf("intro: start curtain on (camera module %d, scene module %d)", (int)g_modCamera, (int)g_modScene);
        life::spawn([] {
            const DWORD t0 = GetTickCount(); DWORD nextState = t0 + 5000; int lines = 0;
            while (!life::quitting() && overlay::curtainOn() && GetTickCount() - t0 < 45000) {
                Sleep(100);
                // diagnosis (a black intro on some starts): what the intro still waits for, every 5 s
                if (GetTickCount() >= nextState && lines < 6 && overlay::curtainOn()) { nextState += 5000; lines++; introStateLog("curtain still on"); }
            }
            if (overlay::curtainOn()) { introStateLog("curtain lifted by timeout (45 s)"); setCurtainAll(false); logf("start curtain lifted by timeout"); }
        });
    }
}
bool module(const char* key) { for (const Module& m : kModules) if (!strcmp(m.key, key)) return *m.on; return false; }
bool anyModule() { return g_modCamera || g_modScene || g_modRider || g_modGraphics; }
// route /api/modules (plugin.cpp 2392-2411), scene modules
void setModule(const char* key, bool on) {
    for (const Module& m : kModules) {
        if (strcmp(key, m.key)) continue;
        *m.on = on;
        WritePrivateProfileStringA("modules", m.key, on ? "1" : "0", ini().c_str());
        logf("module %s %s", m.key, on ? "on" : "off");
        if (m.on == &g_modScene) { updateMenuBackground(); if (on && g_hasSun) applySun(); if (!on && camhack::sunFound()) camhack::sunGlideTo(camhack::sunInitial()); }
        if (m.on == &g_modRider && !on) requestRiderWalk(false);
        if (m.on == &g_modRider && on && g_sceneGroup >= 0 && !g_inEvent) requestRiderWalk(showcaseRiderHidden(g_riderMenuHidden, g_sceneGroup, false), false);
        if (m.on == &g_modCamera && !on) { sceneShowcase(false); if (!g_focusPart.empty()) sceneFocus(""); for (int s = 0; s < 2; ++s) if (camhack::found(s)) camhack::glideTo(s, camhack::initial(s), 0.9f); }
        if (m.on == &g_modCamera && on) applyScene(kScreenGlide);
    }
}
void firstMainMenu();
void onScreen(const std::string& screen) { if (screen == "main_menu") { camhack::init(profileIni()); firstMainMenu(); } sceneOnScreen(screen); }
void onTrack(bool on) { sceneEvent(on); }
void prepare(int to) { if (g_modCamera || g_modScene) scenePrepare(to); }
void prepareBack() { if (g_modCamera || g_modScene) scenePrepareBack(); }
bool showcaseOn() { return sceneShowcaseOn(); }
void pluginFocus(bool on, float x, float y, float z, float radius, float height) { scenePluginFocus(on, x, y, z, radius, height); }   // plugin API 5
void focusArea(float l, float t, float r, float b) { scenePluginArea(l, t, r, b); }
void showcase(bool on, bool closeup) { g_showcaseQuick = closeup; sceneShowcase(on); }
// bike selection: a field was opened / changed -> its part (old bikes.js FIELD_PART + GROUPS)
std::string partOfField(const std::string& item) {
    static const std::map<std::string, std::string> kPart = {
        {"id_curgogglespaint", "goggles"}, {"ID_CURGLOVESPAINT", "gloves"}, {"id_curboots", "boots"}, {"ID_CURBOOTSPAINT", "boots"},
        {"ID_CURPROTECTION", "protection"}, {"ID_CURPROTECTIONPAINT", "protection"}, {"ID_cursuitpaint", "gear"},
        // (Rider Font: no move)
        {"ID_CURBIKEFONT", "bikefont"}, {"ID_CURTYRES", "tyres"},
        {"ID_CURCLASS", "bike"}, {"id_curbike", "bike"}, {"id_curpaint", "bike"},
        {"id_currider", "rider"}, {"id_curridingstyle", "rider"},
        {"ID_curhelmet", "helmet"}, {"id_curhelmetpaint", "helmet"}, {"ID_CURHELMETCAM", "helmet"}};
    for (auto& kv : kPart) if (!_stricmp(kv.first.c_str(), item.c_str())) return kv.second;
    return "";
}
static std::atomic<DWORD> g_fieldAt{0};
void focusField(const std::string& item) {
    if (!g_modCamera || g_sceneGroup != 1) return;
    const std::string part = partOfField(item);
    if (part.empty()) return;
    g_fieldAt = GetTickCount();
    if (part != g_focusPart) sceneFocus(part);
}
// a dropdown of the bike selection closed (picked or cancelled): the camera goes back to the own view
//
void fieldClosed(const std::string& item) {
    if (!g_modCamera || g_sceneGroup != 1 || g_focusPart.empty()) return;
    logf("smartcam: field %s closed - back to the own view", item.c_str());
    sceneFocus("");
}
// Bike selection and viewer: the right stick moves the camera: stick = orbit, R3 held + up / down
// = zoom, R3 + left / right = move sideways, L3 held + up / down = move up / down. Around a part (smart camera) it turns
// around that part like a mouse drag (R3 + up / down = closer / further). A stick move counts like a drag: the view
// becomes the menu's own view.
bool padStick(float x, float y, bool r3, bool l3) {
    if (!g_modCamera || (g_sceneGroup != 1 && g_sceneGroup != 2)) return false;
    static LARGE_INTEGER f{}, prev{};
    LARGE_INTEGER t;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    float dt = prev.QuadPart ? float(t.QuadPart - prev.QuadPart) / f.QuadPart : 0.f;
    prev = t;
    if (dt > 0.1f) dt = 0.1f;
    auto curve = [](float v) { const float d = 0.2f; if (fabsf(v) < d) return 0.f; const float s = (fabsf(v) - d) / (1 - d); return v < 0 ? -s * s : s * s; };
    x = curve(x); y = curve(y);
    if (x == 0 && y == 0) return true;
    if ((g_sceneGroup == 1 && !g_focusPart.empty()) || g_plugRun) {   // around a part (or a plugin's point, API 5): as if the mouse dragged / the wheel turned
        if (g_focusBusy) return true;
        static float ax = 0, ay = 0, aw = 0;
        if (r3) aw += y * 790.f * dt;                 // full up: about half the distance per second
        else { ax += x * 360.f * dt; ay -= y * 250.f * dt; }   // 0.25 deg / 0.2 deg per "pixel": ~90 / 50 deg per second
        const long dx = (long)ax, dy = (long)ay, w = (long)aw;
        ax -= dx; ay -= dy; aw -= w;
        if (dx || dy || w) { dimouse::inject(dx, dy, w); overlay::padMoved(); }
        return true;
    }
    if (sceneCameraBusy()) return true;
    const int set = setOf(g_sceneGroup);
    camhack::Orbit o;
    if (!camhack::found(set) || camhack::gliding(set) || !camhack::get(set, o)) return true;
    if (l3) o.sy += y * 0.8f * dt;   // up = up
    else if (r3) {
        o.dist = (std::min)(15.f, (std::max)(0.8f, o.dist * expf(-y * 1.2f * dt)));   // up = closer
        o.sx += x * 0.8f * dt;
    } else {
        o.ax += x * 90.f * dt;
        o.ay = (std::min)(85.f, (std::max)(-10.f, o.ay - y * 45.f * dt));
    }
    camhack::snap(set, o);
    overlay::padMoved();
    return true;
}
static int g_autoHome = -1;
int autoHome() { if (g_autoHome < 0) g_autoHome = GetPrivateProfileIntA("smartcam", "autohome", 5, ini().c_str()); return g_autoHome; }
void setAutoHome(int s) { g_autoHome = s; WritePrivateProfileStringA("smartcam", "autohome", std::to_string(s).c_str(), ini().c_str()); }
int showcaseAuto() { return g_showcaseAuto; }
void setShowcaseAuto(int s) { g_showcaseAuto = s; WritePrivateProfileStringA("scene", "showcase_auto", std::to_string(s).c_str(), ini().c_str()); }
bool riderHidden() { return g_riderMenuHidden; }
bool riderWalkMode() { return g_riderWalkMode; }
void setRiderWalkMode(bool on) { g_riderWalkMode = on; WritePrivateProfileStringA("scene", "riderwalk", on ? "1" : "0", ini().c_str()); }
// route /api/scene/rider?hide= (plugin.cpp 2257-2265)
void setRiderHidden(bool hidden, bool animate) {
    if (animate) { glcap::setFrameStart(frameStart); riderWalk(hidden); return; }
    g_riderMenuHidden = hidden;
    g_hideRider = !g_inEvent && g_sceneGroup != 1 && g_riderMenuHidden;
    WritePrivateProfileStringA("scene", "hiderider", g_riderMenuHidden ? "1" : "0", ini().c_str());
    publishRiderState();
}
std::string background() { return g_menuBg; }
bool customMenuBackground() { return ::customMenuBackground(); }   // (scene_old.inc: own menu background installed)
// route /api/scene/background (plugin.cpp 2271-2280)
void setBackground(const std::string& rrggbb) {
    std::string c = rrggbb;
    if (c.size() != 6 || c.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) c.clear();
    g_menuBg = c;
    WritePrivateProfileStringA("scene", "background", c.c_str(), ini().c_str());
    updateMenuBackground();
}
// Scene panel buttons (routes /api/scene/cam, /sun, /reset)
void orbit(float dax, float day, float distFactor, float dsx, float dsy) { sceneOrbit(dax, day, distFactor, dsx, dsy); }
void sun(float del, float daz, float k) { sceneSun(del, daz, k); }
void reset(bool cam, bool sunToo) { sceneResetPart(cam, sunToo); }
bool sunValue(float& el, float& az, float& k) { if (!g_hasSun) return false; el = g_sunVal.el; az = g_sunVal.az; k = g_sunVal.strength; return true; }
int group() { return g_sceneGroup; }
// every frame (game thread, from the frame hook)
void tick() {
    // (test only, scene-test.ini camtrace=1: for 3 s after a screen change every frame's camera values and the view are logged)
    if ((int)(g_camTraceUntil - GetTickCount()) > 0) {
        float v0[5] = {}, v1[5] = {}, ee[3] = {}, ff[3] = {};
        camhack::Orbit o;
        if (camhack::get(0, o)) { v0[0] = o.dist; v0[1] = o.ax; v0[2] = o.ay; v0[3] = o.sx; v0[4] = o.sy; }
        if (camhack::get(1, o)) { v1[0] = o.dist; v1[1] = o.ax; v1[2] = o.ay; v1[3] = o.sx; v1[4] = o.sy; }
        const bool view = glcap::sceneView(ee, ff, nullptr);
        logf("camtrace t=%u grp=%d | set0 %.3f %.2f %.2f %.3f %.3f gl%d | set1 %.3f %.2f %.2f %.3f %.3f gl%d | view%d eye %.3f %.3f %.3f fwd %.3f %.3f %.3f",
             (unsigned)(GetTickCount() - g_camTraceFrom), (int)g_sceneGroup, v0[0], v0[1], v0[2], v0[3], v0[4], (int)camhack::gliding(0),
             v1[0], v1[1], v1[2], v1[3], v1[4], (int)camhack::gliding(1), (int)view, ee[0], ee[1], ee[2], ff[0], ff[1], ff[2]);
    }
    // profile modify open in the main menu -> the camera on the rider's back (old pages.js: riderback on / off)
    // (route /api/scene/riderback; the dialog is passed in by modhost)
    // auto home (old bikes.js armHome): back to the own view after n idle seconds, not while circling a part / busy
    const int secs = autoHome();
    if (secs > 0 && g_modCamera && g_sceneGroup == 1 && !g_focusPart.empty() && !g_focusBusy && !g_partOrbiting) {
        const DWORD idle = GetTickCount() - (std::max)((DWORD)overlay::lastUserInput(), (DWORD)g_fieldAt);
        if (idle > (DWORD)secs * 1000) sceneFocus("");
    }
}
// Profile > Modify: the camera on the rider's back - switched off for now (does not work right, the
// handlebar disappeared with it; TODO). The old code stays in scene_old.inc (sceneRiderBack).
void riderBack(bool) {}
// The game's standard menu views (a fresh profile: profile.ini [ui] home_camera* / home_camera2*)
static const camhack::Orbit kStandard[2] = { {2.75f, -30.f, 10.f, -0.2f, 0.f}, {3.3f, -40.f, 5.f, 0.f, 0.f} };
// All menus back to the game's standard views: own views forgotten, the profile keeps the standard
void resetStandard() {
    if (g_sceneGroup >= 0 && !g_focusPart.empty()) sceneFocus("");
    {
        std::lock_guard<std::mutex> lk(g_sceneMx);
        for (int i = 0; i < kGroups; ++i) { const int keep = g_scene[i].set; g_scene[i] = ScenePos(); g_scene[i].set = keep; }
    }
    saveScene();
    for (int s = 0; s < 2; ++s) {
        camhack::setInitial(s, kStandard[s]);
        if (camhack::found(s)) { if (g_sceneGroup >= 0 && setOf(g_sceneGroup) == s) camhack::glideTo(s, kStandard[s], 0.9f); else camhack::snap(s, kStandard[s]); }
    }
    logf("scene: camera views reset to the game's standard");
}
// Before the game saves the profile (exit, module off, core stop): the values the profile had, not ours - the
// game writes the current camera into profile.ini, and an intro / showcase / own view must not end up there.
void restoreGame() {
    camhack::restoreFinal();   // (and nothing of ours writes over them any more: the showcase, the intro, a part's or a plugin's orbit may still be running)
}
static bool g_resetPending = false;
void startReset() {   // once after the update: earlier versions could leave far-away views in the profile
    g_resetPending = g_modCamera && GetPrivateProfileIntA("smartcam", "standard_v1", 0, ini().c_str()) == 0;
}
void firstMainMenu() {
    if (!g_resetPending) return;
    g_resetPending = false;
    resetStandard();
    WritePrivateProfileStringA("smartcam", "standard_v1", "1", ini().c_str());
}
}  // namespace scenecore
// Scene panel: preset views / parts (route /api/scene/focus) and the start intro again (route /api/scene/intro)
void sceneFocusPublic(const std::string& part) { if (g_modCamera) sceneFocus(part); }
void sceneIntroAgain() {
    if (!g_modCamera || g_sceneGroup != 0 || g_introRunning) return;
    sceneShowcase(false);
    g_introRunning = true;
    setCurtainAll(true);
    g_introDone = false;
    introSwing();
}
