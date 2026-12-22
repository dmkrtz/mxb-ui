/*
 * mxbui_api6test.c - example / test plugin for the slots of MXB-UI's plugin API 6 (src/mxbui_plugin_api.h, SetSlot). Not shipped.
 * Puts a block "Bike extras" into the bike selection (slot "bikes"): rim colour, handguards, chain, a number, a button - DUMMY values only, nothing is
 * written into the game. It is what a memory plugin would do: SetSlot() describes the block, "set" / "press" events (with "slot") change the values, the
 * event {"type":"slot","on":true,"ctx":{"bike":...}} says what is chosen on the page (apply the values again - the game reloads the bike).
 * Logs every event to <savePath>\mxbui_api6test\api6test.log; commands from api6test.cmd in the same folder (one word, deleted afterwards):
 *   remove   SetSlot(h, "bikes", NULL)    add   SetSlot again      bad   SetSlot(h, "nope", json) (must return 0)
 * Build: test/api6-plugin/build.ps1
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "mxbui_plugin_api.h"

static const MXBUI_Api* g_ui = NULL;
static int g_h = 0;
static char g_dir[MAX_PATH], g_log[MAX_PATH], g_cmd[MAX_PATH];
static volatile int g_run = 1;
static HANDLE g_thread = NULL;
static char g_rim[16] = "#ff8800";
static int g_guards = 0, g_chain = 1, g_pressed = 0;
static double g_tension = 0.5;
static char g_bike[96] = "";

static void Log(const char* fmt, ...) {
    FILE* f = fopen(g_log, "a"); if (!f) return;
    va_list a; SYSTEMTIME t; GetLocalTime(&t);
    fprintf(f, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_start(a, fmt); vfprintf(f, fmt, a); va_end(a); fputc('\n', f); fclose(f);
}
static int Slot(void) {
    char js[2048];
    snprintf(js, sizeof js,
        "{\"title\":\"Bike extras\",\"items\":["
        "{\"type\":\"note\",\"text\":\"Chosen: %s (dummy values, nothing is changed in the game)\"},"
        "{\"type\":\"color\",\"id\":\"rim\",\"label\":\"Rim colour\",\"value\":\"%s\",\"palette\":[\"#ff8800\",\"#000000\",\"#ffffff\",\"#c0c0c0\",\"#e60000\"]},"
        "{\"type\":\"choice\",\"id\":\"guards\",\"label\":\"Handguards\",\"value\":%d,\"options\":[\"None\",\"Plastic\",\"Aluminium\"],\"style\":\"dropdown\"},"
        "{\"type\":\"toggle\",\"id\":\"chain\",\"label\":\"Gold chain\",\"value\":%s},"
        "{\"type\":\"number\",\"id\":\"tension\",\"label\":\"Chain tension\",\"value\":%.2f,\"min\":0,\"max\":1,\"step\":0.05,\"text\":\"%.0f %%\",\"slider\":true},"
        "{\"type\":\"button\",\"id\":\"reset\",\"label\":\"Reset (%d)\"}]}",
        g_bike[0] ? g_bike : "-", g_rim, g_guards, g_chain ? "true" : "false", g_tension, g_tension * 100, g_pressed);
    return g_ui->SetSlot(g_h, "bikes", js);
}
static const char* Describe(void) {   /* the plugin's own (empty) settings: only so the plugin has a page in the window */
    return "{\"pages\":[{\"id\":\"info\",\"label\":\"Info\"}],\"items\":[{\"type\":\"note\",\"text\":\"API 6 test: the block is in the bike selection.\"}]}";
}
static void Pick(const char* ev, const char* key, char* out, size_t n) {   /* the string value of "key" in a flat JSON event */
    char pat[48]; const char* p; size_t i = 0; snprintf(pat, sizeof pat, "\"%s\":\"", key); out[0] = 0;
    p = strstr(ev, pat); if (!p) return; p += strlen(pat);
    while (*p && *p != '"' && i + 1 < n) { if (*p == '\\' && p[1]) p++; out[i++] = *p++; }
    out[i] = 0;
}
static void OnEvent(int h, const char* ev, void* user) {
    char id[40], v[40];
    (void)user; (void)h;
    Log("EVENT %s", ev);
    if (strstr(ev, "\"type\":\"slot\"")) { Pick(ev, "bike", g_bike, sizeof g_bike); Slot(); return; }
    if (!strstr(ev, "\"slot\":\"bikes\"")) return;
    Pick(ev, "id", id, sizeof id);
    if (!strcmp(id, "rim")) { Pick(ev, "value", v, sizeof v); if (v[0] == '#') snprintf(g_rim, sizeof g_rim, "%s", v); }
    else if (!strcmp(id, "guards")) { const char* p = strstr(ev, "\"value\":"); if (p) g_guards = atoi(p + 8); }
    else if (!strcmp(id, "chain")) g_chain = strstr(ev, "\"value\":true") != NULL;
    else if (!strcmp(id, "tension")) { const char* p = strstr(ev, "\"value\":"); if (p) g_tension = atof(p + 8); }
    else if (!strcmp(id, "reset")) { g_pressed++; strcpy(g_rim, "#ff8800"); g_guards = 0; g_chain = 1; g_tension = 0.5; }
    Slot();
}
static DWORD WINAPI Worker(LPVOID p) {
    (void)p;
    while (g_run) {
        FILE* f = fopen(g_cmd, "rb");
        if (f) {
            char w[32] = {0}; char* c; int r = -9; fread(w, 1, sizeof w - 1, f); fclose(f); DeleteFileA(g_cmd);
            for (c = w; *c; c++) if ((*c < 'a' || *c > 'z') && (*c < '0' || *c > '9')) *c = 0;
            if (!strcmp(w, "remove")) r = g_ui->SetSlot(g_h, "bikes", NULL);
            else if (!strcmp(w, "add")) r = Slot();
            else if (!strcmp(w, "bad")) r = g_ui->SetSlot(g_h, "nope", "{\"items\":[]}");
            Log("command '%s' -> %d", w, r);
        }
        Sleep(50);
    }
    return 0;
}
__declspec(dllexport) const char* GetModID(void) { return "mxbikes"; }
__declspec(dllexport) int GetModDataVersion(void) { return 8; }
__declspec(dllexport) int GetInterfaceVersion(void) { return 9; }
__declspec(dllexport) int Startup(char* savePath) {
    if (!MXBUI_UserDir(savePath ? savePath : ".", "mxbui_api6test", g_dir, sizeof g_dir)) strcpy(g_dir, ".\\");
    snprintf(g_log, sizeof g_log, "%sapi6test.log", g_dir); snprintf(g_cmd, sizeof g_cmd, "%sapi6test.cmd", g_dir);
    DeleteFileA(g_log);
    g_ui = MXBUI_Load();
    if (!g_ui) { Log("MXB-UI not found"); return 0; }
    Log("MXB-UI table version %d, header version %d", g_ui->version, MXBUI_API_VERSION);
    if (g_ui->version < 6) { Log("no slots in this MXB-UI"); return 0; }
    g_h = g_ui->Register("api6test", "API 6 test", "1.0.0", "MXB-UI tests");
    g_ui->SetCallback(g_h, OnEvent, NULL);
    g_ui->Publish(g_h, Describe());
    Log("SetSlot -> %d", Slot());
    g_thread = CreateThread(NULL, 0, Worker, NULL, 0, NULL);
    return 0;
}
__declspec(dllexport) void Shutdown(void) {
    g_run = 0; if (g_thread) { WaitForSingleObject(g_thread, 1000); CloseHandle(g_thread); g_thread = NULL; }
    if (g_ui && g_h) g_ui->Unregister(g_h);
}
