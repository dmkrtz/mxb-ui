// The MXB-Mods browser in the game ("the mxb-mods browser of the old MXB-UI" - with login and downloads, like the
// old UI's web view): https://mxb-mods.com as a real browser in a child window of the game window, under the HTML layer's toolbar
// (web/modsweb.js, own dialog idd_mxbui_browser drawn in the theme). The page leaves the browser's area empty, so the HTML layer's
// visual (topmost, see CompDone) shows the browser through it; mouse and keyboard go to the child window directly.
//   - Profile: an environment of its own (data folder %LOCALAPPDATA%\MXBikesHtmlUI\WebView2-mods - a windowed controller in the
//     HTML layer's environment fails with 0x8007139f) - logins and cookies of mxb-mods.com stay (the site's own login, which stays
//     in this window).
//   - Navigation: only https://mxb-mods.com (+ subdomains) and the file hosts the download buttons lead to (MediaFire, Google
//     Drive, MEGA, Dropbox, OneDrive, GitHub - their download pages open here, their sign-in pages do not); every other link, Discord /
//     Google / Steam sign-in pages too, opens in the default browser. Pop-ups load in the same view when allowed, else they are dropped (the file hosts' ads).
//   - Downloads: no "Save as": into <save path>\downloads\ (Documents\PiBoSo\MX Bikes\downloads), progress to the page; cancel,
//     show in the folder (Explorer).
//   - Esc closes it; while it is open the game's menu takes no input (g_htmlHover is held) and the page shows only the toolbar.
//   Page -> "modsweb\topen\t<url>", "modsweb\trect\tx\ty\tw\th" (device pixels of the client area), "modsweb\tcmd\t<back|forward|
//   reload|home|external|close>", "modsweb\tdl\t<cancel|reveal|dismiss>\t<id>"
//   Plugin -> {"type":"modsweb","open":bool,"url","title","loading","back","forward"}, {"type":"modsdl","id","name","state",
//   "received","total","path"?}
// Included by htmlui.cpp after mxbmods.h (uses g_env, g_hwnd, g_userIni, PostJs, Log, U2W, W2U, HandlerBase).
#pragma once
#include <map>

