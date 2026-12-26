// ===== taken over from the old UI (handoff 0.6.294, src/plugin.cpp lines 245-527, 556-566, 798-2103): scene part =====
// ---------- scene placement ----------
// Where the game's 3D scene (bike + rider) sits on screen in our menus, as a
// move/zoom on top of the game's own camera (glcap::setShift). It belongs to
// the UI layout, so it is stored with the UI: <ui>\scene.json, one entry per
// group of native screens. Ctrl+Shift+arrows / + / - adjust the current one.
struct ScenePos {
    float x = 0, y = 0, zoom = 1;     // screen move / scale of the 3D view (projection)
    bool hasCam = false;              // our values for the game's own menu camera
    camhack::Orbit cam;
    int set = -1;                     // which of the game's camera sets this screen uses
};
static const float kReceiverScale = 1.f;   // (a larger shadow ground piece flickered: off)
static const float kScreenGlide = 0.5f;    // seconds for the camera move between menus (ease-out: starts at once)
static const float kSunMinElevation = 30.f; // lower: the shadow outgrows the game's shadow map
// Camera per screen group; the viewer shares the main menu's camera set but
// keeps its own position.
static const char* kSceneGroups[] = {"menu", "bikes", "viewer"};
static const int kGroups = 3;
static ScenePos g_scene[kGroups];
// One sun for all menus (anything but a loaded track).
static bool g_hasSun = false;
static camhack::Sun g_sunVal;
static std::atomic<bool> g_inEvent{false};
static std::mutex g_sceneMx;
static std::atomic<int> g_sceneGroup{-1};   // active group (-1: none)
static std::atomic<bool> g_setProbe{false};

static int sceneGroupOf(const std::string& screen) {
    if (screen == "main_menu" || screen == "exit_confirm") return 0;
    // (profiles, best laps, replays: the same 3D scene as the main menu behind them)
    if (screen == "idd_profiles" || screen == "idd_profilemodify" || screen == "idd_profiledeleteconfirm" ||
        screen == "idd_bestlaps" || screen == "idd_export_save" || screen == "idd_export_overwrite" ||
        screen == "idd_viewreplays" || screen == "idd_confirm_replay_delete") return 0;
    if (screen == "idd_bikechoose" || screen == "idd_bikechoose2" || screen == "idd_bikeinfo") return 1;
    if (screen == "idd_viewer") return 2;
    return -1;
}
static int defaultSet(int g) { return g == 1 ? 1 : 0; }
static std::string sceneFile() { return g_dataDir + "\\ui\\scene.json"; }
static float jsonNum(const std::string& s, size_t from, size_t to, const char* key, float def) {
    const std::string k = std::string("\"") + key + "\"";
    size_t p = s.find(k, from);
    if (p == std::string::npos || p > to) return def;
    p = s.find(':', p);
    return p == std::string::npos ? def : (float)atof(s.c_str() + p + 1);
}
static void loadScene() {
    std::string s;
    if (FILE* f = fopen(sceneFile().c_str(), "rb")) {
        char b[4096]; size_t n;
        while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n);
        fclose(f);
    }
    std::lock_guard<std::mutex> lk(g_sceneMx);
    for (int i = 0; i < kGroups; ++i) {
        size_t a = s.find(std::string("\"") + kSceneGroups[i] + "\"");
        if (a == std::string::npos) continue;
        size_t e = s.find('}', a);
        ScenePos& p = g_scene[i];
        p.x = 0; p.y = 0; p.zoom = 1;   // (picture shift retired; old values are dropped on the next save)
        p.set = (int)jsonNum(s, a, e, "set", -1);
        p.cam.dist = jsonNum(s, a, e, "dist", -1);
        p.cam.ax = jsonNum(s, a, e, "ax", 0);
        p.cam.ay = jsonNum(s, a, e, "ay", 5);
        p.cam.sx = jsonNum(s, a, e, "sx", 0);
        p.cam.sy = jsonNum(s, a, e, "sy", 0);
        p.hasCam = p.cam.dist > 0.3f && p.set >= 0;
        // (older files kept the sun in the menu entry)
        if (!g_hasSun && jsonNum(s, a, e, "sun_k", -1) > 0) {
            g_sunVal = camhack::Sun{jsonNum(s, a, e, "sun_el", 60), jsonNum(s, a, e, "sun_az", 0), jsonNum(s, a, e, "sun_k", 1)};
            g_hasSun = true;
        }
    }
    size_t a = s.find("\"sun\"");
    if (a != std::string::npos) {
        size_t e = s.find('}', a);
        // MXB-UI: an empty "sun": {} is the game's sun (the old default k = 1 turned it into an own sun at 60 / 0 degrees)
        const float k = jsonNum(s, a, e, "k", -1);
        g_hasSun = k > 0;
        if (g_hasSun) g_sunVal = camhack::Sun{jsonNum(s, a, e, "el", 60), jsonNum(s, a, e, "az", 0), k};
    }
    if (g_sunVal.el < kSunMinElevation) g_sunVal.el = kSunMinElevation;
    logf("scene: menu cam %d, bikes cam %d, viewer cam %d, sun %d", g_scene[0].hasCam, g_scene[1].hasCam, g_scene[2].hasCam, g_hasSun);
}
static std::string sceneJson() {
    std::lock_guard<std::mutex> lk(g_sceneMx);
    std::string o = "{\n";
    for (int i = 0; i < kGroups; ++i) {
        const ScenePos& p = g_scene[i];
        char b[400];
        if (p.hasCam)
            snprintf(b, sizeof b, "  \"%s\": {\"x\": %.3f, \"y\": %.3f, \"zoom\": %.3f, \"set\": %d, \"dist\": %.3f, \"ax\": %.2f, \"ay\": %.2f, \"sx\": %.3f, \"sy\": %.3f},\n",
                     kSceneGroups[i], p.x, p.y, p.zoom, p.set, p.cam.dist, p.cam.ax, p.cam.ay, p.cam.sx, p.cam.sy);
        else
            snprintf(b, sizeof b, "  \"%s\": {\"x\": %.3f, \"y\": %.3f, \"zoom\": %.3f},\n", kSceneGroups[i], p.x, p.y, p.zoom);
        o += b;
    }
    char b[160];
    if (g_hasSun) snprintf(b, sizeof b, "  \"sun\": {\"el\": %.1f, \"az\": %.1f, \"k\": %.2f}\n", g_sunVal.el, g_sunVal.az, g_sunVal.strength);
    else snprintf(b, sizeof b, "  \"sun\": {}\n");
    return o + b + "}\n";
}
static void saveScene() {
    const std::string s = sceneJson();
    if (FILE* f = fopen(sceneFile().c_str(), "wb")) { fwrite(s.data(), 1, s.size(), f); fclose(f); }
}

// The active profile's profile.ini (camera values the game started with).
static std::string profileIni() {
    char prof[128] = "";
    GetPrivateProfileStringA("profile", "lastprofile", "", prof, sizeof prof, (g_savePath + "\\global.ini").c_str());
    return g_savePath + "\\profiles\\" + prof + "\\profile.ini";
}
static std::mutex g_camhackMx;
static void ensureCamhack() {
    std::lock_guard<std::mutex> lk(g_camhackMx);
    static bool tried = false;
    if (tried) return;
    tried = true;
    logf("camhack: %d camera set(s) found", camhack::init(profileIni()));
}
static void applyScene(float camSeconds);
static void trackOwnView();
static void showcaseIdleCheck(int g);
// The memory searches take a moment: never on the game's thread.
static void findInBackground() {
    static std::atomic<bool> started{false};
    if (started.exchange(true)) return;
    life::spawn([] {
        ensureCamhack();
        trackOwnView();
        for (int i = 0; i < 50 && !camhack::sunFound(); ++i) {   // the sun is known once a 3D frame was drawn
            float d[3], c[3];
            if (glcap::sunSeen(d, c)) camhack::sunFind(d, c);
            if (!camhack::sunFound()) Sleep(100);
        }
        applyScene(0);
    });
}
static bool ensureSun() {
    if (camhack::sunFound() || camhack::sunUseKnown()) return true;
    findInBackground();
    return false;
}

// ---- modules: optional parts of the UI, switched in the Modules panel (config.ini [modules]) ----
// camera   smart camera: intro swing, idle showcase orbit, part cameras in the bike menu
// scene    menu background colour and our sun
// rider    rider walking out / in and hiding him in the menus
// graphics post effects (graphics.cpp)
// music    the music player (own files); spotify / youtube: those sources
struct Module { const char* key; std::atomic<bool>* on; };
static std::atomic<bool> g_modCamera{true}, g_modScene{true}, g_modRider{true}, g_modGraphics{true},
                         g_modMusic{true}, g_modSpotify{true}, g_modYoutube{true}, g_modChat{true}, g_modMods{true};
static const Module kModules[] = {{"camera", &g_modCamera}, {"scene", &g_modScene}, {"rider", &g_modRider}, {"graphics", &g_modGraphics},
                                  {"music", &g_modMusic}, {"spotify", &g_modSpotify}, {"youtube", &g_modYoutube}, {"chat", &g_modChat},
                                  {"mods", &g_modMods}};
