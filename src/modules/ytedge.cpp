// MXB-UI music module, taken over from the old UI (src/ytedge.cpp, handoff 02 "YouTube"). Change: the DevTools port is
// not fixed (9233) any more - Edge picks a free one (--remote-debugging-port=0) and writes it into DevToolsActivePort in
// its profile; read from there (also by a reloaded core). The links played are never logged.
//
// YouTube videos that may not be embedded (official music videos, labels): played on
// youtube.com itself in a hidden Microsoft Edge, controlled over Edge's DevTools protocol.
//
// The embedded player in the UI (ui/youtube.js) plays everything it may; on "not allowed to
// be embedded" it hands the video (and its playlist) over to this. Edge runs with its own
// profile (mxb_webui_data\edge-youtube) and a DevTools port on 127.0.0.1 only, in a job
// object (it ends with the game), its window parked off-screen like the Spotify player.
// A small script on every page of it keeps the volume at 0 until a fade-in (also during
// ads), skips ads when YouTube allows it, loops a single video and, on YouTube's cookie
// page, picks "reject all".
#include <windows.h>
#include <winhttp.h>

#include <atomic>
#include <mutex>
#include <string>
#include <vector>

#include "life.h"

void logf(const char* fmt, ...);

namespace ytedge {
namespace {
std::mutex g_mx;                 // Edge + its DevTools connection
std::string g_profile;
INTERNET_PORT g_port = 0;          // Edge's DevTools port (its profile's DevToolsActivePort)
INTERNET_PORT readPort() {           // (g_mx held)
    char b[64] = "";
    HANDLE f = CreateFileA((g_profile + "\\DevToolsActivePort").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return 0;
    DWORD got = 0; ReadFile(f, b, sizeof b - 1, &got, nullptr); CloseHandle(f); b[got] = 0;
    const int p = atoi(b);
    return p > 0 && p < 65536 ? (INTERNET_PORT)p : 0;
}
HANDLE g_job = nullptr;
HINTERNET g_ses = nullptr, g_con = nullptr, g_ws = nullptr;
int g_id = 0;
std::string g_scriptId;
std::string g_lastJs;                // the controller of the last play (set again when the page lacks it)
std::atomic<bool> g_active{false};   // something was handed over (for the exit fade)
std::atomic<bool> g_login{false};    // the user signs in to YouTube: the window is shown
std::string g_targetId;              // our tab (never another one of that Edge)

std::wstring widen(const std::string& s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n);
    return w;
}
std::string urlEnc(const std::string& s) {
    std::string o;
    for (unsigned char c : s) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
        else { char b[4]; snprintf(b, sizeof b, "%%%02X", c); o += b; }
    }
    return o;
}
std::string jsonQuote(const std::string& s) {
    std::string o = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
        else if (c < 32) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += (char)c;
    }
    return o + "\"";
}
// The JSON string starting at s[p] (the opening quote), unescaped.
std::string jsonStringAt(const std::string& s, size_t p) {
    std::string o;
    if (p >= s.size() || s[p] != '"') return o;
    for (size_t i = p + 1; i < s.size(); ++i) {
        char c = s[i];
        if (c == '"') break;
        if (c != '\\' || i + 1 >= s.size()) { o += c; continue; }
        c = s[++i];
        switch (c) {
            case 'n': o += '\n'; break;
            case 't': o += '\t'; break;
            case 'r': o += '\r'; break;
            case 'b': o += '\b'; break;
            case 'f': o += '\f'; break;
            case 'u': {
                if (i + 4 >= s.size()) break;
                unsigned cp = strtoul(s.substr(i + 1, 4).c_str(), nullptr, 16);
                i += 4;
                if (cp >= 0xD800 && cp < 0xDC00 && i + 6 < s.size() && s[i + 1] == '\\' && s[i + 2] == 'u') {
                    const unsigned lo = strtoul(s.substr(i + 3, 4).c_str(), nullptr, 16);
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    i += 6;
                }
                if (cp < 0x80) o += (char)cp;
                else if (cp < 0x800) { o += (char)(0xC0 | cp >> 6); o += (char)(0x80 | (cp & 63)); }
                else if (cp < 0x10000) { o += (char)(0xE0 | cp >> 12); o += (char)(0x80 | ((cp >> 6) & 63)); o += (char)(0x80 | (cp & 63)); }
                else { o += (char)(0xF0 | cp >> 18); o += (char)(0x80 | ((cp >> 12) & 63)); o += (char)(0x80 | ((cp >> 6) & 63)); o += (char)(0x80 | (cp & 63)); }
                break;
            }
            default: o += c;
        }
    }
    return o;
}
// The string value of "key" in a JSON text (first occurrence).
std::string jsonField(const std::string& s, const char* key) {
    const std::string k = std::string("\"") + key + "\"";
    size_t p = s.find(k);
    if (p == std::string::npos) return "";
    p = s.find(':', p + k.size());
    if (p == std::string::npos) return "";
    ++p;
    while (p < s.size() && isspace((unsigned char)s[p])) ++p;
    return jsonStringAt(s, p);
}

