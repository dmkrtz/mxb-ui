// Simulator for mxb_htmlui: includes the REAL plugin code (htmlui.cpp) and recreates the
// game structures the plugin reads (page stack, dialog stack, dialogs, items,
// event function, callbacks). An OpenGL window provides the "3D image".
// Flow: main menu -> click "Exit" (real mouse message) -> confirmation -> Esc -> click
// "Testing" (page change, HTML must withdraw) -> back -> toggle.
// Output: test\sim-out\result.txt, screenshots sim-*.bmp, plugin log.
#define HTMLUI_TESTHOST
#include "../src/htmlui.cpp"
#include <GL/gl.h>
#include <map>
#include <math.h>
namespace sim {   // RVAs of Standalone beta21g
static const uint32_t IMG_SIZE = 0x010C2000, FN_UI_INPUT = 0x2006E0, FN_UI_DRAW = 0x200A90, FN_DLG_PTR = 0x1F9E90, FN_POST_EVT = 0x1F9ED0,
    G_STACK_CNT = 0x57AC48, G_STACK = 0x57AC4C, G_UI_TIME = 0x57ADF8, G_GUIDE_ITEM = 0x57AEB0, G_PAGE_CTX_CNT = 0x4CF754,
    G_PAGE_CTX = 0xE55620, G_PAGE_NAMES = 0x3953F0, G_POINTER = 0x57A5DC, G_TOOLTIP = 0x57AE48;
}

static FILE* R = nullptr;
static int g_fails = 0;
static std::map<std::string, POINT> g_rects;
void TestHostJsLog(const char* s) {
    char name[64]; int x, y;
    if (sscanf(s, "RECT %63s %d %d", name, &x, &y) == 3) g_rects[name] = POINT{x, y};
}
static void Check(bool ok, const char* what) {
    fprintf(R, "%s  %s\n", ok ? "OK  " : "FAIL", what); fflush(R);
    if (!ok) g_fails++;
}

// ------------------------------------------------------------ Game mock-up
static uint8_t* mem;            // "image" with SizeOfImage bytes, executable
struct FakeDlg { uint8_t raw[0x3D0]; };
static FakeDlg dMain, dExit, dTest;
static std::vector<uint8_t*> simItems;
static int nativeDraws = 0, nativeInputs = 0, exitRequested = 0;
static int drawsWithMenuVisible = 0, drawsWithPointer = 0;
static const int H_MAIN = (1 << 20) | (1 << 12), H_EXIT = (1 << 20) | (2 << 12), H_TEST = (1 << 20) | (3 << 12);

template <class T> static T& at(uint32_t rva) { return *reinterpret_cast<T*>(mem + rva); }
template <class T> static T& fld(void* p, uint32_t o) { return *reinterpret_cast<T*>((uint8_t*)p + o); }

static void SetPage(std::initializer_list<int> ids) {
    at<int>(sim::G_PAGE_CTX_CNT) = 1;
    int i = 0;
    for (int id : ids) at<int>(sim::G_PAGE_CTX + 8 + 4 * i++) = id;
    at<int>(sim::G_PAGE_CTX + 4) = i;
}
static void SetStack(std::initializer_list<std::pair<int, int>> entries) {  // {handle, exclusive}
    int i = 0;
    for (auto& e : entries) {
        uint32_t o = sim::G_STACK + 0x14 * i++;
        at<int>(o) = e.first; at<int>(o + 4) = 1; at<int>(o + 8) = e.second; at<int>(o + 0xC) = 0;
    }
    at<int>(sim::G_STACK_CNT) = i;
}
static uint8_t* AddItem(FakeDlg& d, int handle, const char* name, int type, const char* text, float x1, float y1, float x2, float y2) {
    uint8_t* it = (uint8_t*)calloc(1, 0x90);
    uint8_t* sub = (uint8_t*)calloc(1, 0x280);
    fld<int>(it, 0) = handle; strcpy((char*)it + 4, name); fld<int>(it, 0x38) = type; fld<void*>(it, 0x88) = sub;
    float r[4] = {x1, x2, y1, y2};   // game order (confirmed in the real game)
    if (type == off::IT_BUTTON) { memcpy(sub + 0xE4, r, 16); strcpy((char*)sub + 0x1D8, text); }
    if (type == off::IT_TEXT) { memcpy(sub, r, 16); strcpy((char*)sub + 0x6C, text); }
    for (int k = 0; k < 100; k++) if (!fld<void*>(&d, 0x40 + 8 * k)) { fld<void*>(&d, 0x40 + 8 * k) = it; break; }
    simItems.push_back(it);
    return it;
}