// The sun: ours in every menu, the game's own on a track.
static void applySun() {
    camhack::sunHackOff(glcap::replacedGl());   // Dirtworks RTX etc.: the game's own sun stays untouched
    if (!g_modScene || camhack::sunHackIsOff()) return;   // (module off: the game's own sun)
    static bool changed = false;   // we wrote the sun (and must give it back)
    if (g_inEvent) { changed = false; return; }   // the track brings its own sun
    if (g_hasSun) {
        if (!ensureSun()) return;
        if (!changed) camhack::sunSnap(g_sunVal);   // the first time: at once (no visible move)
        else camhack::sunGlideTo(g_sunVal);
        changed = true;
    } else if (changed) {
        camhack::sunGlideTo(camhack::sunInitial());
        changed = false;
    }
}
static bool sceneCameraBusy();   // MXB-UI: the smart camera / showcase / intro drive the camera right now (defined below)
static void applyScene(float camSeconds) {
    std::lock_guard<std::mutex> lk(g_sceneMx);
    applySun();
    const int g = g_sceneGroup;
    if (g < 0) {
        glcap::setTarget(0, 0, 1, nullptr);
        glcap::setReceiverScale(1);
        return;
    }
    const ScenePos& p = g_scene[g];
    // (no shift / zoom of the picture any more: it broke the game's shadows and
    // light; the game's own camera does all of it)
    glcap::setTarget(0, 0, 1, nullptr);
    glcap::setReceiverScale(g == 2 ? 1.f : kReceiverScale);   // (viewer: the game's own look)
    if (p.hasCam && p.set >= 0) camhack::glideTo(p.set, p.cam, camSeconds);
    // MXB-UI: no own view yet -> the game's standard view of this menu (after the handoff from the other camera set
    // the camera would otherwise stay where the previous menu looked from - the bike far away)
    else if (g_modCamera && !sceneCameraBusy()) { const int ds = p.set >= 0 ? p.set : defaultSet(g); if (camhack::found(ds) && camhack::initial(ds).dist > 0.3f) camhack::glideTo(ds, camhack::initial(ds), camSeconds); }
}
static int setOf(int g) {   // the camera set a screen group uses (probed, else the usual one)
    std::lock_guard<std::mutex> lk(g_sceneMx);
    return g_scene[g].set >= 0 ? g_scene[g].set : defaultSet(g);
}
// plugin callbacks: a track is loaded / unloaded.
// Scene panel: hide the rider in the menus (bones shrunk to 0 every frame).
static std::atomic<bool> g_hideRider{false};
static std::atomic<bool> g_riderMenuHidden{false}; // user preference, independent of the mandatory Bike-menu entrance
static std::atomic<bool> g_riderParked{false}; // completed exit remains physically offscreen until an entrance starts
static std::atomic<DWORD> g_parkedAt{0};       // (when - see frameStart: the mounted models follow the parked rig only once the game updates the live rig)
// MXB-UI: how the rider goes / comes: false = he just disappears / appears (default), true = he walks out / in
// (experimental) -; config.ini [scene] riderwalk
static std::atomic<bool> g_riderWalkMode{false};
static std::atomic<int> g_walk{0};   // a walk running: +1 out, -1 in
static std::atomic<bool> g_walkReady{false}, g_walkDesired{false};
static std::atomic<bool> g_showcaseRiderOverride{false};
static std::atomic<DWORD> g_menuSince{0};
static std::atomic<bool> g_plugWant{false}, g_plugRun{false};   // plugin API 5 (scenePluginFocus): a plugin has the camera
// The rider walks out of the picture (then he's hidden) or back in. The game's
// pose stays (no walking animation of its own): he moves, with a little bob.
void riderWalkImpl(bool out);   // (below, with the vector helpers)
static void riderWalk(bool out) { riderWalkImpl(out); }
static void requestRiderWalk(bool out,bool stopShowcase=true);
static std::string riderStateJson() {
    return std::string("{\"type\":\"riderState\",\"hidden\":")+(g_hideRider?"true":"false")+
        ",\"parked\":"+(g_riderParked?"true":"false")+",\"walking\":"+(g_walk?"true":"false")+",\"targetHidden\":"+(g_walkDesired?"true":"false")+
        ",\"menuHidden\":"+(g_riderMenuHidden?"true":"false")+",\"group\":"+std::to_string((int)g_sceneGroup)+"}";
}
static void publishRiderState(){server::broadcast("riderState",riderStateJson(),true);}
static void riderMenuChanged(int group) {
    if(group>=0 && !g_inEvent)requestRiderWalk(showcaseRiderHidden(g_riderMenuHidden,group,g_showcaseRiderOverride));
    else publishRiderState();
}
// The rider's area of the last session (config.ini [scene] riderbox): used at once
// after a game start, until his bones are found in memory (that takes a moment).
static bool g_savedBoxOk = false;
static float g_savedBox[6];
static void loadRiderBox() {
    char v[160] = "";
    GetPrivateProfileStringA("scene", "riderbox", "", v, sizeof v, (g_dataDir + "\\config.ini").c_str());
    float* f = g_savedBox;
    g_savedBoxOk = sscanf(v, "%f %f %f %f %f %f", f, f + 1, f + 2, f + 3, f + 4, f + 5) == 6;
}
static void saveRiderBox(const float* mn, const float* mx) {
    bool same = g_savedBoxOk;
    for (int k = 0; k < 3 && same; ++k) same = fabsf(g_savedBox[k] - mn[k]) < 0.03f && fabsf(g_savedBox[3 + k] - mx[k]) < 0.03f;
    if (same) return;
    for (int k = 0; k < 3; ++k) { g_savedBox[k] = mn[k]; g_savedBox[3 + k] = mx[k]; }
    g_savedBoxOk = true;
    char v[160];
    snprintf(v, sizeof v, "%.3f %.3f %.3f %.3f %.3f %.3f", mn[0], mn[1], mn[2], mx[0], mx[1], mx[2]);
    WritePrivateProfileStringA("scene", "riderbox", v, (g_dataDir + "\\config.ini").c_str());
}
static bool cinematicCameraActive();
static void frameStart() {
    graphics::menu(!g_inEvent&&(g_modGraphics||graphics::pluginFocused()));   // (a plugin's depth of field, API 5, also with the module off)
    graphics::cinematic(!g_inEvent&&(cinematicCameraActive()||graphics::pluginFocused()));
    // every menu but the bike selection / bike info (there he is shown); never on track
    // A walked-out rider is parked far off-screen (whole rig): nothing to hide then. The draw
    // suppression classifies parts by position and took the bike's steer (handlebar) for a
    // rider part during the camera orbit - it is only for a rider still standing at the bike.
    // Parked right after a game start: the mounted models (helmet, boots, protector) follow the parked rig only once the game updates the live
    // rig (about 3 s after the menu appears) - until then they would stand there at the bike. The suppression by position stays on meanwhile
    // (at most 10 s; the box it uses is the standing rider's, kept from before the parking).
    const bool parkedSettling = g_riderParked && !skeleton::nativeMasterPosed() && GetTickCount() - g_parkedAt < 10000;
    const bool hide = g_hideRider && (!g_riderParked || parkedSettling) && !(g_walk && g_walkReady) && !g_inEvent;
    glcap::setHideAnimated(hide);
    if(g_riderParked)return; // never turn the offscreen pose into a standing-rider mask covering the bike
    if(g_walk && g_walkReady)return; // native rig owns attachments; never expand the standing-rider mask across the bike
    if (!hide && !g_walk && !graphics::needsSubjectMask()) return;
    static bool loaded = false;
    if (!loaded) { loaded = true; loadRiderBox(); }
    static DWORD last = 0;   // the rider's area, from his bones (a few times a second is plenty)
    static bool fromBones = false;
    if (fromBones && GetTickCount() - last < 250) return;
    last = GetTickCount();
    std::vector<skeleton::Point> bones, bike;
    float mn[3] = {1e9f, 1e9f, 1e9f}, mx[3] = {-1e9f, -1e9f, -1e9f};
    const bool ok = skeleton::read(bones, bike) && bones.size() > 10;
    if (ok) {
        for (const auto& b : bones) for (int k = 0; k < 3; ++k) { mn[k] = (std::min)(mn[k], b.p[k]); mx[k] = (std::max)(mx[k], b.p[k]); }
        for (int k = 0; k < 3; ++k) { mn[k] -= 0.15f; mx[k] += 0.15f; }   // (helmet, boots stick out a bit)
        if (!g_walk) { static DWORD saved = 0; if (GetTickCount() - saved > 5000) { saved = GetTickCount(); saveRiderBox(mn, mx); } }
        fromBones = true;
        glcap::setRiderBox(true, mn, mx);
    } else if (g_savedBoxOk) {   // bones not known yet (also while a walk waits for them): where he stood last time
        fromBones = false;
        glcap::setRiderBox(true, g_savedBox, g_savedBox + 3);
    } else {
        fromBones = false;
        glcap::setRiderBox(false, mn, mx);
    }
}
// The settings tab the game remembers / shows. Found at runtime (every game build):
// each tab button runs native op 0x106 and stores its number,
//   mov ecx,0x106; call [op]; mov dword [tab],1..5
// Menu background colour (Scene panel): "" = the game's own, else "rrggbb".
static std::string g_menuBg;
static bool g_menuNoDirt = false;   // Scene panel: the floor without its dirt
// an own menu background is installed: <game>\misc\bg.pkz, or a folder <game>\misc\bg\ that is not empty
// (bg.map ...). The colouring of the menu background is made for the game's standard background - with an own one it stays off.
static int g_customBg = -1;
bool customMenuBackground() {
    if (g_customBg >= 0) return g_customBg != 0;
    wchar_t exe[MAX_PATH] = {}; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring dir = exe; dir = dir.substr(0, dir.find_last_of(L"\\/") + 1) + L"misc\\";
    bool found = GetFileAttributesW((dir + L"bg.pkz").c_str()) != INVALID_FILE_ATTRIBUTES;
    if (!found) {
        WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((dir + L"bg\\*").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do { if (wcscmp(fd.cFileName, L".") && wcscmp(fd.cFileName, L"..")) { found = true; break; } } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
    }
    g_customBg = found ? 1 : 0;
    logf("menu background: %s", found ? "own one installed (misc\\bg) - the colouring stays off" : "the game's standard");
    return found;
}
static void updateMenuBackground() {
    unsigned c = 0;
    const bool menus = !g_inEvent;   // every menu (main, bike, testing, race, settings, ...), not on track
    camhack::sunHackOff(glcap::replacedGl());
    const bool on = g_modScene && !camhack::sunHackIsOff() && !g_menuBg.empty() && menus && !customMenuBackground() && sscanf(g_menuBg.c_str(), "%6x", &c) == 1;
    (void)g_menuNoDirt;   // ("remove the dirt" is gone: it never looked right)
    glcap::setMenuBackground(on, ((c >> 16) & 255) / 255.f, ((c >> 8) & 255) / 255.f, (c & 255) / 255.f, false);
}
static void sceneEvent(bool on) {
    musicOnTrack(on);
    g_inEvent = on;
    glcap::setInEvent(on);
    if(on){g_walkDesired=false;g_hideRider=false;g_riderParked=false;skeleton::clearBonePose();publishRiderState();}
    updateMenuBackground();
    if (!on) applyScene(0);   // back in the menus: our sun again
}
static void sceneFocusReset();
static void introSwing();
bool sceneShowcaseOn();
void sceneShowcase(bool on);
// overlay.cpp: the detected native screen changed.
static std::atomic<bool> g_onMainMenu{false};   // the main menu itself (not profiles / replays / best laps over it)
// The UI clicks through the game's menus behind its own page (profile: the game draws a new number / rider
// name on the jersey only when the profiles menu is left): the 3D scene stays exactly as it is meanwhile.
static std::atomic<bool> g_sceneHold{false};
void sceneOnScreen(const std::string& screen) {
    if (g_sceneHold) return;
    g_onMainMenu = screen == "main_menu";
    static int last = -1;              // last screen group with a 3D scene of ours
    const int g = sceneGroupOf(screen);
    const int previousGroup=g_sceneGroup.exchange(g);
    glcap::setMenuScene(g >= 0);
    updateMenuBackground();
    if (g == 0) findInBackground();    // the profile is loaded by now
    if (g == 0) introSwing();
    if (g == 0) musicGameStart();
    if (g >= 0 && !skeleton::ready()) { skeleton::setConfig(g_dataDir + "\\config.ini"); skeleton::rescan(); }   // the bones, once
    // Leaving the viewer: remember where the user put its camera.
    if (last == 2 && g != 2 && camhack::found(0)) {
        camhack::Orbit now;
        if (camhack::get(0, now)) {
            std::lock_guard<std::mutex> lk(g_sceneMx);
            ScenePos& v = g_scene[2];
            v.cam = now; v.set = 0; v.hasCam = true;
            // MXB-UI: the viewer is the game's way to place the main menu's camera (same camera set) - the main menu
            // takes it over, and it is what the profile keeps (before, the main menu glided back to the start value and
            // the profile protection wrote that back on exit)
            if (now.dist > 0.3f) { ScenePos& m = g_scene[0]; m.cam = now; m.set = 0; m.hasCam = true; camhack::setInitial(0, now); }
        }
        saveScene();
    }
    // scenePrepare seeds a different native camera set with the outgoing view;
    // this glide then brings it to the destination menu's saved framing.
    if (g != 1) sceneFocusReset();   // (the bike selection's own view next time)
    if (g >= 0) last = g;
    if (g_camTrace) { g_camTraceFrom = GetTickCount(); g_camTraceUntil = g_camTraceFrom + 3000; logf("camtrace: screen %s (group %d)", screen.c_str(), g); }
    applyScene(kScreenGlide);
    if(g!=previousGroup)riderMenuChanged(g);
}
// The UI is about to switch to another menu (it clicks the game's button
// next): give that menu's camera set the view on screen now, so the game's
// switch shows no jump; the glide to that menu's own position follows once
// the new screen is detected.
static void nativeScenePrepare(int to);
static void scenePrepare(int to) { nativeScenePrepare(to); }
void scenePrepareBack() {
    if (g_sceneGroup == 1 || g_sceneGroup == 2) scenePrepare(0);
}

// Back to the game's own values: the current screen's camera and/or the sun.
static void sceneFocus(const std::string& part);
static bool sceneInFocus();
static void sceneResetPart(bool cam, bool sun) {
    const int g = g_sceneGroup;
    if (cam && !sun) {   // the panel's camera reset: back to the own view (presets / parts end)
        if (sceneInFocus()) sceneFocus("");
        return;
    }
    int set = -1;
    bool hadSun = false;
    {
        std::lock_guard<std::mutex> lk(g_sceneMx);
        if (cam && g >= 0) { ScenePos& p = g_scene[g]; set = p.set >= 0 ? p.set : defaultSet(g); const int keep = p.set; p = ScenePos(); p.set = keep; }
        if (sun) { hadSun = g_hasSun; g_hasSun = false; }
    }
    if (cam && g >= 0 && camhack::found(set)) camhack::glideTo(set, camhack::initial(set));
    if (hadSun) camhack::sunGlideTo(camhack::sunInitial());
    logf("scene %s: reset%s%s", g >= 0 ? kSceneGroups[g] : "-", cam ? " camera" : "", sun ? " sun" : "");
    applyScene(0);
    saveScene();
}
void sceneReset() { sceneResetPart(true, true); }   // overlay.cpp hotkey (Ctrl+Shift+R)

// overlay.cpp hotkeys: move / zoom the 3D view on screen, saved at once.
void sceneAdjust(float dx, float dy, float zoomFactor) {   // (retired: kept for old callers, does nothing)
    (void)dx; (void)dy; (void)zoomFactor;
    return;
    const int g = g_sceneGroup;
    if (g < 0) return;
    {
        std::lock_guard<std::mutex> lk(g_sceneMx);
        ScenePos& p = g_scene[g];
        p.x += dx; p.y += dy;
        p.zoom = (std::min)(5.f, (std::max)(0.2f, p.zoom * zoomFactor));
        logf("scene %s: %.3f %.3f x%.3f", kSceneGroups[g], p.x, p.y, p.zoom);
    }
    applyScene(0);
    saveScene();
}

// Which camera set does this screen use? Nudge one and see whether the game's
// view turns (glcap measures the game's camera every frame).
static void probeSet(int g) {
    if (g_setProbe.exchange(true)) return;
    life::spawn([g] {
        int found = -1;
        for (int s : {defaultSet(g), 1 - defaultSet(g)}) {
            camhack::Orbit before;
            glcap::Cam c0, c1;
            if (!camhack::get(s, before) || !glcap::currentCam(c0)) continue;
            camhack::Orbit o = before; o.ax += 6;
            camhack::glideTo(s, o);
            Sleep(700);
            const bool moved = glcap::currentCam(c1) && fabsf(remainderf(c1.yaw - c0.yaw, 6.2831853f)) > 0.03f;
            camhack::glideTo(s, before);
            Sleep(500);
            if (moved) { found = s; break; }
        }
        logf("camhack: screen group %s uses camera set %d", kSceneGroups[g], found);
        if (found >= 0) {
            { std::lock_guard<std::mutex> lk(g_sceneMx); g_scene[g].set = found; }
            saveScene();
        }
        g_setProbe = false;
    });
}

// overlay.cpp hotkeys: turn (ax) / raise (ay) / distance / pan of the game's
// own camera for the current screen. First use starts from the game's values.
void sceneOrbit(float dax, float day, float distFactor, float dsx, float dsy) {
    const int g = g_sceneGroup;
    if (g < 0) return;
    ensureCamhack();
    int set;
    { std::lock_guard<std::mutex> lk(g_sceneMx); set = g_scene[g].set; }
    if (set < 0 && g == 1) { probeSet(g); return; }   // find the set first (takes ~1 s)
    if (set < 0) set = defaultSet(g);
    if (!camhack::found(set)) return;
    {
        std::lock_guard<std::mutex> lk(g_sceneMx);
        ScenePos& p = g_scene[g];
        if (!p.hasCam) { if (!camhack::get(set, p.cam)) return; p.hasCam = true; }
        p.set = set;
        p.cam.ax += dax;
        p.cam.ay = (std::min)(85.f, (std::max)(-10.f, p.cam.ay + day));
        p.cam.dist = (std::min)(15.f, (std::max)(0.8f, p.cam.dist * distFactor));
        p.cam.sx += dsx; p.cam.sy += dsy;
        logf("scene %s: camera ax %.1f ay %.1f dist %.2f pan %.2f %.2f (set %d)", kSceneGroups[g], p.cam.ax, p.cam.ay,
             p.cam.dist, p.cam.sx, p.cam.sy, set);
    }
    applyScene(0);
    saveScene();
}
// overlay.cpp hotkeys (Ctrl+Alt): sun height / direction (degrees) / strength,
// the same in every menu.
void sceneSun(float del, float daz, float strengthFactor) {
    if (g_inEvent || glcap::replacedGl() || !ensureSun()) return;
    {
        std::lock_guard<std::mutex> lk(g_sceneMx);
        if (!g_hasSun) { g_sunVal = camhack::sunInitial(); g_hasSun = true; }
        g_sunVal.el = (std::min)(89.f, (std::max)(kSunMinElevation, g_sunVal.el + del));
        g_sunVal.az = fmodf(g_sunVal.az + daz + 540.f, 360.f) - 180.f;
        g_sunVal.strength = (std::min)(2.5f, (std::max)(0.1f, g_sunVal.strength * strengthFactor));
        logf("scene: sun elevation %.1f azimuth %.1f strength %.2f", g_sunVal.el, g_sunVal.az, g_sunVal.strength);
    }
    applyScene(0);
    saveScene();
}

// ---------- smart camera (bike selection, presets) ----------
// The game's menu camera is a plain orbit camera (measured):
//   eye = C + (sx + a) * right + (sy + b) * up - (dist + c) * forward,
//   view angle = -ax + axOff, elevation = ay + ayOff,
// with right / up / forward the camera's own axes and C a fixed point near
// the bike. C, a, b, c and the angle offsets are learnt passively from views
// that are simply on screen (no calibration moves); every move is then solved
// in closed form and done in one swing.
static FocusQueue g_focusRequests;
static std::atomic<bool>& g_focusBusy=g_focusRequests.busy;
static std::atomic<bool> g_partFocused{false};
static std::atomic<int> g_cinematicMoves{0};
static std::string g_focusPart;           // current smart-camera view ("" = the screen's own view)
static camhack::Orbit g_focusCam;         // what the smart camera put there (a different value = the user moved)
static bool g_homeKnown[2] = {false, false};
static float g_homeNx[2], g_homeNy[2], g_homeM[2];   // the bike in the screen's own view: place on screen, distance
static const float kDegR = 3.14159265f / 180.f;

struct Vec { float x, y, z; };
static Vec vadd(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
static Vec vsub(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static Vec vscl(Vec a, float s) { return {a.x * s, a.y * s, a.z * s}; }
static float vdot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static Vec vcross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static Vec vnorm(Vec a) { const float l = sqrtf(vdot(a, a)); return l > 1e-8f ? vscl(a, 1 / l) : a; }
static float viewAngle(Vec f) { return atan2f(-f.x, -f.z) / kDegR; }   // horizontal direction target -> eye
static float viewElev(Vec f) { const float y = f.y < -1 ? -1 : f.y > 1 ? 1 : f.y; return asinf(-y) / kDegR; }
static float wrap180(float a) { return fmodf(fmodf(a + 180.f, 360.f) + 360.f, 360.f) - 180.f; }
static float vlen(Vec a) { return sqrtf(vdot(a, a)); }
// The rider walks out of the picture (then he's hidden) or back in, posed by us
// from his skeleton: arms down and swinging, legs stepping, forward along the
// way he faces. glcap moves his skinned body and add-ons with these joints.
namespace walk {
enum J { Pelvis, Spine1, Spine4, Neck1, Head, HeadTop, LCollar, LShoulder, LElbow, LWrist, LHand,
         RCollar, RShoulder, RElbow, RWrist, RHand, LHip, LKnee, LAnkle, LToe, RHip, RKnee, RAnkle, RToe, Count };
const char* kBone[Count] = {"riderRIG_Pelvis", "riderRIG_Spine1", "riderRIG_Spine4", "riderRIG_Neck1", "riderRIG_Head", nullptr,
    "riderRIG_LeftCollar", "riderRIG_LeftShoulder", "riderRIG_LeftElbow", "riderRIG_LeftWrist", "riderRIG_LeftMiddle3",
    "riderRIG_RightCollar", "riderRIG_RightShoulder", "riderRIG_RightElbow", "riderRIG_RightWrist", "riderRIG_RightMiddle3",
    "riderRIG_LeftHip", "riderRIG_LeftKnee", "riderRIG_LeftAnkle", "riderRIG_LeftToe",
    "riderRIG_RightHip", "riderRIG_RightKnee", "riderRIG_RightAnkle", "riderRIG_RightToe"};
const int kSeg[][2] = {{Pelvis, Spine1}, {Spine1, Spine4}, {Spine4, Neck1}, {Neck1, Head}, {Head, HeadTop},
    {LCollar, LShoulder}, {LShoulder, LElbow}, {LElbow, LWrist}, {LWrist, LHand},
    {RCollar, RShoulder}, {RShoulder, RElbow}, {RElbow, RWrist}, {RWrist, RHand},
    {Pelvis, LHip}, {LHip, LKnee}, {LKnee, LAnkle}, {LAnkle, LToe},
    {Pelvis, RHip}, {RHip, RKnee}, {RKnee, RAnkle}, {RAnkle, RToe}, {Spine4, LCollar}, {Spine4, RCollar}};
const int kSegs = sizeof kSeg / sizeof kSeg[0];
// how thick each segment is (m), in the order of kSeg
// (the torso deliberately thin: in his pose the forearms lie on the chest and must stay arm)
const float kSegR[] = {0.10f, 0.09f, 0.06f, 0.06f, 0.12f,
    0.05f, 0.07f, 0.07f, 0.06f,  0.05f, 0.07f, 0.07f, 0.06f,
    0.10f, 0.09f, 0.07f, 0.07f,  0.10f, 0.09f, 0.07f, 0.07f, 0.06f, 0.06f};
static_assert(sizeof kSegR / sizeof kSegR[0] == sizeof kSeg / sizeof kSeg[0], "one radius per segment");
Vec J0[Count];   // the pose at the start (reference frame)
bool readPose() {
    std::vector<skeleton::Point> bones, bike;
    if(skeleton::nativePoseActive()) {if(!skeleton::readStandingPose(bones))return false;}
    else if (!skeleton::read(bones, bike)) return false;
    for (int j = 0; j < Count; ++j) {
        if (!kBone[j]) continue;
        bool found = false;
        for (const auto& b : bones) if (b.name == kBone[j]) { J0[j] = {b.p[0], b.p[1], b.p[2]}; found = true; break; }
        if (!found) return false;
    }
    J0[HeadTop] = vadd(J0[Head], Vec{0, 0.28f, 0});
    return true;
}
// v turned by the rotation that takes direction 'from' to direction 'to' (Rodrigues)
Vec turnedLike(Vec from, Vec to, Vec v) {
    from = vnorm(from); to = vnorm(to);
    Vec ax = vcross(from, to);
    const float s = vlen(ax), c = vdot(from, to);
    if (s < 1e-6f) return v;
    ax = vscl(ax, 1 / s);
    return vadd(vadd(vscl(v, c), vscl(vcross(ax, v), s)), vscl(ax, vdot(ax, v) * (1 - c)));
}
Vec dirOf(Vec down, Vec fwd, Vec side, float ang, float out) {   // down, swung forward by ang (rad), a bit outward
    return vnorm(vadd(vadd(vscl(down, cosf(ang)), vscl(fwd, sinf(ang))), vscl(side, out)));
}
// The pose: d = metres walked along the facing, ph = step phase (rad), amp = 0..1 how much of the walk
void pose(float d, float ph, float amp, Vec* Jn) {
    Vec fwd = vsub(vscl(vadd(J0[LToe], J0[RToe]), 0.5f), vscl(vadd(J0[LAnkle], J0[RAnkle]), 0.5f));
    fwd.y = 0; fwd = vnorm(fwd);
    const Vec down{0, -1, 0};
    Vec sideL = vsub(J0[LShoulder], J0[RShoulder]); sideL.y = 0; sideL = vnorm(sideL);
    const Vec T = vscl(fwd, d);
    for (int j = 0; j < Count; ++j) Jn[j] = vadd(J0[j], T);
    auto len = [](Vec a, Vec b) { return vlen(vsub(b, a)); };
    auto mix = [&](int j, Vec w) { Jn[j] = vadd(vscl(Jn[j], 1 - amp), vscl(w, amp)); };
    const float deg = 3.14159265f / 180;
    // arms: hanging, swinging opposite to the legs
    for (int side = 0; side < 2; ++side) {
        const int sh = side ? RShoulder : LShoulder, el = side ? RElbow : LElbow, wr = side ? RWrist : LWrist, ha = side ? RHand : LHand;
        const Vec out = side ? vscl(sideL, -1) : sideL;
        const float a = 20 * deg * sinf(ph + (side ? 0.f : 3.14159265f));
        const Vec s = Jn[sh];
        const Vec e = vadd(s, vscl(dirOf(down, fwd, out, a, 0.14f), len(J0[sh], J0[el])));
        const Vec fd = dirOf(down, fwd, out, a + 22 * deg, 0.05f);
        const Vec w = vadd(e, vscl(fd, len(J0[el], J0[wr])));
        const Vec h = vadd(w, vscl(fd, len(J0[wr], J0[ha])));
        mix(el, e); mix(wr, w); mix(ha, h);
    }
    // legs: stepping
    float lowest = 1e9f;
    Vec legs[8];
    for (int side = 0; side < 2; ++side) {
        const int hp = side ? RHip : LHip, kn = side ? RKnee : LKnee, an = side ? RAnkle : LAnkle, to = side ? RToe : LToe;
        const float p = ph + (side ? 3.14159265f : 0.f);
        const float th = 24 * deg * sinf(p);
        const float bend = 38 * deg * (std::max)(0.f, cosf(p + 0.6f));
        const Vec k = vadd(Jn[hp], vscl(dirOf(down, fwd, sideL, th, 0), len(J0[hp], J0[kn])));
        const Vec a = vadd(k, vscl(dirOf(down, fwd, sideL, th - bend, 0), len(J0[kn], J0[an])));
        // the foot keeps its standing angle to the shin: the ankle bone (and the boot mounted on it,
        // shaft included) turns with the lower leg instead of staying upright beside it
        const Vec t = vadd(a, turnedLike(vsub(J0[an], J0[kn]), vsub(a, k), vsub(J0[to], J0[an])));
        legs[side * 4 + 1] = k; legs[side * 4 + 2] = a; legs[side * 4 + 3] = t;
        lowest = (std::min)(lowest, a.y);
    }
    // keep the lower foot on the ground: the whole body up / down
    const float ground = (std::min)(J0[LAnkle].y, J0[RAnkle].y);
    const float lift = (ground - lowest) * amp;
    for (int side = 0; side < 2; ++side) {
        const int kn = side ? RKnee : LKnee, an = side ? RAnkle : LAnkle, to = side ? RToe : LToe;
        mix(kn, legs[side * 4 + 1]); mix(an, legs[side * 4 + 2]); mix(to, legs[side * 4 + 3]);
    }
    for (int j = 0; j < Count; ++j) Jn[j].y += lift;
}
void send(const Vec* Jn, float distance, Vec travel, float turn) {
    float o[Count * 3], n[Count * 3];
    Vec facing = vsub(vscl(vadd(J0[LToe], J0[RToe]), 0.5f), vscl(vadd(J0[LAnkle], J0[RAnkle]), 0.5f));
    facing.y=0;facing=vnorm(facing);
    const float c=cosf(turn),s=sinf(turn);
    for (int j = 0; j < Count; ++j) {
        const Vec v=vsub(vsub(Jn[j],J0[Pelvis]),vscl(facing,distance));
        const Vec posed=vadd(vadd(J0[Pelvis],Vec{c*v.x+s*v.z,v.y,-s*v.x+c*v.z}),vscl(travel,distance));
        o[3 * j] = J0[j].z; o[3 * j + 1] = J0[j].y; o[3 * j + 2] = J0[j].x;
        n[3 * j] = posed.z; n[3 * j + 1] = posed.y; n[3 * j + 2] = posed.x;
    }
    // Reference coordinates swap X/Z, so yaw changes sign in native model space.
    skeleton::setBonePose(Count,kBone,o,n,kSegs,&kSeg[0][0],-turn);
}
}  // namespace walk
void riderWalkImpl(bool out) {
    g_riderMenuHidden=out;
    WritePrivateProfileStringA("scene","hiderider",out?"1":"0",(g_dataDir+"\\config.ini").c_str());
    requestRiderWalk(g_sceneGroup==1?false:out);
}
static void requestRiderWalk(bool out,bool stopShowcase) {
    if(!g_modRider) {   // (module off: the game's rider, untouched)
        g_walkDesired=false;
        if(!g_walk){g_hideRider=false;if(g_riderParked){skeleton::clearBonePose();g_riderParked=false;}}
        publishRiderState();return;
    }
    g_walkDesired=out;
    if(g_inEvent || !skeleton::nativeAnimationReady()) {
        g_hideRider=g_inEvent?false:out;publishRiderState();return;
    }
    if(!g_walk && g_hideRider==out && (!out || g_riderParked)){publishRiderState();return;}
    int idle=0;
    if(!g_walk.compare_exchange_strong(idle,out?1:-1)){publishRiderState();return;} // an in-flight walk follows a changed target
    g_walkReady=false;
    publishRiderState();
    if(stopShowcase)sceneShowcase(false);
    life::spawn([] {
        // (after a change of the rider / his animation the game builds a new rig: his bones are found
        // anew - about 1-2 s, after a server up to 6 s and more. Wait for them, in up to 4 rounds (it gave up after 4 s: the
        // skeleton came 1.4 s later and the rider stayed in the main menu); never fall back to hiding by position, which took the
        // bike's steer for a rider part.)
        bool poseReady=false;
        for(int round=0;round<4 && !poseReady && !life::quitting();++round){
            if(round){skeleton::rescan();logf("native rider walk: no live skeleton yet - looking again (%d)",round);}
            for(int i=0;i<150 && !skeleton::ready() && !life::quitting();++i){skeleton::rescan();Sleep(20);}
            for(int i=0;i<400 && !poseReady && !life::quitting();++i){
                poseReady=walk::readPose();
                if(!poseReady){if(i==25||i==150)skeleton::rescan();Sleep(10);}
            }
        }
        if (!poseReady) {
            logf("native rider walk: no live skeleton - the rider stays");
            g_hideRider=false;g_walkDesired=false;g_walk=0;publishRiderState();return;
        }
        float standingMin[3]={1e9f,1e9f,1e9f},standingMax[3]={-1e9f,-1e9f,-1e9f};
        for(const auto& p:walk::J0){const float v[3]={p.x,p.y,p.z};for(int k=0;k<3;++k){standingMin[k]=(std::min)(standingMin[k],v[k]-.15f);standingMax[k]=(std::max)(standingMax[k],v[k]+.15f);}}
        glcap::setRiderBox(true,standingMin,standingMax); // establish the unposed mask before parking, including at first startup
        saveRiderBox(standingMin,standingMax); // (kept for the next game start: the boots / protector are hidden by this area from the first frame, before his bones are found)
        glcap::setRiderPose(false,0,nullptr,nullptr,0,nullptr); // no approximate vertex deformation
        glcap::setNativeRiderAnimation(true);
        const float speed=1.25f,cadence=2*3.14159265f*.9f,blend=.6f;
        Vec facing=vsub(vadd(walk::J0[walk::LToe],walk::J0[walk::RToe]),vadd(walk::J0[walk::LAnkle],walk::J0[walk::RAnkle]));
        facing.y=0;facing=vnorm(facing);
        Vec travel=facing;
        float walkFar=5.f;
        float ee[3],ff[3];
        if(glcap::sceneView(ee,ff,nullptr)) {
            Vec right=vnorm(vcross(Vec{ff[0],ff[1],ff[2]},Vec{0,1,0}));
            Vec relative=vsub(walk::J0[walk::Pelvis],Vec{ee[0],ee[1],ee[2]});
            travel=vscl(right,vdot(relative,right)>=0?1.f:-1.f);travel.y=0;travel=vnorm(travel);
            walkFar=std::clamp(vlen(relative)*1.5f,5.f,25.f);
        }
        const float exitTurn=atan2f(travel.x,travel.z)-atan2f(facing.x,facing.z);
        const bool startedHidden=g_hideRider;
        // MXB-UI: "disappear / appear" (the default) = the same as a walk without the walk: the rig is parked beyond the
        // view at once (or comes back at once). Never by hiding what lies in his area - that took the bike's handlebar
        // for a rider part.
        const bool animate=g_riderWalkMode;
        float d=startedHidden?walkFar:0.f,turn=startedHidden?wrap180(exitTurn/kDegR+180.f)*kDegR:0.f;
        LARGE_INTEGER f,t0,t,last;
        QueryPerformanceFrequency(&f);QueryPerformanceCounter(&t0);last=t0;
        Vec Jn[walk::Count];
        if (animate) for (;;) {
            QueryPerformanceCounter(&t);
            const float s=float(t.QuadPart-t0.QuadPart)/f.QuadPart;
            const float dt=std::clamp(float(t.QuadPart-last.QuadPart)/f.QuadPart,0.f,.05f);last=t;
            const bool leaving=g_walkDesired;
            d=std::clamp(d+(leaving?1.f:-1.f)*speed*dt,0.f,walkFar);
            float amp=std::clamp(d/(speed*blend),0.f,1.f);
            if(!startedHidden)amp=(std::min)(amp,s/blend);
            amp=amp*amp*(3-2*amp);
            const float heading=wrap180((exitTurn+(leaving?0.f:3.14159265f))/kDegR)*kDegR;
            // The turn between walking direction and standing direction is spread over the last
            // ~1.8 m (a gentle curve while still walking), not done on the spot while the legs step
            // (that crossed his legs on arrival).
            float turnAmp=std::clamp(d/1.8f,0.f,1.f);
            if(!startedHidden)turnAmp=(std::min)(turnAmp,s/(blend*2.f));
            turnAmp=turnAmp*turnAmp*(3-2*turnAmp);
            const float wantTurn=heading*turnAmp;
            turn+=wrap180((wantTurn-turn)/kDegR)*kDegR*(1-expf(-dt/.15f));
            walk::pose(d, s * cadence, amp, Jn);
            walk::send(Jn,d,travel,turn);
            g_riderParked=false;g_walkReady=true;g_hideRider=false;
            if((leaving && d>=walkFar)||(!leaving && d<=0.f && fabsf(wrap180(turn/kDegR))<.5f))break;
            if(life::quitting()||g_inEvent)break;
            Sleep(8);
        }
        const bool hidden=g_walkDesired;
        if(hidden && !g_inEvent && !life::quitting()) {
            // Do not restore an idle pose at the centre after exiting. Keep the
            // whole rig (including mounted gear and shadow copy) beyond ANY menu
            // camera's view. The incoming walk reads the untouched standing pose.
            const float parkedDistance=(std::max)(100.f,walkFar*4.f);
            walk::pose(parkedDistance,0,1,Jn);
            walk::send(Jn,parkedDistance,travel,turn);
            g_parkedAt=GetTickCount();g_riderParked=true;
        } else {skeleton::clearBonePose();g_riderParked=false;}
        g_hideRider=hidden;glcap::setNativeRiderAnimation(false);g_walkReady=false;g_walk=0;g_menuSince=GetTickCount();
        server::broadcast("riderHidden",std::string("{\"type\":\"riderHidden\",\"hidden\":")+(hidden?"true":"false")+"}",true);
        publishRiderState();
        logf("native rider %s %s (full rig, %.1f m to screen edge)",animate?"walked":"put",hidden?"out":"in",walkFar);
    });
}
static void camAxes(Vec f, Vec& r, Vec& u) { r = vnorm(vcross(f, {0, 1, 0})); u = vcross(r, f); }
static Vec fwdOf(float phi, float el) {
    return vscl(Vec{cosf(el * kDegR) * sinf(phi * kDegR), sinf(el * kDegR), cosf(el * kDegR) * cosf(phi * kDegR)}, -1);
}
static bool viewNow(Vec& e, Vec& f, std::vector<float>* obj = nullptr) {
    float ee[3], ff[3];
    if (!glcap::sceneView(ee, ff, obj)) return false;
    e = {ee[0], ee[1], ee[2]}; f = {ff[0], ff[1], ff[2]};
    return true;
}
static void waitStill(int set) {
    for (int i = 0; i < 60 && camhack::gliding(set) && !life::quitting(); ++i) Sleep(40);
    // (a few frames of the final view for the capture: counted in frames, not a fixed 100 ms - at 100 fps that was 10 frames, in a slow menu 3)
    const unsigned long long f0 = glcap::swaps();
    for (int i = 0; i < 40 && glcap::swaps() < f0 + 3 && !life::quitting(); ++i) Sleep(4);
}

// ---- the camera model, learnt from still views ----
struct CamModel {
    bool ok = false;
    Vec C{0, 0.9f, 0};
    float a = 0, b = 0, c = 0;
    float axOff = 0, ayOff = 0;
    struct S { Vec s, r, u, f; float phi; };
    std::vector<S> samples;
};
static CamModel g_model[2];
static std::mutex g_modelMx;

static void solveModel(CamModel& m) {
    // unknowns: C(3), a, b, c; each sample: C + a r + b u - c f = s.
    // A weak pull of a, b, c to 0 keeps a single sample solvable (C only).
    double N[6][6] = {}, y[6] = {};
    auto addRow = [&](const double row[6], double rhs, double w) {
        for (int i = 0; i < 6; ++i) { y[i] += w * row[i] * rhs; for (int j = 0; j < 6; ++j) N[i][j] += w * row[i] * row[j]; }
    };
    for (const auto& s : m.samples) {
        const float sv[3] = {s.s.x, s.s.y, s.s.z}, rv[3] = {s.r.x, s.r.y, s.r.z}, uv[3] = {s.u.x, s.u.y, s.u.z}, fv[3] = {s.f.x, s.f.y, s.f.z};
        for (int k = 0; k < 3; ++k) {
            double row[6] = {0, 0, 0, rv[k], uv[k], -fv[k]};
            row[k] = 1;
            addRow(row, sv[k], 1.0);
        }
    }
    for (int k = 3; k < 6; ++k) { double row[6] = {0, 0, 0, 0, 0, 0}; row[k] = 1; addRow(row, 0, 1e-3); }
    // Gauss-Jordan
    for (int i = 0; i < 6; ++i) {
        int p = i; for (int r = i + 1; r < 6; ++r) if (fabs(N[r][i]) > fabs(N[p][i])) p = r;
        if (fabs(N[p][i]) < 1e-12) return;
        for (int j = 0; j < 6; ++j) std::swap(N[i][j], N[p][j]);
        std::swap(y[i], y[p]);
        for (int r = 0; r < 6; ++r) if (r != i) {
            const double k = N[r][i] / N[i][i];
            for (int j = 0; j < 6; ++j) N[r][j] -= k * N[i][j];
            y[r] -= k * y[i];
        }
    }
    double x[6]; for (int i = 0; i < 6; ++i) x[i] = y[i] / N[i][i];
    m.C = {(float)x[0], (float)x[1], (float)x[2]}; m.a = (float)x[3]; m.b = (float)x[4]; m.c = (float)x[5];
    m.ok = true;
}
static void loadModel(int set);
// Adds the view on screen as a sample (camera still, values known).
static bool addSample(int set) {
    static bool loaded[2] = {false, false};
    if (!loaded[set & 1]) { loaded[set & 1] = true; loadModel(set); }   // start from what was learnt before
    camhack::Orbit o;
    Vec e, f;
    if (!camhack::get(set, o) || !viewNow(e, f)) return false;
    Vec r, u; camAxes(f, r, u);
    CamModel::S s;
    s.s = vadd(vsub(vsub(e, vscl(r, o.sx)), vscl(u, o.sy)), vscl(f, o.dist));
    s.r = r; s.u = u; s.f = f; s.phi = viewAngle(f);
    std::lock_guard<std::mutex> lk(g_modelMx);
    CamModel& m = g_model[set];
    m.axOff = wrap180(viewAngle(f) + o.ax);   // view angle = -ax + axOff
    m.ayOff = viewElev(f) - o.ay;
    for (auto it = m.samples.begin(); it != m.samples.end(); ++it)
        if (fabsf(wrap180(it->phi - s.phi)) < 4.f && fabsf(it->f.y - s.f.y) < 0.05f) { m.samples.erase(it); break; }   // same view: replace
    m.samples.push_back(s);
    if (m.samples.size() > 24) m.samples.erase(m.samples.begin());
    solveModel(m);
    return true;
}
static void saveModel(int set) {
    const CamModel& m = g_model[set];
    char b[200], k[16];
    snprintf(b, sizeof b, "%.4f %.4f %.4f %.4f %.4f %.4f %.3f %.3f", m.C.x, m.C.y, m.C.z, m.a, m.b, m.c, m.axOff, m.ayOff);
    snprintf(k, sizeof k, "orbit%d", set);
    WritePrivateProfileStringA("smartcam", k, b, (g_dataDir + "\\config.ini").c_str());
}
static void loadModel(int set) {
    char b[200] = "", k[16];
    snprintf(k, sizeof k, "orbit%d", set);
    GetPrivateProfileStringA("smartcam", k, "", b, sizeof b, (g_dataDir + "\\config.ini").c_str());
    // MXB-UI: nothing learnt yet -> the game's camera rig as measured (it is the same for every player): set 0
    // calibrated on the HomeServer 2026-12-06, set 1 from the old UI (learnt over many sessions; same centre,
    // 1 m to the side). Learning goes on from there.
    if (!b[0]) strcpy(b, set == 0 ? "-0.0378 0.8757 0.3500 0 0 0 -90 0" : "0.0012 0.8714 0.3498 -0.9996 -0.0029 -0.0003 -90 0");
    CamModel m;
    if (sscanf(b, "%f %f %f %f %f %f %f %f", &m.C.x, &m.C.y, &m.C.z, &m.a, &m.b, &m.c, &m.axOff, &m.ayOff) == 8) {
        m.ok = true;
        std::lock_guard<std::mutex> lk(g_modelMx);
        // the stored model as a starting point: two synthetic samples carry a, b, c
        g_model[set] = m;
        for (float phi : {0.f, 90.f}) {
            CamModel::S s; s.f = fwdOf(phi, 10); camAxes(s.f, s.r, s.u); s.phi = phi;
            s.s = vsub(vadd(vadd(m.C, vscl(s.r, m.a)), vscl(s.u, m.b)), vscl(s.f, m.c));
            g_model[set].samples.push_back(s);
        }
    }
}

// Both native menu cameras describe the same physical view with different
// centres and pan offsets. Carry the outgoing eye/direction over BEFORE the
// click, then applyScene glides the destination orbit to its saved home view.
// Everything is rendered by the game, including its sun and shadow cameras.
static camhack::Orbit transferMenuOrbit(const CamModel& from, const CamModel& to,
                                       const camhack::Orbit& view, const camhack::Orbit& destination) {
    const float phi = from.axOff - view.ax, el = view.ay + from.ayOff;
    const Vec f = fwdOf(phi, el);
    Vec r, u; camAxes(f, r, u);
    const Vec eye = vsub(vadd(vadd(from.C, vscl(r, view.sx + from.a)), vscl(u, view.sy + from.b)), vscl(f, view.dist + from.c));
    const Vec d = vsub(eye, to.C);
    camhack::Orbit out = destination;
    out.ax = destination.ax + wrap180((to.axOff - phi) - destination.ax);
    out.ay = el - to.ayOff;
    out.sx = vdot(d, r) - to.a;
    out.sy = vdot(d, u) - to.b;
    out.dist = -vdot(d, f) - to.c;
    return out;
}
static void nativeScenePrepare(int to) {
    const int from = g_sceneGroup;
    if (from < 0 || to < 0 || to >= kGroups || from == to || g_inEvent) return;
    ensureCamhack();
    const int sourceSet = setOf(from), targetSet = setOf(to);
    if (sourceSet == targetSet) return;   // same native orbit: applyScene already glides it
    camhack::Orbit source, target;
    if (!camhack::get(sourceSet, source) || !camhack::get(targetSet, target)) return;
    for (int set : {sourceSet, targetSet}) {
        bool known;
        { std::lock_guard<std::mutex> lk(g_modelMx); known = g_model[set].ok; }
        if (!known) loadModel(set);
    }
    CamModel sourceModel, targetModel;
    { std::lock_guard<std::mutex> lk(g_modelMx); sourceModel = g_model[sourceSet]; targetModel = g_model[targetSet]; }
    if (!sourceModel.ok || !targetModel.ok) {
        logf("scene transition %s -> %s: native camera model not ready", kSceneGroups[from], kSceneGroups[to]);
        return;
    }
    const camhack::Orbit start = transferMenuOrbit(sourceModel, targetModel, source, target);
    if (!std::isfinite(start.dist) || start.dist < 0.1f || start.dist > 50.f ||
        !std::isfinite(start.ax) || !std::isfinite(start.ay) || !std::isfinite(start.sx) || !std::isfinite(start.sy)) return;
    camhack::snap(targetSet, start);
    logf("scene transition %s -> %s: native orbit carried from set %d to %d", kSceneGroups[from], kSceneGroups[to], sourceSet, targetSet);
}

struct Shot { Vec q; float phi, el, metres; float nx = NAN, ny = NAN; };   // nx/ny: place on screen (default: like the bike in the own view)
static const Vec kBikeCentre{0, 0.7f, 0};
static const Vec kOrbitTarget{0, 0.55f, 0};   // the idle orbit looks a little lower than the bike's centre
// Rider part targets from the skeleton (bones in the reference frame).
// standing: from the rider's own standing pose (the game's animation before we touch it) - also while
// he is hidden or parked offscreen, so a view can be set up before he is shown.
static bool boneShot(const std::string& part, Shot& s, bool standing = false) {
    std::vector<skeleton::Point> bones, bike;
    if (standing) { if (!skeleton::readStandingPose(bones) || bones.empty()) return false; }
    else if (!skeleton::read(bones, bike) || bones.empty()) return false;
    auto at = [&](const char* n, Vec& v) {
        for (const auto& b : bones) if (b.name == n) { v = {b.p[0], b.p[1], b.p[2]}; return true; }
        return false;
    };
    auto mid = [](Vec a, Vec b) { return vscl(vadd(a, b), 0.5f); };
    auto flat = [](Vec v) { v.y = 0; return vnorm(v); };
    Vec head, he, pelvis, sp1, lk, rk, lw, rw, la, ra, ls, rs, lt, rt;
    if (!at("riderRIG_Head", head) || !at("riderRIG_Pelvis", pelvis)) return false;
    // Which way the rider faces (any animation): the chest from the shoulders,
    // the feet from ankle -> toe. Views are set relative to that (front = 0).
    Vec chest{0, 0, 1};
    if (at("riderRIG_LeftShoulder", ls) && at("riderRIG_RightShoulder", rs)) chest = flat(vcross({0, 1, 0}, vsub(rs, ls)));
    Vec feet = chest;
    if (at("riderRIG_LeftAnkle", la) && at("riderRIG_RightAnkle", ra) && at("riderRIG_LeftToe", lt) && at("riderRIG_RightToe", rt)) {
        const Vec f = vadd(vsub(lt, la), vsub(rt, ra));
        if (fabsf(f.x) + fabsf(f.z) > 1e-3f) feet = flat(f);
    }
    auto angleOf = [](Vec dir) { return atan2f(dir.x, dir.z) / kDegR; };   // view angle convention: target -> eye
    const float front = angleOf(chest), feetFront = angleOf(feet);
    auto toward = [&](float phi) { return Vec{sinf(phi * kDegR), 0, cosf(phi * kDegR)}; };
    auto nearer = [&](Vec a, Vec b, float phi) { const Vec d = toward(phi); return vdot(b, d) > vdot(a, d) ? b : a; };   // the one on the camera's side
    if (part == "goggles") {   // close, from the front side (set up in the game: 61 deg, 5 deg up, 0.82 m)
        s = {head, front - 61.f, 5, 0.82f};
        s.nx = 0.110f; s.ny = -0.032f;
        return true;
    }
    if (part == "helmet") { Vec q = head; if (at("riderRIG_Head_end", he)) q = mid(head, he); s = {q, front + 45.f, 12, 1.0f}; return true; }
    if (part == "rider") { Vec q = pelvis; at("riderRIG_armour", q); s = {q, front, 8, 2.2f}; return true; }
    if (part == "protection") {   // the chest protector up close
        Vec q = pelvis;
        if (!at("riderRIG_armour", q) && at("riderRIG_Spine3", sp1)) q = sp1;
        s = {q, front + 20.f, 8, 0.85f}; return true;
    }
    if (part == "back") {   // rider font: name / number on the back of the jersey
        // aimed between the root and the neck, where the number is: the height of the armour (it hangs on Spine4)
        Vec q = pelvis, sp, nk;
        if (at("riderRIG_Spine4", sp)) q = sp;
        else if (at("riderRIG_Neck", nk)) q = mid(pelvis, nk);
        else if (at("riderRIG_Spine3", sp)) q = sp;
        s = {q, front + 180.f, 8, 1.1f}; return true;
    }
    if (part == "gear") {   // the whole rider: top of the helmet to the boot soles, in the picture
        float top = head.y + 0.15f, bottom = pelvis.y - 0.9f;
        if (at("riderRIG_Head_end", he)) top = he.y + 0.06f;
        Vec q = pelvis;
        bool feetKnown = false;
        for (const char* n : {"riderRIG_LeftAnkle", "riderRIG_RightAnkle", "riderRIG_LeftToe", "riderRIG_RightToe"}) {
            Vec v;
            if (at(n, v)) { bottom = feetKnown ? std::min(bottom, v.y) : v.y; feetKnown = true; }
        }
        bottom -= 0.08f;                                   // (the sole is below the ankle / toe joint)
        const float h = std::max(top - bottom, 0.8f);
        q.y = (top + bottom) / 2 + 0.05f * h;               // a bit up: the top bar covers the upper edge
        // the menu camera sees ~0.82 m of height per metre of distance; 20 % margin
        s = {q, front + 15.f, 8, h * 1.2f / 0.82f}; return true;
    }
    if (part == "gloves" && at("riderRIG_LeftWrist", lw)) {
        const float phi = front + 30.f;
        Vec q = lw;
        if (at("riderRIG_RightWrist", rw)) q = nearer(lw, rw, phi);
        s = {q, phi, 15, 0.9f}; return true;
    }
    if (part == "boots" && at("riderRIG_LeftKnee", lk) && at("riderRIG_LeftAnkle", la)) {
        const float phi = feetFront + 30.f;
        Vec q = mid(lk, la);
        if (at("riderRIG_RightKnee", rk) && at("riderRIG_RightAnkle", ra)) q = nearer(q, mid(rk, ra), phi);
        s = {q, phi, 12, 1.1f}; return true;
    }
    return false;
}
static bool partShot(const std::string& part, const std::vector<float>& obj, Shot& s) {
    // rider parts only from the skeleton: no guessing from object positions
    if (part == "helmet" || part == "goggles" || part == "gear" || part == "rider" || part == "gloves" || part == "boots" ||
        part == "protection" || part == "back") return boneShot(part, s);
    std::vector<Vec> rider;
    for (size_t i = 0; i + 3 < obj.size(); i += 4) {
        const Vec p{obj[i], obj[i + 1], obj[i + 2]};
        if (p.y > 2.0f || p.y < -0.2f || fabsf(p.x) > 1.5f) continue;   // (light / sky helpers)
        if (fabsf(p.z) > 0.12f) rider.push_back(p);                      // off the bike's centre plane
    }
    float side = 1;
    Vec mean{0, 0, 0}, lo{0, 0, 0}, hi{0, 0, 0};
    if (!rider.empty()) {
        lo = hi = rider[0];
        for (const Vec& p : rider) { mean = vadd(mean, p); if (p.y < lo.y) lo = p; if (p.y > hi.y) hi = p; }
        mean = vscl(mean, 1.f / rider.size());
        side = mean.z >= 0 ? 1.f : -1.f;
    }
    const float riderSide = side > 0 ? 0.f : 180.f, otherSide = side > 0 ? 180.f : 0.f;
    if (part == "front") { s = {kBikeCentre, -90, 8, 0}; return true; }   // (x points to the rear)
    if (part == "rear") { s = {kBikeCentre, 90, 8, 0}; return true; }
    if (part == "right") { s = {kBikeCentre, 180, 8, 0}; return true; }
    if (part == "left") { s = {kBikeCentre, 0, 8, 0}; return true; }
    if (part == "top") { s = {kBikeCentre, 180, 50, 0}; return true; }
    // bike parts: the bike's own nodes when known (debug view found them), else
    // where they sit on every bike (stand at the origin, x to the rear)
    auto bikeNode = [](const char* n, Vec& v) {
        std::vector<skeleton::Point> bones, bike;
        skeleton::read(bones, bike);
        for (const auto& b : bike) if (b.name == n) { v = {b.p[0], b.p[1], b.p[2]}; return true; }
        return false;
    };
    if (part == "bikefont") {   // the front number plate, from the front
        Vec q{-0.66f, 1.0f, 0};
        if (bikeNode("steer", q)) { q.x -= 0.12f; q.y += 0.05f; }
        s = {q, -90, 8, 1.1f}; return true;
    }
    if (part == "tyres") {   // the front wheel from the side away from the rider
        Vec q{-0.74f, 0.42f, 0};
        bikeNode("fwheel", q);
        s = {q, otherSide, 6, 1.4f}; return true;
    }
    if (part == "bike" || rider.empty()) {
        s = {kBikeCentre, otherSide, 6, 0};
        if(part=="bike"&&g_sceneGroup==1){
            // Frame the complete bike in the space beside the selection panel.
            // Explicit screen slopes avoid inheriting a low/left home framing.
            s.nx=.19f;s.ny=-.02f;
        }
        return true;
    }
    if (part == "helmet") { s = {hi, riderSide + 45.f * side, 12, 1.0f}; return true; }
    if (part == "gear") { s = {{lo.x, lo.y + 0.25f, lo.z}, riderSide + 25.f * side, 18, 1.6f}; return true; }
    s = {{mean.x, mean.y + 0.1f, mean.z}, riderSide, 8, 2.2f};   // rider
    return true;
}

// The bike's place in the screen's own view (measured while that view is shown).
static void learnHome(int set) {
    Vec e, f;
    if (!viewNow(e, f)) return;
    Vec r, u; camAxes(f, r, u);
    const Vec v = vsub(kBikeCentre, e);
    const float m = vdot(v, f);
    if (m < 0.3f) return;
    g_homeNx[set] = vdot(v, r) / m; g_homeNy[set] = vdot(v, u) / m; g_homeM[set] = m;
    g_homeKnown[set] = true;
}

// Orbit values that show `shot` (model needed): closed form.
static bool solveShot(int set, const Shot& shot, const camhack::Orbit& cur, camhack::Orbit& o, float minDist = 0.3f) {
    CamModel m;
    { std::lock_guard<std::mutex> lk(g_modelMx); m = g_model[set]; }
    if (!m.ok || !g_homeKnown[set]) return false;
    o = cur;
    o.ax = cur.ax + wrap180((m.axOff - shot.phi) - cur.ax);          // view angle = -ax + axOff
    o.ay = (std::min)(60.f, (std::max)(-10.f, shot.el - m.ayOff));
    const float phi = -o.ax + m.axOff, el = o.ay + m.ayOff;
    const Vec f = fwdOf(phi, el);
    Vec r, u; camAxes(f, r, u);
    const float dm = shot.metres > 0 ? shot.metres : g_homeM[set];
    const float nx = std::isnan(shot.nx) ? g_homeNx[set] : shot.nx, ny = std::isnan(shot.ny) ? g_homeNy[set] : shot.ny;
    const Vec want = vsub(vsub(vsub(shot.q, vscl(f, dm)), vscl(r, nx * dm)), vscl(u, ny * dm));
    const Vec d = vsub(want, m.C);
    o.sx = vdot(d, r) - m.a;
    o.sy = vdot(d, u) - m.b;
    o.dist = (std::max)(minDist, -vdot(d, f) - m.c);
    return true;
}

// One source of truth: while no smart-camera view is shown, whatever the
// camera is (moved by the game's mouse controls, our buttons, hotkeys) is the
// screen's own view; a reset after presets / parts comes back to it. Still
// views also teach the camera model.
static void trackOwnView() {
    static std::atomic<bool> started{false};
    if (started.exchange(true)) return;
    life::spawn([] {
        camhack::Orbit last{};
        int stillFor = 0;
        while (!life::quitting()) {
            Sleep(300);
            if (!g_modCamera) { stillFor = 0; continue; }   // MXB-UI: camera module off - nothing learned or saved
            const int g = g_sceneGroup;
            showcaseIdleCheck(g);
            if (g < 0 || g_focusBusy || g_plugRun) { stillFor = 0; continue; }   // (a plugin's focus is not the own view)
            const int set = setOf(g);
            camhack::Orbit now;
            if (!camhack::found(set) || camhack::gliding(set) || !camhack::get(set, now)) continue;
            auto differs = [](const camhack::Orbit& a, const camhack::Orbit& b) {
                return fabsf(a.ax - b.ax) > 0.05f || fabsf(a.ay - b.ay) > 0.05f || fabsf(a.dist - b.dist) > 1e-3f ||
                       fabsf(a.sx - b.sx) > 1e-3f || fabsf(a.sy - b.sy) > 1e-3f;
            };
            const bool settled = !differs(last, now);
            last = now;
            stillFor = settled ? stillFor + 1 : 0;
            if (stillFor == 2 && addSample(set)) {   // a still view: teaches the model (MXB-UI: and keeps it from 3 views on)
                std::lock_guard<std::mutex> lk(g_modelMx);
                if (g_model[set].samples.size() >= 3) saveModel(set);
            }
            if (stillFor < 2) continue;
            // Only deliberate moves count: a drag in the 3D view (not on our
            // menu) shortly before. In a smart-camera view, the user's tweak
            // stays part of that view - the own view (reset point) is kept.
            const bool dragged = GetTickCount() - overlay::lastGameDrag() < 2500;
            if (!g_focusPart.empty()) {
                if (differs(g_focusCam, now)) g_focusCam = now;
                continue;
            }
            bool changed;
            {
                std::lock_guard<std::mutex> lk(g_sceneMx);
                const ScenePos& p = g_scene[g];
                changed = !p.hasCam || differs(p.cam, now);
            }
            if (changed && dragged) {   // the user moved it and let go: that's the own view now
                { std::lock_guard<std::mutex> lk(g_sceneMx); ScenePos& p = g_scene[g]; p.cam = now; p.hasCam = true; p.set = set; }
                learnHome(set);
                saveScene();
                logf("scene %s: own view taken from the camera (ax %.1f ay %.1f dist %.2f)", kSceneGroups[g], now.ax, now.ay, now.dist);
            }
        }
    });
}

// ---- the swing (like the garage camera of an old racing game) ----
// From one framing to another along an arc: the camera swings round the target,
// reaches a little further than needed and comes back, pulls out a bit in the
// middle, rises a little, and tilts (roll) into the turn, level again at the end.
static Shot g_lastShot;            // the framing the camera shows (after a focus / showcase move)
static bool g_lastShotOk = false;
static bool bikeNodeAt(const char* n, Vec& v) {
    std::vector<skeleton::Point> bones, bike;
    skeleton::read(bones, bike);
    for (const auto& b : bike) if (b.name == n) { v = {b.p[0], b.p[1], b.p[2]}; return true; }
    return false;
}
// The framing of an orbit (the screen's own view): the bike where it is in that view.
static bool homeShot(int set, const camhack::Orbit& o, Shot& s) {
    CamModel m;
    { std::lock_guard<std::mutex> lk(g_modelMx); m = g_model[set]; }
    if (!m.ok || !g_homeKnown[set]) return false;
    s = {kBikeCentre, m.axOff - o.ax, o.ay + m.ayOff, g_homeM[set]};
    s.nx = g_homeNx[set]; s.ny = g_homeNy[set];
    return true;
}
// v0 / v1: how fast phi turns before / after (degrees per second), so an orbit or a
// drift flows into the swing and out of it without stopping.
static bool swing(int set, Shot a, Shot b, float seconds, const std::function<bool()>& keep, float rollMax = 4.f,
                  float v0 = 0, float v1 = 0, float fov0 = 1, float fov1 = 1, bool driveIn = false, float breath = 0.2f) {
    struct CinematicMove {CinematicMove(){++g_cinematicMoves;}~CinematicMove(){--g_cinematicMoves;}} cinematicMove;
    if (std::isnan(a.nx)) a.nx = g_homeNx[set];
    if (std::isnan(a.ny)) a.ny = g_homeNy[set];
    if (std::isnan(b.nx)) b.nx = g_homeNx[set];
    if (std::isnan(b.ny)) b.ny = g_homeNy[set];
    if (a.metres <= 0) a.metres = g_homeM[set];
    if (b.metres <= 0) b.metres = g_homeM[set];
    const float dphi = wrap180(b.phi - a.phi);
    const float dir = dphi >= 0 ? 1.f : -1.f;
    // swings a bit past, then back (not in the showcase: there it flows on without turning back)
    // MXB-UI: a part's view / the way back (breath > 0) is a quick, straight move - fast at once, soft landing, never past the
    // target and no pulling back on the way (the swing past the target and back made the camera look sluggish and unsure)
    const bool quick = breath > 0 && !driveIn;
    const float reach = (breath > 0 && !quick) ? std::clamp(fabsf(dphi) * 0.22f, 8.f, 22.f) * dir : 0.f;
    LARGE_INTEGER f, t0, t, tLast;
    QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0); tLast = t0;
    // The move advances per presented frame (a capped step): while the game is busy (a skin loads, a hitch) it waits, then goes on
    // from where it stopped instead of jumping ahead by the wall clock. (Without frame counting - hooks off: the wall clock.)
    const bool framed = glcap::swaps() > 0;
    unsigned long long lastFrame = glcap::swaps();
    float uAcc = 0;
    bool ok = true;
    for (;;) {
        float u;
        if (framed) {
            const unsigned long long fr = glcap::swaps();
            if (fr == lastFrame) { if (life::quitting() || !keep()) { ok = false; break; } Sleep(1); continue; }
            lastFrame = fr;
            QueryPerformanceCounter(&t);
            const float dt = float(t.QuadPart - tLast.QuadPart) / f.QuadPart; tLast = t;
            uAcc = (std::min)(1.f, uAcc + (std::min)(dt, 0.033f) / seconds);
            u = uAcc;
        } else {
            QueryPerformanceCounter(&t);
            u = (std::min)(1.f, float(t.QuadPart - t0.QuadPart) / f.QuadPart / seconds);
        }
        // smootherstep; the intro instead moves at once and rolls out long and soft (ease-out)
        const float e = (driveIn || quick) ? 1 - (1 - u) * (1 - u) * (1 - u) * (quick ? 1.f : (1 - u)) : u * u * u * (u * (u * 6 - 15) + 10);
        const float arc = sinf(3.14159265f * e);
        const float uq = (std::min)(1.f, u * 1.45f);              // the focus point leads
        const float eq = (driveIn || quick) ? e : uq * uq * uq * (uq * (uq * 6 - 15) + 10);
        // phi: cubic Hermite from (a.phi, v0) to (a.phi + dphi, v1)
        const float u2 = u * u, u3 = u2 * u;
        const float h10 = u3 - 2 * u2 + u, h01 = -2 * u3 + 3 * u2, h11 = u3 - u2;
        Shot s;
        s.q = vadd(a.q, vscl(vsub(b.q, a.q), eq));
        s.phi = (driveIn || quick) ? a.phi + dphi * e + reach * 0.5f * arc * (1 - e)
                        : a.phi + h10 * v0 * seconds + h01 * dphi + h11 * v1 * seconds + reach * arc * (1 - e);
        s.el = a.el + (b.el - a.el) * e + (quick ? 0.f : 4.f * arc);
        s.metres = (breath > 0 && !quick) ? (a.metres + (b.metres - a.metres) * e) * (1 + breath * arc)
                              : a.metres * powf(b.metres / (std::max)(0.05f, a.metres), e);   // straight in / out, no pulling back
        s.nx = a.nx + (b.nx - a.nx) * eq;
        s.ny = a.ny + (b.ny - a.ny) * eq;
        (void)fov0; (void)fov1;
        camhack::Orbit now, o;
        if (camhack::get(set, now) && solveShot(set, s, now, o)) {graphics::focusPoint(s.q.x,s.q.y,s.q.z);camhack::snap(set, o);}
        (void)rollMax;   // (no tilt: a changed projection moves the game's shadows)
        if (u >= 1) break;
        if (!keep()) { ok = false; break; }
        Sleep(4);
    }
    if (ok) { g_lastShot = b; g_lastShotOk = true; }
    return ok;
}

// Bike menu, helmet / goggles: once the camera is there it circles the part slowly, so the
// rider can look at the paint from all sides. It stops for good (until the next jump to such a
// part) as soon as the user moves the camera himself - from then on it stays where he put it.
namespace dimouse { void setCapture(bool on); void take(long& dx, long& dy, long& wheel, long& zoomDy); void inject(long dx, long dy, long wheel); }
static std::atomic<unsigned> g_partOrbitGen{0};
static std::atomic<bool> g_partOrbiting{false};
// The rider's things circle on their own; every focused view (bike parts too) turns around its
// target by mouse.
static bool partOrbits(const std::string& part) {
    return part == "helmet" || part == "goggles" || part == "gloves" || part == "boots" || part == "protection" ||
           part == "back" || part == "gear" || part == "rider";
}
// While there, the mouse turns the camera around the part too (not around the game's own pivot,
// which sits at the bike - the part would swing sideways): drag = turn, wheel = closer / further.
static void partOrbit(int set, Shot base, std::string part, int g, bool autoTurn) {
    const unsigned gen = ++g_partOrbitGen;
    life::spawn([=]() mutable {
        camhack::Orbit last;
        if (gen != g_partOrbitGen || g_focusPart != part || !camhack::get(set, last)) return;
        const float kSpeed = 7.f;   // degrees per second: one turn in about 50 s
        g_partOrbiting = autoTurn;
        dimouse::setCapture(true);
        LARGE_INTEGER f, prev, t;
        QueryPerformanceFrequency(&f); QueryPerformanceCounter(&prev);
        float ramp = 0;
        bool byHand = !autoTurn;   // the user turned it (or no turning of its own here): it stays where it is
        Shot s = base;
        while (gen == g_partOrbitGen && g_focusPart == part && g_sceneGroup == g && !life::quitting()) {
            camhack::Orbit now;
            if (!camhack::get(set, now)) break;
            // moved by something else (keys, another move): leave it there
            if (fabsf(now.ax - last.ax) > 0.25f || fabsf(now.ay - last.ay) > 0.25f || fabsf(now.dist - last.dist) > 0.01f ||
                fabsf(now.sx - last.sx) > 0.01f || fabsf(now.sy - last.sy) > 0.01f) {
                logf("smartcam: camera around %s moved from elsewhere - left there", part.c_str());
                break;
            }
            QueryPerformanceCounter(&t);
            const float dt = (std::min)(0.05f, float(t.QuadPart - prev.QuadPart) / f.QuadPart);
            prev = t;
            long dx, dy, wheel, zoomDy;
            dimouse::take(dx, dy, wheel, zoomDy);
            bool changed = false;
            if (dx || dy || wheel || zoomDy) {
                if (!byHand) logf("smartcam: %s turned by hand - its own turning stops", part.c_str());
                g_partOrbiting = false;
                byHand = true;
                s.phi -= dx * 0.25f;
                s.el = (std::min)(70.f, (std::max)(-15.f, s.el + dy * 0.2f));
                if (wheel) s.metres *= powf(0.9f, wheel / 120.f);
                if (zoomDy) s.metres *= expf(zoomDy * 0.006f);   // left + right held: up = closer, down = further (as in the game)
                s.metres = (std::min)(3.f, (std::max)(0.12f, s.metres));
                changed = true;
            } else if (!byHand) {
                ramp = (std::min)(1.f, ramp + dt / 1.2f);   // (starts and builds up softly)
                s.phi += kSpeed * dt * ramp * ramp * (3 - 2 * ramp);
                changed = true;
            }
            camhack::Orbit o;
            if (changed && solveShot(set, s, now, o)) {
                camhack::snap(set, o);
                last = o;
                g_lastShot = s;   // (the next swing starts from here)
                g_focusCam = o;
            }
            g_partOrbiting = autoTurn && !byHand;
            Sleep(8);
        }
        if (gen == g_partOrbitGen) { g_partOrbiting = false; dimouse::setCapture(false); }
    });
}

// part: a preset or a part; "" = back to the screen's own view.
static void sceneFocus(const std::string& part) {
    if (g_camTrace) { g_camTraceFrom = GetTickCount(); g_camTraceUntil = g_camTraceFrom + 4000; logf("camtrace: focus '%s'", part.c_str()); }
    ++g_partOrbitGen;   // (a running part orbit stops: a new jump or back to the own view)
    g_partOrbiting = false;
    dimouse::setCapture(false);   // (the mouse goes back to the game's camera)
    trackOwnView();
    const int g = g_sceneGroup;
    if (g < 0 || life::quitting()) return;
    auto request=g_focusRequests.submit(part,g);
    if(!request){logf("smartcam: queued latest focus %s",part.c_str());return;}
    life::spawn([request, startGroup=g] () mutable {
      while(request){
        const auto part=request->part;const int g=request->group;
        auto run=[&] {
        if(life::quitting() || g_sceneGroup!=g)return;
        const bool preset = part == "front" || part == "rear" || part == "left" || part == "right" || part == "top" ||
                            part == "bikefont" || part == "tyres";   // (no bones needed)
        ensureCamhack();
        const int set = setOf(g);
        bool ok = camhack::found(set);
        camhack::Orbit home;
        if (ok) {
            std::lock_guard<std::mutex> lk(g_sceneMx);
            ScenePos& sp = g_scene[g];
            if (!sp.hasCam && g_focusPart.empty() && camhack::get(set, sp.cam)) { sp.hasCam = true; sp.set = set; }
            home = sp.cam;
        }
        if (ok && part.empty()) {   // back to the own view: swing out, then exactly there
            graphics::subject(1);
            graphics::focusPoint(kBikeCentre.x,kBikeCentre.y,kBikeCentre.z);
            if (!g_focusPart.empty()) {
                Shot to;
                if (g_lastShotOk && homeShot(set, home, to))
                    swing(set, g_lastShot, to, 0.7f, [&] { return g_sceneGroup == g; });
                camhack::glideTo(set, home, 0.35f);
            }
            g_focusPart.clear();
            g_partFocused=false;
            g_lastShotOk = false;
            return;
        }
        if (ok && !preset) {   // rider parts need the bones (read once at start)
            if (!skeleton::ready()) skeleton::rescan();
            for (int i = 0; i < 100 && !skeleton::ready() && !life::quitting(); ++i) Sleep(100);
        }
        if (ok) {
            bool known;
            { std::lock_guard<std::mutex> lk(g_modelMx); known = g_model[set].ok; }
            if (!known) loadModel(set);
            if (g_focusPart.empty()) { waitStill(set); addSample(set); learnHome(set); }   // on the own view now
            else if (!g_homeKnown[set]) { camhack::glideTo(set, home, 0.6f); waitStill(set); addSample(set); learnHome(set); }
        }
        Vec e, f;
        std::vector<float> obj;
        Shot shot;
        camhack::Orbit cur, o;
        // Right after a scene change the rider's bones and the view need a few frames: try for a moment.
        for (int i = 0; ok && i < 20 && !life::quitting(); ++i) {
            ok = viewNow(e, f, &obj) && partShot(part, obj, shot) && camhack::get(set, cur) && solveShot(set, shot, cur, o);
            if (ok || g_sceneGroup != g) break;
            Sleep(100);
        }
        if (ok) {
            Shot from;
            const bool fromKnown = (!g_focusPart.empty() && g_lastShotOk) ? (from = g_lastShot, true) : homeShot(set, cur, from);
            g_focusPart = part;
            g_partFocused=!part.empty();
            graphics::subject(part=="rider"||part=="gear"?2:
                part=="helmet"||part=="goggles"||part=="gloves"||part=="boots"||part=="protection"||part=="back"?3:1);
            graphics::focusPoint(shot.q.x,shot.q.y,shot.q.z);
            g_focusCam = o;
            if (fromKnown) swing(set, from, shot, 0.75f, [&] { return g_focusPart == part && g_sceneGroup == g; });
            else camhack::glideTo(set, o, 0.6f);
            g_lastShot = shot; g_lastShotOk = true;
            if (partOrbits(part) && g_focusPart == part && g_sceneGroup == g) {   // helmet / goggles: circle it at once
                camhack::Orbit nowCam;
                if (camhack::get(set, nowCam)) g_focusCam = nowCam;
                partOrbit(set, shot, part, g, true);
                return;
            }
            waitStill(set);
            // learn from where we ended up; correct only what's visibly off
            addSample(set);
            camhack::Orbit now, o2;
            if (g_focusPart == part && g_sceneGroup == g && camhack::get(set, now) && solveShot(set, shot, now, o2)) {
                const float change = fabsf(o2.sx - now.sx) + fabsf(o2.sy - now.sy) + fabsf(o2.dist - now.dist);
                logf("smartcam: %s -> ax %.1f ay %.1f dist %.2f pan %.2f %.2f (model off by %.3f)", part.c_str(), o.ax, o.ay, o.dist, o.sx, o.sy, change);
                if (change > 0.03f) { g_focusCam = o2; camhack::glideTo(set, o2, 0.25f); waitStill(set); addSample(set); }
            }
            { std::lock_guard<std::mutex> lk(g_modelMx); if (g_model[set].samples.size() >= 3) saveModel(set); }
            // bike parts / views: no turning of its own, but the mouse turns around the target
            if (g_focusPart == part && g_sceneGroup == g) {
                camhack::Orbit nowCam;
                if (camhack::get(set, nowCam)) g_focusCam = nowCam;
                partOrbit(set, shot, part, g, false);
            }
        } else {
            logf("smartcam: %s not possible (camera %d, bones %d, own view %d)", part.c_str(), camhack::found(set), skeleton::ready(), g_homeKnown[set]);
        }
        };
        run();
        request=g_focusRequests.next();
      }
      // The menu changed while the camera was still on a part or on its way back: applyScene left it alone then (camera busy), so the
      // new menu would keep the view carried over from the close-up. Its own view now.
      if(g_sceneGroup!=startGroup && g_sceneGroup>=0 && !life::quitting()) applyScene(kScreenGlide);
    });
}
static bool sceneInFocus() { return !g_focusPart.empty(); }

// Showcase: UI hidden, the bike centred, the camera circles it until a key,
// click or mouse move. In the main menu it starts on its own when idle.
static std::atomic<int> g_showcaseSet{-1};
static std::atomic<bool> g_showcaseDetail{false};
static std::atomic<unsigned long long> g_showcaseGeneration{0};
static std::atomic<int> g_showcaseAuto{15};
static std::atomic<bool> g_showcaseQuick{false};   // (Scene panel test: the first close-up at once)   // main menu: seconds idle before it starts (0 = never)
bool sceneShowcaseOn() { return g_showcaseSet >= 0; }
void sceneShowcase(bool on) {
    const int g = g_sceneGroup;
    if (!on) {
        if (g_showcaseSet.exchange(-1) < 0) return;
        ++g_showcaseGeneration;
        g_showcaseDetail=false;
        const bool temporaryRider=g_showcaseRiderOverride.exchange(false);
        overlay::setCursorHidden(false);   // (the UI slides back in, the thread glides back to the own view)
        server::broadcast("showcase", "{\"type\":\"showcase\",\"on\":false}", true);
        logf("showcase: off");
        if(temporaryRider&&g_sceneGroup==0&&!g_inEvent&&!life::quitting())requestRiderWalk(g_riderMenuHidden,false);
        return;
    }
    if (g < 0 || g_showcaseSet >= 0 || g_plugWant || g_plugRun || life::quitting()) return;   // (not over a plugin's focus) // (never while the core shuts down)
    const int set = setOf(g);
    if (!camhack::found(set)) return;
    g_focusPart.clear();
    g_partFocused=false;
    g_showcaseSet = set;
    const auto generation=++g_showcaseGeneration;
    g_showcaseDetail=false;
    g_showcaseRiderOverride=g==0;
    if(g==0)requestRiderWalk(true,false);
    graphics::subject(1);
    overlay::setCursorHidden(true);   // the UI slides out by itself (showcase event)
    server::broadcast("showcase", "{\"type\":\"showcase\",\"on\":true}", true);
    logf("showcase: on (%s)", kSceneGroups[g]);
    life::spawn([set, g, generation] {
        const auto current=[&]{return g_showcaseSet==set&&g_showcaseGeneration==generation&&g_sceneGroup==g&&!life::quitting();};
        if(g==0){
            const auto start=GetTickCount64();
            while(current()&&g_walk&&GetTickCount64()-start<20000)Sleep(25);
            if(!current())return;
            if(g_modRider&&(g_walk||!g_hideRider)){logf("showcase: rider exit not complete; orbit cancelled");sceneShowcase(false);return;}
            logf("showcase: rider offscreen; starting camera orbit");
        }
        camhack::Orbit home, cur; bool has;
        { std::lock_guard<std::mutex> lk(g_sceneMx); home = g_scene[g].cam; has = g_scene[g].hasCam; }
        { bool known; { std::lock_guard<std::mutex> lk(g_modelMx); known = g_model[set].ok; } if (!known) loadModel(set); }
        waitStill(set);
        if (!g_homeKnown[set]) learnHome(set);
        CamModel m;
        { std::lock_guard<std::mutex> lk(g_modelMx); m = g_model[set]; }
        // centred on the bike, from where the camera looks now, then around
        const bool model = m.ok && g_homeKnown[set] && camhack::get(set, cur);
        float phi = model ? -cur.ax + m.axOff : 0, el = model ? std::clamp(cur.ay + m.ayOff, 6.f, 18.f) : 0;
        // The orbit's distance is the bike's, not the own view's: handlebar and front wheel always in the
        // picture, however near or far the menu camera was put (config.ini [scene] orbit_distance, metres).
        char od[32] = "";
        GetPrivateProfileStringA("scene", "orbit_distance", "2.4", od, sizeof od, (g_dataDir + "\\config.ini").c_str());
        const float dm = model ? std::clamp((float)atof(od), 1.2f, 6.f) : 0;
        logf("showcase: orbit at %.2f m (own view %.2f m)", dm, g_homeM[set]);
        auto shotAt = [&](float p, camhack::Orbit& o) {
            graphics::focusPoint(kOrbitTarget.x,kOrbitTarget.y,kOrbitTarget.z);
            Shot sh{kOrbitTarget, p, el, dm};
            sh.nx = 0; sh.ny = 0;
            camhack::Orbit now;
            return camhack::get(set, now) && solveShot(set, sh, now, o);
        };
        camhack::Orbit o;
        if (model && shotAt(phi, o)) {
            camhack::glideTo(set, o, 1.6f);
            for (int i = 0; i < 60 && camhack::gliding(set) && current(); ++i) Sleep(40);
            LARGE_INTEGER f, t0, t;
            QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
            float phi0 = phi;
            skeleton::wantBikeNodes();
            auto on = current;
            auto orbitShot = [&](float p) { Shot s{kOrbitTarget, p, el, dm}; s.nx = 0; s.ny = 0; return s; };
            int beat = 0;
            // One close-up per turn: after the start and after each close-up the camera goes once
            // (nearly) all the way round; then the next close-up comes as soon as its angle is up
            // ahead (Scene panel test: the first one without the turn).
            constexpr float kTurnBetween = 300.f;   // degrees of orbit before the next close-up may come
            float needTurn = g_showcaseQuick.exchange(false) ? 0.f : kTurnBetween;
            while (on()) {
                QueryPerformanceCounter(&t);
                const float secs = float(t.QuadPart - t0.QuadPart) / f.QuadPart;
                phi = phi0 - 7.f * secs;   // degrees per second (slow and calm)
                if (shotAt(phi, o)) camhack::snap(set, o);
                if (phi0 - phi >= needTurn) {   // (the orbit turns towards smaller angles)
                    // close-ups on the bike: the front number plate, the chassis from the side,
                    // the rear suspension from behind on the right (x points to the rear).
                    // Each waits until the orbit (turning towards smaller angles) has its angle
                    // a little ahead, so the camera swings on into it without turning back.
                    Shot c;
                    Vec q;
                    float want[2];
                    int nWant = 1;
                    switch (beat % 3) {
                        case 0: q = {-0.66f, 1.0f, 0}; if (bikeNodeAt("steer", q)) { q.x -= 0.12f; q.y += 0.05f; }
                                c = {q, 0.f, 8.f, 0.85f};
                                want[0] = -90.f + 22.f; want[1] = -90.f - 22.f; nWant = 2; break;   // either front quarter
                        default: {   // above the rear suspension: the chassis (right), the shock (left)
                            q = {0.3f, 0.6f, 0};
                            { Vec rs; if (bikeNodeAt("rsusp", rs)) q = rs; }
                            q.z = 0;
                            if (beat % 3 == 1) { q.y += 0.3f; c = {q, 0.f, 3.f, 1.25f}; want[0] = 160.f; }
                            else { q.y += 0.3f; c = {q, 0.f, 5.f, 0.85f}; want[0] = 20.f; }
                            break;
                        }
                    }
                    int pick = -1;
                    for (int k = 0; k < nWant; ++k) {
                        const float ahead = wrap180(phi - want[k]);   // > 0: still ahead in the turning direction
                        if (ahead > 25.f && ahead < 60.f) pick = k;
                    }
                    if (pick < 0) { Sleep(5); continue; }   // (keep orbiting until it comes up)
                    c.phi = phi - wrap180(phi - want[pick]);   // the same way round as the orbit
                    ++beat;
                    c.nx = 0; c.ny = 0;
                    g_showcaseDetail=true;
                    if (!swing(set, orbitShot(phi), c, 3.2f, on, 3.f, -7.f, -3.f, 1, 1, false, 0.f)) break;
                    // linger: drift slowly round the detail
                    LARGE_INTEGER h0, h;
                    QueryPerformanceCounter(&h0);
                    Shot d = c;
                    bool stay = true;
                    while ((stay = on())) {
                        QueryPerformanceCounter(&h);
                        const float hs = float(h.QuadPart - h0.QuadPart) / f.QuadPart;
                        if (hs > 6.5f) break;
                        d.phi = c.phi - 3.f * hs;
                        camhack::Orbit now2, o2;
                        if (camhack::get(set, now2) && solveShot(set, d, now2, o2)) camhack::snap(set, o2);
                        Sleep(5);
                    }
                    if (!stay) break;
                    const float back = d.phi - 25.f;   // out again, further round
                    if (!swing(set, d, orbitShot(back), 3.2f, on, 3.f, -3.f, -7.f, 1, 1, false, 0.f)) break;
                    g_showcaseDetail=false;
                    QueryPerformanceCounter(&t0);   // the orbit goes on from there
                    phi0 = back;
                    needTurn = kTurnBetween;
                }
                Sleep(5);
            }
            glcap::setRoll(0);
        } else {   // camera model unknown here: turn the game's orbit as it is
            logf("showcase: no camera model for set %d, plain orbit", set);
            camhack::spin(set, 12.f);
            while (current()) Sleep(50);
            camhack::spin(set, 0);
        }
        if (g_showcaseSet == set&&g_showcaseGeneration==generation) sceneShowcase(false);   // (left the screen)
        if (has && g_sceneGroup == g&&g_showcaseGeneration<=generation+1) camhack::glideTo(set, home, 1.4f);
    });
}
// Plugin API 5 (SetSceneFocus): a plugin asks for the camera and the depth of field on a point of the menu scene (the FPV drone's menu drone).
// Like the helmet in the bike selection: the camera swings in on the point, circles it slowly, and glides back to the own view when the plugin lets
// go or the screen changes. Needs the camera module's camera model (learnt from still views) - without it only the depth of field is set.
// x / y / z: reference frame of the smart camera (modhost::pluginFocus converts the game's world coordinates). radius / height: how far the thing
// reaches to the sides / up and down - it is shown whole, in the middle of the free part of the picture (scenePluginArea).
static std::atomic<float> g_plugArea[4] = {0.f, 0.f, 1.f, 1.f};   // left, top, right, bottom of the free part (0..1, y down): from the page (music.js)
void scenePluginArea(float l, float t, float r, float b) {
    if (!(r - l > 0.2f && b - t > 0.2f) || l < 0 || t < 0 || r > 1.001f || b > 1.001f) return;
    g_plugArea[0] = l; g_plugArea[1] = t; g_plugArea[2] = r; g_plugArea[3] = b;
}
// Distance and place on the screen (Shot metres / nx / ny) at which an upright cylinder (radius, half height) seen from `el` degrees above fills the area
// a[4] (left, right, bottom, top as slopes: metres aside per metre ahead) as far as it goes, its picture in the middle. Every point is projected (near ones
// are larger), so nothing sticks out from any side.
static void fitShot(float radius, float height, float el, const float* a, float& metres, float& nx, float& ny) {
    const float ce = cosf(el * kDegR), se = sinf(el * kDegR), near_ = radius * ce + height * fabsf(se);
    const float least = (std::max)(0.3f, 2.5f * (std::max)(radius, height));   // not closer: from very near everything looks bent
    const float aw = (std::max)(0.05f, a[1] - a[0]), ah = (std::max)(0.05f, a[3] - a[2]);
    float d = least + 2 * (std::max)(radius / aw, height / ah);
    nx = (a[0] + a[1]) / 2; ny = (a[2] + a[3]) / 2;
    for (int n = 0; n < 24; ++n) {
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
        for (int i = 0; i < 24; ++i) for (int s = -1; s <= 1; s += 2) {
            const float t = i * 15.f * kDegR, z = d + radius * sinf(t) * ce - s * height * se;   // (depth, right, up from the middle)
            const float x = (nx * d + radius * cosf(t)) / z, y = (ny * d + radius * sinf(t) * se + s * height * ce) / z;
            x0 = (std::min)(x0, x); x1 = (std::max)(x1, x); y0 = (std::min)(y0, y); y1 = (std::max)(y1, y);
        }
        nx += (a[0] + a[1] - x0 - x1) / 2; ny += (a[2] + a[3] - y0 - y1) / 2;
        d = (std::max)(least, near_ + (d - near_) * (std::max)((x1 - x0) / aw, (y1 - y0) / ah));
    }
    metres = d;
}
void scenePluginFocus(bool on, float x, float y, float z, float rad, float high) {
    static std::atomic<float> q[3], radius{0.3f}, height{0.3f};
    static std::atomic<unsigned long long> generation{0};
    static std::atomic<bool> ended{false};   // the screen was left while the plugin still asks: over until it asks anew
    q[0] = x; q[1] = y; q[2] = z; radius = std::clamp(rad, 0.02f, 3.f); height = std::clamp(high, 0.01f, 3.f);
    if (!on) { if (g_plugWant.exchange(false)) ++generation; ended = false; return; }
    g_plugWant = true;
    if (ended || g_plugRun.exchange(true)) return;   // (running: the point is read every frame)
    const int g = g_sceneGroup;
    const auto gen = generation.load();
    life::spawn([g, gen] {
        auto wanted = [&] { return g_plugWant.load() && generation == gen && g_sceneGroup == g && !g_inEvent && !life::quitting(); };
        const int set = g >= 0 ? setOf(g) : -1;
        camhack::Orbit home, cur;
        if (set >= 0 && g_modCamera && camhack::found(set)) {
            { bool known; { std::lock_guard<std::mutex> lk(g_modelMx); known = g_model[set].ok; } if (!known) loadModel(set); }
            waitStill(set);   // (also a glide back from the last focus / the showcase: `home` is the own view, not a view on the way there)
            if (!g_homeKnown[set]) learnHome(set);
            CamModel m; { std::lock_guard<std::mutex> lk(g_modelMx); m = g_model[set]; }
            if (m.ok && g_homeKnown[set] && camhack::get(set, home) && wanted()) {
                cur = home;
                float phi = -cur.ax + m.axOff;
                float el = std::clamp(cur.ay + m.ayOff, 26.f, 30.f);   // from a little above: over the head of the rider at the bike
                float zoom = 1;   // the player's wheel
                // What is shown and where: followed softly, so an opened window, another model or a resized one moves the camera instead of jumping.
                float px = 1.f, py = 1.78f;   // the picture's scale (glcap::viewScale), before the first reading: the menu's at 16:9
                struct Frame { float l, r, b, t, rad, high; } fr{};
                auto wish = [&] {
                    glcap::viewScale(px, py);
                    float l = g_plugArea[0], t = g_plugArea[1], r = g_plugArea[2], b = g_plugArea[3];
                    const float mx = 0.05f * (r - l), my = 0.06f * (b - t);   // the margin around it
                    l += mx; r -= mx; t += my; b -= my;
                    return Frame{(2 * l - 1) / px, (2 * r - 1) / px, (1 - 2 * b) / py, (1 - 2 * t) / py, radius, height};
                };
                auto follow = [&](float dt) {
                    const Frame w = wish(); const float k = 1 - expf(-dt / 0.22f);
                    for (auto m : {&Frame::l, &Frame::r, &Frame::b, &Frame::t, &Frame::rad, &Frame::high}) fr.*m += (w.*m - fr.*m) * k;
                };
                glcap::viewScale(px, py); Sleep(60);   // (asks for a reading, there a frame later)
                fr = wish();
                float offX = 0, offY = 0;
                // The learnt camera model can be off (the pivot, the offsets): measured on the real camera and taken out as a shift of the point that is aimed at, kept in WORLD
                // metres - so it stays right while the camera circles (a camera-bound correction had to be learnt anew with every turn and lagged behind).
                Vec qfix{0, 0, 0};
                auto frame = [&](float e, float& d, float& nx, float& ny) {
                    const float a[4] = {fr.l, fr.r, fr.b, fr.t};
                    fitShot(fr.rad, fr.high, e, a, d, nx, ny);
                };
                auto lock = [&](float dt, bool measure) {   // where the point really is in the picture against where it belongs
                    Vec e, f; if (!viewNow(e, f)) return;
                    Vec r, u; camAxes(f, r, u);
                    const Vec v = vsub(Vec{q[0], q[1], q[2]}, e); const float z = vdot(v, f);
                    if (z < 0.1f) return;
                    float d, nx, ny; frame(el, d, nx, ny);
                    const float ex = vdot(v, r) / z - nx, ey = vdot(v, u) / z - ny;
                    if (fabsf(ex) > 0.3f || fabsf(ey) > 0.3f) return;
                    static unsigned long long wideLog = 0;
                    if ((fabsf(ex * px) > 0.3f || fabsf(ey * py) > 0.3f) && GetTickCount64() - wideLog > 3000) { wideLog = GetTickCount64(); logf("plugin focus: the point is %.2f / %.2f of the half picture beside its place (scale %.2f %.2f, shift %.3f %.3f %.3f)", ex * px, ey * py, px, py, qfix.x, qfix.y, qfix.z); }
                    const float k = (std::min)(0.2f, dt * 3);
                    qfix = vadd(qfix, vadd(vscl(r, ex * z * k), vscl(u, ey * z * k)));   // (aiming further to the side the point sits on moves the whole camera there: the point comes back)
                    const float ql = sqrtf(vdot(qfix, qfix)); if (ql > 0.4f) qfix = vscl(qfix, 0.4f / ql);
                    if (measure) { offX = (std::max)(offX, fabsf(ex * px)); offY = (std::max)(offY, fabsf(ey * py)); }
                };
                auto shotAt = [&](float p, camhack::Orbit& o) {
                    float d, nx, ny; frame(el, d, nx, ny);
                    d = std::clamp(d * zoom, 0.2f, 8.f);
                    Shot sh{vadd(Vec{q[0], q[1], q[2]}, qfix), p, el, d}; sh.nx = nx; sh.ny = ny;
                    camhack::Orbit now;
                    return camhack::get(set, now) && solveShot(set, sh, now, o, 0.05f);   // (a point beside the camera's pivot: the orbit distance gets short there)
                };
                camhack::Orbit o;
                if (shotAt(phi, o)) {
                    { float d, nx, ny; frame(el, d, nx, ny); logf("plugin focus: camera in on %.2f %.2f %.2f (reach %.0f mm around, %.0f mm up / down) from %.2f m, free part %.2f-%.2f x %.2f-%.2f, scale %.2f %.2f",
                        (float)q[0], (float)q[1], (float)q[2], radius * 1000, height * 1000, d, (float)g_plugArea[0], (float)g_plugArea[2], (float)g_plugArea[1], (float)g_plugArea[3], px, py); }
                    LARGE_INTEGER f, prev, t; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&prev);
                    // The swing: the point wanders from its place in the picture to the middle while the camera comes closer - never out of the picture
                    // on the way, and read anew every step (a point that still moves is met exactly, no jump at the end). Not in front of the camera: straight over.
                    const float el0 = home.ay + m.ayOff, el1 = el;
                    const Vec fw = fwdOf(phi, el0); Vec rt, up; camAxes(fw, rt, up);
                    const Vec eye = vsub(vadd(vadd(m.C, vscl(rt, home.sx + m.a)), vscl(up, home.sy + m.b)), vscl(fw, home.dist + m.c));
                    const Vec rel = vsub(Vec{q[0], q[1], q[2]}, eye);
                    const float d0 = vdot(rel, fw), x0 = d0 > 0.2f ? vdot(rel, rt) / d0 : 0, y0 = d0 > 0.2f ? vdot(rel, up) / d0 : 0;
                    for (float u = 0; u < 1 && wanted();) {
                        Sleep(5);
                        QueryPerformanceCounter(&t);
                        const float dt = (std::min)(0.05f, float(t.QuadPart - prev.QuadPart) / f.QuadPart);
                        u = (std::min)(1.f, u + dt / 1.5f);
                        prev = t;
                        follow(dt);   // (the window usually opens at the same moment)
                        const float k = u * u * (3 - 2 * u);
                        if (d0 > 0.2f) {
                            float d1, x1, y1; frame(el1, d1, x1, y1); d1 = std::clamp(d1, 0.2f, 8.f);
                            Shot sh{Vec{q[0], q[1], q[2]}, phi, el0 + (el1 - el0) * k, d0 * powf(d1 / d0, k)}; sh.nx = x0 + (x1 - x0) * k; sh.ny = y0 + (y1 - y0) * k;
                            camhack::Orbit now;
                            if (camhack::get(set, now) && solveShot(set, sh, now, o, 0.05f)) camhack::snap(set, o);
                        } else if (shotAt(phi, o)) {
                            camhack::snap(set, camhack::Orbit{home.dist + (o.dist - home.dist) * k, home.ax + wrap180(o.ax - home.ax) * k, home.ay + (o.ay - home.ay) * k,
                                                              home.sx + (o.sx - home.sx) * k, home.sy + (o.sy - home.sy) * k});
                        }
                    }
                    float ramp = 0, shown = 0;
                    unsigned long long handAt = 0;
                    bool byHand = false;   // as at the helmet: drag = turn, wheel = closer / further; its own turning stops then
                    dimouse::setCapture(true);
                    while (wanted()) {
                        QueryPerformanceCounter(&t);
                        const float dt = (std::min)(0.05f, float(t.QuadPart - prev.QuadPart) / f.QuadPart);
                        prev = t;
                        shown += dt;
                        follow(dt);
                        long dx, dy, wheel, zoomDy;
                        dimouse::take(dx, dy, wheel, zoomDy);
                        if (dx || dy || wheel || zoomDy) handAt = GetTickCount64();
                        if (GetTickCount64() - handAt > 400) lock(dt, shown > 2.5f);   // (measured and corrected, not while the camera is turned by hand: the reading lags the camera then and would pull the correction away)
                        if (dx || dy || wheel || zoomDy) {
                            if (!byHand) logf("plugin focus: turned by hand - its own turning stops");
                            byHand = true;
                            phi -= dx * 0.25f;
                            el = std::clamp(el + dy * 0.2f, -5.f, 60.f);
                            zoom = std::clamp(zoom * powf(0.9f, wheel / 120.f) * expf(zoomDy * 0.006f), 0.5f, 3.f);
                        } else if (!byHand) {
                            ramp = (std::min)(1.f, ramp + dt / 1.2f);   // (starts and builds up softly)
                            phi += 7.f * dt * ramp * ramp * (3 - 2 * ramp);   // degrees per second, as around the helmet
                        }
                        if (shotAt(phi, o)) camhack::snap(set, o);
                        Sleep(5);
                    }
                    dimouse::setCapture(false);
                    if (g_sceneGroup == g && !g_inEvent && !life::quitting()) camhack::glideTo(set, home, 1.4f);   // (soft start and stop, the blur fades out meanwhile; the screen changed: its own view is set by the screen)
                    logf("plugin focus: camera back (from %.2f-%.2f x %.2f-%.2f; at most %.1f %% / %.1f %% of the half picture beside its place, corrected by %.3f %.3f %.3f m)", (float)g_plugArea[0], (float)g_plugArea[2], (float)g_plugArea[1], (float)g_plugArea[3], offX * 100, offY * 100, qfix.x, qfix.y, qfix.z);
                } else logf("plugin focus: no shot (camera model)");
            } else logf("plugin focus: no camera model for set %d - depth of field only", set);
        } else logf("plugin focus: no camera here - depth of field only");
        // the depth of field stays on until the plugin lets go (modhost::pluginFocus)
        while (wanted()) Sleep(50);
        if (g_plugWant && generation == gen) ended = true;
        g_menuSince = GetTickCount();   // (the idle showcase counts from here)
        g_plugRun = false;
        if (g_sceneGroup != g && g_sceneGroup >= 0 && !life::quitting()) applyScene(kScreenGlide);   // (the menu changed meanwhile: its own view, as in sceneFocus)
    });
}
// Game start: the first time the main menu shows, the camera swings in to the bike
// (from further out and round the side) instead of just being there.
static std::atomic<bool> g_introRunning{false};
// Intro tuning (developer: /api/dev/intro?d=&f=&t=): start distance (x the own view),
// field of view at the start (zoom, < 1 = tele) and duration.
static std::atomic<float> g_introDist{4.0f}, g_introFov{1.f}, g_introSecs{5.5f};
// The start curtain, and the UI told about it (it holds the "now playing" popup until the menu shows).
static void setCurtainAll(bool on) {
    overlay::setCurtain(on);
    server::broadcast("curtain", std::string("{\"type\":\"curtain\",\"on\":") + (on ? "true" : "false") + "}", true);
}
static std::atomic<bool> g_introDone{false};
static DWORD g_introT0 = 0;   // the game start (start curtain on) - the times of the intro log lines count from here
static void introStateLog(const char* what) {
    logf("intro: %s at %lu ms - main menu %d, scene group %d, intro running %d / done %d, menu 3D seen %d, backdrop ready %d, rider box %d (hide rider %d), sun %d (has sun %d), GL hooks %d, overlay visible %d",
         what, g_introT0 ? (unsigned long)(GetTickCount() - g_introT0) : 0ul, (int)g_onMainMenu, (int)g_sceneGroup, (int)g_introRunning.load(), (int)g_introDone.load(),
         (int)glcap::menu3dSeen(), (int)glcap::backdropReady(), (int)glcap::riderBoxKnown(), (int)g_hideRider, (int)camhack::sunFound(), (int)g_hasSun,
         (int)glcap::extHooked(), (int)overlay::visible());
}
// The curtain / the swing wait until a hidden rider is really gone: parked, and the game updates the live rig (only then do the helmet, boots and
// protector follow the parked rig - about 3.5 s after the menu appears; until then they stand at the bike). Without the native rig: his area known.
static bool riderGoneForIntro() {
    if (!g_modRider || !skeleton::nativeAnimationReady()) return glcap::riderBoxKnown();
    return g_riderParked && (skeleton::nativeMasterPosed() || GetTickCount() - g_parkedAt > 6000);
}
static void introSwing() {
    if (g_introDone.exchange(true)) return;
    introStateLog("swing starts (main menu reached)");
    if (!glcap::extHooked()) {   // Windows on ARM: the scene cannot be recognised (see glcap::extHooked) - no swing, the menu at once
        logf("intro swing: off (GL driver functions not hooked - Windows on ARM)");
        life::spawn([] { Sleep(300); setCurtainAll(false); });
        return;
    }
    if (!g_modCamera) {   // (module off: no swing - just lift the start curtain once the menu is drawn)
        life::spawn([] {
            for (int i = 0; i < 300 && !life::quitting() && !(glcap::menu3dSeen() && glcap::backdropReady()); ++i) Sleep(50);
            introStateLog("camera module off - curtain lifted when the menu is drawn");
            setCurtainAll(false);
        });
        return;
    }
    life::spawn([] {
        struct Lift { ~Lift() { setCurtainAll(false); overlay::setVignette(0, 0, 0, 0); glcap::setZoom(1); glcap::setRoll(0); g_introRunning = false;
                                 logf("intro: curtain lifted at %lu ms", g_introT0 ? (unsigned long)(GetTickCount() - g_introT0) : 0ul); } } lift;
        g_introRunning = true;
        const int g = 0, set = setOf(0);
        ensureCamhack();
        if (!camhack::found(set)) { introStateLog("no swing - the game's camera was not found"); return; }
        camhack::Orbit home; bool has;
        { std::lock_guard<std::mutex> lk(g_sceneMx); home = g_scene[g].cam; has = g_scene[g].hasCam; }
        if (!has && !camhack::get(set, home)) { introStateLog("no swing - no own camera view to end at"); return; }
        // everything ready (under the curtain): the menu drawn in our colour, the rider gone
        bool ready = false;
        for (int i = 0; i < 300 && !life::quitting(); ++i) {
            { bool known; { std::lock_guard<std::mutex> lk(g_modelMx); known = g_model[set].ok; } if (!known) loadModel(set); }
            if (g_hasSun && !g_inEvent && ensureSun()) applySun();   // (set at once, under the curtain)
            ready = glcap::menu3dSeen() && glcap::backdropReady() && (!g_hideRider || riderGoneForIntro()) &&
                    (!g_hasSun || camhack::sunFound());
            if (ready) break;
            Sleep(100);
        }
        if (!ready) { introStateLog("no swing - scene not ready after 30 s"); return; }
        introStateLog("scene ready, swing runs");
        // In the game's own camera values, from the user's view: so it ends EXACTLY there.
        // Start: in front of the bike (from the camera model's angle offset when known),
        // far out, a little higher, with a long lens.
        CamModel m;
        { std::lock_guard<std::mutex> lk(g_modelMx); m = g_model[set]; }
        float frontAx = home.ax + 70.f;   // (no model: just round towards the front)
        if (m.ok) {
            const float homePhi = m.axOff - home.ax;
            const float side = wrap180(homePhi + 90.f) >= 0 ? 12.f : -12.f;   // a little towards the user's side
            frontAx = m.axOff - (-90.f + side);
        }
        camhack::Orbit from = home;
        from.ax = home.ax + wrap180(frontAx - home.ax);
        from.ay = (std::max)(-5.f, home.ay - 4.f);   // a little lower: the floor plate lies flatter
        from.dist = home.dist * g_introDist;
        float vr = 0, vg = 0, vb = 0;
        { unsigned c = 0; if (sscanf(g_menuBg.c_str(), "%6x", &c) == 1) { vr = ((c >> 16) & 255) / 255.f; vg = ((c >> 8) & 255) / 255.f; vb = (c & 255) / 255.f; } }
        const float fov0 = 1.f;
        camhack::snap(set, from);
        overlay::setVignette(1.f, vr, vg, vb);
        Sleep(350);                                // (a few frames of it under the curtain)
        setCurtainAll(false);                // the fade and the move start together
        const float T = g_introSecs, dax = home.ax - from.ax;
        const float dir = dax >= 0 ? 1.f : -1.f;
        LARGE_INTEGER f, t0, t;
        QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
        for (;;) {
            QueryPerformanceCounter(&t);
            const float u = (std::min)(1.f, float(t.QuadPart - t0.QuadPart) / f.QuadPart / T);
            const float e = 1 - (1 - u) * (1 - u) * (1 - u) * (1 - u);   // moves at once, rolls out long and soft
            const float ed = 1 - (1 - u) * (1 - u) * (1 - u);            // distance a touch later than the turn
            camhack::Orbit o = home;
            o.ax = from.ax + dax * e;
            o.ay = from.ay + (home.ay - from.ay) * e;
            o.dist = from.dist * powf(home.dist / from.dist, ed);       // (even zoom feel: geometric)
            o.sx = home.sx; o.sy = home.sy;
            camhack::snap(set, o);
            {   // by the distance: full while far out, gone once nearer than 1.6x the user's view
                const float k = o.dist / (std::max)(0.1f, home.dist);
                const float v = std::clamp((k - 1.6f) / (std::max)(0.1f, (float)g_introDist - 1.6f), 0.f, 1.f);
                overlay::setVignette(v * v * (3 - 2 * v), vr, vg, vb);
            }
            (void)dir;
            if (u >= 1) break;
            if (g_sceneGroup != g || sceneShowcaseOn() || life::quitting()) break;
            Sleep(4);
        }
        overlay::setVignette(0, 0, 0, 0);
        g_lastShotOk = false;
        camhack::snap(set, home);                  // exactly the user's view
        g_menuSince = GetTickCount();
        logf("intro swing done (dist x%.2f, fov %.2f, %.1f s)", (float)g_introDist, fov0, (float)g_introSecs);
    });
}
// Main menu idle -> showcase (called every 300 ms).
static void showcaseIdleCheck(int g) {
    const int secs = g_showcaseAuto;
    static int lastG = -2;
    if (g != lastG) { lastG = g; if (g == 0) g_menuSince = GetTickCount(); }
    if (!g_onMainMenu || g_plugWant || g_plugRun) g_menuSince = GetTickCount();   // (the idle time counts on the main menu only, and not while a plugin has the camera)
    if (!g_modCamera || g != 0 || !g_onMainMenu || secs <= 0 || g_showcaseSet >= 0 || g_walk || !overlay::visible() || g_introRunning || overlay::curtainOn()) return;
    const DWORD now = GetTickCount(), since = (std::max)((DWORD)overlay::lastUserInput(), (DWORD)g_menuSince);
    if (now - since > (DWORD)secs * 1000) sceneShowcase(true);
}
static bool cinematicCameraActive(){
    // Depth of field only in close-ups: a part of the bike / rider in the bike menu, or the idle
    // showcase's close-up beats - never in the intro, the wide orbit or plain camera swings.
    return g_partFocused||(sceneShowcaseOn()&&g_showcaseDetail);
}
// Leaving the bike selection: its own view again (camera too).
static void sceneFocusReset() {
    graphics::subject(1);
    g_partFocused=false;
    graphics::focusPoint(kBikeCentre.x,kBikeCentre.y,kBikeCentre.z);
    if (g_focusPart.empty()) return;
    g_focusPart.clear();
    camhack::Orbit home; bool has;
    { std::lock_guard<std::mutex> lk(g_sceneMx); home = g_scene[1].cam; has = g_scene[1].hasCam; }
    if (has) camhack::glideTo(setOf(1), home, 0.6f);
}

bool sceneHasGameCamera() {
    const int g = g_sceneGroup;
    return g >= 0 && camhack::found(0);
}

// ===== taken over from the old UI: the body of route /api/scene/riderback (plugin.cpp 2419-2510) as a function =====
static void sceneRiderBack(bool on_) {
        // A cut, not a move: the view on his back is worked out from his standing pose while he is still
        // hidden, then the camera is set and he is shown in the same moment. Back the same way: the camera
        // where it was, the rider gone again if he was gone before. No walking, no swinging, no fading.
        const bool on = on_;
        static std::atomic<unsigned> gen{0};
        static camhack::Orbit before;
        static bool hasBefore = false, riderWasGone = false;
        static std::atomic<int> state{0};   // (every open UI page asks: only a change counts)
        if (!g_modCamera || g_sceneGroup != 0) { return; }
        if (state.exchange(on ? 1 : 0) == (on ? 1 : 0)) { return; }
        const unsigned my = ++gen;
        sceneShowcase(false);
        life::spawn([my, on] {
            const int g = 0, set = setOf(g);
            ensureCamhack();
            if (!camhack::found(set)) return;
            auto showRider = [] {
                g_walkDesired = false;
                g_hideRider = false;
                if (g_riderParked) { skeleton::clearBonePose(); g_riderParked = false; }
                publishRiderState();
            };
            if (on) {
                for (int i = 0; i < 60 && g_walk && gen == my; ++i) Sleep(50);   // (a walk in flight ends first)
                if (gen != my) return;
                if (!hasBefore) hasBefore = camhack::get(set, before);
                riderWasGone = g_hideRider || g_riderParked;
                if (!skeleton::ready()) skeleton::rescan();
                for (int i = 0; i < 60 && !skeleton::ready() && gen == my; ++i) Sleep(50);
                bool known;
                { std::lock_guard<std::mutex> lk(g_modelMx); known = g_model[set].ok; }
                if (!known) loadModel(set);
                if (!g_homeKnown[set]) { addSample(set); learnHome(set); }   // (the own view on screen: what the camera is now)
                // The rider stands on the same spot in the main menu every time: the view on his back, once
                // worked out from his drawn bones, is kept (config.ini [smartcam] riderback) and set at once
                // next time, together with showing him. Worked out anew each time and kept up to date.
                const std::string ini = g_dataDir + "\\config.ini";
                camhack::Orbit kept;
                char kb[160] = "";
                GetPrivateProfileStringA("smartcam", "riderback", "", kb, sizeof kb, ini.c_str());
                const bool hasKept = sscanf(kb, "%f %f %f %f %f", &kept.dist, &kept.ax, &kept.ay, &kept.sx, &kept.sy) == 5;
                if (hasKept) { ++g_partOrbitGen; camhack::snap(set, kept); g_focusCam = kept; }
                showRider();
                Vec e, f;
                std::vector<float> obj;
                Shot shot;
                camhack::Orbit cur, o;
                bool ok = false;
                for (int i = 0; i < 30 && !ok && gen == my && !life::quitting(); ++i) {   // (his bones a few frames after he is shown)
                    Sleep(i ? 60 : 120);
                    ok = viewNow(e, f, &obj) && camhack::get(set, cur) && boneShot("back", shot) && solveShot(set, shot, cur, o);
                }
                if (gen != my) return;
                if (!ok) { logf("riderback: no shot of the back (bones %d)", skeleton::ready()); return; }
                // (with a kept view the camera is already there: the worked-out one only where it differs visibly)
                if (hasKept && hasBefore) {
                    // solved relative to where the camera is now (the kept view): same frame, compare directly
                    const bool differs = fabsf(o.ax - kept.ax) > 2.f || fabsf(o.ay - kept.ay) > 2.f || fabsf(o.dist - kept.dist) > 0.08f ||
                                         fabsf(o.sx - kept.sx) > 0.05f || fabsf(o.sy - kept.sy) > 0.05f;
                    if (differs) camhack::glideTo(set, o, 0.35f);
                } else {
                    ++g_partOrbitGen;
                    camhack::snap(set, o);
                }
                char ob[160];
                snprintf(ob, sizeof ob, "%.4f %.3f %.3f %.4f %.4f", o.dist, o.ax, o.ay, o.sx, o.sy);
                WritePrivateProfileStringA("smartcam", "riderback", ob, ini.c_str());
                g_focusPart = "back";
                g_partFocused = true;
                g_focusCam = o;
                g_lastShot = shot; g_lastShotOk = true;
                graphics::subject(3);
                graphics::focusPoint(shot.q.x, shot.q.y, shot.q.z);
                Sleep(80);
                if (gen == my) partOrbit(set, shot, "back", g, false);   // (the mouse turns around his back)
            } else {
                ++g_partOrbitGen;
                g_partOrbiting = false;
                dimouse::setCapture(false);
                if (hasBefore) camhack::snap(set, before);
                hasBefore = false;
                if (riderWasGone && g_riderMenuHidden) { g_walkDesired = true; g_hideRider = true; publishRiderState(); }
                riderWasGone = false;
                g_focusPart.clear();
                g_partFocused = false;
                g_lastShotOk = false;
                graphics::subject(1);
                graphics::focusPoint(kBikeCentre.x, kBikeCentre.y, kBikeCentre.z);
            }
        });
}