// One plain HTTP(S) GET; returns the status (0: no answer).
int httpGet(const wchar_t* host, INTERNET_PORT port, bool secure, const std::string& path, std::string& out,
            const wchar_t* headers = nullptr) {
    int status = 0;
    HINTERNET ses = WinHttpOpen(L"MXB-UI", secure ? WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY : WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0);
    if (!ses) return 0;
    WinHttpSetTimeouts(ses, 2000, 2000, 4000, 4000);
    HINTERNET con = WinHttpConnect(ses, host, port, 0);
    HINTERNET req = con ? WinHttpOpenRequest(con, L"GET", widen(path).c_str(), nullptr, nullptr, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                             secure ? WINHTTP_FLAG_SECURE : 0) : nullptr;
    if (req && WinHttpSendRequest(req, headers ? headers : WINHTTP_NO_ADDITIONAL_HEADERS, headers ? (DWORD)-1 : 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(req, nullptr)) {
        DWORD code = 0, sz = sizeof code;
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &sz, nullptr);
        status = (int)code;
        DWORD avail = 0;
        while (WinHttpQueryDataAvailable(req, &avail) && avail) {
            std::string chunk(avail, '\0');
            DWORD read = 0;
            if (!WinHttpReadData(req, chunk.data(), avail, &read) || !read) break;
            out.append(chunk.data(), read);
        }
    }
    if (req) WinHttpCloseHandle(req);
    if (con) WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);
    return status;
}

