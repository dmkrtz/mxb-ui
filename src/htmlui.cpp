// mxb_htmlui.dlo - HTML user interface for MX Bikes (Standalone beta21g)
//
// Principle (details: Documentation\MXBIKES-HTMLUI-ANALYSIS.md):
//  * The native UI remains the source of truth. We read its state (dialog stack, items, page)
//    and trigger actions via the engine's own event function post_event() - exactly the
//    path a real mouse click takes.
//  * Switching: the two CALLs in the frame function (UI input, UI draw) are redirected to
//    our functions. In classic mode we simply call the original.
//    In HTML mode native UI input and native drawing are paused; the dialog logic
//    (callbacks, msg 5 per frame) keeps running.
//  * Rendering: WebView2 (Edge) in "visual hosting" mode, placed via DirectComposition as a
//    transparent layer over the OpenGL image. Mouse input arrives via window subclassing.
//  * Safety: patching only happens for an exactly matching EXE (fingerprint + original bytes),
//    otherwise the plugin stays passive. On shutdown the original bytes are written back.

#define WIN32_LEAN_AND_MEAN
#include <charconv>
#define NOMINMAX
#include <winsock2.h>   // (before windows.h: online.h watches the game's sendto)
#include <ws2tcpip.h>
#include <windows.h>
#include <cmath>
#include <objbase.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <dcomp.h>
#include <GL/gl.h>
#include <stdio.h>
#include <share.h>
#include <stdint.h>
#include <string>
#include <vector>
#include <algorithm>
#include <unordered_map>
#include <atomic>
#include "WebView2.h"
#include <MinHook.h>
#include "prof.h"
#include "mouse_ownership.h"
#include "offsets.h"
#include "mxbui_plugin_api.h"
#include "version.h"
#include "host.h"
#include "sigs.h"
#include "modules/modhost.h"   // optional modules (src/modules)
#include "modules/ytedge.h"    // (the ad / tracking addresses the WebView never loads: kBlockedUrls)

// ---------------------------------------------------------------------------
// IIDs (mingw does not know the WebView2 IIDs -> copied from WebView2.h)
// ---------------------------------------------------------------------------
static const IID kIID_Env      = {0xb96d755e,0x0319,0x4e92,{0xa2,0x96,0x23,0x43,0x6f,0x46,0xa1,0xfc}};
static const IID kIID_Settings3 = {0xfdb5ab74,0xaf33,0x4854,{0x84,0xf0,0x0a,0x63,0x1d,0xeb,0x5e,0xba}};
static const IID kIID_Env3     = {0x80a22ae3,0xbe7c,0x4ce2,{0xaf,0xe1,0x5a,0x50,0x05,0x6c,0xde,0xeb}};
static const IID kIID_Ctrl     = {0x4d00c0d1,0x9434,0x4eb6,{0x80,0x78,0x86,0x97,0xa5,0x60,0x33,0x4f}};
static const IID kIID_Ctrl2    = {0xc979903e,0xd4ca,0x4228,{0x92,0xeb,0x47,0xee,0x3f,0xa9,0x6e,0xab}};
static const IID kIID_Ctrl3    = {0xf9614724,0x5d2b,0x41dc,{0xae,0xf7,0x73,0xd6,0x2b,0x51,0x54,0x3b}};
static const IID kIID_WV2_3    = {0xa0d6df20,0x3b92,0x416d,{0xaa,0x0c,0x43,0x7a,0x9c,0x72,0x78,0x57}};
static const IID kIID_EnvDone  = {0x4e8a3389,0xc9d8,0x4bd2,{0xb6,0xb5,0x12,0x4f,0xee,0x6c,0xc1,0x4d}};
static const IID kIID_CompDone = {0x02fab84b,0x1428,0x4fb7,{0xb6,0xb4,0x1b,0x2e,0x64,0x73,0x61,0x84}};
static const IID kIID_MsgRecv  = {0x57213f19,0x00e6,0x49fa,{0x8e,0x07,0x89,0x8e,0xa0,0x1e,0xcb,0xd2}};
static const IID kIID_NavDone  = {0xd33a35bf,0x1c49,0x4f98,{0x93,0xab,0x00,0x6e,0x05,0x33,0xfe,0x1c}};
static const IID kIID_CapDone  = {0x697e05e9,0x3d8f,0x45fa,{0x96,0xf4,0x8f,0xfe,0x1e,0xde,0xda,0xf5}};
static const IID kIID_DCompDev = {0xc37ea93a,0xe7aa,0x450d,{0xb1,0x6f,0x97,0x46,0xcb,0x04,0x07,0xf3}};
static const IID kIID_WV2_13   = {0xf75f09a8,0x667e,0x4983,{0x88,0xd6,0xc8,0x77,0x3f,0x31,0x5e,0x84}};
static const IID kIID_Profile3 = {0xb188e659,0x5685,0x4e05,{0xbd,0xba,0xfc,0x64,0x0e,0x0f,0x19,0x92}};
static const IID kIID_ResReq   = {0xab00b74c,0x15f1,0x4646,{0x80,0xe8,0xe7,0x63,0x41,0xd2,0x5d,0x71}};

// ---------------------------------------------------------------------------
// Global state
// ---------------------------------------------------------------------------
static HMODULE   g_self = nullptr;
static uintptr_t g_base = 0;
static bool      g_patched = false;
static GameLayout G;              // addresses/offsets found by signature scan
static uint8_t*  g_tramp = nullptr;
static std::wstring g_pluginDir, g_assetDir, g_dataDir;
static std::wstring g_coreDir, g_webDir;   // folder of this core (installation or update) and its web\ folder
static bool g_webCopy = false;                // the web files run from a copy in the data folder (the installation's folder is read-only)
static bool g_stopped = false;             // MXBUICore_Stop ran: only pass things on
static bool g_padRescan = false;           // WM_DEVICECHANGE: look for DirectInput controllers again (dipad.h)
static std::string g_compatLayer;          // Windows compatibility mode of the game ("Win7RTM" ...), empty = none
static FILE*     g_log = nullptr;
static SRWLOCK g_logLock = SRWLOCK_INIT;
struct CoreLogGuard {
    CoreLogGuard() { AcquireSRWLockExclusive(&g_logLock); }
    ~CoreLogGuard() { ReleaseSRWLockExclusive(&g_logLock); }
};

struct Config {
    int  toggleVk = VK_F9;
    int  floatVk = VK_F8;   // floating plugin settings window (htmlui.ini plugins_key; "off" = none)
    bool toggleCtrl = false;
    // the interface switch (hides everything MXB-UI draws; plugin API 3): htmlui.ini ui_key / settings.ini, default Ctrl+Shift+I
    int  uiVk = 'I'; bool uiCtrl = true, uiShift = true, uiAlt = false;
    bool startHtml = true;
    bool devtools = false;
    bool uiFpsLimit = false;   // htmlui.ini ui_fps_limit=1: Chromium keeps its 60 fps limit for the page
    bool pluginHuds = true;   // htmlui.ini plugin_huds: other plugins' live status cards (MXB TrackTalk ...) drawn by MXB-UI in the theme (src/pluginhud.h)
    int hwPointer = 1;     // htmlui.ini hw_pointer: 1 = the theme's pointer is Windows' mouse pointer in a window with a title bar, else drawn into the game's frame (HwCursorFromPage), 2 = Windows' pointer always, 0 = the page draws it
    int inFrame = 1;       // htmlui.ini in_frame: 1 = the layer drawn into the game's frame (src/inframe.cpp), 0 = composed over the game window
    int slowCpu = 0;   // test: htmlui.ini slowcpu=N - the HTML runs N times slower (DevTools CPU throttling), like on a slow PC
    std::vector<std::string> pages;   // page paths on which HTML takes over ("*" = all)
    std::wstring url = L"https://mxbui.example/index.html";
    std::wstring updateUrl;   // signed update description (update.json); empty = no update checks
} g_cfg;

static bool g_htmlMode = true;     // switch: HTML requested
static bool g_active = false;      // HTML is actually in control right now
static bool g_keyWasDown = false;
static HWND g_hwnd = nullptr;
static WNDPROC g_origProc = nullptr;
static HWND g_subclassWindow = nullptr;
static bool g_procUnicode = false;
static bool g_comOk = false;
static DWORD g_comThread = 0;
static bool g_wvStarted = false, g_pageReady = false, g_wvFailed = false;
// Seamless switch to the HTML layer: every state sent carries a number (seq); the page answers "painted <seq>" once
// it is on the screen. The layer replaces the game's menu only after that (or after a time limit).
static unsigned g_seq = 0, g_paintedSeq = 0, g_pendSeq = 0;
static ULONGLONG g_pendSince = 0;   // when the layer was wanted and the page asked to draw (0 = not waiting)
static ULONGLONG g_holdUntil = 0;  // game start / theme switch: until then no classic menu while the page loads
static bool g_wantSoon = false;    // the layer would be active if the page were ready (page supported, mode HTML)
static std::vector<std::string> g_cmds;
static std::wstring g_lastState;
static std::string g_lastPage;
static RECT g_lastRect = {0, 0, 0, 0};
namespace glcap { unsigned long long calls(); void requestDiag(); }
namespace dimouse { unsigned long long calls(); void inject(long dx, long dy, long wheel); void padBindForce(unsigned bits); void keyMask(int dik); void keyMask2(int dik); void padMask(unsigned bits); void padPass(bool on); void padForce(unsigned bits); void padBlock(bool on); void padBlockView(bool on); void padBlockNav(bool on); void padBindArm(bool on); void setOwnDevices(bool (*own)(void*)); void padDiag(bool on); void escMask(bool on); void escForce(bool on); void keyBlock(bool on); void hookGameDevices(uintptr_t exeBase); }
static int  g_frame = 0;
static unsigned long long g_nKeyState = 0;   // (calls of the key state hooks - sampling profile)
static int g_liveInputFrame = -100;   // last frame in which a live input display was drawn (state at 60 Hz meanwhile)
static int  g_gen = 0;
static uintptr_t g_strKey = 1;     // key of the last string table sent
static bool g_htmlHover = true;    // mouse pointer is over an HTML element (reported by the page)
static bool g_nativeCapture = false;
static bool g_hybridLogged = false;   // only for the log // mouse button was pressed in the free area -> game keeps the mouse until release             // generation: discards late WebView2 callbacks after a rebuild

static ICoreWebView2Environment*           g_env = nullptr;
static ICoreWebView2CompositionController* g_comp = nullptr;
static ICoreWebView2Controller*            g_ctrl = nullptr;
static ICoreWebView2*                      g_wv = nullptr;
static IDCompositionDevice*                g_dcDev = nullptr;
static IDCompositionTarget*                g_dcTarget = nullptr;
static IDCompositionVisual*                g_dcVisual = nullptr;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
static void Log(const char* fmt, ...) {
    CoreLogGuard guard;
    if (!g_log) return;
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(g_log, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list a; va_start(a, fmt); vfprintf(g_log, fmt, a); va_end(a);
    fputc('\n', g_log); fflush(g_log);
}

template <class T> static inline T rd(uintptr_t a) { return *reinterpret_cast<T*>(a); }
static inline uintptr_t A(uint32_t rva) { return g_base + rva; }

// ---- Performance measurement (htmlui.ini perf=1, or the test url ?selftest): every 10 s one log line with what the
// plugin costs per frame - its own time in the two hooks WITHOUT the time spent in the game's original functions
// (those run with or without the plugin), the state builds and the messages to the page.
static bool g_perf = false, g_prof = false;
static double g_qpfInv = 0;
static double NowUs() { LARGE_INTEGER c; QueryPerformanceCounter(&c); return (double)c.QuadPart * g_qpfInv; }
struct PerfAcc { double sum = 0, max = 0; unsigned n = 0; void add(double us) { sum += us; if (us > max) max = us; n++; } };
static PerfAcc g_pfFrame, g_pfState; static double g_gameUs = 0; static unsigned g_pfPosts = 0; static size_t g_pfBytes = 0;
// Frame spikes (perf=1 / tests): time marks through one frame; a frame of the plugin's own work over 15 ms is logged
// with the step that took the time
static double g_mk[24]; static const char* g_mkN[24]; static int g_mkCount = 0;
#define MARK(n) do { if (g_perf && g_mkCount < 24) { g_mkN[g_mkCount] = n; g_mk[g_mkCount++] = NowUs(); } } while (0)
#define GAME(stmt) do { const double t0_ = g_perf ? NowUs() : 0; stmt; if (g_perf) g_gameUs += NowUs() - t0_; } while (0)

static std::string W2U(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}
static std::wstring U2W(const std::string& s) {   // UTF-8 -> UTF-16
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n > 0 ? n : 0, L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}
// Game texts are ANSI (Windows-1252) -> JSON string (wide, escaped), length limited
static void JsonStr(std::wstring& out, const char* s, size_t maxLen) {
    out += L'"';
    if (s) {
        size_t n = 0; while (n < maxLen && s[n]) n++;
        int wl = MultiByteToWideChar(1252, 0, s, (int)n, nullptr, 0);
        std::wstring w(wl, 0);
        if (wl) MultiByteToWideChar(1252, 0, s, (int)n, &w[0], wl);
        for (wchar_t c : w) {
            if (c == L'"' || c == L'\\') { out += L'\\'; out += c; }
            else if (c < 0x20) { wchar_t b[8]; swprintf(b, 8, L"\\u%04x", (unsigned)c); out += b; }
            else out += c;
        }
    }
    out += L'"';
}

static bool InImage(uintptr_t p) {
    return p >= g_base && p < g_base + G.imageSize;
}

// ---------------------------------------------------------------------------
// Configuration (htmlui.ini in the game's save folder, Documents\PiBoSo\MX Bikes\mxb-ui\ - see EnsureIni)
// ---------------------------------------------------------------------------
static std::wstring g_baseUrl, g_theme;   // url from htmlui.ini without the theme, current theme
// Folders like MXBMRP3's: what the installation brings in plugins\mxb_htmlui_data\ (web\, WebView2Loader.dll, htmlui.ini
// with the installation's defaults), what the player chooses (theme ...) in <game save path>\mxb-ui\settings.ini -
// per Windows user, writable without admin rights, untouched by reinstalling or Steam's file check.
static std::wstring g_userIni;
static bool WriteUserSetting(const wchar_t* key, const wchar_t* value) {
    if (g_userIni.empty()) return false;
    CreateDirectoryW(g_userIni.substr(0, g_userIni.find_last_of(L'\\')).c_str(), nullptr);
    return WritePrivateProfileStringW(L"htmlui", key, value, g_userIni.c_str()) != FALSE;
}
static std::wstring g_reportUrlCfg;   // htmlui.ini report_url ("Report a problem", report.h)
static void TrackTalkNotes();
static void ReportsMessage(const std::string& m); static void ReportMailboxStep();
static void ReportOpen(bool open, bool inboxOnly = false); static void ReportMessage(const std::string& m); static void ReportOpenStep(); static void ReportShotStep(); static void RestartGame();
static bool FloatSide(); static void PostJs(const wchar_t* json); static void PostThemes(); static void SetTheme(const std::wstring& name);   static void ThemeImagesMessage(const std::string& m);   // "Menus" page (below)
static void LoadPage(const char* why);   // clears the web cache, then loads g_cfg.url again (reload / theme switch / changed theme files)
static void ThemeWatchFrame();
static void SyncThemes(const char* why);   // (update.h: the player's themes of the installation into an update's folder)
static void ExtPageReady(); static void ExtFromPage(const std::string& s);   // other plugins' settings (below)
static void UpdateFromPage(const std::string& s); static void UpdatePageReady();   // self-update (update.h)
static void ModFlushPending();   // (the modules' messages from before the page was ready, below)
static void BadgeFrame();   // version badge (Ctrl+V), below
static void WelcomePost(); static void WelcomeFromPage(const std::string& s);   // welcome dialog of a new installation (below)
// ---- the configuration htmlui.ini: written by the plugin itself (the download holds only the .dlo and the data folder).
// Defaults: htmlui.ini of the source, built in (dist\obj\htmlui_ini.h).
//   missing          -> written into the game's save folder, Documents\PiBoSo\MX Bikes\mxb-ui\htmlui.ini (next to the player's
//                       settings.ini, always writable); one of an older version next to the plugin (plugins\mxb_htmlui_data\) or in
//                       %LOCALAPPDATA%\MXBikesHtmlUI\ is taken over once; those two places only when no save folder is known
//   from an older version -> keys new in this version are added; "pages" gets the pages this version handles in addition
//                       (in memory always, written back when possible) - what the installer used to do
#include "htmlui_ini.h"
#include "inframe.h"      // the layer drawn into the game's own frame (like the Steam overlay)
static std::wstring g_iniPath;
static bool g_iniFresh = false;   // htmlui.ini was just written: a new installation (-> the welcome dialog)
static bool g_iniNewVersion = false;   // htmlui.ini was last completed by another version: add its new keys / pages (once)
static std::vector<std::pair<std::string, std::string>> DefaultIniKeys() {
    std::vector<std::pair<std::string, std::string>> out; std::string line; bool sec = false;
    for (const char* c = kDefaultIni; ; ++c) {
        if (*c && *c != '\n') { if (*c != '\r') line += *c; continue; }
        if (!line.empty() && line[0] == '[') sec = line == "[htmlui]";
        else if (sec && !line.empty() && line[0] != ';') { size_t e = line.find('='); if (e != std::string::npos) out.push_back({ line.substr(0, e), line.substr(e + 1) }); }
        line.clear(); if (!*c) break;
    }
    return out;
}
static bool WriteTextFile(const std::wstring& p, const std::string& t) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);   // (never over an existing file)
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD w = 0; bool ok = WriteFile(h, t.data(), (DWORD)t.size(), &w, nullptr) && w == t.size(); CloseHandle(h);
    if (!ok) DeleteFileW(p.c_str());
    return ok;
}
static void EnsureIni() {
    auto exists = [](const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; };
    std::string def; for (const char* c = kDefaultIni; *c; ++c) { if (*c == '\n') def += '\r'; def += *c; }
    // the place (like MXBMRP3): the game's save folder, Documents\PiBoSo\MX Bikes\mxb-ui\htmlui.ini - next to the
    // player's settings.ini, always writable. One from an older version (plugin folder / %LOCALAPPDATA%) is taken over once.
    std::wstring inst = g_assetDir + L"htmlui.ini", own = g_dataDir.empty() ? L"" : g_dataDir + L"htmlui.ini";
    std::wstring docs = g_userIni.empty() ? L"" : g_userIni.substr(0, g_userIni.find_last_of(L"\\/") + 1) + L"htmlui.ini";
    if (!docs.empty()) CreateDirectoryW(docs.substr(0, docs.size() - 10).c_str(), nullptr);
    if (!docs.empty() && exists(docs)) g_iniPath = docs;
    else if (!docs.empty() && exists(inst) && CopyFileW(inst.c_str(), docs.c_str(), TRUE)) { g_iniPath = docs; Log("htmlui.ini taken over from the plugin folder: %s", W2U(docs).c_str()); }
    else if (!docs.empty() && !own.empty() && exists(own) && CopyFileW(own.c_str(), docs.c_str(), TRUE)) { g_iniPath = docs; Log("htmlui.ini taken over from %%LOCALAPPDATA%%: %s", W2U(docs).c_str()); }
    else if (!docs.empty() && WriteTextFile(docs, def)) { g_iniPath = docs; g_iniFresh = true; Log("htmlui.ini written with the defaults: %s", W2U(docs).c_str()); }
    // (no save folder known - fallbacks of 0.10.26)
    else if (exists(inst)) g_iniPath = inst;
    else if (!own.empty() && exists(own)) g_iniPath = own;
    else if (WriteTextFile(inst, def)) { g_iniPath = inst; g_iniFresh = true; Log("htmlui.ini written with the defaults: %s", W2U(inst).c_str()); }
    else if (!own.empty() && WriteTextFile(own, def)) { g_iniPath = own; g_iniFresh = true; Log("htmlui.ini written with the defaults: %s (the plugin folder is not writable)", W2U(own).c_str()); }
    else { g_iniPath = inst; Log("htmlui.ini could not be written - built-in defaults"); }
    // the file lives in the save folder: copies at the old places (plugin folder / %LOCALAPPDATA%, 0.10.26 / 0.10.27) are not read any
    // more - removed, so nobody edits the wrong one ("the plugin still writes the htmlui.ini" - it was the old copy)
    if (!docs.empty() && g_iniPath == docs) {
        for (const std::wstring& old : { inst, own }) {
            if (old.empty() || !exists(old)) continue;
            if (DeleteFileW(old.c_str())) Log("htmlui.ini: old copy removed: %s", W2U(old).c_str());
            else Log("htmlui.ini: old copy %s not used any more (could not be removed: %lu)", W2U(old).c_str(), GetLastError());
        }
    }
    // a new installation: the welcome dialog once (player's settings.ini, welcome=1 until it is closed - survives a restart / theme switch)
    if (g_iniFresh && !g_userIni.empty()) {
        CreateDirectoryW(g_userIni.substr(0, g_userIni.find_last_of(L"\\/")).c_str(), nullptr);
        WritePrivateProfileStringW(L"htmlui", L"welcome", L"1", g_userIni.c_str());
        Log("new installation: welcome dialog");
    }
    // keys and pages new in this version: added once per version (the file remembers it: written_by) - like the installer did; a page
    // the player removes from "pages" stays removed
    { wchar_t vb[32]; GetPrivateProfileStringW(L"htmlui", L"written_by", L"", vb, 32, g_iniPath.c_str()); g_iniNewVersion = W2U(vb) != MXBUI_VERSION;
      // (also when the default pages changed within one version: pages_known differs from this build's list - a re-release)
      wchar_t kb[1024]; GetPrivateProfileStringW(L"htmlui", L"pages_known", L"", kb, 1024, g_iniPath.c_str());
      std::string defP; for (auto& kv : DefaultIniKeys()) if (kv.first == "pages") defP = kv.second;
      if (W2U(kb) != defP) g_iniNewVersion = true; }
    if (!g_iniNewVersion) return;
    WritePrivateProfileStringW(L"htmlui", L"written_by", U2W(MXBUI_VERSION).c_str(), g_iniPath.c_str());
    std::string added;
    for (auto& kv : DefaultIniKeys()) {
        if (kv.first == "pages") continue;   // (merged in LoadConfig)
        wchar_t b[8]; GetPrivateProfileStringW(L"htmlui", U2W(kv.first).c_str(), L"\x01", b, 8, g_iniPath.c_str());
        if (b[0] != 1) continue;
        if (WritePrivateProfileStringW(L"htmlui", U2W(kv.first).c_str(), U2W(kv.second).c_str(), g_iniPath.c_str())) added += " " + kv.first;
    }
    if (!added.empty()) Log("htmlui.ini: added%s", added.c_str());
}
// toggle key "F1".."F24", a letter / digit, optionally "Ctrl+" in front; false = not a key
static bool ParseToggleKey(std::wstring k, int& vk, bool& ctrl) {
    ctrl = false;
    if (k.rfind(L"Ctrl+", 0) == 0) { ctrl = true; k = k.substr(5); }
    if (k.size() >= 2 && (k[0] == L'F' || k[0] == L'f')) {
        int n = _wtoi(k.c_str() + 1);
        if (n < 1 || n > 24) return false;
        vk = VK_F1 + n - 1; return true;
    }
    if (k.size() == 1 && iswalnum(k[0])) { vk = towupper(k[0]); return true; }
    return false;
}
// a key combination "Ctrl+Shift+I" / "Alt+F5" / "F7": modifiers in any order, then one F-key, letter or digit
static bool ParseChord(const std::wstring& s, int& vk, bool& ctrl, bool& shift, bool& alt) {
    ctrl = shift = alt = false; vk = 0;
    std::wstring rest = s;
    for (;;) {
        const size_t plus = rest.find(L'+');
        if (plus == std::wstring::npos || plus == 0) break;
        const std::wstring m = rest.substr(0, plus);
        if (!_wcsicmp(m.c_str(), L"Ctrl")) ctrl = true; else if (!_wcsicmp(m.c_str(), L"Shift")) shift = true; else if (!_wcsicmp(m.c_str(), L"Alt")) alt = true; else return false;
        rest = rest.substr(plus + 1);
    }
    if (rest.size() >= 2 && (rest[0] == L'F' || rest[0] == L'f')) { const int n = _wtoi(rest.c_str() + 1); if (n < 1 || n > 24) return false; vk = VK_F1 + n - 1; return true; }
    if (rest.size() == 1 && iswalnum(rest[0])) { vk = towupper(rest[0]); return true; }
    return false;
}
static std::wstring ChordName(int vk, bool ctrl, bool shift, bool alt) {
    std::wstring r = std::wstring(ctrl ? L"Ctrl+" : L"") + (alt ? L"Alt+" : L"") + (shift ? L"Shift+" : L"");
    if (vk >= VK_F1 && vk <= VK_F24) { wchar_t b[8]; swprintf(b, 8, L"F%d", vk - VK_F1 + 1); r += b; } else r += (wchar_t)vk;
    return r;
}
static void LoadConfig() {
    EnsureIni();
    std::wstring ini = g_iniPath;
    wchar_t buf[1024];
    GetPrivateProfileStringW(L"htmlui", L"toggle_key", L"F9", buf, 1024, ini.c_str());
    { int vk = VK_F9; bool ctrl = false; if (ParseToggleKey(buf, vk, ctrl)) { g_cfg.toggleVk = vk; g_cfg.toggleCtrl = ctrl; } }
    if (!g_userIni.empty()) {   // the player's own choice (Settings > Interface, settings.ini) wins over the installation's htmlui.ini
        GetPrivateProfileStringW(L"htmlui", L"toggle_key", L"", buf, 1024, g_userIni.c_str());
        int vk = 0; bool ctrl = false; if (buf[0] && ParseToggleKey(buf, vk, ctrl)) { g_cfg.toggleVk = vk; g_cfg.toggleCtrl = ctrl; }
    }
    {   // the interface switch: installation's htmlui.ini, then the player's settings.ini (Settings > Interface)
        int vk = 0; bool c = false, s = false, a = false;
        GetPrivateProfileStringW(L"htmlui", L"ui_key", L"Ctrl+Shift+I", buf, 1024, ini.c_str());
        if (ParseChord(buf, vk, c, s, a)) { g_cfg.uiVk = vk; g_cfg.uiCtrl = c; g_cfg.uiShift = s; g_cfg.uiAlt = a; }
        if (!g_userIni.empty()) {
            GetPrivateProfileStringW(L"htmlui", L"ui_key", L"", buf, 1024, g_userIni.c_str());
            if (buf[0] && ParseChord(buf, vk, c, s, a)) { g_cfg.uiVk = vk; g_cfg.uiCtrl = c; g_cfg.uiShift = s; g_cfg.uiAlt = a; }
        }
    }
    GetPrivateProfileStringW(L"htmlui", L"plugins_key", L"F8", buf, 1024, ini.c_str());
    {   // F1..F24 or one letter/digit; anything else (e.g. "off") = no key
        std::wstring fk = buf; g_cfg.floatVk = 0;
        if (fk.size() >= 2 && (fk[0] == L'F' || fk[0] == L'f')) { int n = _wtoi(fk.c_str() + 1); if (n >= 1 && n <= 24) g_cfg.floatVk = VK_F1 + n - 1; }
        else if (fk.size() == 1 && iswalnum(fk[0])) g_cfg.floatVk = towupper(fk[0]);
    }
    g_cfg.startHtml = GetPrivateProfileIntW(L"htmlui", L"start_html", 1, ini.c_str()) != 0;
    g_cfg.pluginHuds = GetPrivateProfileIntW(L"htmlui", L"plugin_huds", 1, ini.c_str()) != 0;
    g_cfg.hwPointer = GetPrivateProfileIntW(L"htmlui", L"hw_pointer", 1, ini.c_str());
    g_cfg.inFrame = GetPrivateProfileIntW(L"htmlui", L"in_frame", 1, ini.c_str());
    inframe::ForceMemory(GetPrivateProfileIntW(L"htmlui", L"in_frame_gpu", 1, ini.c_str()) == 0);   // (0: the picture always through memory - a driver whose graphics card path shows nothing)
    g_cfg.uiFpsLimit = GetPrivateProfileIntW(L"htmlui", L"ui_fps_limit", 1, ini.c_str()) != 0;   // (default 1: Chromium keeps its 60 fps limit; 0 lifts it - the page then spins at thousands of frames a second, measured 2026-12-26)
    g_cfg.devtools  = GetPrivateProfileIntW(L"htmlui", L"devtools", 0, ini.c_str()) != 0;
    g_cfg.slowCpu   = GetPrivateProfileIntW(L"htmlui", L"slowcpu", 0, ini.c_str());
    { LARGE_INTEGER f; QueryPerformanceFrequency(&f); g_qpfInv = 1e6 / (double)f.QuadPart; }
    g_perf = GetPrivateProfileIntW(L"htmlui", L"perf", 0, ini.c_str()) != 0;
    g_prof = GetPrivateProfileIntW(L"htmlui", L"prof", 0, ini.c_str()) != 0;   // (a measuring tool: src/prof.h)
    GetPrivateProfileStringW(L"htmlui", L"pages", L"", buf, 1024, ini.c_str());
    std::string p = W2U(buf), cur;
    {   // the pages this version handles in addition to the ones listed (an htmlui.ini of an older version; "*" = everything anyway).
        // Only pages that are NEW in this version are added: pages_known = the default pages the file has seen - a page the player
        // removed from "pages" stays removed (before, every update added all default pages back). A file without pages_known (older
        // versions) gets the missing ones once, like before.
        std::string defPages; for (auto& kv : DefaultIniKeys()) if (kv.first == "pages") defPages = kv.second;
        auto has = [&](const std::string& list, const std::string& x) { std::string l = "," + list + ","; std::string t; for (char c : l) if (c != ' ') t += c; return t.find("," + x + ",") != std::string::npos; };
        if (g_iniNewVersion) {
            wchar_t kb[1024]; GetPrivateProfileStringW(L"htmlui", L"pages_known", L"", kb, 1024, ini.c_str());
            const std::string known = W2U(kb);
            if (!has(p, "*")) {
                std::string add, x;
                for (char c : defPages + ",") { if (c == ',') { if (!x.empty() && !has(p, x) && (known.empty() || !has(known, x))) add += (add.empty() ? "" : ",") + x; x.clear(); } else if (c != ' ') x += c; }
                if (!add.empty()) {
                    p = p.empty() ? add : p + "," + add;
                    if (WritePrivateProfileStringW(L"htmlui", L"pages", U2W(p).c_str(), ini.c_str())) Log("htmlui.ini: pages +%s", add.c_str());
                }
            }
            WritePrivateProfileStringW(L"htmlui", L"pages_known", U2W(defPages).c_str(), ini.c_str());
        }
    }
    for (char c : p + ",") {
        if (c == ',' || c == ';') {
            while (!cur.empty() && cur.back() == ' ') cur.pop_back();
            if (!cur.empty()) g_cfg.pages.push_back(cur);
            cur.clear();
        } else if (!(c == ' ' && cur.empty())) {
            cur += c;
        }
    }
    GetPrivateProfileStringW(L"htmlui", L"url", L"https://mxbui.example/index.html", buf, 1024, ini.c_str());
    g_cfg.url = buf;
    {   // older htmlui.ini: host "mxbui.local" - ".local" names cost WebView2 about 2 s per page load (name lookup)
        size_t h = g_cfg.url.find(L"://mxbui.local/");
        if (h != std::wstring::npos) g_cfg.url.replace(h, 15, L"://mxbui.example/");
    }
    if (wcsstr(buf, L"selftest")) g_perf = true;   // tests always measure
    {   // where updates come from: update.json + update.json.sig of the GitHub release "updates"; "off" = none
        static const wchar_t* kUpdateUrl = L"https://github.com/dmkrtz/mxb-ui/releases/download/updates/update.json";
        wchar_t ub[1024];
        GetPrivateProfileStringW(L"htmlui", L"update_url", kUpdateUrl, ub, 1024, ini.c_str());
        if (_wcsicmp(ub, L"https://server.dmkrtz.de/mxb-ui/download/update.json") == 0 || _wcsicmp(ub, L"https://github.com/dmkrtz/mxb-ui-site/releases/download/updates/update.json") == 0) {   // a former default: moved to the release "updates" of the repository
            wcscpy_s(ub, kUpdateUrl);
            if (WritePrivateProfileStringW(L"htmlui", L"update_url", kUpdateUrl, ini.c_str())) Log("htmlui.ini: update_url moved to GitHub");
        }
        { wchar_t rb[1024] = {}; GetPrivateProfileStringW(L"htmlui", L"report_url", L"https://reports.mxb-mods.com/", rb, 1024, ini.c_str()); g_reportUrlCfg = rb; }
        g_cfg.updateUrl = (_wcsicmp(ub, L"off") == 0) ? L"" : ub;
    }
    g_baseUrl = buf;   // without theme - the "Menus" settings page can switch the theme at runtime
    // Append theme (web\themes\<name>.css) as ?theme=<name>; only letters, digits, - and _
    // the player's choice (settings.ini in the save folder) wins over the installation's default
    buf[0] = 0;
    if (!g_userIni.empty()) GetPrivateProfileStringW(L"htmlui", L"theme", L"", buf, 1024, g_userIni.c_str());
    if (!buf[0]) GetPrivateProfileStringW(L"htmlui", L"theme", L"", buf, 1024, ini.c_str());
    std::wstring theme;
    for (const wchar_t* c = buf; *c; ++c)
        if (iswalnum(*c) || *c == L'-' || *c == L'_') theme += *c;
    // Nobody chose a theme (an installation from before 0.9.51: htmlui.ini "theme=" empty, nothing in settings.ini): it
    // gets MXB-UI's own theme, like a new installation - written as the player's choice (settings.ini in the save
    // folder: always writable, unlike Program Files), so it happens once; picking "original" later in the game stays.
    // Not in the self-test (the tests choose their theme themselves).
    if (theme.empty() && !g_userIni.empty() && g_cfg.url.find(L"selftest") == std::wstring::npos &&
        GetFileAttributesW((g_webDir + L"themes\\mxbui-original\\theme.css").c_str()) != INVALID_FILE_ATTRIBUTES) {
        theme = L"mxbui-original";
        CreateDirectoryW(g_userIni.substr(0, g_userIni.find_last_of(L"\\/")).c_str(), nullptr);   // (<save path>\mxb-ui may not exist yet)
        const bool saved = WritePrivateProfileStringW(L"htmlui", L"theme", theme.c_str(), g_userIni.c_str()) != FALSE;
        Log("theme: none chosen yet - mxbui-original (MXB-UI's own theme)%s", saved ? ", saved as the player's choice" : "");
    }
    if (!theme.empty() && g_cfg.url.find(L"theme=") == std::wstring::npos)
        g_cfg.url += (g_cfg.url.find(L'?') == std::wstring::npos ? L"?theme=" : L"&theme=") + theme;
    // old names of MXB-UI's themes: the player's choice follows the theme (renamed / merged / removed over time)
    static const wchar_t* const kRenamed[][2] = {
        { L"original-mxbui", L"mxbui-original" },   // 2026-12-14: original-mxbui and the test theme mxbui became mxbui-original
        { L"mxbui", L"mxbui-original" },
        { L"original-improved", L"mxbui-original" },   // (2026-12-07: original-improved -> original-mxbui)
        { L"modern", L"mxbui-original" }, { L"example-variants", L"mxbui-original" },   // (removed in 1.0.1)
        { L"dark-mxbui", L"mxbui-dark" },            // 2026-12-14: dark-mxbui became mxbui-dark (the dark palette on the new layout)
        { L"dark", L"mxbui-dark" },                  // (2026-12-08: dark -> dark-mxbui)
    };
    for (const auto& r : kRenamed) {
        if (theme != r[0]) continue;
        const std::wstring was = theme;
        theme = r[1];
        if (!g_userIni.empty()) WritePrivateProfileStringW(L"htmlui", L"theme", theme.c_str(), g_userIni.c_str());
        const std::wstring key = L"theme=" + was;   // (exactly this name: "theme=dark" is also the start of "theme=dark-mxbui")
        for (size_t at = g_cfg.url.find(key); at != std::wstring::npos; at = g_cfg.url.find(key, at + 1)) {
            const size_t end = at + key.size();
            if (end == g_cfg.url.size() || g_cfg.url[end] == L'&' || g_cfg.url[end] == L'#') { g_cfg.url.replace(at, key.size(), L"theme=" + theme); break; }
        }
        Log("theme: %ls is now called %ls", was.c_str(), theme.c_str());
        break;
    }
    g_theme = theme.empty() ? L"original" : theme;
    g_htmlMode = g_cfg.startHtml;
    Log("config: toggle=%s%d start_html=%d devtools=%d pages=%s", g_cfg.toggleCtrl ? "Ctrl+" : "",
        g_cfg.toggleVk, (int)g_cfg.startHtml, (int)g_cfg.devtools, p.c_str());
}

// ---------------------------------------------------------------------------
// Reading the native UI state
// ---------------------------------------------------------------------------
struct StackEntry { int handle, visible, exclusive, modal, param; };

static int StackCount() {
    int n = rd<int>(A(G.gStackCnt));
    return (n < 0 || n > 20) ? 0 : n;
}
static StackEntry StackAt(int i) { return rd<StackEntry>(A(G.gStack) + (uintptr_t)i * 0x14); }

typedef uintptr_t (*FnDlgPtr)(int);
typedef int (*FnPostEvt)(int, int, int, uintptr_t);
typedef int (*FnDlgCb)(int, int, int, const char*);
typedef int (*FnUiInput)(int);
typedef int (*FnUiDraw)();

static uintptr_t DlgPtr(int h) { return ((FnDlgPtr)A(G.fnDlgPtr))(h); }

static std::string PagePath() {
    if (!G.gPageCnt || !G.gPageCtx) return "";
    int n = rd<int>(A(G.gPageCnt));
    if (n <= 0 || n > 8) return "";
    uintptr_t ctx = A(G.gPageCtx) + (uintptr_t)(n - 1) * G.pageCtxSize;
    int depth = rd<int>(ctx + 4);
    if (depth < 0 || depth > 16) return "";
    std::string path;
    for (int i = 0; i < depth; i++) {
        int id = rd<int>(ctx + 8 + 4 * i);
        const char* name = "?";
        if (G.gPageNames && id >= 1 && id <= 64) {
            uintptr_t p = rd<uintptr_t>(A(G.gPageNames) + (uintptr_t)(id - 1) * off::PAGE_ENTRY);
            if (InImage(p)) name = (const char*)p;
        }
        if (i) path += '/';
        path += name;
    }
    return path;
}



static int VisibleDialogHandle(const char* name) {   // handle of a visible dialog with this name, 0 = none
    int n = StackCount();
    for (int i = 0; i < n; i++) {
        StackEntry e = StackAt(i);
        uintptr_t d = e.visible ? DlgPtr(e.handle) : 0;
        if (d && _stricmp((const char*)(d + 8), name) == 0) return e.handle;
    }
    return 0;
}
static bool AnyVisibleDialog(const char* name) { return VisibleDialogHandle(name) != 0; }

static bool PageSupported(const std::string& page) {
    for (auto& p : g_cfg.pages) {
        if (p == "*") return true;
        if (!page.empty() && _stricmp(p.c_str(), page.c_str()) == 0) return true;
        if (p.size() > 2 && p.compare(p.size() - 2, 2, "/*") == 0 &&
            _strnicmp(page.c_str(), p.c_str(), p.size() - 1) == 0) return true;   // "home/*"
        if (page.empty()) {   // fallback without page navigation: last path segment = dialog name
            size_t s = p.find_last_of('/');
            if (AnyVisibleDialog(p.substr(s == std::string::npos ? 0 : s + 1).c_str())) return true;
        }
    }
    return false;
}

static bool Printable(const char* s, size_t maxLen, bool allowEmpty) {
    size_t i = 0;
    for (; i < maxLen && s[i]; i++) if ((unsigned char)s[i] < 0x20) return false;
    return i < maxLen && (allowEmpty || i > 0);
}

// Checks once against real data whether the dialog/item layout still matches offsets.h (protection against updates)
static int g_layoutState = 0;   // 0 unchecked, 1 ok, -1 mismatch
static bool LayoutPlausible() {
    if (g_layoutState) return g_layoutState > 0;
    int n = StackCount();
    int checked = 0;
    for (int i = 0; i < n; i++) {
        StackEntry e = StackAt(i);
        if (!e.visible) continue;
        uintptr_t d = DlgPtr(e.handle);
        if (!d) continue;
        if (!Printable((const char*)(d + 8), 48, false)) goto bad;
        for (int k = 0; k < 100; k++) {
            uintptr_t it = rd<uintptr_t>(d + 0x40 + 8 * k);
            if (!it) continue;
            int t = rd<int>(it + 0x38), hid = rd<int>(it + 0x3C), dis = rd<int>(it + 0x40);
            if (t < 1 || t > 12 || (hid != 0 && hid != 1) || (dis != 0 && dis != 1)) goto bad;
            if (!Printable((const char*)(it + 4), 52, false)) goto bad;
            if ((((rd<int>(it) >> 12) & 0xFFF) != ((e.handle >> 12) & 0xFFF))) goto bad;   // item belongs to the dialog
            uintptr_t sub = rd<uintptr_t>(it + 0x88);
            if (t == off::IT_BUTTON && sub) {
                const float* r = (const float*)(sub + 0xE4);
                for (int q = 0; q < 4; q++) if (!(r[q] >= -0.01f && r[q] <= 1.01f)) goto bad;
                if (!Printable((const char*)(sub + 0x1D8), 100, true)) goto bad;
            }
            checked++;
        }
    }
    if (checked < 3) return false;   // not enough data yet, retry later
    g_layoutState = 1;
    Log("Item layout plausible (%d items checked)", checked);
    return true;
bad:
    {   // a dialog caught while the game builds it can look odd once: only three bad checks in a row switch HTML off
        static int fails = 0; static ULONGLONG last = 0;
        if (GetTickCount64() - last < 1000) return false;   // at most one counted check per second
        last = GetTickCount64();
        if (++fails < 3) { Log("Item layout looks odd (check %d of 3) - classic UI for now, checking again", fails); return false; }
    }
    g_layoutState = -1;
    Log("Item layout DOES NOT MATCH this game version -> HTML stays off");
    return false;
}
#include "items.h"
// the riders of the event from the plugin API (racedata.h) - better chat knows names without a Steam ID through them
static void RaceEntries(std::vector<std::pair<int, std::string>>& out);
#include "betterchat.h"
#include "racedata.h"
#include "gameassets.h"   // the game's graphics, fonts and texts for the pages: made from the player's ui.pkz
#include "sprites.h"      // the game's sprites by handle (the picture of a list's image cell), sent to the page
#include "reportshot.h"   // "Report a problem": the screenshot of the game (option)
#include "report.h"   // "Report a problem" (Alt+Shift+F)
#include "crash.h"    // crash reports: where it crashed (when MXB-UI / TrackTalk took part) -> a report at the next start
static void RaceEntries(std::vector<std::pair<int, std::string>>& out) { out.clear(); for (auto& e : racedata::g_riders) out.push_back({ e.second.num, e.second.name }); }
static bool ItemRect(uintptr_t item, float r[4]) { return items::Rect(item, r); }

// Does the HTML page support all visible dialogs? (otherwise native stays active)
static bool DialogsSupported() {
    int n = StackCount();
    bool any = false;
    for (int i = 0; i < n; i++) {
        StackEntry e = StackAt(i);
        if (!e.visible) continue;
        uintptr_t d = DlgPtr(e.handle);
        if (!items::Range(d, 0x360)) return false;
        for (int k = 0; k < 100; k++) {
            uintptr_t it = rd<uintptr_t>(d + 0x40 + 8 * k);
            if (!it) continue;
            if (!items::Header(it)) return false;
            if (rd<int>(it + 0x3C)) continue;
            if (items::CheckType(it) < 0 || !items::Supported(rd<int>(it + 0x38))) return false;
            if (!any) any = !items::NativeKeep(it);
        }
    }
    return any;
}

// Riding (pages mtrack, mtrackm): only what the player needs there goes to the HTML - the pause menu (test_panel), an
// open chat (an input field) and chat/message lines that have text. A dialog with only pictures (the reset hint) stays
// with the game, so the HTML layer is off and frozen while riding.
static bool RidePage(const std::string& p) { return p.rfind("mtrack", 0) == 0; }
// A new installation: Online Services send nothing until the player has chosen in the welcome dialog (agreed, anonymous or off) -
// the player's settings.ini says welcome=1 until then (read again every 2 s: any thread)
static bool OnlineConsentPending() {
    static std::atomic<ULONGLONG> at{0}; static std::atomic<bool> pending{true};
    const ULONGLONG now = GetTickCount64();
    if (now - at.load() > 2000) {
        at = now;
        // (welcome=0 only after "Let's ride"; no key = the dialog is still to come - an installation from before this version or one whose settings were
        // deleted asks first, too; without a settings file the choice could not be remembered: nothing is sent)
        pending = g_userIni.empty() || GetPrivateProfileIntW(L"htmlui", L"welcome", 1, g_userIni.c_str()) != 0;
    }
    return pending.load();
}
#include "online.h"   // module "Online Services" (presence heartbeat to servers.mxb-mods.com)
#include "serverlist.h"   // module "Online Services": the game's server list to servers.mxb-mods.com
#include "pluginhud.h"    // other plugins' live status cards over the game (MXB TrackTalk), drawn in the theme
#include "mxbmods.h"      // module "MXB-Mods": the mods widget of the main menu (mxb-mods.com)
// the free 3D views: main menu > Viewer and pit box > Photo (pit/photo, idd_photo - built like the viewer): Space hides / shows the game's
// interface, the mouse turns the camera
// the replay: "replay" offline, "chat/replay" on a server (the multiplayer pages carry the chat layer in front) - the same keys either way
// the main menu's and the pit box's pages: there the clean interface still draws the 3D views (bike) and takes no input. Every other page (riding, the
// replay with or without the chat layer, whatever a chat line makes of the page name) draws nothing at all and keeps its input.
static bool CleanMenuPage(const std::string& p) { return p.rfind("home/", 0) == 0 || p.find("pit/") != std::string::npos; }
static bool ReplayPage(const std::string& p) { return p == "replay" || p == "chat/replay"; }
static bool ViewerPage(const std::string& p) { return p == "home/viewer" || p == "pit/photo" || p == "chat/pit/photo"; }
static bool g_chatModule = false;
// Chat switched off on this server (the game's line "Chat Disabled" seen - betterchat.js): the chat key opens nothing but our note, and
// a Backspace right after it (the player thinks he types) does not open the game's pause menu. Until the main menu.
static bool g_chatOff = false, g_chatNoted = false; static ULONGLONG g_chatKeyAt = 0;
// online player view (TAB / gamepad View on a multiplayer track, players.js): list + track map. Only while it is open the race data is
// turned into JSON and sent, and only then the page draws the map - closed, nothing of it costs anything
static bool g_pvOpen = false;
static bool g_pvPause = false;   // the pause menu of a multiplayer track shows the players (PlayerViewPause)
static bool PlayerViewAllowed(); static void PlayerView(bool open); static void ChatWithPrefix(const std::string& prefix);
static bool g_qcPill = false;       // "Opening quick chat ..." shown while the button is held (the layer is on for it)
static std::atomic<bool> g_keysBusy{false};   // (set each frame, read by MXBUI_KeysBusy from other plugins' threads)
static bool g_qcOpen = false;       // quick chat menu open (gamepad, quickchat.js): the layer stays on while riding   // module "Better chat" on (set each frame): the chat history (F5) is shown by the HTML
// An HTML input field has the keyboard ("kbd 1" from the page, until "kbd 0"). While the player types in the chat, every character
// is handed to the game with "end native editing" (action "input"), so the game's own editing flag is 0 after the first letter -
// this flag keeps the layer (and the field's focus) alive until Enter / Esc (the chat lost its focus while typing).
static bool g_pageKbd = false;
static bool g_floatOpen = false, g_overlay = false, g_shown = false;
static bool g_coreFresh = false;   // this core came with the game start (not a reload after an update)
static void CrashStep(); static void CrashAnswer(const std::string& a);   // (crash reports - after ReportFill)
static std::string g_ownModal;   // the page: name of our popup on top ("modal\t<name>", empty = none) - the camera does not idle meanwhile
// On the track without the pause menu / plugin window: every key belongs to the game (see HookUiInputImpl, WM_KEYDOWN)
static bool g_pauseSeen = false; static ULONGLONG g_pauseOpenedAt = 0;   // track pause menu at the last frame / since when (PlayerViewPause)
static bool RideGameKeys() { return RidePage(g_lastPage) && !AnyVisibleDialog("test_panel") && !g_floatOpen && !g_pvOpen && !g_qcOpen && !report::g_open; }
// Chat line of the riding HUD being typed in (the game's editing flag of an editable edit box in a visible dialog)
// The chat window (F5, idd_chat_history) has an edit box of its own: when the window opens with that box already marked "editing" although
// nobody typed, it is not a chat line being written (g_histStale) - Esc was taken for "close the chat line" and the pause menu did not open.
static bool g_histStale = false, g_histWas = false;
static bool RideChatEditing(int histOnly = 0) {
    const int n = StackCount();
    for (int i = 0; i < n; i++) {
        StackEntry e = StackAt(i);
        uintptr_t d = e.visible ? DlgPtr(e.handle) : 0;
        if (!d) continue;
        const bool hist = !_stricmp((const char*)(d + 8), "idd_chat_history");
        if (histOnly == 1 ? !hist : histOnly == 2 ? hist : (hist && g_histStale)) continue;   // (2: only the HUD's chat line, never the chat window's own box)
        for (int k = 0; k < 100; k++) {
            uintptr_t it = rd<uintptr_t>(d + 0x40 + 8 * k);
            if (!it || rd<int>(it + 0x3C) || items::CheckType(it) < 0 || rd<int>(it + 0x38) != off::IT_EDITBOX) continue;
            uintptr_t sub = rd<uintptr_t>(it + 0x88);
            if (sub && items::Readable(sub + 0x34) && !rd<int>(sub + 0x34) && rd<int>(sub + 0x2C)) return true;
        }
    }
    return false;
}
// T guard: the game sometimes reads the chat key straight from the keyboard and opens the chat before the same key press arrives as a
// window message - that late message then typed "t" into the fresh chat line (also in the original). The chat state is noted after
// every key press the window procedure sees (and reset each frame while the chat is closed); a key press that finds the chat open
// although it was closed at the previous one is the press that opened it: it is dropped, together with its character.
static bool g_chatOpenAtKey = false, g_dropChars = false, g_chatOpenFrame = false;   // (frame: chat seen open)
static ULONGLONG g_chatOpenedAt = 0;   // frame in which the chat was first seen open (only a key right after that is dropped)
static bool RideNeedsHtml() {
    if (g_qcOpen || g_qcPill || g_pvOpen || report::g_open) return true;   // quick chat menu (and its hold pill), player view
    const int n = StackCount();
    for (int i = 0; i < n; i++) {
        StackEntry e = StackAt(i);
        uintptr_t d = e.visible ? DlgPtr(e.handle) : 0;
        if (!d) continue;
        if (strncmp((const char*)(d + 8), "test_panel", 11) == 0) return true;
        for (int k = 0; k < 100; k++) {
            uintptr_t it = rd<uintptr_t>(d + 0x40 + 8 * k);
            if (!it || rd<int>(it + 0x3C) || items::CheckType(it) < 0) continue;
            const int t = rd<int>(it + 0x38);
            if (t == off::IT_BITMAP || t == off::IT_DARKBOX) continue;
            // The chat input / history of the online HUD (idd_multi_hud) is always there, but the HTML layer is only needed while it is
            // typed in (the game sets the editing flag when T is pressed). Counting it as a control kept the layer active the whole
            // time on a hosted / joined track: it swallowed Enter, Esc, arrows, Tab and Space for its menu navigation, T opened a chat
            // nobody could type into, and the gamepad Start closed the pause panel at once.
            if (t == off::IT_EDITBOX) {
                uintptr_t sub = rd<uintptr_t>(it + 0x88);
                if (sub && items::Readable(sub + 0x2C) && rd<int>(sub + 0x2C)) return true;
                if (g_chatModule && sub && items::Readable(sub + 0x38) && rd<int>(sub + 0x34) && rd<int>(sub + 0x38)) return true;   // chat history (better chat)
                continue;
            }
            if (t == off::IT_TEXT) {
                uintptr_t sub = rd<uintptr_t>(it + 0x88);
                if (sub && items::Readable(sub + 0x6C) && *(const char*)(sub + 0x6C)) return true;
                continue;
            }
            return true;   // input field (chat) or any other control
        }
    }
    return false;
}

// Settings > Interface > "Switch interface": the player picks the key (an F-key, or Ctrl + key; not the plugin window's key, not F10 = the system menu)
static bool g_tkCapture = false;   // the page waits for the key (Settings > Interface): the next key press is reported to it (polled in the frame, no keyboard focus needed)
static void ToggleKeyFromPage(const std::string& name) {
    if (name == "capture") { g_tkCapture = true; return; }
    if (name == "cancel") { g_tkCapture = false; return; }
    g_tkCapture = false;
    int vk = 0; bool ctrl = false;
    const std::wstring w = U2W(name);
    const bool ok = ParseToggleKey(w, vk, ctrl) && (ctrl || (vk >= VK_F1 && vk <= VK_F24)) && vk != VK_F10 && !(g_cfg.floatVk && vk == g_cfg.floatVk && !ctrl)
                    && !(vk == g_cfg.uiVk && (!ctrl || g_cfg.uiCtrl));   // (not the key of the interface switch: this key reacts to its key with any modifiers)
    if (!ok) { Log("toggle key: '%s' refused", name.c_str()); PostJs(L"{\"type\":\"togglekey\",\"ok\":false}"); return; }
    g_cfg.toggleVk = vk; g_cfg.toggleCtrl = ctrl;
    g_keyWasDown = true;   // (the key that was just picked is still held: its press must not switch the interface)
    WriteUserSetting(L"toggle_key", w.c_str());
    Log("toggle key: %s", name.c_str());
    std::wstring m = L"{\"type\":\"togglekey\",\"ok\":true,\"key\":"; JsonStr(m, name.c_str(), 32); m += L"}";
    PostJs(m.c_str());
}
// Settings > Interface > "Hide interface": the key that hides / shows everything MXB-UI draws (plugin API 3). Like the key above, but the
// modifiers count exactly (Ctrl+Shift+I is not Ctrl+I): an F-key, or Ctrl (+ Alt / Shift) + a key. Not F10, not the other keys of MXB-UI.
static bool g_ukCapture = false;   // the page waits for the key (see g_tkCapture)
static bool g_uiKeyWasDown = false;
static void UiKeyFromPage(const std::string& name) {
    if (name == "capture") { g_ukCapture = true; g_tkCapture = false; return; }
    if (name == "cancel") { g_ukCapture = false; return; }
    g_ukCapture = false;
    int vk = 0; bool c = false, s = false, a = false;
    const std::wstring w = U2W(name);
    const bool ok = ParseChord(w, vk, c, s, a) && (c || (vk >= VK_F1 && vk <= VK_F24)) && vk != VK_F10 && !(g_cfg.floatVk && vk == g_cfg.floatVk)
                    && !(vk == g_cfg.toggleVk && (!g_cfg.toggleCtrl || c));
    if (!ok) { Log("interface key: '%s' refused", name.c_str()); PostJs(L"{\"type\":\"uikey\",\"ok\":false}"); return; }
    g_cfg.uiVk = vk; g_cfg.uiCtrl = c; g_cfg.uiShift = s; g_cfg.uiAlt = a;
    g_uiKeyWasDown = true;   // (still held: its press must not switch the interface)
    const std::wstring nm = ChordName(vk, c, s, a);
    WriteUserSetting(L"ui_key", nm.c_str());
    Log("interface key: %s", W2U(nm).c_str());
    std::wstring m = L"{\"type\":\"uikey\",\"ok\":true,\"key\":"; JsonStr(m, W2U(nm).c_str(), 32); m += L"}";
    PostJs(m.c_str());
}
static std::wstring BuildState(const std::string& page) {
    std::wstring s = L"{\"type\":\"state\",\"active\":";
    s += g_active ? L"true" : L"false";
    s += L",\"uiKey\":"; JsonStr(s, W2U(ChordName(g_cfg.uiVk, g_cfg.uiCtrl, g_cfg.uiShift, g_cfg.uiAlt)).c_str(), 32);
    s += L",\"toggleKey\":";
    {
        wchar_t kb[32];
        if (g_cfg.toggleVk >= VK_F1 && g_cfg.toggleVk <= VK_F24) swprintf(kb, 32, L"\"%lsF%d\"", g_cfg.toggleCtrl ? L"Ctrl+" : L"", g_cfg.toggleVk - VK_F1 + 1);
        else swprintf(kb, 32, L"\"%ls%lc\"", g_cfg.toggleCtrl ? L"Ctrl+" : L"", (wchar_t)g_cfg.toggleVk);
        s += kb;
    }
    s += L",\"page\":";
    JsonStr(s, page.c_str(), 256);
    uintptr_t guide = rd<uintptr_t>(A(G.gGuideItem));
    s += L",\"guide\":";
    if (items::Readable(guide) && items::Readable(guide + 55)) JsonStr(s, (const char*)(guide + 4), 52); else s += L"null";
    s += L",\"dialogs\":[";
    int n = StackCount();
    bool firstD = true;
    for (int i = 0; i < n; i++) {
        StackEntry e = StackAt(i);
        uintptr_t d = DlgPtr(e.handle);
        if (!items::Range(d, 0x360) || !items::Range(d + G.dlgBlocked, 4)) continue;
        if (!firstD) s += L',';
        firstD = false;
        s += L"{\"h\":"; items::Number(s, e.handle);
        items::Num(s, L"visible", e.visible);
        items::Num(s, L"modal", e.modal);
        items::Num(s, L"blocked", rd<int>(d + G.dlgBlocked));
        items::Key(s, L"name");
        JsonStr(s, (const char*)(d + 8), 48);
        s += L",\"items\":[";
        bool firstI = true;
        for (int k = 0; k < 100; k++) {
            uintptr_t it = rd<uintptr_t>(d + 0x40 + 8 * k);
            if (!items::Header(it)) continue;
            const auto payload = rd<uintptr_t>(it + 0x88);
            int type = rd<int>(it + 0x38);
            if (payload && !items::Payload(type, payload)) continue;
            if (!firstI) s += L',';
            firstI = false;
            s += L"{\"type\":"; items::Number(s, type);
            items::Num(s, L"hidden", rd<int>(it + 0x3C));
            items::Num(s, L"disabled", rd<int>(it + 0x40));
            items::Key(s, L"name");
            JsonStr(s, (const char*)(it + 4), 52);
            items::Json(s, it);

            float r[4];
            if (ItemRect(it, r)) {
                items::Key(s, L"rect"); items::Coordinates(s, r);
            }
            s += L'}';
        }
        s += L"]}";
    }
    s += L"]}";
    return s;
}

// ---------------------------------------------------------------------------
// Execute actions from the HTML (in step with UI input, main thread)
// ---------------------------------------------------------------------------
static std::vector<std::string> Split(const std::string& s, char sep) {
    std::vector<std::string> v; std::string cur;
    for (char c : s) { if (c == sep) { v.push_back(cur); cur.clear(); } else cur += c; }
    v.push_back(cur);
    return v;
}

static bool DialogInputOk(int h) {
    int n = StackCount();
    for (int i = 0; i < n; i++) {
        StackEntry e = StackAt(i);
        if (e.handle != h) continue;
        if (!e.visible) return false;
        uintptr_t d = DlgPtr(h);
        return items::Range(d, 0x360) && items::Range(d + G.dlgBlocked, 4) && rd<int>(d + G.dlgBlocked) == 0;
    }
    return false;
}

static void DoClick(int h, const std::string& itemName) {
    if (!DialogInputOk(h)) { Log("click rejected: dialog %d not active", h); return; }
    uintptr_t d = DlgPtr(h);
    for (int k = 0; k < 100; k++) {
        uintptr_t it = rd<uintptr_t>(d + 0x40 + 8 * k);
        if (!items::Header(it) || _stricmp((const char*)(it + 4), itemName.c_str()) != 0) continue;
        if (rd<int>(it + 0x38) != off::IT_BUTTON) { Log("click rejected: %s is not a button", itemName.c_str()); return; }
        if (rd<int>(it + 0x3C) || rd<int>(it + 0x40)) { Log("click rejected: %s hidden/disabled", itemName.c_str()); return; }
        Log("click %s (dialog %s)", itemName.c_str(), (const char*)(d + 8));
        // Exactly like FUN_1401fb050 (button released): post_event(*item, 9, 0, item)
        ((FnPostEvt)A(G.fnPostEvt))(rd<int>(it), 9, 0, it);
        return;
    }
    Log("click rejected: item %s not found", itemName.c_str());
}

// Esc/Enter like FUN_1402006e0: top to bottom until a dialog accepts the key
static void DoKey(int msg) {
    int n = StackCount();
    for (int i = n - 1; i >= 0; i--) {
        StackEntry e = StackAt(i);
        if (!e.visible) continue;
        uintptr_t d = DlgPtr(e.handle);
        if (!d || rd<int>(d + G.dlgBlocked)) continue;
        FnDlgCb cb = rd<FnDlgCb>(d + G.dlgCallback);
        if (!cb) continue;
        Log("key %d -> %s", msg, (const char*)(d + 8));
        if (cb(e.handle, msg, 0, nullptr) == 1) break;
        n = StackCount(); // callback may have changed the stack
        if (i > n) i = n;
    }
}

static void SetMode(bool html);
static std::wstring FloatMsg(bool open);   // (below)
static void SetFloat(bool open, const char* why);   // floating plugin settings window (below)
static bool UiHidden();   // the interface switch (below, plugin API 3)

// Finds an operable item like the original: dialog visible + not blocked, item present/visible/enabled
static uintptr_t FindActiveItem(int h, const std::string& itemName, const char* why) {
    if (!DialogInputOk(h)) { Log("%s rejected: dialog %d not active", why, h); return 0; }
    uintptr_t d = DlgPtr(h);
    for (int k = 0; k < 100; k++) {
        uintptr_t it = rd<uintptr_t>(d + 0x40 + 8 * k);
        if (!items::Header(it) || _stricmp((const char*)(it + 4), itemName.c_str()) != 0) continue;
        if (rd<int>(it + 0x3C) || rd<int>(it + 0x40)) { Log("%s rejected: %s hidden/disabled", why, itemName.c_str()); return 0; }
        return it;
    }
    Log("%s rejected: item %s not found", why, itemName.c_str());
    return 0;
}

// quick chat: the text into the game's chat line (hidden while the chat is closed - DoAct would refuse it) + Enter (msg 0x11/1)
static void QuickChatSend(int h, const std::string& text) {
    uintptr_t d = DlgPtr(h); if (!d || !items::HaveApi()) { Log("quick chat: no chat line - not sent"); return; }
    for (int k = 0; k < 100; k++) {
        uintptr_t it = rd<uintptr_t>(d + 0x40 + 8 * k);
        if (!it || _stricmp((const char*)(it + 4), "ID_EDIT") != 0 || rd<int>(it + 0x38) != off::IT_EDITBOX) continue;
        std::string a = items::ToAnsi(text);
        uintptr_t sub = rd<uintptr_t>(it + 0x88);
        const int maxlen = sub ? rd<int>(sub + 0x4C) : 0;
        if (maxlen > 2 && (int)a.size() > maxlen - 2) a.resize(maxlen - 2);
        const int r = items::Api()(items::C(0x110), h | (k + 1), a.c_str());
        items::Post(it, 0x11, 1);
        Log("quick chat: message sent (%d chars, r=%d)", (int)a.size(), r);
        return;
    }
    Log("quick chat: ID_EDIT not found - not sent");
}

// Generic action on an item (type logic in items::Act)
static void DoAct(int h, const std::string& itemName, const std::string& action, const std::string& value) {
    uintptr_t it = FindActiveItem(h, itemName, "act");
    if (!it) return;
    uintptr_t d = DlgPtr(h);
    int ih = 0;
    for (int k = 0; k < 100; k++) if (rd<uintptr_t>(d + 0x40 + 8 * k) == it) { ih = h | (k + 1); break; }   // like API 0x108
    if (!ih) return; // the dialog changed while dispatching
    // Do not log text from edit boxes (passwords, chat), only its length
    bool secret = rd<int>(it + 0x38) == off::IT_EDITBOX;
    Log("act %s %s=%s (type %d)", itemName.c_str(), action.c_str(),
        secret ? ("<" + std::to_string(value.size()) + " chars>").c_str() : value.substr(0, 60).c_str(), rd<int>(it + 0x38));
    if (items::CheckType(it) != 1) { Log("act: type %d not enabled", rd<int>(it + 0x38)); return; }
    if (!items::Act(it, ih, action, value)) Log("act: %s for type %d not possible", action.c_str(), rd<int>(it + 0x38));
}

// Menu sounds: the page asks for a UI sample by file name ("sound	ui_button_click.wav"); the game plays its own
// original sound (from ui.pkz, which keeps the samples encrypted) with its UI volume - nothing is extracted or shipped.
// Names: only plain file names of .wav samples (no paths). Index per name cached (load adds a reference once).
// MXB-UI's own samples (themes with --ui-sounds: modern, web/sounds/mxbui_*.wav) - in memory, no file is written anywhere
// (every sound of MX Bikes must come from mxbikes.exe - SteelSeries Sonar puts it on "Game" - and nothing
// is written into the game's folder). The game keeps its loaded UI samples in a table of 100 pointers (the LEA in
// ui_snd_play) to entries of 0x4c bytes: name +0, sample handle +0x40, voice handle +0x44, references +0x48. ui_snd_load
// fills an entry through the game's own sound system: malloc(0x4c), new sample (n, &+0x40), load the file into it
// (wav open / read, then "sample data" (sample, channels, bits, data, size, rate, 3)), new voice (n, &+0x44), voice uses
// sample. We do the same with the WAV from the plugin's folder in memory - the helpers are found in ui_snd_load's code (the
// same for Steam and standalone), the entry goes into a free slot from the top (the game fills from the bottom). Then
// ui_snd_play plays it: the game's sound output and Settings > Sound > UI, like every other menu sound.
static const BYTE* FindCall(const BYTE* from, int len, const char* hex) {   // target of the call that ends the byte pattern (E8 rel32)
    BYTE pat[32]; int n = 0; for (const char* h = hex; h[0] && h[1] && n < 32; h += 2) { while (*h == ' ') h++; if (!h[0] || !h[1]) break; char b[3] = { h[0], h[1], 0 }; pat[n++] = (BYTE)strtoul(b, nullptr, 16); }
    for (int i = 0; i + n + 4 <= len; i++) if (!memcmp(from + i, pat, n) && pat[n - 1] == 0xE8) return from + i + n + 4 + *(const int32_t*)(from + i + n);
    return nullptr;
}
static int OwnUiSample(const std::string& name) {
    const BYTE* play = (const BYTE*)(g_base + G.fnUiSndPlay);
    const BYTE* load = (const BYTE*)(g_base + G.fnUiSndLoad);
    if (play[0x14] != 0x48 || play[0x15] != 0x8D || play[0x16] != 0x1D) { Log("ui sound %s: sample table not found", name.c_str()); return 0; }
    uintptr_t* table = (uintptr_t*)(play + 0x1B + *(const int32_t*)(play + 0x17));
    for (int i = 0; i < 100; i++) if (table[i] && !_stricmp((const char*)table[i], name.c_str())) return i + 1;   // (already there)
    typedef void* (*FnAlloc)(size_t); typedef int (*FnNew)(int, unsigned*); typedef int (*FnLoadFile)(const char*, unsigned, int);
    typedef int (*FnData)(unsigned, int, int, const void*, int, int, int); typedef int (*FnUse)(unsigned, unsigned);
    FnAlloc gAlloc = (FnAlloc)FindCall(load, 0x200, "B9 4C 00 00 00 E8");                 // malloc(0x4c)
    FnNew newSample = (FnNew)FindCall(load, 0x200, "B9 01 00 00 00 48 83 C2 40 E8");    // (1, &entry+0x40)
    const BYTE* loadFile = FindCall(load, 0x200, "41 B8 03 00 00 00 E8");                // (path, sample, 3)
    FnNew newVoice = (FnNew)FindCall(load, 0x200, "B9 01 00 00 00 48 83 C2 44 E8");     // (1, &entry+0x44)
    FnUse use = (FnUse)FindCall(load, 0x200, "41 8B 53 40 41 8B 4B 44 E8");             // (voice, sample)
    FnData data = loadFile ? (FnData)FindCall(loadFile, 0x100, "89 44 24 20 E8") : nullptr;   // sample data, called by the file loader
    if (!gAlloc || !newSample || !newVoice || !use || !data) { Log("ui sound %s: the game's sound helpers not found", name.c_str()); return 0; }
    // the WAV: PCM 16 bit, mono or stereo
    std::string wav; { FILE* f = _wfopen((g_webDir + L"sounds\\" + U2W(name)).c_str(), L"rb");
        if (!f) { Log("ui sound %s: not in the plugin", name.c_str()); return 0; }
        char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) wav.append(b, n); fclose(f); }
    int ch = 0, bits = 0, rate = 0; const char* pcm = nullptr; uint32_t pcmLen = 0;
    for (size_t p = 12; wav.size() >= 12 && !memcmp(wav.data(), "RIFF", 4) && p + 8 <= wav.size();) {
        const uint32_t len = *(const uint32_t*)(wav.data() + p + 4);
        if (!memcmp(wav.data() + p, "fmt ", 4) && len >= 16) { ch = *(const uint16_t*)(wav.data() + p + 10); rate = *(const int32_t*)(wav.data() + p + 12); bits = *(const uint16_t*)(wav.data() + p + 22); }
        else if (!memcmp(wav.data() + p, "data", 4)) { pcm = wav.data() + p + 8; pcmLen = (uint32_t)std::min<size_t>(len, wav.size() - p - 8); }
        p += 8 + len + (len & 1);
    }
    if (!pcm || bits != 16 || (ch != 1 && ch != 2) || rate <= 0) { Log("ui sound %s: not a 16 bit PCM WAV", name.c_str()); return 0; }
    int slot = -1; for (int i = 99; i >= 50; i--) if (!table[i]) { slot = i; break; }
    if (slot < 0) { Log("ui sound %s: no free slot", name.c_str()); return 0; }
    char* e = (char*)gAlloc(0x4c); if (!e) return 0;
    memset(e, 0, 0x4c);
    unsigned* smp = (unsigned*)(e + 0x40); unsigned* voice = (unsigned*)(e + 0x44);
    const int r1 = newSample(1, smp), r2 = data(*smp, ch, bits, pcm, (int)pcmLen, rate, 3), r3 = newVoice(1, voice), r4 = use(*voice, *smp);
    strncpy(e, name.c_str(), 63); *(int*)(e + 0x48) = 1;
    table[slot] = (uintptr_t)e;   // (also when a step reported an error: the entry is the game's own kind - it frees it like its own)
    Log("ui sound %s -> %d (in memory, %d Hz %d ch, %u bytes; %d %d %d %d)", name.c_str(), slot + 1, rate, ch, pcmLen, r1, r2, r3, r4);
    return slot + 1;
}
static void PlayUiSound(const std::string& name) {
    if (!G.fnUiSndLoad || !G.fnUiSndPlay || name.size() < 5 || name.size() > 60) return;
    for (char c : name) if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.')) return;
    if (_stricmp(name.c_str() + name.size() - 4, ".wav") != 0) return;
    static std::unordered_map<std::string, int> idx;
    auto f = idx.find(name);
    if (f == idx.end() && _strnicmp(name.c_str(), "mxbui_", 6) == 0) f = idx.emplace(name, OwnUiSample(name)).first;   // MXB-UI's own (in memory)
    if (f == idx.end()) {
        typedef int (*FnLoad)(int*, const char*);
        int n = 0;
        int r = ((FnLoad)(g_base + G.fnUiSndLoad))(&n, name.c_str());
        Log("ui sound %s -> %d%s", name.c_str(), n, r ? " (failed)" : "");
        f = idx.emplace(name, r ? 0 : n).first;
    }
    if (f->second >= 1 && f->second <= 100) ((int (*)(int))(g_base + G.fnUiSndPlay))(f->second);
}

// ---------------------------------------------------------------------------
// Hardware mouse pointer (the pointer felt choppy). The HTML pointer (#cursor) only moved when the game
// passed a mouse move on (once per game frame) and the page drew again - two processes, two frame clocks. Now the page draws
// the theme's pointer once into pixels ("hwcur\timg\t<w>\t<h>\t<hx>\t<hy>\t<base64 BGRA>") and Windows shows it as the real
// mouse pointer: moved by Windows at the display's rate, no delay. "hwcur\tshow\t1|0": while the page would show its pointer.
// ---------------------------------------------------------------------------
static HCURSOR g_hwCur = nullptr;
static bool g_hwShow = false;
static int g_hwShowAdds = 0;   // ShowCursor(TRUE) calls made by us (the game hides the Windows pointer) - undone when hidden
static bool g_overOverlayFwd();   // (below: the mouse over the floating window / a card while riding)
// On the track the pointer only shows while the mouse is really being moved (and 2.5 s after) - riding with the pointer standing in the
// picture looked broken; a menu over the track (pause menu, plugin window) or a mouse move brings it back at once.
static ULONGLONG g_mouseMovedAt = 0;
// (the plugin window (F8) open on the track: our pointer everywhere and all the time - it is needed to use the window; Windows' arrow stays off)
static bool FloatOnTrack() { return g_floatOpen && RidePage(g_lastPage); }
static bool PointerIdleOnTrack() { return RidePage(g_lastPage) && !FloatOnTrack() && GetTickCount64() - g_mouseMovedAt > 2500; }
// The hardware pointer (the theme's pointer as Windows' mouse pointer) is used in a window with a title bar only: in a borderless / fullscreen window the pointer stayed
// invisible on some PCs (reported 2026-12-17: visible in "windowed", gone in fullscreen), there the plugin draws the same picture into the game's
// frame (inframe::DrawPointer). The page's own #cursor is only left where neither works (in_frame=0): as part of the page's picture it moved at the
// capture's pace, 16 - 50 pictures a second at 119 frames - it felt slow (reported 2026-12-26).
// htmlui.ini hw_pointer: 0 = the page draws it, 1 = Windows' pointer with a title bar, else in the frame (default), 2 = Windows' pointer always.
static bool HwPointerAllowed() {
    if (g_cfg.hwPointer == 0) return false;
    if (g_cfg.hwPointer >= 2 || !g_hwnd) return true;
    return (GetWindowLongPtrW(g_hwnd, GWL_STYLE) & WS_CAPTION) != 0;
}
static bool PointerWanted() { return g_hwShow && g_hwCur && g_shown && (g_active || g_overOverlayFwd() || FloatOnTrack()) && !PointerIdleOnTrack(); }
static bool HwCursorWanted() { return PointerWanted() && HwPointerAllowed(); }
static bool FramePointerAllowed() { return g_cfg.hwPointer != 0 && !HwPointerAllowed() && inframe::Active(); }
// tells the page whether it has to draw its own pointer (after each new picture, and when the window's kind or the in-frame layer changes)
static int g_ptrWay = -1;   // what the page was told: 0 = it draws, 1 = Windows' pointer, 2 = in the game's frame
static void PointerWay(bool force) {
    const int way = !g_hwCur ? 0 : HwPointerAllowed() ? 1 : FramePointerAllowed() ? 2 : 0;
    if (way == g_ptrWay && !force) return;
    if (way != g_ptrWay) Log("mouse pointer: %s (hw_pointer %d, %s window)", way == 1 ? "Windows' hardware pointer" : way == 2 ? "drawn into the game's frame" : "drawn by the page",
                             g_cfg.hwPointer, g_hwnd && (GetWindowLongPtrW(g_hwnd, GWL_STYLE) & WS_CAPTION) ? "captioned" : "borderless / fullscreen");
    g_ptrWay = way;
    PostJs(way ? L"{\"type\":\"hwcursor\",\"ok\":true}" : L"{\"type\":\"hwcursor\",\"ok\":false}");
}
static void HwCursorApply() {
    if (HwCursorWanted()) {
        if (!g_hwShowAdds) { int c; do { c = ShowCursor(TRUE); g_hwShowAdds++; } while (c < 0 && g_hwShowAdds < 32); }
        SetCursor(g_hwCur);
    } else {
        while (g_hwShowAdds > 0) { ShowCursor(FALSE); g_hwShowAdds--; }   // back to the game's own count
        if (g_hwCur && GetCursor() == g_hwCur) SetCursor(nullptr);
    }
}
static void HwCursorFromPage(const std::string& s) {
    auto p = Split(s, '\t');
    if (p.size() >= 3 && p[1] == "show") { g_hwShow = p[2] == "1"; HwCursorApply(); return; }
    if (p.size() < 7 || p[1] != "img") return;
    if (g_cfg.hwPointer == 0) { PointerWay(true); return; }   // (the page keeps drawing its own pointer)
    const int w = atoi(p[2].c_str()), h = atoi(p[3].c_str()), hx = atoi(p[4].c_str()), hy = atoi(p[5].c_str());
    if (w < 1 || h < 1 || w > 256 || h > 256) return;
    std::vector<BYTE> px(w * h * 4); DWORD n = (DWORD)px.size();
    if (!CryptStringToBinaryA(p[6].c_str(), (DWORD)p[6].size(), CRYPT_STRING_BASE64, px.data(), &n, nullptr, nullptr) || n != px.size()) { Log("hardware pointer: bad image"); return; }
    inframe::SetPointerImage(w, h, hx, hy, px.data());
    BITMAPV5HEADER bh = {}; bh.bV5Size = sizeof bh; bh.bV5Width = w; bh.bV5Height = -h; bh.bV5Planes = 1; bh.bV5BitCount = 32; bh.bV5Compression = BI_BITFIELDS;
    bh.bV5RedMask = 0x00FF0000; bh.bV5GreenMask = 0x0000FF00; bh.bV5BlueMask = 0x000000FF; bh.bV5AlphaMask = 0xFF000000;
    void* bits = nullptr; HDC dc = GetDC(nullptr);
    HBITMAP color = CreateDIBSection(dc, (BITMAPINFO*)&bh, DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, dc);
    if (!color || !bits) { if (color) DeleteObject(color); return; }
    memcpy(bits, px.data(), px.size());
    HBITMAP mask = CreateBitmap(w, h, 1, 1, nullptr);
    ICONINFO ii = {}; ii.fIcon = FALSE; ii.xHotspot = (DWORD)std::max(0, std::min(w - 1, hx)); ii.yHotspot = (DWORD)std::max(0, std::min(h - 1, hy)); ii.hbmMask = mask; ii.hbmColor = color;
    HCURSOR c = (HCURSOR)CreateIconIndirect(&ii);
    DeleteObject(color); DeleteObject(mask);
    if (!c) { Log("hardware pointer: CreateIconIndirect failed"); return; }
    HCURSOR old = g_hwCur; g_hwCur = c;
    if (HwCursorWanted()) SetCursor(g_hwCur);
    if (old) DestroyCursor(old);
    static bool once = false; if (!once) { once = true; Log("mouse pointer: %dx%d from the theme", w, h); }
    PointerWay(true);
}

static void RunCommands() {
    std::vector<std::string> cmds;
    cmds.swap(g_cmds);
    for (auto& c : cmds) {
        auto p = Split(c, '\t');
        if (p[0] == "click" && p.size() >= 3) {
            int dh;
            if (!items::Integer(p[1], dh) || !DialogInputOk(dh)) continue;
            uintptr_t dd = DlgPtr(dh);
            if (dd) modhost::beforeClick((const char*)(dd + 8), p[2].c_str());   // camera set handoff before the game switches menus
            crash::lastAction = 1; // button, no user data
            DoClick(dh, p[2]);
        }
        else if (p[0] == "fieldclose" && p.size() >= 2) modhost::fieldClosed(p[1].c_str());
        // camera / sun keys of the old UI pressed while the page has the keyboard (after a click into it): vk, ctrl, shift, alt
        else if (p[0] == "hotkey" && p.size() >= 5) modhost::hotkey(atoi(p[1].c_str()), p[2] == "1", p[3] == "1", p[4] == "1", 0);   // bike selection: a dropdown closed
        else if (p[0] == "field" && p.size() >= 2) modhost::field(p[1].c_str());   // bike selection: a field opened (smart camera)
        else if (p[0] == "act" && p.size() >= 5) {
            int dh;
            if (!items::Integer(p[1], dh) || !DialogInputOk(dh)) continue;
            std::string val = p[4];
            for (size_t k = 5; k < p.size(); k++) val += "\t" + p[k];
            if (p[3] == "pick" || p[3] == "step") modhost::field(p[2].c_str());   // bike selection: a field changed (smart camera)
            crash::lastAction = p[3] == "set" ? 2 : 3; // slider or other action
            DoAct(dh, p[2], p[3], val);
        }
        else if (p[0] == "sound" && p.size() >= 2) PlayUiSound(p[1]);
        else if (p[0] == "esc") {
            // on the track: an Esc of the page that belongs to the press which just opened the pause menu (the page had the keyboard and saw
            // the same press as the game) closed that menu again at once - the pause menu "did not open". Dropped while that Esc is held.
            if (RidePage(g_lastPage) && (GetAsyncKeyState(VK_ESCAPE) & 0x8000) && AnyVisibleDialog("test_panel") && !(g_pauseSeen && GetTickCount64() - g_pauseOpenedAt >= 400)) {
                static int n = 0; if (++n <= 10) Log("esc of the page dropped (the same press opened the pause menu)");
            } else { modhost::escape(); DoKey(6); }
        }
        else if (p[0] == "enter") DoKey(7);
        else if (p[0] == "native") SetMode(false);
    }
}

// ---------------------------------------------------------------------------
// WebView2 (Visual Hosting + DirectComposition)
// ---------------------------------------------------------------------------
template <class I> struct HandlerBase : I {
    LONG rc = 1; IID iid;
    explicit HandlerBase(const IID& i) : iid(i) {}
    virtual ~HandlerBase() {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID r, void** o) override {
        if (IsEqualIID(r, IID_IUnknown) || IsEqualIID(r, iid)) { *o = this; AddRef(); return S_OK; }
        *o = nullptr; return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&rc); }
    ULONG STDMETHODCALLTYPE Release() override { LONG r = InterlockedDecrement(&rc); if (!r) delete this; return r; }
};
#include "modsweb.h"      // the MXB-Mods browser in the game (login, downloads) - needs HandlerBase

// ---- Frozen while the HTML layer is off for a while (riding, classic UI): the WebView is suspended (no CPU, no
// timers) and asked to trim its memory; it wakes up the moment something is to be shown. Before freezing, the page
// empties its stage, so waking up never flashes an old menu.
// Floating plugin settings window (page "Plugins" as a small window over the running game): opened by the key
// (plugins_key) or from the pause menu. When the game draws its own UI at that moment (riding), the HTML layer is
// only an overlay: the game keeps drawing and gets all input, except where the mouse is over the window.
static const MXBUI_Host* g_hostp = nullptr;
static RECT g_floatRect = {0, 0, 0, 0};   // the window in client pixels (reported by the page): overlay mouse goes there
static RECT g_hudRect = {0, 0, 0, 0};     // a plugin card shown while riding (pluginhud.js): the mouse over it belongs to the card
static bool g_hudOnly = false;            // only the cards are shown (riding) - see the frame
static bool g_overOverlay = false;        // the mouse is over the floating window / a card while the layer is not active
static bool g_overOverlayFwd() { return g_overOverlay; }
static bool g_wvSuspended = false;
static ULONGLONG g_inactiveSince = 0;
static int g_stateBurst = 10;   // frames in which the state is built every frame (after input, page change, showing)
struct SuspendDone : HandlerBase<ICoreWebView2TrySuspendCompletedHandler> {
    SuspendDone() : HandlerBase(IID_ICoreWebView2TrySuspendCompletedHandler) {}
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr, BOOL ok) override {
        if (FAILED(hr) || !ok) { g_wvSuspended = false; g_inactiveSince = GetTickCount64(); Log("HTML layer could not be frozen (0x%08lx) - next try in 3 s", hr); }
        return S_OK;
    }
};
struct DevToolsDone : HandlerBase<ICoreWebView2CallDevToolsProtocolMethodCompletedHandler> {
    DevToolsDone() : HandlerBase(IID_ICoreWebView2CallDevToolsProtocolMethodCompletedHandler) {}
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr, LPCWSTR) override { Log("slow CPU test: throttling %s (0x%08lx)", SUCCEEDED(hr) ? "on" : "failed", hr); return S_OK; }
};
static void SetMemoryLow(bool low) {
    ICoreWebView2_19* w = nullptr;
    if (g_wv && SUCCEEDED(g_wv->QueryInterface(IID_ICoreWebView2_19, (void**)&w)) && w) {
        w->put_MemoryUsageTargetLevel(low ? COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_LOW : COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_NORMAL);
        w->Release();
    }
}
static void SuspendWebView() {
    if (g_wvSuspended || !g_wv || !g_pageReady) return;
    ICoreWebView2_3* w = nullptr;
    if (FAILED(g_wv->QueryInterface(IID_ICoreWebView2_3, (void**)&w)) || !w) return;
    PostJs(L"{\"type\":\"idle\"}");   // empty the stage first (handled before the freeze)
    g_lastState.clear();   // the page is empty now: the next state must be sent even if it did not change
    SetMemoryLow(true);
    SuspendDone* h = new SuspendDone();
    if (SUCCEEDED(w->TrySuspend(h))) { g_wvSuspended = true; Log("HTML layer frozen (hidden for 3 s)"); }
    else g_inactiveSince = GetTickCount64();   // not possible right now: try again in 3 s, not every frame
    h->Release(); w->Release();
}
static void ResumeWebView() {
    if (!g_wvSuspended || !g_wv) return;
    ICoreWebView2_3* w = nullptr;
    if (SUCCEEDED(g_wv->QueryInterface(IID_ICoreWebView2_3, (void**)&w)) && w) { w->Resume(); w->Release(); }
    SetMemoryLow(false);
    g_wvSuspended = false; g_lastState.clear(); g_stateBurst = 10;
    Log("HTML layer woken up");
    pluginhud::PageReady();   // (send the plugin cards again: one posted while the layer slept was lost - the TrackTalk card stayed away until it changed)
}

static void UpdateBounds(bool force) {
    if (!g_ctrl || !g_hwnd) return;
    RECT r; GetClientRect(g_hwnd, &r);
    if (force || memcmp(&r, &g_lastRect, sizeof r)) {
        g_lastRect = r;
        g_ctrl->put_Bounds(r);
        inframe::SetSize(r.right - r.left, r.bottom - r.top);
    }
}

#ifdef HTMLUI_TESTHOST
void TestHostJsLog(const char* s);   // defined in the simulator
#endif

// Two levels: the WebView renders (controller visible) and the layer is on the screen. Before the layer replaces the
// game's menu, the WebView renders off screen until the page reports that it has drawn the new state (see Evaluate) -
// so the switch never shows an empty or old page.
static bool g_onScreen = true;   // the visual starts at offset 0; SetLayer(false, false) after creation moves it away
static void SetLayer(bool render, bool onScreen) {
    if (g_ctrl) g_ctrl->put_IsVisible(render ? TRUE : FALSE);
    if (g_dcVisual && onScreen != g_onScreen) g_dcVisual->SetOffsetX(onScreen ? 0.0f : -32000.0f);
    g_onScreen = onScreen;
    inframe::SetShown(onScreen);
    if (g_dcDev) g_dcDev->Commit();
}

// Reported (borderless window, Alt+Tab away and back): the interface was gone from the screen but visible in the
// Alt+Tab preview - Windows showed the game's frame directly ("fullscreen optimization" / independent flip) and left
// out the composition our layer lives in. On every activation the layer's composition target is created anew, so
// Windows sees content on top of the game again. Not reproducible on the virtual test monitor (no direct flip there).
static int g_reattach = 0;   // frames until the layer is attached again (after WM_ACTIVATEAPP)
// Back from Alt+Tab: Windows gives the keyboard to the window that had it last - often the WebView's own. On the track TAB (player
// view) then went to the page instead of the game window until Esc, Esc moved it back (reported 2026-12-14). A few frames later the
// game window takes it again - unless a field of the page is being typed in.
static int g_refocus = 0;
// The game is in front.
static bool GameFront() { const HWND f = GetForegroundWindow(); return f && f == g_hwnd; }
static void ReattachLayer() {
    if (!g_dcDev || !g_dcVisual || !g_hwnd) return;
    if (g_dcTarget) { g_dcTarget->SetRoot(nullptr); g_dcTarget->Release(); g_dcTarget = nullptr; }   // one commit below: no empty frame
    HRESULT h = g_dcDev->CreateTargetForHwnd(g_hwnd, TRUE, &g_dcTarget);
    if (SUCCEEDED(h)) h = g_dcTarget->SetRoot(g_dcVisual);
    g_dcDev->Commit();
    RECT r; GetWindowRect(g_hwnd, &r);
    LONG style = GetWindowLongW(g_hwnd, GWL_STYLE);
    Log("Layer attached again after activation: 0x%08lx (window %ldx%ld, %s, layer %s)", h, r.right - r.left, r.bottom - r.top,
        (style & WS_CAPTION) ? "with frame" : "borderless", g_shown ? "shown" : "hidden");
}

static bool TestMode() { static const bool t = g_cfg.devtools || g_cfg.url.find(L"selftest") != std::wstring::npos; return t; }
static ULONGLONG g_fakeReadyAt = 0;   // test (slowstart.req): "ready" is delivered late
// store.js: the page sends the player's settings (one JSON object) - written atomically to <save path>\mxb-ui\store\ui-settings.js
// ("window.__MXB_USER={...};", read back by the page before its other scripts)
static void StoreSave(const std::string& json) {
    if (g_userIni.empty() || json.size() < 2 || json.size() > 512 * 1024 || json.front() != '{' || json.back() != '}') return;
    if (json.find('\0') != std::string::npos) return;
    const std::wstring ui = g_userIni.substr(0, g_userIni.find_last_of(L"\\/"));
    CreateDirectoryW(ui.c_str(), nullptr);
    const std::wstring sdir = ui + L"\\store";
    CreateDirectoryW(sdir.c_str(), nullptr);
    const std::wstring f = sdir + L"\\ui-settings.js", t = f + L".tmp";
    const std::string body = "window.__MXB_USER=" + json + ";\n";
    FILE* fp = _wfopen(t.c_str(), L"wb");
    if (!fp) { Log("store: cannot write %s", W2U(t).c_str()); return; }
    const bool ok = fwrite(body.data(), 1, body.size(), fp) == body.size();
    fclose(fp);
    if (!ok || !MoveFileExW(t.c_str(), f.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) { Log("store: writing %s failed (%lu)", W2U(f).c_str(), GetLastError()); DeleteFileW(t.c_str()); return; }
    static int n = 0; if (n++ < 3) Log("store: settings written (%d bytes)", (int)json.size());
}

struct MsgHandler : HandlerBase<ICoreWebView2WebMessageReceivedEventHandler> {
    const int gen = g_gen;
    MsgHandler() : HandlerBase(kIID_MsgRecv) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* a) override {
        if (g_stopped || g_wvFailed || gen != g_gen || !a) return S_OK;
        // Only accept messages from our own page (https://mxbui.example/...), e.g. not from embedded foreign content
        LPWSTR src = nullptr;
        bool own = SUCCEEDED(a->get_Source(&src)) && src && _wcsnicmp(src, L"https://mxbui.example/", 22) == 0;
        if (!own) {
            static int warned = 0;
            if (warned++ < 5) Log("Message from foreign source discarded: %s", src ? W2U(src).substr(0, 80).c_str() : "?");
            if (src) CoTaskMemFree(src);
            return S_OK;
        }
        CoTaskMemFree(src);
        LPWSTR m = nullptr;
        if (SUCCEEDED(a->TryGetWebMessageAsString(&m)) && m) {
            std::string s = W2U(m);
            CoTaskMemFree(m);
            if (s == "ready" && TestMode() && DeleteFileW((g_dataDir + L"slowstart.req").c_str())) {   // test: a very slow PC
                g_fakeReadyAt = GetTickCount64() + 4000; Log("test: page ready delayed by 4 s (slowstart.req)");
            }
            else if (s == "ready") { sprites::Forget(); g_pageReady = true; g_lastState.clear(); g_strKey = 1; Log("HTML page ready"); PostThemes(); ExtPageReady(); pluginhud::PageReady(); UpdatePageReady(); WelcomePost(); modhost::pageReady(); ModFlushPending(); betterchat::PageReloaded(); g_pvOpen = false; if (g_floatOpen) PostJs(FloatMsg(true).c_str()); }
            else if (s.rfind("theme\t", 0) == 0) SetTheme(U2W(s.substr(6)));
            else if (s.rfind("modal\t", 0) == 0) { g_ownModal = s.substr(6); if (g_ownModal.size() > 60) g_ownModal.resize(60); }   // one of our popups on top (update, notice, welcome ...) or none
            else if (s.rfind("themeimgs\t", 0) == 0) ThemeImagesMessage(s.substr(10));   // theme options (themeopts.js): the player's picture files of a theme
            else if (s == "themes") { SyncThemes("theme list"); PostThemes(); }
            else if (s == "themesfolder") {   // "Open theme folder" (Settings > Interface): where the player puts his themes - the installation's
                const std::wstring dir = g_assetDir + L"web\\themes";
                CreateDirectoryW(dir.c_str(), nullptr);
                detached::Open(dir); Log("theme folder opened");
            }   // Menus page opened: list the theme folders again (themes added while the game runs)
            else if (s.rfind("store\t", 0) == 0) StoreSave(s.substr(6));
            else if (s.rfind("plugin\t", 0) == 0) ExtFromPage(s);
        else if (s.rfind("update\t", 0) == 0) UpdateFromPage(s);
            else if (s.rfind("togglekey\t", 0) == 0) ToggleKeyFromPage(s.substr(10));
            else if (s.rfind("uikey\t", 0) == 0) UiKeyFromPage(s.substr(6));
            else if (s == "float\t1" || s == "float\t0") SetFloat(s[6] == '1', "page");
            else if (s == "float\t2") { if (g_htmlMode && g_pageReady && !g_wvFailed && !(UiHidden() && FloatSide())) SetFloat(true, "plugin (API 4)"); else Log("Floating plugin window: a plugin's request (API 4) refused - HTML layer off"); }   // OpenWindow of a plugin
            else if (s.rfind("hrect\t", 0) == 0) { int x = 0, y = 0, w = 0, hh = 0; if (sscanf(s.c_str() + 6, "%d\t%d\t%d\t%d", &x, &y, &w, &hh) == 4) { const bool had = g_hudRect.right > g_hudRect.left; g_hudRect = { x, y, x + w, y + hh }; if (had != (w > 0)) Log("plugin card: %s (%d,%d %dx%d)", w > 0 ? "shown - the mouse over it belongs to the card" : "gone", x, y, w, hh); } }
            else if (s.rfind("joined\t", 0) == 0) { online::s_joined = s.substr(7); Log("server list: joining the server '%s' (picked in the server browser)", online::s_joined.c_str()); }   // (server names are public)
            else if (s.rfind("frect\t", 0) == 0) { int x = 0, y = 0, w = 0, hh = 0; if (sscanf(s.c_str() + 6, "%d\t%d\t%d\t%d", &x, &y, &w, &hh) == 4) { g_floatRect = { x, y, x + w, y + hh }; if (g_hostp && g_hostp->size >= MXBUI_HOST_SIZE_V9 && g_hostp->WindowRect) g_hostp->WindowRect(x, y, w, hh); } }
            else if (s.rfind("farea\t", 0) == 0) { int l = 0, t = 0, r = 0, b = 0; if (sscanf(s.c_str() + 6, "%d\t%d\t%d\t%d", &l, &t, &r, &b) == 4) modhost::focusArea(l / 1000.f, t / 1000.f, r / 1000.f, b / 1000.f); }   // the free part of the picture in the main menu (music.js): plugin API 5, SetSceneFocus
            else if (s == "reload") { SyncThemes("reload"); Log("interface reload requested"); LoadPage("reload"); }
            else if (s == "kbd\t1") {   // HTML input field focused -> keyboard to WebView2
                g_pageKbd = true;
                if (g_ctrl) g_ctrl->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
                Log("Keyboard -> HTML input field");
            }
            else if (s == "kbd\t0") { g_pageKbd = false; if (g_hwnd) SetFocus(g_hwnd); }
            else if (s == "qchat\tclose") g_qcOpen = false;
            else if (s == "players\tclose") PlayerView(false);
            else if (s.rfind("report\t", 0) == 0) ReportMessage(s.substr(7));
            else if (s.rfind("reports\t", 0) == 0) ReportsMessage(s.substr(8));   // "My Reports" (myreports.js): the mailbox   // "Report a problem" window (report.js)
            else if (s.rfind("players\tdm\t", 0) == 0) {   // (from the pause menu: back to the track first, then the chat line)
                PlayerView(false);
                if (g_pvPause) { const int ph = VisibleDialogHandle("test_panel"); if (ph) DoClick(ph, "ID_CONTINUE"); }
                ChatWithPrefix(s.substr(11));
            }   // private message: the game's chat with "@#24 "
            else if (s.rfind("players\tsend\t", 0) == 0) {   // player view: a (private) message through the game's chat line
                const int h = VisibleDialogHandle("idd_multi_hud");
                if (h) QuickChatSend(h, s.substr(13)); else Log("player view: no chat line (idd_multi_hud) - not sent");
            }
            else if (s.rfind("qchat\tsend\t", 0) == 0) {   // quick chat: a message through the game's own chat line (like typing it + Enter)
                const int h = VisibleDialogHandle("idd_multi_hud");
                if (h) QuickChatSend(h, s.substr(11));
                else Log("quick chat: no chat line (idd_multi_hud) - not sent");
                g_qcOpen = false;
            }
            else if (s.rfind("heading\t", 0) == 0) modhost::headingFromPage(s.c_str() + 8);   // module "Heading dead zone": a slider of Heading
            else if (s.rfind("chatlog\t", 0) == 0) { int x = 0, y = 0, w = 0, hh = 0; if (sscanf(s.c_str() + 8, "%d;%d;%d;%d", &x, &y, &w, &hh) == 4) modhost::chatLog(x, y, w, hh); }   // better chat: chat window moved
            else if (s == "chatoff") {   // (betterchat.js: the game's "Chat Disabled") - said once in the chat right away, the chat key repeats it
            if (!g_chatOff) {
                Log("chat: switched off on this server - the chat key shows a note"); g_chatKeyAt = 0;
                if (!g_chatNoted) { g_chatNoted = true; PostJs(L"{\"type\":\"chatnote\",\"text\":\"Chat is disabled on this server.\"}"); }   // (once per server)
            }
            g_chatOff = true;
        }
        else if (s.rfind("chattheme\t", 0) == 0) modhost::chatTheme(s.c_str() + 10);   // better chat: the active theme and its chat start values
            else if (s.rfind("steamprofile\t", 0) == 0) betterchat::OpenProfile(s.substr(13));
            else if (s.rfind("mxbmods\t", 0) == 0) mxbmods::FromPage(s.substr(8));
            else if (s.rfind("crash\t", 0) == 0) CrashAnswer(s.substr(6));
            else if (s == "useract") modhost::input(true);   // (the page: navigation with the controller / keyboard - no idle showcase meanwhile)
            else if (s == "notice\tok\trestart") SetEnvironmentVariableW(L"MXBUI_RESTART_ACK", L"1");
            else if (s == "notice\trestart\trestart") RestartGame();   // ("Restart now": the game closes and starts again, update.h)   // (the restart notice: OK - not again in this game session)
            else if (s.rfind("modsweb\t", 0) == 0) modsweb::FromPage(s.substr(8));   // the MXB-Mods browser (modsweb.js)
            else if (s == "esc" && modsweb::s_open) modsweb::Close();   // (B / back on the page while the browser is open: close it, not the game's menu)   // MXB-Mods widget: a feed / open a mod's page   // better chat: click on a name
            else if (s.rfind("painted\t", 0) == 0) g_paintedSeq = strtoul(s.c_str() + 8, nullptr, 10);   // page has drawn state <seq>
            else if (s.rfind("welcome\t", 0) == 0) WelcomeFromPage(s.substr(8));   // welcome dialog of a new installation
            else if (s.rfind("music\t", 0) == 0) modhost::musicState(s.c_str() + 6);   // optional music module: the player's state
            else if (s == "padblock\t1" || s == "padblock\t0") { dimouse::padBlock(s.back() == '1'); Log("pad for the game %s (on-screen keyboard)", s.back() == '1' ? "blocked" : "free"); }
            else if (s.rfind("hwcur\t", 0) == 0) HwCursorFromPage(s);   // hardware mouse pointer (see HwCursorFromPage)
            else if (s == "hover\t1") g_htmlHover = true;
            else if (s == "hover\t0") g_htmlHover = false;
            else if (s.rfind("log\t", 0) == 0) {
                Log("js: %s", s.c_str() + 4);
#ifdef HTMLUI_TESTHOST
                TestHostJsLog(s.c_str() + 4);
#endif
            }
            else if (g_cmds.size() < 32) g_cmds.push_back(s);
        }
        return S_OK;
    }
};

// ---------------------------------------------------------------------------
// "Menus" settings page (web/menus.js): list installed themes, switch theme (saved in <save path>\mxb-ui\settings.ini), reload
// ---------------------------------------------------------------------------
// MXB-UI's own themes of earlier versions that are gone (merged into mxbui-original / mxbui-dark 2026-12-14): an installation can still
// have their folders (the installer and the updates do not delete folders). Not listed and not taken over into an update's folder - a
// player's choice of one of them is redirected (kRenamed); themes built on original-mxbui / dark-mxbui use the small ALIAS folders.
static bool RetiredTheme(const std::wstring& n) {
    static const wchar_t* const kGone[] = { L"mxbui", L"dark", L"original-improved", L"modern", L"example-variants" };
    for (const wchar_t* g : kGone) if (_wcsicmp(n.c_str(), g) == 0) return true;
    return false;
}
static bool ValidThemeName(const std::wstring& n) {
    if (n.empty() || n.size() > 64) return false;
    for (wchar_t c : n) if (!(iswalnum(c) || c == L'-' || c == L'_')) return false;
    return true;
}
static void PostThemes() {
    std::wstring dir = g_webDir + L"themes\\", js = L"{\"type\":\"themes\",\"list\":[";
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((dir + L"*").c_str(), &fd); bool first = true;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            std::wstring n = fd.cFileName;
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !ValidThemeName(n)) continue;
            if (GetFileAttributesW((dir + n + L"\\theme.css").c_str()) == INVALID_FILE_ATTRIBUTES) continue;
            if (GetFileAttributesW((dir + n + L"\\ALIAS").c_str()) != INVALID_FILE_ATTRIBUTES) continue;   // an old name (e.g. original-improved): not listed
            if (RetiredTheme(n)) continue;   // (an old theme's folder left in the installation)
            js += (first ? L"\"" : L",\"") + n + L"\""; first = false;
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    js += L"],\"current\":\"" + g_theme + L"\"}";
    PostJs(js.c_str());
}
// ---------------------------------------------------------------------------
// Theme options (web/themeopts.js): a player may use his own pictures for the options of type "image" of a theme. They live in
// <save path>\mxb-ui\store\theme-images\<theme>\ (the page reaches that folder as https://mxbuser.example/theme-images/<theme>/<file>:
// the virtual host maps only <save path>\mxb-ui\store). The page asks for the list ("themeimgs\tlist\t<theme>") and for the folder to be
// opened in Explorer ("themeimgs\tfolder\t<theme>"). Only picture files (png, jpg, jpeg, webp, gif) up to 8 MB are offered.
// ---------------------------------------------------------------------------
static std::wstring ThemeImagesDir(const std::wstring& theme, bool create) {
    if (g_userIni.empty() || !ValidThemeName(theme)) return L"";
    const std::wstring ui = g_userIni.substr(0, g_userIni.find_last_of(L"\\/"));
    const std::wstring base = ui + L"\\store\\theme-images", dir = base + L"\\" + theme;
    if (create) { CreateDirectoryW(ui.c_str(), nullptr); CreateDirectoryW((ui + L"\\store").c_str(), nullptr); CreateDirectoryW(base.c_str(), nullptr); CreateDirectoryW(dir.c_str(), nullptr); }
    return dir;
}
static bool PictureFileName(const std::wstring& n) {
    const size_t dot = n.find_last_of(L'.');
    if (dot == std::wstring::npos || n.size() > 80 || n.find(L"..") != std::wstring::npos) return false;
    std::wstring e = n.substr(dot + 1); for (auto& ch : e) ch = (wchar_t)towlower(ch);
    return e == L"png" || e == L"jpg" || e == L"jpeg" || e == L"webp" || e == L"gif";
}
static void ThemeImagesMessage(const std::string& m) {
    const size_t tab = m.find('\t'); if (tab == std::string::npos) return;
    const std::string cmd = m.substr(0, tab); const std::wstring theme = U2W(m.substr(tab + 1));
    if (!ValidThemeName(theme)) { Log("theme images: invalid theme name ignored"); return; }
    const std::wstring dir = ThemeImagesDir(theme, true);
    if (dir.empty()) return;
    if (cmd == "folder") { detached::Open(dir); Log("theme images: folder of '%s' opened", W2U(theme).c_str()); return; }
    if (cmd != "list") return;
    std::wstring js = L"{\"type\":\"themeimgs\",\"theme\":\"" + theme + L"\",\"files\":[";
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd); int n = 0;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            const std::wstring f = fd.cFileName;
            if ((fd.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) || !PictureFileName(f) || fd.nFileSizeHigh || fd.nFileSizeLow > 8u * 1024 * 1024) continue;
            if (n >= 200) break;
            std::wstring e; for (wchar_t ch : f) { if (ch == L'"' || ch == L'\\') { e += L'\\'; e += ch; } else if (ch < 0x20) continue; else e += ch; }
            wchar_t sz[24]; swprintf(sz, 24, L"%lu", (unsigned long)fd.nFileSizeLow);
            js += (n ? L",{\"name\":\"" : L"{\"name\":\"") + e + L"\",\"size\":" + sz + L"}"; n++;
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    js += L"]}";
    PostJs(js.c_str());
}
static void SetTheme(const std::wstring& name) {
    if (!ValidThemeName(name) || GetFileAttributesW((g_webDir + L"themes\\" + name + L"\\theme.css").c_str()) == INVALID_FILE_ATTRIBUTES) {
        Log("theme: unknown theme \"%s\" ignored", W2U(name).c_str()); return;
    }
    if (!WriteUserSetting(L"theme", name.c_str())) Log("theme: could not be saved");
    std::wstring u = g_baseUrl;
    if (u.find(L"theme=") == std::wstring::npos) u += (u.find(L'?') == std::wstring::npos ? L"?theme=" : L"&theme=") + name;
    g_cfg.url = u; g_theme = name;
    Log("theme -> %s (saved in mxb-ui\\settings.ini), reloading the interface", W2U(name).c_str());
    LoadPage("theme switch");   // hold: no classic menu meanwhile
}

// ---------------------------------------------------------------------------
// Settings of other plugins (mxbui_plugin_api.h): the registry lives in the loader (host.h), so the plugins' handles
// and callbacks survive a reload of this core. Here only the way to and from the page.
// ---------------------------------------------------------------------------
static void ExtFromPage(const std::string& s) { if (g_hostp) g_hostp->ExtFromPage(s.c_str()); }
static void ExtPageReady() { if (g_hostp) g_hostp->ExtPageReady(); }
static void ResumeWebView();
static void ExtPost(const char* json, void*) {
    if (strstr(json, "\"type\":\"plugopen\"")) ResumeWebView();   // (plugin API 4: the page may be frozen - the interface is hidden - and must see the request)
    PostJs(U2W(json).c_str());
}
static void ExtDump(const char* id, const char* json, size_t n, void*) {   // tests: the description as a file
    FILE* f = _wfopen((g_dataDir + L"plugin-" + U2W(id) + L".json").c_str(), L"wb"); if (f) { fwrite(json, 1, n, f); fclose(f); }
}
// every frame: callbacks to the plugins, plugin list and changed descriptions to the page
static void ExtFlush() {
    if (!g_hostp) return;
    static const bool dump = g_cfg.devtools || g_cfg.url.find(L"selftest") != std::wstring::npos;
    g_hostp->ExtFlush(g_pageReady ? 1 : 0, ExtPost, dump ? ExtDump : nullptr, nullptr);
}
#include "update.h"

// ---------------------------------------------------------------------------
// Themes without a game restart: every load of the page (reload, theme switch, changed theme files) first empties WebView2's HTTP
// cache - theme.flat.css, the dialog templates and manifest.json are plain files and were taken from the cache - and the combined CSS
// theme.flat.css is used only while it is not older than the CSS files of its theme (a hand-edited theme.css wins, ?flat=0).
// ---------------------------------------------------------------------------
static ULONGLONG FileStamp(const FILETIME& t) { return ((ULONGLONG)t.dwHighDateTime << 32) | t.dwLowDateTime; }
// newest write time, number and total size of the files below a theme folder (depth 3, 2000 files at most); cssOnly: the .css files only,
// without the generated theme.flat.css
static bool ThemeTreeStamp(const std::wstring& dir, int depth, bool cssOnly, ULONGLONG* newest, ULONGLONG* sum, int* count) {
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((dir + L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return false;
    do {
        const std::wstring n = fd.cFileName;
        if (n == L"." || n == L".." || (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (depth > 0 && *count < 2000) ThemeTreeStamp(dir + n + L"\\", depth - 1, cssOnly, newest, sum, count); continue; }
        if (n == L".from-installation" || (cssOnly && n == L"theme.flat.css")) continue;
        if (cssOnly && (n.size() < 4 || _wcsicmp(n.c_str() + n.size() - 4, L".css") != 0)) continue;
        const ULONGLONG t = FileStamp(fd.ftLastWriteTime); if (t > *newest) *newest = t;
        *sum += ((ULONGLONG)fd.nFileSizeHigh << 32) | fd.nFileSizeLow; (*count)++;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return true;
}
static bool FlatCssStale() {   // theme.flat.css older than a CSS file of the theme: the generated file is out of date
    if (g_theme.empty() || !ValidThemeName(g_theme)) return false;
    const std::wstring dir = g_webDir + L"themes\\" + g_theme + L"\\";
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!GetFileAttributesExW((dir + L"theme.flat.css").c_str(), GetFileExInfoStandard, &fa)) return false;   // (none: theme.css is used anyway)
    ULONGLONG newest = 0, sum = 0; int n = 0;
    ThemeTreeStamp(dir, 3, true, &newest, &sum, &n);
    return newest > FileStamp(fa.ftLastWriteTime) + 20000000ULL;   // (2 s tolerance: files copied together)
}
static std::wstring PageUrl() {
    std::wstring u = g_cfg.url;
    const size_t at = u.find(L"&flat=0"); if (at != std::wstring::npos) u.erase(at, 7);
    if (g_perf) u += L"&uifps=1";   // (perf=1: the page logs how many frames it really makes - app.js)
    if (FlatCssStale()) { u += L"&flat=0"; Log("theme %s: theme.flat.css is older than its CSS files - the CSS files are used (run tools/theme_index.py to rebuild it)", W2U(g_theme).c_str()); }
    return u;
}
static ULONGLONG g_readyDeadline = 0, cacheDeadline = 0, cacheRequest = 0;
static bool g_rebuild = false;
static void NavigateCurrentPage() {
    cacheDeadline = 0;
    ++cacheRequest;
    if (!g_wv || g_stopped || g_wvFailed || g_rebuild) return;
    g_readyDeadline = GetTickCount64() + 20000;
    const HRESULT hr = g_wv->Navigate(PageUrl().c_str());
    if (FAILED(hr)) {
        Log("WebView navigation rejected (0x%08lx), scheduling recovery", hr);
        g_readyDeadline = GetTickCount64();
    }
}
struct CacheCleared : HandlerBase<ICoreWebView2ClearBrowsingDataCompletedHandler> {
    const int generation = g_gen;
    const ULONGLONG request = cacheRequest;
    CacheCleared() : HandlerBase(IID_ICoreWebView2ClearBrowsingDataCompletedHandler) {}
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr) override {
        if (generation != g_gen || request != cacheRequest || g_stopped || !cacheDeadline) return S_OK;
        if (FAILED(hr)) Log("web cache could not be emptied: 0x%08lx", hr);
        NavigateCurrentPage();
        return S_OK;
    }
};
static void LoadPage(const char* why) {
    if (!g_wv) return;
    ++cacheRequest; cacheDeadline = GetTickCount64() + 4000;
    g_cmds.clear(); g_fakeReadyAt = 0;
    g_pageReady = false; g_holdUntil = GetTickCount64() + 5000;   // (no classic menu while the page loads)
    ICoreWebView2_13* w13 = nullptr; ICoreWebView2Profile* pr = nullptr; ICoreWebView2Profile2* p2 = nullptr; bool started = false;
    if (SUCCEEDED(g_wv->QueryInterface(kIID_WV2_13, (void**)&w13)) && w13) {
        if (SUCCEEDED(w13->get_Profile(&pr)) && pr && SUCCEEDED(pr->QueryInterface(IID_ICoreWebView2Profile2, (void**)&p2)) && p2) {
            CacheCleared* h = new CacheCleared();
            started = SUCCEEDED(p2->ClearBrowsingData(COREWEBVIEW2_BROWSING_DATA_KINDS_DISK_CACHE, h));   // (cache only: no cookies, no local storage)
            h->Release();
            p2->Release();
        }
        if (pr) pr->Release();
        w13->Release();
    }
    Log("interface load (%s)%s", why, started ? ", web cache emptied first" : "");
    if (!started) NavigateCurrentPage();
}
// the active theme's files (and the installation's copy of them, when this core runs from an update) are watched: a change - after it
// has been quiet for a second - takes over the installation's files and loads the page again
static bool ThemeWatchStamp(ULONGLONG* key) {
    if (g_theme.empty() || !ValidThemeName(g_theme)) return false;
    ULONGLONG newest = 0, sum = 0; int n = 0;
    bool ok = ThemeTreeStamp(g_webDir + L"themes\\" + g_theme + L"\\", 3, false, &newest, &sum, &n);
    if (g_coreDir != g_assetDir || g_webCopy) ok = ThemeTreeStamp(g_assetDir + L"web\\themes\\" + g_theme + L"\\", 3, false, &newest, &sum, &n) || ok;
    *key = newest ^ (sum * 1099511628211ULL) ^ ((ULONGLONG)n << 52);
    return ok;
}
static void ThemeWatchFrame() {
    static ULONGLONG next = 0, seen = 0, pending = 0, since = 0; static std::wstring theme;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return;
    next = now + 1000;
    if (!g_pageReady || !g_htmlMode || g_wvFailed) return;
    ULONGLONG key = 0;
    if (!ThemeWatchStamp(&key)) return;
    if (theme != g_theme) { theme = g_theme; seen = key; pending = 0; return; }   // (a theme switch / the start: this is the state the page has)
    if (key != seen) {
        if (key != pending) { pending = key; since = now; return; }   // (still changing: wait)
        if (now - since < 1000) return;
        seen = key; pending = 0;
        Log("theme %s: its files changed - loading the page again", W2U(g_theme).c_str());
        SyncThemes("files changed");
        LoadPage("theme files changed");
    }
}
#include "modules/modhost.h"   // optional modules from the old UI (camera, sun, rider ...): src/modules/
#include "modules/headingmod.h"   // module "Heading dead zone": the axis filter
// ---- the interface switch (plugin API 3, src/mxbui_plugin_api.h): "hidden" = MXB-UI draws nothing over the game and takes no key and no
// click (the game's own UI shows as without the HTML layer). The state lives in the loader (loader 6: it survives a reload of this core and
// answers the plugins); an older loader has no table for it - the key still works then, the state is kept here.
static bool g_uiHiddenLocal = false;
static bool HostHasUi() { return g_hostp && g_hostp->size >= MXBUI_HOST_SIZE_V6 && g_hostp->UiHidden && g_hostp->SetUiHidden; }
// plugin API 4 (loader 7): the window, the input capture and the settings key go to the loader, which answers the plugins - an older loader has no such table
static bool HostHasApi4() { return g_hostp && g_hostp->size >= MXBUI_HOST_SIZE_V7 && g_hostp->WindowState && g_hostp->InputCapture && g_hostp->SettingsKey; }
static bool UiHidden() { return HostHasUi() ? g_hostp->UiHidden() != 0 : g_uiHiddenLocal; }
static void UiSetHidden(bool hide, const char* by) { if (HostHasUi()) g_hostp->SetUiHidden(hide ? 1 : 0, by); else g_uiHiddenLocal = hide; }
// the HTML layer is wanted at all: the mode switch (F9) is on and the interface is not hidden
static bool HtmlOn() { return g_htmlMode && !UiHidden(); }
// ---- welcome dialog (web/welcome.js): in the main menu until the player closed it once - a new installation, or a player whose
// settings.ini has no welcome=0 yet - what MXB-UI is, and the first choices: theme, menu background, Online Services, update
// channel. The player's settings.ini: welcome=0 once the dialog was closed (missing / 1 = show it); Settings > Interface >
// "Welcome dialog" sets it to 1 again (WelcomeFromPage "restart").
static bool g_welcomeOpen = false;   // waiting to be closed - in the main menu the game gets no keys meanwhile (Enter would also click its menu)
static void WelcomePost() {
    // shown until the player has closed it once (welcome=0) - not only right after the plugin wrote its htmlui.ini: the first start can
    // be an older version without the dialog that updates itself in the game (no welcome after a fresh install + update)
    if (g_userIni.empty() || GetPrivateProfileIntW(L"htmlui", L"welcome", 1, g_userIni.c_str()) == 0) return;
    g_welcomeOpen = true;
    std::string m = std::string("{\"type\":\"welcome\",\"show\":true,\"customBg\":") + (modhost::customBackground() ? "true" : "false") +
                    ",\"bg\":" + std::to_string(modhost::backgroundIndex()) + ",\"channel\":\"" + update::Channel() + "\",\"version\":\"" MXBUI_VERSION "\"" +
                    ",\"online\":" + std::to_string(modhost::onlineOn() ? (modhost::onlineVisibility() ? 2 : 1) : 0) + "}";
    PostJs(U2W(m).c_str());
}
static void WelcomeFromPage(const std::string& s) {   // "done" | "bg\t<index>" | "online\t<0 off | 1 anonymous | 2 public>"
    if (s == "restart") { if (!g_userIni.empty()) WritePrivateProfileStringW(L"htmlui", L"welcome", L"1", g_userIni.c_str()); Log("welcome dialog: shown again"); WelcomePost(); return; }   // (Settings > Interface: the main menu shows it)
    if (s == "done") { g_welcomeOpen = false; if (!g_userIni.empty()) WritePrivateProfileStringW(L"htmlui", L"welcome", L"0", g_userIni.c_str()); Log("welcome dialog closed"); }
    else if (s.rfind("bg\t", 0) == 0) { modhost::setBackgroundIndex(atoi(s.c_str() + 3)); Log("welcome: menu background %s", s.c_str() + 3); }
    else if (s.rfind("online\t", 0) == 0) {   // Online Services: the player's own choice (opt-in)
        const int v = atoi(s.c_str() + 7);
        if (v > 0) modhost::setOnlineVisibility(v == 2);
        modhost::setOnlineOn(v > 0);
        if (v == 0) modhost::setOnlineListOn(false);   // "Off - nothing is sent": the server list is not shared either
        Log("welcome: online services %s", v == 0 ? "off" : v == 1 ? "on (anonymous)" : "on (public)");
    }
}

// ---- optional modules: MXB-UI registers itself as plugin "MXB-UI" (pages Modules / Camera / Sun and background /
// Rider); the modules (src/modules) do the work. The top dialog, track, clicks, input and the page's field events go to them.
static const MXBUI_Api* g_modApi = nullptr;
static int g_modH = 0;
static void ModLog(const char* line) { Log("%s", line); }
// The modules' messages wait while the page is not ready (loading, reloading) and go out once it is: the music's autostart at the
// first main menu came before the page had loaded and was lost - nothing played, no "Now playing"
static std::vector<std::wstring> g_modPending;
static void ModPost(const char* json) {
    if (g_wv && g_pageReady) { PostJs(U2W(json).c_str()); return; }
    if (g_modPending.size() < 256) g_modPending.push_back(U2W(json));
}
static void ModFlushPending() {
    std::vector<std::wstring> q; q.swap(g_modPending);
    for (auto& m : q) PostJs(m.c_str());
    if (!q.empty()) Log("modules: %d message(s) from before the page was ready sent now", (int)q.size());
}
static bool ModMouseOnUi() {
    POINT p{}; const bool inClient=GetCursorPos(&p) && ScreenToClient(g_hwnd,&p);
    const bool foreground=GetForegroundWindow()==g_hwnd;
    const bool overlayHit=inClient && ((g_overlay && PtInRect(&g_floatRect,p)) || (g_hudOnly && PtInRect(&g_hudRect,p)));
    const bool over=foreground && g_shown && (g_active?g_htmlHover:overlayHit);
    unsigned buttons=0;
    for(int vk:{VK_LBUTTON,VK_RBUTTON,VK_MBUTTON,VK_XBUTTON1,VK_XBUTTON2}) if(GetAsyncKeyState(vk)&0x8000) buttons|=1u;
    return mouseui::ownership.blocked(over,buttons,GetTickCount());
}
static std::atomic<unsigned> g_gameDragAt{0};   // last drag on the 3D view (the game got the mouse with a button held)
static unsigned ModLastGameDrag() { return g_gameDragAt; }
static void ModEvent(int, const char* ev, void*) { modhost::event(ev); }
static std::string TopDialogName() {   // the top visible dialog (what the old UI's screen detection reported)
    int n = StackCount();
    for (int i = n - 1; i >= 0; i--) {
        StackEntry e = StackAt(i);
        uintptr_t d = e.visible ? DlgPtr(e.handle) : 0;
        if (d) return (const char*)(d + 8);
    }
    return "";
}
// The game's SwapBuffers (the frame is finished): the optional modules' frame end, then the HTML layer drawn over the picture.
// (One hook for both: MinHook cannot hook a function twice.)
typedef BOOL (WINAPI* SwapFn)(HDC);
static SwapFn g_swapWglOrig = nullptr, g_swapGdiOrig = nullptr;
static void* g_swapWgl = nullptr; static void* g_swapGdi = nullptr;
static thread_local int g_inSwap = 0;
// Diagnostics (test mode): "final.req" in the data folder -> the game's picture AFTER the HTML layer was drawn into it (what the player gets
// in every display mode, incl. exclusive full screen) as final-shot.bmp
static void MaybeFinalShot() {
    if ((g_frame % 15) != 0 || !TestMode()) return;
    const std::wstring req = g_dataDir + L"final.req";
    if (GetFileAttributesW(req.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    DeleteFileW(req.c_str());
    GLint vp[4] = {0, 0, 0, 0};
    glGetIntegerv(GL_VIEWPORT, vp);
    const int w = vp[2], h = vp[3];
    if (w <= 0 || h <= 0 || w > 8192 || h > 8192) { Log("final-shot: viewport %dx%d unusable", w, h); return; }
    std::vector<uint8_t> px((size_t)w * h * 4);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, w, h, 0x80E1 /*GL_BGRA*/, GL_UNSIGNED_BYTE, px.data());
    FILE* f = _wfopen((g_dataDir + L"final-shot.bmp").c_str(), L"wb");
    if (!f) return;
    BITMAPFILEHEADER fh = {}; BITMAPINFOHEADER bi = {};
    bi.biSize = sizeof bi; bi.biWidth = w; bi.biHeight = h; bi.biPlanes = 1; bi.biBitCount = 32;
    fh.bfType = 0x4D42; fh.bfOffBits = sizeof fh + sizeof bi; fh.bfSize = fh.bfOffBits + (DWORD)px.size();
    fwrite(&fh, sizeof fh, 1, f); fwrite(&bi, sizeof bi, 1, f); fwrite(px.data(), 1, px.size(), f); fclose(f);
    Log("final-shot saved (%dx%d, in-frame active: %d)", w, h, inframe::Active() ? 1 : 0);
}
// perf: the frame end's own time (modules + the layer into the picture) and the time between two frames (the real frame rate)
static PerfAcc g_pfSwap, g_pfLayer; static std::vector<float> g_pfGaps; static double g_pfLastSwap = 0;
static void ProfStats() {   // (at the start of every block of the sampling profile: how often the game called what since the last one)
    static unsigned long long gl = 0, di = 0, ks = 0, fr = 0; static ULONGLONG t = 0;
    const unsigned long long g2 = glcap::calls(), d2 = dimouse::calls(), k2 = g_nKeyState, f2 = (unsigned long long)g_frame; const ULONGLONG now = GetTickCount64();
    if (t) { const double s = (now - t) / 1000.0; Log("prof: per second: %.0f frames, %.0f hooked GL calls (%.0f a frame), %.0f DirectInput reads, %.0f key state calls", (f2 - fr) / s, (g2 - gl) / s, f2 > fr ? double(g2 - gl) / (f2 - fr) : 0.0, (d2 - di) / s, (k2 - ks) / s); }
    gl = g2; di = d2; ks = k2; fr = f2; t = now;
}
static const char* ProfTag() { static char b[96]; snprintf(b, sizeof b, "%s %s", g_lastPage.c_str(), g_active ? "HTML" : "classic"); return b; }
static void OnSwap(HDC dc) {
    if (g_inSwap++ != 0 || g_stopped) return;   // (wglSwapBuffers calls SwapBuffers: once per frame)
    if (g_prof) { static bool started = false; if (!started) { started = true; prof::Start(Log, ProfTag, ProfStats); } }
    const double t0 = g_perf ? NowUs() : 0;
    modhost::swapFrame();
    sprites::Flush();
    const double tl = g_perf ? NowUs() : 0;
    inframe::Draw(dc);
    if (g_perf) g_pfLayer.add(NowUs() - tl);
    MaybeFinalShot();
    if (g_perf) {
        const double t1 = NowUs(); g_pfSwap.add(t1 - t0);
        if (g_pfLastSwap && g_pfGaps.size() < 20000) g_pfGaps.push_back((float)(t0 - g_pfLastSwap));
        g_pfLastSwap = t0;
    }
}
static BOOL WINAPI SwapWglHook(HDC dc) { OnSwap(dc); const BOOL r = g_swapWglOrig(dc); --g_inSwap; return r; }
static BOOL WINAPI SwapGdiHook(HDC dc) { OnSwap(dc); const BOOL r = g_swapGdiOrig(dc); --g_inSwap; return r; }
static void SwapHookInstall() {
    const MH_STATUS st = MH_Initialize();
    if (st != MH_OK && st != MH_ERROR_ALREADY_INITIALIZED) { Log("MinHook: %d", (int)st); return; }
    HMODULE gl = LoadLibraryW(L"opengl32.dll"), gdi = GetModuleHandleW(L"gdi32.dll");
    g_swapWgl = gl ? (void*)GetProcAddress(gl, "wglSwapBuffers") : nullptr;
    g_swapGdi = gdi ? (void*)GetProcAddress(gdi, "SwapBuffers") : nullptr;
    int ok = 0;
    if (g_swapWgl && MH_CreateHook(g_swapWgl, (void*)SwapWglHook, (void**)&g_swapWglOrig) == MH_OK && MH_EnableHook(g_swapWgl) == MH_OK) ok++;
    if (g_swapGdi && MH_CreateHook(g_swapGdi, (void*)SwapGdiHook, (void**)&g_swapGdiOrig) == MH_OK && MH_EnableHook(g_swapGdi) == MH_OK) ok++;
    Log("SwapBuffers: %d of 2 hooked", ok);
}
static void SwapHookRemove() {   // (no MH_RemoveHook: a game thread may still return through the trampoline - see modhost::stop)
    if (g_swapWgl) MH_DisableHook(g_swapWgl);
    if (g_swapGdi) MH_DisableHook(g_swapGdi);
}

static void ModStart(bool reloaded) {
    if (g_userIni.empty()) return;
    const std::wstring uiDir = g_userIni.substr(0, g_userIni.find_last_of(L"\\/"));   // <save path>\mxb-ui
    CreateDirectoryW(uiDir.c_str(), nullptr);
    const std::wstring dir = uiDir + L"\\modules";
    const std::string save = W2U(uiDir.substr(0, uiDir.find_last_of(L"\\/")));
    modhost::Host h = { ModLog, ModPost, ModMouseOnUi, ModLastGameDrag };
    modhost::Addresses a = { G.gCam[0] ? (void*)A(G.gCam[0]) : nullptr, G.gCam[1] ? (void*)A(G.gCam[1]) : nullptr,
                             G.gLights ? (void*)A(G.gLights) : nullptr, G.gLightsEnd ? (void*)A(G.gLightsEnd) : nullptr };
    modhost::start(h, a, W2U(dir).c_str(), save.c_str(), reloaded);
    modhost::nativeUi(!HtmlOn());   // (started in the classic interface: no menu effects over it)
    g_modApi = MXBUI_Load();
    if (g_modApi && (g_modH = g_modApi->Register("mxb-ui", "MXB-UI", MXBUI_VERSION, "insane / dmkrtz")) > 0) g_modApi->SetCallback(g_modH, ModEvent, nullptr);
    Log("modules: camera %s, lights %s, settings page %s", a.cam0 && a.cam1 ? "found" : "missing", a.lights ? "found" : "missing", g_modH > 0 ? "registered" : "not available");
}
static void ModStop() {
    online::Stop();   // (signs off; its sendto watch goes before the modules end MinHook)
    serverlist::Stop();
    if (g_modApi && g_modH > 0) { g_modApi->SetCallback(g_modH, nullptr, nullptr); g_modApi->Unregister(g_modH); }
    g_modApi = nullptr; g_modH = 0;
    modhost::stop();
}
static void ModFrame() {
    modhost::frame();
    crash::Keep(); CrashStep();
    static std::string lastTop;
    std::string top = TopDialogName();
    if (report::g_open) top = "idd_mxbui_report";   // (our report popup is on top: no idle showcase, no camera keys of the main menu)
    else if (!g_ownModal.empty()) top = g_ownModal;   // (any other popup of ours: the same - no idle showcase while it waits for an answer)
    if (top != lastTop) { lastTop = top; modhost::screen(top.c_str()); }
    static bool wasRide = false;
    const bool ride = RidePage(g_lastPage);
    if (ride != wasRide) { wasRide = ride; modhost::track(ride); }
    {   // music: in the main menus only ("it should stop when I enter a server") - everything that is not a home/ page pauses it
        static int wasAway = -1;
        const bool known = !g_lastPage.empty() && g_lastPage != "splash";
        // (it plays on while joining - "connection" - so the wait is not silent; from the pit on it pauses)
        const int away = known && g_lastPage.rfind("home/", 0) != 0 && g_lastPage != "connection" ? 1 : 0;
        if (known && away != wasAway) { wasAway = away; modhost::musicAway(away != 0); }
    }
    static bool profileEdit = false;   // old pages.js: profile editing open -> camera on the rider's back
    const bool pe = AnyVisibleDialog("idd_profilemodify");
    if (pe != profileEdit) { profileEdit = pe; modhost::riderBack(pe); }
    if (g_modApi && g_modH > 0 && modhost::dirty()) g_modApi->Publish(g_modH, modhost::describe());
}
struct NavHandler : HandlerBase<ICoreWebView2NavigationCompletedEventHandler> {
    const int gen = g_gen;
    NavHandler() : HandlerBase(kIID_NavDone) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* a) override {
        if (gen != g_gen || g_stopped) return S_OK;
        BOOL ok = FALSE; a->get_IsSuccess(&ok);
        Log("Navigation completed: %s", ok ? "ok" : "ERROR");
        return S_OK;
    }
};

// The page's renderer (or the whole browser) stopped: without this the layer would stay "active" over a dead page and
// hide the game's menu. Renderer: reload the page (the game's menu is shown meanwhile). Browser: rebuild everything
// on the next frame. After 3 failures the plugin gives up for this game session and leaves the classic menus.
static int g_crashes = 0;
static ULONGLONG g_lastFailure = 0;

struct FailHandler : HandlerBase<ICoreWebView2ProcessFailedEventHandler> {
    int gen = g_gen;
    FailHandler() : HandlerBase(IID_ICoreWebView2ProcessFailedEventHandler) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2*, ICoreWebView2ProcessFailedEventArgs* a) override {
        if (gen != g_gen) return S_OK;
        COREWEBVIEW2_PROCESS_FAILED_KIND k = COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED;
        if (g_stopped || !a || FAILED(a->get_ProcessFailedKind(&k))) return S_OK;
        if (k != COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED &&
            k != COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED &&
            k != COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_UNRESPONSIVE) {
            Log("WebView2 helper process failed (kind %d), keeping the page", (int)k);
            return S_OK;
        }
        const auto now = GetTickCount64();
        InterlockedIncrement(&crash::webFaults);
        if (now - g_lastFailure > 60000) g_crashes = 0;
        g_lastFailure = now;
        cacheDeadline = 0; ++cacheRequest; g_fakeReadyAt = 0; g_holdUntil = 0;
        g_readyDeadline = now + 15000;
        g_cmds.clear();
        g_pageReady = false;
        if (++g_crashes > 3) { Log("WebView2 failed again (kind %d) - classic menus for this session", (int)k); g_wvFailed = true; return S_OK; }
        if (k == COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED) { Log("WebView2 browser process ended - rebuilding the HTML layer"); g_rebuild = true; }
        else if (k == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED || k == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_UNRESPONSIVE) {
            Log("WebView2 page process %s - reloading the page", k == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED ? "ended" : "not responding");
            if (!g_wv || FAILED(g_wv->Reload())) g_rebuild = true;
        }
        return S_OK;
    }
};
struct NavStartHandler : HandlerBase<ICoreWebView2NavigationStartingEventHandler> {
    const int gen = g_gen;
    NavStartHandler() : HandlerBase(IID_ICoreWebView2NavigationStartingEventHandler) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs*) override {
        if (gen != g_gen || g_stopped) return S_OK;
        g_cmds.clear(); g_fakeReadyAt = 0; g_readyDeadline = GetTickCount64() + 20000;
        g_pageReady = false;   // also when the page reloads itself: the layer waits for "ready" again
        return S_OK;
    }
};

// YouTube's / Google's ad and tracking addresses (modules/ytedge.h kBlockedUrls): answered 403, never loaded - the music module's
// embedded YouTube player plays without them
struct BlockHandler : HandlerBase<ICoreWebView2WebResourceRequestedEventHandler> {
    const int gen = g_gen;
    BlockHandler() : HandlerBase(kIID_ResReq) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* a) override {
        if (gen != g_gen || g_stopped) return S_OK;
        static std::atomic<int> n{0};
        ICoreWebView2WebResourceResponse* r = nullptr;
        if (a && g_env && SUCCEEDED(g_env->CreateWebResourceResponse(nullptr, 403, L"Blocked", L"", &r)) && r) { a->put_Response(r); r->Release(); }
        const int k = ++n; if (k == 1 || k % 100 == 0) Log("privacy: %d ad / tracking request(s) blocked", k);
        return S_OK;
    }
};

// DirectComposition: the layer as the topmost content of the game window (above the OpenGL picture) - Windows composes it
// over the game. Used when drawing into the game's frame is off (htmlui.ini in_frame=0) or not possible.
static bool AttachDComp() {
    typedef HRESULT (WINAPI *FnDC)(IUnknown*, REFIID, void**);
    HMODULE dc = LoadLibraryW(L"dcomp.dll");
    FnDC create = dc ? (FnDC)GetProcAddress(dc, "DCompositionCreateDevice") : nullptr;
    HRESULT h2 = create ? create(nullptr, kIID_DCompDev, (void**)&g_dcDev) : E_FAIL;
    if (SUCCEEDED(h2)) h2 = g_dcDev->CreateTargetForHwnd(g_hwnd, TRUE, &g_dcTarget);
    if (SUCCEEDED(h2)) h2 = g_dcDev->CreateVisual(&g_dcVisual);
    if (SUCCEEDED(h2)) h2 = g_dcTarget->SetRoot(g_dcVisual);
    if (SUCCEEDED(h2)) h2 = g_comp->put_RootVisualTarget(g_dcVisual);
    if (SUCCEEDED(h2) && !g_onScreen) h2 = g_dcVisual->SetOffsetX(-32000.0f);
    if (SUCCEEDED(h2)) h2 = g_dcDev->Commit();
    if (FAILED(h2)) { Log("DirectComposition failed: 0x%08lx", h2); return false; }
    Log("Layer composed over the game window (DirectComposition)");
    return true;
}

struct CompDone : HandlerBase<ICoreWebView2CreateCoreWebView2CompositionControllerCompletedHandler> {
    int gen = g_gen;
    CompDone() : HandlerBase(kIID_CompDone) {}
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr, ICoreWebView2CompositionController* c) override {
        if (gen != g_gen || g_stopped || g_wvFailed || !g_hwnd) return S_OK;
        if (FAILED(hr) || !c) {
            Log("CompositionController failed: 0x%08lx", hr); g_wvFailed = true;
            if (!g_compatLayer.empty())   // tested 2026-12-05: "Windows 7" compatibility mode -> 0x8007139f, the game keeps its own UI
                Log("CAUSE: Windows compatibility mode \"%s\" is set for mxbikes.exe - the HTML interface cannot run in it. "
                    "Turn it off: right-click mxbikes.exe > Properties > Compatibility (also \"Change settings for all users\"), "
                    "or remove the entry for mxbikes.exe under HKCU/HKLM\\Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers.",
                    g_compatLayer.c_str());
            return S_OK;
        }
        g_comp = c; c->AddRef();
        c->QueryInterface(kIID_Ctrl, (void**)&g_ctrl);
        if (!g_ctrl) { Log("no ICoreWebView2Controller"); g_wvFailed = true; return S_OK; }

        // the layer drawn into the game's own frame (src/inframe.cpp); where that is not possible: composed over the game window
        IUnknown* fv = g_cfg.inFrame ? inframe::CreateVisual(Log) : nullptr;
        HRESULT h2 = fv ? g_comp->put_RootVisualTarget(fv) : E_FAIL;
        if (fv && FAILED(h2)) { Log("in-frame: the WebView did not take the visual (0x%08lx)", h2); inframe::Shutdown(); }
        if (FAILED(h2) && !AttachDComp()) { g_wvFailed = true; return S_OK; }
        {   // one page pixel = one pixel of the game's picture - in the frame and over the window alike (else the page took the monitor's
            // scaling: at 300 % it was 3x too large, or - with "High DPI scaling: Application" for mxbikes.exe - a quarter in the top left)
            ICoreWebView2Controller3* c3 = nullptr;
            if (SUCCEEDED(g_ctrl->QueryInterface(kIID_Ctrl3, (void**)&c3)) && c3) {
                double was = 0; c3->get_RasterizationScale(&was);
                c3->put_ShouldDetectMonitorScaleChanges(FALSE);
                c3->put_BoundsMode(COREWEBVIEW2_BOUNDS_MODE_USE_RAW_PIXELS);
                c3->put_RasterizationScale(1.0);
                c3->Release();
                Log("%s: page scale 1 (the monitor's was %.2f)", SUCCEEDED(h2) ? "in-frame" : "over the window", was);
            }
        }

        ICoreWebView2Controller2* c2 = nullptr;
        if (SUCCEEDED(g_ctrl->QueryInterface(kIID_Ctrl2, (void**)&c2)) && c2) {
            COREWEBVIEW2_COLOR transparent = {0, 0, 0, 0};
            c2->put_DefaultBackgroundColor(transparent);
            c2->Release();
        }
        g_ctrl->get_CoreWebView2(&g_wv);
        if (!g_wv) { Log("no ICoreWebView2"); g_wvFailed = true; return S_OK; }

        ICoreWebView2Settings* st = nullptr;
        if (SUCCEEDED(g_wv->get_Settings(&st)) && st) {
            st->put_AreDevToolsEnabled(g_cfg.devtools);
            st->put_AreDefaultContextMenusEnabled(g_cfg.devtools);
            st->put_IsStatusBarEnabled(FALSE);
            st->put_IsZoomControlEnabled(FALSE);
            // the browser's own keys off (Ctrl+F opened Edge's search bar over the game; Ctrl+P, F5, F3 ...) - copy / paste in the
            // text fields stay (they are editing keys, not browser keys)
            ICoreWebView2Settings3* s3 = nullptr;
            if (SUCCEEDED(st->QueryInterface(kIID_Settings3, (void**)&s3)) && s3) { if (!g_cfg.devtools) s3->put_AreBrowserAcceleratorKeysEnabled(FALSE); s3->Release(); }
            st->Release();
        }
        if (g_cfg.slowCpu > 1 && g_cfg.slowCpu <= 20) {   // (test only: a slow PC on the fast test machine)
            wchar_t j[48]; swprintf(j, 48, L"{\"rate\":%d}", g_cfg.slowCpu);
            g_wv->CallDevToolsProtocolMethod(L"Emulation.setCPUThrottlingRate", j, new DevToolsDone());
        }
        ICoreWebView2_3* w3 = nullptr;
        if (SUCCEEDED(g_wv->QueryInterface(kIID_WV2_3, (void**)&w3)) && w3) {
            std::wstring web = g_webDir.substr(0, g_webDir.size() - 1);
            HRESULT hm = w3->SetVirtualHostNameToFolderMapping(L"mxbui.example", web.c_str(),
                                                               COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_DENY_CORS);
            Log("Folder mapping mxbui.example -> %s: 0x%08lx", W2U(web).c_str(), hm);
            // music module: the player page on an origin of its own (YouTube's scripts run there - they never get this
            // page's channel to the plugin: messages are taken only from https://mxbui.example/) and the music folder
            w3->SetVirtualHostNameToFolderMapping(L"mxbplayer.example", web.c_str(), COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_DENY_CORS);
            if (!g_userIni.empty()) {
                const std::wstring ui = g_userIni.substr(0, g_userIni.find_last_of(L"\\/"));        // <save path>\mxb-ui
                const std::wstring music = ui.substr(0, ui.find_last_of(L"\\/")) + L"\\music";     // <save path>\music
                CreateDirectoryW(music.c_str(), nullptr);
                w3->SetVirtualHostNameToFolderMapping(L"mxbmusic.example", music.c_str(), COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_DENY_CORS);
                // the player's settings file (store.js): <save path>\mxb-ui\store\ui-settings.js, read by the page before its other scripts
                CreateDirectoryW(ui.c_str(), nullptr);
                const std::wstring sdir = ui + L"\\store";
                CreateDirectoryW(sdir.c_str(), nullptr);
                HRESULT hs = w3->SetVirtualHostNameToFolderMapping(L"mxbuser.example", sdir.c_str(), COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_DENY_CORS);
                Log("Folder mapping mxbuser.example -> %s: 0x%08lx", W2U(sdir).c_str(), hs);
            }
            w3->Release();
        }
        EventRegistrationToken tok;
        {   // privacy: Edge's strict tracking prevention for this WebView, and the ad / tracking addresses blocked (YouTube in the music module)
            ICoreWebView2_13* w13 = nullptr;
            if (SUCCEEDED(g_wv->QueryInterface(kIID_WV2_13, (void**)&w13)) && w13) {
                ICoreWebView2Profile* pr = nullptr;
                if (SUCCEEDED(w13->get_Profile(&pr)) && pr) {
                    ICoreWebView2Profile3* p3 = nullptr;
                    if (SUCCEEDED(pr->QueryInterface(kIID_Profile3, (void**)&p3)) && p3) { p3->put_PreferredTrackingPreventionLevel(COREWEBVIEW2_TRACKING_PREVENTION_LEVEL_STRICT); p3->Release(); }
                    pr->Release();
                }
                w13->Release();
            }
            int nf = 0;
            for (const char* u : ytedge::kBlockedUrls) if (SUCCEEDED(g_wv->AddWebResourceRequestedFilter(U2W(u).c_str(), COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL))) nf++;
            BlockHandler* bh = new BlockHandler(); g_wv->add_WebResourceRequested(bh, &tok); bh->Release();
            Log("privacy: strict tracking prevention, %d ad / tracking filters", nf);
        }
        MsgHandler* mh = new MsgHandler(); g_wv->add_WebMessageReceived(mh, &tok); mh->Release();
        NavHandler* nh = new NavHandler(); g_wv->add_NavigationCompleted(nh, &tok); nh->Release();
        NavStartHandler* ns = new NavStartHandler(); g_wv->add_NavigationStarting(ns, &tok); ns->Release();
        FailHandler* fh = new FailHandler(); g_wv->add_ProcessFailed(fh, &tok); fh->Release();

        UpdateBounds(true);
        SetLayer(false, false);
        NavigateCurrentPage();
        Log("WebView2 ready, loading %s", W2U(g_cfg.url).c_str());
        return S_OK;
    }
};

struct EnvDone : HandlerBase<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler> {
    int gen = g_gen;
    EnvDone() : HandlerBase(kIID_EnvDone) {}
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr, ICoreWebView2Environment* env) override {
        if (gen != g_gen || g_stopped || g_wvFailed || !g_hwnd) return S_OK;
        if (FAILED(hr) || !env) { Log("WebView2 environment failed: 0x%08lx", hr); g_wvFailed = true; return S_OK; }
        g_env = env; env->AddRef();
        ICoreWebView2Environment3* e3 = nullptr;
        if (FAILED(env->QueryInterface(kIID_Env3, (void**)&e3)) || !e3) {
            Log("WebView2 runtime too old (no Environment3)"); g_wvFailed = true; return S_OK;
        }
        CompDone* cd = new CompDone();
        HRESULT h2 = e3->CreateCoreWebView2CompositionController(g_hwnd, cd);
        cd->Release(); e3->Release();
        if (FAILED(h2)) { Log("CreateCompositionController: 0x%08lx", h2); g_wvFailed = true; }
        return S_OK;
    }
};

static void StartWebView() {
    g_wvStarted = true;
    g_readyDeadline = GetTickCount64() + 30000;
    HRESULT hr = g_comOk ? S_OK : CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    g_comOk = SUCCEEDED(hr);   // S_OK or S_FALSE (already initialized)
    if (!g_comOk) { Log("COM on game thread is not STA (0x%08lx) - WebView2 not possible", hr); g_wvFailed = true; return; }
    g_comThread = GetCurrentThreadId();
    std::wstring loader = g_assetDir + L"WebView2Loader.dll";
    static HMODULE l = nullptr;
    if (!l) l = LoadLibraryW(loader.c_str());
    if (!l) { Log("WebView2Loader.dll missing: %s", W2U(loader).c_str()); g_wvFailed = true; return; }
    typedef HRESULT (STDAPICALLTYPE *FnCreate)(PCWSTR, PCWSTR, ICoreWebView2EnvironmentOptions*,
                                                ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*);
    FnCreate create = (FnCreate)GetProcAddress(l, "CreateCoreWebView2EnvironmentWithOptions");
    if (!create) { Log("CreateCoreWebView2EnvironmentWithOptions missing"); g_wvFailed = true; return; }
    std::wstring udf = g_dataDir + L"WebView2";
    {   // Windows compatibility mode for mxbikes.exe (e.g. "Windows 7", set by hand or by another plugin): Windows passes
        // it on to child processes through __COMPAT_LAYER - the WebView2 browser would then believe it runs on Windows 7
        // and the layer fails (0x8007139f). Only our children lose it; the game itself keeps its compatibility mode.
        wchar_t cl[256] = L"";
        if (GetEnvironmentVariableW(L"__COMPAT_LAYER", cl, 256)) {
            Log("Windows compatibility mode for the game is on (\"%s\") - not passed on to WebView2", W2U(cl).c_str());
            SetEnvironmentVariableW(L"__COMPAT_LAYER", nullptr);
            SetEnvironmentVariableW(L"MXBUI_COMPAT_LAYER", cl);   // kept for a reloaded core (log cause, notice in the game)
            g_compatLayer = W2U(cl);
        } else if (GetEnvironmentVariableW(L"MXBUI_COMPAT_LAYER", cl, 256)) g_compatLayer = W2U(cl);
    }
    // The UI layer must never be throttled (the game window is often not "foreground" as Chromium sees it)
    // (test only, htmlui.ini devtools=1: the DevTools port 9333 on 127.0.0.1 - live tests read the page's state through it)
    // Chromium draws a window-less (composition) page at 60 frames a second whatever the monitor does - on a 144/180 Hz game the menu
    // then felt like 60 fps or less. --disable-frame-rate-limit lifts that (frames are only made when the page changes; htmlui.ini ui_fps_limit=1 = off again).
    std::wstring wvArgs = L"--disable-background-timer-throttling --disable-renderer-backgrounding --disable-backgrounding-occluded-windows"
                          L" --autoplay-policy=no-user-gesture-required";   // (fallback route of the menu sounds: the page plays them - web/sound.js)
    if (!g_cfg.uiFpsLimit) wvArgs += L" --disable-frame-rate-limit";
    if (g_cfg.devtools) wvArgs += L" --remote-debugging-port=9333 --remote-debugging-address=127.0.0.1";
    SetEnvironmentVariableW(L"WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS", wvArgs.c_str());
    Log("WebView2 frame rate limit: %s", g_cfg.uiFpsLimit ? "Chromium's (60)" : "lifted");
    EnvDone* ed = new EnvDone();
    hr = create(nullptr, udf.c_str(), nullptr, ed);
    ed->Release();
    Log("Starting WebView2 (data folder %s): 0x%08lx", W2U(udf).c_str(), hr);
    if (FAILED(hr)) g_wvFailed = true;
}

static void PostJs(const wchar_t* json) {
    if (g_wv && g_pageReady) { g_wv->PostWebMessageAsJson(json); if (g_perf) { g_pfPosts++; g_pfBytes += wcslen(json) * 2; } }
}

// ---------------------------------------------------------------------------
// Window subclass: mouse/keys go to the HTML while it is active
// ---------------------------------------------------------------------------
static LRESULT CallOrig(HWND h, UINT m, WPARAM w, LPARAM l) {
    return g_procUnicode ? CallWindowProcW(g_origProc, h, m, w, l) : CallWindowProcA(g_origProc, h, m, w, l);
}

static bool NavBlocked();   // key binding / calibration open (defined with the gamepad code)
static bool g_escInject = false, g_escOurs = false;   // Esc held for the player view (PlayerViewEsc): passed on again / our press in progress
// Esc while the chat line is open: only the chat closes (the game opened its pause menu over it). While the chat is open, and until that
// Esc is released, the game sees no Esc (DirectInput, key state, its message loop); the line is emptied and ended with Enter (ChatEscTick).
static bool g_chatEscMask = false, g_chatEscClose = false;
static int g_bigW = 0, g_bigH = 0;   // test only (size.req): window may be larger than the screen
static LRESULT CALLBACK SubProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (g_stopped || h != g_hwnd) return CallOrig(h, m, w, l);   // replaced core still in a window procedure chain: pass on
    if (m == WM_DEVICECHANGE) g_padRescan = true;
    {   // diagnosis (on a multiplayer track "T" + "Hi" arrives as "i" - the first letter after opening the chat is lost):
        // after a "T" key on a track, the next keys the game window gets - which message, which key, who has the focus - a few times a session
        static int watch = 0, sessions = 0;
        if (m == WM_KEYDOWN && w == 'T' && !(l & 0x40000000) && RidePage(g_lastPage) && sessions < 6) { watch = 10; sessions++; }
        if (watch > 0 && (m == WM_KEYDOWN || m == WM_KEYUP || m == WM_CHAR || m == WM_SYSKEYDOWN)) {
            watch--;
            HWND f = GetFocus(); wchar_t cls[64] = L""; if (f) GetClassNameW(f, cls, 64);
            Log("chat keys: %s vk %#x (%c) repeat %d | focus %s%s | page %s", m == WM_KEYDOWN ? "down" : m == WM_KEYUP ? "up" : m == WM_CHAR ? "char" : "sysdown",
                (unsigned)w, (w >= 32 && w < 127) ? (char)w : '.', (int)((l >> 30) & 1), f == h ? "game window" : f ? "other: " : "none", f && f != h ? W2U(cls).c_str() : "", g_lastPage.c_str());
        }
    }
    // player view: Tab on a multiplayer track opens it (the HTML layer is off there, so before everything else), Tab closes it
    // (Tab always; toggled when it is released - like every menu of ours)
    // "Report a problem": Alt+Shift+F everywhere (was Ctrl+Shift+F - Ctrl+F also toggles the game's frame counter; with Alt the
    // key comes as WM_SYSKEYDOWN). While the page has the keyboard, report.js sends the same key.
    if ((m == WM_SYSKEYDOWN || m == WM_KEYDOWN) && w == 'F' && !(l & 0x40000000) && (GetKeyState(VK_MENU) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000) && !(GetKeyState(VK_CONTROL) & 0x8000)) { ReportOpen(!report::g_open); return 0; }
    static bool tabDown = false;
    if (m == WM_KEYDOWN && w == VK_TAB && !g_pageKbd && (g_pvOpen || PlayerViewAllowed())) { if (!(l & 0x40000000)) tabDown = true; return 0; }
    if (m == WM_KEYUP && w == VK_TAB && tabDown) { tabDown = false; if (g_pvOpen || PlayerViewAllowed()) PlayerView(!g_pvOpen); return 0; }
    // Esc on the multiplayer track while riding: its window messages are held back as well - online the game's HUD opens the pause menu
    // from WM_KEYDOWN (measured 2026-12-09 in a hosted session: DirectInput held back, the pause menu still opened on the press).
    // PlayerViewEsc decides: a held Esc is ours (g_escOurs: its messages go to the game as WM_NULL), a long one opens the player view.
    if (((m == WM_KEYDOWN || m == WM_KEYUP) && w == VK_ESCAPE) || (m == WM_CHAR && w == 27)) {
        if (g_escInject) { if (m == WM_KEYUP) g_escInject = false; }
        else if (g_escOurs) return 0;
    }
    if (RidePage(g_lastPage)) {   // T guard (see g_chatOpenAtKey)
        if (m == WM_CHAR && g_dropChars) return 0;
        if (m == WM_KEYDOWN) {
            g_dropChars = false;
            // ... only if it IS the chat key (its scan code = the game's CTRL_CHAT): on some PCs the "T" message comes before the chat opens and
            // the next key - the first letter - was dropped instead (a test log: "chat: key 72 ... dropped" = "H" of "Hi")
            const int chatDik = modhost::chatKeyDik(), sc = (int)((l >> 16) & 0xFF);
            const bool isChatKey = chatDik > 0 ? sc == chatDik : w == 'T';
            // the chat key with the plugin window (F8) open (not typing in one of its fields): the window closes and the chat opens as
            // always - with the window open the typed line did not show (neither in the chat window's Say line nor on the HUD)
            if (isChatKey && !(l & 0x40000000) && g_floatOpen && !g_pageKbd && !RideChatEditing(2)) SetFloat(false, "chat key");   // (the chat window's (F5) own box counted as an open chat line: with F5 open first, T did not close the window)
            if (isChatKey && !(l & 0x40000000) && !g_chatOpenAtKey && (!g_chatOpenFrame || GetTickCount64() - g_chatOpenedAt < 400) && RideChatEditing()) {
                g_chatOpenAtKey = true; g_dropChars = true;
                Log("chat: key %u that opened the chat dropped (not typed)", (unsigned)w);
                return 0;
            }
        }
    } else g_chatOpenAtKey = false;
    if (m == WM_SETCURSOR && LOWORD(l) == HTCLIENT && HwCursorWanted()) { SetCursor(g_hwCur); return TRUE; }
    // riding and our pointer not wanted: no Windows pointer at all over the game (the white arrow showed while riding, e.g. when the
    // display count was left at 0 - other plugins such as MXBMRP3 draw their pointer into the picture, they do not need Windows' one)
    if (m == WM_SETCURSOR && LOWORD(l) == HTCLIENT && RidePage(g_lastPage)) { SetCursor(nullptr); return TRUE; }   // the theme's pointer (hardware)
    if (m == WM_CLOSE) modhost::gameExit();   // (Alt+F4 / window closed: the game saves the profile - our camera values out first)
    if (m == WM_CANCELMODE || m == WM_CAPTURECHANGED || m == WM_KILLFOCUS || (m == WM_ACTIVATEAPP && !w)) mouseui::ownership.cancel(GetTickCount());
    if (m == WM_ACTIVATEAPP) {   // Alt+Tab: log it; when the game comes back, attach the layer again (see ReattachLayer)
        Log("Game window %s", w ? "activated" : "deactivated");
        if (w) { g_reattach = 2; g_refocus = 3; }
    }     // a controller was plugged in or out
    if (!g_stopped && (m == WM_KEYDOWN || m == WM_SYSKEYDOWN || m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN || m == WM_MBUTTONDOWN ||
                       m == WM_MOUSEWHEEL || m == WM_MOUSEMOVE || m == WM_KEYUP || m == WM_SYSKEYUP || m == WM_LBUTTONUP || m == WM_RBUTTONUP || m == WM_MBUTTONUP)) {
        // optional modules: the old UI's scene hotkeys, and any real input ends the showcase (the whole press is swallowed)
        // (only the release of the press that ended it is swallowed - once, and only within 2 s: a counter of 8 releases swallowed the
        // next clicks' releases too, a click on e.g. Settings then did nothing)
        static UINT swallowUp = 0; static WPARAM swallowKey = 0; static ULONGLONG swallowUntil = 0; static POINT from = {-1, -1};
        const bool upMsg = m == WM_KEYUP || m == WM_SYSKEYUP || m == WM_LBUTTONUP || m == WM_RBUTTONUP || m == WM_MBUTTONUP;
        if (upMsg) {
            if (swallowUp == m && ((m != WM_KEYUP && m != WM_SYSKEYUP) || w == swallowKey) && GetTickCount64() < swallowUntil) { swallowUp = 0; return 0; }
        }
        else {
            const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0, shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0, alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
            if ((m == WM_KEYDOWN || m == WM_SYSKEYDOWN) && modhost::hotkey((int)w, ctrl, shift, alt, 0)) return 0;
            if (m == WM_MOUSEWHEEL && ctrl && shift && modhost::hotkey(0, true, true, false, (short)HIWORD(w) / 120)) return 0;
            bool real = m != WM_MOUSEMOVE;
            if (m == WM_MOUSEMOVE) { POINT q = {(short)LOWORD(l), (short)HIWORD(l)}; if (abs(q.x - from.x) + abs(q.y - from.y) > 12) { real = from.x >= 0; from = q; } }
            // (the mouse passing over the game while another window is in front is no activity: the idle showcase stays / starts)
            if (m == WM_MOUSEMOVE && real) { DWORD fp = 0; HWND fg = GetForegroundWindow(); if (fg) GetWindowThreadProcessId(fg, &fp); if (fp != GetCurrentProcessId()) real = false; }
            if (real && modhost::input(true)) {
                if (m != WM_MOUSEMOVE && m != WM_MOUSEWHEEL) {
                    swallowUp = m == WM_LBUTTONDOWN ? WM_LBUTTONUP : m == WM_RBUTTONDOWN ? WM_RBUTTONUP : m == WM_MBUTTONDOWN ? WM_MBUTTONUP : m == WM_SYSKEYDOWN ? WM_SYSKEYUP : WM_KEYUP;
                    swallowKey = w; swallowUntil = GetTickCount64() + 2000;
                }
                return 0;
            }
        }
    }
    if (g_shown && g_comp) {   // shown = active or overlay, and not hidden by the Steam overlay
        switch (m) {
        case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK:
        case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK:
        case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MBUTTONDBLCLK:
        case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL: case WM_XBUTTONDOWN: case WM_XBUTTONUP: {
            POINT pt = {(short)LOWORD(l), (short)HIWORD(l)};
            UINT32 data = 0;
            if (m == WM_MOUSEWHEEL || m == WM_MOUSEHWHEEL) { ScreenToClient(h, &pt); data = (UINT32)(short)HIWORD(w); }
            if (m == WM_XBUTTONDOWN || m == WM_XBUTTONUP) data = HIWORD(w);
            bool down = (m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN || m == WM_MBUTTONDOWN || m == WM_XBUTTONDOWN || m == WM_LBUTTONDBLCLK || m == WM_RBUTTONDBLCLK || m == WM_MBUTTONDBLCLK);
            bool up = (m == WM_LBUTTONUP || m == WM_RBUTTONUP || m == WM_MBUTTONUP || m == WM_XBUTTONUP);
            // Free area (e.g. bike/rider in idd_home): the game keeps receiving the mouse. Overlay (floating window
            // while riding): only the window's rectangle belongs to the HTML - decided here, without waiting for the page.
            // (riding: a plugin card takes the mouse over itself - with MXBMRP3 its pointer stayed under the card and
            // the card's range slider could not be used)
            const bool overHtml = g_active ? g_htmlHover : ((g_overlay && PtInRect(&g_floatRect, pt) != FALSE) || (g_hudOnly && PtInRect(&g_hudRect, pt) != FALSE));
            if (!g_active && down) { static ULONGLONG at = 0; if (GetTickCount64() - at > 1000) { at = GetTickCount64(); Log("riding: click at %ld,%ld -> %s (card %ld,%ld-%ld,%ld, cards only %d, window %d)", pt.x, pt.y, overHtml ? "the card / window" : "the game", g_hudRect.left, g_hudRect.top, g_hudRect.right, g_hudRect.bottom, (int)g_hudOnly, (int)g_overlay); } }
            if (!g_active && overHtml != g_overOverlay) { g_overOverlay = overHtml; if (overHtml && g_hwCur && g_hwShow && HwPointerAllowed()) SetCursor(g_hwCur); }
            const unsigned buttons=LOWORD(w)&(MK_LBUTTON|MK_RBUTTON|MK_MBUTTON|MK_XBUTTON1|MK_XBUTTON2);
            const bool toGame=mouseui::ownership.message(overHtml,down,up,buttons,GetTickCount());
            g_nativeCapture=mouseui::ownership.gameDrag();
            if (!toGame) {
                if (down) SetCapture(h);
                if (up && !buttons) ReleaseCapture();
            }
            if (modsweb::Mouse(h, m, w, data, pt)) return 0;   // (the MXB-Mods browser in the game's frame: its area is its own)
            g_comp->SendMouseInput((COREWEBVIEW2_MOUSE_EVENT_KIND)m,
                                   (COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS)LOWORD(w), data, pt);
            if (up && !buttons) g_nativeCapture = false;
            if (toGame && m == WM_MOUSEMOVE && (w & (MK_LBUTTON | MK_RBUTTON))) g_gameDragAt = GetTickCount();   // (modules: own view taken over)
            if (toGame) return CallOrig(h, m, w, l);
            return 0;
        }
        case WM_KEYDOWN:
            if (g_chatOff && RidePage(g_lastPage) && !RideChatEditing()) {   // chat off on this server (see g_chatOff)
                const int dik = modhost::chatKeyDik(), sck = (int)((l >> 16) & 0xFF);
                if ((dik > 0 ? sck == dik : w == 'T') && !(l & 0x40000000)) {
                    g_chatKeyAt = GetTickCount64();
                    PostJs(L"{\"type\":\"chatoffflash\"}");   // (a short note on the screen - the chat line has it once per server already)
                    if (g_chatModule) return 0;   // (better chat shows our note - without it the game's own "Chat Disabled" line says it)
                }
                if (w == VK_BACK && GetTickCount64() - g_chatKeyAt < 5000) return 0;
            }
            if (!g_active) break;   // overlay (floating window while riding): every key stays with the game
            // On the track only the pause menu and the plugin window are navigated; the chat (T ... Enter / Esc) and everything else
            // stay with the game. The game keeps its own "chat open" state that only its own Enter / Esc end - when the page took
            // Enter, the game stayed in chat mode and ignored every further key (softlock after Enter).
            if (RideGameKeys()) break;
            // Esc on the track: the game reads it itself and opens its pause menu BEFORE this message arrives - with the chat history
            // (F5) shown the layer is on, and the page sent the same Esc to the fresh pause menu, which closed it again
            // (no pause menu while F5 was open). The press that opened it (and its repeats) stay with the game.
            // the player view (opened by holding Esc): the held key's repeats are dropped (they closed the view at once); a new press is the page's (closes it)
            if (w == VK_ESCAPE && modsweb::s_open) { if (!(l & 0x40000000)) modsweb::Close(); return 0; }   // (the MXB-Mods browser: Esc closes it, never the game's "Exit?")
            if (w == VK_ESCAPE && report::g_open) { PostJs(L"{\"type\":\"key\",\"vk\":27}"); return 0; }   // (the report window: Esc closes it, never the game's pause menu)
            if (w == VK_ESCAPE && g_pvOpen) { if (l & 0x40000000) return 0; PostJs(L"{\"type\":\"key\",\"vk\":27}"); return 0; }
            if (w == VK_ESCAPE && RidePage(g_lastPage) && (!g_pauseSeen || (l & 0x40000000) || GetTickCount64() - g_pauseOpenedAt < 400)) break;
            if (g_pvOpen && w == VK_TAB) return 0;
            // quick chat open: X = the auto chat messages (keyboard like the pad's X) - the arrows, PgUp / PgDn, Esc / Backspace come below
            if (g_qcOpen && w == 'X') { PostJs(L"{\"type\":\"key\",\"vk\":88}"); return 0; }
            // viewer: Space belongs to the game ("hide / show interface" - the mouse turns the camera only then)
            if (w == VK_SPACE && ViewerPage(g_lastPage)) break;
            // replay: Space hides / shows the replay HUD, Tab the rating, Ctrl+Tab the telemetry (the game's own keys, "?" in the replay) - the page
            // used them to move its focus / press the focused button instead (issue 16); not while a text field of the page has the keyboard
            if ((w == VK_SPACE || w == VK_TAB) && !g_pageKbd && AnyVisibleDialog("idd_replay")) break;
            // navigation keys (nav.js): arrows, Enter/Space, Esc/Backspace, Tab, PageUp/PageDown (tabs)
            // Ctrl+Shift / Ctrl+Alt + key: the camera / sun keys (taken above when a module is on) - never navigation
            if ((GetKeyState(VK_CONTROL) & 0x8000) && ((GetKeyState(VK_SHIFT) & 0x8000) || (GetKeyState(VK_MENU) & 0x8000))) break;
            if (w == VK_ESCAPE || w == VK_RETURN || w == VK_UP || w == VK_DOWN || w == VK_LEFT ||
                w == VK_RIGHT || w == VK_TAB || w == VK_BACK || w == VK_SPACE || w == VK_PRIOR || w == VK_NEXT) {
                if (NavBlocked()) break;   // key binding: the game gets the key (also Enter, Esc, arrows, Space)
                wchar_t b[64]; swprintf(b, 64, L"{\"type\":\"key\",\"vk\":%u}", (unsigned)w);
                PostJs(b);
                return 0;
            }
            break;
        }
    }
    if (m == WM_SIZE) UpdateBounds(false);
    if (m == WM_GETMINMAXINFO && g_bigW) {   // test: allow a window larger than the (virtual) screen
        LRESULT r = CallOrig(h, m, w, l);
        MINMAXINFO* mm = (MINMAXINFO*)l;
        mm->ptMaxTrackSize.x = mm->ptMaxSize.x = g_bigW + 64; mm->ptMaxTrackSize.y = mm->ptMaxSize.y = g_bigH + 64;
        return r;
    }
    if (m == WM_KEYDOWN && RidePage(g_lastPage)) {   // T guard: the chat state after the game has handled this key
        LRESULT r = CallOrig(h, m, w, l);
        g_chatOpenAtKey = RideChatEditing();
        return r;
    }
    return CallOrig(h, m, w, l);
}

static bool Subclass() {
    // A later hook can keep our proc in its chain across WebView recovery.
    if (g_origProc && IsWindow(g_subclassWindow)) {
        if (g_subclassWindow != g_hwnd) return false;
        Log("Window %p reusing existing subclass", (void*)g_hwnd);
        return true;
    }
    g_procUnicode = IsWindowUnicode(g_hwnd) != FALSE;
    LONG_PTR old = g_procUnicode ? SetWindowLongPtrW(g_hwnd, GWLP_WNDPROC, (LONG_PTR)SubProc)
                                 : SetWindowLongPtrA(g_hwnd, GWLP_WNDPROC, (LONG_PTR)SubProc);
    if (!old || old == (LONG_PTR)SubProc) return false;
    g_subclassWindow = g_hwnd;
    g_origProc = (WNDPROC)old;
    Log("Window %p subclassed (%s)", (void*)g_hwnd, g_procUnicode ? "Unicode" : "ANSI");
    return true;
}

static void Unsubclass() {
    if (!g_hwnd || !g_origProc || g_hwnd != g_subclassWindow) return;
    if (!IsWindow(g_hwnd)) { g_origProc = nullptr; g_subclassWindow = nullptr; return; }
    LONG_PTR cur = g_procUnicode ? GetWindowLongPtrW(g_hwnd, GWLP_WNDPROC) : GetWindowLongPtrA(g_hwnd, GWLP_WNDPROC);
    if (cur == (LONG_PTR)SubProc) {
        if (!(g_procUnicode ? SetWindowLongPtrW(g_hwnd, GWLP_WNDPROC, (LONG_PTR)g_origProc)
                            : SetWindowLongPtrA(g_hwnd, GWLP_WNDPROC, (LONG_PTR)g_origProc))) return;
        g_subclassWindow = nullptr;
    }
    else return;   // someone subclassed after us: stay in the chain (SubProc only passes on once stopped)
    g_origProc = nullptr;
}

// ---------------------------------------------------------------------------
// Gamepad (XInput) -> HTML navigation ("couch mode", web/nav.js)
// The original UI cannot be used with a gamepad. While the HTML layer is in control and the game is in the
// foreground, the buttons/sticks of all connected XInput pads are combined into one bit mask and sent to the page
// as {"type":"pad","b":<bits>} whenever it changes (XInput button bits + stick/trigger bits from 0x10000).
// XInput is loaded at runtime (xinput1_4 / 1_3 / 9_1_0) - no extra dependency; without it nothing happens.
// ---------------------------------------------------------------------------
struct XPadState { DWORD packet; WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; DWORD reservedEx; };   // = XINPUT_STATE (+ the extra DWORD XInputGetStateEx may write)
typedef DWORD (WINAPI *FnXInputGetState)(DWORD, XPadState*);
static FnXInputGetState g_xget = nullptr;
// XInputGetStateEx (ordinal 100 of xinput1_4 / xinput1_3): like XInputGetState, plus the Guide (Xbox) button 0x0400.
// The game reads pads through DirectInput and the normal XInput state, where the Guide button does not exist - so it is
// the one button that can leave "assign a control" (idd_wait_control) with a gamepad: every other button would be
// taken as the new binding.
static FnXInputGetState g_xgetEx = nullptr;
static bool g_xtried = false;
static DWORD g_padBits = 0, g_padSeen = 0;   // last sent bits, slots with a connected pad
static void PostPad(DWORD bits, bool beat = false) {
    wchar_t b[80]; swprintf(b, 80, L"{\"type\":\"pad\",\"b\":%lu%ls}", (unsigned long)bits, beat ? L",\"h\":1" : L"");
    PostJs(b);
}
#include "dipad.h"   // PlayStation and other controllers without XInput (DirectInput)
// "assign a control" (idd_wait_control): every button becomes the binding. Select / Start (Back / Menu, Create / Options) can be assigned
// too, but only when they are RELEASED again (held back from the game while held; a short pulse is given to the game then) - so that
// both held together can be the cancel (Select + Options, like in other games). The game never sees the single press while held.
static std::atomic<unsigned> g_xiBindForce{0};   // 0x10 / 0x20: the pulse for the game (GameXInputGetState and dimouse)
static void ComboCancel() {
    if (g_frame & 1) return;
    static bool was = false, swallow = false; static unsigned lastSingle = 0, pulse = 0; static ULONGLONG pulseUntil = 0;
    const int h = VisibleDialogHandle("idd_wait_control");
    const ULONGLONG now = GetTickCount64();
    if (!h) { was = swallow = false; lastSingle = pulse = 0; g_xiBindForce = 0; dimouse::padBindForce(0); return; }
    DWORD bits = 0;
    for (DWORD i = 0; g_xget && i < 4; i++) { XPadState st = {}; if (g_xget(i, &st) == ERROR_SUCCESS) bits |= st.buttons; }
    bits |= dipad::Poll(g_hwnd);
    const unsigned b = bits & 0x30;
    const bool combo = b == 0x30;
    if (combo && !was) { Log("pad: Select + Options held - assign a control cancelled"); DoClick(h, "ID_CANCEL"); swallow = true; lastSingle = 0; }
    was = combo;
    if (!b) swallow = false;
    if (!swallow) {
        if (b == 0x10 || b == 0x20) lastSingle = b;
        else if (!b && lastSingle) { pulse = lastSingle; pulseUntil = now + 150; lastSingle = 0; Log("pad: %s released alone - assigned", pulse == 0x10 ? "Options" : "Select"); }
    }
    const unsigned f = (now < pulseUntil) ? pulse : 0u;
    g_xiBindForce = f; dimouse::padBindForce(f);
}
// The game waits for a key/button to assign (or calibrates axes): navigation must not take any input then
static bool ReplayGameKeyDown() {   // a key the replay of the game itself uses (see the "?" of the replay)
    auto k = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
    if (k(VK_SPACE) || k(VK_TAB) || k(VK_DIVIDE) || k(VK_DECIMAL)) return true;
    for (int v = VK_NUMPAD0; v <= VK_NUMPAD9; v++) if (k(v)) return true;
    for (int v = '0'; v <= '4'; v++) if (k(v)) return true;
    return false;
}
static bool NavBlocked() { return AnyVisibleDialog("idd_wait_control") || AnyVisibleDialog("idd_calibration"); }
// quick chat: holding the chosen D-pad direction (alone) for the chosen time on a multiplayer track opens the menu
// Private message from the player view (keyboard): the game's own chat line opens with "@#<number> " in front (the game's private message, PiBoSo: "@#7 Hello"). The game opens its chat
// from its own keyboard reading (the chat key of Settings > Controls - controls.txt CTRL_CHAT, T by default), so that key is pressed for it; as soon as the chat line is being edited
// the prefix is put in (API 0x110, the editing goes on). Not open within 1.5 s (other key bound): the view's hint stays the way.
static std::string g_dmPrefix; static ULONGLONG g_dmAt = 0; static int g_dmStage = 0;
static int g_dmKey = 20;   // the game's chat key (DirectInput code = keyboard scan code; >= 0x80: an extended key)
static void DmKey(bool up) {
    INPUT in = {}; in.type = INPUT_KEYBOARD; in.ki.wScan = (WORD)(g_dmKey & 0x7F);
    in.ki.dwFlags = KEYEVENTF_SCANCODE | (g_dmKey & 0x80 ? KEYEVENTF_EXTENDEDKEY : 0) | (up ? KEYEVENTF_KEYUP : 0);
    SendInput(1, &in, sizeof(INPUT));
}
// (the key is pressed a few frames later, once the view is closed and the game reads its keys again - held for 100 ms like a real press)
static void ChatWithPrefix(const std::string& prefix) {
    g_dmKey = modhost::chatKeyDik();   // the player's own chat key (Settings > Controls), read when needed
    if (g_dmKey <= 0) { Log("player view: the chat is not on a keyboard key (Settings > Controls) - not opened"); return; }
    g_dmPrefix = prefix; g_dmAt = GetTickCount64(); g_dmStage = 0; Log("player view: private message - opening the chat (key %d)", g_dmKey);
}
static void ChatPrefixTick() {
    if (g_dmPrefix.empty()) return;
    const ULONGLONG t = GetTickCount64() - g_dmAt;
    if (g_dmStage == 0 && t >= 120 && !g_active) { DmKey(false); g_dmStage = 1; return; }
    if (g_dmStage == 1 && t >= 230) { DmKey(true); g_dmStage = 2; }
    if (t > 2000) { if (g_dmStage == 1) DmKey(true); Log("player view: the chat did not open"); g_dmPrefix.clear(); return; }
    if (g_dmStage < 1) return;
    const int n = StackCount();
    for (int i = 0; i < n; i++) {
        StackEntry e = StackAt(i);
        uintptr_t d = e.visible ? DlgPtr(e.handle) : 0;
        for (int k = 0; d && k < 100; k++) {
            uintptr_t it = rd<uintptr_t>(d + 0x40 + 8 * k);
            if (!it || rd<int>(it + 0x3C) || items::CheckType(it) < 0 || rd<int>(it + 0x38) != off::IT_EDITBOX) continue;
            uintptr_t sub = rd<uintptr_t>(it + 0x88);
            if (!sub || !items::Readable(sub + 0x34) || rd<int>(sub + 0x34) || !rd<int>(sub + 0x2C) || !items::HaveApi()) continue;
            const int r = items::Api()(items::C(0x110), e.handle | (k + 1), items::ToAnsi(g_dmPrefix).c_str());
            Log("player view: chat line prefilled (r=%d)", r);
            g_dmPrefix.clear(); return;
        }
    }
}
// Esc in the open chat line (g_chatEscClose): the line emptied (the game's text call) and Enter pressed for the game - an empty line
// sends nothing, the chat closes
static void ChatEscTick() {
    if (!g_chatEscClose) return;
    g_chatEscClose = false;
    const int n = StackCount();
    for (int i = 0; i < n; i++) {
        StackEntry e = StackAt(i);
        uintptr_t d = e.visible ? DlgPtr(e.handle) : 0;
        for (int k = 0; d && k < 100; k++) {
            uintptr_t it = rd<uintptr_t>(d + 0x40 + 8 * k);
            if (!it || rd<int>(it + 0x3C) || items::CheckType(it) < 0 || rd<int>(it + 0x38) != off::IT_EDITBOX) continue;
            uintptr_t sub = rd<uintptr_t>(it + 0x88);
            if (!sub || !items::Readable(sub + 0x34) || rd<int>(sub + 0x34) || !rd<int>(sub + 0x2C) || !items::HaveApi()) continue;
            items::Api()(items::C(0x110), e.handle | (k + 1), "");
            PostMessageW(g_hwnd, WM_KEYDOWN, VK_RETURN, 0x001C0001); PostMessageW(g_hwnd, WM_KEYUP, VK_RETURN, 0xC01C0001);
            return;
        }
    }
}
static bool g_pvAnyTrack = false;   // test (pvtest.req): the player view also on an offline track - the test machine has no online server
static bool PlayerViewTrack() { return g_lastPage.rfind("mtrackm", 0) == 0 || (g_pvAnyTrack && RidePage(g_lastPage)); }
static bool PlayerViewAllowed() {
    return g_pageReady && HtmlOn() && !report::g_open && PlayerViewTrack() && modhost::chatValue("pv") != 0 && !AnyVisibleDialog("test_panel") && !g_floatOpen && !g_qcOpen;
}
static void PlayerView(bool open) {
    if (open == g_pvOpen) return;
    g_pvOpen = open;
    wchar_t b[96]; swprintf(b, 96, L"{\"type\":\"players\",\"open\":%ls,\"loader\":%d}", open ? L"true" : L"false", g_hostp ? g_hostp->loaderVersion : 0);
    PostJs(b);   // (loader < 4: no race data - the page says that the full installer is needed once)
    if (open) racedata::Send(true, true);
    Log("player view %s", open ? "opened" : "closed");
}
// gamepad (page "Players", key pvpad): 0 hold Menu / Options (default, 1.5 s: kPvHoldMs), 1 Xbox / PS button, 2 View / Create, 3 off.
// The Xbox / PS button cannot be bound in the game, but Steam opens its overlay with it ("Guide button focuses Steam") and Windows maybe
// the Xbox Game Bar - a plugin cannot stop either, so holding Menu / Options is the default: in the game's default setup the button does
// nothing on the track (measured 2026-12-08); a player who bound it to pause gets the pause menu - then the view stays closed.
// Player view with the controller: in the PAUSE MENU of a multiplayer track (holding Menu / Options against the
// game's own pause did not work reliably - the game reads the pad itself; now the pause menu shows the players and the map, see
// PlayerViewPause). The Xbox / PS button (pvpad 1) still opens the separate view; the Tab key as well. Nothing is held back from
// the game any more, except that the game gets no buttons / D-pad while the separate view is open.
// The game's own controller plugin (plugins\xinput64.dli - Settings > Input, controller "XInput"): it reads the pad through
// XInputGetState, not DirectInput - holding Menu / Options back from the game failed there (the pause menu opened at
// once). Its import of XInputGetState is redirected (only that module - the plugin's own pad reading is not touched): buttons can be
// held back from the game (mask), pressed for it (force), or all buttons and the D-pad held back (block: player view open). Same bit
// values as the plugin's nav bits (0x10 Menu / Start / Options, 0x20 View / Back / Create).
static std::atomic<bool> g_xiBindArm{false}, g_xiBindBlock{false};   // "assign a control": see GameXInputGetState
static std::atomic<unsigned> g_xiMask{0}, g_xiForce{0}; static std::atomic<bool> g_xiBlock{false}, g_xiDiag{false}, g_xiBlockNav{false};
static FnXInputGetState g_xiOrig = nullptr;
static DWORD WINAPI GameXInputGetState(DWORD i, XPadState* st) {
    const DWORD r = g_xiOrig(i, st);
    if (r != ERROR_SUCCESS || !st) return r;
    if (headingmod::enabled()) headingmod::filterXInput(&st->lt, &st->rt, &st->lx, &st->ly, &st->rx, &st->ry, (unsigned)i);   // (Heading dead zone)
    if (g_xiDiag) { static WORD last[4]; static int n = 0; if (i < 4 && last[i] != st->buttons) { last[i] = st->buttons; if (++n <= 60) Log("game controller plugin reads pad %lu buttons %04x (mask %x)", (unsigned long)i, st->buttons, (unsigned)g_xiMask); } }
    if (g_xiBindBlock) { if (!(st->buttons & 0x0FFF & ~0x0400)) g_xiBindBlock = false; else st->buttons = 0; return r; }   // after the assignment: held back until everything is released (the same button would open the dialog again / switch the tab)
    if (g_xiBindArm) {   // the first press is the one that is assigned; Start / Back stay away (they are the cancel combination)
        st->buttons &= (WORD)~0x0030; st->buttons |= (WORD)(g_xiBindForce & 0x30);
        if (st->buttons & 0x0FFF & ~0x0400) g_xiBindBlock = true;
        return r;
    }
    if (g_xiBlock) st->buttons &= 0x0400;   // (the Guide button stays - the game does not use it)
    else if (g_xiBlockNav) st->buttons &= (WORD)(0x0400 | 0x0010 | 0x0020) & (WORD)~g_xiMask;   // menu block: only Guide / Start / Back (dimouse g_padBlockNav)
    else { st->buttons &= (WORD)~g_xiMask; st->buttons |= (WORD)g_xiForce; }
    return r;
}
static void HookGameXInput() {   // once the game has loaded its controller plugin (it may load it later than this core)
    static int state = 0; static ULONGLONG next = 0;
    if (state || GetTickCount64() < next) return;
    next = GetTickCount64() + 2000;
    HMODULE m = GetModuleHandleW(L"xinput64.dli");
    if (!m) return;
    state = 1;
    auto* base = (BYTE*)m; auto* nt = (IMAGE_NT_HEADERS64*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dd.VirtualAddress) { Log("game controller plugin: no imports"); return; }
    for (auto* d = (IMAGE_IMPORT_DESCRIPTOR*)(base + dd.VirtualAddress); d->Name; d++) {
        if (_strnicmp((const char*)(base + d->Name), "xinput", 6) != 0) continue;
        auto* names = (IMAGE_THUNK_DATA64*)(base + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
        auto* iat = (IMAGE_THUNK_DATA64*)(base + d->FirstThunk);
        for (; names->u1.AddressOfData; names++, iat++) {
            const bool byName = !IMAGE_SNAP_BY_ORDINAL64(names->u1.Ordinal);
            const bool hit = byName ? strcmp((const char*)((IMAGE_IMPORT_BY_NAME*)(base + names->u1.AddressOfData))->Name, "XInputGetState") == 0
                                    : IMAGE_ORDINAL64(names->u1.Ordinal) == 2;
            if (!hit) continue;
            DWORD old; if (!VirtualProtect(&iat->u1.Function, sizeof(ULONGLONG), PAGE_READWRITE, &old)) continue;
            g_xiOrig = (FnXInputGetState)iat->u1.Function; iat->u1.Function = (ULONGLONG)&GameXInputGetState;
            VirtualProtect(&iat->u1.Function, sizeof(ULONGLONG), old, &old);
            state = 2; Log("game controller plugin (xinput64.dli, %s): its XInputGetState goes through the plugin", (const char*)(base + d->Name));
            return;
        }
    }
    Log("game controller plugin: XInputGetState import not found");
}
static void UnhookGameXInput() {   // (the core stops: the import back to the original)
    HMODULE m = GetModuleHandleW(L"xinput64.dli");
    if (!m || !g_xiOrig) return;
    auto* base = (BYTE*)m; auto* nt = (IMAGE_NT_HEADERS64*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    for (auto* d = (IMAGE_IMPORT_DESCRIPTOR*)(base + dd.VirtualAddress); dd.VirtualAddress && d->Name; d++)
        for (auto* iat = (IMAGE_THUNK_DATA64*)(base + d->FirstThunk); iat->u1.Function; iat++)
            if (iat->u1.Function == (ULONGLONG)&GameXInputGetState) {
                DWORD old; VirtualProtect(&iat->u1.Function, sizeof(ULONGLONG), PAGE_READWRITE, &old);
                iat->u1.Function = (ULONGLONG)g_xiOrig; VirtualProtect(&iat->u1.Function, sizeof(ULONGLONG), old, &old);
            }
}

// Player view with the controller (page "Players", "Button"): 0 hold Menu / Options, 1 Xbox / PS button, 2 hold View / Create, 3 off.
// Holding (again - now that the game's controller plugin is filtered too): on a multiplayer track, while riding,
// the chosen button is held back from the game from its first poll. Released before 0.5 s: the plugin presses it for the game
// (a few frames) - the pause menu opens on release instead of on press. Held 0.5 s: the player view opens; the game gets nothing.
// Pressed again while the view is open: the view closes (on release). In the pause menu and everywhere else the button is the game's.
// The Xbox / PS button (1) toggles on release (the game does not use it); the Tab key as well.
static unsigned g_testPadMask = 0;   // (test: padmask.req)
// Holding Esc / Menu-Options for the player view (like the game's reset: a tap resets at once, holding fills a circle
// and then does the hard reset): the press works at once as in the game - the pause menu opens on key down, no delay. Held on, the
// page shows "Opening player view..." filling at the bottom (from 0.2 s - a tap shows nothing); after 1.5 s the plugin closes the pause
// menu (Continue) and opens the player view once it is gone. Released earlier: the pause menu stays. Whether the press began while
// riding comes from the previous frame - the game opens its pause menu before this code sees the key in the same frame.
static const ULONGLONG kPvHoldMs = 1500, kPvHoldShowMs = 200;
static bool g_pvAllowedPrev = false, g_pvOpenPrev = false;   // the state at the end of the last frame
static bool g_pvPendingOpen = false; static ULONGLONG g_pvPendingAt = 0;
static void PvHoldShow(bool on, ULONGLONG elapsed) {
    wchar_t b[96]; swprintf(b, 96, L"{\"type\":\"players\",\"hold\":%ls,\"total\":%llu,\"elapsed\":%llu}", on ? L"true" : L"false",
                            (unsigned long long)kPvHoldMs, (unsigned long long)elapsed);
    PostJs(b);
}
static void PvHoldDone(const char* how) {
    const int ph = VisibleDialogHandle("test_panel");
    if (ph) DoClick(ph, "ID_CONTINUE");   // (the pause menu the press opened)
    g_pvPendingOpen = true; g_pvPendingAt = GetTickCount64();
    Log("player view: %s held %.1f s - pause menu closed, view opens", how, kPvHoldMs / 1000.0);
}
// one hold (Esc or the pad's button): returns true while the key is ours after the switch (it must stay away from the game until released)
struct PvHold {
    ULONGLONG downAt = 0; bool was = false, ours = false, shown = false, used = false, closing = false;
    bool step(bool down, const char* how) {
        const ULONGLONG now = GetTickCount64();
        // (the page is told at once: while the key is held the pause menu stays hidden - "no pause menu when the key is obviously held",
        //; the game itself pauses at once; the countdown shows from 0.2 s on, released earlier the menu appears)
        if (down && !was) { downAt = now; used = false; shown = false; closing = g_pvOpenPrev; ours = !closing && g_pvAllowedPrev; if (ours) { shown = true; PvHoldShow(true, 0); } }
        if (down && ours && !used) {
            const ULONGLONG t = now - downAt;
            if (t >= kPvHoldMs) { used = true; if (shown) PvHoldShow(false, t); shown = false; PvHoldDone(how); }
        }
        if (!down && was) {
            if (shown) PvHoldShow(false, 0);
            shown = false;
            if (closing && g_pvOpen) PlayerView(false);   // (a press while the view is open closes it, on release)
        }
        was = down;
        return down && (used || closing);
    }
};
static void PvHoldTick() {   // the view opens once the pause menu is gone (at most 1.5 s later)
    if (!g_pvPendingOpen) return;
    if (!AnyVisibleDialog("test_panel")) { g_pvPendingOpen = false; PlayerView(true); }
    else if (GetTickCount64() - g_pvPendingAt > 1500) { g_pvPendingOpen = false; Log("player view: the pause menu did not close"); }
}
static void PlayerViewPad(DWORD bits) {
    static bool ownSet = false; if (!ownSet) { ownSet = true; dimouse::setOwnDevices(dipad::IsOwn); }
    HookGameXInput();
    {   // diagnosis on the track (a few lines per session): which controller buttons / keys the game itself reads - to see how the pause
        // menu is opened on a player's setup (Options as a controller button, or Esc from Steam Input)
        const bool ride = RidePage(g_lastPage); g_xiDiag = ride || g_testPadMask; dimouse::padDiag(ride || g_testPadMask);
    }
    if (g_pvOpen && (!PlayerViewTrack() || AnyVisibleDialog("test_panel"))) PlayerView(false);
    dimouse::padBlockView(g_pvOpen || report::g_open); g_xiBlock = g_pvOpen || report::g_open;   // (the report window takes the pad too)
    {   // our menu on the track takes the D-pad / face buttons (quick chat open, the pause menu in the HTML layer) - see dimouse g_padBlockNav
        // ... but only once the buttons that opened it are released: the quick chat opens with a held D-pad direction, which also walks the
        // rider back - it stays with the game until it is let go
        const bool want = g_qcOpen || (RidePage(g_lastPage) && g_active && AnyVisibleDialog("test_panel"));
        static bool nav = false;
        if (!want) nav = false; else if (!nav && !(bits & 0xF30Fu)) nav = true;   // (D-pad, LB / RB, A B X Y all released)
        static bool was = false; if (nav != was) { was = nav; Log("pad for the game: %s", nav ? "menu block (quick chat / pause menu: only Menu / View and the sticks)" : "free"); }
        dimouse::padBlockNav(nav); g_xiBlockNav = nav;
    }
    const int mode = modhost::chatValue("pvpad");
    const unsigned btn = mode == 0 ? 0x10u : mode == 2 ? 0x20u : 0u;
    static PvHold hold;
    const bool keep = btn && hold.step((bits & btn) != 0, "button");
    unsigned mask = keep ? btn : 0u; const unsigned force = 0;   // (after the switch: the held button stays away from the game)
    if (g_testPadMask) mask |= g_testPadMask;
    dimouse::padMask(mask); dimouse::padForce(force); dimouse::padPass(false);
    g_xiMask = mask; g_xiForce = force;
    if (mode == 1) {   // Guide / PS: the game does not use it
        static bool gWas = false; const bool gDown = (bits & 0x400) != 0;
        if (!gDown && gWas && (g_pvOpen || PlayerViewAllowed())) PlayerView(!g_pvOpen);   // (on release)
        gWas = gDown;
    }
}
// Holding Esc (keyboard - next to Tab): on a multiplayer track, while riding, Esc is held back from the game (it reads
// the keyboard through DirectInput and opened its pause menu 12 ms after the key went down - measured). Released before 0.5 s: the
// plugin presses Esc for the game (a few frames) - the pause menu opens on release. Held 0.5 s: the player view opens, no pause menu.
// While the view is open, Esc is the page's (it closes the view). In the pause menu and everywhere else Esc is the game's as always.
// The game's message loop (PeekMessageA, imported by mxbikes.exe): online the HUD took Esc there, before the window procedure
// (measured 2026-12-09, hosted session: DirectInput and the window messages held back - the pause menu still opened on the press).
// While Esc is ours (riding on the multiplayer track, see PlayerViewEsc), its key messages become WM_NULL for the game.
typedef BOOL (WINAPI* FnPeekA)(LPMSG, HWND, UINT, UINT, UINT);
static FnPeekA g_peekOrig = nullptr;
static BOOL WINAPI GamePeekMessageA(LPMSG m, HWND h, UINT a, UINT b, UINT rm) {
    const BOOL r = g_peekOrig(m, h, a, b, rm);
    const bool esc = r && m && (((m->message == WM_KEYDOWN || m->message == WM_KEYUP || m->message == WM_SYSKEYDOWN) && m->wParam == VK_ESCAPE) || (m->message == WM_CHAR && m->wParam == 27));
    if (esc && m->message == WM_KEYDOWN && (rm & PM_REMOVE) && RidePage(g_lastPage) && g_chatEscMask && !g_chatEscClose && !(m->lParam & 0x40000000)) { g_chatEscClose = true; Log("chat: Esc closes the chat line"); }
    const bool hold = esc && !g_escInject && (g_escOurs || g_chatEscMask);
    if (esc && RidePage(g_lastPage)) { static int n = 0; if (++n <= 30) Log("game message loop: Esc message %#x (remove %u) %s", m->message, rm & PM_REMOVE, hold ? "held back" : "passed"); }
    if (hold) m->message = WM_NULL;
    if (r && m && (rm & PM_REMOVE) && g_escInject && m->message == WM_KEYUP && m->wParam == VK_ESCAPE) g_escInject = false;
    return r;
}
static bool PatchImport(HMODULE mod, const char* dll, const char* fn, void* hook, void** orig, bool restore = false) {
    auto* base = (BYTE*)mod; auto* nt = (IMAGE_NT_HEADERS64*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dd.VirtualAddress) return false;
    for (auto* d = (IMAGE_IMPORT_DESCRIPTOR*)(base + dd.VirtualAddress); d->Name; d++) {
        if (_stricmp((const char*)(base + d->Name), dll) != 0 || !d->OriginalFirstThunk) continue;
        auto* names = (IMAGE_THUNK_DATA64*)(base + d->OriginalFirstThunk); auto* iat = (IMAGE_THUNK_DATA64*)(base + d->FirstThunk);
        for (; names->u1.AddressOfData; names++, iat++) {
            if (IMAGE_SNAP_BY_ORDINAL64(names->u1.Ordinal) || strcmp((const char*)((IMAGE_IMPORT_BY_NAME*)(base + names->u1.AddressOfData))->Name, fn) != 0) continue;
            DWORD old; if (!VirtualProtect(&iat->u1.Function, 8, PAGE_READWRITE, &old)) return false;
            if (restore) { if (iat->u1.Function == (ULONGLONG)hook) iat->u1.Function = (ULONGLONG)*orig; }
            else { *orig = (void*)iat->u1.Function; iat->u1.Function = (ULONGLONG)hook; }
            VirtualProtect(&iat->u1.Function, 8, old, &old);
            return true;
        }
    }
    return false;
}
static void HookGamePeek() {
    static bool done = false; if (done) return; done = true;
    if (PatchImport(GetModuleHandleW(nullptr), "USER32.dll", "PeekMessageA", (void*)&GamePeekMessageA, (void**)&g_peekOrig)) Log("game message loop: PeekMessageA goes through the plugin (Esc for the player view)");
    else Log("game message loop: PeekMessageA import not found");
}
// Keyboard state functions (the game may fetch them at run time - they are not in its import table): queries of Esc FROM THE GAME
// (its return address inside mxbikes.exe) are answered "up" while Esc is ours on the track; ours and other modules' are untouched.
typedef SHORT (WINAPI* FnKeyState)(int);
static FnKeyState g_gaksOrig = nullptr, g_gksOrig = nullptr;
static bool FromGame(void* ret) { return g_base && (uintptr_t)ret >= g_base && (uintptr_t)ret < g_base + 0x4000000; }
static SHORT KeyStateFilter(SHORT v, int vk, void* ret, const char* fn) {
    ++g_nKeyState;
    if (vk != VK_ESCAPE || !FromGame(ret) || !RidePage(g_lastPage)) return v;
    const bool hold = !g_escInject && (g_escOurs || g_chatEscMask);
    if (v & 0x8000) { static int n = 0; if (++n <= 20) Log("game asks %s(Esc): down, %s", fn, hold ? "held back" : "passed"); }
    return hold ? 0 : v;
}
static SHORT WINAPI HookGetAsyncKeyState(int vk) { return KeyStateFilter(g_gaksOrig(vk), vk, __builtin_return_address(0), "GetAsyncKeyState"); }
static SHORT WINAPI HookGetKeyState(int vk) { return KeyStateFilter(g_gksOrig(vk), vk, __builtin_return_address(0), "GetKeyState"); }
static void HookKeyStates() {
    static bool done = false; if (done) return; done = true;
    HMODULE u = GetModuleHandleW(L"user32.dll"); if (!u) return;
    void* a = (void*)GetProcAddress(u, "GetAsyncKeyState"); void* k = (void*)GetProcAddress(u, "GetKeyState");
    int ok = 0;
    if (a && MH_CreateHook(a, (void*)&HookGetAsyncKeyState, (void**)&g_gaksOrig) == MH_OK && MH_EnableHook(a) == MH_OK) ok++;
    if (k && MH_CreateHook(k, (void*)&HookGetKeyState, (void**)&g_gksOrig) == MH_OK && MH_EnableHook(k) == MH_OK) ok++;
    Log("keyboard state functions: %d of 2 watched (Esc for the player view)", ok);
}
static void UnhookGamePeek() { if (g_peekOrig) PatchImport(GetModuleHandleW(nullptr), "USER32.dll", "PeekMessageA", (void*)&GamePeekMessageA, (void**)&g_peekOrig, true); }
static void SetFloat(bool open, const char* why);
static void PlayerViewEsc() {
    HookGamePeek(); HookKeyStates();
    if (RidePage(g_lastPage)) dimouse::padDiag(true);   // (diagnosis lines on the track, a few per session)
    { static ULONGLONG next = 0; if (g_pageReady && GetTickCount64() >= next) { next = GetTickCount64() + 3000; dimouse::hookGameDevices(g_base); } }   // (the game's own devices, see dimouse)
    const bool fg = g_hwnd && GameFront();
    static PvHold hold;
    const bool keep = hold.step(fg && !g_chatEscMask && (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0, "Esc");   // (Esc of the open chat: not the player view)
    // The plugin window (F8) open while riding, no pause menu: Esc closes that window - and is not the game's until it is released
    // (the game opened its pause menu behind the window, where the page hides it: paused with nothing to see; with the chat window
    // (F5) shown as well, Esc did nothing at all).
    static bool floatEscMask = false, floatEscWas = false;
    {
        const bool fl = RidePage(g_lastPage) && g_floatOpen && !AnyVisibleDialog("test_panel"), escDown = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
        if (fl) { floatEscMask = true; if (fg && escDown && !floatEscWas) SetFloat(false, "Esc"); }
        else if (!escDown) floatEscMask = false;
        floatEscWas = escDown;
    }
    g_escOurs = keep || floatEscMask;       // (the window messages / key state of a held Esc after the switch: not for the game)
    {   // chat line open: Esc is ours (see g_chatEscMask) - and stays ours until it is released after the chat closed
        const bool chat = RidePage(g_lastPage) && RideChatEditing(), escDown = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
        if (chat) g_chatEscMask = true; else if (!escDown && !g_chatEscClose) g_chatEscMask = false;
    }
    dimouse::escMask(keep || floatEscMask || g_chatEscMask); dimouse::escForce(false);
    ChatEscTick();
    PvHoldTick();
    g_pvAllowedPrev = PlayerViewAllowed(); g_pvOpenPrev = g_pvOpen;   // (for the next frame's new presses)
}
// The pause menu on a multiplayer track: the players and the track map are shown with it (players.js "pause"). Race data are sent
// while it is open, like for the separate view.
static void PlayerViewPause() {
    {   // the pause menu of the track as seen by the last frame (Esc guard in the window procedure)
        const bool p = RidePage(g_lastPage) && AnyVisibleDialog("test_panel");
        if (p && !g_pauseSeen) g_pauseOpenedAt = GetTickCount64();
        g_pauseSeen = p;
    }
    const bool want = g_pageReady && modhost::chatValue("pv") != 0 && modhost::chatValue("pvpause") != 0 && g_lastPage.rfind("mtrackm", 0) == 0 && AnyVisibleDialog("test_panel");
    if (want == g_pvPause) return;
    g_pvPause = want;
    wchar_t b[96]; swprintf(b, 96, L"{\"type\":\"players\",\"pause\":%ls,\"loader\":%d}", want ? L"true" : L"false", g_hostp ? g_hostp->loaderVersion : 0);
    PostJs(b);
    if (want) racedata::Send(true, true);
    Log("player view in the pause menu %s", want ? "shown" : "hidden");
}
static void QuickChatTrigger(DWORD bits) {
    static ULONGLONG since = 0; static bool fired = false;
    const bool allowed = g_chatModule && g_pageReady && !g_chatOff && g_lastPage.rfind("mtrackm", 0) == 0 && modhost::chatValue("qc") != 0 &&
                         !AnyVisibleDialog("test_panel") && !g_floatOpen;
    if (g_qcOpen && g_lastPage.rfind("mtrackm", 0) != 0) g_qcOpen = false;   // left the track
    // "Opening quick chat ..." (players.js hold pill, like the player view); g_qcPill keeps the layer on for it
    auto showPill = [&](bool on, ULONGLONG el) {
        if (!on && !g_qcPill) return; g_qcPill = on;
        wchar_t b[160]; swprintf(b, 160, L"{\"type\":\"players\",\"hold\":%ls,\"total\":%d,\"elapsed\":%llu,\"label\":\"Opening quick chat ...\"}", on ? L"true" : L"false",
                                 modhost::chatValue("qchold"), (unsigned long long)el);
        PostJs(b);
    };
    {   // chat off on this server: the quick chat button held says so on the screen instead of opening nothing
        static ULONGLONG offAt = 0;
        if (g_chatOff && g_chatModule && g_lastPage.rfind("mtrackm", 0) == 0 && modhost::chatValue("qc") != 0 && (bits & 0xFFFF) == (1u << modhost::chatValue("qcbtn"))) {
            if (GetTickCount64() - offAt > 2500) { offAt = GetTickCount64(); PostJs(L"{\"type\":\"chatoffflash\"}"); }
        }
    }
    if (g_qcOpen || !allowed) { since = 0; fired = false; showPill(false, 0); return; }
    const DWORD want = 1u << modhost::chatValue("qcbtn");   // XInput D-pad: up 1, down 2, left 4, right 8
    // keyboard (page "Chat": qckb): the arrow key of the same direction held alone - off by default, keyboard riders steer with the arrows
    if (modhost::chatValue("qckb") && g_hwnd && GameFront()) {
        auto k = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
        bits |= (k(VK_UP) ? 1u : 0) | (k(VK_DOWN) ? 2u : 0) | (k(VK_LEFT) ? 4u : 0) | (k(VK_RIGHT) ? 8u : 0);
    }
    const ULONGLONG now = GetTickCount64();
    if ((bits & 0xFFFF) == want) {
        if (!since) since = now;
        // D-pad down while the bike moves backwards: not quick chat - neither the "Opening quick chat ..." bar nor the menu (this press only)
        if (!fired && modhost::chatValue("qcbtn") == 1 && online::OwnMovedBackwards(1000)) {
            fired = true; showPill(false, 0);
            if (now - since >= (ULONGLONG)modhost::chatValue("qchold")) Log("quick chat not opened: the bike moves backwards");
            return;
        }
        if (since != now && !fired && now - since >= (ULONGLONG)modhost::chatValue("qchold")) {
            fired = true;
            // D-pad down held while the bike moves backwards (many riders have forward / back walking on up / down): that is movement, not quick chat.
            // Only this press is dropped (fired stays set); a new press when standing still opens as usual.
            if (modhost::chatValue("qcbtn") == 1 && online::OwnMovedBackwards(1000)) { showPill(false, 0); Log("quick chat not opened: the bike moves backwards"); return; }
            g_qcOpen = true; showPill(false, 0);
            const std::string au = modhost::chatAutoJson();
            std::wstring j = L"{\"type\":\"qchat\",\"open\":true,\"auto\":" + U2W(au) + L"}";
            PostJs(j.c_str());
            int set = 10; for (size_t p = 0; (p = au.find("\"\"", p)) != std::string::npos; p += 2) set--;   // (empty texts: "")
            Log("quick chat opened (auto chat: %d of 10 set)", set);   // (only the count - no chat texts in the log)
        }
        else if (!fired && now - since >= 150 && !g_qcPill) showPill(true, now - since);   // (after a short moment: a tap shows nothing)
    } else { since = 0; fired = false; showPill(false, 0); }
}
// a Sony controller that is connected while the pad reaches the game through XInput (Steam Input, DS4Windows ...): Steam shows a DualSense
// as an "XBOX 360" pad (VID 28DE) - the present HID devices are asked for VID 054C instead (DualSense by cable, Xbox
// icons). PID of the first Sony pad, 0 = none; looked up at most every 5 s.
#include <setupapi.h>
// (a background thread: the device list costs several ms - on the game thread it showed as 9 ms frames; again only when a device is
// plugged in / out: WM_DEVICECHANGE)
static std::atomic<unsigned> g_sonyPid{0}; static std::atomic<int> g_sonyState{0};   // 0 not asked, 1 asking, 2 known
static DWORD WINAPI SonyPadThread(void*) {
    unsigned pid = 0;
    HDEVINFO set = SetupDiGetClassDevsW(nullptr, L"HID", nullptr, DIGCF_PRESENT | DIGCF_ALLCLASSES);
    if (set != INVALID_HANDLE_VALUE) {
        SP_DEVINFO_DATA d = { sizeof d }; wchar_t id[512];
        for (DWORD i = 0; !pid && SetupDiEnumDeviceInfo(set, i, &d); i++) {
            if (!SetupDiGetDeviceInstanceIdW(set, &d, id, 512, nullptr)) continue;
            for (wchar_t* c = id; *c; c++) *c = towupper(*c);
            const wchar_t* v = wcsstr(id, L"VID_054C&PID_");
            if (v) { unsigned p = 0; swscanf(v + 13, L"%4x", &p); if (p == 0x0CE6 || p == 0x0DF2 || dipad::IsPs4((WORD)p)) pid = p; }   // DualSense (Edge), DualShock 4 (+ adapter)
        }
        SetupDiDestroyDeviceInfoList(set);
    }
    g_sonyPid = pid; g_sonyState = 2;
    return 0;
}
static unsigned SonyPadPid() {
    static bool rescanSeen = false;
    if (g_padRescan && !rescanSeen) { rescanSeen = true; if (g_sonyState == 2) g_sonyState = 0; } else if (!g_padRescan) rescanSeen = false;
    if (g_sonyState == 0) { g_sonyState = 1; HANDLE h = CreateThread(nullptr, 0, SonyPadThread, nullptr, 0, nullptr); if (h) CloseHandle(h); else g_sonyState = 2; }
    return g_sonyPid;
}
static void PollPad() {
    if (!g_xtried) {
        g_xtried = true;
        const wchar_t* dlls[] = { L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll" };
        for (const wchar_t* d : dlls) {
            HMODULE m = LoadLibraryW(d);
            if (m && (g_xget = (FnXInputGetState)GetProcAddress(m, "XInputGetState")) != nullptr) {
                g_xgetEx = (FnXInputGetState)GetProcAddress(m, (LPCSTR)(uintptr_t)100);   // not in xinput9_1_0
                Log("Gamepad: %s loaded%s", W2U(d).c_str(), g_xgetEx ? " (Guide button readable)" : "");
                break;
            }
        }
        if (!g_xget) Log("Gamepad: XInput not available");
    }
    ComboCancel();
    if (g_frame & 1) return;
    // the first DirectInput device search takes ~20 ms: done while the game is still on its splash (or a non-HTML
    // page), not in the frame in which the first HTML menu appears - that would be a visible hitch
    static bool prescanned = false;
    if (!prescanned && g_hwnd && !g_active) { prescanned = true; dipad::Poll(g_hwnd); }
    DWORD bits = 0;
    float rsx = 0, rsy = 0;   // right stick, -1..1 (up +)
    // test mode (selftest url / devtools): also without focus - the test machine has no signed-in screen, so the game
    // window is never in the foreground there (virtual pad via ViGEmBus, test\padtool.exe)
    static const bool anyFocus = g_cfg.devtools || g_cfg.url.find(L"selftest") != std::wstring::npos;
    // quick chat: on a multiplayer track the pad is also read while the layer is off - only to see the hold that opens the menu
    const bool qcWatch = !g_active && HtmlOn() && g_pageReady && g_lastPage.rfind("mtrackm", 0) == 0 &&
                         ((g_chatModule && modhost::chatValue("qc") != 0) || (modhost::chatValue("pv") != 0 && modhost::chatValue("pvpad") != 3));
    // after "assign a control": nothing from the pad counts until every button is released - the button that was just assigned
    // (e.g. LB / RB) must not also switch the tab when it is released
    static bool holdAfterBind = false;
    if (NavBlocked()) holdAfterBind = true;
    { const bool wc = AnyVisibleDialog("idd_wait_control"); dimouse::padBindArm(wc); g_xiBindArm = wc; }   // (the game side of the same - dimouse / the game's XInput plugin)
    const bool polling = (g_active || qcWatch) && HtmlOn() && g_hwnd && (anyFocus || GameFront()) && !NavBlocked();
    if (!polling) { dimouse::padMask(0); dimouse::padPass(false); dimouse::padBlockView(false); dimouse::padBlockNav(false); g_xiMask = 0; g_xiForce = 0; g_xiBlock = false; g_xiBlockNav = false; }   // (the player view's button is only held back while it is watched)
    if (polling) {
        bool xinUsed = false;
        for (DWORD i = 0; g_xget && i < 4; i++) {
            // empty slots are expensive to query: only every 120 frames
            if (!(g_padSeen & (1u << i)) && (g_frame % 120) != 2 * i) continue;
            XPadState s = {};
            if ((g_xgetEx ? g_xgetEx : g_xget)(i, &s) != ERROR_SUCCESS) { g_padSeen &= ~(1u << i); continue; }   // (Ex: also the guide button 0x400)
            if (s.buttons) xinUsed = true;
            if (!(g_padSeen & (1u << i))) { g_padSeen |= 1u << i; Log("Gamepad %lu connected", (unsigned long)i); }
            bits |= s.buttons;
            // (left stick: no menu navigation -; the d-pad navigates)
            if (s.lt > 128) bits |= 0x100000;   if (s.rt > 128) bits |= 0x200000;
            // right stick (nav.js: scrolls lists / the plugin rows): up 0x400000, down 0x800000, left/right 0x1000000/0x2000000
            if (s.ry > 16000) bits |= 0x400000; if (s.ry < -16000) bits |= 0x800000;
            if (s.rx < -16000) bits |= 0x1000000; if (s.rx > 16000) bits |= 0x2000000;
            if (std::fabs(s.rx / 32767.f) > std::fabs(rsx)) rsx = s.rx / 32767.f;
            if (std::fabs(s.ry / 32767.f) > std::fabs(rsy)) rsy = s.ry / 32767.f;
        }
        const DWORD dib = dipad::Poll(g_hwnd);   // PlayStation / generic pads, same bits
        bits |= dib;
        // the kind of pad for the button icons ("Auto"): only what is CERTAIN gets its own icons - the pad that was
        // pressed is a Sony device itself (DirectInput, VID 054C) = PlayStation ("ps4" for a DualShock 4: other Options / Share);
        // everything else = Xbox: XInput pads (also a DualSense behind Steam Input / DS4Windows - not certain which pad it is), generic pads
        const char* kind = dib ? (dipad::g_lastVid == 0x054C ? (dipad::IsPs4(dipad::g_lastPid) ? "ps4" : "ps") : "xbox") : nullptr;
        if (!kind && xinUsed) { const unsigned sp = SonyPadPid(); kind = sp ? (dipad::IsPs4(sp) ? "ps4" : "ps") : "xbox"; }   // (XInput: a Sony pad connected = PlayStation)
        static std::string lastKind;
        if (kind && lastKind != kind) { lastKind = kind; wchar_t kb[64]; swprintf(kb, 64, L"{\"type\":\"padkind\",\"kind\":\"%hs\"}", kind); PostJs(kb); Log("Gamepad kind: %s", kind); }
        if (std::fabs(dipad::g_rx) > std::fabs(rsx)) rsx = dipad::g_rx;
        if (std::fabs(dipad::g_ry) > std::fabs(rsy)) rsy = dipad::g_ry;
        // optional camera module, bike selection: the right stick (and R3) move the camera - the page does not get them
        // (main menu with the plugin window open: the stick scrolls that window, not the camera a plugin put on something - API 5)
        if (!(g_floatOpen && g_lastPage == "home/main_menu") && modhost::padStick(rsx, rsy, (bits & 0x80) != 0, (bits & 0x40) != 0)) bits &= ~(DWORD)(0x40 | 0x80 | 0x400000 | 0x800000 | 0x1000000 | 0x2000000);
    }
    if (holdAfterBind && !NavBlocked()) { if (bits) bits = 0; else holdAfterBind = false; }   // (only once the dialog is gone: while it is open nothing is polled - bits are 0 - and the hold ended at once)
    QuickChatTrigger(bits);
    PlayerViewPad(bits);
    if (!g_active) return;   // (only watched for the quick chat)
    static DWORD lastBeat = 0;
    if (bits != g_padBits) {
        // optional modules: a new press counts as input; if it ended the showcase it does nothing else
        if ((bits & ~g_padBits) && modhost::input(true)) { g_padBits = bits; return; }
        if (anyFocus) Log("pad: %#lx -> page%s", (unsigned long)bits, g_active ? "" : " (layer not active)");   // tests only
        g_padBits = bits; PostPad(bits); lastBeat = GetTickCount();
    } else if (bits && GetTickCount() - lastBeat >= 80) {
        // still held: a heartbeat every ~80 ms - the page repeats a held direction only while these arrive. When the game
        // stalls (e.g. loading another bike model after a step) they stop, so the page cannot take the stall for a long
        // press and fire a burst of steps (one press left = 9 steps; A then still stepped)
        lastBeat = GetTickCount(); PostPad(bits, true);
    }
}

// ---------------------------------------------------------------------------
// Mode switching and per-frame logic
// ---------------------------------------------------------------------------
static void SetMode(bool html) {
    if (g_htmlMode == html) return;
    g_htmlMode = html;
    modhost::nativeUi(!(html && !UiHidden()));   // (the menu effects of the graphics module would cover the game's own menu)
    Log("Mode: %s", html ? "HTML" : "classic");
}
// Floating plugin settings window: the page shows it ({"type":"float","open":...}); Evaluate() shows the layer.
// In the menus (not riding) it is a side menu docked at the right edge ("side":true) - the menu stays usable.
static bool FloatSide() { return !RidePage(g_lastPage) && !(UiHidden() && ReplayPage(g_lastPage)); }   // (see FloatMsg)
static std::wstring FloatMsg(bool open) {
    if (!open) return L"{\"type\":\"float\",\"open\":false}";
    std::wstring m = L"{\"type\":\"float\",\"open\":true";
    if (modhost::wantsFloat()) m += L",\"plugin\":\"mxb-ui\"";   // in a 3D menu (scene module on): MXB-UI's own pages first
    if (FloatSide()) m += L",\"side\":true";   // (docked at the edge in the menus and the replay; a free window over the picture on the track and in the replay with the interface hidden - no page behind it then)
    return m + L"}";
}
static void ReportFloat() { if (HostHasApi4()) g_hostp->WindowState(g_floatOpen ? 1 : 0, g_floatOpen && FloatSide() ? 1 : 0); }   // (plugin API 4: the "window" event, GetWindowState)
static void SetFloat(bool open, const char* why) {
    if (open == g_floatOpen) return;
    g_floatOpen = open;
    ReportFloat();
    if (open) ResumeWebView();
    // in a 3D menu (scene module on) the window starts with MXB-UI's own pages (camera / sun)
    PostJs(FloatMsg(open).c_str());
    Log("Floating plugin window %s (%s)", open ? "open" : "closed", why);
}

// One-time self-test of the engine API (read-only commands only): 0x108 "item by name" must return the same handle
// as our own calculation; also: does the game's API pointer (.data) point to the function we found?
static bool g_apiChecked = false;
static void ApiSelfTest() {
    if (g_apiChecked || !items::HaveApi()) return;
    int n = StackCount();
    for (int i = 0; i < n; i++) {
        StackEntry e = StackAt(i);
        uintptr_t d = e.visible ? DlgPtr(e.handle) : 0;
        if (!d) continue;
        for (int k = 0; k < 100; k++) {
            uintptr_t it = rd<uintptr_t>(d + 0x40 + 8 * k);
            if (!it) continue;
            g_apiChecked = true;
            unsigned out = 0;
            int r = ((items::FnApi)(g_base + G.fnApi))(items::C(0x108), e.handle, (const char*)(it + 4), &out);
            uintptr_t want = g_base + G.fnApi, ptrAt = 0;
            for (uintptr_t p = g_base + 0x37C000; p < g_base + G.imageSize - 8 && !ptrAt; p += 8) if (rd<uintptr_t>(p) == want) ptrAt = p;
            Log("API self-test: 0x108(%08x,\"%s\") -> r=%d handle=%08x, expected %08x; game API pointer at %p (RVA %#llx)",
                e.handle, (const char*)(it + 4), r, out, e.handle | (k + 1), (void*)ptrAt, ptrAt ? (unsigned long long)(ptrAt - g_base) : 0ULL);
            return;
        }
    }
}

// Steam overlay (Shift+Tab): Steam draws it into the game's own frame, so our layer (DirectComposition, above the
// frame) would cover it. steam_api tells us when it opens and closes (GameOverlayActivated_t, id 331); meanwhile the
// layer is hidden. Steam's corner notifications send no such event - they stay under a shown HTML page.
// The callback object mimics the SDK's CCallbackBase: vtable with Run(param), Run(param, ioFailure, call) and the size.
// Both Run slots read only the param (MSVC orders the overloads differently), so their order does not matter.
static volatile LONG g_steamOverlay = 0;
struct SteamCb { void** vt; unsigned char flags; int id; };
static int g_steamCbSize = 1;
static void SteamCbRun(SteamCb*, void* p) {
    LONG on = p && *(unsigned char*)p ? 1 : 0;
    if (InterlockedExchange(&g_steamOverlay, on) != on) Log("Steam overlay %s", on ? "open -> HTML layer hidden" : "closed");
}
static void SteamCbRun3(SteamCb* s, void* p, bool, unsigned long long) { SteamCbRun(s, p); }
static int SteamCbSize(SteamCb*) { return g_steamCbSize; }
static void* g_steamVt[3] = { (void*)&SteamCbRun3, (void*)&SteamCbRun, (void*)&SteamCbSize };
static SteamCb g_steamCb = { g_steamVt, 0, 331 };
static bool g_steamCbOn = false;
static void SteamOverlayWatch(bool on) {
    HMODULE sa = GetModuleHandleW(L"steam_api64.dll");
    if (!sa) return;   // standalone version: no Steam
    typedef void (*RegFn)(void*, int); typedef void (*UnregFn)(void*);
    if (on && !g_steamCbOn) {
        auto reg = (RegFn)GetProcAddress(sa, "SteamAPI_RegisterCallback");
        if (!reg) return;
        if (GetProcAddress(sa, "SteamAPI_ManualDispatch_Init")) g_steamCbSize = 12;   // newer SDKs: bUserInitiated, appID, PID
        reg(&g_steamCb, 331); g_steamCbOn = true;
        Log("Steam overlay watch on");
    } else if (!on && g_steamCbOn) {
        auto unreg = (UnregFn)GetProcAddress(sa, "SteamAPI_UnregisterCallback");
        if (unreg) unreg(&g_steamCb);
        g_steamCbOn = false; g_steamOverlay = 0;
    }
}

// Second way, independent of the callback (tested 2026-12-04: with Shift+Tab the callback did not arrive): Steam's
// overlay renderer, injected into the game, says itself whether the overlay takes mouse/keyboard (= it is open).
typedef bool (*FnOverlayBool)();
static FnOverlayBool g_ovMouse = nullptr, g_ovKeys = nullptr;
static bool SteamOverlayOpen() {
    static ULONGLONG nextLook = 0;
    if (!g_ovMouse && GetTickCount64() >= nextLook) {   // the renderer may be injected late; look again every 5 s
        nextLook = GetTickCount64() + 5000;
        HMODULE m = GetModuleHandleW(L"gameoverlayrenderer64.dll");
        if (m) {
            g_ovMouse = (FnOverlayBool)GetProcAddress(m, "SteamOverlayIsUsingMouse");
            g_ovKeys = (FnOverlayBool)GetProcAddress(m, "SteamOverlayIsUsingKeyboard");
            if (g_ovMouse) Log("Steam overlay renderer found - its state is watched");
        }
    }
    if (!g_ovMouse) return false;
    return g_ovMouse() || (g_ovKeys && g_ovKeys());
}

// the interface switch changed (the player's key, or a plugin through the API): what MXB-UI had open over the game closes
static void UiHiddenFrame() {
    static bool was = false;
    const bool h = UiHidden();
    if (h == was) return;
    was = h;
    modhost::nativeUi(!HtmlOn());
    if (h) {
        if (g_pvOpen) PlayerView(false);
        g_qcOpen = false; g_qcPill = false; g_tkCapture = g_ukCapture = false;
    }
    PostJs(h ? L"{\"type\":\"uihidden\",\"on\":true}" : L"{\"type\":\"uihidden\",\"on\":false}");
    Log("Interface %s", h ? "hidden (MXB-UI draws nothing, every key stays with the game)" : "shown");
}
static void Evaluate() {
    UiHiddenFrame();
    std::string page = PagePath();
    if (page != g_lastPage) {
        Log("Page: %s", page.c_str()); g_lastPage = page; g_lastState.clear(); g_stateBurst = 10;
        if (g_floatOpen && !RidePage(page)) SetFloat(false, "left the track");   // the floating window belongs to the track
    }
    ApiSelfTest();
    g_wantSoon = (HtmlOn() && !g_wvFailed && PageSupported(page) && DialogsSupported() && LayoutPlausible()
             && (!RidePage(page) || RideNeedsHtml())) || (report::g_open && HtmlOn() && !g_wvFailed);   // (the report window: on every page)
    bool want = g_wantSoon && g_pageReady;
    if (!want) g_pendSince = 0;
    else if (!g_active) {
        // the page draws the new state off screen first; the game keeps drawing its menu (or nothing while held)
        const ULONGLONG now = GetTickCount64();
        if (!g_pendSince) { g_pendSince = now; ResumeWebView(); g_lastState.clear(); g_stateBurst = 10; g_pendSeq = g_seq + 1; }
        const bool painted = g_seq >= g_pendSeq && g_paintedSeq >= g_pendSeq;
        const ULONGLONG limit = now < g_holdUntil ? 3000 : 1500;   // the classic menu is held back meanwhile (HoldNativeMenu / track: hidden in the draw)   // the classic menu is held back meanwhile (HoldNativeMenu)
        if (!painted && now - g_pendSince < limit) want = false;
        else Log("HTML layer ready after %llu ms%s", now - g_pendSince, painted ? "" : " (page did not confirm drawing - shown anyway)");
        if (want) { g_pendSince = 0; g_holdUntil = 0; }
    }
    if (want != g_active) {
        g_active = want;
        if (want) { ResumeWebView(); g_stateBurst = 10; }
        // The keyboard goes back to the game whenever the layer stops: an input field that disappears (the chat box after Enter) never sends
        // its blur, so "kbd 0" did not come and the hidden WebView kept the keyboard - on a track: T, type, Enter, then no input worked any
        // more.
        if (!want) { g_pageKbd = false; if (g_hwnd) SetFocus(g_hwnd); }
        if (!want && g_comp) {   // send mouse "leave" so no hover state gets stuck
            POINT p = {0, 0};
            g_comp->SendMouseInput(COREWEBVIEW2_MOUSE_EVENT_KIND_LEAVE, COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS_NONE, 0, p);
            if (GetCapture() == g_hwnd) ReleaseCapture();
            g_nativeCapture = false;
            g_htmlHover = true;
        }
        Log("HTML layer %s", want ? "ON" : "off");
    }
    const bool overlay = g_floatOpen && !g_active && g_htmlMode && g_pageReady && !g_wvFailed;   // (also with the interface hidden: F8 is the player's own window)
    if (overlay != g_overlay) {
        g_overlay = overlay;
        if (overlay) ResumeWebView();
        else if (g_comp) { POINT p = {0, 0}; g_comp->SendMouseInput(COREWEBVIEW2_MOUSE_EVENT_KIND_LEAVE, COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS_NONE, 0, p); g_htmlHover = true; g_nativeCapture = false; }
        Log("Floating window %s", overlay ? "over the game's own UI" : "overlay off");
    }
    static bool ovWas = false;
    const bool ovNow = SteamOverlayOpen();   // renderer state (see above); g_steamOverlay comes from the callback
    if (ovNow != ovWas) { ovWas = ovNow; Log("Steam overlay %s (renderer)", ovNow ? "open -> HTML layer hidden" : "closed"); }
    // plugin cards (src/pluginhud.h) while riding: the layer is shown without taking input; the page then shows only the cards
    const bool hudShow = pluginhud::Visible() && !g_wvFailed && g_pageReady;
    const bool hudOnly = hudShow && !g_active && !g_overlay;
    g_hudOnly = hudOnly; if (!hudOnly && !g_overlay) g_overOverlay = false;
    static bool hudOnlyWas = false;
    if (hudOnly != hudOnlyWas) { hudOnlyWas = hudOnly; PostJs(hudOnly ? L"{\"type\":\"hudonly\",\"on\":true}" : L"{\"type\":\"hudonly\",\"on\":false}"); }
    const bool show = (g_active || g_overlay || hudShow) && !g_steamOverlay && !ovNow;
    // the WebView also renders while the page prepares the switch, and during the game start (splash) once the page is
    // loaded - a WebView that has not rendered for a while needs ~100 ms for its first picture
    // (only on the splash or a page that becomes HTML - a classic page such as the standalone login keeps its input)
    const bool warm = g_pageReady && !g_active && GetTickCount64() < g_holdUntil && (g_wantSoon || page == "splash");
    const bool render = show || ((g_pendSince || warm) && !g_steamOverlay && !ovNow);
    static bool rendering = false;
    if (show != g_shown || render != rendering) { g_shown = show; rendering = render; if (render) ResumeWebView(); SetLayer(render, show); }
    if (render) g_inactiveSince = 0;
    else if (!g_inactiveSince) g_inactiveSince = GetTickCount64();
    else if (!g_wvSuspended && GetTickCount64() - g_inactiveSince > 3000 && !modhost::audible()) SuspendWebView();   // (music plays in the page: it stays awake)
}

static BOOL CALLBACK EnumWndCb(HWND h, LPARAM p) {
    if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER)) return TRUE;
    RECT r; GetClientRect(h, &r);
    auto best = (std::pair<HWND, long>*)p;
    long area = (long)(r.right - r.left) * (r.bottom - r.top);
    if (area > best->second) { best->first = h; best->second = area; }
    return TRUE;
}
static HWND FindGameWindow() {
    std::pair<HWND, long> best(nullptr, 0);
    EnumThreadWindows(GetCurrentThreadId(), EnumWndCb, (LPARAM)&best);
    return best.second >= 64 * 64 ? best.first : nullptr;
}

static void TeardownWebView() {
    g_gen++; cacheDeadline = 0; ++cacheRequest;
    g_fakeReadyAt = 0; g_readyDeadline = 0;
    // The next core has its own cursor counter. Return this one's increments now.
    g_hwShow = false;
    HwCursorApply();
    if (g_hwCur) { DestroyCursor(g_hwCur); g_hwCur = nullptr; }
    g_ptrWay = -1;
    g_active = false; g_overlay = false; g_shown = false; g_wvSuspended = false;
    g_floatOpen = false; g_nativeCapture = false; g_htmlHover = true; g_reattach = 0; g_pendSince = 0; g_onScreen = true;
    ReportFloat();
    Unsubclass();
    if (g_ctrl) g_ctrl->Close();
    if (g_wv) { g_wv->Release(); g_wv = nullptr; }
    if (g_ctrl) { g_ctrl->Release(); g_ctrl = nullptr; }
    if (g_comp) { g_comp->Release(); g_comp = nullptr; }
    if (g_dcVisual) { g_dcVisual->Release(); g_dcVisual = nullptr; }
    if (g_dcTarget) { g_dcTarget->Release(); g_dcTarget = nullptr; }
    if (g_dcDev) { g_dcDev->Release(); g_dcDev = nullptr; }
    inframe::Shutdown();
    modsweb::Stop();   // (the browser lives in this environment)
    if (g_env) { g_env->Release(); g_env = nullptr; }
    g_hwnd = nullptr;
    g_wvStarted = g_pageReady = g_wvFailed = false;
    g_lastState.clear();
    g_cmds.clear();
    memset(&g_lastRect, 0, sizeof g_lastRect);
}

static void PerFrame() {
    g_frame++;
    {   // hardware pointer: follow the layer's state (menus / track / Steam overlay); the game must not take it away
        { static POINT last = { -1, -1 }; POINT pt; if (GetCursorPos(&pt) && (pt.x != last.x || pt.y != last.y)) { if (last.x != -1) g_mouseMovedAt = GetTickCount64(); last = pt; } }   // (a real move: the position changed)
        if (g_hwCur) PointerWay(false);
        // (in the frame: once the mouse was moved, and while the game is in front or nothing lies over it at the mouse)
        const bool inFrame = g_ptrWay == 2 && PointerWanted() && g_mouseMovedAt;
        POINT at; inframe::SetPointer(g_hwnd, inFrame && (GameFront() || (GetCursorPos(&at) && WindowFromPoint(at) == g_hwnd)));
        static bool lastHw = false; const bool hw = HwCursorWanted();
        if (hw != lastHw) {
            lastHw = hw; HwCursorApply();
            static int logged = 0;
            if (logged < 40) {   // state for the log: is ours the pointer of the game's thread, and is the display count >= 0
                logged++; const int cnt = ShowCursor(TRUE) - 1; ShowCursor(FALSE);
                CURSORINFO ci = { sizeof ci }; GetCursorInfo(&ci);
                Log("hardware pointer %s (current: %s, display count %d, Windows flags %lu)", hw ? "on" : "off",
                    GetCursor() == g_hwCur ? "ours" : GetCursor() ? "other" : "none", cnt, ci.flags);
            }
        }
        else if (hw && GetCursor() != g_hwCur) SetCursor(g_hwCur);
        else if (!hw && RidePage(g_lastPage) && GetCursor() && GameFront()) {   // (riding: no Windows pointer - see WM_SETCURSOR)
            SetCursor(nullptr);
            static int logged = 0; if (logged < 3) { logged++; Log("hardware pointer: Windows pointer hidden while riding"); }
        }
        if (hw && (g_frame % 30) == 0) {   // the game may hide the Windows pointer again (ShowCursor): raise the count again
            CURSORINFO ci = { sizeof ci }; GetCursorInfo(&ci);
            static int logged = 0;
            if (ci.flags == 0 && g_hwShowAdds < 64) {   // (not CURSOR_SUPPRESSED = 2: Windows draws no pointer at all, e.g. no mouse connected)
                const int c = ShowCursor(TRUE); g_hwShowAdds++;
                if (logged < 5) { logged++; Log("hardware pointer: hidden (flags %lu, handle %s) - ShowCursor -> %d", ci.flags, ci.hCursor == g_hwCur ? "ours" : ci.hCursor ? "other" : "none", c); }
            }
        }
    }
    g_chatModule = modhost::chatOn();
    if (g_lastPage.rfind("home/", 0) == 0) { g_chatOff = false; g_chatNoted = false; }   // (back in the main menu: the next server decides again)
    {   // chat off on this server: the game does not see its chat key at all (it reads it with DirectInput - "Say:" still opened and a
        // message could be typed and sent, reported 2026-12-13); a chat line that opened anyway is closed at once
        static int masked = 0;
        const int want = g_chatOff && RidePage(g_lastPage) ? (modhost::chatKeyDik() > 0 ? modhost::chatKeyDik() : 20) : 0;
        if (want != masked) { masked = want; dimouse::keyMask(want); }
        if (g_chatOff && RidePage(g_lastPage) && RideChatEditing() && !g_chatEscClose) { g_chatEscClose = true; Log("chat: line opened although the chat is off - closed"); }
    }
    {   // the interface switch's chord (Ctrl+Shift+I): the game binds I to the instant replay and reads it (DirectInput) whatever modifiers are held -
        // while the chord's modifiers are held, its key does not reach the game (the press is ours). A chord without modifiers (a plain F-key) is not held back.
        static int masked = 0;
        int want = 0;
        if (g_cfg.uiCtrl || g_cfg.uiShift || g_cfg.uiAlt) {
            const bool mods = g_cfg.uiCtrl == ((GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0) && g_cfg.uiShift == ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0)
                              && g_cfg.uiAlt == ((GetAsyncKeyState(VK_MENU) & 0x8000) != 0);
            if (mods) want = (int)MapVirtualKeyW((UINT)g_cfg.uiVk, MAPVK_VK_TO_VSC);
        }
        if (want != masked) { masked = want; dimouse::keyMask2(want); }
    }
    PlayerViewEsc();
    PlayerViewPause();
    report::Frame();
    ReportShotStep(); ReportOpenStep(); ReportMailboxStep();
    TrackTalkNotes();
    online::Frame();
    serverlist::Frame();
    // (the interface switch: the status cards of other plugins are plugin HUD and stay - only MXB-UI's own pages go)
    pluginhud::Frame(g_cfg.pluginHuds && g_pageReady && g_htmlMode && !g_wvFailed && RidePage(g_lastPage), g_pageReady && !g_wvFailed && RidePage(g_lastPage), g_pageReady, g_pvOpen || g_floatOpen);
    g_keysBusy = RidePage(g_lastPage) && !UiHidden() && (RideChatEditing() || g_pvOpen || g_floatOpen || g_qcOpen || report::g_open);   // (MXBUI_KeysBusy: other plugins ignore their keys meanwhile)
    {   // plugin API 4: what MXB-UI takes for its own interface (GetInputCapture); and whether a plugin's OpenWindow can work (the loader keeps both)
        const bool trackOrReplay = RidePage(g_lastPage) || ReplayPage(g_lastPage);
        const bool win = g_floatOpen && g_pageReady;   // (also with the interface hidden: the window is the player's own)
        const bool shown = trackOrReplay && !UiHidden();
        int cap = 0;
        if (trackOrReplay && (win || (shown && (RideChatEditing() || g_pvOpen || g_qcOpen || report::g_open)))) cap |= MXBUI_CAPTURE_KEYS;
        if (trackOrReplay && (win || (shown && (g_pvOpen || g_qcOpen || report::g_open)))) cap |= MXBUI_CAPTURE_PAD;
        if (g_pageReady && g_htmlMode && !g_wvFailed) cap |= MXBUI_HOSTCAP_CAN_OPEN;
        if (HostHasApi4()) g_hostp->InputCapture(cap);
    }
    {   // plugin API 5: a plugin asks for the depth of field on a point of the 3D menu scene (SetSceneFocus)
        float pt[5] = { 0, 0, 0, 0, 0 };
        const bool on = g_hostp && g_hostp->size >= MXBUI_HOST_SIZE_V8 && g_hostp->SceneFocus && g_hostp->SceneFocus(pt) != 0;
        static bool was = false;
        if (on || was) modhost::pluginFocus(on, pt[0], pt[1], pt[2], pt[3] > 0 ? pt[3] : 0.3f, pt[4] > 0 ? pt[4] : 0.3f);
        was = on;
    }
    mxbmods::Frame(g_pageReady);   // (MXB-Mods widget: answers + the module switch to the page)
    if (modsweb::Frame(g_active && g_lastPage.rfind("home/", 0) == 0)) { g_htmlHover = true; modhost::input(true); }   // (browser open: the game's menu takes no input, no idle showcase - it hid the toolbar)
    if (TestMode() && (g_frame % 30) == 11 && g_lastPage.rfind("home/", 0) == 0) {   // test only: modsweb.req = an address for the MXB-Mods browser (the test tools' clicks reach only the game window)
        const std::wstring req = g_dataDir + L"modsweb.req"; HANDLE f = CreateFileW(req.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (f != INVALID_HANDLE_VALUE) { char b[1024] = {}; DWORD got = 0; ReadFile(f, b, sizeof b - 1, &got, nullptr); CloseHandle(f); DeleteFileW(req.c_str());
            std::string u(b, got); while (!u.empty() && (u.back() == '\n' || u.back() == '\r' || u.back() == ' ')) u.pop_back(); Log("mxb-mods browser: test request"); modsweb::Open(U2W(u)); }
    }   // (browser open: the game's menu takes no input)
    {   // the game gets no keys while the report window is open (typing must not ride the bike), and none until the key that closed it
        // (Esc) is released - else the game saw Esc a moment later and opened its pause menu
        static bool hold = false;
        const bool welcome = g_welcomeOpen && g_lastPage == "home/main_menu";   // (welcome dialog of a new installation, web/welcome.js)
        if (report::g_open || welcome) hold = true; else if (hold && !(GetAsyncKeyState(VK_ESCAPE) & 0x8000) && !(GetAsyncKeyState(VK_RETURN) & 0x8000)) hold = false;
        dimouse::keyBlock(report::g_open || welcome || hold);
    }
    if (g_base && G.imageSize) { betterchat::g_want = g_pvOpen || g_pvPause; betterchat::Frame(g_chatModule, modhost::chatConfigVersion(), g_lastPage, g_pageReady); }
    if ((g_pvOpen || g_pvPause) && g_pageReady) racedata::Send(true, false);
    ChatPrefixTick();
    if (g_hwnd && !IsWindow(g_hwnd)) {
        Log("Game window was recreated -> rebuilding HTML layer");
        TeardownWebView();
    }
    if (g_cfg.devtools && (g_frame % 30 == 0) && DeleteFileW((g_dataDir + L"rebuild.req").c_str())) {
        Log("rebuild.req -> WebView recovery"); g_rebuild = true;
    }
    if (cacheDeadline && GetTickCount64() >= cacheDeadline) {
        Log("Cache clear timeout, continuing navigation");
        NavigateCurrentPage();
    }
    if (g_pageReady) g_readyDeadline = 0;
    if (!g_pageReady && !g_wvFailed && !g_rebuild && g_readyDeadline && GetTickCount64() >= g_readyDeadline) {
        const auto now = GetTickCount64();
        InterlockedIncrement(&crash::webFaults);
        if (now - g_lastFailure > 60000) g_crashes = 0;
        g_lastFailure = now;
        g_rebuild = ++g_crashes <= 3;
        g_wvFailed = !g_rebuild;
        Log("WebView2 ready timeout, attempt %d", g_crashes);
    }
    if (g_rebuild) { InterlockedIncrement(&crash::recoveries); g_rebuild = false; TeardownWebView(); g_holdUntil = GetTickCount64() + 8000; }   // browser process ended
    if (!g_hwnd) {
        HWND h = FindGameWindow();
        if (h) { g_hwnd = h; if (!Subclass()) { g_hwnd = nullptr; return; } }
        else return;
    }
    if (!g_wvStarted && (crash::priorStartupFaults < 3 || g_htmlMode)) StartWebView();
    MARK("webview start");
    if (g_fakeReadyAt && GetTickCount64() >= g_fakeReadyAt) {   // test: the delayed "ready" (slowstart.req)
        g_fakeReadyAt = 0;

        g_pageReady = true; g_lastState.clear(); g_strKey = 1; Log("HTML page ready (delayed)"); PostThemes(); ExtPageReady(); pluginhud::PageReady(); UpdatePageReady();
    }
    ExtFlush(); MARK("plugins");   // other plugins' settings -> page
    UpdateFrame(); MARK("update");   // self-update: state to the page, reload once installed
    if (g_reattach > 0 && --g_reattach == 0) ReattachLayer();
    if (g_refocus > 0 && --g_refocus == 0 && g_hwnd && GameFront()) {
        if (RidePage(g_lastPage) && !g_pvOpen && !g_floatOpen && !report::g_open) g_pageKbd = false;
        if (!g_pageKbd && GetFocus() != g_hwnd) { SetFocus(g_hwnd); Log("keyboard back to the game window (after activation)"); }
    }
    if (inframe::Failed() && g_comp && !g_dcDev) { InterlockedIncrement(&crash::glFallbacks); const bool ok = AttachDComp(); inframe::Shutdown(); if (!ok) g_wvFailed = true; }
    BadgeFrame(); MARK("badge");    // version badge (Ctrl+V)
    ThemeWatchFrame();   // changed files of the active theme: the page loads them again (no game restart)
    static ULONGLONG nextReq = 0;
    if (g_hostp && GetTickCount64() >= nextReq) {
        nextReq = GetTickCount64() + 1000;   // reload.req: load the core again (development: after Deploy, without a game restart)
        std::wstring req = g_dataDir + L"reload.req";
        if (GetFileAttributesW(req.c_str()) != INVALID_FILE_ATTRIBUTES) { DeleteFileW(req.c_str()); Log("reload.req -> reloading the core"); g_hostp->RequestReload(nullptr); }
    }

    if (g_tkCapture || g_ukCapture) {   // Settings > Interface: "Switch interface key" / "Hide interface" waits - the first key pressed goes to the page (Esc = cancel)
        static bool was[256];
        std::string hit; bool esc = false;
        for (int k = 8; k < 256 && hit.empty() && !esc; k++) {
            const bool d = (GetAsyncKeyState(k) & 0x8000) != 0, isNew = d && !was[k]; was[k] = d;
            if (!isNew) continue;
            if (k == VK_ESCAPE) { esc = true; break; }
            char nm[24] = {0};
            if (k >= VK_F1 && k <= VK_F24) snprintf(nm, sizeof nm, "F%d", k - VK_F1 + 1);
            else if ((k >= '0' && k <= '9') || (k >= 'A' && k <= 'Z')) snprintf(nm, sizeof nm, "%c", k);
            else continue;
            hit = std::string((GetAsyncKeyState(VK_CONTROL) & 0x8000) ? "Ctrl+" : "") + ((GetAsyncKeyState(VK_MENU) & 0x8000) ? "Alt+" : "") + ((GetAsyncKeyState(VK_SHIFT) & 0x8000) ? "Shift+" : "") + nm;
        }
        const wchar_t* ty = g_ukCapture ? L"uikey" : L"togglekey";
        if (esc) { g_tkCapture = g_ukCapture = false; PostJs((std::wstring(L"{\"type\":\"") + ty + L"\",\"cancel\":true}").c_str()); }
        else if (!hit.empty()) {
            g_tkCapture = g_ukCapture = false;
            std::wstring m = std::wstring(L"{\"type\":\"") + ty + L"\",\"captured\":"; JsonStr(m, hit.c_str(), 32); m += L"}"; PostJs(m.c_str());
        }
        g_keyWasDown = true; g_uiKeyWasDown = true;   // (the press that picked the key must not switch the interface when the capture ends)
    }
    // Toggle key (only when the game is in the foreground)
    bool down = (GetAsyncKeyState(g_cfg.toggleVk) & 0x8000) != 0;
    if (g_cfg.toggleCtrl) down = down && (GetAsyncKeyState(VK_CONTROL) & 0x8000);
    if (down && !g_keyWasDown && GameFront()) SetMode(!g_htmlMode);
    g_keyWasDown = down;
    {   // the interface switch (Ctrl+Shift+I): hides / shows everything MXB-UI draws - the state lives in the loader (plugins ask for it, too)
        const bool d = (GetAsyncKeyState(g_cfg.uiVk) & 0x8000) != 0
            && g_cfg.uiCtrl == ((GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0) && g_cfg.uiShift == ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0)
            && g_cfg.uiAlt == ((GetAsyncKeyState(VK_MENU) & 0x8000) != 0);
        if (d && !g_uiKeyWasDown && GameFront()) UiSetHidden(!UiHidden(), "key");
        g_uiKeyWasDown = d;
    }
    {   // floating plugin settings window
        static bool fWas = false;
        const bool f = g_cfg.floatVk && (GetAsyncKeyState(g_cfg.floatVk) & 0x8000) != 0;
        // on the track (riding, pause menu) and in the replay (offline and on a server): in the menus the settings are under Settings > Plugins
        if (f && !fWas && GameFront() && g_pageReady && (RidePage(g_lastPage) || ReplayPage(g_lastPage) || g_floatOpen || modhost::wantsFloat())) SetFloat(!g_floatOpen, "key");
        fWas = f;
    }

    // Test: "mode.req" in the data folder (content "html" or "native") switches like the toggle key -
    // for pixel comparisons of HTML vs. original in the same game state. Test/developer mode only.
    static const bool testMode = g_cfg.devtools || g_cfg.url.find(L"selftest") != std::wstring::npos;
    if (testMode && (g_frame % 30) == 7) {
        std::wstring req = g_dataDir + L"mode.req";
        FILE* f = _wfopen(req.c_str(), L"rb");
        if (f) {
            char m[16] = {}; fread(m, 1, sizeof m - 1, f); fclose(f); DeleteFileW(req.c_str());
            bool html = strncmp(m, "html", 4) == 0;
            if (html != g_htmlMode) SetMode(html);
            Log("mode.req -> %s", html ? "html" : "native");
        }
        if (DeleteFileW((g_dataDir + L"restart.req").c_str())) { Log("restart.req -> restarting the game"); RestartGame(); }   // test: "Restart now"
        if (DeleteFileW((g_dataDir + L"pagereload.req").c_str()) && g_wv) {   // test: like "Reload interface" / a theme switch
            Log("pagereload.req -> reloading the page"); g_pageReady = false; g_holdUntil = GetTickCount64() + 5000; g_readyDeadline = GetTickCount64() + 20000; if (FAILED(g_wv->Reload())) g_readyDeadline = GetTickCount64();
        }
        std::wstring freq = g_dataDir + L"float.req";   // test: open/close the floating window like its key ("1"/"0")
        FILE* ff = _wfopen(freq.c_str(), L"rb");
        if (ff) { char m[4] = {}; fread(m, 1, 1, ff); fclose(ff); DeleteFileW(freq.c_str()); SetFloat(m[0] == '1', "float.req"); }
        std::wstring ureq = g_dataDir + L"ui.req";   // test: the interface switch like its key ("1" hide, "0" show, "t" toggle)
        FILE* uf = _wfopen(ureq.c_str(), L"rb");
        if (uf) { char m[4] = {}; fread(m, 1, 1, uf); fclose(uf); DeleteFileW(ureq.c_str()); UiSetHidden(m[0] == 't' ? !UiHidden() : m[0] == '1', "test"); }
        std::wstring dreq = g_dataDir + L"drag.req";   // test: "dx dy wheel" as if the mouse dragged / its wheel turned around a focused part (a server without a real mouse)
        FILE* df = _wfopen(dreq.c_str(), L"rb");
        if (df) { long dx = 0, dy = 0, wh = 0; const int n = fscanf(df, "%ld %ld %ld", &dx, &dy, &wh); fclose(df); DeleteFileW(dreq.c_str()); if (n == 3) dimouse::inject(dx, dy, wh); Log("drag.req -> %ld %ld, wheel %ld", dx, dy, wh); }
        std::wstring preq = g_dataDir + L"post.req";   // test: the file's text (one JSON message, UTF-8) goes to the page as it is - e.g. a made-up update offer
        FILE* pf = _wfopen(preq.c_str(), L"rb");
        if (pf) { std::string t(16384, ' '); t.resize(fread(&t[0], 1, t.size(), pf)); fclose(pf); DeleteFileW(preq.c_str()); const std::wstring w = U2W(t); if (g_pageReady && !w.empty()) PostJs(w.c_str()); Log("post.req -> page (%d chars)", (int)w.size()); }
    }

    // Test: "size.req" (content "1920x1080") resizes the game window's client area, also beyond the screen size -
    // for screenshots in a fixed resolution on a server without (or with a small) display
    if (testMode && (g_frame % 30) == 13) {
        std::wstring req = g_dataDir + L"size.req";
        FILE* f = _wfopen(req.c_str(), L"rb");
        if (f) {
            char m[32] = {}; fread(m, 1, sizeof m - 1, f); fclose(f); DeleteFileW(req.c_str());
            int cw = 0, ch = 0;
            if (sscanf(m, "%dx%d", &cw, &ch) == 2 && cw > 100 && ch > 100 && g_hwnd) {
                g_bigW = cw; g_bigH = ch;
                RECT rc = { 0, 0, cw, ch };
                AdjustWindowRectEx(&rc, (DWORD)GetWindowLongPtrW(g_hwnd, GWL_STYLE), FALSE, (DWORD)GetWindowLongPtrW(g_hwnd, GWL_EXSTYLE));
                SetWindowPos(g_hwnd, nullptr, 0, 0, rc.right - rc.left, rc.bottom - rc.top, SWP_NOZORDER | SWP_NOACTIVATE);
                RECT cr; GetClientRect(g_hwnd, &cr);
                Log("size.req -> client %ldx%ld", cr.right, cr.bottom);
            }
        }
    }
    // Test: "modules.req" (content: an event of the MXB-UI settings page, e.g. {"type":"step","id":"cam_rot","dir":1}) - drives the modules
    if (testMode && (g_frame % 30) == 13) {
        std::wstring req = g_dataDir + L"modules.req";
        FILE* f = _wfopen(req.c_str(), L"rb");
        if (f) {
            char m[512] = {}; fread(m, 1, sizeof m - 1, f); fclose(f); DeleteFileW(req.c_str());
            Log("modules.req -> %s", m); modhost::event(m);
        }
    }
    // Test: "padmask.req" (content: nav bits, 0x10 Menu / Start / Options) - these controller buttons are held back from the game
    if (testMode && (g_frame % 30) == 13) {
        std::wstring req = g_dataDir + L"padmask.req";
        FILE* f = _wfopen(req.c_str(), L"rb");
        if (f) { char m[24] = {}; fread(m, 1, sizeof m - 1, f); fclose(f); DeleteFileW(req.c_str()); g_testPadMask = (unsigned)strtoul(m, nullptr, 0); Log("padmask.req -> %u", g_testPadMask); dimouse::padDiag(true); g_xiDiag = true; }
        req = g_dataDir + L"pvtest.req";   // test: the player view (and holding Esc / Options) also on an offline track
        if (GetFileAttributesW(req.c_str()) != INVALID_FILE_ATTRIBUTES) { DeleteFileW(req.c_str()); g_pvAnyTrack = true; PostJs(L"{\"type\":\"pvtest\"}"); Log("pvtest.req -> player view on any track"); }
    }
    // Test: "pad.req" (content: bit mask) presses gamepad buttons once - tests the plugin -> page path without a pad
    if (testMode && (g_frame % 30) == 11) {
        std::wstring req = g_dataDir + L"pad.req";
        FILE* f = _wfopen(req.c_str(), L"rb");
        if (f) {
            char m[24] = {}; fread(m, 1, sizeof m - 1, f); fclose(f); DeleteFileW(req.c_str());
            DWORD v = (DWORD)strtoul(m, nullptr, 0);
            g_padBits = v; PostPad(v);   // released again by the next PollPad (real state differs)
            Log("pad.req -> %lu", (unsigned long)v);
        }
    }
    PollPad();
    ModFrame();   // optional modules (camera / sun / rider of the 3D menus)

    if ((g_frame & 31) == 0) UpdateBounds(false);
}

// --- Capturing self-drawn elements (e.g. key indicators ID_*_STATE) -----------------------------------------------
// The game calls its engine through a pointer in a global variable ("call [pointer]"). Only for the duration
// of a single draw_item call does this variable point to ApiSpy: every command is passed through unchanged,
// only "fill rect" and "read input/key state" are recorded. Immediately afterwards the original pointer is restored.
typedef long long (*FnApi9)(long long, long long, long long, long long, long long, long long, long long, long long, long long);
typedef int (*FnDrawItem)(uintptr_t);
struct CaptureState { std::vector<items::Prim> prims; bool input = false, quiet = false; int unknown = 0; std::string cmds; };
static CaptureState* g_cap = nullptr;
static uintptr_t g_apiVar = 0;
static bool g_apiVarSearched = false;

static uintptr_t FindApiVar() {   // search the game's writable regions for the pointer to the API dispatcher
    uintptr_t want = g_base + G.fnApi, end = g_base + G.imageSize;
    MEMORY_BASIC_INFORMATION mi;
    for (uintptr_t p = g_base; p < end; ) {
        if (!VirtualQuery((void*)p, &mi, sizeof mi)) break;
        uintptr_t rEnd = (uintptr_t)mi.BaseAddress + mi.RegionSize;
        if (mi.State == MEM_COMMIT && (mi.Protect & (PAGE_READWRITE | PAGE_WRITECOPY)) && !(mi.Protect & PAGE_GUARD))
            for (uintptr_t q = (p + 7) & ~(uintptr_t)7; q + 8 <= rEnd && q + 8 <= end; q += 8)
                if (*reinterpret_cast<uintptr_t*>(q) == want) return q;
        p = rEnd;
    }
    return 0;
}
// Win64: even for variadic calls all arguments are in rcx/rdx/r8/r9 + stack slots (double as bit pattern)
static float Dbl(long long v) { double d; memcpy(&d, &v, 8); return (float)d; }
// Analysis (test mode only, "spy.req"): record all engine commands of one whole native frame, the last 80 go to the
// log - e.g. to replicate the original tooltip/guide box exactly.
struct RawCmd { int k; long long a, b, c, d, e, f, g; };
static std::vector<RawCmd>* g_raw = nullptr;
static long long ApiSpy(long long cmd, long long a, long long b, long long c, long long d, long long e, long long f, long long g, long long h) {
    int k = (int)cmd;
    if (g_raw) { g_raw->push_back({k, a, b, c, d, e, f, g}); if (g_raw->size() > 400) g_raw->erase(g_raw->begin(), g_raw->begin() + 200); }
    if (g_cap) {
        if (g_cap->cmds.size() < 300) { char t[16]; snprintf(t, 16, "%x ", k); if (g_cap->cmds.find(t) == std::string::npos) g_cap->cmds += t; }
        items::Prim p{};
        if (k == G.cmdFill) {                                  // fill: x1, y1, x2, y2 (double), color
            p.kind = 'f'; p.v[0] = Dbl(a); p.v[1] = Dbl(b); p.v[2] = Dbl(c); p.v[3] = Dbl(d); p.color = (unsigned)e;
        } else if (k == G.cmdPoly && items::Readable((uintptr_t)a)) {   // quad: 4 points {x, y, z} (float), color
            const float* q = (const float*)a;
            p.kind = 'p'; for (int i = 0; i < 4; i++) { p.v[2 * i] = q[3 * i]; p.v[2 * i + 1] = q[3 * i + 1]; } p.color = (unsigned)b;
        } else if (k == G.cmdText) {                           // text: font, x, y, size (double), color, text, alignment
            p.kind = 't'; p.v[0] = Dbl(b); p.v[1] = Dbl(c); p.v[2] = Dbl(d); p.color = (unsigned)e; p.align = (int)g;
            if (items::Readable((uintptr_t)f)) p.text.assign((const char*)f, strnlen((const char*)f, 120));
        } else if (k == items::C(0xf0)) {                      // frame: x1, y1, x2, y2 (double), color - 1 px line (e.g. input display)
            p.kind = 'r'; p.v[0] = Dbl(a); p.v[1] = Dbl(b); p.v[2] = Dbl(c); p.v[3] = Dbl(d); p.color = (unsigned)e;
        } else if (k == G.cmdKeyState || k == G.cmdInput) g_cap->input = true;
        else if (k < items::C(0x100) || k > items::C(0x132)) g_cap->unknown++;
        if (p.kind && g_cap->prims.size() < 400) g_cap->prims.push_back(p);
        // an element already known as 2D: the HTML draws it - the game's own drawing is swallowed, otherwise both show
        // (e.g. the input display, which a theme may have moved). Reads (input, key state) still go to the game.
        if (p.kind && g_cap->quiet) return 0;
    }
    return ((FnApi9)(g_base + G.fnApi))(cmd, a, b, c, d, e, f, g, h);
}
// Let the game draw one item; for surface items (+0x90) capture and classify it meanwhile (items::Custom):
// if it draws with 2D commands (fill/quad/text) or reads input -> 2D, the HTML redraws it.
// Only other commands (e.g. 3D view: more than 20 different ones) -> stays native.
static void DrawNativeItem(uintptr_t it) {
    bool spy = G.cmdFill && rd<int>(it + 0x90) && !items::HtmlMonitor(it);
    items::Custom* c = spy ? &items::Customs()[(const char*)(it + 4)] : nullptr;
    if (c && c->kind == 2) spy = false;
    if (spy && !g_apiVarSearched) {
        g_apiVarSearched = true; g_apiVar = FindApiVar();
        Log("Capturing self-drawn elements: game API pointer %s (RVA %#llx)", g_apiVar ? "found" : "NOT found",
            g_apiVar ? (unsigned long long)(g_apiVar - g_base) : 0ULL);
    }
    if (spy && (!g_apiVar || rd<uintptr_t>(g_apiVar) != g_base + G.fnApi)) spy = false;
    CaptureState cs;
    cs.quiet = c && c->kind == 1;
    if (spy) { g_cap = &cs; *reinterpret_cast<uintptr_t*>(g_apiVar) = (uintptr_t)&ApiSpy; }
    ((FnDrawItem)A(G.fnDrawItem))(it);
    if (!spy) return;
    *reinterpret_cast<uintptr_t*>(g_apiVar) = g_base + G.fnApi;
    g_cap = nullptr;
    if (cs.input) g_liveInputFrame = g_frame;   // a live input display (Settings > Input) is on the screen this frame
    int kind = (cs.input || !cs.prims.empty()) ? 1 : cs.unknown > 1 ? 2 : c->kind;
    if (kind != c->kind) Log("Element %s: %s (commands: %s)", (const char*)(it + 4), kind == 1 ? "2D, HTML redraws" : "native (3D)", cs.cmds.c_str());
    c->kind = kind;
    c->prims.swap(cs.prims);
}
// Hides, for one native call (draw/input), all items that the HTML renders.
// Only items the game must draw/handle itself remain (items::NativeKeep, e.g. 3D view).
// With sendFrameMsg, dialogs with nothing native left get msg 5 like during original drawing
// (the original sends msg 5 to all visible dialogs anyway, so this is only needed when the dialog is skipped entirely).
struct HiddenSet { uintptr_t items[512]; int n = 0; int dlgs[20]; int nd = 0; };
static void HideHtmlItems(HiddenSet& h, bool sendFrameMsg, bool keepDialogs = false) {
    int n = StackCount();
    for (int i = 0; i < n && i < 20; i++) {
        StackEntry e = StackAt(i);
        uintptr_t d = e.visible ? DlgPtr(e.handle) : 0;
        if (!d) continue;
        int keep = 0, hid = 0;
        for (int k = 0; k < 100; k++) {
            uintptr_t it = rd<uintptr_t>(d + 0x40 + 8 * k);
            if (!it || rd<int>(it + 0x3C)) continue;
            if (items::NativeKeep(it)) { keep++; continue; }
            if (keepDialogs && rd<int>(it + 0x38) == off::IT_BITMAP) continue;   // (free-area input: the background picture stays - the drag is hit-tested on it)
            if (h.n < 512) { *reinterpret_cast<int*>(it + 0x3C) = 1; h.items[h.n++] = it; hid++; }
        }
        // keepDialogs (mouse input over the free area): the dialog stays - its items are off. The 3D view's drag belongs to the
        // dialog itself (bike selection idd_bikechoose2, viewer idd_viewer): hidden, the camera could not be turned
        if (hid && !keep && !keepDialogs) {   // nothing native left in the dialog -> hide it entirely (saves drawing, no frame)
            *reinterpret_cast<int*>(A(G.gStack) + (uintptr_t)i * 0x14 + 4) = 0;
            h.dlgs[h.nd++] = i;
            if (sendFrameMsg) {
                FnDlgCb cb = rd<FnDlgCb>(d + G.dlgCallback);
                if (cb) GAME(cb(e.handle, 5, rd<int>(d + G.dlgBlocked), nullptr));
            }
        }
    }
}
static void RestoreHtmlItems(const HiddenSet& h) {
    for (int k = 0; k < h.n; k++) *reinterpret_cast<int*>(h.items[k] + 0x3C) = 0;
    for (int k = 0; k < h.nd; k++)
        if (h.dlgs[k] < StackCount()) *reinterpret_cast<int*>(A(G.gStack) + (uintptr_t)h.dlgs[k] * 0x14 + 4) = 1;
}
// --- Hook 1: replaces FUN_1402006e0 (UI input) ---------------------------
// When the HTML interface cannot run because of Windows compatibility mode, the player is told in the game itself:
// the game's own error box idd_error (main.mnu: title ID_TEXT, line ID_MESSAGE, button id_close), created and shown
// through the engine API as the game does for its errors (Standalone FUN_1400aaaa0: API 0x102 create, 0x104 show
// exclusive; texts: 0x108 find item + 0x110 set text). The game calls dialog callbacks through its own table
// (FUN_1400f2510 searches it by handle), so a callback of ours would never be called - the plugin watches the box
// itself instead: Esc, Enter or a click while the game marks "Close" as hovered (item +0x44) hide it (API 0x105).
// Once per game start, in the main menu. The box is exclusive, so these keys do not reach the main menu behind it.
struct NativeDlg { int handle; void* cb; };
static NativeDlg g_notice = { 0, nullptr };
static bool g_noticeOpen = false;
static void NoticeText(const char* item, const char* text) {
    int h = 0;
    ((items::FnApi)(g_base + G.fnApi))(items::C(0x108), g_notice.handle, item, &h);
    if (h) ((items::FnApi)(g_base + G.fnApi))(items::C(0x110), h, text);
}
static bool KeyEdge(int vk) {   // newly pressed since the last call (only with the game in the foreground)
    static bool was[256] = {};
    bool down = (GetAsyncKeyState(vk) & 0x8000) != 0 && GameFront();
    bool edge = down && !was[vk & 255]; was[vk & 255] = down; return edge;
}
static void CompatNotice() {
    static bool done = false;
    if (g_noticeOpen) {
        bool hover = false;
        if (uintptr_t d = DlgPtr(g_notice.handle))
            for (int k = 0; k < 100; k++) {
                uintptr_t it = rd<uintptr_t>(d + 0x40 + 8 * k);
                if (it && _stricmp((const char*)(it + 4), "id_close") == 0) { hover = rd<int>(it + 0x44) != 0; break; }
            }
        // closed when the key/button is released: the press itself still goes to this (exclusive) box - closing it on
        // the press would let the same Esc reach the main menu behind it ("Exit?")
        static bool pending = false;
        bool esc = KeyEdge(VK_ESCAPE), enter = KeyEdge(VK_RETURN), click = KeyEdge(VK_LBUTTON);
        if (esc || enter || (click && hover)) pending = true;
        bool anyDown = (GetAsyncKeyState(VK_ESCAPE) | GetAsyncKeyState(VK_RETURN) | GetAsyncKeyState(VK_LBUTTON)) & 0x8000;
        if (pending && !anyDown) {
            pending = false;
            ((items::FnApi)(g_base + G.fnApi))(items::C(0x105), g_notice.handle);   // hide
            g_noticeOpen = false;
            Log("compatibility notice closed");
        }
        return;
    }
    if (done || !g_wvFailed || g_compatLayer.empty() || g_lastPage != "home/main_menu" || !G.fnApi) return;
    done = true;
    if (!g_notice.handle) ((items::FnApi)(g_base + G.fnApi))(items::C(0x102), &g_notice, "idd_error");
    if (!g_notice.handle) { Log("compatibility notice: idd_error not available"); return; }
    NoticeText("ID_TEXT", "MXB-UI: Windows compatibility mode is on");
    NoticeText("ID_MESSAGE", "mxbikes.exe > Properties > Compatibility: turn it off");
    ((items::FnApi)(g_base + G.fnApi))(items::C(0x104), g_notice.handle, 1, 0);   // show, exclusive (like the game)
    g_noticeOpen = true;
    KeyEdge(VK_ESCAPE); KeyEdge(VK_RETURN); KeyEdge(VK_LBUTTON);   // a key held right now does not close it at once
    Log("compatibility notice shown in the main menu (game error box)");
}

static bool HoldNativeMenu();
static int HookUiInputImpl(int dt) {
    g_mkCount = 0; MARK("frame");
    PerFrame(); MARK("per-frame");
    Evaluate(); MARK("evaluate");
    {   // T guard: chat closed (Enter / Esc / any other way) -> forget; note when it was first seen open
        {   // (the chat window's own edit box, see g_histStale)
            const bool histVis = RidePage(g_lastPage) && AnyVisibleDialog("idd_chat_history"), histEdit = histVis && RideChatEditing(1);
            if (!histVis || !histEdit) g_histStale = false;
            else if (!g_histWas) { g_histStale = true; Log("chat window: opened with its edit box marked editing - not counted as an open chat line"); }
            g_histWas = histVis;
        }
        const bool open = RidePage(g_lastPage) && RideChatEditing();
        if (!open) g_chatOpenAtKey = false;
        if (open && !g_chatOpenFrame) g_chatOpenedAt = GetTickCount64();
        g_chatOpenFrame = open;
    }
    CompatNotice();
    if (!g_active && HoldNativeMenu()) {   // menu held back (not drawn): it must not react to keys/clicks either
        g_cmds.clear();
        *reinterpret_cast<int*>(A(G.gUiTime)) += dt;
        return 0;
    }
    // clean interface (Ctrl+Shift+I): the game's own menus are not drawn (see HookUiDrawImpl) - an invisible menu must not react to keys and clicks
    // either. Riding and the replay keep their input (the keys of the game work as usual, e.g. the replay controls).
    if (!g_active && UiHidden() && !g_floatOpen && CleanMenuPage(g_lastPage)) {
        g_cmds.clear();
        *reinterpret_cast<int*>(A(G.gUiTime)) += dt;
        return 0;
    }
    if (!g_active) {
        g_cmds.clear();
        int r; GAME(r = ((FnUiInput)A(G.fnUiInput))(dt)); return r;
    }
    // Riding (chat, chat history, messages): the HTML only shows the dialogs, the game reads its keys itself - its chat (T, typing,
    // Enter / Esc) works only through its own input. Skipping it while the layer was on made T open a chat that took no letters,
    // and the game stayed in its chat mode.
    if (RideGameKeys()) {
        GAME(RunCommands());
        int r; GAME(r = ((FnUiInput)A(G.fnUiInput))(dt)); return r;
    }
    if (!g_cmds.empty()) g_stateBurst = 10;   // the player did something: show its result at once
    // A page action triggered by Enter / Space / gamepad A is passed on only once that key is released: otherwise a
    // dialog that waits for a key (Settings > Input: assign a control, idd_wait_control) opens while the key is still
    // held, and the game takes exactly that key as the new binding (reported: "Lean Left" got "XInput A" at once).
    // At most 2 s, so a stuck key cannot block the menu.
    static ULONGLONG heldSince = 0;
    // ... and the same for "back" (pad B, Esc, Backspace): B on Settings with changes opens "Discard changes?" - the game saw the still
    // held B and answered its own question at once (cancelled). The question opens when the key is released and waits for the next press.
    // (the "back" keys only in the menus: on the track the game opens its pause menu from the same Esc - held back there, the pause menu
    // never opened while the page had anything queued, e.g. with the plugin window and a live level open)
    const bool backKeys = !RidePage(g_lastPage) && ((((GetAsyncKeyState(VK_ESCAPE) | GetAsyncKeyState(VK_BACK)) & 0x8000) != 0) || (g_padBits & 0x2000));
    const bool held = !g_cmds.empty() && ((((GetAsyncKeyState(VK_RETURN) | GetAsyncKeyState(VK_SPACE)) & 0x8000) != 0) || (g_padBits & 0x1000) || backKeys);
    if (held && (!heldSince || GetTickCount64() - heldSince < 2000)) {
        if (!heldSince) { heldSince = GetTickCount64(); Log("action waits for Enter / Space / Esc / Backspace / A / B to be released"); }
        *reinterpret_cast<int*>(A(G.gUiTime)) += dt;
        return 0;
    }
    heldSince = 0;
    {   // the game's own reaction to a click/key (e.g. building a page, network): game time, not the plugin's
        const double tc = g_perf ? NowUs() : 0;
        GAME(RunCommands());
        if (g_perf && NowUs() - tc > 50000) Log("game reaction to the input took %.0f ms (the game's own work)", (NowUs() - tc) / 1000);
        MARK("commands");
    }
    Evaluate(); MARK("evaluate 2");   // a click may change the page -> decide again immediately
    // replay: the game's own keys (Space hide / show the interface, Tab rating, Ctrl+Tab telemetry, Num 0-9 / . / the playback, 1-4 and 0 the
    // camera / rider range - "?" in the replay) reach the game with the mouse over the page as well, not only over the free area (issue 16)
    const bool replayKeys = g_active && ReplayPage(g_lastPage) && !g_pageKbd && AnyVisibleDialog("idd_replay") && ReplayGameKeyDown();
    bool hybrid = g_active && G.gKeyCallback && G.gPointerOff && (!g_htmlHover || g_nativeCapture || replayKeys);
    if (g_active && hybrid != g_hybridLogged) { g_hybridLogged = hybrid; Log("Mouse %s", hybrid ? "over free area -> game (idd_home/camera) gets input" : "over HTML -> HTML only"); }
    if (hybrid) {
        // Hybrid mode: mouse in the free area -> native input for the dialogs that are NOT replaced
        // (e.g. idd_home: camera around bike/rider). Replaced dialogs hidden, keys off
        // (they come via the HTML) so that e.g. Esc does not end up in idd_home.
        static HiddenSet hs; hs.n = hs.nd = 0;
        HideHtmlItems(hs, false, true);
        uintptr_t* keys = reinterpret_cast<uintptr_t*>(A(G.gKeyCallback));
        uintptr_t oldKeys = *keys;
        // viewer: the game reads its keys itself - only Space ("hide / show interface") may reach it; while Esc / Enter /
        // Backspace / an arrow is down the keys stay off (Esc went back AND opened the game's "Exit?")
        auto down = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
        const bool replayPage = ReplayPage(g_lastPage);
        const bool navKey = down(VK_ESCAPE) || down(VK_RETURN) || down(VK_BACK) || (!replayPage && down(VK_TAB)) || down(VK_UP) || down(VK_DOWN) || down(VK_LEFT) || down(VK_RIGHT);
        if (!(ViewerPage(g_lastPage) || replayPage) || navKey) *keys = 0;
        GAME(((FnUiInput)A(G.fnUiInput))(dt));
        *keys = oldKeys;
        RestoreHtmlItems(hs);
        return 0;
    }
    // Mouse over the HTML: native input paused, only advance UI time like the original
    *reinterpret_cast<int*>(A(G.gUiTime)) += dt;
    return 0;
}

// --- Hook 2: replaces FUN_140200a90 (UI draw) ----------------------------
// Diagnostics: if "shot.req" exists in the data folder, the OpenGL image (without HTML layer) is saved as gl-shot.bmp
static void MaybeGlShot() {
    reportshot::GlFrame();   // (the report's screenshot: the game's image while it draws)
    if ((g_frame % 30) != 0 || !TestMode()) return;
    std::wstring req = g_dataDir + L"shot.req";
    if (GetFileAttributesW(req.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    DeleteFileW(req.c_str());
    GLint vp[4] = {0, 0, 0, 0};
    glGetIntegerv(GL_VIEWPORT, vp);
    int w = vp[2], h = vp[3];
    if (w <= 0 || h <= 0 || w > 8192 || h > 8192) { Log("gl-shot: viewport %dx%d unusable", w, h); return; }
    std::vector<uint8_t> px((size_t)w * h * 4);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, w, h, 0x80E1 /*GL_BGRA*/, GL_UNSIGNED_BYTE, px.data());
    FILE* f = _wfopen((g_dataDir + L"gl-shot.bmp").c_str(), L"wb");
    if (!f) return;
    BITMAPFILEHEADER fh = {}; BITMAPINFOHEADER bi = {};
    bi.biSize = sizeof bi; bi.biWidth = w; bi.biHeight = h; bi.biPlanes = 1; bi.biBitCount = 32;
    fh.bfType = 0x4D42; fh.bfOffBits = sizeof fh + sizeof bi; fh.bfSize = fh.bfOffBits + (DWORD)px.size();
    fwrite(&fh, sizeof fh, 1, f); fwrite(&bi, sizeof bi, 1, f); fwrite(px.data(), 1, px.size(), f); fclose(f);
    Log("gl-shot saved (%dx%d)", w, h);
}

// Diagnostics: "html.req" in the data folder -> page content of the HTML layer as html-shot.png (WebView2 CapturePreview,
// regardless of whether Windows is currently compositing the window)
struct CapDone : HandlerBase<ICoreWebView2CapturePreviewCompletedHandler> {
    IStream* st;
    explicit CapDone(IStream* s) : HandlerBase(kIID_CapDone), st(s) {}
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr) override { st->Release(); Log("html-shot saved (0x%08lx)", hr); return S_OK; }
};
// the report's screenshot: the HTML layer into memory, then the picture is put together (reportshot.h)
struct ShotDone : HandlerBase<ICoreWebView2CapturePreviewCompletedHandler> {
    ShotDone() : HandlerBase(kIID_CapDone) {}
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr) override {
        if (FAILED(hr) && reportshot::s_html) { reportshot::s_html->Release(); reportshot::s_html = nullptr; }
        if (reportshot::s_stage == 3) reportshot::StartCompose();
        return S_OK;
    }
};
static void ReportShotStep() {
    if (reportshot::s_stage != 2) return;
    reportshot::s_stage = 3;
    if (g_wv && SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &reportshot::s_html))) {
        ShotDone* h = new ShotDone();
        if (FAILED(g_wv->CapturePreview(COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_PNG, reportshot::s_html, h))) h->Invoke(E_FAIL);
        h->Release();
    } else reportshot::StartCompose();
}
static void MaybeHtmlShot() {
    if ((g_frame % 30) != 15 || !g_wv || !TestMode()) return;
    std::wstring req = g_dataDir + L"html.req";
    if (GetFileAttributesW(req.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    DeleteFileW(req.c_str());
    IStream* st = nullptr;
    if (FAILED(SHCreateStreamOnFileEx((g_dataDir + L"html-shot.png").c_str(), STGM_CREATE | STGM_WRITE, FILE_ATTRIBUTE_NORMAL, TRUE, nullptr, &st))) return;
    CapDone* h = new CapDone(st);
    g_wv->CapturePreview(COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_PNG, st, h);
    h->Release();
}

// Send the game's active language strings (from ui\<language>.str or ui.pkz, as loaded by the game) to the HTML.
// Again whenever the game loads a different language/table.
static void PushStrings() {
    if (!g_pageReady || !G.gStrTable || !G.gStrCap) return;
    uintptr_t table = rd<uintptr_t>(A(G.gStrTable));
    int cap = rd<int>(A(G.gStrCap)), idx = G.gLangIdx ? rd<int>(A(G.gLangIdx)) : 0;
    uintptr_t key = table ^ ((uintptr_t)cap << 32) ^ (uintptr_t)(idx + 1) * 0x9E3779B1;
    if (key == g_strKey) return;
    g_strKey = key;
    if (!items::Readable(table) || cap <= 0 || cap > 200000) return;
    std::wstring s = L"{\"type\":\"strings\",\"lang\":";
    int nl = G.gLangCount ? rd<int>(A(G.gLangCount)) : 0;
    const char* cur = (G.gLangNames && idx >= 0 && idx < nl && nl < 64) ? (const char*)A(G.gLangNames + 100 * idx) : "english";
    JsonStr(s, cur, 100);
    {   // the Windows display language ("de-DE"): MXB-UI's own texts follow it while the game is in English (i18n.js)
        wchar_t loc[LOCALE_NAME_MAX_LENGTH] = {};
        if (LCIDToLocaleName(MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT), loc, LOCALE_NAME_MAX_LENGTH, 0) > 0) { s += L",\"sys\":\""; for (const wchar_t* q = loc; *q; ++q) if (iswalnum(*q) || *q == L'-') s += *q; s += L"\""; }
    }
    s += L",\"langs\":[";
    for (int i = 0; i < nl && i < 64; i++) { if (i) s += L","; JsonStr(s, (const char*)A(G.gLangNames + 100 * i), 100); }
    s += L"],\"map\":{";
    int n = 0;
    for (int i = 0; i < cap; i++) {
        uintptr_t e = table + (uintptr_t)i * 0x838;
        if (rd<int>(e) != 1) continue;
        const char* id = (const char*)(e + 4);
        if (!*id) continue;
        if (n++) s += L",";
        std::string low(id, strnlen(id, 0x32));
        for (auto& ch : low) ch = (char)tolower((unsigned char)ch);
        JsonStr(s, low.c_str(), 0x32);
        s += L":";
        JsonStr(s, (const char*)(e + 0x36), 0x800);
    }
    s += L"}}";
    PostJs(s.c_str());
    Log("Language strings sent: %s, %d strings (%d languages available)", cur, n, nl);
}

// Input display (Settings > Input): read values via the game's engine command, send ~30x per second.
// Order as in the original drawing code: steering (-1..1), throttle, front brake, rear brake, clutch (0..1), rider X/Y.
static std::wstring g_lastInputs;
static void PushInputs() {
    if (!items::kHtmlMonitor || !G.cmdInput || !G.gInputHandles || (g_frame & 1)) return;
    bool vis = false;
    int n = StackCount();
    for (int i = 0; i < n && !vis; i++) {
        StackEntry e = StackAt(i);
        uintptr_t d = e.visible ? DlgPtr(e.handle) : 0;
        for (int k = 0; d && k < 100 && !vis; k++) {
            uintptr_t it = rd<uintptr_t>(d + 0x40 + 8 * k);
            vis = it && !rd<int>(it + 0x3C) && items::HtmlMonitor(it);
        }
    }
    if (!vis) return;
    static const int idx[] = {0, 1, 2, 3, 4, 10, 9};
    std::wstring s = L"{\"type\":\"inputs\",\"v\":[";
    for (int i = 0; i < 7; i++) {
        float f = 0;
        int hnd = rd<int>(A(G.gInputHandles) + 4 * idx[i]);
        ((items::FnApi)(g_base + G.fnApi))(G.cmdInput, hnd, &f);
        if (!(f > -10.f && f < 10.f)) f = 0;
        if (i) s += L',';
        items::Decimal(s, f, 3);
    }
    s += L"]}";
    if (s != g_lastInputs) { g_lastInputs = s; PostJs(s.c_str()); }
}

static double g_stateLastUs = 0;
static void PushState() {
    PushStrings();
    PushInputs();
    // Not every frame: right after input / a page change / showing (g_stateBurst frames), otherwise at most 20 times
    // a second while shown (game-side changes such as timers), 5 times a second in advance while hidden.
    if (g_wvSuspended) return;
    const double now = NowUs();
    if (g_stateBurst > 0) g_stateBurst--;
    // live input display visible (bars/stick on Settings > Input follow the controller): 60 times a second, smooth
    // (at 20 it felt jerky); otherwise 20 while shown, 5 in advance while hidden
    else if (!g_lastState.empty() && now - g_stateLastUs < (g_frame - g_liveInputFrame < 4 ? 16000.0 : (g_active || g_pendSince) ? 50000.0 : 200000.0)) return;
    g_stateLastUs = now;
    const double tb = g_perf ? now : 0;
    std::wstring st = BuildState(g_lastPage); MARK("build state");
    if (g_perf) g_pfState.add(NowUs() - tb);
    if (st != g_lastState) {
        g_lastState = st;
        if (g_pageReady) {   // numbered for the "painted" answer (see Evaluate)
            wchar_t pre[32]; swprintf(pre, 32, L"{\"seq\":%u,", ++g_seq);
            PostJs((pre + st.substr(1)).c_str());
        }
        if (g_ctrl) g_ctrl->NotifyParentWindowPositionChanged();   // nudge WebView to render a new frame (disconnected session)
        // compact summary to the log (page + visible dialogs), full state to state.json
        std::string names;
        for (int i = 0; i < StackCount(); i++) {
            StackEntry e = StackAt(i);
            uintptr_t d = DlgPtr(e.handle);
            if (!d) continue;
            if (!names.empty()) names += ",";
            names += (const char*)(d + 8);
            if (!e.visible) names += "(hidden)";
        }
        static std::string lastNames;
        if (names + g_lastPage != lastNames) { lastNames = names + g_lastPage; Log("state: page %s, dialogs [%s], %u chars", g_lastPage.c_str(), names.c_str(), (unsigned)st.size()); }
        // Full state only for tests/development (contains field contents, e.g. passwords): ?selftest in the url or devtools=1
        static const bool dumpState = g_cfg.devtools || g_cfg.url.find(L"selftest") != std::wstring::npos;
        if (dumpState) {
            FILE* sf = _wfopen((g_dataDir + L"state.json").c_str(), L"wb");
            if (sf) { std::string u8 = W2U(st); fwrite(u8.data(), 1, u8.size(), sf); fclose(sf); }
        } else { static bool deleted = false; if (!deleted) { deleted = true; DeleteFileW((g_dataDir + L"state.json").c_str()); } }   // stale file of a test run
    }
}

// While the HTML page is still loading (game start, theme switch, after a crash) or drawing its first state, the
// classic menu would show for a moment and then be replaced. Instead the game draws only what stays native (3D bike,
// background) and a small "loading" line in its own font - until the layer is ready or the hold time is over (then
// the classic menu after all: better than nothing if WebView2 is very slow).
// Also on every later switch to the HTML (pause menu, chat history, back from a race ...): the classic menu showed for up to 400 ms
// and was then replaced (visible transitions everywhere) - now nothing of it is drawn while the page prepares.
static bool HoldNativeMenu() {
    if (g_wvFailed || g_rebuild || g_active || !g_wantSoon) return false;
    const ULONGLONG now = GetTickCount64();
    if (now < g_holdUntil) return !g_pageReady || g_pendSince;
    // (not on the track: there the game's HUD would vanish for those frames - another flash)
    return g_pageReady && g_pendSince && now - g_pendSince < 1500 && !RidePage(g_lastPage);
}
static int g_loadFont = 0;   // game font handle (engine command 0xb8 "load font", reference counted)
static void DrawLoadingText() {
    if (!G.fnApi || !G.cmdText) return;
    static int tries = 0;   // the game's font from ui.pkz (engine command 0xb8 returns 0 = loaded, 1 = not found)
    static const char* const kPaths[] = { "ui/main.fnt", "ui\\main.fnt", "main.fnt" };
    if (!g_loadFont && tries < 3) {
        const char* path = kPaths[tries++];
        int r = ((items::FnApi)(g_base + G.fnApi))(items::C(0xb8), &g_loadFont, path);
        Log("loading text: font %s -> %s (handle %d)", path, r == 0 ? "loaded" : "not found", g_loadFont);
        if (r != 0) g_loadFont = 0;
    }
    if (!g_loadFont) return;
    // engine command 0xb9 (text): font, x, y, size (double; screen 0..1, size relative to the height), color, text,
    // alignment - called like the game does (variadic: the doubles also travel in the integer registers)
    ((items::FnApi)(g_base + G.fnApi))(G.cmdText, g_loadFont, 0.04, 0.93, 0.025, 0xB4FFFFFFu, "MXB-UI loading...", 0);
}
static void DrawKeptItems(bool customs, bool draw = true);
static int HookUiDrawFallback();
static ULONGLONG g_chatHoldSince = 0;   // better chat: since when the game's chat line / poll box is held back without the layer (HookUiDrawImpl)
// Optional modules: the start curtain also in the game's own picture (the old UI drew it in OpenGL) - the HTML layer
// shows it too, but in the frame before the layer is uncovered the game's menu would flash through
static void DrawModuleCurtain() {
    // (from the frame the game opens its main menu - the scene flashed for a frame before glcap had recognised it)
    if (!G.fnApi || !G.cmdFill || !(modhost::curtain() || (modhost::curtainWanted() && (AnyVisibleDialog("main_menu") || AnyVisibleDialog("idd_home"))))) return;
    // fill: x1, y1, x2, y2 (double, the game's 1600 x 900 space), colour - far beyond its edges: on a window that is not 16:9 the game's
    // 1600 x 900 does not reach the window's edges, and nothing may show at the sides / above / below (2026-12-14); the picture clips the rest
    ((items::FnApi)(g_base + G.fnApi))(G.cmdFill, -3200.0, -1800.0, 4800.0, 2700.0, 0xFF000000u);
}
static int HookUiDrawImpl() {
    if (!g_active && UiHidden()) {   // clean interface: nothing of the game's own interface is drawn (menus, pause menu, HUD, replay bar) - only what the game must
        // draw itself (the menus' 3D views, runtime textures); on the track and in the replay nothing at all (the map, the messages, the replay bar
        // are all the game's interface); other plugins' HUDs are theirs and stay
        if (G.fnDrawItem) DrawKeptItems(false, CleanMenuPage(g_lastPage));
        if (g_overlay && g_pageReady) {   // F8 window over the clean picture: the page needs a state to draw anything - an empty one (no dialogs of the game), so only the window shows
            static ULONGLONG at = 0; const ULONGLONG now = GetTickCount64();
            if (now - at > 300) { at = now; PostJs(L"{\"type\":\"state\",\"active\":false,\"page\":\"clean\",\"guide\":null,\"dialogs\":[]}"); }
        }
        return 0;
    }
    if (HoldNativeMenu()) {
        static bool logged = false;
        if (!logged) { logged = true; Log("HTML still loading -> classic menu held back"); }
        static ULONGLONG since = 0; static int holdFrame = -5;
        if (holdFrame + 1 != g_frame) since = GetTickCount64();   // a new hold began
        holdFrame = g_frame;
        if (G.fnDrawItem) DrawKeptItems(false);
        if (GetTickCount64() - since > 300) DrawLoadingText();   // only when it takes noticeably long (no flash)
        if (g_pageReady) PushState();
        MaybeGlShot(); MaybeHtmlShot();
        return 0;
    }
    if (!g_active) {
        // send state ahead of time so the HTML is fully rendered when it is shown
        if (g_pageReady && HtmlOn() && PageSupported(g_lastPage)) PushState();
        static const bool testMode = g_cfg.devtools || g_cfg.url.find(L"selftest") != std::wstring::npos;
        std::vector<RawCmd> raw;
        if (testMode && (g_frame % 30) == 17 && G.fnApi) {   // api.req "cmd a b c" (standalone numbering): call the game API once
            std::wstring req = g_dataDir + L"api.req";
            FILE* f = _wfopen(req.c_str(), L"r");
            if (f) {
                char line[128] = {}; fgets(line, sizeof line, f); fclose(f); DeleteFileW(req.c_str());
                char* q = line; long long v[4] = {};
                for (int k = 0; k < 4; k++) v[k] = strtoll(q, &q, 0);
                long long r = ((FnApi9)(g_base + G.fnApi))(items::C((int)v[0]), v[1], v[2], v[3], 0, 0, 0, 0, 0);
                Log("api.req -> cmd %#llx (%#x here) %lld %lld %lld = %lld", v[0], items::C((int)v[0]), v[1], v[2], v[3], r);
            }
        }
        if (testMode && (g_frame % 30) == 3 && G.fnApi) {
            std::wstring req = g_dataDir + L"spy.req";
            if (GetFileAttributesW(req.c_str()) != INVALID_FILE_ATTRIBUTES) {
                DeleteFileW(req.c_str());
                if (!g_apiVarSearched) { g_apiVarSearched = true; g_apiVar = FindApiVar(); }
                if (g_apiVar && rd<uintptr_t>(g_apiVar) == g_base + G.fnApi) { g_raw = &raw; *reinterpret_cast<uintptr_t*>(g_apiVar) = (uintptr_t)&ApiSpy; }
            }
        }
        // on the track, while the page prepares (pause menu, chat history): the game draws its HUD as before, but not the menu that
        // the HTML is about to show - no classic pause menu for a moment
        int hiddenIdx[8], nh = 0;
        // (also in the very frame the game opens it - before the next Evaluate has marked the switch: the classic pause menu showed
        // for one frame)
        // (at most 1.5 s in a row: if the layer does not come, the game's own menu shows after all)
        static ULONGLONG hideSince = 0; bool hid = false;
        if (RidePage(g_lastPage) && (g_pendSince || (HtmlOn() && g_pageReady && !g_wvFailed && PageSupported(g_lastPage) && DialogsSupported()))
            && (!hideSince || GetTickCount64() - hideSince < 1500)) {
            const int n = StackCount();
            for (int i = 0; i < n && nh < 8; i++) {
                StackEntry e = StackAt(i); uintptr_t d = e.visible ? DlgPtr(e.handle) : 0;
                if (!d) continue;
                const char* nm = (const char*)(d + 8);
                if (!_stricmp(nm, "test_panel") || !_stricmp(nm, "idd_chat_history")) {
                    *reinterpret_cast<int*>(A(G.gStack) + (uintptr_t)i * 0x14 + 4) = 0; hiddenIdx[nh++] = i; hid = true;
                    FnDlgCb cb = rd<FnDlgCb>(d + G.dlgCallback);   // (its frame message, like HideHtmlItems)
                    if (cb) GAME(cb(e.handle, 5, rd<int>(d + G.dlgBlocked), nullptr));
                }
            }
        }
        if (hid) { if (!hideSince) hideSince = GetTickCount64(); } else if (!(RidePage(g_lastPage) && AnyVisibleDialog("test_panel"))) hideSince = 0;
        // Better chat: the game's own chat lines at the top of the riding HUD (idd_multi_hud ID_CHAT1..3) and - with a poll design of
        // ours - its poll box (idd_poll_hud) are never drawn by the game. A new line makes the layer come up (RideNeedsHtml), and for the
        // frames that takes (about 100 ms, longer at a low frame rate) the line showed in the game's look and was then replaced by ours.
        // (Same 1.5 s limit as above: if the layer does not come, the game's own lines show after all - a chat line is never lost.)
        uintptr_t chatHid[4]; int nc = 0, pollIdx = -1;
        if (g_chatModule && RidePage(g_lastPage) && HtmlOn() && g_pageReady && !g_wvFailed && PageSupported(g_lastPage)) {
            // something to hold back: a chat line with text, or a poll box. g_chatHoldSince: since when (0 = nothing, or the layer came)
            const ULONGLONG now = GetTickCount64();
            const bool hold = !g_chatHoldSince || now - g_chatHoldSince < 1500;
            bool any = false;
            const int n = StackCount();
            for (int i = 0; i < n; i++) {
                StackEntry e = StackAt(i); uintptr_t d = e.visible ? DlgPtr(e.handle) : 0;
                if (!d) continue;
                const char* nm = (const char*)(d + 8);
                if (!_stricmp(nm, "idd_poll_hud") && modhost::chatValue("poll") != 0) {
                    any = true;
                    if (!hold) continue;
                    *reinterpret_cast<int*>(A(G.gStack) + (uintptr_t)i * 0x14 + 4) = 0; pollIdx = i;
                    FnDlgCb cb = rd<FnDlgCb>(d + G.dlgCallback);   // (its frame message, like above)
                    if (cb) GAME(cb(e.handle, 5, rd<int>(d + G.dlgBlocked), nullptr));
                    continue;
                }
                if (_stricmp(nm, "idd_multi_hud")) continue;
                for (int k = 0; k < 100 && nc < 4; k++) {
                    uintptr_t it = rd<uintptr_t>(d + 0x40 + 8 * k);
                    if (!it || rd<int>(it + 0x3C) || items::CheckType(it) < 0 || rd<int>(it + 0x38) != off::IT_TEXT) continue;
                    if (_strnicmp((const char*)(it + 4), "ID_CHAT", 7)) continue;
                    uintptr_t sub = rd<uintptr_t>(it + 0x88);
                    if (sub && items::Readable(sub + 0x6C) && *(const char*)(sub + 0x6C)) any = true;
                    if (hold) { *reinterpret_cast<int*>(it + 0x3C) = 1; chatHid[nc++] = it; }
                }
            }
            if (!any) g_chatHoldSince = 0;
            else if (!g_chatHoldSince) {
                g_chatHoldSince = now;
                static int logged = 0;   // (the first lines of a game: enough to see it work, no log line per chat message)
                if (logged < 10) { logged++; Log("better chat: game's chat line / poll held back until the layer is up (frame %d)", g_frame); }
            }
        }
        int r; GAME(r = ((FnUiDraw)A(G.fnUiDraw))());
        for (int k = 0; k < nc; k++) *reinterpret_cast<int*>(chatHid[k] + 0x3C) = 0;
        if (pollIdx >= 0 && pollIdx < StackCount()) *reinterpret_cast<int*>(A(G.gStack) + (uintptr_t)pollIdx * 0x14 + 4) = 1;
        for (int k = 0; k < nh; k++) if (hiddenIdx[k] < StackCount()) *reinterpret_cast<int*>(A(G.gStack) + (uintptr_t)hiddenIdx[k] * 0x14 + 4) = 1;
        if (g_raw) {
            *reinterpret_cast<uintptr_t*>(g_apiVar) = g_base + G.fnApi; g_raw = nullptr;
            size_t from = raw.size() > 80 ? raw.size() - 80 : 0;
            Log("spy: %zu commands in frame, last %zu (command as Standalone number):", raw.size(), raw.size() - from);
            for (size_t i = from; i < raw.size(); i++) {
                const RawCmd& q = raw[i];
                const char* txt = (q.k == G.cmdText && items::Readable((uintptr_t)q.f)) ? (const char*)q.f : "";
                Log("spy %3zu cmd %#x | d: %g %g %g %g | i: %llx %llx %llx | %.40s", i, q.k - (items::C(0xf0) - 0xf0),
                    Dbl(q.a), Dbl(q.b), Dbl(q.c), Dbl(q.d), q.e, q.f, q.g, txt);
            }
        }
        MaybeGlShot(); MaybeHtmlShot();
        return r;
    }
    if (g_chatHoldSince) {   // (the layer is here: chat lines held back in the frames before are shown by the page now)
        static int logged = 0;
        if (logged < 10) { logged++; Log("better chat: layer up %llu ms after the line came (frame %d)", GetTickCount64() - g_chatHoldSince, g_frame); }
        g_chatHoldSince = 0;
    }
    // HTML active. Preferred: let the original draw, but hide the dialogs rendered by the HTML
    // (all with a visible button/text) for this call and suppress mouse pointer/tooltip.
    // This keeps content that the UI draws itself (3D bike in the placeholder dialog idd_home).
    if (G.fnDrawItem) {
        MARK("draw");
        DrawKeptItems(true); MARK("kept items");
        PushState(); MARK("state");
        MaybeGlShot(); MaybeHtmlShot();
        return 0;
    }
    return HookUiDrawFallback();
}
// Replicate original drawing without touching game state:
//  1) msg 5 to all visible dialogs (like loop 1 in ui_draw)
//  2) draw only the items the game must draw itself (3D view, runtime textures; with customs: also self-drawn
//     elements that the HTML does not draw yet)
//  No native mouse pointer, no tooltip/guide, no frames - the HTML does that.
static void DrawKeptItems(bool customs, bool draw) {   // draw = false: only the frame message to the dialogs (the game keeps running), nothing is drawn
    {
        int n = StackCount();
        for (int i = 0; i < n; i++) {
            StackEntry e = StackAt(i);
            uintptr_t d = e.visible ? DlgPtr(e.handle) : 0;
            if (!d) continue;
            FnDlgCb cb = rd<FnDlgCb>(d + G.dlgCallback);
            if (cb) GAME(cb(e.handle, 5, rd<int>(d + G.dlgBlocked), nullptr));
            n = StackCount();
        }
        if (!draw) return;
        *reinterpret_cast<int*>(A(G.gDrawColor)) = -1;
        for (int i = 0; i < n; i++) {
            StackEntry e = StackAt(i);
            uintptr_t d = e.visible ? DlgPtr(e.handle) : 0;
            if (!d) continue;
            for (int k = 0; k < 100; k++) {
                uintptr_t it = rd<uintptr_t>(d + 0x40 + 8 * k);
                if (it && !rd<int>(it + 0x3C) && (items::NativeKeep(it) || (customs && items::Custom2D(it)))) GAME(DrawNativeItem(it));
            }
        }
    }
}
static int HookUiDrawFallback() {
    if (G.gPointerOff) {   // fallback: let the original draw with the HTML items hidden
        static HiddenSet hs; hs.n = hs.nd = 0;
        HideHtmlItems(hs, true);
        int* ptr = reinterpret_cast<int*>(A(G.gPointerOff));
        int oldPtr = *ptr;
        int oldTip = 0;
        if (G.gTooltipOn) { oldTip = *reinterpret_cast<int*>(A(G.gTooltipOn)); *reinterpret_cast<int*>(A(G.gTooltipOn)) = 0; }
        uintptr_t* guide = reinterpret_cast<uintptr_t*>(A(G.gGuideItem));   // native guide box -> HTML shows its own
        uintptr_t oldGuide = *guide;
        *guide = 0;
        *ptr = 1;
        GAME(((FnUiDraw)A(G.fnUiDraw))());
        *ptr = oldPtr;
        *guide = oldGuide;
        if (G.gTooltipOn) *reinterpret_cast<int*>(A(G.gTooltipOn)) = oldTip;
        RestoreHtmlItems(hs);
        PushState();
        MaybeGlShot(); MaybeHtmlShot();
        return 0;
    }
    // Fallback (signature for mouse pointer not found): msg 5 to all visible dialogs, draw nothing.
    int n = StackCount();
    for (int i = 0; i < n; i++) {
        StackEntry e = StackAt(i);
        if (!e.visible) continue;
        uintptr_t d = DlgPtr(e.handle);
        if (!d) continue;
        FnDlgCb cb = rd<FnDlgCb>(d + G.dlgCallback);
        if (cb) GAME(cb(e.handle, 5, rd<int>(d + G.dlgBlocked), nullptr));
        n = StackCount();
    }
    PushState();
    MaybeGlShot(); MaybeHtmlShot();
    return 0;
}

static double g_frameOwnUs = 0;   // own time of the current frame (input + draw hook)
static void PerfReport() {
    static ULONGLONG last = 0;
    const ULONGLONG now = GetTickCount64();
    if (!last) { last = now; return; }
    if (now - last < 10000) return;
    const double sec = (now - last) / 1000.0; last = now;
    const PerfAcc& f = g_pfFrame; const PerfAcc& s = g_pfState;
    Log("perf: page %s %s | %u frames (%.0f/s): own time avg %.1f us, max %.1f us | state builds %u: avg %.1f us, max %.1f us | %u messages, %.1f KB/s",
        g_lastPage.c_str(), g_active ? "HTML" : "classic", f.n, f.n / sec, f.n ? f.sum / f.n : 0.0, f.max, s.n, s.n ? s.sum / s.n : 0.0, s.max,
        g_pfPosts, g_pfBytes / 1024.0 / sec);
    {   // the frame end (SwapBuffers): its own time, the real frame rate (avg and 1 % low from the time between frames) and how often
        // the layer's picture changed (each change is copied into the game's picture)
        static unsigned long long capLast = 0; const unsigned long long cap = inframe::Captured();
        double avgGap = 0, p99 = 0;
        if (!g_pfGaps.empty()) {
            for (float g : g_pfGaps) avgGap += g;
            avgGap /= g_pfGaps.size();
            const size_t k = g_pfGaps.size() * 99 / 100;
            std::nth_element(g_pfGaps.begin(), g_pfGaps.begin() + k, g_pfGaps.end()); p99 = g_pfGaps[k];
        }
        Log("perf: frame end | own time avg %.1f us, max %.1f us (layer avg %.1f us, max %.1f us) | %.0f fps, 1%% low %.0f fps | layer pictures %.1f/s (%s)",
            g_pfSwap.n ? g_pfSwap.sum / g_pfSwap.n : 0.0, g_pfSwap.max, g_pfLayer.n ? g_pfLayer.sum / g_pfLayer.n : 0.0, g_pfLayer.max,
            avgGap > 0 ? 1e6 / avgGap : 0.0, p99 > 0 ? 1e6 / p99 : 0.0,
            (cap - capLast) / sec, inframe::Active() ? (inframe::OnGpu() ? "graphics card" : "memory") : "off");
        double tt = 0, tlk = 0, tul = 0, tq = 0; unsigned tn = 0, tc = 0; inframe::Times(tt, tlk, tul, tq, tn, tc);
        Log("perf: layer detail | taking pictures %.1f us/frame | drawn in %u frames, draw avg %.1f us | %u copies: lock avg %.1f us, unlock avg %.1f us | pointer moved in %u frames",
            g_pfLayer.n ? tt / g_pfLayer.n : 0.0, tn, tn ? tq / tn : 0.0, tc, tc ? tlk / tc : 0.0, tc ? tul / tc : 0.0, inframe::PointerMoves());
        capLast = cap; g_pfSwap = PerfAcc(); g_pfLayer = PerfAcc(); g_pfGaps.clear();
    }
    g_pfFrame = PerfAcc(); g_pfState = PerfAcc(); g_pfPosts = 0; g_pfBytes = 0;
}
extern "C" int HookUiInput(int dt) {
    if (!g_perf) return HookUiInputImpl(dt);
    const double t0 = NowUs(); g_gameUs = 0;
    const int r = HookUiInputImpl(dt);
    g_frameOwnUs = NowUs() - t0 - g_gameUs;
    return r;
}
extern "C" int HookUiDraw() {
    // a requested reload happens here, at the start of a frame: the loader stops this core and starts the new one
    // (which patches the call sites again); this frame is then only passed on to the game
    if (g_hostp && g_hostp->SafePoint()) { int r = 0; if (!g_active) GAME(r = ((FnUiDraw)A(G.fnUiDraw))()); return r; }   // active: skip one frame, no classic menu flash
    if (!g_perf) { const int r = HookUiDrawImpl(); DrawModuleCurtain(); return r; }
    const double t0 = NowUs(); g_gameUs = 0;
    const int r = HookUiDrawImpl();
    DrawModuleCurtain();
    const double own = g_frameOwnUs + (NowUs() - t0 - g_gameUs);
    g_pfFrame.add(own); g_frameOwnUs = 0;
    if (own > 15000 && g_mkCount > 1) {   // a spike: which step took the time (game calls included in the steps)
        char b[512]; int o = snprintf(b, sizeof b, "spike: %.1f ms own time on page %s:", own / 1000, g_lastPage.c_str());
        for (int i = 1; i < g_mkCount && o < (int)sizeof b - 40; i++) {
            const double d = g_mk[i] - g_mk[i - 1];
            if (d > 500) o += snprintf(b + o, sizeof b - o, " %s %.1f ms", g_mkN[i], d / 1000);
        }
        Log("%s", b);
    }
    PerfReport();
    return r;
}

// ---------------------------------------------------------------------------
// Patching the two CALL sites
// ---------------------------------------------------------------------------
static uint8_t* AllocNear(uintptr_t target) {
    SYSTEM_INFO si; GetSystemInfo(&si);
    uintptr_t gran = si.dwAllocationGranularity;
    for (uintptr_t d = gran; d < 0x70000000; d += gran) {
        for (int sgn = 0; sgn < 2; sgn++) {
            uintptr_t a = sgn ? target + d : target - d;
            a &= ~(gran - 1);
            void* p = VirtualAlloc((void*)a, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
            if (p) return (uint8_t*)p;
        }
    }
    return nullptr;
}

static bool WriteCall(uint32_t siteRva, const uint8_t* expect, uint8_t* tramp, void* dest) {
    uint8_t* site = (uint8_t*)A(siteRva);
    if (memcmp(site, expect, 5) != 0) return false;
    // Trampoline: jmp qword ptr [rip+0] ; dq dest
    tramp[0] = 0xFF; tramp[1] = 0x25; *(uint32_t*)(tramp + 2) = 0; *(void**)(tramp + 6) = dest;
    int64_t rel = (int64_t)(intptr_t)tramp - (int64_t)(intptr_t)(site + 5);
    if (rel > INT32_MAX || rel < INT32_MIN) return false;
    DWORD old;
    VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old);
    int32_t r32 = (int32_t)rel;
    memcpy(site + 1, &r32, 4);
    VirtualProtect(site, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, 5);
    return true;
}

static void RestoreCall(uint32_t siteRva, const uint8_t* orig) {
    uint8_t* site = (uint8_t*)A(siteRva);
    DWORD old;
    VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old);
    memcpy(site, orig, 5);
    VirtualProtect(site, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, 5);
}

static bool CheckVersion() {
    auto dos = (IMAGE_DOS_HEADER*)g_base;
    auto nt = (IMAGE_NT_HEADERS64*)(g_base + dos->e_lfanew);
    Log("EXE: SizeOfImage=0x%lx CheckSum=0x%lx TimeStamp=0x%lx",
        (unsigned long)nt->OptionalHeader.SizeOfImage, (unsigned long)nt->OptionalHeader.CheckSum,
        (unsigned long)nt->FileHeader.TimeDateStamp);
    bool ok = sig::Resolve(g_base, G);
    for (auto& n : G.notes) Log("Signature scan: %s", n.c_str());
    Log("Signature scan: %s", sig::Describe(G).c_str());
    Log("Signature scan %s", ok ? "complete -> plugin active" : "INCOMPLETE -> plugin stays passive, game runs normally");
    {   // a loose "ui" folder next to ui.pkz: the game takes loose files first - an old or broken one changes / hides the game's own
        // menu (classic interface empty, issue #9). Only noted in the log (it may be a mod on purpose).
        wchar_t exe[MAX_PATH] = L""; GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::wstring dir = exe; dir = dir.substr(0, dir.find_last_of(L"\\/"));
        const DWORD a = GetFileAttributesW((dir + L"\\ui").c_str());
        if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) && GetFileAttributesW((dir + L"\\ui.pkz").c_str()) != INVALID_FILE_ATTRIBUTES)
            Log("NOTE: a loose folder 'ui' lies next to ui.pkz in the game folder - the game uses its files instead of ui.pkz (the classic "
                "interface may look different or stay empty)");
    }
    return ok;
}

// Version badge (Ctrl+V): the engine draws the game version bottom right from a texture made once at start, so its
// text cannot be extended. The plugin finds the game's switch for it and shows the extended badge itself on the HTML
// pages: "<game version> - <registered plugins with version> - MXB-UI x.y.z" (registered = mxbui_plugin_api.h).
// Code of the Ctrl+V check: mov edx,0x2F (DIK_V) ... mov edx,[flag]; xor edx,1; mov [flag],edx.
static volatile int* g_badgeFlag = nullptr;
static std::string g_gameVersion;

// ---- MXB TrackTalk in the chat (module "Chat"): while on a server, its connection as an own blue line - only on this PC.
// TrackTalk_State (tracktalk_api.h) once a second: "off" | "connecting" | "connected".
static void TrackTalkNotes() {
    static ULONGLONG next = 0; static std::string was, said; static bool inEvent = false;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return;
    next = now + 1000;
    if (!racedata::g_have || !modhost::chatOn() || !g_pageReady) { if (inEvent) { inEvent = false; was.clear(); said.clear(); } return; }
    typedef int (*FnState)(char*, int);
    static FnState fn = nullptr;
    if (!fn) { HMODULE m = GetModuleHandleW(L"mxb_tracktalk.dlo"); if (m) fn = (FnState)(void*)GetProcAddress(m, "TrackTalk_State"); }
    if (!fn) return;
    std::string buf(8192, '\0');
    const int n = fn(&buf[0], (int)buf.size());
    if (n <= 0) return;
    buf.resize((size_t)n);
    std::string conn;
    { const size_t a = buf.find("\"conn\":\""); if (a != std::string::npos) { const size_t e = buf.find('"', a + 8); if (e != std::string::npos) conn = buf.substr(a + 8, e - a - 8); } }
    if (conn.empty() || conn == was) return;
    const bool first = !inEvent; inEvent = true;
    // ("off" + "enabled":false = the rider switched TrackTalk off: no "connection lost", nothing reconnects)
    const bool switchedOff = buf.find("\"enabled\":false") != std::string::npos;
    const char* text = conn == "connecting" ? "TrackTalk: connecting ..." : conn == "connected" ? "TrackTalk: connected" :
                       switchedOff ? "TrackTalk: off" : (was == "connected" ? "TrackTalk: connection lost - reconnecting ..." : nullptr);
    if (conn == "off" && was.empty()) text = nullptr;
    was = conn;
    // (the same note twice in a row - "connecting ..." again after a short other state - says nothing new: reported, two lines)
    if (!text || said == text) return;
    said = text;
    std::wstring j = L"{\"type\":\"chatnote\"" + std::wstring(first ? L",\"reset\":true" : L"") + L",\"text\":"; JsonStr(j, text, 200); j += L"}";
    PostJs(j.c_str());
    Log("TrackTalk note: %s", text);
}
// ---- "Report a problem" (report.h / report.js): the window opens on every page; the report is built on a worker thread
static std::string ReportWhere(std::string& dialogs) {
    dialogs.clear(); std::string top;
    const int n = StackCount();
    for (int i = 0; i < n; i++) {
        StackEntry e = StackAt(i); uintptr_t d = e.visible ? DlgPtr(e.handle) : 0;
        if (!d) continue;
        const char* nm = (const char*)(d + 8);
        if (!dialogs.empty()) dialogs += ", ";
        dialogs += nm; top = nm;
    }
    return g_lastPage + (top.empty() ? "" : " (" + top + ")");
}
// ---- "My Reports" (web/myreports.js): the mailbox - the replies to the player's own reports. Settings (settings.ini [htmlui]):
// report_mailbox 1/0 (default 1: the key goes with every report and the plugin asks for replies), report_inbox <64 hex> (made at the
// first report), report_seen <highest comment id the player has seen>, report_contact 1/0 + report_discord (the contact block of the
// report window). Nothing here runs on the game thread except reading / writing these few values; the service is asked in report.h's thread.
static std::string g_mbKey; static bool g_mbOn = true, g_mbCfgSent = false, g_mbWantMine = false, g_mbWantPublic = false, g_mbPolled = false;
static ULONGLONG g_mbReadyAt = 0, g_mbNextAt = 0, g_mbLastAsk = 0;
static std::wstring UserStr(const wchar_t* key, const wchar_t* def) {
    wchar_t v[512] = {}; if (!g_userIni.empty()) GetPrivateProfileStringW(L"htmlui", key, def, v, 512, g_userIni.c_str()); else wcscpy_s(v, def);
    return v;
}
static bool UserOn(const wchar_t* key, bool def) { return GetPrivateProfileIntW(L"htmlui", key, def ? 1 : 0, g_userIni.empty() ? L"" : g_userIni.c_str()) != 0; }
// the key of this PC (64 hex characters); made at the first report (create), empty when the mailbox is switched off
static std::string ReportBoxKey(bool create) {
    if (!g_mbCfgSent) g_mbOn = UserOn(L"report_mailbox", true);   // (a crash report at the start comes before the page's settings: the player's choice counts from the first moment)
    if (!g_mbOn) return "";
    if (g_mbKey.empty()) {
        const std::string k = W2U(UserStr(L"report_inbox", L""));
        bool hex = k.size() == 64; for (char c : k) if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) hex = false;
        if (hex) g_mbKey = k;
        else if (create) { const std::string n = report::NewKey(); if (n.size() == 64 && WriteUserSetting(L"report_inbox", U2W(n).c_str())) { g_mbKey = n; Log("reports: mailbox key made"); } }
    }
    return g_mbKey;
}
// the name and the GUID that go along when the player ticks "send my name and GUID" (the Steam name, else the game profile; the GUID
// "FF" + SteamID64 in hex - standalone has none)
static std::string ReportOwnName() {
    if (betterchat::Steam()) {
        typedef const char* (__cdecl* FnMyName)(void*);
        auto own = (FnMyName)GetProcAddress(GetModuleHandleW(L"steam_api64.dll"), "SteamAPI_ISteamFriends_GetPersonaName");
        const char* pn = own ? own(betterchat::s_friends) : nullptr;
        if (pn && *pn) return pn;
    }
    if (!g_userIni.empty()) {
        const std::wstring ui = g_userIni.substr(0, g_userIni.find_last_of(L"\\/")), save = ui.substr(0, ui.find_last_of(L"\\/"));
        wchar_t prof[128] = {}; GetPrivateProfileStringW(L"profile", L"lastprofile", L"", prof, 128, (save + L"\\global.ini").c_str());
        if (prof[0]) return W2U(prof);
    }
    return "";
}
static std::string ReportOwnGuid() { char t[40] = ""; if (betterchat::g_ownSid) snprintf(t, sizeof t, "FF%016llX", (unsigned long long)betterchat::g_ownSid); return t; }
static void MailboxCfg() {   // to the page: the settings of the mailbox
    std::wstring seen = UserStr(L"report_seen", L"0"); for (auto& c : seen) if (c < L'0' || c > L'9') c = L'0';
    if (seen.size() > 15) seen = L"0";
    PostJs((L"{\"type\":\"reports\",\"cfg\":{\"on\":" + std::wstring(g_mbOn ? L"true" : L"false") + L",\"has\":" + (ReportBoxKey(false).empty() ? L"false" : L"true") + L",\"seen\":" + seen + L"}}").c_str());
}
static void ReportMailboxStep() {
    if (!g_pageReady) { g_mbReadyAt = 0; g_mbCfgSent = false; return; }
    const ULONGLONG now = GetTickCount64();
    if (!g_mbCfgSent) {   // a little after the page is ready: the settings to the page, the first look at the replies
        if (!g_mbReadyAt) g_mbReadyAt = now;
        if (now - g_mbReadyAt < 3000) return;
        g_mbCfgSent = true; g_mbOn = UserOn(L"report_mailbox", true); MailboxCfg();
        if (g_mbOn && !ReportBoxKey(false).empty()) g_mbNextAt = now + 12000;
    }
    if (report::s_sentOk.exchange(false) && g_mbOn) { g_mbWantMine = true; g_mbNextAt = 0; report::s_mbLastOpen = true; }   // (a report was just sent: it appears in "My Reports")
    if (g_mbNextAt && now >= g_mbNextAt) {   // every 30 minutes, but only while a report is open (nothing to wait for otherwise)
        g_mbNextAt = now + 30 * 60 * 1000;
        if (g_mbOn && (!g_mbPolled || report::s_mbLastOpen)) g_mbWantMine = true;
    }
    if (!(g_mbWantMine || g_mbWantPublic) || report::s_mbState != 0 || now - g_mbLastAsk < 1500) return;
    std::wstring url = g_reportUrlCfg; if (!url.empty() && url.back() != L'/') url += L'/';
    if (g_mbWantMine) {
        const std::string key = g_mbOn ? ReportBoxKey(false) : "";
        if (key.empty()) { g_mbWantMine = false; PostJs(L"{\"type\":\"reports\",\"kind\":\"mine\",\"ok\":true,\"status\":200,\"data\":{\"ok\":true,\"reports\":[]}}"); return; }   // (no key: nothing sent, nothing to ask)
        if (report::MbStart(false, url, key)) { g_mbWantMine = false; g_mbPolled = true; g_mbLastAsk = now; }
    } else if (report::MbStart(true, url, "")) { g_mbWantPublic = false; g_mbLastAsk = now; }
}
// from myreports.js: "mine" | "public" (read now) | "seen\t<comment id>" | "enable\t0|1"
static void ReportsMessage(const std::string& m) {
    if (m == "mine") { if (!g_mbCfgSent) g_mbOn = UserOn(L"report_mailbox", true); g_mbWantMine = true; return; }
    if (m == "public") { g_mbWantPublic = true; return; }
    if (m.rfind("seen\t", 0) == 0) {
        const std::string v = m.substr(5); bool ok = !v.empty() && v.size() <= 15; for (char c : v) if (c < '0' || c > '9') ok = false;
        if (ok) WriteUserSetting(L"report_seen", U2W(v).c_str());
        return;
    }
    if (m.rfind("enable\t", 0) == 0) {
        g_mbOn = m.size() > 7 && m[7] == '1';
        WriteUserSetting(L"report_mailbox", g_mbOn ? L"1" : L"0");
        Log("reports: mailbox %s", g_mbOn ? "on" : "off");
        if (g_mbOn && !ReportBoxKey(false).empty()) g_mbWantMine = true;
        MailboxCfg();
    }
}
static bool g_reportOpening = false, g_reportInbox = false; static ULONGLONG g_reportOpenAt = 0;   // (g_reportInbox: only the "My Reports" view - no screenshot of the game)
// the report window opens once the screenshot no longer needs the screen as it is (the game image and the HTML layer taken)
static bool g_reportShotSaid = false;   // the page knows the picture is there
static std::string g_reportShotWhere;
static void ReportOpenStep() {
    // (a picture that was finished only after the window opened - the HTML layer's capture can take a while: offered then)
    if (!g_reportOpening && report::g_open && !g_reportInbox && !g_reportShotSaid && reportshot::Ready()) {
        g_reportShotSaid = true;
        PostJs(L"{\"type\":\"report\",\"shot\":true}");
        Log("report: screenshot ready after the window opened");
    }
    if (!g_reportOpening || !report::g_open) return;
    const int st = g_reportInbox ? 0 : (int)reportshot::s_stage;
    if (st >= 1 && st <= 3 && GetTickCount64() - g_reportOpenAt < 3000) return;
    g_reportOpening = false;
    g_reportShotSaid = st >= 4 && st <= 5;
    std::string dialogs; const std::string where = ReportWhere(dialogs);
    g_reportShotWhere = where;   // (where the player was when the screenshot was taken: the report is sent later, perhaps from another page)
    std::wstring j = L"{\"type\":\"report\",\"open\":true,\"where\":"; JsonStr(j, where.c_str(), 200); j += L",\"url\":";
    JsonStr(j, W2U(report::g_url).c_str(), 300);
    j += st >= 4 && st <= 5 ? L",\"shot\":true" : L",\"shot\":false";
    if (g_reportInbox) j += L",\"view\":\"mine\"";
    j += L",\"contact\":{\"on\":" + std::wstring(UserOn(L"report_contact", false) ? L"true" : L"false") + L",\"name\":"; JsonStr(j, ReportOwnName().c_str(), 80);
    j += L",\"guid\":"; JsonStr(j, ReportOwnGuid().c_str(), 40); j += L",\"discord\":"; JsonStr(j, W2U(UserStr(L"report_discord", L"")).c_str(), 80);
    j += L"},\"mailbox\":" + std::wstring(g_mbOn ? L"true" : L"false") + L"}";
    PostJs(j.c_str());
    g_stateBurst = 10;
    Log("report window opened (%s, screenshot %s, stage %d)", where.c_str(), st >= 4 && st <= 5 ? "taken" : "not available", st);
}
static void ReportOpen(bool open, bool inboxOnly) {
    report::g_url = g_reportUrlCfg;
    if (open == report::g_open) return;
    report::g_open = open;
    g_reportInbox = open && inboxOnly;
    if (open) {
        // first the screenshot of the game as it is now (reportshot.h) - the window opens once the picture is taken (at most 1.5 s);
        // the "My Reports" view (the bell) needs none
        if (!inboxOnly && reportshot::s_stage != 4) reportshot::Request();
        if (!inboxOnly) glcap::requestDiag();   // (the log then holds the window / Dirtworks state of this very moment)
        g_reportOpening = true; g_reportOpenAt = GetTickCount64();
        ReportOpenStep();
    } else {
        g_reportOpening = false;
        if (reportshot::s_stage != 4) reportshot::Drop();   // (a picture still being put together: dropped with the next report)
        PostJs(L"{\"type\":\"report\",\"open\":false}");
        if (g_hwnd) SetFocus(g_hwnd);   // (the keyboard back to the game)
        Log("report window closed");
    }
}
// the parts of a report that do not depend on what the player wrote (also the crash report, crash.h): where, versions, Windows,
// and every name to replace
static void ReportFill(report::Job* j) {
    j->page = ReportWhere(j->dialogs);
    j->game = g_gameVersion; j->theme = W2U(g_theme); j->url = report::g_url; j->logFile = report::g_logFile;
    j->edition = GetModuleHandleW(L"steam_api64.dll") ? "steam" : "standalone";
    j->inbox = ReportBoxKey(true);   // (the mailbox key goes with every report, also a crash report - empty when the player switched the mailbox off)
    {   // Windows version (RtlGetVersion: the real one)
        typedef LONG (WINAPI* FnRtlGetVersion)(OSVERSIONINFOW*);
        auto rgv = (FnRtlGetVersion)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
        OSVERSIONINFOW v = {}; v.dwOSVersionInfoSize = sizeof v;
        if (rgv && rgv(&v) == 0) { char b2[64]; snprintf(b2, sizeof b2, "Windows %lu.%lu.%lu", v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber); j->windows = b2; }
    }
    // everything that names the player or other people (replaced in the report)
    {
        wchar_t u[256] = {}; DWORD n = 256; if (GetUserNameW(u, &n)) j->names.push_back(W2U(u));
        wchar_t c[256] = {}; n = 256; if (GetComputerNameW(c, &n)) j->names.push_back(W2U(c));
        if (!g_userIni.empty()) {   // the game's profile name: <save path>\global.ini [profile] lastprofile
            const std::wstring ui = g_userIni.substr(0, g_userIni.find_last_of(L"\\/")), save = ui.substr(0, ui.find_last_of(L"\\/"));
            wchar_t prof[128] = {}; GetPrivateProfileStringW(L"profile", L"lastprofile", L"", prof, 128, (save + L"\\global.ini").c_str());
            if (prof[0]) j->names.push_back(W2U(prof));
        }
        if (betterchat::Steam()) {
            typedef const char* (__cdecl* FnMyName)(void*);
            auto own = (FnMyName)GetProcAddress(GetModuleHandleW(L"steam_api64.dll"), "SteamAPI_ISteamFriends_GetPersonaName");
            const char* pn = own ? own(betterchat::s_friends) : nullptr;
            if (pn && *pn) j->names.push_back(pn);
        }
        for (const auto& r : betterchat::g_riders) { j->names.push_back(r.name); j->names.push_back(r.persona); }
        for (const auto& kv : racedata::g_riders) j->names.push_back(kv.second.name);
        // the longest first (a name inside another name)
        std::sort(j->names.begin(), j->names.end(), [](const std::string& x, const std::string& y) { return x.size() > y.size(); });
    }
}
// from report.js: "close" | "open" | "preview\t<category>\t<screenshot 0/1>\t<contact 0/1>\t<discord>\t<text>" | "send\t..." (the same)
static void ReportMessage(const std::string& m) {
    if (m == "close") { ReportOpen(false); return; }
    if (m == "open") { ReportOpen(true); return; }   // (the button on the settings page "Menus")
    if (m == "open	mine") { ReportOpen(true, true); return; }   // (the bell of the main menu: the replies to my reports)
    const bool send = m.rfind("send\t", 0) == 0;
    if (!send && m.rfind("preview\t", 0) != 0) return;
    // the fields are separated by tabs; the text (last) may hold more of them
    std::string f[5]; size_t at = 0;
    for (int k = 0; k < 5; k++) { const size_t t = k < 4 ? m.find('\t', at) : std::string::npos; f[k] = m.substr(at, t == std::string::npos ? std::string::npos : t - at); if (t == std::string::npos) { at = m.size(); for (int q = k + 1; q < 5; q++) f[q].clear(); break; } at = t + 1; }
    // f[0] send|preview, f[1] categories, f[2] screenshot, f[3] contact flag, f[4] discord + "\t" + text
    const size_t td = f[4].find('\t');
    std::string discord = td == std::string::npos ? f[4] : f[4].substr(0, td);
    std::string text = td == std::string::npos ? std::string() : f[4].substr(td + 1);
    auto* j = new report::Job();
    j->send = send;
    j->category = f[1];
    const bool withShot = f[2] == "1", withContact = f[3] == "1";
    j->text = text.substr(0, 4000);
    {   // the private contact (nothing of it in the log): the name + GUID when ticked, the Discord name when typed
        for (auto& c : discord) if (c == '\r' || c == '\n') c = ' ';
        if (discord.size() > 64) discord.resize(64);
        j->contactDiscord = discord;
        if (withContact) { j->contactName = ReportOwnName(); j->contactGuid = ReportOwnGuid(); }
        WriteUserSetting(L"report_contact", withContact ? L"1" : L"0"); WriteUserSetting(L"report_discord", U2W(discord).c_str());
    }
    if (withShot && reportshot::Ready()) { j->screenshot = reportshot::s_jpeg; j->shotW = reportshot::s_w; j->shotH = reportshot::s_h; }
    const std::string shotWhere = g_reportShotWhere;
    if (!j->screenshot.empty() && TestMode()) {   // (tests: the picture as a file in the data folder)
        FILE* sf = _wfopen((g_dataDir + L"report-shot.jpg").c_str(), L"wb"); if (sf) { fwrite(j->screenshot.data(), 1, j->screenshot.size(), sf); fclose(sf); }
    }
    {   // one or more categories, comma-separated ("input,menu"): each must be known
        bool ok = !j->category.empty(); size_t from = 0;
        while (ok && from <= j->category.size()) {
            size_t to = j->category.find(',', from); if (to == std::string::npos) to = j->category.size();
            const std::string one = j->category.substr(from, to - from); bool known = false;
            for (const char* c : report::kCats) if (one == c) known = true;
            ok = known; from = to + 1;
        }
        if (!ok || j->category.size() > 120) { delete j; return; }
    }
    ReportFill(j);
    if (!j->screenshot.empty() && !shotWhere.empty() && shotWhere != j->page) j->page += " (screenshot taken at: " + shotWhere + ")";
    Log("report: %s (%s)", send ? "sending" : "preview", j->category.c_str());
    report::Start(j);
}
// ---- crash reports (crash.h): at the start, in the main menu - the note of the last crash, if MXB-UI / TrackTalk took part
static int g_crashStage = 0;            // 0 not looked yet, 1 the question is shown, 2 done
static crash::Pending g_crashNote;
static bool g_crashAsk = false;          // the dialog asks about a report (else: only the hint, OK)
static report::Job* CrashJob(bool send) {
    auto* j = new report::Job();
    ReportFill(j);
    j->send = send; j->quiet = true; j->category = "crash"; j->url = g_reportUrlCfg;
    j->logFile = g_dataDir + L"htmlui.prev.log";   // (the session that crashed)
    j->page = "(after a crash, at the next start)"; j->dialogs.clear();
    j->text = std::string(g_crashNote.ours ? "Crash report (sent by MXB-UI after the game crashed; MXB-UI or MXB TrackTalk took part)"
                                           : "Crash report (sent by MXB-UI after the game crashed; MXB-UI and MXB TrackTalk did not take part)") + "\n\n" + g_crashNote.note;
    if (j->text.size() > 3900) j->text.resize(3900);
    return j;
}
static void CrashSend() {
    Log("crash: sending the report of the last crash (%s)", g_crashNote.at.c_str());
    report::Start(CrashJob(true));
    crash::Forget();
}
static void CrashStep() {
    if (g_crashStage || !g_coreFresh || !g_pageReady || g_lastPage != "home/main_menu") return;
    g_crashStage = 2;
    g_crashNote = crash::ReadPending();
    if (!g_crashNote.have) return;
    // a pattern MXB Runtime Fixes fixes (crash.h kKnown): the dialog adds a hint - when the fixes are not installed or that fix is switched off
    const crash::Known* known = crash::Match(g_crashNote.note);
    if (known && !strcmp(known->id, "crash_trainer_cleanup") &&
        crash::HasPlugin(g_crashNote.note, "mxbfix.dlo") && crash::HasPlugin(g_crashNote.note, "mxb_fixes.dlo"))
        Log("crash: #45 pattern with both MXBFix and Runtime Fixes loaded, trainer cleanup may have been skipped");
    const crash::Fix fxState = known ? crash::FixState(g_pluginDir, known->id) : crash::Fix::On;
    std::string hint;
    if (known && fxState != crash::Fix::On) {
        hint = "{\"title\":"; report::JsonEsc(hint, known->title); hint += ",\"issue\":"; report::JsonEsc(hint, known->issue);
        hint += fxState == crash::Fix::Missing ? ",\"installed\":false}" : ",\"installed\":true}";
        Log("crash: the last crash (%s) is a known pattern (%s, MXB-UI issue %s) - MXB Runtime Fixes %s", g_crashNote.at.c_str(), known->id, known->issue, fxState == crash::Fix::Missing ? "is not installed" : "has that fix switched off");
    } else if (known) Log("crash: the last crash (%s) matches %s, currently enabled in configuration, previous protection unverified", g_crashNote.at.c_str(), known->id);
    const int mode = modhost::crashReports();
    // MXB-UI / TrackTalk took part: ask (default), send automatically (setting) or off. A crash of the game alone can be sent too (so it can be
    // collected and fixed in MXB Runtime Fixes): it is always ASKED (never sent automatically - the automatic setting is for MXB-UI's own crashes), unless reports are off
    const bool ask = mode == 0 || (!g_crashNote.ours && mode == 1);
    if (g_crashNote.ours && mode == 1) CrashSend();   // (the report goes out; the hint, if any, is shown below)
    else if (mode == 2) Log("crash: the last crash (%s) - crash reports are off", g_crashNote.at.c_str());
    if (!ask && hint.empty()) { if (!(g_crashNote.ours && mode == 1)) crash::Forget(); return; }
    std::string m = "{\"type\":\"crash\",\"ask\":" + std::string(ask ? "true" : "false") + ",\"ours\":" + std::string(g_crashNote.ours ? "true" : "false") + ",\"at\":"; report::JsonEsc(m, g_crashNote.at);
    if (ask) {
        std::unique_ptr<report::Job> j(CrashJob(false));   // the question shows what would be sent
        std::string readable; report::BuildPayload(*j, readable);
        m += ",\"readable\":"; report::JsonEsc(m, readable.size() > 60000 ? readable.substr(0, 60000) + "\n..." : readable);
    }
    if (!hint.empty()) m += ",\"hint\":" + hint;
    m += "}";
    PostJs(U2W(m).c_str());
    g_crashStage = 1; g_crashAsk = ask;
    Log("crash: the last crash (%s, MXB-UI / TrackTalk %s) - %s", g_crashNote.at.c_str(), g_crashNote.ours ? "took part" : "did not take part", ask ? "asking whether to send a report" : "showing the hint (nothing to send)");
}
static void CrashAnswer(const std::string& a) {
    if (g_crashStage != 1) return;
    if (a == "get") { detached::Open(L"https://github.com/dmkrtz/mxb-runtime-fixes/releases"); Log("crash: Runtime Fixes download page opened - the question is closed, nothing is sent"); }   // (like "no": the dialog closes; the page shows the install help)
    g_crashStage = 2;
    if (!g_crashAsk) { crash::Forget(); return; }   // (a hint only: OK)
    if (a == "always") { modhost::setCrashReports(1); Log("crash: reports are sent automatically from now on"); }
    if (a == "send" || a == "always") CrashSend();
    else { Log("crash: not sent (the player said no)"); crash::Forget(); }
}static void FindBadge() {
    auto dos = (IMAGE_DOS_HEADER*)g_base; auto nt = (IMAGE_NT_HEADERS64*)(g_base + dos->e_lfanew);
    const uint8_t* img = (const uint8_t*)g_base; size_t size = nt->OptionalHeader.SizeOfImage;
    IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    for (int si = 0; si < nt->FileHeader.NumberOfSections && !g_badgeFlag; si++) {
        if (!(sec[si].Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        size_t a = sec[si].VirtualAddress, e = a + sec[si].Misc.VirtualSize;
        for (size_t i = a; i + 90 < e && !g_badgeFlag; i++) {
            if (!(img[i] == 0xBA && img[i+1] == 0x2F && !img[i+2] && !img[i+3] && !img[i+4])) continue;
            for (size_t j = i; j < i + 80; j++)
                if (img[j] == 0x8B && img[j+1] == 0x15 && img[j+6] == 0x83 && img[j+7] == 0xF2 && img[j+8] == 0x01 && img[j+9] == 0x89 && img[j+10] == 0x15) {
                    int32_t d; memcpy(&d, img + j + 2, 4); size_t flag = j + 6 + d;
                    if (flag + 4 <= size) g_badgeFlag = (volatile int*)(g_base + flag);
                    break;
                }
        }
    }
    // the game version: the string after "mxbikes.ico" in the constant data
    static const char ico[] = "mxbikes.ico";
    for (size_t i = 0; i + 64 < size; i++) {
        if (img[i] != 'm' || memcmp(img + i, ico, sizeof ico) != 0) continue;
        size_t k = i + sizeof ico; while (k < i + 32 && !img[k]) k++;
        std::string v; while (k < size && img[k] >= 0x20 && img[k] < 0x7F && v.size() < 24) v += (char)img[k++];
        if (!v.empty() && v.size() < 24) g_gameVersion = v;
        break;
    }
    Log("Version badge: switch %s, game version \"%s\"", g_badgeFlag ? "found" : "not found", g_gameVersion.c_str());
}
// The game hands the switch to the engine every frame (API command 0x13), the engine then draws its small text.
// On HTML pages the plugin keeps the switch at 0 (the engine draws nothing there) and remembers the player's Ctrl+V
// itself; the page shows the extended badge in the bottom bar instead. Riding / classic UI: the switch goes back to
// the player's state, the game's own badge works as before.
static int g_badgeOn = -1;   // the player's state (Ctrl+V), -1 = not read yet
static void BadgeRestore() { if (g_badgeFlag && g_badgeOn >= 0) *g_badgeFlag = g_badgeOn; }
static void BadgeFrame() {   // every frame
    static int lastOn = -1; static std::string lastText; static ULONGLONG nextText = 0; static bool htmlWas = false;
    if (!g_badgeFlag) return;
    const bool html = g_active && g_pageReady;
    int f = *g_badgeFlag ? 1 : 0;
    if (g_badgeOn < 0) g_badgeOn = f;
    if (html) {
        if (!htmlWas) g_badgeOn = f;          // coming from the game's own UI: take its state
        else if (f && !g_pageKbd) g_badgeOn ^= 1;   // the switch moved although we hold it at 0: the player pressed Ctrl+V (in a text field it is paste)
        *g_badgeFlag = 0;
    } else if (htmlWas) *g_badgeFlag = g_badgeOn;   // back to the game: its own badge as the player set it
    htmlWas = html;
    if (!html) { lastOn = -1; return; }
    std::string text = lastText;
    if (g_badgeOn && GetTickCount64() >= nextText) {   // plugins can register later: look again every 2 s while shown
        nextText = GetTickCount64() + 2000;
        char pl[1024] = ""; if (g_hostp && g_hostp->ExtVersions) g_hostp->ExtVersions(pl, sizeof pl);
        // (MXB-UI is in the plugins' list itself - it registers its own settings: not a second time at the end)
        const bool listed = strstr(pl, "MXB-UI ") != nullptr;
        text = (g_gameVersion.empty() ? std::string("MX Bikes") : g_gameVersion) + (pl[0] ? std::string(" - ") + pl : std::string()) + (listed ? std::string() : std::string(" - MXB-UI ") + MXBUI_VERSION);
    }
    if (g_badgeOn == lastOn && text == lastText) return;
    lastOn = g_badgeOn; lastText = text;
    std::wstring js = L"{\"type\":\"badge\",\"on\":" + std::to_wstring(g_badgeOn) + L",\"text\":\"";
    for (wchar_t c : U2W(text)) { if (c == L'"' || c == L'\\') js += L'\\'; if (c >= 0x20) js += c; }
    js += L"\"}";
    PostJs(js.c_str());
}

static void Install() {
    if (!CheckVersion()) return;
    FindBadge();
    g_tramp = AllocNear(g_base);
    if (!g_tramp) { Log("no memory within jump range"); return; }
    bool a = WriteCall(G.callUiInput, G.origInput, g_tramp, (void*)&HookUiInput);
    bool b = a && WriteCall(G.callUiDraw, G.origDraw, g_tramp + 16, (void*)&HookUiDraw);
    if (!a || !b) {
        if (a) RestoreCall(G.callUiInput, G.origInput);
        Log("Patch failed");
        return;
    }
    g_patched = true;
    Log("Hooks installed (trampoline at %p)", (void*)g_tramp);
}

static void Uninstall() {
    UnhookGameXInput(); UnhookGamePeek();
    if (g_patched) {
        RestoreCall(G.callUiInput, G.origInput);
        RestoreCall(G.callUiDraw, G.origDraw);
        g_patched = false;
        Log("Hooks removed, original bytes restored");
    }
    TeardownWebView();
}
// ---------------------------------------------------------------------------
// Core interface (host.h): the loader (plugins\mxb_htmlui.dlo) is what the game loads; it starts and stops this core
// and can replace it while the game runs. Stop undoes everything; the module itself stays loaded.
// ---------------------------------------------------------------------------
static void LoaderLog(const char* line) { Log("%s", line); }

extern "C" {
__declspec(dllexport) const char* MXBUICore_Version() { return MXBUI_VERSION; }

// 0 = running; otherwise passive (dedicated server, signature scan failed) - the game runs normally either way
__declspec(dllexport) int MXBUICore_Start(const MXBUI_Host* host) {
    if (!host || host->size < MXBUI_HOST_SIZE_V1 || host->version != MXBUI_HOST_VERSION) return -1;   // (an older loader has a shorter table: no interface switch of the plugin API then)
    g_hostp = host;
    crash::loaderVersion = host->loaderVersion;
    const char* savePath = host->savePath;
    online::SetSavePath(savePath);
    if (savePath && *savePath) {   // the player's choices: <save path>\mxb-ui\settings.ini
        int n = MultiByteToWideChar(CP_ACP, 0, savePath, -1, nullptr, 0);
        std::wstring sp(n > 0 ? n - 1 : 0, L'\0'); if (n > 1) MultiByteToWideChar(CP_ACP, 0, savePath, -1, &sp[0], n);
        if (!sp.empty() && sp.back() != L'\\' && sp.back() != L'/') sp += L'\\';
        g_userIni = sp + L"mxb-ui\\settings.ini";
    }
    g_base = (uintptr_t)GetModuleHandleW(nullptr);
    g_pluginDir = host->pluginDir;
    g_assetDir = host->installDir;   // htmlui.ini, WebView2Loader.dll (like MXBMRP3's mxbmrp3_data)
    g_coreDir = host->coreDir;       // the installation or an installed update
    g_webDir = g_coreDir + L"web\\";
    PWSTR la = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &la))) {
        g_dataDir = std::wstring(la) + L"\\MXBikesHtmlUI\\";
        CoTaskMemFree(la);
        CreateDirectoryW(g_dataDir.c_str(), nullptr);
        // after a reload the log goes on; separate file per instance if another instance is already logging
        const wchar_t* mode = host->reloaded ? L"a" : L"w";
        report::g_logFile = g_dataDir + L"htmlui.log";
        // a new game start: the last session's log is kept (a crash report sends the log of the session that crashed)
        if (!host->reloaded) MoveFileExW(report::g_logFile.c_str(), (g_dataDir + L"htmlui.prev.log").c_str(), MOVEFILE_REPLACE_EXISTING);
        g_coreFresh = !host->reloaded;
        g_log = _wfsopen(report::g_logFile.c_str(), mode, _SH_DENYWR);
        if (!g_log) { report::g_logFile = g_dataDir + L"htmlui-" + std::to_wstring(GetCurrentProcessId()) + L".log"; g_log = _wfsopen(report::g_logFile.c_str(), mode, _SH_DENYWR); }
    }
    Log("MXB-UI %s %s, plugin folder %s, core from %s", MXBUI_VERSION, host->reloaded ? "reloaded" : "started",
        W2U(g_pluginDir).c_str(), W2U(g_coreDir).c_str());
    host->SetLogger(LoaderLog);
    LoadConfig();
    if (HostHasApi4()) g_hostp->SettingsKey(g_cfg.floatVk);   // (plugin API 4: GetSettingsKey)
    {   // dedicated server has no UI -> plugin stays passive
        std::wstring cl = GetCommandLineW();
        for (auto& ch : cl) ch = towlower(ch);
        if (cl.find(L"-dedicated") != std::wstring::npos) { Log("Dedicated server detected -> plugin stays passive"); return 1; }
    }
    {   // the web folder must be writable: the game's graphics are made into web\img. An installation in a protected folder (Program Files,
        // a player without administrator rights) is not - then the page runs from a copy of the web files in the player's own data folder
        // (like an update does), and the installation's themes folder is still the one the player puts his own themes into.
        const std::wstring probe = g_webDir + L".write-test-" + std::to_wstring(GetCurrentProcessId());
        FILE* wt = _wfopen(probe.c_str(), L"wb");
        if (wt) { fclose(wt); DeleteFileW(probe.c_str()); }
        else {
            const std::wstring user = g_dataDir + L"web\\" + U2W(MXBUI_VERSION) + L"\\", mark = user + L".copied";
            {   // (every start: only files that are newer than the copy are copied - a changed installation, a development build)
                const ULONGLONG t0 = GetTickCount64();
                const bool first = GetFileAttributesW(mark.c_str()) == INVALID_FILE_ATTRIBUTES;
                CreateDirectoryW((g_dataDir + L"web").c_str(), nullptr);
                CopyTree(g_webDir, user, false);
                if (first) {
                    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((user + L"themes\\*").c_str(), &fd);   // (every copied theme is the installation's: kept in step by SyncThemes)
                    if (h != INVALID_HANDLE_VALUE) { do { std::wstring n = fd.cFileName; if (n == L"." || n == L".." || !(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
                        FILE* m = _wfopen((user + L"themes\\" + n + L"\\.from-installation").c_str(), L"wb"); if (m) fclose(m); } while (FindNextFileW(h, &fd)); FindClose(h); }
                    FILE* mf = _wfopen(mark.c_str(), L"wb"); if (mf) fclose(mf);
                    // the copies of older versions are no longer needed
                    h = FindFirstFileW((g_dataDir + L"web\\*").c_str(), &fd);
                    if (h != INVALID_HANDLE_VALUE) { do { std::wstring n = fd.cFileName; if (n == L"." || n == L".." || !(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
                        if (n != U2W(MXBUI_VERSION)) { std::wstring old = g_dataDir + L"web\\" + n; old.push_back(L'\0'); SHFILEOPSTRUCTW op = {}; op.wFunc = FO_DELETE; op.pFrom = old.c_str(); op.fFlags = FOF_NO_UI | FOF_SILENT | FOF_NOCONFIRMATION; SHFileOperationW(&op); } } while (FindNextFileW(h, &fd)); FindClose(h); }
                }
                Log("web folder: the installation's folder is read-only - the page runs from a copy in %s (%s, %llu ms)", W2U(user).c_str(), first ? "made" : "kept up to date", (unsigned long long)(GetTickCount64() - t0));
            }
            g_webDir = user; g_webCopy = true;
        }
    }
    {   // the game's own graphics are not shipped: made once from this game's ui.pkz (again when it changes)
        std::wstring game = g_pluginDir; while (!game.empty() && (game.back() == L'\\' || game.back() == L'/')) game.pop_back();
        const size_t cut = game.find_last_of(L"\\/");
        if (cut != std::wstring::npos) gameassets::Ensure(game.substr(0, cut + 1), g_webDir + L"img\\");
    }
    if (g_coreDir != g_assetDir || g_webCopy) SyncFromInstall();   // an update / a copy of the web files: the player's own themes
    crash::Install(g_dataDir, MXBUI_VERSION);   // (also after a reload: the previous core took its filter away at its stop)
    if (!host->reloaded) {
        crash::priorStartupFaults = crash::StartupFaults(crash::ReadPending().note);
        if (crash::priorStartupFaults >= 2) {
            // Keep HTML usable and leave the player's saved theme and graphics settings intact.
            if (crash::priorStartupFaults >= 3) {
                g_htmlMode = false;
                Log("Recovery: three early UI faults, classic menus until manual HTML toggle");
            }
            g_cfg.inFrame = 0;
            g_theme = L"mxbui-original";
            g_cfg.url = L"https://mxbui.example/index.html?theme=mxbui-original";
            Log("Recovery: two early UI faults, using the original theme and window composition for this session");
        }
    }
    g_holdUntil = GetTickCount64() + (host->reloaded ? 5000 : 20000);   // game start: no classic menu while the page loads
    Install();
    if (!g_patched) return 1;
    SteamOverlayWatch(true);
    UpdateStart();
    SwapHookInstall();
    ModStart(host->reloaded != 0);
    return 0;
}

// race data from the loader (loader 4+): stored only - it becomes JSON only while the player view is open
__declspec(dllexport) void MXBUICore_Game(int id, const void* a, int an, const void* b, int bn, int c) {
    if (g_stopped) return;
    racedata::Game(id, a, an, b, bn, c);
}
// 1 while the player types / uses an MXB-UI view on the track (chat input, TAB player view, F8 window, quick chat, report): plugins
// such as MXB TrackTalk then ignore their keys - typing "p" in the chat must not talk, "i" must not open its card. Any thread.
// After an update in the running game the old core stays loaded (stopped - late callbacks must find code). Plugins that look for
// these exports by name (MXB TrackTalk) may find the old core first: it answers "nothing" (the TrackTalk card was drawn by TrackTalk,
// the TAB view had no voice range, until the game restarted). A stopped core hands their calls to the running one.
__declspec(dllexport) int MXBUI_CoreActive() { return g_stopped ? 0 : 1; }
static HMODULE ActiveCore() {
    static std::atomic<HMODULE> cached{nullptr}; static std::atomic<ULONGLONG> at{0};
    const ULONGLONG now = GetTickCount64();
    if (cached.load() && now - at.load() < 2000) return cached.load();
    HMODULE self = nullptr, found = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&ActiveCore, &self);
    HMODULE mods[512]; DWORD need = 0;
    typedef BOOL (WINAPI* FnEnum)(HANDLE, HMODULE*, DWORD, LPDWORD);
    static FnEnum en = (FnEnum)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "K32EnumProcessModules");
    if (en && en(GetCurrentProcess(), mods, sizeof mods, &need))
        for (DWORD i = 0; i < need / sizeof(HMODULE) && i < 512 && !found; i++) {
            if (mods[i] == self) continue;
            auto f = (int (*)())(void*)GetProcAddress(mods[i], "MXBUI_CoreActive");
            if (f && f()) found = mods[i];
        }
    cached = found; at = now;
    return found;
}
static void* Running(const char* name) { HMODULE m = ActiveCore(); return m ? (void*)GetProcAddress(m, name) : nullptr; }   // (in extern "C": no template)
__declspec(dllexport) int MXBUI_KeysBusy() {
    if (g_stopped) { auto f = (int (*)())Running("MXBUI_KeysBusy"); return f ? f() : 0; }
    return g_keysBusy ? 1 : 0;
}
// other plugins' live status card (src/pluginhud.h): returns 1 when MXB-UI draws it (the plugin then draws none), 2 = draw nothing
// now (MXB-UI shows a full view over the game: TAB player view / F8 window), 0 = draw your own.
// Any thread; id [a-z0-9_-]{1,32}, json UTF-8 < 16 KB. Refresh at least every 2 s while it should be seen.
__declspec(dllexport) int MXBUI_PluginHud(const char* id, const char* json) {
    if (g_stopped) { auto f = (int (*)(const char*, const char*))Running("MXBUI_PluginHud"); return f ? f(id, json) : 0; }
    return pluginhud::Set(id, json);
}
__declspec(dllexport) void MXBUICore_Stop() {
    g_stopped = true;          // from here on the window procedure only passes messages on
    crash::Uninstall();        // the crash filter must not point into this DLL once it is unloaded
    UpdateStop();              // waits for a running download/installation
    BadgeRestore();            // the game's version badge switch back to the player's state
    ModStop();                 // optional modules: hooks off, the game's own camera / sun back
    SwapHookRemove();
    SteamOverlayWatch(false);  // steam_api must not call into a stopped core
    dipad::Shutdown();
    Uninstall();               // hooks back to the original bytes, WebView and window subclass removed
    if (g_comOk && g_comThread == GetCurrentThreadId()) { CoUninitialize(); g_comOk = false; }
    Log("core %s stopped", MXBUI_VERSION);
    CoreLogGuard guard;
    if (g_log) { fclose(g_log); g_log = nullptr; }
}
}

extern "C" BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) { g_self = h; DisableThreadLibraryCalls(h); }
    return TRUE;
}