namespace modsweb {

static HWND s_win = nullptr;
static ICoreWebView2Environment* s_env = nullptr;
static ICoreWebView2Controller* s_ctrl = nullptr;
static ICoreWebView2* s_wv = nullptr;
// with the HTML layer in the game's frame (inframe.h): the browser as a composition controller in a second visual of that layer -
// as a child window the game covered it in borderless full screen (only the toolbar showed, the site came when the game lost focus)
static ICoreWebView2CompositionController* s_comp = nullptr;
static bool s_capture = false, s_inside = false;
static bool s_open = false, s_creating = false, s_loading = false;
static RECT s_rect = {0, 0, 0, 0};
static double s_scale = 0;       // the HTML layer's devicePixelRatio: the browser draws at the same scale (a laptop at
                                 // 150 % Windows scaling: the browser's own monitor scale came on top - too big, cut off)
static std::wstring s_pending;   // the URL to load once the browser exists
static const wchar_t* kHome = L"https://mxb-mods.com/";

static std::wstring Lower(std::wstring s) { for (auto& c : s) c = (wchar_t)towlower(c); return s; }
static std::wstring HostOf(const std::wstring& u) {
    if (u.rfind(L"https://", 0) != 0) return L"";
    const size_t e = u.find_first_of(L"/?#", 8);
    std::wstring h = Lower(u.substr(8, e == std::wstring::npos ? std::wstring::npos : e - 8));
    const size_t at = h.rfind(L'@'); if (at != std::wstring::npos) h = h.substr(at + 1);   // (no user@host tricks)
    const size_t co = h.find(L':'); if (co != std::wstring::npos) h = h.substr(0, co);
    return h;
}
static bool EndsWith(const std::wstring& h, const wchar_t* d) { const size_t n = wcslen(d); return h.size() > n && h.compare(h.size() - n, n, d) == 0 && h[h.size() - n - 1] == L'.'; }
static bool Mods(const std::wstring& u) { const std::wstring h = HostOf(u); return h == L"mxb-mods.com" || EndsWith(h, L"mxb-mods.com"); }
// A sign-in page of a file host (MEGA, Dropbox, GitHub, Drive ... "login", "signin", "oauth", "#login"): no download needs it and no password
// should be typed into the game's window - such a link goes to the default browser like every other outside link.
static bool SignInPage(const std::wstring& u) {
    const size_t e = u.find_first_of(L"/?#", 8);
    const std::wstring rest = e == std::wstring::npos ? std::wstring() : Lower(u.substr(e));
    static const wchar_t* kMarks[] = { L"login", L"log-in", L"log_in", L"signin", L"sign-in", L"sign_in", L"signup", L"sign-up", L"register", L"oauth", L"/session",
                                       L"/auth", L"accounts", L"/account", L"password", L"/sso" };
    for (const wchar_t* m : kMarks) if (rest.find(m) != std::wstring::npos) return true;
    return false;
}
static bool Allowed(const std::wstring& u) {
    if (Mods(u) || u == L"about:blank") return true;
    const std::wstring h = HostOf(u);
    if (SignInPage(u)) return false;
    // (no other site's sign-in in this window: mxb-mods.com signs in with a code from the player's own browser - Discord, Google
    // or Steam pages go to the default browser like every other outside link)
    // the file hosts the mods' download buttons lead to (the files are not on mxb-mods.com - e.g. MediaFire)
    static const wchar_t* kHosts[] = { L"mediafire.com", L"drive.google.com", L"drive.usercontent.google.com", L"docs.google.com", L"mega.nz",
                                       L"dropbox.com", L"dropboxusercontent.com", L"onedrive.live.com", L"1drv.ms", L"github.com", L"githubusercontent.com" };
    for (const wchar_t* d : kHosts) if (h == d || EndsWith(h, d)) return true;
    return false;
}
static void External(const std::wstring& u) {
    if (u.rfind(L"https://", 0) != 0 && u.rfind(L"http://", 0) != 0) return;
    detached::Open(u);   // (outside the game: Steam must not count the browser as MX Bikes)
    Log("mxb-mods browser: a link outside mxb-mods.com went to the default browser");
}
static std::string Esc(const std::string& s) { std::string o; for (unsigned char c : s) { if (c == '"' || c == '\\') { o += '\\'; o += (char)c; } else if (c < 0x20) o += ' '; else o += (char)c; } return o; }

static void PostState() {
    std::string url, title; BOOL back = FALSE, fwd = FALSE;
    if (s_wv) {
        LPWSTR p = nullptr; if (SUCCEEDED(s_wv->get_Source(&p)) && p) { url = W2U(p); CoTaskMemFree(p); }
        p = nullptr; if (SUCCEEDED(s_wv->get_DocumentTitle(&p)) && p) { title = W2U(p); CoTaskMemFree(p); }
        s_wv->get_CanGoBack(&back); s_wv->get_CanGoForward(&fwd);
    }
    const std::string j = std::string("{\"type\":\"modsweb\",\"open\":") + (s_open ? "true" : "false") + ",\"url\":\"" + Esc(url) + "\",\"title\":\"" + Esc(title) +
        "\",\"loading\":" + (s_loading ? "true" : "false") + ",\"back\":" + (back ? "true" : "false") + ",\"forward\":" + (fwd ? "true" : "false") + "}";
    PostJs(U2W(j).c_str());
}
static void Scale() {   // the browser renders like the HTML layer (not by the monitor's scale on its own)
    if (!s_ctrl || s_scale <= 0.25 || s_scale > 8) return;
    ICoreWebView2Controller3* c3 = nullptr;
    if (SUCCEEDED(s_ctrl->QueryInterface(IID_ICoreWebView2Controller3, (void**)&c3)) && c3) {
        c3->put_ShouldDetectMonitorScaleChanges(FALSE); c3->put_RasterizationScale(s_scale); c3->Release();
    }
}
static void Place() {
    if (s_comp) {   // (in-frame: the second visual takes the place of the window)
        const bool show = s_open && s_ctrl && s_rect.right > s_rect.left + 50 && s_rect.bottom > s_rect.top + 50;
        if (show) {
            inframe::SetExtraRect(s_rect.left, s_rect.top, s_rect.right - s_rect.left, s_rect.bottom - s_rect.top);
            RECT b = {0, 0, s_rect.right - s_rect.left, s_rect.bottom - s_rect.top}; s_ctrl->put_Bounds(b); s_ctrl->put_IsVisible(TRUE);
        } else if (s_ctrl) s_ctrl->put_IsVisible(FALSE);
        inframe::SetExtraShown(show);
        return;
    }
    if (!s_win) return;
    const bool show = s_open && s_ctrl && s_rect.right > s_rect.left + 50 && s_rect.bottom > s_rect.top + 50;
    if (show) {
        SetWindowPos(s_win, HWND_TOP, s_rect.left, s_rect.top, s_rect.right - s_rect.left, s_rect.bottom - s_rect.top, SWP_SHOWWINDOW | SWP_NOACTIVATE);
        RECT b = {0, 0, s_rect.right - s_rect.left, s_rect.bottom - s_rect.top}; s_ctrl->put_Bounds(b); s_ctrl->put_IsVisible(TRUE);
    } else {
        if (s_ctrl) s_ctrl->put_IsVisible(FALSE);
        ShowWindow(s_win, SW_HIDE);
    }
}

// ---------------------------------------------------------------- downloads
struct Dl { ICoreWebView2DownloadOperation* op = nullptr; std::wstring path; std::string name, state = "progress"; long long received = 0, total = 0; ULONGLONG posted = 0; };
static std::map<int, Dl> s_dl; static int s_nextDl = 1;
static void PostDl(int id, bool force) {
    auto it = s_dl.find(id); if (it == s_dl.end()) return;
    Dl& d = it->second; const ULONGLONG now = GetTickCount64();
    if (!force && now - d.posted < 100) return;   // (at most 10 a second)
    d.posted = now;
    std::string j = "{\"type\":\"modsdl\",\"id\":" + std::to_string(id) + ",\"name\":\"" + Esc(d.name) + "\",\"state\":\"" + d.state + "\",\"received\":" +
        std::to_string(d.received) + ",\"total\":" + std::to_string(d.total) + "}";
    PostJs(U2W(j).c_str());
}
static void UpdateDl(int id, bool force) {
    auto it = s_dl.find(id); if (it == s_dl.end() || !it->second.op) return;
    Dl& d = it->second; INT64 r = 0, t = 0; COREWEBVIEW2_DOWNLOAD_STATE st = COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS;
    d.op->get_BytesReceived(&r); d.op->get_TotalBytesToReceive(&t); d.op->get_State(&st);
    d.received = r; d.total = t;
    const std::string was = d.state;
    d.state = st == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED ? "done" : st == COREWEBVIEW2_DOWNLOAD_STATE_INTERRUPTED ? "failed" : "progress";
    if (d.state == "failed") { COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON why = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NONE; d.op->get_InterruptReason(&why); if (why == COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_USER_CANCELED) d.state = "canceled"; }
    if (d.state != was) Log("mxb-mods browser: download %d %s (%lld bytes)", id, d.state.c_str(), (long long)r);
    PostDl(id, force || d.state != was);
}
struct DlBytes : HandlerBase<ICoreWebView2BytesReceivedChangedEventHandler> {
    int id; explicit DlBytes(int i) : HandlerBase(IID_ICoreWebView2BytesReceivedChangedEventHandler), id(i) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2DownloadOperation*, IUnknown*) override { UpdateDl(id, false); return S_OK; }
};
struct DlState : HandlerBase<ICoreWebView2StateChangedEventHandler> {
    int id; explicit DlState(int i) : HandlerBase(IID_ICoreWebView2StateChangedEventHandler), id(i) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2DownloadOperation*, IUnknown*) override { UpdateDl(id, true); return S_OK; }
};
static std::wstring DownloadDir() {   // <save path>\downloads (g_userIni = <save path>\mxb-ui\settings.ini)
    if (g_userIni.empty()) return L"";
    std::wstring ui = g_userIni.substr(0, g_userIni.find_last_of(L"\\/"));
    std::wstring d = ui.substr(0, ui.find_last_of(L"\\/")) + L"\\downloads";
    CreateDirectoryW(d.c_str(), nullptr);
    return d;
}
static std::wstring SafeName(std::wstring n) {
    for (auto& c : n) if (c < 32 || wcschr(L"<>:\"/\\|?*", c)) c = L'_';
    while (!n.empty() && (n.back() == L'.' || n.back() == L' ')) n.pop_back();
    if (n.empty()) n = L"download";
    if (n.size() > 120) n = n.substr(n.size() - 120);
    return n;
}
struct DlStart : HandlerBase<ICoreWebView2DownloadStartingEventHandler> {
    DlStart() : HandlerBase(IID_ICoreWebView2DownloadStartingEventHandler) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2*, ICoreWebView2DownloadStartingEventArgs* a) override {
        ICoreWebView2DownloadOperation* op = nullptr; a->get_DownloadOperation(&op); if (!op) return S_OK;
        LPWSTR p = nullptr; std::wstring def; if (SUCCEEDED(a->get_ResultFilePath(&p)) && p) { def = p; CoTaskMemFree(p); }
        std::wstring name = SafeName(def.substr(def.find_last_of(L"\\/") + 1)), dir = DownloadDir();
        if (!dir.empty()) {
            std::wstring path = dir + L"\\" + name, stem = name, ext;
            const size_t dot = name.find_last_of(L'.'); if (dot != std::wstring::npos && dot > 0) { stem = name.substr(0, dot); ext = name.substr(dot); }
            for (int k = 2; GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES && k < 1000; k++) path = dir + L"\\" + stem + L" (" + std::to_wstring(k) + L")" + ext;
            a->put_ResultFilePath(path.c_str()); def = path; name = path.substr(path.find_last_of(L"\\/") + 1);
        }
        a->put_Handled(TRUE);   // (no download bubble / Save dialog of the browser)
        const int id = s_nextDl++;
        Dl& d = s_dl[id]; d.op = op; d.path = def; d.name = W2U(name);
        EventRegistrationToken t;
        DlBytes* b = new DlBytes(id); op->add_BytesReceivedChanged(b, &t); b->Release();
        DlState* s = new DlState(id); op->add_StateChanged(s, &t); s->Release();
        Log("mxb-mods browser: download %d started", id);
        UpdateDl(id, true);
        return S_OK;
    }
};

