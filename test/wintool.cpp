#include <vector>
// Small test tool for the desktop session:
//   wintool shot <processname.exe> <file.bmp>       capture the process window (PrintWindow, incl. DirectComposition)
//   wintool click <processname.exe> <x> <y>         mouse click (client coordinates) via window message
//   wintool key <processname.exe> <vk>              key press via window message
//   wintool stype <processname.exe> <text>          type text with real key presses (SendInput) + Enter
//   wintool info <processname.exe>                  window, size, title
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <string.h>

struct Ctx { DWORD pid; HWND best; long area; };
static BOOL CALLBACK Cb(HWND h, LPARAM p) {
    Ctx* c = (Ctx*)p; DWORD pid; GetWindowThreadProcessId(h, &pid);
    if (pid != c->pid || !IsWindowVisible(h) || GetWindow(h, GW_OWNER)) return TRUE;
    RECT r; GetClientRect(h, &r); long a = (r.right) * (r.bottom);
    if (a >= c->area) { c->area = a; c->best = h; }
    return TRUE;
}
// several processes of that name (e.g. the game and a dedicated server, both mxbikes.exe): the one with the largest visible window
static DWORD FindPid(const char* name) {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32 e = {sizeof e};
    DWORD pid = 0; long area = -1;
    for (BOOL ok = Process32First(s, &e); ok; ok = Process32Next(s, &e))
        if (!_stricmp(e.szExeFile, name)) {
            Ctx c = {e.th32ProcessID, nullptr, 0}; EnumWindows(Cb, (LPARAM)&c);
            const long a = c.best ? c.area : 0;
            if (a > area) { area = a; pid = e.th32ProcessID; }
        }
    CloseHandle(s);
    return pid;
}
static void ToFront(HWND h) {   // work around the foreground lock: attach to the input thread of the current foreground window
    HWND fg = GetForegroundWindow();
    DWORD a = GetWindowThreadProcessId(fg, nullptr), b = GetCurrentThreadId();
    if (a && a != b) AttachThreadInput(b, a, TRUE);
    keybd_event(VK_MENU, 0, 0, 0); keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0);
    ShowWindow(h, SW_RESTORE); SetForegroundWindow(h); BringWindowToTop(h); SetFocus(h);
    if (GetForegroundWindow() != h) SwitchToThisWindow(h, TRUE);   // the Alt+Tab path - works where the foreground lock refuses
    if (a && a != b) AttachThreadInput(b, a, FALSE);
}
int main(int argc, char** argv) {
    if (argc < 3) return 1;
    if (!strcmp(argv[1], "res")) {   // display resolution of the primary screen (test screen): wintool res 1920x1080
        int w = 0, hh = 0; sscanf(argv[2], "%dx%d", &w, &hh);
        DEVMODEA dm = {}; dm.dmSize = sizeof dm; dm.dmPelsWidth = w; dm.dmPelsHeight = hh; dm.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT;
        LONG r = ChangeDisplaySettingsA(&dm, CDS_UPDATEREGISTRY);   // stays after this program exits
        printf("res %dx%d -> %ld (screen now %dx%d)\n", w, hh, r, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
        return 0;
    }
    if (!strcmp(argv[1], "mousekeys")) {   // wintool mousekeys on|off|get: Windows draws the pointer only with a mouse - or with Mouse Keys on
        MOUSEKEYS mk = { sizeof mk }; SystemParametersInfoW(SPI_GETMOUSEKEYS, sizeof mk, &mk, 0);
        const bool was = (mk.dwFlags & MKF_MOUSEKEYSON) != 0;
        if (!strcmp(argv[2], "on")) { mk.dwFlags |= MKF_MOUSEKEYSON | MKF_AVAILABLE; SystemParametersInfoW(SPI_SETMOUSEKEYS, sizeof mk, &mk, 0); }
        if (!strcmp(argv[2], "off")) { mk.dwFlags &= ~MKF_MOUSEKEYSON; SystemParametersInfoW(SPI_SETMOUSEKEYS, sizeof mk, &mk, 0); }
        printf("mousekeys was=%d flags=0x%lx\n", was ? 1 : 0, mk.dwFlags);
        return 0;
    }
    Ctx c = {!strncmp(argv[2], "pid:", 4) ? (DWORD)atoi(argv[2] + 4) : FindPid(argv[2]), nullptr, 0};
    if (!c.pid) { printf("process not found\n"); return 2; }
    EnumWindows(Cb, (LPARAM)&c);
    if (!c.best) { printf("no window\n"); return 3; }
    HWND h = c.best; RECT r; GetClientRect(h, &r);
    if (!strcmp(argv[1], "info")) {
        char t[256]; GetWindowTextA(h, t, 256); RECT w; GetWindowRect(h, &w);
        printf("hwnd=%p client=%ldx%ld window=%ld,%ld-%ld,%ld title=%s fg=%d style=%08lx\n", (void*)h, r.right, r.bottom,
               w.left, w.top, w.right, w.bottom, t, GetForegroundWindow() == h, (unsigned long)GetWindowLongA(h, GWL_STYLE));
    } else if (!strcmp(argv[1], "place") && argc > 4) {   // move the window (test screen: fully visible for "screen")
        SetWindowPos(h, nullptr, atoi(argv[3]), atoi(argv[4]), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        printf("place %s,%s\n", argv[3], argv[4]);
    } else if (!strcmp(argv[1], "screen") && argc > 3) {   // from the screen (DWM output, incl. OpenGL)
        POINT o = {0, 0}; ClientToScreen(h, &o);
        int w = r.right, hh = r.bottom;
        HDC sdc = GetDC(nullptr), mdc = CreateCompatibleDC(sdc);
        BITMAPINFO bi = {}; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = hh;
        bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        void* bits; HBITMAP bmp = CreateDIBSection(sdc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        HGDIOBJ ob = SelectObject(mdc, bmp);
        BOOL ok = BitBlt(mdc, 0, 0, w, hh, sdc, o.x, o.y, SRCCOPY | CAPTUREBLT);
        FILE* f = fopen(argv[3], "wb");
        BITMAPFILEHEADER fh = {}; fh.bfType = 0x4D42; fh.bfOffBits = sizeof fh + sizeof bi.bmiHeader; fh.bfSize = fh.bfOffBits + w * hh * 4;
        fwrite(&fh, sizeof fh, 1, f); fwrite(&bi.bmiHeader, sizeof bi.bmiHeader, 1, f); fwrite(bits, w * hh * 4, 1, f); fclose(f);
        SelectObject(mdc, ob); DeleteObject(bmp); DeleteDC(mdc); ReleaseDC(nullptr, sdc);
        printf("screen %dx%d at %ld,%ld BitBlt=%d\n", w, hh, o.x, o.y, ok);
    } else if (!strcmp(argv[1], "shot") && argc > 3) {
        int w = r.right, hh = r.bottom;
        HDC wdc = GetDC(h), mdc = CreateCompatibleDC(wdc);
        BITMAPINFO bi = {}; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = hh;
        bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        void* bits; HBITMAP bmp = CreateDIBSection(wdc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        HGDIOBJ o = SelectObject(mdc, bmp);
        BOOL ok = PrintWindow(h, mdc, 0x3);
        FILE* f = fopen(argv[3], "wb");
        BITMAPFILEHEADER fh = {}; fh.bfType = 0x4D42; fh.bfOffBits = sizeof fh + sizeof bi.bmiHeader; fh.bfSize = fh.bfOffBits + w * hh * 4;
        fwrite(&fh, sizeof fh, 1, f); fwrite(&bi.bmiHeader, sizeof bi.bmiHeader, 1, f); fwrite(bits, w * hh * 4, 1, f); fclose(f);
        printf("shot %dx%d PrintWindow=%d\n", w, hh, ok);
    } else if (!strcmp(argv[1], "click") && argc > 4) {
        LPARAM l = MAKELPARAM(atoi(argv[3]), atoi(argv[4]));
        SendMessageA(h, WM_MOUSEMOVE, 0, l); Sleep(150);
        SendMessageA(h, WM_LBUTTONDOWN, MK_LBUTTON, l); Sleep(60);
        SendMessageA(h, WM_LBUTTONUP, 0, l);
        printf("click %s,%s\n", argv[3], argv[4]);
    } else if (!strcmp(argv[1], "res") && argc > 3) {   // display resolution of the primary screen (test screen): res <exe-ignored> WxH
        int w = 0, hh = 0; sscanf(argv[3], "%dx%d", &w, &hh);
        DEVMODEA dm = {}; dm.dmSize = sizeof dm; dm.dmPelsWidth = w; dm.dmPelsHeight = hh; dm.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT;
        LONG r = ChangeDisplaySettingsA(&dm, CDS_UPDATEREGISTRY);   // stays after this program exits
        printf("res %dx%d -> %ld (screen now %dx%d)\n", w, hh, r, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    } else if (!strcmp(argv[1], "place") && argc > 4) {   // move the window (test screen: fully visible for "screen")
        SetWindowPos(h, nullptr, atoi(argv[3]), atoi(argv[4]), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        printf("place %s,%s\n", argv[3], argv[4]);
    } else if (!strcmp(argv[1], "screen") && argc > 3) {   // the game window as the screen shows it (incl. everything the engine draws last) -> BMP
        RECT r; GetClientRect(h, &r); POINT o = {0, 0}; ClientToScreen(h, &o);
        int w = r.right, hh = r.bottom;
        HDC sdc = GetDC(nullptr), mdc = CreateCompatibleDC(sdc);
        HBITMAP bm = CreateCompatibleBitmap(sdc, w, hh); HGDIOBJ old = SelectObject(mdc, bm);
        BitBlt(mdc, 0, 0, w, hh, sdc, o.x, o.y, SRCCOPY | CAPTUREBLT);
        BITMAPINFOHEADER bi = { sizeof bi, w, -hh, 1, 24, BI_RGB };
        int stride = ((w * 3 + 3) & ~3); std::vector<unsigned char> px((size_t)stride * hh);
        GetDIBits(mdc, bm, 0, hh, px.data(), (BITMAPINFO*)&bi, DIB_RGB_COLORS);
        BITMAPFILEHEADER fh = { 0x4D42, (DWORD)(sizeof fh + sizeof bi + px.size()), 0, 0, (DWORD)(sizeof fh + sizeof bi) };
        bi.biHeight = -hh; FILE* f = fopen(argv[3], "wb");
        if (f) { fwrite(&fh, sizeof fh, 1, f); fwrite(&bi, sizeof bi, 1, f); fwrite(px.data(), 1, px.size(), f); fclose(f); }
        SelectObject(mdc, old); DeleteObject(bm); DeleteDC(mdc); ReleaseDC(nullptr, sdc);
        printf("screen %dx%d at %ld,%ld -> %s\n", w, hh, o.x, o.y, argv[3]);
    } else if (!strcmp(argv[1], "away")) {   // another window takes the foreground (like Alt+Tab away), the game loses it
        HWND n = CreateWindowExA(WS_EX_TOPMOST, "STATIC", "away", WS_POPUP | WS_VISIBLE, 100, 100, 400, 300, nullptr, nullptr, nullptr, nullptr);
        keybd_event(VK_MENU, 0, 0, 0); keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0); SetForegroundWindow(n);
        MSG m; DWORD t0 = GetTickCount(); while (GetTickCount() - t0 < (DWORD)(argc > 3 ? atoi(argv[3]) : 2000)) { while (PeekMessageA(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageA(&m); Sleep(20); }
        printf("away: foreground was %p, game is foreground now: %d\n", (void*)n, GetForegroundWindow() == h);
        DestroyWindow(n); ToFront(h); Sleep(300);
        printf("back: game foreground %d\n", GetForegroundWindow() == h);
    } else if (!strcmp(argv[1], "fg")) {   // diagnostics: who has the foreground, state of the game window
        HWND f = GetForegroundWindow(); char t[256] = "", c[128] = "";
        if (f) { GetWindowTextA(f, t, 255); GetClassNameA(f, c, 127); }
        DWORD pid = 0; if (f) GetWindowThreadProcessId(f, &pid);
        printf("foreground %p pid %lu class \"%s\" title \"%s\"\n", (void*)f, pid, c, t);
        printf("game %p visible %d iconic %d input desktop %p\n", (void*)h, IsWindowVisible(h), IsIconic(h), (void*)OpenInputDesktop(0, FALSE, GENERIC_READ));
        ToFront(h); Sleep(200);
        printf("after ToFront: foreground %p (game %d)\n", (void*)GetForegroundWindow(), GetForegroundWindow() == h);
    } else if (!strcmp(argv[1], "sendkey") && argc > 3) {   // real keyboard input (for GetAsyncKeyState/DirectInput)
        ToFront(h); Sleep(300);
        // VK or a combination "17+86" (Ctrl+V): pressed in order, released in reverse order; scan codes included (DirectInput)
        WORD vks[4]; int nv = 0; const char* q = argv[3];
        while (*q && nv < 4) { vks[nv++] = (WORD)atoi(q); while (*q && *q != '+') q++; if (*q) q++; }
        for (int k = 0; k < nv; k++) { INPUT in = {}; in.type = INPUT_KEYBOARD; in.ki.wVk = vks[k]; in.ki.wScan = (WORD)MapVirtualKeyA(vks[k], MAPVK_VK_TO_VSC); if (vks[k] >= 33 && vks[k] <= 46) in.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY; UINT sent = SendInput(1, &in, sizeof(INPUT)); printf("SendInput vk %u scan %u -> %u (err %lu)\n", vks[k], in.ki.wScan, sent, sent ? 0 : GetLastError()); Sleep(30); }
        Sleep(argc > 4 ? atoi(argv[4]) : 120);   // optional: hold time in ms
        for (int k = nv - 1; k >= 0; k--) { INPUT in = {}; in.type = INPUT_KEYBOARD; in.ki.wVk = vks[k]; in.ki.wScan = (WORD)MapVirtualKeyA(vks[k], MAPVK_VK_TO_VSC); in.ki.dwFlags = KEYEVENTF_KEYUP | ((vks[k] >= 33 && vks[k] <= 46) ? KEYEVENTF_EXTENDEDKEY : 0); SendInput(1, &in, sizeof(INPUT)); Sleep(30); }
        printf("sendkey %s fg=%d\n", argv[3], GetForegroundWindow() == h);
    } else if (!strcmp(argv[1], "drag") && argc > 6) {   // drag via window messages: x1 y1 x2 y2
        int x1 = atoi(argv[3]), y1 = atoi(argv[4]), x2 = atoi(argv[5]), y2 = atoi(argv[6]);
        SendMessageA(h, WM_MOUSEMOVE, 0, MAKELPARAM(x1, y1)); Sleep(100);
        SendMessageA(h, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x1, y1)); Sleep(100);
        for (int i = 1; i <= 30; i++) { SendMessageA(h, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(x1 + (x2 - x1) * i / 30, y1 + (y2 - y1) * i / 30)); Sleep(30); }
        SendMessageA(h, WM_LBUTTONUP, 0, MAKELPARAM(x2, y2));
        printf("drag %d,%d -> %d,%d\n", x1, y1, x2, y2);
    } else if (!strcmp(argv[1], "sdrag") && argc > 6) {   // drag with real mouse input (SendInput)
        ToFront(h); Sleep(300);
        POINT a = {atoi(argv[3]), atoi(argv[4])}, b = {atoi(argv[5]), atoi(argv[6])};
        ClientToScreen(h, &a); ClientToScreen(h, &b);
        SetCursorPos(a.x, a.y); Sleep(100);
        INPUT in = {}; in.type = INPUT_MOUSE; in.mi.dwFlags = MOUSEEVENTF_LEFTDOWN; SendInput(1, &in, sizeof in); Sleep(100);
        for (int i = 1; i <= 30; i++) { INPUT mv = {}; mv.type = INPUT_MOUSE; mv.mi.dwFlags = MOUSEEVENTF_MOVE; mv.mi.dx = (b.x - a.x) / 30; mv.mi.dy = (b.y - a.y) / 30; SendInput(1, &mv, sizeof mv); Sleep(30); }
        in.mi.dwFlags = MOUSEEVENTF_LEFTUP; SendInput(1, &in, sizeof in);
        printf("sdrag fg=%d\n", GetForegroundWindow() == h);
    } else if (!strcmp(argv[1], "cursor") && argc > 4) {   // real mouse to client x,y (SetCursorPos), then: which Windows pointer is shown
        POINT p = { atoi(argv[3]), atoi(argv[4]) }; ClientToScreen(h, &p); SetCursorPos(p.x - 3, p.y - 3); Sleep(80); SetCursorPos(p.x, p.y); Sleep(400);
        CURSORINFO ci = { sizeof ci }; GetCursorInfo(&ci);
        int w = 0, hh = 0; ICONINFO ii = {};
        if (ci.hCursor && GetIconInfo(ci.hCursor, &ii)) {
            BITMAP bm = {}; if (ii.hbmColor && GetObject(ii.hbmColor, sizeof bm, &bm)) { w = bm.bmWidth; hh = bm.bmHeight; }
            if (ii.hbmColor) DeleteObject(ii.hbmColor); if (ii.hbmMask) DeleteObject(ii.hbmMask);
        }
        printf("cursor showing=%d handle=%p arrow=%d color=%dx%d hotspot=%lu,%lu\n", (ci.flags & CURSOR_SHOWING) ? 1 : 0, (void*)ci.hCursor,
               ci.hCursor == LoadCursor(nullptr, IDC_ARROW) ? 1 : 0, w, hh, ii.xHotspot, ii.yHotspot);
    } else if (!strcmp(argv[1], "move") && argc > 4) {
        SendMessageA(h, WM_MOUSEMOVE, 0, MAKELPARAM(atoi(argv[3]), atoi(argv[4]))); printf("move\n");
    } else if (!strcmp(argv[1], "type") && argc > 3) {   // type text into the focused window of the game thread (+ Enter)
        GUITHREADINFO gi = {sizeof gi}; GetGUIThreadInfo(GetWindowThreadProcessId(h, nullptr), &gi);
        HWND f = gi.hwndFocus ? gi.hwndFocus : h;
        char cls[64] = ""; GetClassNameA(f, cls, 64);
        for (const char* p = argv[3]; *p; p++) { PostMessageA(f, WM_CHAR, (unsigned char)*p, 1); Sleep(30); }
        Sleep(200); PostMessageA(f, WM_KEYDOWN, VK_RETURN, 1); PostMessageA(f, WM_CHAR, 13, 1); PostMessageA(f, WM_KEYUP, VK_RETURN, 0xC0000001);
        printf("type in %p (%s)\n", (void*)f, cls);
    } else if (!strcmp(argv[1], "stype") && argc > 3) {   // type text with real key presses (SendInput, KEYEVENTF_UNICODE: key down + char), + Enter
        // only when the game is not in front: ToFront sets the focus to the game window - that took the keyboard away from an
        // HTML input field of MXB-UI (its WebView has the focus then) and the letters went to the game, only Enter arrived
        if (GetForegroundWindow() != h) { ToFront(h); Sleep(200); }
        for (const char* p = argv[3]; *p; p++) {
            INPUT in[2] = {}; in[0].type = in[1].type = INPUT_KEYBOARD;
            in[0].ki.wScan = in[1].ki.wScan = (WORD)(unsigned char)*p; in[0].ki.dwFlags = KEYEVENTF_UNICODE; in[1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
            SendInput(2, in, sizeof(INPUT)); Sleep(40);
        }
        Sleep(150);
        INPUT e[2] = {}; e[0].type = e[1].type = INPUT_KEYBOARD; e[0].ki.wVk = e[1].ki.wVk = VK_RETURN;
        e[0].ki.wScan = e[1].ki.wScan = (WORD)MapVirtualKeyA(VK_RETURN, MAPVK_VK_TO_VSC); e[1].ki.dwFlags = KEYEVENTF_KEYUP;
        SendInput(1, &e[0], sizeof(INPUT)); Sleep(60); SendInput(1, &e[1], sizeof(INPUT));
        printf("stype %zu chars fg=%d\n", strlen(argv[3]), GetForegroundWindow() == h);
    } else if (!strcmp(argv[1], "close")) {
        PostMessageA(h, WM_CLOSE, 0, 0); printf("close sent\n");
    } else if (!strcmp(argv[1], "restore")) {
        ToFront(h); printf("restore fg=%d\n", GetForegroundWindow() == h);
    } else if (!strcmp(argv[1], "key") && argc > 3) {
        int vk = atoi(argv[3]);
        SendMessageA(h, WM_KEYDOWN, vk, 0); Sleep(50); SendMessageA(h, WM_KEYUP, vk, 0xC0000001);
        printf("key %d\n", vk);
    }
    return 0;
}
