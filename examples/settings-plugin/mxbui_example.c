/*
 * mxbui_example.c - a minimal MX Bikes plugin that puts its settings into the game's Settings > Plugins page of
 * MXB-UI (src/mxbui_plugin_api.h). Build: examples/settings-plugin/build.ps1 -> mxbui_example.dlo.
 *
 * It owns its settings and their file (<savePath>\mxbui_example\settings.ini - see MXBUI_UserDir): MXB-UI only shows them and reports what the
 * player did. Shows every item type once, three pages, profiles (presets), footer actions and a status line.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "mxbui_plugin_api.h"   /* src/ of MXB-UI (sdk/ in the download) */

typedef struct { int show; int mode; double scale; int freeze; char name[32]; char color[8]; char key[24]; int vk; } Settings;
static const Settings DEFAULTS = { 1, 1, 1.0, 5, "Rider", "#ff8800", "F5", 116 };
static const char* PROFILES[2] = { "Practice", "Race" };
static Settings g_s[2];                 /* one set per profile */
static int g_profile = 0, g_handle = 0;
static char g_ini[MAX_PATH], g_dir[MAX_PATH], g_page[16] = "general", g_status[96] = "";
static const MXBUI_Api* g_ui = NULL;

/* ---- file: [Practice] / [Race] sections, key=value (hand editing is fine; bad values fall back to the defaults) */
static void Load(void) {
    for (int p = 0; p < 2; p++) {
        Settings* s = &g_s[p]; char b[64]; *s = DEFAULTS;
        s->show = GetPrivateProfileIntA(PROFILES[p], "show", s->show, g_ini) != 0;
        s->mode = GetPrivateProfileIntA(PROFILES[p], "mode", s->mode, g_ini); if (s->mode < 0 || s->mode > 2) s->mode = DEFAULTS.mode;
        GetPrivateProfileStringA(PROFILES[p], "scale", "", b, sizeof b, g_ini); if (*b) { double v = atof(b); if (v >= 0.5 && v <= 3.0) s->scale = v; }
        s->freeze = GetPrivateProfileIntA(PROFILES[p], "freeze", s->freeze, g_ini); if (s->freeze < 0 || s->freeze > 30) s->freeze = DEFAULTS.freeze;
        GetPrivateProfileStringA(PROFILES[p], "name", DEFAULTS.name, s->name, sizeof s->name, g_ini);
        GetPrivateProfileStringA(PROFILES[p], "color", DEFAULTS.color, s->color, sizeof s->color, g_ini);
        GetPrivateProfileStringA(PROFILES[p], "key", DEFAULTS.key, s->key, sizeof s->key, g_ini);
        s->vk = GetPrivateProfileIntA(PROFILES[p], "vk", DEFAULTS.vk, g_ini);
    }
    g_profile = GetPrivateProfileIntA("General", "profile", 0, g_ini) == 1;
}
static void Save(void) {
    char b[64];
    for (int p = 0; p < 2; p++) {
        const Settings* s = &g_s[p];
        WritePrivateProfileStringA(PROFILES[p], "show", s->show ? "1" : "0", g_ini);
        sprintf(b, "%d", s->mode); WritePrivateProfileStringA(PROFILES[p], "mode", b, g_ini);
        sprintf(b, "%.2f", s->scale); WritePrivateProfileStringA(PROFILES[p], "scale", b, g_ini);
        sprintf(b, "%d", s->freeze); WritePrivateProfileStringA(PROFILES[p], "freeze", b, g_ini);
        WritePrivateProfileStringA(PROFILES[p], "name", s->name, g_ini);
        WritePrivateProfileStringA(PROFILES[p], "color", s->color, g_ini);
        WritePrivateProfileStringA(PROFILES[p], "key", s->key, g_ini);
        sprintf(b, "%d", s->vk); WritePrivateProfileStringA(PROFILES[p], "vk", b, g_ini);
    }
    WritePrivateProfileStringA("General", "profile", g_profile ? "1" : "0", g_ini);
    snprintf(g_status, sizeof g_status, "Saved (profile %s)", PROFILES[g_profile]);
}