static int CbMain(int h, int msg, int, const char* item) {
    if (msg == 9 && item && !_stricmp(item, "ID_EXIT")) msg = 6;
    if (msg == 6) {  // like FUN_1400a9f70: show exit_confirm exclusively
        fld<int>(&dMain, 0x3C0) = 1;
        SetStack({{H_MAIN, 0}, {H_EXIT, 1}});
        return 1;
    }
    if (msg == 9 && item && !_stricmp(item, "ID_TESTING")) {  // navigate("home/testing_setup")
        SetPage({3, 19});
        SetStack({{H_TEST, 0}});
        return 1;
    }
    return 0;
}
static int CbExit(int, int msg, int, const char* item) {
    if (msg == 9 && item && !_stricmp(item, "ID_YES")) { exitRequested = 1; return 1; }
    if (msg == 6 || (msg == 9 && item && !_stricmp(item, "ID_NO"))) {
        fld<int>(&dMain, 0x3C0) = 0;
        SetStack({{H_MAIN, 0}});
        return 1;
    }
    return 0;
}
static int CbTest(int, int, int, const char*) { return 0; }

// Mocked engine functions (reached via stubs at the real RVAs)
static uintptr_t FakeDlgPtr(int h) { return h == H_MAIN ? (uintptr_t)&dMain : h == H_EXIT ? (uintptr_t)&dExit : h == H_TEST ? (uintptr_t)&dTest : 0; }
static int FakePostEvt(int h, int msg, int val, uintptr_t item) {
    FakeDlg* d = (FakeDlg*)FakeDlgPtr(h);
    auto cb = fld<FnDlgCb>(d, 0x3B8);
    return cb ? cb(h, msg, val, item ? (const char*)(item + 4) : nullptr) : 0;
}
static int FakeUiInput(int) { nativeInputs++; return 0; }
static int FakeUiDraw() {
    nativeDraws++;
    if (g_active) {   // HTML active: replaced dialogs must be hidden, pointer/guide suppressed
        if (at<int>(sim::G_STACK + 4)) drawsWithMenuVisible++;
        if (!at<int>(sim::G_POINTER) || at<uintptr_t>(sim::G_GUIDE_ITEM)) drawsWithPointer++;
    }
    return 0;
}
static void Stub(uint32_t rva, void* fn) {
    uint8_t* p = mem + rva;
    p[0] = 0x48; p[1] = 0xB8; memcpy(p + 2, &fn, 8); p[10] = 0xFF; p[11] = 0xE0;  // mov rax, fn ; jmp rax
}


