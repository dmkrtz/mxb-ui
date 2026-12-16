/*
 * mxbui_uitest.c - test plugin for the interface switch of MXB-UI's plugin API 3 (src/mxbui_plugin_api.h).
 * Not shipped. It registers WITHOUT publishing settings (like a drone plugin that only wants to know / set the state), logs every event and
 * every change of GetUiHidden() to <savePath>\mxbui_uitest\uitest.log, and executes commands from <savePath>\mxbui_uitest\uitest.cmd
 * (one word, the file is deleted afterwards): "set1", "set0", "toggle", "get" (log the state), "nohandle1" / "nohandle0" (SetUiHidden(0, x)).
 * Build: test/uiswitch-plugin/build.ps1
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <psapi.h>
#include "mxbui_plugin_api.h"

static const MXBUI_Api* g_ui = NULL;
static int g_h = 0;
static char g_dir[MAX_PATH], g_log[MAX_PATH], g_cmd[MAX_PATH], g_mode[32];
static volatile int g_run = 1, g_poll = 0, g_card = 0;
/* the core's export of the running core, like MXB TrackTalk finds it (src/pluginhud.h) */
static void* CoreExport(const char* name) {
    HMODULE mods[512]; DWORD need = 0; void* last = NULL; DWORD i;
    if (!EnumProcessModules(GetCurrentProcess(), mods, sizeof mods, &need)) return NULL;
    for (i = 0; i < need / sizeof(HMODULE) && i < 512; i++) {
        void* f = (void*)GetProcAddress(mods[i], name); int (*act)(void);
        if (!f) continue;
        act = (int (*)(void))(void*)GetProcAddress(mods[i], "MXBUI_CoreActive");
        if (act) { if (act()) return f; continue; }
        last = f;
    }
    return last;
}
static HANDLE g_thread = NULL;

static void Log(const char* fmt, ...) {
    FILE* f = fopen(g_log, "a"); if (!f) return;
    va_list a; SYSTEMTIME t; GetLocalTime(&t);
    fprintf(f, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_start(a, fmt); vfprintf(f, fmt, a); va_end(a); fputc('\n', f); fclose(f);
}
static void OnUiListener(int hidden, const char* by, void* user) { (void)user; Log("LISTENER (AddUiListener, game thread) hidden=%d by=%s", hidden, by); }
static void OnEvent(int h, const char* ev, void* user) { (void)h; (void)user; Log("EVENT (callback, game thread) %s", ev); }

static DWORD WINAPI Worker(LPVOID p) {
    int last = -1, lastCard = -99; ULONGLONG cardAt = 0; (void)p;
    while (g_run) {
        if (g_poll) { char ev[512]; int n; while ((n = g_ui->Poll(g_h, ev, sizeof ev)) > 0) Log("EVENT (Poll) %s", ev); }
        int now = g_ui->GetUiHidden();
        if (now != last) { Log("GetUiHidden() = %d", now); last = now; }
        FILE* f = fopen(g_cmd, "rb");
        if (f) {
            char w[32] = {0}; fread(w, 1, sizeof w - 1, f); fclose(f); DeleteFileA(g_cmd);
            for (char* c = w; *c; c++) if (*c < 'a' || *c > 'z') if (*c < '0' || *c > '9') *c = 0;
            int r = -9;
            if (!strcmp(w, "set1")) r = g_ui->SetUiHidden(g_h, 1);
            else if (!strcmp(w, "set0")) r = g_ui->SetUiHidden(g_h, 0);
            else if (!strcmp(w, "toggle")) r = g_ui->ToggleUiHidden(g_h);
            else if (!strcmp(w, "nohandle1")) r = g_ui->SetUiHidden(0, 1);
            else if (!strcmp(w, "nohandle0")) r = g_ui->SetUiHidden(0, 0);
            else if (!strcmp(w, "get")) r = g_ui->GetUiHidden();
            Log("command '%s' -> %d", w, r);
        }
        if (g_card && GetTickCount64() - cardAt >= 250) {   /* a status card like MXB TrackTalk's (mode "card"): the answer tells who draws it: 1 MXB-UI, 2 nobody (covered / hidden), 0 we would */
            int (*fn)(const char*, const char*) = (int (*)(const char*, const char*))CoreExport("MXBUI_PluginHud");
            cardAt = GetTickCount64();
            if (fn) { int r = fn("uitest", "{\"visible\":true,\"title\":\"UI switch test\",\"icon\":\"mic\",\"badge\":{\"text\":\"ON\",\"tone\":\"on\"},\"rows\":[{\"icon\":\"speaker\",\"text\":\"#7 Test rider\"}],\"hint\":\"card test\"}"); if (r != lastCard) { Log("PluginHud answer = %d (1 MXB-UI draws, 2 draw nothing, 0 draw your own)", r); lastCard = r; } }
        }
        Sleep(50);
    }
    return 0;
}

__declspec(dllexport) const char* GetModID(void) { return "mxbikes"; }
__declspec(dllexport) int GetModDataVersion(void) { return 8; }
__declspec(dllexport) int GetInterfaceVersion(void) { return 9; }
__declspec(dllexport) int Startup(char* savePath) {
    if (!MXBUI_UserDir(savePath ? savePath : ".", "mxbui_uitest", g_dir, sizeof g_dir)) strcpy(g_dir, ".\\");
    snprintf(g_log, sizeof g_log, "%suitest.log", g_dir); snprintf(g_cmd, sizeof g_cmd, "%suitest.cmd", g_dir);
    DeleteFileA(g_log);
    { char mp[MAX_PATH]; FILE* mf; snprintf(mp, sizeof mp, "%smode.txt", g_dir); if ((mf = fopen(mp, "rb")) != NULL) { fread(g_mode, 1, sizeof g_mode - 1, mf); fclose(mf); } }   /* mode.txt: "poll", "listener", "both"; plus "card": also a status card through MXBUI_PluginHud; empty = Register + callback */
    Log("mode '%s'", g_mode);
    g_ui = MXBUI_Load();
    if (!g_ui) { Log("MXB-UI not found"); return 0; }
    Log("MXB-UI found, API table version %d (needs 3 for the interface switch)", g_ui->version);
    if (g_ui->version < 3) return 0;
    if (strstr(g_mode, "listener")) {   /* mode "listener": no Register at all, only AddUiListener  */
        Log("listener mode: AddUiListener -> %d (no Register)", g_ui->AddUiListener(OnUiListener, NULL));
        g_thread = CreateThread(NULL, 0, Worker, NULL, 0, NULL);
        return 0;
    }
    g_h = g_ui->Register("uitest", "UI switch test", "1.0", "test");
    Log("registered, handle %d", g_h);
    if (strstr(g_mode, "both")) Log("also a listener: %d", g_ui->AddUiListener(OnUiListener, NULL));
    g_card = strstr(g_mode, "card") != NULL;
    g_poll = strstr(g_mode, "poll") != NULL;   /* mode "poll": no callback, events come through Poll() */
    if (g_h > 0 && !g_poll) g_ui->SetCallback(g_h, OnEvent, NULL);
    g_thread = CreateThread(NULL, 0, Worker, NULL, 0, NULL);
    return 0;
}
__declspec(dllexport) void Shutdown(void) {
    g_run = 0; if (g_thread) WaitForSingleObject(g_thread, 1000);
    if (g_ui) g_ui->RemoveUiListener(OnUiListener, NULL);
    if (g_ui && g_h) g_ui->Unregister(g_h);
}