// ---------- Edge ----------
std::wstring edgePath() {
    for (const wchar_t* key : {L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\msedge.exe",
                               L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\chrome.exe"}) {
        wchar_t v[MAX_PATH] = L"";
        DWORD sz = sizeof v;
        for (HKEY root : {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER})
            if (RegGetValueW(root, key, nullptr, RRF_RT_REG_SZ, nullptr, v, &sz) == ERROR_SUCCESS && v[0]) return v;
    }
    return L"";
}
// Named per game process: a new core (after a swap) finds the same Edge.
HANDLE theJob() {   // (g_mx held)
    if (g_job) return g_job;
    const std::wstring name = L"MXB_UI_YouTube_" + std::to_wstring(GetCurrentProcessId());
    g_job = OpenJobObjectW(JOB_OBJECT_ALL_ACCESS, FALSE, name.c_str());
    if (!g_job) {
        g_job = CreateJobObjectW(nullptr, name.c_str());
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (g_job) SetInformationJobObject(g_job, JobObjectExtendedLimitInformation, &li, sizeof li);
    }
    return g_job;
}
bool runningLocked() {
    HANDLE job = theJob();
    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION ai{};
    return job && QueryInformationJobObject(job, JobObjectBasicAccountingInformation, &ai, sizeof ai, nullptr) && ai.ActiveProcesses > 0;
}
// Its windows out of sight but not hidden (Chromium gives no sound for a hidden window):
// off-screen tool windows, never activated; the game keeps the focus.
void parkWindows(HANDLE job) {
    static std::atomic<bool> watching{false};
    if (!job || watching.exchange(true)) return;
    const HWND game = GetForegroundWindow();
    life::spawn([game, job] {
        for (int i = 0; !life::quitting(); ++i) {
            JOBOBJECT_BASIC_ACCOUNTING_INFORMATION ai{};
            if (!QueryInformationJobObject(job, JobObjectBasicAccountingInformation, &ai, sizeof ai, nullptr) || !ai.ActiveProcesses) break;
            struct Ctx { HANDLE job; HWND game; } ctx{job, game};
            EnumWindows([](HWND w, LPARAM p) -> BOOL {
                const Ctx& c = *(const Ctx*)p;
                if (!IsWindowVisible(w) || GetWindow(w, GW_OWNER)) return TRUE;
                DWORD wp = 0;
                GetWindowThreadProcessId(w, &wp);
                HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, wp);
                BOOL in = FALSE;
                if (h) { IsProcessInJob(h, c.job, &in); CloseHandle(h); }
                if (!in) return TRUE;
                const LONG ex = GetWindowLongW(w, GWL_EXSTYLE);
                RECT r;
                GetWindowRect(w, &r);
                if (g_login) {   // signing in: a normal window in the middle of the screen, in front
                    if (r.left < -30000) {
                        ShowWindow(w, SW_HIDE);
                        SetWindowLongW(w, GWL_EXSTYLE, (ex & ~(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) | WS_EX_APPWINDOW);
                        const int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
                        SetWindowPos(w, HWND_TOP, (sw - 520) / 2, (sh - 720) / 2, 520, 720, 0);
                        ShowWindow(w, SW_SHOWNORMAL);
                        SetForegroundWindow(w);
                    }
                    return TRUE;
                }
                if (!(ex & WS_EX_TOOLWINDOW) || r.left > -30000) {
                    ShowWindow(w, SW_HIDE);
                    SetWindowLongW(w, GWL_EXSTYLE, (ex | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE) & ~WS_EX_APPWINDOW);
                    SetWindowPos(w, HWND_BOTTOM, -32000, -32000, 640, 400, SWP_NOACTIVATE);
                    ShowWindow(w, SW_SHOWNOACTIVATE);
                    if (c.game && IsWindow(c.game) && GetForegroundWindow() == w) SetForegroundWindow(c.game);
                }
                return TRUE;
            }, (LPARAM)&ctx);
            Sleep(i < 100 ? 50 : 1000);
        }
        watching = false;
    });
}
bool launchLocked() {
    if (runningLocked()) return true;
    const std::wstring exe = edgePath();
    if (exe.empty()) { logf("youtube: no Edge / Chrome found"); return false; }
    DeleteFileA((g_profile + "\\DevToolsActivePort").c_str());   // (a stale one of an earlier Edge)
    g_port = 0;
    std::wstring cmd = L"\"" + exe + L"\" --user-data-dir=\"" + widen(g_profile) + L"\" --remote-debugging-port=0" +
                       L" --app=about:blank --autoplay-policy=no-user-gesture-required --no-first-run --no-default-browser-check"
                       L" --disable-background-timer-throttling --disable-renderer-backgrounding --disable-backgrounding-occluded-windows"
                       L" --disable-extensions --disable-sync --disable-features=msImplicitSignin,msEdgeSyncConsent"   // (an own, bare profile: no synced extensions / tabs)
                       L" --window-position=-32000,-32000 --window-size=640,400";
    STARTUPINFOW si{sizeof si};
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_SHOWNOACTIVATE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi)) {
        logf("youtube: cannot start Edge (%lu)", GetLastError());
        return false;
    }
    if (HANDLE job = theJob()) AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    logf("youtube: Edge started (%lu)", pi.dwProcessId);
    return true;
}

