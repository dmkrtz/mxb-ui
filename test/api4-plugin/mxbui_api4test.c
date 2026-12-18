/*
 * mxbui_api4test.c - test plugin for the plugin window of MXB-UI's plugin API 4 (src/mxbui_plugin_api.h). Not shipped.
 * Registers "api4test" with two pages (so the window has something to show), logs every event, every change of GetInputCapture() /
 * GetWindowState() and the settings key to <savePath>\mxbui_api4test\api4test.log, and executes commands from api4test.cmd in the same
 * folder (one word, the file is deleted afterwards):
 *   open        OpenWindow(h, "")            openp2   OpenWindow(h, "second")        openbad  OpenWindow(h, "no way!") (must return 0)
 *   close       CloseWindow(h)               state    log GetWindowState / GetInputCapture / GetSettingsKey now
 *   hide1/hide0 SetUiHidden(h, 1/0)          openno   OpenWindow(0, "") (unknown handle, must return 0)
 * Build: test/api4-plugin/build.ps1  (a build against the API 3 header: -OldHeader <file>, to prove that API 3 callers still work)
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include "mxbui_plugin_api.h"

static const MXBUI_Api* g_ui = NULL;
static int g_h = 0;
static char g_dir[MAX_PATH], g_log[MAX_PATH], g_cmd[MAX_PATH];
static volatile int g_run = 1;
static HANDLE g_thread = NULL;
static int g_toggle = 1;

static void Log(const char* fmt, ...) {
    FILE* f = fopen(g_log, "a"); if (!f) return;
    va_list a; SYSTEMTIME t; GetLocalTime(&t);
    fprintf(f, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_start(a, fmt); vfprintf(f, fmt, a); va_end(a); fputc('\n', f); fclose(f);
}
static const char* Describe(void) {
    return "{\"pages\":[{\"id\":\"first\",\"label\":\"First page\"},{\"id\":\"second\",\"label\":\"Second page\"}],"
           "\"page\":\"first\",\"items\":[{\"type\":\"heading\",\"label\":\"API 4 test\"},"
           "{\"type\":\"toggle\",\"id\":\"t\",\"label\":\"A toggle\",\"value\":true},"
           "{\"type\":\"note\",\"text\":\"Opened by OpenWindow - the window follows the plugin's own request.\"}]}";
}
static void OnEvent(int h, const char* ev, void* user) {
    (void)user;
    Log("EVENT %s", ev);
    if (strstr(ev, "\"type\":\"page\"") || strstr(ev, "\"type\":\"open\"")) g_ui->Publish(h, Describe());
}
#if MXBUI_API_VERSION >= 4
static void StateLine(const char* why) {
    MXBUI_WindowState s; char key[16];
    int cap = g_ui->GetInputCapture(), vk = g_ui->GetSettingsKey(key, sizeof key);
    memset(&s, 0, sizeof s); s.size = (int)sizeof s;
    g_ui->GetWindowState(g_h, &s);
    Log("%s: window open=%d side=%d shown=%d mine=%d plugin='%s' page='%s' | capture=%d (keys %d, pad %d) | settings key '%s' vk=%d",
        why, s.open, s.side, s.shown, s.mine, s.plugin, s.page, cap, cap & MXBUI_CAPTURE_KEYS ? 1 : 0, cap & MXBUI_CAPTURE_PAD ? 1 : 0, key, vk);
}
#endif
static DWORD WINAPI Worker(LPVOID p) {
    int lastCap = -1, lastOpen = -1, lastMine = -1; (void)p; (void)lastCap; (void)lastOpen; (void)lastMine;
    while (g_run) {
#if MXBUI_API_VERSION >= 4
        if (g_ui->version >= 4) {
            MXBUI_WindowState s; int cap = g_ui->GetInputCapture();
            memset(&s, 0, sizeof s); s.size = (int)sizeof s; g_ui->GetWindowState(g_h, &s);
            if (cap != lastCap || s.open != lastOpen || s.mine != lastMine) { StateLine("changed"); lastCap = cap; lastOpen = s.open; lastMine = s.mine; }
        }
#endif
        {
            FILE* f = fopen(g_cmd, "rb");
            if (f) {
                char w[32] = {0}; char* c; int r = -9; fread(w, 1, sizeof w - 1, f); fclose(f); DeleteFileA(g_cmd);
                for (c = w; *c; c++) if ((*c < 'a' || *c > 'z') && (*c < '0' || *c > '9')) *c = 0;
#if MXBUI_API_VERSION >= 4
                if (g_ui->version >= 4) {
                    if (!strcmp(w, "open")) r = g_ui->OpenWindow(g_h, "");
                    else if (!strcmp(w, "openp2")) r = g_ui->OpenWindow(g_h, "second");
                    else if (!strcmp(w, "openbad")) r = g_ui->OpenWindow(g_h, "no way!");
                    else if (!strcmp(w, "openno")) r = g_ui->OpenWindow(0, "");
                    else if (!strcmp(w, "close")) r = g_ui->CloseWindow(g_h);
                    else if (!strcmp(w, "state")) { StateLine("state"); r = 0; }
                }
#endif
                if (!strcmp(w, "hide1")) r = g_ui->SetUiHidden(g_h, 1);
                else if (!strcmp(w, "hide0")) r = g_ui->SetUiHidden(g_h, 0);
                else if (!strcmp(w, "toggle")) r = g_toggle = !g_toggle;
                Log("command '%s' -> %d", w, r);
            }
        }
        Sleep(50);
    }
    return 0;
}

__declspec(dllexport) const char* GetModID(void) { return "mxbikes"; }
__declspec(dllexport) int GetModDataVersion(void) { return 8; }
__declspec(dllexport) int GetInterfaceVersion(void) { return 9; }
__declspec(dllexport) int Startup(char* savePath) {
    if (!MXBUI_UserDir(savePath ? savePath : ".", "mxbui_api4test", g_dir, sizeof g_dir)) strcpy(g_dir, ".\\");
    snprintf(g_log, sizeof g_log, "%sapi4test.log", g_dir); snprintf(g_cmd, sizeof g_cmd, "%sapi4test.cmd", g_dir);
    DeleteFileA(g_log);
    g_ui = MXBUI_Load();
    if (!g_ui) { Log("MXB-UI not found"); return 0; }
    Log("MXB-UI table version %d, header version %d", g_ui->version, MXBUI_API_VERSION);
    g_h = g_ui->Register("api4test", "API 4 test", "1.0.0", "MXB-UI tests");
    g_ui->SetCallback(g_h, OnEvent, NULL);
    g_ui->Publish(g_h, Describe());
    g_thread = CreateThread(NULL, 0, Worker, NULL, 0, NULL);
    return 0;
}
__declspec(dllexport) void Shutdown(void) {
    g_run = 0; if (g_thread) { WaitForSingleObject(g_thread, 1000); CloseHandle(g_thread); g_thread = NULL; }
    if (g_ui && g_h) g_ui->Unregister(g_h);
}