// ---------------------------------------------------------------- the browser's events
struct NavStart : HandlerBase<ICoreWebView2NavigationStartingEventHandler> {
    NavStart() : HandlerBase(IID_ICoreWebView2NavigationStartingEventHandler) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* a) override {
        LPWSTR p = nullptr; std::wstring u; if (SUCCEEDED(a->get_Uri(&p)) && p) { u = p; CoTaskMemFree(p); }
        if (!Allowed(u)) { a->put_Cancel(TRUE); External(u); return S_OK; }
        s_loading = true; PostState(); return S_OK;
    }
};
struct NavDone : HandlerBase<ICoreWebView2NavigationCompletedEventHandler> {
    NavDone() : HandlerBase(IID_ICoreWebView2NavigationCompletedEventHandler) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs*) override { s_loading = false; PostState(); return S_OK; }
};
struct HistChanged : HandlerBase<ICoreWebView2HistoryChangedEventHandler> {
    HistChanged() : HandlerBase(IID_ICoreWebView2HistoryChangedEventHandler) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2*, IUnknown*) override { PostState(); return S_OK; }
};
struct NewWin : HandlerBase<ICoreWebView2NewWindowRequestedEventHandler> {
    NewWin() : HandlerBase(IID_ICoreWebView2NewWindowRequestedEventHandler) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* a) override {
        LPWSTR p = nullptr; std::wstring u; if (SUCCEEDED(a->get_Uri(&p)) && p) { u = p; CoTaskMemFree(p); }
        a->put_Handled(TRUE);   // (never a second window; pop-ups elsewhere - ads of the file hosts - are dropped)
        if (Allowed(u)) { if (s_wv) s_wv->Navigate(u.c_str()); } else Log("mxb-mods browser: a pop-up outside the allowed sites was blocked");
        return S_OK;
    }
};
static void Close();
struct Accel : HandlerBase<ICoreWebView2AcceleratorKeyPressedEventHandler> {
    Accel() : HandlerBase(IID_ICoreWebView2AcceleratorKeyPressedEventHandler) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2Controller*, ICoreWebView2AcceleratorKeyPressedEventArgs* a) override {
        COREWEBVIEW2_KEY_EVENT_KIND k; UINT vk = 0; a->get_KeyEventKind(&k); a->get_VirtualKey(&vk);
        if (k == COREWEBVIEW2_KEY_EVENT_KIND_KEY_DOWN && vk == VK_ESCAPE) { a->put_Handled(TRUE); Close(); }
        return S_OK;
    }
};
static void Init(ICoreWebView2Controller* c) {   // both ways: the controller is there - settings, events, the first page
        s_ctrl = c; c->AddRef(); c->get_CoreWebView2(&s_wv);
    if (!s_wv) { Log("mxb-mods browser: no view"); return; }
    ICoreWebView2Settings* st = nullptr;
    if (SUCCEEDED(s_wv->get_Settings(&st)) && st) {
        st->put_AreDevToolsEnabled(FALSE); st->put_IsStatusBarEnabled(FALSE);
        // the game's browser says so in its user agent (like the old MXB-WebUI): mxb-mods.com then offers "Connect Game" -
        // a code to link the account instead of typing the password in the game
        ICoreWebView2Settings2* st2 = nullptr;
        if (SUCCEEDED(st->QueryInterface(IID_ICoreWebView2Settings2, (void**)&st2)) && st2) {
            LPWSTR ua = nullptr;
            if (SUCCEEDED(st2->get_UserAgent(&ua)) && ua) {
                std::wstring u = ua; CoTaskMemFree(ua);
                if (u.find(L"MXB-WebUI/") == std::wstring::npos) u += L" MXB-WebUI/" + U2W(MXBUI_VERSION) + L" MXB-UI/" + U2W(MXBUI_VERSION);
                st2->put_UserAgent(u.c_str());
            }
            st2->Release();
        }
        st->Release();
    }
    EventRegistrationToken t;
    { NavStart* h = new NavStart(); s_wv->add_NavigationStarting(h, &t); h->Release(); }
    { NavDone* h = new NavDone(); s_wv->add_NavigationCompleted(h, &t); h->Release(); }
    { HistChanged* h = new HistChanged(); s_wv->add_HistoryChanged(h, &t); h->Release(); }
    { NewWin* h = new NewWin(); s_wv->add_NewWindowRequested(h, &t); h->Release(); }
    { Accel* h = new Accel(); s_ctrl->add_AcceleratorKeyPressed(h, &t); h->Release(); }
    ICoreWebView2_4* w4 = nullptr;
    if (SUCCEEDED(s_wv->QueryInterface(IID_ICoreWebView2_4, (void**)&w4)) && w4) { DlStart* h = new DlStart(); w4->add_DownloadStarting(h, &t); h->Release(); w4->Release(); }
    else Log("mxb-mods browser: WebView2 runtime without download events - downloads use the browser's own handling");
    s_wv->Navigate((s_pending.empty() ? std::wstring(kHome) : s_pending).c_str()); s_pending.clear();
    Scale(); Place();
    if (s_open) s_ctrl->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
    Log("mxb-mods browser ready%s", s_comp ? " (in the game's frame)" : "");
}
static LRESULT CALLBACK HostProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_SIZE && s_ctrl) { RECT b; GetClientRect(h, &b); s_ctrl->put_Bounds(b); }
    return DefWindowProcW(h, m, w, l);
}
static bool EnsureHost() {
    if (s_win) return true;
    if (!g_hwnd) return false;
    static bool reg = false;
    if (!reg) { WNDCLASSW wc = {}; wc.lpfnWndProc = HostProc; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"MXBUIModsBrowser"; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&wc); reg = true; }
    s_win = CreateWindowExW(0, L"MXBUIModsBrowser", L"", WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, 0, 0, 10, 10, g_hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
    return s_win != nullptr;
}
struct CtrlDone : HandlerBase<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler> {
    CtrlDone() : HandlerBase(IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler) {}
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr, ICoreWebView2Controller* c) override {
        s_creating = false;
        if (FAILED(hr) || !c) { Log("mxb-mods browser: could not start (0x%08lx)", hr); s_open = false; PostState(); return S_OK; }
        Init(c);
        return S_OK;
    }
};
struct CompCtrlDone : HandlerBase<ICoreWebView2CreateCoreWebView2CompositionControllerCompletedHandler> {
    CompCtrlDone() : HandlerBase(IID_ICoreWebView2CreateCoreWebView2CompositionControllerCompletedHandler) {}
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr, ICoreWebView2CompositionController* cc) override {
        s_creating = false;
        IUnknown* v = cc ? inframe::CreateExtraVisual() : nullptr;
        ICoreWebView2Controller* c = nullptr;
        if (SUCCEEDED(hr) && cc && v && SUCCEEDED(cc->put_RootVisualTarget(v)) && SUCCEEDED(cc->QueryInterface(IID_ICoreWebView2Controller, (void**)&c)) && c) {
            s_comp = cc; cc->AddRef();
            Init(c); c->Release();
            return S_OK;
        }
        Log("mxb-mods browser: could not start in the game's frame (0x%08lx)", hr);
        if (c) c->Release();
        s_open = false; PostState();
        return S_OK;
    }
};
// the controller: in the game's frame when the HTML layer is there (inframe), else a child window of the game window
static bool StartCtrl() {
    if (inframe::Active()) {
        ICoreWebView2Environment3* e3 = nullptr;
        if (SUCCEEDED(s_env->QueryInterface(IID_ICoreWebView2Environment3, (void**)&e3)) && e3) {
            CompCtrlDone* d = new CompCtrlDone();
            const HRESULT h = e3->CreateCoreWebView2CompositionController(g_hwnd, d); d->Release(); e3->Release();
            if (SUCCEEDED(h)) return true;
            Log("mxb-mods browser: composition controller failed (0x%08lx) - child window", h);
        }
    }
    if (!EnsureHost()) return false;
    CtrlDone* d = new CtrlDone();
    const HRESULT h2 = s_env->CreateCoreWebView2Controller(s_win, d); d->Release();
    return SUCCEEDED(h2);
}
struct EnvDone : HandlerBase<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler> {
    EnvDone() : HandlerBase(IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler) {}
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr, ICoreWebView2Environment* env) override {
        if (FAILED(hr) || !env) { Log("mxb-mods browser: no environment (0x%08lx)", hr); s_creating = false; s_open = false; PostState(); return S_OK; }
        s_env = env; env->AddRef();
        if (!StartCtrl()) { Log("mxb-mods browser: could not start"); s_creating = false; s_open = false; PostState(); }
        return S_OK;
    }
};
static void Create() {   // the browser's own environment (WebView2Loader.dll of the core is already loaded)
    typedef HRESULT (STDAPICALLTYPE *FnCreate)(PCWSTR, PCWSTR, ICoreWebView2EnvironmentOptions*, ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*);
    HMODULE l = GetModuleHandleW((g_assetDir + L"WebView2Loader.dll").c_str());
    FnCreate create = l ? (FnCreate)GetProcAddress(l, "CreateCoreWebView2EnvironmentWithOptions") : nullptr;
    if (!create) { Log("mxb-mods browser: WebView2 loader not found"); s_open = false; return; }
    s_creating = true;
    EnvDone* e = new EnvDone();
    const HRESULT hr = create(nullptr, (g_dataDir + L"WebView2-mods").c_str(), nullptr, e); e->Release();
    if (FAILED(hr)) { Log("mxb-mods browser: environment failed (0x%08lx)", hr); s_creating = false; s_open = false; }
}
static void Open(const std::wstring& url) {
    const std::wstring u = Allowed(url) ? url : std::wstring(kHome);
    s_open = true;
    if (!s_ctrl) {
        s_pending = u;
        if (!s_creating) { if (s_env) { s_creating = true; if (!StartCtrl()) { s_creating = false; s_open = false; } } else Create(); }
    } else { if (!url.empty()) s_wv->Navigate(u.c_str()); Place(); s_ctrl->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); }
    Log("mxb-mods browser opened");
    PostState();
}
static void Close() {
    if (!s_open) return;
    s_open = false; Place();
    if (s_capture) { s_capture = false; ReleaseCapture(); }
    s_inside = false;
    if (g_hwnd) SetFocus(g_hwnd);
    Log("mxb-mods browser closed");
    PostState();
}
// game thread, the game window's mouse messages while the browser is in the game's frame: over the browser (or a drag that began
// there) they go to it, with the point in its own coordinates. true = taken.
static bool Mouse(HWND h, UINT m, WPARAM w, UINT32 data, POINT pt) {
    if (!s_comp || !s_open) return false;
    const bool in = PtInRect(&s_rect, pt) != FALSE;
    if (!in && !s_capture) {
        if (s_inside) { s_inside = false; POINT z = {0, 0}; s_comp->SendMouseInput(COREWEBVIEW2_MOUSE_EVENT_KIND_LEAVE, COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS_NONE, 0, z); }
        return false;
    }
    s_inside = true;
    const bool down = m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN || m == WM_MBUTTONDOWN, up = m == WM_LBUTTONUP || m == WM_RBUTTONUP || m == WM_MBUTTONUP;
    if (down) { s_capture = true; SetCapture(h); if (s_ctrl) s_ctrl->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); }
    POINT p = {pt.x - s_rect.left, pt.y - s_rect.top};
    s_comp->SendMouseInput((COREWEBVIEW2_MOUSE_EVENT_KIND)m, (COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS)LOWORD(w), data, p);
    if (up && !(w & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON))) { s_capture = false; ReleaseCapture(); }
    return true;
}
static void FromPage(const std::string& s) {   // everything after "modsweb\t"
    if (s.rfind("open\t", 0) == 0) Open(U2W(s.substr(5)));
    else if (s.rfind("rect\t", 0) == 0) {   // CSS pixels of the area, the page's viewport (CSS px) and its devicePixelRatio
        double x, y, w, h, vw, vh, dpr = 0; RECT c = {0, 0, 0, 0};
        if (sscanf(s.c_str() + 5, "%lf\t%lf\t%lf\t%lf\t%lf\t%lf\t%lf", &x, &y, &w, &h, &vw, &vh, &dpr) >= 6 && vw > 0 && vh > 0 && g_hwnd && GetClientRect(g_hwnd, &c)) {
            const double sx = c.right / vw, sy = c.bottom / vh;   // (the HTML layer covers the client area exactly)
            s_rect = { (LONG)(x * sx + .5), (LONG)(y * sy + .5), (LONG)((x + w) * sx + .5), (LONG)((y + h) * sy + .5) };
            // the site scales with the game, not with Windows' display scaling (at 150 % on the laptop everything was
            // zoomed in): 1080 game pixels high = 100 %, like the game's own menus (they are sized by the resolution)
            (void)dpr;
            const double gs = std::clamp(c.bottom / 1080.0, 0.75, 2.5);
            if (c.bottom > 0 && fabs(gs - s_scale) > 0.01) { s_scale = gs; Scale(); }
            static int lines = 0; if (lines < 4) { lines++; Log("mxb-mods browser: area %ldx%ld px (client %ldx%ld, page %.0fx%.0f css, scale %.2f)", s_rect.right - s_rect.left, s_rect.bottom - s_rect.top, c.right, c.bottom, vw, vh, dpr); }
            Place();
        }
    }
    else if (s.rfind("cmd\t", 0) == 0) {
        const std::string c = s.substr(4);
        if (c == "close") Close();
        else if (!s_wv) return;
        else if (c == "back") s_wv->GoBack();
        else if (c == "forward") s_wv->GoForward();
        else if (c == "reload") s_wv->Reload();
        else if (c == "home") s_wv->Navigate(kHome);
        else if (c == "external") { LPWSTR p = nullptr; if (SUCCEEDED(s_wv->get_Source(&p)) && p) { std::wstring u = p; CoTaskMemFree(p); if (Mods(u)) detached::Open(u); } }
    }
    else if (s.rfind("dl\t", 0) == 0) {
        const std::string r = s.substr(3); const size_t t = r.find('\t'); if (t == std::string::npos) return;
        const std::string what = r.substr(0, t); const int id = atoi(r.c_str() + t + 1);
        auto it = s_dl.find(id); if (it == s_dl.end()) return;
        if (what == "cancel" && it->second.op) it->second.op->Cancel();
        else if (what == "reveal" && it->second.state == "done") { std::wstring a = L"/select,\"" + it->second.path + L"\""; ShellExecuteW(nullptr, L"open", L"explorer.exe", a.c_str(), nullptr, SW_SHOWNORMAL); }
        else if (what == "dismiss" && it->second.state != "progress") { if (it->second.op) it->second.op->Release(); s_dl.erase(it); }
    }
}
// game thread, once per frame: closed outside the menus; while open the game's menu gets no input (the caller holds g_htmlHover)
static bool Frame(bool menus) {
    if (s_open && !menus) Close();
    return s_open;
}
static void Stop() {   // (core unload)
    for (auto& kv : s_dl) if (kv.second.op) kv.second.op->Release();
    s_dl.clear();
    if (s_comp) { inframe::SetExtraShown(false); s_comp->Release(); s_comp = nullptr; }
    if (s_ctrl) { s_ctrl->Close(); s_ctrl->Release(); s_ctrl = nullptr; }
    if (s_wv) { s_wv->Release(); s_wv = nullptr; }
    if (s_env) { s_env->Release(); s_env = nullptr; }
    if (s_win) { DestroyWindow(s_win); s_win = nullptr; }
    s_open = false;
}

}   // namespace modsweb