// ---------- DevTools ----------
void closeWsLocked() {
    if (g_ws) { WinHttpWebSocketClose(g_ws, WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS, nullptr, 0); WinHttpCloseHandle(g_ws); g_ws = nullptr; }
    if (g_con) { WinHttpCloseHandle(g_con); g_con = nullptr; }
    if (g_ses) { WinHttpCloseHandle(g_ses); g_ses = nullptr; }
    g_scriptId.clear();
}
// The page's DevTools socket (Edge may still be starting: waited for).
bool connectLocked(int waitMs) {
    if (g_ws) return true;
    std::string path;
    for (int t = 0; t <= waitMs && !life::quitting(); t += 250) {
        std::string list;
        if (!g_port) g_port = readPort();
        if (g_port && httpGet(L"127.0.0.1", g_port, false, "/json/list", list) == 200) {
            for (size_t p = list.find("\"type\""); p != std::string::npos; p = list.find("\"type\"", p + 6)) {
                const size_t a = list.rfind('{', p), b = list.find('}', p);
                if (a == std::string::npos || b == std::string::npos) break;
                const std::string obj = list.substr(a, b - a);
                if (jsonField(obj, "type") != "page") continue;
                const std::string id = jsonField(obj, "id"), url = jsonField(obj, "url");
                // (newer Edge opens "--app=about:blank" as edge://newtab/: that is our tab too, 2026-12-07)
                if (g_targetId.empty() ? !(url.rfind("about:blank", 0) == 0 || url.rfind("edge://newtab", 0) == 0 || url.rfind("chrome://newtab", 0) == 0 ||
                                           url.find("youtube.com") != std::string::npos ||
                                           url.find("accounts.google.") != std::string::npos)
                                       : id != g_targetId) continue;
                g_targetId = id;
                const std::string ws = jsonField(obj, "webSocketDebuggerUrl");
                const size_t s = ws.find("/devtools/");
                if (s != std::string::npos) { path = ws.substr(s); break; }
            }
        }
        if (!path.empty()) break;
        Sleep(250);
    }
    if (path.empty()) return false;
    g_ses = WinHttpOpen(L"MXB-UI", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0);
    WinHttpSetTimeouts(g_ses, 2000, 2000, 5000, 5000);
    g_con = g_ses ? WinHttpConnect(g_ses, L"127.0.0.1", g_port, 0) : nullptr;
    HINTERNET req = g_con ? WinHttpOpenRequest(g_con, L"GET", widen(path).c_str(), nullptr, nullptr, nullptr, 0) : nullptr;
    if (req && WinHttpSetOption(req, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0) &&
        WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(req, nullptr))
        g_ws = WinHttpWebSocketCompleteUpgrade(req, 0);
    if (req) WinHttpCloseHandle(req);
    if (!g_ws) { closeWsLocked(); logf("youtube: no DevTools connection"); return false; }
    return true;
}
// One DevTools command; its answer (the whole message). False: no answer (connection dropped).
bool cdpLocked(const std::string& method, const std::string& params, std::string& out) {
    if (!g_ws) return false;
    const int id = ++g_id;
    const std::string msg = "{\"id\":" + std::to_string(id) + ",\"method\":\"" + method + "\",\"params\":" + (params.empty() ? "{}" : params) + "}";
    if (WinHttpWebSocketSend(g_ws, WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, (PVOID)msg.data(), (DWORD)msg.size()) != NO_ERROR) {
        closeWsLocked();
        return false;
    }
    const std::string want = "{\"id\":" + std::to_string(id) + ",";
    std::vector<char> buf(64 * 1024);
    for (int n = 0; n < 500; ++n) {
        std::string m;
        for (;;) {
            DWORD read = 0;
            WINHTTP_WEB_SOCKET_BUFFER_TYPE type;
            if (WinHttpWebSocketReceive(g_ws, buf.data(), (DWORD)buf.size(), &read, &type) != NO_ERROR || type == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) {
                closeWsLocked();
                return false;
            }
            m.append(buf.data(), read);
            if (type == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE || type == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE) break;
        }
        if (m.rfind(want, 0) == 0) { out = m; return true; }
    }
    return false;
}
// Runs JS in the page; its value as JSON text ("" = none / failed).
std::string evalLocked(const std::string& js) {
    std::string out;
    if (!cdpLocked("Runtime.evaluate", "{\"expression\":" + jsonQuote(js) + ",\"returnByValue\":true}", out)) return "";
    const size_t r = out.find("\"result\":{\"result\":");
    if (r == std::string::npos) return "";
    const size_t v = out.find("\"value\":", r);
    if (v == std::string::npos) return "";
    size_t p = v + 8;
    while (p < out.size() && isspace((unsigned char)out[p])) ++p;
    if (p < out.size() && out[p] == '"') return jsonStringAt(out, p);
    size_t e = p;
    while (e < out.size() && out[e] != '}' && out[e] != ',') ++e;
    return out.substr(p, e - p);
}