/* ---- the description (JSON). Strings from the player are escaped. */
static void Esc(char* out, size_t n, const char* s) {
    size_t k = 0;
    for (; *s && k + 7 < n; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { out[k++] = '\\'; out[k++] = (char)c; }
        else if (c < 0x20) k += (size_t)sprintf(out + k, "\\u%04x", c);
        else out[k++] = (char)c;
    }
    out[k] = 0;
}
/* API 4 (MXB-UI 1.2.20): the key that opens the plugin window as the player set it - for a hint instead of a fixed "F8" */
static void Hint(char* out, size_t n) {
    char k[16] = "";
    if (g_ui && g_ui->version >= 4 && g_ui->GetSettingsKey(k, sizeof k) && *k) snprintf(out, n, "On the track: press %s or use Plugin settings in the pause menu.", k);
    else snprintf(out, n, "On the track: the pause menu entry Plugin settings opens this window.");
}
static void Publish(void) {
    static char js[8192]; char name[96], key[64], fz[16], hint[96];
    const Settings* s = &g_s[g_profile];
    Esc(name, sizeof name, s->name); Esc(key, sizeof key, s->key); Hint(hint, sizeof hint);
    if (s->freeze) snprintf(fz, sizeof fz, "%d s", s->freeze); else strcpy(fz, "Off");
    int n = snprintf(js, sizeof js,
        "{\"pages\":[{\"id\":\"general\",\"label\":\"General\",\"group\":\"Example\"},{\"id\":\"display\",\"label\":\"Display\",\"group\":\"Example\"},"
        "{\"id\":\"keys\",\"label\":\"Hotkeys\",\"group\":\"Input\"}],\"page\":\"%s\",\"items\":[", g_page);
    if (!strcmp(g_page, "display"))
        n += snprintf(js + n, sizeof js - n,
            "{\"type\":\"heading\",\"label\":\"Display\"},"
            "{\"type\":\"number\",\"id\":\"scale\",\"label\":\"Scale\",\"value\":%.2f,\"min\":0.5,\"max\":3,\"step\":0.05,\"text\":\"%.2fx\",\"slider\":true,\"modified\":%s},"
            "{\"type\":\"color\",\"id\":\"color\",\"label\":\"Color\",\"value\":\"%s\"},"
            "{\"type\":\"note\",\"text\":\"This example plugin draws nothing - it only shows how settings get into this page.\"}",
            s->scale, s->scale, s->scale != DEFAULTS.scale ? "true" : "false", s->color);
    else if (!strcmp(g_page, "keys"))
        n += snprintf(js + n, sizeof js - n,
            "{\"type\":\"heading\",\"label\":\"Hotkeys\"},{\"type\":\"key\",\"id\":\"key\",\"label\":\"Show/hide\",\"text\":\"%s\",\"tooltip\":\"Click, then press a key\"}", key);
    else
        n += snprintf(js + n, sizeof js - n,
            "{\"type\":\"heading\",\"label\":\"General\"},"
            "{\"type\":\"note\",\"text\":\"%s\"},"
            "{\"type\":\"toggle\",\"id\":\"show\",\"label\":\"Show widget\",\"value\":%s,\"modified\":%s},"
            "{\"type\":\"choice\",\"id\":\"mode\",\"label\":\"Mode\",\"value\":%d,\"options\":[\"Off\",\"Compact\",\"Full\"]},"
            "{\"type\":\"stepper\",\"id\":\"freeze\",\"label\":\"Freeze\",\"text\":\"%s\",\"enabled\":%s},"
            "{\"type\":\"text\",\"id\":\"name\",\"label\":\"Name\",\"value\":\"%s\",\"maxlen\":31},"
            "{\"type\":\"button\",\"id\":\"reset_all\",\"label\":\"Reset all profiles\",\"confirm\":\"reset both profiles\"},"
            "{\"type\":\"button\",\"id\":\"hide_ui\",\"label\":\"Hide the interface (API 3)\",\"tooltip\":\"The player's key Ctrl+Shift+I shows it again\"},"
            "{\"type\":\"link\",\"id\":\"docs\",\"label\":\"Documentation\",\"text\":\"https://dmkrtz.github.io/mxb-ui/plugins.html\"}",
            hint, s->show ? "true" : "false", s->show != DEFAULTS.show ? "true" : "false", s->mode,
            fz, s->mode ? "true" : "false", name);
    snprintf(js + n, sizeof js - n,
        "],\"profiles\":{\"label\":\"Profile\",\"list\":[\"Practice\",\"Race\"],\"active\":%d},"
        "\"actions\":[{\"id\":\"reset_page\",\"label\":\"Reset page\"},{\"id\":\"copy\",\"label\":\"Copy to other profile\"}],"
        "\"status\":\"%s\"}", g_profile, g_status);
    if (g_ui) g_ui->Publish(g_handle, js);
}