static void BuildGame(HWND hwnd) {
    using namespace sim;
    mem = (uint8_t*)VirtualAlloc(nullptr, IMG_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    G.imageSize = IMG_SIZE; G.fnUiInput = FN_UI_INPUT; G.fnUiDraw = FN_UI_DRAW; G.fnDlgPtr = FN_DLG_PTR; G.fnPostEvt = FN_POST_EVT;
    G.gStackCnt = G_STACK_CNT; G.gStack = G_STACK; G.gUiTime = G_UI_TIME; G.gGuideItem = G_GUIDE_ITEM; G.gMenus = 0x57AAB0;
    G.gPageCnt = G_PAGE_CTX_CNT; G.gPageCtx = G_PAGE_CTX; G.pageCtxSize = 0x254; G.gPageNames = G_PAGE_NAMES;
    G.dlgInDispatch = 0x360; G.dlgCallback = 0x3B8; G.dlgBlocked = 0x3C0; G.menuDialogs = 0x108;
    G.gPointerOff = G_POINTER; G.gTooltipOn = G_TOOLTIP;
    g_base = (uintptr_t)mem;
    Stub(FN_UI_INPUT, (void*)FakeUiInput);
    Stub(FN_UI_DRAW, (void*)FakeUiDraw);
    Stub(FN_DLG_PTR, (void*)FakeDlgPtr);
    Stub(FN_POST_EVT, (void*)FakePostEvt);
    (void)hwnd;
    const char* names[] = {"splash", "login", "home", "viewer", "pit", "background", "chat", "main_menu", "settings",
                           "multisetup", "world_connection", "multi_world", "hostsetup", "time_trial", "profiles",
                           "view_replay", "best_laps", "multi_pit", "testing_setup"};
    uint32_t strRva = 0x300000;
    for (int i = 0; i < 19; i++) {
        strcpy((char*)mem + strRva, names[i]);
        at<uintptr_t>(sim::G_PAGE_NAMES + i * off::PAGE_ENTRY) = (uintptr_t)mem + strRva;
        strRva += 32;
    }
    strcpy((char*)dMain.raw + 8, "main_menu"); fld<FnDlgCb>(&dMain, 0x3B8) = CbMain;
    strcpy((char*)dExit.raw + 8, "exit_confirm"); fld<FnDlgCb>(&dExit, 0x3B8) = CbExit;
    strcpy((char*)dTest.raw + 8, "testing_setup"); fld<FnDlgCb>(&dTest, 0x3B8) = CbTest;
    // main menu like main.mnu (texts as in the English game)
    AddItem(dMain, H_MAIN, "ID_DARKBOX", off::IT_DARKBOX, "", 0, 0, .2125f, 1);
    AddItem(dMain, H_MAIN, "id_testing", off::IT_BUTTON, "Testing", 0, .2778f, .2125f, .3222f);
    AddItem(dMain, H_MAIN, "id_settings", off::IT_BUTTON, "Settings", 0, .7222f, .2125f, .7667f);
    AddItem(dMain, H_MAIN, "id_exit", off::IT_BUTTON, "Exit", 0, .8111f, .2125f, .8556f);
    AddItem(dMain, H_MAIN, "id_viewreplays", off::IT_BUTTON, "View Replays", 0, .4333f, .2125f, .4778f);
    uint8_t* prof = AddItem(dMain, H_MAIN, "id_profiles", off::IT_BUTTON, "Profiles", 0, .5889f, .2125f, .6333f);
    uint8_t* mp = AddItem(dMain, H_MAIN, "ID_MULTIPLAYER", off::IT_BUTTON, "Race", 0, .3444f, .2125f, .3889f);
    AddItem(dMain, H_MAIN, "ID_HOME", off::IT_BUTTON, "", .19375f, .9667f, .2125f, 1);
    AddItem(dMain, H_MAIN, "ID_BITMAP", off::IT_BITMAP, "", 0, 0, 0, 0);
    AddItem(dMain, H_MAIN, "ID_BESTLAPS", off::IT_BUTTON, "Best Laps", 0, .5f, .2125f, .5444f);
    AddItem(dMain, H_MAIN, "ID_BIKE", off::IT_BUTTON, "Bike Selection", 0, .6556f, .2125f, .7f);
    uint8_t* err = AddItem(dMain, H_MAIN, "ID_ERROR", off::IT_BUTTON, "!", 0, .9667f, .01875f, 1);
    fld<int>(err, 0x3C) = 1;      // hidden (0x10a)
    fld<int>(mp, 0x40) = 0;       // not disabled
    at<uintptr_t>(sim::G_GUIDE_ITEM) = (uintptr_t)prof;
    AddItem(dExit, H_EXIT, "idc_darkbox1", off::IT_DARKBOX, "", 0, 0, 1, 1);
    AddItem(dExit, H_EXIT, "ID_BITMAP", off::IT_BITMAP, "", 0, 0, 0, 0);
    AddItem(dExit, H_EXIT, "id_no", off::IT_BUTTON, "No", .58125f, .5667f, .68125f, .6f);
    AddItem(dExit, H_EXIT, "id_yes", off::IT_BUTTON, "Yes", .31875f, .5667f, .41875f, .6f);
    AddItem(dExit, H_EXIT, "ID_TEXT", off::IT_TEXT, "Exit MX Bikes?", .31875f, .4f, .68125f, .4222f);
    AddItem(dTest, H_TEST, "ID_LIST", off::IT_LIST, "", 0, 0, 0, 0);  // not supported -> native
    SetPage({3, 8});
    SetStack({{H_MAIN, 0}});
}

// ------------------------------------------------------------ Window + GL
static HDC g_dc; static HGLRC g_rc;
static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(h, m, w, l);
}
static void RenderGL(int frame) {
    float t = frame * 0.02f;
    glClearColor(0.15f + 0.1f * sinf(t), 0.25f, 0.35f, 1); glClear(GL_COLOR_BUFFER_BIT);
    glBegin(GL_TRIANGLES);  // "bike" in the background
    glColor3f(1, .5f, 0); glVertex2f(.1f, -.4f); glColor3f(1, 1, 1); glVertex2f(.8f, -.4f); glColor3f(.2f, .2f, .2f); glVertex2f(.45f, .5f);
    glEnd();
    SwapBuffers(g_dc);
}
static void Frame(int& f) {
    MSG msg;
    while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    HookUiInput(16);            // like CALL @1401362bc
    RenderGL(f);                // scene
    HookUiDraw();               // like CALL @1401362e7
    f++;
    Sleep(16);
}
static void RunFrames(int n, int& f) { for (int i = 0; i < n; i++) Frame(f); }
static bool WaitFor(bool (*cond)(), int maxFrames, int& f) {
    for (int i = 0; i < maxFrames; i++) { if (cond()) return true; Frame(f); }
    return cond();
}
static void Shot(HWND h, const char* name) {
    RECT r; GetClientRect(h, &r);
    int w = r.right, hh = r.bottom;
    HDC wdc = GetDC(h), mdc = CreateCompatibleDC(wdc);
    BITMAPINFO bi = {}; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = hh;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    void* bits; HBITMAP bmp = CreateDIBSection(wdc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ o = SelectObject(mdc, bmp);
    BOOL ok = PrintWindow(h, mdc, 0x3 /*PW_CLIENTONLY|PW_RENDERFULLCONTENT*/);
    char path[MAX_PATH]; sprintf(path, "%s.bmp", name);
    FILE* f = fopen(path, "wb");
    BITMAPFILEHEADER fh = {}; fh.bfType = 0x4D42; fh.bfOffBits = sizeof fh + sizeof bi.bmiHeader; fh.bfSize = fh.bfOffBits + w * hh * 4;
    fwrite(&fh, sizeof fh, 1, f); fwrite(&bi.bmiHeader, sizeof bi.bmiHeader, 1, f); fwrite(bits, w * hh * 4, 1, f); fclose(f);
    fprintf(R, "     image %s (PrintWindow=%d)\n", path, ok);
    SelectObject(mdc, o); DeleteObject(bmp); DeleteDC(mdc); ReleaseDC(h, wdc);
}
static HWND g_wnd;
static void ClickAt(POINT p) {
    LPARAM l = MAKELPARAM(p.x, p.y);
    SendMessageA(g_wnd, WM_MOUSEMOVE, 0, l);
    int f = 0; RunFrames(3, f);
    SendMessageA(g_wnd, WM_LBUTTONDOWN, MK_LBUTTON, l);
    SendMessageA(g_wnd, WM_LBUTTONUP, 0, l);
}

static bool isActive() { return g_active; }
static bool exitShown() { return at<int>(sim::G_STACK_CNT) == 2; }
static bool exitGone() { return at<int>(sim::G_STACK_CNT) == 1 && FakeDlgPtr(at<int>(sim::G_STACK)) == (uintptr_t)&dMain; }
static bool onTesting() { return at<int>(sim::G_PAGE_CTX + 8 + 4) == 19; }
static bool rectsKnown() { return g_rects.count("ID_EXIT") && g_rects.count("ID_TESTING"); }
static bool notActive() { return !g_active; }

int main(int argc, char** argv) {
    std::string outDir = argc > 1 ? argv[1] : ".";
    SetCurrentDirectoryA(outDir.c_str());
    R = fopen("result.txt", "w");
    // Plugin paths: assets from dist\plugins\mxb-ui_data, data/log into the output folder
    char exe[MAX_PATH]; GetModuleFileNameA(nullptr, exe, MAX_PATH);
    std::string root = exe; root = root.substr(0, root.find_last_of("\\")); root = root.substr(0, root.find_last_of("\\"));
    g_assetDir = std::wstring(root.begin(), root.end()) + L"\\dist\\plugins\\mxb-ui_data\\";
    char cwd[MAX_PATH]; GetCurrentDirectoryA(MAX_PATH, cwd);
    g_dataDir = std::wstring(cwd, cwd + strlen(cwd)) + L"\\";
    g_log = _wfopen((g_dataDir + L"htmlui.log").c_str(), L"w");
    LoadConfig();
    g_cfg.url = L"https://mxbui.example/index.html?selftest";

    WNDCLASSA wc = {}; wc.lpfnWndProc = WndProc; wc.hInstance = GetModuleHandleA(nullptr); wc.lpszClassName = "MXBSim";
    wc.style = CS_OWNDC;
    RegisterClassA(&wc);
    RECT wr = {0, 0, 1600, 900}; AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, FALSE);
    g_wnd = CreateWindowA("MXBSim", "MX Bikes Simulator", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, wr.right - wr.left, wr.bottom - wr.top, nullptr, nullptr, wc.hInstance, nullptr);
    g_dc = GetDC(g_wnd);
    PIXELFORMATDESCRIPTOR pfd = {sizeof pfd, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32};
    SetPixelFormat(g_dc, ChoosePixelFormat(g_dc, &pfd), &pfd);
    g_rc = wglCreateContext(g_dc); wglMakeCurrent(g_dc, g_rc);
    fprintf(R, "GL: %s / %s\n", (const char*)glGetString(GL_VENDOR), (const char*)glGetString(GL_RENDERER));
    SetForegroundWindow(g_wnd);
    BuildGame(g_wnd);

    int f = 0;
    Check(WaitFor(isActive, 900, f), "HTML layer becomes active in main menu (WebView2 + DirectComposition)");
    Check(WaitFor(rectsKnown, 300, f), "HTML reports button positions (bridge JS -> plugin)");
    RunFrames(40, f);
    int nd = nativeDraws, ni = nativeInputs;
    RunFrames(30, f);
    Check(nativeInputs == ni, "native UI input paused while HTML is active");
    Check(nativeDraws > nd && drawsWithMenuVisible == 0, "native drawing runs (3D placeholder), replaced dialogs hidden meanwhile");
    Check(drawsWithPointer == 0, "native mouse pointer and guide box suppressed");
    Check(at<int>(sim::G_STACK + 4) == 1 && at<uintptr_t>(sim::G_GUIDE_ITEM) != 0, "game state unchanged after drawing (visible flag, guide)");
    Shot(g_wnd, "sim-1-main-menu");

    if (rectsKnown()) ClickAt(g_rects["ID_EXIT"]);
    Check(WaitFor(exitShown, 120, f), "mouse click on 'Exit' -> engine event 9 -> dialog exit_confirm appears");
    Check(g_active, "exit_confirm is also rendered in HTML (generic)");
    RunFrames(40, f);
    Shot(g_wnd, "sim-2-exit");

    SendMessageA(g_wnd, WM_KEYDOWN, VK_ESCAPE, 0);
    Check(WaitFor(exitGone, 120, f), "Esc key -> engine event 6 -> exit_confirm closed");

    RunFrames(20, f);
    WaitFor(rectsKnown, 120, f);
    if (rectsKnown()) ClickAt(g_rects["ID_TESTING"]);
    Check(WaitFor(onTesting, 120, f), "click 'Testing' -> page home/testing_setup");
    Check(WaitFor(notActive, 30, f), "unsupported page -> HTML withdraws");
    nd = nativeDraws; RunFrames(10, f);
    Check(nativeDraws > nd, "native UI draws again");
    Shot(g_wnd, "sim-3-testing-nativ");

    SetPage({3, 8}); SetStack({{H_MAIN, 0}});   // "Back" in the native menu
    Check(WaitFor(isActive, 120, f), "back in main menu -> HTML active again");
    SetMode(false);
    Check(WaitFor(notActive, 30, f), "toggle (F9) -> classic UI");
    SetMode(true);
    Check(WaitFor(isActive, 60, f), "toggle (F9) -> HTML UI");
    Check(exitRequested == 0, "no unintended exit");

    fprintf(R, "%s (%d failures)\n", g_fails ? "FAILED" : "PASSED", g_fails);
    fclose(R);
    TeardownWebView();
    return g_fails ? 2 : 0;
}