// The script on every page of that Edge (before YouTube's own): see the file comment.
const char* kController = R"JS(
(() => {
  const VOL = %VOL%, LOOP = %LOOP%, SHUF = %SHUF%;
  if (location.hostname.startsWith('consent.')) {   // YouTube's cookie page: "reject all" (only what is needed)
    const t = setInterval(() => {
      const b = [...document.querySelectorAll('button, input[type=submit]')].find(x =>
        /reject|ablehnen|refuser|rechazar|rifiuta|weiger/i.test((x.textContent || '') + ' ' + (x.getAttribute('aria-label') || '') + ' ' + (x.value || '')));
      if (b) { clearInterval(t); b.click(); }
    }, 300);
    return;
  }
  try { const n = Date.now(); localStorage.setItem('yt-player-volume', JSON.stringify({ data: JSON.stringify({ volume: 0, muted: false }), expiration: n + 864e5, creation: n })); } catch {}
  const P = () => document.getElementById('movie_player');
  const ad = () => !!document.querySelector('.ad-showing');
  const M = window.__mxb = {
    vol: VOL, fid: 0, wantFade: true,
    ramp(to, ms, then) {
      const p = P(); if (!p || !p.setVolume) return;
      const id = ++M.fid, from = p.getVolume(), t0 = performance.now();
      const st = () => {
        if (id !== M.fid) return;
        const k = Math.min(1, (performance.now() - t0) / ms);
        const e = to > from ? k * k : 1 - (1 - k) * (1 - k);
        p.setVolume(from + (to - from) * e);
        if (k < 1) setTimeout(st, 50); else if (then) then();
      };
      st();
    },
    pause() { ++M.fid; P()?.pauseVideo(); },
    resume(fade) { const p = P(); if (!p) return; if (fade) { ++M.fid; p.setVolume(0); M.wantFade = true; } p.playVideo(); },
    setVol(v) { M.vol = v; if (!M.wantFade) { ++M.fid; P()?.setVolume(v); } },
    seek(s) { P()?.seekTo(s, true); },
    loopOne: LOOP, loopAll: true,
    setRepeat(m) { M.loopOne = m === 'one' || LOOP && m !== 'off'; M.loopAll = m !== 'off'; P()?.setLoop?.(M.loopAll); },
    setShuffle(on) { P()?.setShuffle?.(on); },
    fadeOut(ms) { M.wantFade = false; M.ramp(0, ms, () => P()?.pauseVideo()); },
    next() { P()?.nextVideo(); },
    prev() { const p = P(); if (!p) return; p.getCurrentTime() > 3 || !(p.getPlaylist?.() || []).length ? p.seekTo(0) : p.previousVideo(); },
    state() {
      const p = P();
      if (!p || !p.getVideoData) return { ready: false, consent: location.hostname };
      const d = p.getVideoData() || {};
      return { ready: true, playing: p.getPlayerState() === 1, id: d.video_id || '', title: d.title || '', author: d.author || '', ad: ad(),
               t: ad() ? 0 : p.getCurrentTime(), d: ad() ? 0 : p.getDuration() };
    },
  };
  let shuffled = false;
  setInterval(() => {
    const p = P(); if (!p || !p.getPlayerState) return;
    if (p.isMuted?.()) p.unMute();
    const st = p.getPlayerState();
    if (ad()) { if (st === 1) { ++M.fid; p.setVolume(0); M.wantFade = true; } }   // (ads: silent)
    else if (st === 1 && M.wantFade) {
      M.wantFade = false;
      if (SHUF && !shuffled && p.setShuffle) { shuffled = true; p.setShuffle(true); }
      M.ramp(M.vol, 4000);
    }
    if (st === 0 && M.loopOne) { p.seekTo(0); p.playVideo(); }
    document.querySelector('.ytp-skip-ad-button, .ytp-ad-skip-button, .ytp-ad-skip-button-modern')?.click();
  }, 250);
})();
)JS";

std::string replaceAll(std::string s, const std::string& a, const std::string& b) {
    for (size_t p = s.find(a); p != std::string::npos; p = s.find(a, p + b.size())) s.replace(p, a.size(), b);
    return s;
}
}  // namespace

void init(const std::string& dataDir) {
    std::lock_guard<std::mutex> lk(g_mx);
    g_profile = dataDir + "\\edge-youtube";
}
bool running() { std::lock_guard<std::mutex> lk(g_mx); return runningLocked(); }
bool active() { return g_active && running(); }