/* ---- events: tiny JSON field readers (the events are small and flat) */
static int Str(const char* ev, const char* key, char* out, size_t n) {
    char k[40]; snprintf(k, sizeof k, "\"%s\":\"", key);
    const char* p = strstr(ev, k); size_t i = 0; if (!p) return 0;
    for (p += strlen(k); *p && *p != '"' && i + 1 < n; p++) { if (*p == '\\' && p[1]) p++; out[i++] = *p; }
    out[i] = 0; return 1;
}
static int Num(const char* ev, const char* key, double* v) {
    char k[40]; snprintf(k, sizeof k, "\"%s\":", key);
    const char* p = strstr(ev, k); if (!p) return 0;
    p += strlen(k); if (!strncmp(p, "true", 4)) { *v = 1; return 1; } if (!strncmp(p, "false", 5)) { *v = 0; return 1; }
    *v = atof(p); return 1;
}
static void OnEvent(int h, const char* ev, void* user) {
    char type[16] = "", id[24] = "", sv[64] = ""; double v = 0; Settings* s = &g_s[g_profile];
    (void)h; (void)user;
    Str(ev, "type", type, sizeof type); Str(ev, "id", id, sizeof id);
    if (!strcmp(type, "open") || !strcmp(type, "page")) { if (Str(ev, "page", sv, sizeof sv) && *sv) snprintf(g_page, sizeof g_page, "%s", sv); }
    else if (!strcmp(type, "close")) { Save(); }
    else if (!strcmp(type, "set")) {
        if (!strcmp(id, "show") && Num(ev, "value", &v)) s->show = v != 0;
        else if (!strcmp(id, "mode") && Num(ev, "value", &v) && v >= 0 && v <= 2) s->mode = (int)v;
        else if (!strcmp(id, "scale") && Num(ev, "value", &v) && v >= 0.5 && v <= 3) s->scale = v;
        else if (!strcmp(id, "name") && Str(ev, "value", sv, sizeof sv)) snprintf(s->name, sizeof s->name, "%s", sv);
        else if (!strcmp(id, "color") && Str(ev, "value", sv, sizeof sv) && strlen(sv) == 7) snprintf(s->color, sizeof s->color, "%s", sv);
        if (strcmp(id, "scale") != 0) Save();   /* the slider sends many values while dragged: saved on "close" instead */
    }
    else if (!strcmp(type, "step") && !strcmp(id, "freeze") && Num(ev, "dir", &v)) { s->freeze += v > 0 ? 1 : -1; if (s->freeze < 0) s->freeze = 0; if (s->freeze > 30) s->freeze = 30; Save(); }
    else if (!strcmp(type, "bind") && Str(ev, "key", sv, sizeof sv)) { snprintf(s->key, sizeof s->key, "%s", sv); if (Num(ev, "vk", &v)) s->vk = (int)v; Save(); }
    else if (!strcmp(type, "profile") && Num(ev, "index", &v) && (v == 0 || v == 1)) { g_profile = (int)v; Save(); }
    else if (!strcmp(type, "press") && !strcmp(id, "docs")) ShellExecuteA(NULL, "open", "https://dmkrtz.github.io/mxb-ui/plugins.html", NULL, NULL, SW_SHOWNORMAL);   /* a link: open it yourself */
    else if (!strcmp(type, "press") && !strcmp(id, "reset_all")) { g_s[0] = g_s[1] = DEFAULTS; Save(); snprintf(g_status, sizeof g_status, "Both profiles reset"); }
    /* the interface switch (API 3, MXB-UI 1.1.11): hide everything MXB-UI draws, e.g. for a drone view or a photo - check api->version first.
       Whoever hides it should show it again; the player's key (Ctrl+Shift+I) always works. */
    else if (!strcmp(type, "press") && !strcmp(id, "hide_ui")) {
        if (g_ui && g_ui->version >= 3) g_ui->SetUiHidden(g_handle, 1); else snprintf(g_status, sizeof g_status, "Needs MXB-UI 1.1.11 or newer");
    }
    /* every change of the switch reaches every registered plugin (also one without settings): {"type":"ui","hidden":true,"by":"key"} */
    else if (!strcmp(type, "ui")) { Num(ev, "hidden", &v); Str(ev, "by", sv, sizeof sv); snprintf(g_status, sizeof g_status, "Interface %s (by %s)", v != 0 ? "hidden" : "shown", *sv ? sv : "-"); }
    /* API 4: the plugin window opened / closed / shows another page: {"type":"window","on":true,"side":false,"plugin":"mxbui_example","page":"keys"}
       (to open it yourself, e.g. from your own menu: if (api->version >= 4) api->OpenWindow(handle, "keys"); - rarely, never unasked) */
    else if (!strcmp(type, "window")) { Num(ev, "on", &v); Str(ev, "plugin", sv, sizeof sv); snprintf(g_status, sizeof g_status, "Plugin window %s%s%s", v != 0 ? "open" : "closed", *sv ? ": " : "", sv); }
    else if (!strcmp(type, "action")) {
        if (!strcmp(id, "copy")) { g_s[1 - g_profile] = *s; Save(); snprintf(g_status, sizeof g_status, "Copied to %s", PROFILES[1 - g_profile]); }
        else if (!strcmp(id, "reset_page")) {
            if (!strcmp(g_page, "display")) { s->scale = DEFAULTS.scale; memcpy(s->color, DEFAULTS.color, sizeof s->color); }
            else if (!strcmp(g_page, "keys")) { memcpy(s->key, DEFAULTS.key, sizeof s->key); s->vk = DEFAULTS.vk; }
            else { s->show = DEFAULTS.show; s->mode = DEFAULTS.mode; s->freeze = DEFAULTS.freeze; memcpy(s->name, DEFAULTS.name, sizeof s->name); }
            Save(); snprintf(g_status, sizeof g_status, "Page reset");
        }
    }
    Publish();
}

