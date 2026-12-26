// Interface between the loader (plugins\mxb_htmlui.dlo: what the game loads) and the core (mxbui_core.dll: everything
// else). The loader stays loaded and small; the core can be replaced while the game runs (update or development reload).
// The registry of other plugins' settings (mxbui_plugin_api.h) lives in the loader, so their handles and callbacks
// survive a reload.
#pragma once
#include <wchar.h>
#include <stddef.h>
#include "mxbui_plugin_api.h"

#define MXBUI_HOST_VERSION 1   // (stays 1: older cores refuse another number - the loader 6 additions at the end of the table are told by "size")

// InputCapture(flags): the bits of MXBUI_CAPTURE_* (mxbui_plugin_api.h) plus this one - "the plugin window can open now" (HTML layer on and the page ready)
#define MXBUI_HOSTCAP_CAN_OPEN 0x100

typedef struct MXBUI_Host {
    int size;                      // sizeof(MXBUI_Host)
    int version;                   // MXBUI_HOST_VERSION
    int loaderVersion;             // MXBUI_LOADER_VERSION of the loader
    int reloaded;                  // 1: started by a reload in the running game (log: append, no new start-up)
    const wchar_t* pluginDir;      // ...\plugins\  (folder of the .dlo, ends with a backslash)
    const wchar_t* installDir;     // ...\plugins\mxb_htmlui_data\  (htmlui.ini, WebView2Loader.dll, web\ of the installation)
    const wchar_t* coreDir;        // folder of this core: installDir or %LOCALAPPDATA%\MXBikesHtmlUI\versions\<x.y.z>\  (has web\)
    const char* savePath;          // the game's save path (Startup argument)
    // log lines of the loader go into the core's log while one runs
    void (*SetLogger)(void (*log)(const char* line));
    // other plugins' settings (page "Plugins")
    void (*ExtFromPage)(const char* msg);   // "plugin\t<handle>\t<event json>" from the page
    void (*ExtPageReady)(void);             // page (re)loaded: send everything again
    // once per frame: callbacks to the plugins, then the messages for the page (UTF-8 JSON) via post();
    // dump() gets the raw description of a changed plugin (test mode writes it to a file)
    void (*ExtFlush)(int pageReady, void (*post)(const char* json, void* ctx),
                     void (*dump)(const char* id, const char* json, size_t len, void* ctx), void* ctx);
    void (*ExtVersions)(char* out, int size);   // "Name 1.0 - Other 2.1" of the registered plugins (version badge)
    // hot reload: switch to the core in coreDir (NULL: the same one again) at the start of the next frame
    void (*RequestReload)(const wchar_t* coreDir);
    // the core calls this first thing in every UI frame. Returns 1 if the core was just replaced: the caller (the old
    // core) then only passes the frame on to the game and touches nothing else.
    int (*SafePoint)(void);
    // ---- loader 6 (a core checks host->size >= sizeof(MXBUI_Host)): the interface switch of the plugin API. The state lives in the loader
    // (it survives a core reload); SetUiHidden queues the event for every registered plugin. by: "key" or a text of the caller.
    int (*UiHidden)(void);
    void (*SetUiHidden)(int hidden, const char* by);
    // ---- loader 7 (a core checks host->size >= MXBUI_HOST_SIZE_V7): the plugin API 4. The core reports, the loader answers the plugins (so the
    // answers survive a core reload). WindowState: the plugin window opened / closed (side = docked in the menus), at every change;
    // InputCapture: MXBUI_CAPTURE_* bits, every frame; SettingsKey: the key of the plugin window (Windows key code, 0 = none), at start.
    void (*WindowState)(int open, int side);
    void (*InputCapture)(int flags);
    void (*SettingsKey)(int vk);
    // ---- loader 8 (a core checks host->size >= MXBUI_HOST_SIZE_V8): the plugin API 5. SceneFocus: asked every frame; 1 = a plugin wants the depth of field on
    // a point (world metres) in the 3D menu right now (SetSceneFocus), 0 = none.
    int (*SceneFocus)(float* xyz);   // 5 floats: xyz[0..2] = the point, xyz[3] = the radius around it, xyz[4] = the reach up / down (metres, 0 = not given)
    // ---- loader 9 (a core checks host->size >= MXBUI_HOST_SIZE_V9): where the plugin window is (client pixels), at every change; for GetWindowState.
    void (*WindowRect)(int x, int y, int w, int h);
} MXBUI_Host;

// loader 6 ends with SetUiHidden, loader 7 with SettingsKey: a core runs with the shorter tables, too (without what the missing part brings)
#define MXBUI_HOST_SIZE_V6 ((int)(offsetof(MXBUI_Host, SetUiHidden) + sizeof(void (*)(int, const char*))))
#define MXBUI_HOST_SIZE_V7 ((int)(offsetof(MXBUI_Host, SettingsKey) + sizeof(void (*)(int))))
#define MXBUI_HOST_SIZE_V8 ((int)(offsetof(MXBUI_Host, SceneFocus) + sizeof(int (*)(float*))))
#define MXBUI_HOST_SIZE_V9 ((int)(offsetof(MXBUI_Host, WindowRect) + sizeof(void (*)(int, int, int, int))))
// the table of loader 4 / 5 ends with SafePoint: a core runs with that size, too (without the interface switch in the plugin API)
#define MXBUI_HOST_SIZE_V1 ((int)(offsetof(MXBUI_Host, SafePoint) + sizeof(int (*)(void))))

// Exports of the core
typedef int (*MXBUI_CoreStartFn)(const MXBUI_Host* host);   // 0 = running, otherwise passive (signature scan failed ...)
typedef void (*MXBUI_CoreStopFn)(void);                      // undo everything; the module stays loaded
typedef const char* (*MXBUI_CoreVersionFn)(void);
// race data of the game's plugin interface (loader 4+), handed on unchanged: id = one of MXBUI_GAME_*; a / an = the data and its size,
// b / bn / c = the array, its element size and count (classification, track positions, centerline)
typedef void (*MXBUI_CoreGameFn)(int id, const void* a, int an, const void* b, int bn, int c);
enum { MXBUI_GAME_EVENT = 1, MXBUI_GAME_DEINIT, MXBUI_GAME_ADDENTRY, MXBUI_GAME_REMOVEENTRY, MXBUI_GAME_SESSION, MXBUI_GAME_LAP,
       MXBUI_GAME_COMMUNICATION, MXBUI_GAME_CLASSIFICATION, MXBUI_GAME_TRACKPOSITION, MXBUI_GAME_CENTERLINE, MXBUI_GAME_SESSIONSTATE };