// Plays a youtube.com watch / playlist address (Edge started if needed).
bool play(const std::string& url, int volume, bool loop, bool shuffle) {
    std::lock_guard<std::mutex> lk(g_mx);
    if (!launchLocked()) return false;
    parkWindows(theJob());
    if (!connectLocked(15000)) return false;
    std::string out;
    if (!g_scriptId.empty()) cdpLocked("Page.removeScriptToEvaluateOnNewDocument", "{\"identifier\":" + jsonQuote(g_scriptId) + "}", out);
    // YouTube's cookie question, answered "reject all" in advance (the script does it on the page too)
    cdpLocked("Network.setCookie", "{\"name\":\"SOCS\",\"value\":\"CAI\",\"domain\":\".youtube.com\",\"path\":\"/\",\"secure\":true}", out);
    std::string js = replaceAll(kController, "%VOL%", std::to_string(volume < 0 ? 0 : volume > 100 ? 100 : volume));
    js = replaceAll(js, "%LOOP%", loop ? "true" : "false");
    js = replaceAll(js, "%SHUF%", shuffle ? "true" : "false");
    g_lastJs = js;
    // (newer Edge starts on edge://newtab/: from there the script added below did not reach the YouTube page - first a
    // plain page, 2026-12-07)
    out.clear();
    if (evalLocked("location.protocol") != "https:") { cdpLocked("Page.navigate", "{\"url\":\"about:blank\"}", out); Sleep(400); }
    out.clear();
    if (cdpLocked("Page.addScriptToEvaluateOnNewDocument", "{\"source\":" + jsonQuote(js) + "}", out)) g_scriptId = jsonField(out, "identifier");
    out.clear();
    const bool ok = cdpLocked("Page.navigate", "{\"url\":" + jsonQuote(url) + "}", out);
    g_active = ok;
    logf("youtube: Edge plays the link: %s", ok ? "ok" : "failed");   // (the link itself is never logged)
    return ok;
}
// pause | resume | resumefade | next | prev | volume (v) | fadeout (v = ms)
void cmd(const std::string& c, int v) {
    std::lock_guard<std::mutex> lk(g_mx);
    if (!runningLocked() || !connectLocked(0)) return;
    std::string js;
    if (c == "pause") js = "__mxb.pause()";
    else if (c == "resume") js = "__mxb.resume(false)";
    else if (c == "resumefade") js = "__mxb.resume(true)";
    else if (c == "next") js = "__mxb.next()";
    else if (c == "prev") js = "__mxb.prev()";
    else if (c == "volume") js = "__mxb.setVol(" + std::to_string(v) + ")";
    else if (c == "fadeout") js = "__mxb.fadeOut(" + std::to_string(v) + ")";
    else if (c == "seek") js = "__mxb.seek(" + std::to_string(v) + ")";
    else if (c == "shuffle") js = std::string("__mxb.setShuffle(") + (v ? "true" : "false") + ")";
    else if (c == "repeat") js = std::string("__mxb.setRepeat('") + (v == 1 ? "one" : v == 0 ? "off" : "all") + "')";
    else return;
    evalLocked("window.__mxb && " + js + ", 1");
}
// {"running":bool,"s":{ready,playing,id,title,author,ad}}  ("busy" while Edge starts)
std::string stateJson() {
    std::unique_lock<std::mutex> lk(g_mx, std::try_to_lock);
    if (!lk.owns_lock()) return "{\"running\":true,\"busy\":true}";
    if (!runningLocked()) return "{\"running\":false}";
    if (!connectLocked(0)) return "{\"running\":true,\"s\":{\"ready\":false}}";
    std::string s = evalLocked("JSON.stringify(window.__mxb ? __mxb.state() : { ready: false, yt: location.hostname.endsWith('youtube.com') && !location.hostname.startsWith('consent.') })");
    // a YouTube page without our controller (it did not get the script added for new pages): set it in now
    if (!g_login && s.find("\"yt\":true") != std::string::npos && !g_lastJs.empty()) { evalLocked(g_lastJs + ";1"); logf("youtube: controller set into the page"); }
    return std::string("{\"running\":true,\"s\":") + (s.empty() || s[0] != '{' ? "{\"ready\":false}" : s) + "}";
}
// YouTube sign-in (Premium: no ads): Google's sign-in page in that Edge, shown; the user signs in.
bool login() {
    std::lock_guard<std::mutex> lk(g_mx);
    if (!launchLocked()) return false;
    g_login = true;
    parkWindows(theJob());
    if (!connectLocked(15000)) { g_login = false; return false; }
    std::string out;
    evalLocked("window.__mxb && __mxb.pause(), 1");
    g_active = false;
    // our player script stays off Google's sign-in page: removed before it is opened (added again by the next play)
    if (!g_scriptId.empty()) { cdpLocked("Page.removeScriptToEvaluateOnNewDocument", "{\"identifier\":" + jsonQuote(g_scriptId) + "}", out); g_scriptId.clear(); }
    out.clear();
    return cdpLocked("Page.navigate", "{\"url\":\"https://accounts.google.com/ServiceLogin?service=youtube&continue=https%3A%2F%2Fwww.youtube.com%2F\"}", out);
}
// Signed in to YouTube in that Edge? (its login cookie)
bool signedInLocked() {
    std::string out;
    if (!cdpLocked("Network.getCookies", "{\"urls\":[\"https://www.youtube.com/\"]}", out)) return false;
    return out.find("\"SAPISID\"") != std::string::npos || out.find("\"__Secure-3PAPISID\"") != std::string::npos;
}
// The sign-in is over (the user says so): window away again; signed in?
bool loginDone() {
    std::lock_guard<std::mutex> lk(g_mx);
    g_login = false;
    if (!runningLocked() || !connectLocked(3000)) return false;
    const bool ok = signedInLocked();
    std::string out;
    cdpLocked("Page.navigate", "{\"url\":\"about:blank\"}", out);
    logf("youtube: sign-in %s", ok ? "ok" : "not signed in");
    return ok;
}
// Signs out of YouTube there (all of that Edge's cookies).
void logout() {
    std::lock_guard<std::mutex> lk(g_mx);
    if (!launchLocked() || !connectLocked(15000)) return;
    std::string out;
    cdpLocked("Network.clearBrowserCookies", "{}", out);
    logf("youtube: signed out");
}
void stop() {
    std::lock_guard<std::mutex> lk(g_mx);
    closeWsLocked();
    if (HANDLE job = theJob()) TerminateJobObject(job, 0);
    g_active = false;
    g_login = false;
    g_targetId.clear();
    g_port = 0;
}
// A video's / playlist's title (YouTube's oEmbed), "" = unknown.
std::string title(const std::string& url) {
    std::string out;
    if (httpGet(L"www.youtube.com", INTERNET_DEFAULT_HTTPS_PORT, true, "/oembed?format=json&url=" + urlEnc(url), out) == 200) {
        const std::string t = jsonField(out, "title");
        if (!t.empty()) return t;
    }
    // (playlists: oEmbed may not know them - the playlist page's og:title; cookie question answered "reject all")
    const size_t l = url.find("list=");
    if (l == std::string::npos) return "";
    std::string id;
    for (size_t i = l + 5; i < url.size() && (isalnum((unsigned char)url[i]) || url[i] == '-' || url[i] == '_'); ++i) id += url[i];
    out.clear();
    if (id.empty() || httpGet(L"www.youtube.com", INTERNET_DEFAULT_HTTPS_PORT, true, "/playlist?list=" + id + "&hl=en", out,
                              L"Cookie: SOCS=CAI\r\nAccept-Language: en\r\n") != 200) return "";
    const size_t m = out.find("<meta property=\"og:title\" content=\"");
    if (m == std::string::npos) return "";
    const size_t a = m + 35, b = out.find('"', a);
    if (b == std::string::npos) return "";
    std::string t = out.substr(a, b - a), o;   // (HTML entities: the common ones)
    for (size_t i = 0; i < t.size(); ++i) {
        if (t[i] != '&') { o += t[i]; continue; }
        const size_t e = t.find(';', i);
        if (e == std::string::npos || e - i > 8) { o += t[i]; continue; }
        const std::string n = t.substr(i + 1, e - i - 1);
        if (n == "amp") o += '&'; else if (n == "quot") o += '"'; else if (n == "#39" || n == "apos") o += '\''; else if (n == "lt") o += '<'; else if (n == "gt") o += '>';
        else if (!n.empty() && n[0] == '#') { const unsigned cp = n.size() > 1 && n[1] == 'x' ? strtoul(n.c_str() + 2, nullptr, 16) : strtoul(n.c_str() + 1, nullptr, 10);
            if (cp < 0x80) o += (char)cp; else if (cp < 0x800) { o += (char)(0xC0 | cp >> 6); o += (char)(0x80 | (cp & 63)); }
            else { o += (char)(0xE0 | cp >> 12); o += (char)(0x80 | ((cp >> 6) & 63)); o += (char)(0x80 | (cp & 63)); } }
        else { o += t.substr(i, e - i + 1); }
        i = e;
    }
    return o;
}
}  // namespace ytedge
