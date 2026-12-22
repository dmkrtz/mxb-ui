// MXB-UI <-> optional modules (camera / sun / rider / graphics from the old UI). Separate translation units
// (src/modules/*.cpp), linked into the core. Everything here runs on the game thread unless noted.
#pragma once

namespace modhost {
struct Host {
    void (*log)(const char* line);            // into htmlui.log
    void (*post)(const char* json);           // a message to the page (UTF-8 JSON)
    bool (*mouseOnUi)();                       // the HTML layer has the mouse (the game's 3D view must not get it)
    unsigned (*lastGameDrag)();                // GetTickCount() of the last mouse drag on the game's 3D view
};
struct Addresses { void* cam0; void* cam1; void* lights; void* lightsEnd; };
// dataDir: <save path>\mxb-ui\modules (config.ini, ui\scene.json); savePath: Documents\PiBoSo\MX Bikes
void start(const Host& host, const Addresses& a, const char* dataDir, const char* savePath, bool reloaded);
void stop();                                  // hooks off, threads ended (before the core is unloaded)
void pageReady();                             // the page (re)loaded: send the kept messages again
void frame();                                 // once per UI frame
void swapFrame();                             // the game's SwapBuffers (GL thread, once per frame; the core's hook calls it)
void screen(const char* topDialog);           // the top dialog changed (main_menu, idd_bikechoose, idd_viewer, ...)
void track(bool on);                          // a track is loaded (riding) / back in the menus
void musicAway(bool away);                    // left the main menus (server: connecting / pit / track, testing, replay) / back in them
void focusArea(float l, float t, float r, float b);   // the free part of the picture (0..1, y down) for it: beside the menu and the plugin window
void pluginFocus(bool on, float x, float y, float z, float radius, float height);   // plugin API 5 (SetSceneFocus): depth of field on a point of the 3D menu scene
void beforeClick(const char* dialog, const char* item);   // the game's button is about to be clicked (camera set handoff)
void escape();
void gameExit();                              // the game is about to exit (it saves the profile): our camera values out
void field(const char* item);                 // bike selection: a field was opened / changed (smart camera)
void fieldClosed(const char* item);
void musicState(const char* json);          // "music	{json}" from the page: the player's state
void headingFromPage(const char* s);          // "heading<TAB><key><TAB><value>" from the page: the dead zone / linearity / smoothing of Heading (module "Heading dead zone")
bool audible();                             // music plays: keep the page awake (no freeze)
bool padStick(float x, float y, bool r3, bool l3);   // right stick (-1..1, up +) + R3 / L3: true = the camera took it (bike selection, viewer)           // bike selection: a dropdown closed (smart camera back to the own view)
void nativeUi(bool on);                    // classic interface (F9) on / off: the menu effects step aside
bool input(bool realInput);                   // key / click / move / pad: true = swallowed (it ended the showcase)
bool showcaseOn();
bool curtainWanted();                         // the start curtain is wanted (the menu may not be drawn yet)
bool curtain();                               // the start curtain is on (also drawn into the game's picture)
void riderBack(bool on);                      // profile editing open in the main menu: camera on the rider's back
// old overlay hotkeys (scene panel): Ctrl+Shift + arrows / + / - / Page Up / Page Down / R / wheel (camera),
// Ctrl+Alt + arrows / + / - (sun). wheel: notches (+1 up). true = used.
bool hotkey(int vk, bool ctrl, bool shift, bool alt, int wheel);
bool modsOn();                                // module "MXB-Mods": the mods widget in the main menu (src/mxbmods.h)
int crashReports(); void setCrashReports(int v);   // crash reports (crash.h): 0 ask after a crash, 1 send automatically, 2 off
int modsStyle();                              // its look: 0 like the main menu, 1 a window (the theme's dialogs)
bool chatOn();                                // module "Better chat" on
bool customBackground();                      // an own menu background is installed (misc\bg.pkz / misc\bg\) - no colouring
int backgroundIndex(); void setBackgroundIndex(int i);   // menu background colour: 0 game default, 1 black, 2 graphite, 3 night blue, 4 warm dark
void chatLog(int x, int y, int w, int h);
int chatValue(const char* key);               // better chat: one setting (e.g. "qc", "qcbtn", "qchold")
int chatKeyDik();                              // the game's chat key as DirectInput code (controls.txt CTRL_CHAT; 20 = T), 0 = not a key
std::string chatAutoJson();                    // the game's 10 auto chat messages (JSON array)
void chatTheme(const char* spec);             // better chat: the active theme + what it says ("name=..;design=classic;gap=8;..." from the page)
int chatConfigVersion();                      // better chat: changes with every setting (page "Chat")
std::string chatConfigJson();                 // better chat: all settings for the page
bool wantsFloat();                            // a module is on and a 3D menu is shown (F8 window there)
// module "Online Services" (src/online.h): ON (public) unless the player switches it off - it sends the own GUID, name
// and server; the welcome dialog says so, the page "Online" switches it off / anonymous / deletes the data
bool onlineOn(); void setOnlineOn(bool on);
int onlineVisibility();                        // 0 = anonymous (counts only), 1 = public (name + GUID shown, Steam avatar)
void setOnlineVisibility(bool pub);
std::string onlineInstallId();                 // 32 hex characters, random per installation (config.ini [online])
bool onlineTakeDelete();                       // "Delete my data" was pressed (once)
std::string onlineLanAddr();
void setOnlineListOn(bool on);                  // (the first-start window: "Off" switches this off, too)
bool onlineListOn();                           // share the server list (config.ini [online] serverlist, default on: only public server data)
void onlineListStatus(const std::string& text);                   // config.ini [online] lan_addr: public ip:port of a server in the player's own network (else "")
void onlineStatus(const std::string& text);    // status line on the page (what was sent last, errors)
// settings page "MXB-UI": the plugin registration lives in the core; it asks for the description / sends events
const char* describe();                       // JSON description (pages Modules / Camera / Sun / Rider)
void event(const char* json);                 // {"type":"set"/"press",...}
bool dirty();                                 // the description changed since the last describe()
}  // namespace modhost