/* ---- MX Bikes plugin interface (only what is needed to be loaded) */
__declspec(dllexport) const char* GetModID(void) { return "mxbikes"; }
__declspec(dllexport) int GetModDataVersion(void) { return 8; }
__declspec(dllexport) int GetInterfaceVersion(void) { return 9; }
__declspec(dllexport) int Startup(char* savePath) {
    /* the player's settings: <savePath>\mxbui_example\ (Documents\PiBoSo\MX Bikes\mxbui_example\) */
    if (!MXBUI_UserDir(savePath ? savePath : ".", "mxbui_example", g_dir, sizeof g_dir)) strcpy(g_dir, ".\\");
    snprintf(g_ini, sizeof g_ini, "%ssettings.ini", g_dir);
    Load();
    if ((g_ui = MXBUI_Load()) != NULL && (g_handle = g_ui->Register("mxbui_example", "Settings example", "1.0", "MXB-UI")) > 0) {
        g_ui->SetCallback(g_handle, OnEvent, NULL);
        Publish();
    }
    {   /* one line in startup.log (same folder): was MXB-UI found? */
        char lp[MAX_PATH]; FILE* f; snprintf(lp, sizeof lp, "%sstartup.log", g_dir);
        if ((f = fopen(lp, "w")) != NULL) { fprintf(f, "Startup: MXB-UI %s, handle %d\n", g_ui ? "found" : "not found", g_handle); fclose(f); }
    }
    return 0;    /* 0 = load the plugin, no telemetry wanted (-1 would tell the game not to load it) */
}
__declspec(dllexport) void Shutdown(void) { if (g_ui && g_handle) { Save(); g_ui->Unregister(g_handle); } }
