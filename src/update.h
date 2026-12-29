// Self-update of the core (included once by htmlui.cpp). Flow:
//   check   update.json + update.json.sig from update_url (htmlui.ini; default: the GitHub release "updates" of dmkrtz/mxb-ui)
//           -> signature (updsig.h, public key in the plugin) -> newer than this core? -> page shows the offer
//   install ZIP (SHA-256 from the signed update.json) -> extracted with Windows' own tar.exe into
//           %LOCALAPPDATA%\MXBikesHtmlUI\versions\<x.y.z>\ -> core file checked against the signed hash
//           -> versions\active.txt -> the loader replaces the core at the start of the next frame (hot reload)
// Network and disk work run on a background thread; the game thread only exchanges a small state.
// Nothing is installed whose signature or hash does not match. An update that needs a newer loader
// ("min_loader") is only pointed out (full installer), because the loader lies in Program Files.
#pragma once
#include <winhttp.h>
#include "updsig.h"
#include <set>
#include <map>

namespace update {

enum State { Idle, Checking, None, Available, Downloading, Installing, Ready, Failed, NeedsInstaller };
static const char* kStateName[] = { "idle", "checking", "none", "available", "downloading", "installing", "ready", "error", "installer" };

static CRITICAL_SECTION cs; static bool csInit = false;
struct Lock { Lock() { EnterCriticalSection(&cs); } ~Lock() { LeaveCriticalSection(&cs); } };
// shared with the worker thread (under cs)
static State state = Idle; static int progress = 0; static bool changed = false;
static std::string offerVersion, offerNotes, offerJson, offerSig, error;
static std::wstring readyDir;
// game thread only
static HANDLE worker = nullptr; static volatile LONG cancel = 0;
static bool silent = true;          // automatic check at start: show only an offer, no "up to date"/errors
static ULONGLONG lastCheck = 0;     // tick of the last finished check (0 = none yet) - for the checks during play
static std::string checkedAt;       // its local time "HH:MM" for the Menus page
static bool reloadAsked = false;

// update channel (the player's settings.ini, update_channel): "stable" (default) = only tested and confirmed releases,
// "preview" = every release. The preview description lies next to the stable one: update.json -> update-preview.json
// (players who only want stable releases should not get every small update)
static std::string Channel() {
    if (g_userIni.empty()) return "stable";
    wchar_t b[32]; GetPrivateProfileStringW(L"htmlui", L"update_channel", L"stable", b, 32, g_userIni.c_str());
    return W2U(b) == "preview" ? "preview" : "stable";
}
// per plugin (Settings > Interface > Plugin Updates): settings.ini update_channel_<id> = stable | preview; missing = the global channel
static std::string PlugChannelSet(const std::string& id) {
    if (g_userIni.empty()) return "";
    wchar_t b[32]; GetPrivateProfileStringW(L"htmlui", U2W("update_channel_" + id).c_str(), L"", b, 32, g_userIni.c_str());
    const std::string v = W2U(b); return v == "preview" || v == "stable" ? v : "";
}
static std::string PlugChannel(const std::string& id) { const std::string v = PlugChannelSet(id); return v.empty() ? Channel() : v; }
static std::wstring UpdateUrl() {
    std::wstring u = g_cfg.updateUrl;
    if (Channel() != "preview") return u;
    size_t q = u.find(L'?'), end = q == std::wstring::npos ? u.size() : q;
    if (end >= 5 && _wcsnicmp(u.c_str() + end - 5, L".json", 5) == 0) u.insert(end - 5, L"-preview");
    return u;
}
static std::string Mode() {   // "start" (ask at start, default) or "off"
    if (g_userIni.empty()) return "start";
    wchar_t b[32]; GetPrivateProfileStringW(L"htmlui", L"update_check", L"start", b, 32, g_userIni.c_str());
    return W2U(b) == "off" ? "off" : "start";
}
// minutes between the checks during play (the player's settings.ini, update_interval): 30 (default) or 1 (to try the
// pop-up quickly)
static int IntervalMin() {
    if (g_userIni.empty()) return 30;
    int m = (int)GetPrivateProfileIntW(L"htmlui", L"update_interval", 30, g_userIni.c_str());
    return m == 1 ? 1 : 30;
}
static std::string Skipped() {
    if (g_userIni.empty()) return "";
    wchar_t b[512]; GetPrivateProfileStringW(L"htmlui", L"update_skip", L"", b, 512, g_userIni.c_str());
    return W2U(b);
}
static void Set(State s, const std::string& err = "") { Lock l; state = s; error = err; changed = true; }

// --- HTTPS GET (WinHTTP, redirects followed, size limited)
static bool HttpGet(const std::wstring& url, std::vector<unsigned char>& out, size_t maxSize, bool reportProgress, std::string& err) {
    URL_COMPONENTS u = {}; u.dwStructSize = sizeof u;
    wchar_t host[256] = {}, path[2048] = {};
    u.lpszHostName = host; u.dwHostNameLength = 255; u.lpszUrlPath = path; u.dwUrlPathLength = 2047;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u) || u.nScheme != INTERNET_SCHEME_HTTPS) { err = "update_url must be https"; return false; }
    std::wstring ua = L"MXB-UI/" + U2W(MXBUI_VERSION);
    HINTERNET s = WinHttpOpen(ua.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) { err = "network not available"; return false; }
    WinHttpSetTimeouts(s, 10000, 10000, 15000, 30000);
    HINTERNET c = WinHttpConnect(s, host, u.nPort, 0);
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    bool ok = false;
    BOOL sent = r && WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
    if (r && !sent && GetLastError() == ERROR_WINHTTP_CLIENT_AUTH_CERT_NEEDED) {   // the server offers client certificates (optional): answer "none"
        WinHttpSetOption(r, WINHTTP_OPTION_CLIENT_CERT_CONTEXT, WINHTTP_NO_CLIENT_CERT_CONTEXT, 0);
        sent = WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
    }
    if (sent && WinHttpReceiveResponse(r, nullptr)) {
        DWORD code = 0, len = sizeof code;
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &len, WINHTTP_NO_HEADER_INDEX);
        if (code != 200) err = "server answered " + std::to_string(code);
        else {
            DWORD total = 0; len = sizeof total;
            WinHttpQueryHeaders(r, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &total, &len, WINHTTP_NO_HEADER_INDEX);
            out.clear(); ok = true;
            for (;;) {
                if (cancel) { ok = false; err = "cancelled"; break; }
                DWORD avail = 0; if (!WinHttpQueryDataAvailable(r, &avail)) { ok = false; err = "download interrupted"; break; }
                if (!avail) break;
                size_t at = out.size(); if (at + avail > maxSize) { ok = false; err = "file too large"; break; }
                out.resize(at + avail); DWORD got = 0;
                if (!WinHttpReadData(r, out.data() + at, avail, &got)) { ok = false; err = "download interrupted"; break; }
                out.resize(at + got);
                if (reportProgress && total) { Lock l; int p = (int)(100.0 * out.size() / total); if (p != progress) { progress = p; changed = true; } }
            }
        }
    } else if (err.empty()) err = "server not reachable (" + std::to_string(GetLastError()) + ")";
    if (r) WinHttpCloseHandle(r); if (c) WinHttpCloseHandle(c); WinHttpCloseHandle(s);
    return ok;
}
static std::wstring Sibling(const std::wstring& url, const std::string& file) {   // file next to update.json
    size_t q = url.find(L'?'); std::wstring base = url.substr(0, q);
    return base.substr(0, base.find_last_of(L'/') + 1) + U2W(file);
}
static bool SafeName(const std::string& s) {
    if (s.empty() || s.size() > 100) return false;
    for (char c : s) if (!(isalnum((unsigned char)c) || c == '.' || c == '-' || c == '_')) return false;
    return s.find("..") == std::string::npos;
}

// --- plugin descriptions written by hand or by a tool (not only by toolsSign-Update.ps1)
// JSON without the insignificant whitespace (and without a UTF-8 BOM that an editor adds), so the loose field lookups
// (upd::JsonStr / JsonNum) also work for a hand-written .update file or an unsigned description
static std::string JsonCompact(const std::string& j) {
    std::string o; o.reserve(j.size()); size_t i = 0;
    if (j.size() >= 3 && (unsigned char)j[0] == 0xEF && (unsigned char)j[1] == 0xBB && (unsigned char)j[2] == 0xBF) i = 3;
    bool str = false;
    for (; i < j.size(); i++) {
        const char c = j[i];
        if (str) { o += c; if (c == '\\' && i + 1 < j.size()) o += j[++i]; else if (c == '"') str = false; }
        else if (c == '"') { str = true; o += c; }
        else if (c != ' ' && c != '\t' && c != '\r' && c != '\n') o += c;
    }
    return o;
}
// "https://host[:port]/path" -> "host" (lower case, no port); empty = not a usable address
static std::string UrlHost(const std::string& u) {
    if (u.rfind("https://", 0) != 0) return "";
    size_t e = u.find_first_of("/?#", 8); std::string h = u.substr(8, e == std::string::npos ? e : e - 8);
    const size_t c = h.find(':'); if (c != std::string::npos) h.resize(c);
    for (auto& ch : h) { if (ch >= 'A' && ch <= 'Z') ch = (char)(ch + 32); if (!(isalnum((unsigned char)ch) || ch == '.' || ch == '-')) return ""; }
    if (h.empty() || h.front() == '.' || h.back() == '.' || h.find("..") != std::string::npos) return "";
    return h;
}
static bool SafeHttpsUrl(const std::string& u) {   // an address a description may name: https, no blanks / quotes / control characters / user info
    if (u.size() > 512 || UrlHost(u).empty()) return false;
    for (unsigned char c : u) if (c <= 0x20 || c >= 0x7f || c == '"' || c == '\\' || c == '<' || c == '>' || c == '`') return false;
    const size_t e = u.find_first_of("/?#", 8); return u.substr(8, e == std::string::npos ? e : e - 8).find('@') == std::string::npos;
}
// A description may carry its signature itself: the LAST member is "sig":"<base64 of r|s>" written exactly as ,"sig":"..." before
// the closing brace. What is signed: the text up to (not including) that comma, followed by "}". Without it the signature lies next to
// the description as <name>.json.sig (over the whole file), as before.
static bool SplitSig(const std::string& raw, std::string& signedPart, std::string& sig) {
    size_t e = raw.size(); while (e && (raw[e - 1] == ' ' || raw[e - 1] == '\t' || raw[e - 1] == '\r' || raw[e - 1] == '\n')) e--;
    if (e < 2 || raw[e - 1] != '}' || raw[e - 2] != '"') return false;
    const size_t at = raw.rfind(",\"sig\":\"", e); if (at == std::string::npos) return false;
    const std::string b = raw.substr(at + 8, e - 2 - (at + 8));
    if (b.empty() || b.size() > 200) return false;
    for (char c : b) if (!(isalnum((unsigned char)c) || c == '+' || c == '/' || c == '=')) return false;
    signedPart = raw.substr(0, at) + "}"; sig = b; return true;
}

// --- worker: check (and with install=true also download + install)
static bool Fetch(std::string& json, std::string& sig, std::string& err) {
    std::vector<unsigned char> j, s;
    // a changing query on every check: no cache on the way (http.sys kernel cache, CDN, proxy) can answer with an old
    // update.json - seen 2026-12-06: IIS served the previous version for minutes after a release
    std::wstring url = UpdateUrl(), base = url.substr(0, url.find(L'?'));
    const std::wstring bust = L"?t=" + std::to_wstring(GetTickCount64());
    if (!HttpGet(base + bust, j, 1 << 20, false, err)) return false;
    if (!HttpGet(base + L".sig" + bust, s, 4096, false, err)) { err = "signature missing: " + err; return false; }
    json.assign(j.begin(), j.end()); sig.assign(s.begin(), s.end());
    if (!upd::VerifySignature(json.data(), json.size(), sig.c_str())) { err = "signature invalid - update ignored"; return false; }
    return true;
}
static bool RemoveTree(const std::wstring& dir) {   // only below versions\, no reparse points
    if (dir.find(g_dataDir + L"versions\\") != 0) return false;
    DWORD a = GetFileAttributesW(dir.c_str());
    if (a == INVALID_FILE_ATTRIBUTES) return true;
    if (a & FILE_ATTRIBUTE_REPARSE_POINT) return RemoveDirectoryW(dir.c_str()) != FALSE;
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((dir + L"*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            std::wstring n = fd.cFileName; if (n == L"." || n == L"..") continue;
            std::wstring p = dir + n;
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) RemoveTree(p + L"\\");
            else if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) RemoveDirectoryW(p.c_str());
            else { SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL); DeleteFileW(p.c_str()); }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    return RemoveDirectoryW(dir.c_str()) != FALSE;
}
static bool WriteBytes(const std::wstring& p, const void* d, size_t n) {
    FILE* f = _wfopen(p.c_str(), L"wb"); if (!f) return false;
    bool ok = fwrite(d, 1, n, f) == n; fclose(f); return ok;
}
static bool Extract(const std::wstring& zip, const std::wstring& dir, std::string& err) {   // Windows' tar.exe (bsdtar: no absolute paths, no "..")
    wchar_t sys[MAX_PATH]; GetSystemDirectoryW(sys, MAX_PATH);
    std::wstring exe = std::wstring(sys) + L"\\tar.exe";
    if (GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES) { err = "tar.exe missing (Windows 10 1803 or newer needed)"; return false; }
    std::wstring cmd = L"\"" + exe + L"\" -xf \"" + zip + L"\" -C \"" + dir.substr(0, dir.size() - 1) + L"\"";
    STARTUPINFOW si = {}; si.cb = sizeof si; PROCESS_INFORMATION pi = {};
    std::vector<wchar_t> buf(cmd.begin(), cmd.end()); buf.push_back(0);
    if (!CreateProcessW(exe.c_str(), buf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) { err = "could not start tar.exe"; return false; }
    DWORD w = WaitForSingleObject(pi.hProcess, 120000), code = 1;
    if (w == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &code); else TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    if (code != 0) { err = "unpacking failed"; return false; }
    return true;
}
// The update may carry other plugins of the same author (MXB TrackTalk, MXB Runtime Fixes): <update>\plugins\ -> the game's plugins
// folder; since 1.1.0 the package carries only mxb_htmlui.dlo (those two update from their own channels). Only these names, never through a reparse point.
// A file the game has loaded (the .dlo, its WebView2Loader.dll) cannot be overwritten but renamed: it goes to <name>.old and is
// deleted at the next update; the new one is used at the next game start. Installed once by an update - a player who deletes
// TrackTalk / the runtime fixes later does not get them back (markers <data>\tracktalk.installed, <data>\fixes.installed).
// (every plugin with its data folder named like it - mxb_htmlui.dlo + mxb_htmlui_data, mxb_tracktalk.dlo +
// mxb_tracktalk_data; the loader mxb_htmlui.dlo comes along: version 5 knows the new folder name)
static const wchar_t* kOwnPlugins[] = { L"mxb_htmlui.dlo", L"mxb_tracktalk.dlo", L"mxb_tracktalk_data", L"mxb_fixes.dlo" };
static bool CopyReplace(const std::wstring& from, const std::wstring& to) {
    // Finish copying before touching the installed file. Never reuse another worker's staging file.
    const std::wstring stage = to + L".pending-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetCurrentThreadId());
    const DWORD attrs = GetFileAttributesW(to.c_str());
    if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_READONLY))) return false;
    if (!CopyFileW(from.c_str(), stage.c_str(), TRUE)) return false;
    if (MoveFileExW(stage.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    // A mapped DLL may allow a rename but forbid replacement. Keep any earlier backup intact.
    const std::wstring old = to + L".old";
    if (attrs != INVALID_FILE_ATTRIBUTES && MoveFileW(to.c_str(), old.c_str())) {
        if (MoveFileW(stage.c_str(), to.c_str())) return true;
        if (!MoveFileW(old.c_str(), to.c_str())) Log("update: restore failed, original retained at %ls", old.c_str());
    }
    DeleteFileW(stage.c_str());
    return false;
}
static bool CopyTree(const std::wstring& from, const std::wstring& to, int depth) {   // from / to without a trailing backslash
    if (depth > 8) return false;
    const DWORD a = GetFileAttributesW(from.c_str());
    if (a == INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
    if (!(a & FILE_ATTRIBUTE_DIRECTORY)) return CopyReplace(from, to);
    const DWORD t = GetFileAttributesW(to.c_str());
    if (t != INVALID_FILE_ATTRIBUTES && (t & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
    CreateDirectoryW(to.c_str(), nullptr);
    bool ok = true; WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((from + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return false;
    do {
        std::wstring n = fd.cFileName; if (n == L"." || n == L"..") continue;
        if (n.size() > 4 && n.compare(n.size() - 4, 4, L".old") == 0) continue;
        ok = CopyTree(from + L"\\" + n, to + L"\\" + n, depth + 1) && ok;
    } while (FindNextFileW(h, &fd));
    if (GetLastError() != ERROR_NO_MORE_FILES) ok = false;
    FindClose(h);
    return ok;
}
static bool HasReplacement(const std::wstring& backup) {
    const DWORD a = GetFileAttributesW(backup.substr(0, backup.size() - 4).c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
}
static void DeleteOld(const std::wstring& dir, int depth) {   // the <name>.old files of the last update (now free)
    if (depth > 8) return;
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd); if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring n = fd.cFileName, p = dir + L"\\" + n; if (n == L"." || n == L"..") continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) DeleteOld(p, depth + 1);
        else if (n.size() > 4 && n.compare(n.size() - 4, 4, L".old") == 0 && HasReplacement(p)) { SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL); DeleteFileW(p.c_str()); }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}
// a game plugin file (.dlo) that is the same as the installed one (ignoring the build time stamp and checksum in its header):
// nothing to copy, no restart (TrackTalk hot-swappable - only a new loader needs the game restarted)
static bool SamePlugin(const std::wstring& a, const std::wstring& b) {
    std::vector<unsigned char> x, y;
    auto read = [](const std::wstring& f, std::vector<unsigned char>& v) {
        HANDLE h = CreateFileW(f.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) return false;
        LARGE_INTEGER sz; bool ok = GetFileSizeEx(h, &sz) && sz.QuadPart > 0 && sz.QuadPart < (32ll << 20);
        if (ok) { v.resize((size_t)sz.QuadPart); DWORD got = 0; ok = ReadFile(h, v.data(), (DWORD)v.size(), &got, nullptr) && got == v.size(); }
        CloseHandle(h); return ok;
    };
    if (!read(a, x) || !read(b, y) || x.size() != y.size() || x.size() < 0x200) return false;
    auto blank = [](std::vector<unsigned char>& v) {
        const uint32_t pe = *(const uint32_t*)&v[0x3c];
        if (pe + 0x5c < v.size()) { memset(&v[pe + 8], 0, 4); memset(&v[pe + 0x58], 0, 4); }   // (TimeDateStamp, CheckSum)
    };
    blank(x); blank(y);
    return x == y;
}
// what a game restart is needed for (game plugins are loaded only at the game's start): kept in the process environment
// (MXBUI_RESTART_NOTE - survives the core's reload after an update, gone after a real restart), shown as a notice in the main menu
static void InstallOwnPlugins(const std::wstring& verDir) {
    const std::wstring src = verDir + L"plugins", marker = g_dataDir + L"tracktalk.installed";
    if (GetFileAttributesW(src.c_str()) == INVALID_FILE_ATTRIBUTES || g_pluginDir.empty()) return;
    // (once per version - also when the core of this version starts again). "plugins2.done": written only by cores that know
    // every own plugin of today (MXB Runtime Fixes since 1.0.22) - the update to 1.0.22 was unpacked by the older core, which
    // wrote "plugins.done" without copying mxb_fixes.dlo, and 1.0.22 then skipped it: the runtime fixes were never installed
    const std::wstring done = verDir + L"plugins2.done";
    if (GetFileAttributesW(done.c_str()) != INVALID_FILE_ATTRIBUTES) return;
    std::wstring plug = g_pluginDir; if (plug.back() == L'\\' || plug.back() == L'/') plug.pop_back();
    const DWORD pa = GetFileAttributesW(plug.c_str());
    if (pa == INVALID_FILE_ATTRIBUTES || (pa & FILE_ATTRIBUTE_REPARSE_POINT)) return;
    const bool present = GetFileAttributesW((plug + L"\\mxb_tracktalk.dlo").c_str()) != INVALID_FILE_ATTRIBUTES;
    const bool before = GetFileAttributesW(marker.c_str()) != INVALID_FILE_ATTRIBUTES;
    if (!present && before) Log("update: TrackTalk was removed by the player - not installed again");
    // MXB Runtime Fixes: the same rule (removed by the player = stays removed)
    const std::wstring fxMarker = g_dataDir + L"fixes.installed";
    const bool fxPresent = GetFileAttributesW((plug + L"\\mxb_fixes.dlo").c_str()) != INVALID_FILE_ATTRIBUTES;
    const bool fxBefore = GetFileAttributesW(fxMarker.c_str()) != INVALID_FILE_ATTRIBUTES;
    if (!fxPresent && fxBefore) Log("update: MXB Runtime Fixes was removed by the player - not installed again");
    bool complete = true, ttDataChanged = false, restart = false, ttRestart = false, fxChanged = false;
    for (const wchar_t* n : kOwnPlugins) {
        const std::wstring from = src + L"\\" + n, to = plug + L"\\" + n;
        if (GetFileAttributesW(from.c_str()) == INVALID_FILE_ATTRIBUTES) {
            if (GetLastError() != ERROR_FILE_NOT_FOUND) complete = false;
            continue;
        }
        if (!present && before && wcsstr(n, L"tracktalk")) continue;   // (TrackTalk removed by the player: stays removed)
        if (!fxPresent && fxBefore && wcsstr(n, L"mxb_fixes")) continue;
        const bool dlo = wcsstr(n, L".dlo") != nullptr;
        if (dlo && SamePlugin(from, to)) { Log("update: %ls unchanged", n); continue; }
        if (GetFileAttributesW(to.c_str()) != INVALID_FILE_ATTRIBUTES) DeleteOld(to, 0);
        const bool ok = CopyTree(from, to, 0);
        if (!ok) complete = false;
        if (ok && !wcscmp(n, L"mxb_tracktalk_data")) ttDataChanged = true;
        if (ok && dlo) { restart = true; if (wcsstr(n, L"tracktalk")) ttRestart = true; if (wcsstr(n, L"mxb_fixes")) fxChanged = true; }   // (a data folder - e.g. TrackTalk's core - is taken over while the game runs)
        Log("update: %ls %s", n, !ok ? "could NOT be installed completely" : dlo ? "installed into the game's plugins folder (used from the next game start)" : "installed (taken over while the game runs)");
    }
    if (present || GetFileAttributesW((plug + L"\\mxb_tracktalk.dlo").c_str()) != INVALID_FILE_ATTRIBUTES) WriteBytes(marker, "1", 1);
    if (fxPresent || GetFileAttributesW((plug + L"\\mxb_fixes.dlo").c_str()) != INVALID_FILE_ATTRIBUTES) WriteBytes(fxMarker, "1", 1);
    const bool tt = GetFileAttributesW((src + L"\\mxb_tracktalk.dlo").c_str()) != INVALID_FILE_ATTRIBUTES && !(!present && before);
    if (complete) WriteBytes(done, "1", 1);
    else Log("update: incomplete plugin installation, retry on next start");
    // TrackTalk's core (in its data folder) was updated: its loader takes it at once - the player installed the update himself
    // (otherwise TrackTalk swaps it only in the menus, never during a race)
    if (ttDataChanged) if (HMODULE ttl = GetModuleHandleW(L"mxb_tracktalk.dlo")) if (auto rl = (void (*)())(void*)GetProcAddress(ttl, "TrackTalk_Reload")) rl();
    if (restart) {
        const wchar_t* note = (tt && ttRestart) ? (present ? L"MXB TrackTalk was updated." : L"MXB TrackTalk was installed.")
                            : fxChanged ? (fxPresent ? L"MXB Runtime Fixes was updated." : L"MXB Runtime Fixes was installed.") : L"MXB-UI was updated.";
        SetEnvironmentVariableW(L"MXBUI_RESTART_NOTE", note); SetEnvironmentVariableW(L"MXBUI_RESTART_ACK", nullptr);
    }
}
static bool Install(const std::string& json, const std::string& sig, std::string& err) {
    std::string v = upd::JsonStr(json, "version"), file = upd::JsonStr(json, "file"), sha = upd::JsonStr(json, "sha256");
    long long size = upd::JsonNum(json, "size");
    if (upd::VersionKey(v) < 0 || !SafeName(file) || sha.size() != 64 || size <= 0 || size > (64ll << 20)) { err = "update description incomplete"; return false; }
    Set(Downloading);
    std::vector<unsigned char> zip;
    if (!HttpGet(Sibling(UpdateUrl(), file), zip, (size_t)size + 1, true, err)) return false;
    unsigned char h[32];
    if ((long long)zip.size() != size || !upd::Sha256(zip.data(), zip.size(), h) || upd::Hex(h, 32) != sha) { err = "download damaged (checksum)"; return false; }
    Set(Installing);
    std::wstring vers = g_dataDir + L"versions\\", tmp = vers + L".tmp-" + U2W(v) + L"\\", fin = vers + U2W(v) + L"\\";
    CreateDirectoryW(vers.c_str(), nullptr);
    RemoveTree(tmp); CreateDirectoryW(tmp.c_str(), nullptr);
    std::wstring zipPath = vers + L".download-" + U2W(v) + L".zip";
    if (!WriteBytes(zipPath, zip.data(), zip.size())) { err = "cannot write to " + W2U(vers); return false; }
    bool ok = Extract(zipPath, tmp, err);
    DeleteFileW(zipPath.c_str());
    ok = ok && WriteBytes(tmp + L"update.json", json.data(), json.size()) && WriteBytes(tmp + L"update.json.sig", sig.data(), sig.size());
    std::string why;
    if (ok && !upd::CheckVersionFolder(tmp, v, &why)) { ok = false; err = "update check failed: " + why; }
    if (ok && GetFileAttributesW((tmp + L"web\\index.html").c_str()) == INVALID_FILE_ATTRIBUTES) { ok = false; err = "update incomplete (web)"; }
    if (ok) {   // an older copy of the same version (e.g. damaged) makes room
        if (GetFileAttributesW(fin.c_str()) != INVALID_FILE_ATTRIBUTES && fin != g_coreDir) RemoveTree(fin);
        if (fin == g_coreDir) { ok = false; err = "this version is already running"; }
        else if (!MoveFileW(tmp.substr(0, tmp.size() - 1).c_str(), fin.substr(0, fin.size() - 1).c_str())) { ok = false; err = "could not move the update into place"; }
    }
    if (!ok) { RemoveTree(tmp); return false; }
    if (!WriteBytes(vers + L"active.txt", v.data(), v.size())) { err = "could not activate the update"; return false; }
    InstallOwnPlugins(fin);   // (MXB TrackTalk: into the game's plugins folder - the core's update itself is complete already)
    {   // older updates: only the new one and the running one stay (the running one goes at the next install)
        WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((vers + L"*").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                std::wstring n = fd.cFileName;
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || n == L"." || n == L"..") continue;
                std::wstring d = vers + n + L"\\";
                if (d != fin && d != g_coreDir) RemoveTree(d);
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
    }
    Lock l; readyDir = fin;
    return true;
}
// --- other plugins' updates (the update interface for plugins, mxbui_plugin_api.h "Updates"): every loaded plugin may export
// MXBUI_UpdateInfo - a JSON text with its id, name, version, where its signed update description lies (Stable / Preview), the
// key that signs it (empty = MXB-UI's own key, for the official plugins) and which files in the game's plugins folder are its
// own. MXB-UI reads them at every check (so they survive its own reload), checks them like its own update, shows all offers in
// one window, and replaces the files of the plugins the player ticked: only the files the plugin named, never through a reparse
// point; a file the game has loaded is moved aside (<name>.old) and the new one is used from the next game start. Afterwards it
// calls the plugin's optional export MXBUI_UpdateApplied(version) (e.g. MXB TrackTalk takes its new core at once).
struct PlugSrc {
    std::string id, name, version, stable, preview; bool unsig = false; std::string host; std::vector<unsigned char> key; std::vector<std::wstring> files, hot; std::wstring module;
    std::string offer, notes, json, sig, url, status;
};
static std::vector<PlugSrc> plugs;          // (Lock) the plugins found at the last check
static std::map<std::string, std::string> plugDone;   // (Lock) id -> version installed in this game session (no new offer for it)
// (Lock) id -> why the last install of that offer failed (this game session): kept over the check that follows the install, so the
// page can still say why (the fresh check set the status back to "available" before the page had seen "failed")
static std::map<std::string, std::string> plugFail;
// ... kept in the process environment too ("id=version;..."): MXB-UI's own update reloads the core, and the new core asked again for
// the plugin installed a moment before (a loaded plugin still reports its old version until the game restarts) - reported 2026-12-13
static void PlugDoneSave() {   // (Lock held)
    std::string v; for (auto& kv : plugDone) v += kv.first + "=" + kv.second + ";";
    SetEnvironmentVariableW(L"MXBUI_PLUG_DONE", U2W(v).c_str());
}
static void PlugDoneLoad() {
    wchar_t b[1024] = L""; if (!GetEnvironmentVariableW(L"MXBUI_PLUG_DONE", b, 1024)) return;
    const std::string v = W2U(b); size_t a = 0; Lock l;
    while (a < v.size()) {
        const size_t e = v.find(';', a), q = v.find('=', a);
        if (e == std::string::npos) break;
        if (q != std::string::npos && q < e) plugDone[v.substr(a, q - a)] = v.substr(q + 1, e - q - 1);
        a = e + 1;
    }
}
static std::string plugSel;                 // (Lock) "update\tinstall\t<ids>": the ticked ids ("," separated); empty = all offered
static bool PlugName(const std::wstring& n) {
    if (n.empty() || n.size() > 64 || n == L"." || n == L"..") return false;
    for (wchar_t c : n) if (!(iswalnum(c) || c == L'.' || c == L'-' || c == L'_')) return false;
    std::wstring l = n; for (auto& c : l) c = towlower(c);
    return l.rfind(L"mxb_htmlui", 0) != 0 && l.find(L"..") == std::wstring::npos;   // (never MXB-UI's own files)
}
static bool KeyFromHex(const std::string& h, std::vector<unsigned char>& out) {
    out.clear();
    if (h.empty()) return true;   // (MXB-UI's own key)
    std::vector<unsigned char> b;
    for (size_t i = 0; i + 1 < h.size(); i += 2) { char t[3] = { h[i], h[i + 1], 0 }; char* e; long v = strtol(t, &e, 16); if (*e) return false; b.push_back((unsigned char)v); }
    if (b.size() == 64) { const unsigned char hdr[8] = { 0x45, 0x43, 0x53, 0x31, 0x20, 0, 0, 0 }; out.assign(hdr, hdr + 8); out.insert(out.end(), b.begin(), b.end()); return true; }
    if (b.size() == 72 && b[0] == 0x45 && b[1] == 0x43 && b[2] == 0x53 && b[3] == 0x31) { out = b; return true; }
    return false;
}
// A plugin's own description (MXBUI_UpdateInfo or a <plugin>.update file; compact or written by hand). "key" present = signed: the
// description must carry a valid signature of that key ("key":"" = MXB-UI's own key, only the official plugins before their own
// keys). No "key" at all = UNSIGNED: trusted by its https host (pinned on first sight, see PinHost), the SHA-256 in the
// description still decides what is installed. A missing "key" never means MXB-UI's key.
static bool ParsePlugin(const std::string& jraw, const std::wstring& module, PlugSrc& p, std::string& why) {
    const std::string j = JsonCompact(jraw);
    p.unsig = j.find("\"key\":") == std::string::npos;
    p.id = upd::JsonStr(j, "id"); p.name = upd::JsonStr(j, "name"); p.version = upd::JsonStr(j, "version");
    p.stable = upd::JsonStr(j, "stable"); p.preview = upd::JsonStr(j, "preview"); p.module = module;
    if (p.id.empty() || p.id.size() > 32) { why = "id"; return false; }
    for (char c : p.id) if (!(islower((unsigned char)c) || isdigit((unsigned char)c) || c == '-' || c == '_')) { why = "id"; return false; }
    if (p.id == "mxb-ui") { why = "id"; return false; }
    if (p.unsig && (p.id == "tracktalk" || p.id == "runtime-fixes" || p.id == "fpvdrone")) { why = "id reserved"; return false; }   // (names of the official plugins)
    if (p.name.empty()) p.name = p.id; if (p.name.size() > 64) p.name.resize(64);
    if (upd::VersionKey(p.version) < 0) { why = "version"; return false; }
    if (!SafeHttpsUrl(p.stable) || (!p.preview.empty() && !SafeHttpsUrl(p.preview))) { why = "https"; return false; }
    if (!p.unsig && !KeyFromHex(upd::JsonStr(j, "key"), p.key)) { why = "key"; return false; }
    if (p.unsig) { p.key.clear(); if (UrlHost(p.preview.empty() ? p.stable : p.preview) != UrlHost(p.stable)) { why = "one host for Stable and Preview"; return false; } }
    size_t a = j.find("\"files\":["), e = a == std::string::npos ? a : j.find(']', a);
    if (e == std::string::npos) { why = "files"; return false; }
    for (size_t q = j.find('"', a + 9); q != std::string::npos && q < e; ) {
        size_t r = j.find('"', q + 1); if (r == std::string::npos || r > e) break;
        const std::wstring f = U2W(j.substr(q + 1, r - q - 1));
        if (!PlugName(f)) { why = "file name"; return false; }
        if (p.unsig) {   // an unsigned plugin never takes over the files of the official plugins (their names are reserved)
            std::wstring l = f; for (auto& c : l) c = towlower(c);
            if (l.rfind(L"mxb_tracktalk", 0) == 0 || l.rfind(L"mxb_fixes", 0) == 0 || l.rfind(L"mxb_fpvdrone", 0) == 0) { why = "file name reserved"; return false; }
        }
        p.files.push_back(f); q = j.find('"', r + 1);
    }
    if (p.files.empty() || p.files.size() > 16) { why = "files"; return false; }
    // "hotFiles" (optional): files of "files" (or inside one of its folders, "folder/name") that the plugin takes over itself while
    // the game runs - replacing a loaded one then does not ask for a restart. Anything not in "files" is refused (never trusted).
    a = j.find("\"hotFiles\":["); e = a == std::string::npos ? a : j.find(']', a);
    if (a != std::string::npos) {
        if (e == std::string::npos) { why = "hotFiles"; return false; }
        for (size_t q = j.find('"', a + 12); q != std::string::npos && q < e; ) {
            size_t r = j.find('"', q + 1); if (r == std::string::npos || r > e) break;
            std::wstring f = U2W(j.substr(q + 1, r - q - 1));
            const size_t sl = f.find(L'/'); const std::wstring top = f.substr(0, sl);
            bool own = false; for (auto& x : p.files) if (!_wcsicmp(x.c_str(), top.c_str())) own = true;
            bool good = own && PlugName(top);
            for (size_t i = sl; good && i != std::wstring::npos; ) { size_t n = f.find(L'/', i + 1); good = PlugName(f.substr(i + 1, n == std::wstring::npos ? n : n - i - 1)); i = n; }
            if (!good) { why = "hotFiles"; return false; }
            p.hot.push_back(f); q = j.find('"', r + 1);
            if (p.hot.size() > 16) { why = "hotFiles"; return false; }
        }
    }
    return true;
}
// one entry per id, the highest version; an unsigned description never replaces a signed one of the same id (a plugin that names no key
// cannot shadow another plugin's entry)
static void MergePlug(std::vector<PlugSrc>& out, const PlugSrc& p) {
    for (auto& o : out) if (o.id == p.id) { if (p.unsig && !o.unsig) return; if ((!p.unsig && o.unsig) || upd::VersionKey(p.version) > upd::VersionKey(o.version)) o = p; return; }
    out.push_back(p);
}
// every loaded module that exports MXBUI_UpdateInfo (a 0-terminated UTF-8 JSON text); one entry per id, the highest version
// (a plugin that swaps its code while the game runs may keep an older module loaded)
static std::vector<PlugSrc> ScanPlugins() {
    std::vector<PlugSrc> out;
    HMODULE mods[512]; DWORD need = 0;
    typedef BOOL (WINAPI* FnEnum)(HANDLE, HMODULE*, DWORD, LPDWORD);
    static FnEnum en = (FnEnum)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "K32EnumProcessModules");
    if (!en || !en(GetCurrentProcess(), mods, sizeof mods, &need)) return out;
    for (DWORD i = 0; i < need / sizeof(HMODULE) && i < 512; i++) {
        const char* info = (const char*)(void*)GetProcAddress(mods[i], "MXBUI_UpdateInfo");
        if (!info || IsBadReadPtr(info, 16)) continue;
        std::string j(info, strnlen(info, 4096));
        wchar_t path[MAX_PATH] = L""; GetModuleFileNameW(mods[i], path, MAX_PATH);
        std::wstring mod = path; mod = mod.substr(mod.find_last_of(L"\\/") + 1);
        PlugSrc p; std::string why;
        if (!ParsePlugin(j, mod, p, why)) { static std::set<std::string> said; if (said.insert(W2U(mod) + why).second) Log("update: %s - MXBUI_UpdateInfo not usable (%s)", W2U(mod).c_str(), why.c_str()); continue; }
        MergePlug(out, p);
    }
    // Plugins without code for this: a text file <plugin>.update (the same JSON as MXBUI_UpdateInfo) next to the plugin's .dlo in the
    // game's plugins folder. Read for every loaded .dlo of that folder; the same checks as for MXBUI_UpdateInfo. Its "files" should
    // name the .update file itself, so an update brings the new version number along.
    {
        std::wstring pd = g_pluginDir; while (!pd.empty() && (pd.back() == L'\\' || pd.back() == L'/')) pd.pop_back();
        for (DWORD i = 0; i < need / sizeof(HMODULE) && i < 512 && !pd.empty(); i++) {
            wchar_t path[MAX_PATH] = L""; if (!GetModuleFileNameW(mods[i], path, MAX_PATH)) continue;
            std::wstring full = path; const size_t sl = full.find_last_of(L"\\/");
            if (sl == std::wstring::npos || _wcsicmp(full.substr(0, sl).c_str(), pd.c_str()) != 0) continue;
            const std::wstring mod = full.substr(sl + 1);
            if (mod.size() < 5 || _wcsicmp(mod.c_str() + mod.size() - 4, L".dlo") != 0) continue;
            const std::wstring uf = full.substr(0, full.size() - 3) + L"update";
            std::vector<unsigned char> raw; if (GetFileAttributesW(uf.c_str()) == INVALID_FILE_ATTRIBUTES || (GetFileAttributesW(uf.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
            if (!upd::ReadFile(uf, raw, 16384)) { Log("update: %s - its .update file is unreadable or larger than 16 KB", W2U(mod).c_str()); continue; }
            PlugSrc p; std::string why;
            if (!ParsePlugin(std::string(raw.begin(), raw.end()), mod, p, why)) { static std::set<std::string> said; if (said.insert(W2U(mod) + "u" + why).second) Log("update: %s - its .update file is not usable (%s)", W2U(mod).c_str(), why.c_str()); continue; }
            MergePlug(out, p);
        }
    }
    // MXB-UI's own plugins from before this interface (MXB TrackTalk up to 1.0.14, MXB Runtime Fixes up to 1.0.3): they export no
    // MXBUI_UpdateInfo and were never offered - stuck on their version for good. Loaded but not found above: their known
    // description, the version from their registration (the version badge's list; unknown: 0.0.0 - offered anyway)
    static const struct { const char* id; const char* name; const wchar_t* dlo; const char* stable; const char* preview; const char* files; } kOwn[] = {
        { "tracktalk", "MXB TrackTalk", L"mxb_tracktalk.dlo", "tracktalk-update.json", "tracktalk-update-preview.json", "[\"mxb_tracktalk.dlo\",\"mxb_tracktalk_data\"]" },
        { "runtime-fixes", "MXB Runtime Fixes", L"mxb_fixes.dlo", "fixes-update.json", "fixes-update-preview.json", "[\"mxb_fixes.dlo\"]" },
    };
    char reg[1024] = ""; if (g_hostp && g_hostp->ExtVersions) g_hostp->ExtVersions(reg, sizeof reg);
    const std::string regs = reg;
    for (const auto& k : kOwn) {
        bool have = false; for (const auto& o : out) if (o.id == k.id) have = true;
        if (have || !GetModuleHandleW(k.dlo)) continue;
        std::string ver = "0.0.0";
        const size_t at = regs.find(std::string(k.name) + " ");
        if (at != std::string::npos) { size_t e = at + strlen(k.name) + 1; std::string v; while (e < regs.size() && (isdigit((unsigned char)regs[e]) || regs[e] == '.')) v += regs[e++]; if (upd::VersionKey(v) >= 0) ver = v; }
        // Version not known yet: not offered this time. MXB TrackTalk exports its update interface from its core, which its loader
        // loads after the game start - a check before that saw only the .dlo and offered the same version as "installed: 0.0.0"
        // (2026-12-14). The next check (every 30 min, Settings > Interface) finds the core and its real version.
        if (ver == "0.0.0") { static std::set<std::string> waited; if (waited.insert(k.id).second) Log("update: %s loaded, its version not known yet - checked again later", k.name); continue; }
        // (MXB-UI's own channel: the bridge - signed with MXB-UI's key. TrackTalk 1.0.26 / Runtime Fixes 1.0.9 and newer name their
        // own channel and key in MXBUI_UpdateInfo and are found by the scan above; when the bridge files are taken down, this
        // fallback must point to the plugins' own releases WITH their public keys)
        const std::string base = "https://github.com/dmkrtz/mxb-ui/releases/download/updates/";
        const std::string j = std::string("{\"id\":\"") + k.id + "\",\"name\":\"" + k.name + "\",\"version\":\"" + ver + "\",\"key\":\"\",\"stable\":\"" + base + k.stable +
                              "\",\"preview\":\"" + base + k.preview + "\",\"files\":" + k.files + "}";
        PlugSrc p; std::string why;
        if (ParsePlugin(j, k.dlo, p, why)) {
            out.push_back(p);
            static std::set<std::string> said; if (said.insert(k.id).second) Log("update: %s %s has no update interface yet - MXB-UI checks it with its known description", k.name, ver.c_str());
        }
    }
    return out;
}
// The plugins (id + version) the last check looked at. A plugin that finishes loading after the first check - MXB TrackTalk exports its
// update interface from its core, which its loader starts a moment later - was looked at only with the next periodic check (30 minutes;
// "Check now" helped): UpdateFrame compares this with what is loaded and checks again when something new is there (PluginsChanged).
static std::string checkedSig;
static std::string PlugSig(const std::vector<PlugSrc>& list) {
    std::vector<std::string> v; for (const auto& p : list) v.push_back(p.id + " " + p.version);
    std::sort(v.begin(), v.end());
    std::string out; for (const auto& x : v) out += x + "|";
    return out;
}
static bool PluginsChanged() {   // (game thread, only while no check runs)
    std::string was; { Lock l; was = checkedSig; }
    return PlugSig(ScanPlugins()) != was;
}
// Key pinning: the first key a plugin id shows is kept (settings.ini [htmlui] update_key_<id> = hex). A replaced .dlo that names
// another key (and so another update source) is refused instead of redirecting the updates unnoticed. A deliberate key change:
// the player (or the plugin's page) removes that line. Plugins that use MXB-UI's own key (no "key") are not pinned.
static bool PinKey(const PlugSrc& p) {
    if (g_userIni.empty()) return true;
    const std::wstring name = U2W("update_key_" + p.id);
    const std::string now = upd::Hex(p.key.data(), p.key.size());
    wchar_t b[256]; GetPrivateProfileStringW(L"htmlui", name.c_str(), L"", b, 256, g_userIni.c_str());
    const std::string pinned = W2U(b);
    if (pinned.empty()) { WritePrivateProfileStringW(L"htmlui", name.c_str(), U2W(now).c_str(), g_userIni.c_str()); return true; }
    return pinned == now;
}
// Host pinning for UNSIGNED plugins: the https host of the description is kept at the first sight (settings.ini [htmlui]
// update_host_<id>); another host later ("source changed") is refused - a replaced .dlo cannot redirect the updates unnoticed. An
// id that once had a signing key pinned (update_key_<id>) is never accepted unsigned afterwards. A deliberate change: the player
// removes that line. (A signed plugin is held by its key, not by its host.)
static bool PinHost(const PlugSrc& p) {
    if (!p.unsig) return true;
    if (g_userIni.empty()) return true;
    wchar_t k[256]; GetPrivateProfileStringW(L"htmlui", U2W("update_key_" + p.id).c_str(), L"", k, 256, g_userIni.c_str());
    if (k[0]) return false;
    const std::wstring name = U2W("update_host_" + p.id);
    wchar_t b[256]; GetPrivateProfileStringW(L"htmlui", name.c_str(), L"", b, 256, g_userIni.c_str());
    const std::string pinned = W2U(b);
    if (pinned.empty()) { WritePrivateProfileStringW(L"htmlui", name.c_str(), U2W(p.host).c_str(), g_userIni.c_str()); return true; }
    return pinned == p.host;
}
static void CheckPlugins() {
    { static bool loaded = false; if (!loaded) { loaded = true; PlugDoneLoad(); } }
    std::vector<PlugSrc> list = ScanPlugins();
    { const std::string sig = PlugSig(list); Lock l; checkedSig = sig; }
    const std::wstring bust = L"?t=" + std::to_wstring(GetTickCount64());
    for (auto& p : list) {
        const bool pre = PlugChannel(p.id) == "preview";   // (the player's choice for this plugin, else the global channel)
        p.url = pre && !p.preview.empty() ? p.preview : p.stable;
        p.host = UrlHost(p.url);
        if (p.unsig && !PinHost(p)) {
            p.status = "update source changed - update blocked";
            Log("update: %s - unsigned, and its source (%s) is not the one seen first (settings.ini update_host_%s) or it had a signing key before - update blocked", p.id.c_str(), p.host.c_str(), p.id.c_str());
            continue;
        }
        if (!p.key.empty() && !PinKey(p)) {   // a plugin with its own key: that key is pinned on first sight, a different one is refused
            p.status = "signing key changed - update blocked";
            Log("update: %s - its signing key is not the one seen first (settings.ini update_key_%s) - update blocked", p.id.c_str(), p.id.c_str());
            continue;
        }
        std::vector<unsigned char> j, s; std::string err;
        // the description; signed ones carry the signature as the last member "sig" or in <description>.sig next to it (not fetched for an unsigned plugin)
        bool got = HttpGet(U2W(p.url) + bust, j, 1 << 20, false, err);
        std::string raw(j.begin(), j.end()), signedPart, sig;
        if (got && !p.unsig) {
            if (SplitSig(raw, signedPart, sig)) { /* signature inside */ }
            else { got = HttpGet(U2W(p.url) + L".sig" + bust, s, 4096, false, err); signedPart = raw; sig.assign(s.begin(), s.end()); }
        }
        if (!got) {
            p.status = err.find("404") != std::string::npos ? "no " + std::string(pre ? "Preview" : "Stable") + " release" : "not reachable";
            Log("update: %s %s - %s (%s)", p.id.c_str(), p.version.c_str(), p.status.c_str(), p.url.c_str());
            continue;
        }
        if (p.unsig) { std::string ignoredSig; if (SplitSig(raw, signedPart, ignoredSig)) raw = signedPart; }   // (a "sig" an unsigned plugin does not ask for is not part of the description)
        const bool ok = p.unsig ? true
                      : p.key.empty() ? upd::VerifySignature(signedPart.data(), signedPart.size(), sig.c_str())
                                      : upd::VerifySignatureKey(signedPart.data(), signedPart.size(), sig.c_str(), p.key.data(), p.key.size());
        if (!ok) { p.status = "signature invalid"; Log("update: %s - signature invalid, ignored", p.id.c_str()); continue; }
        const std::string json = JsonCompact(p.unsig ? raw : signedPart);   // (what is installed from: the checked text, compact)
        const std::string v = upd::JsonStr(json, "version");
        std::string done; { Lock l; auto it = plugDone.find(p.id); if (it != plugDone.end()) done = it->second; }
        const long long have = (std::max)(upd::VersionKey(p.version), upd::VersionKey(done));
        if (upd::VersionKey(v) > have) {
            p.offer = v; p.notes = upd::JsonStr(json, "notes"); p.json = json; p.sig = sig; p.status = "available"; Log("update: %s %s available (installed %s)", p.id.c_str(), v.c_str(), p.version.c_str());
            // (this very offer failed to install a moment ago: it stays offered, and the page still learns why)
            Lock l; auto f = plugFail.find(p.id);
            if (f != plugFail.end() && f->second.rfind(v + "\t", 0) == 0) p.status = "failed: " + f->second.substr(v.size() + 1);
        }
        else p.status = done.empty() ? "up to date" : "installed " + done;
        // (every plugin's result in the log - also "up to date": which channel it asked, signed with which key)
        if (p.status != "available") Log("update: %s %s - %s (%s, %s key)", p.id.c_str(), p.version.c_str(), p.status.c_str(), p.url.c_str(), p.unsig ? "no (unsigned, source pinned)" : p.key.empty() ? "MXB-UI's" : "its own");
    }
    Lock l; plugs = list; changed = true;
}
static bool PlugSelected(const std::string& sel, const std::string& id) {
    if (sel.empty()) return true;
    return ("," + sel + ",").find("," + id + ",") != std::string::npos;
}
// downloads, checks and puts one plugin's files into the game's plugins folder; restart = a file in use was moved aside
static bool InstallPlugin(const PlugSrc& p, std::string& err, bool& restart) {
    const std::string file = upd::JsonStr(p.json, "file"), sha = upd::JsonStr(p.json, "sha256");
    const long long size = upd::JsonNum(p.json, "size");
    const bool absUrl = file.rfind("https://", 0) == 0;   // "file" may be a whole https address (a download elsewhere than next to the description)
    if (!(absUrl ? SafeHttpsUrl(file) : SafeName(file)) || sha.size() != 64 || size <= 0 || size > (64ll << 20)) { err = "update description incomplete"; return false; }
    {   // a game in a protected folder (C:\Program Files) without administrator rights cannot take new plugin files: say so before
        // downloading (it failed later as "could not replace ...")
        std::wstring pd = g_pluginDir; while (!pd.empty() && (pd.back() == L'\\' || pd.back() == L'/')) pd.pop_back();
        HANDLE t = pd.empty() ? INVALID_HANDLE_VALUE : CreateFileW((pd + L"\\.mxbui-write-test").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                                                   FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
        if (t == INVALID_HANDLE_VALUE) {
            err = GetLastError() == ERROR_ACCESS_DENIED ? "the game folder is write-protected - start MX Bikes once as administrator to install it, or copy its ZIP's plugins folder by hand"
                                                         : "the plugins folder cannot be written";
            return false;
        }
        CloseHandle(t);
    }
    std::vector<unsigned char> zip;
    if (!HttpGet(absUrl ? U2W(file) : Sibling(U2W(p.url), file), zip, (size_t)size + 1, false, err)) return false;
    unsigned char h[32];
    if ((long long)zip.size() != size || !upd::Sha256(zip.data(), zip.size(), h) || upd::Hex(h, 32) != sha) { err = "download damaged (checksum)"; return false; }
    std::wstring plug = g_pluginDir; while (!plug.empty() && (plug.back() == L'\\' || plug.back() == L'/')) plug.pop_back();
    const DWORD pa = GetFileAttributesW(plug.c_str());
    if (plug.empty() || pa == INVALID_FILE_ATTRIBUTES || (pa & FILE_ATTRIBUTE_REPARSE_POINT)) { err = "plugins folder not usable"; return false; }
    const std::wstring vers = g_dataDir + L"versions\\", dir = vers + L".plugin-" + U2W(p.id) + L"\\", zf = vers + L".plugin-" + U2W(p.id) + L".zip";
    CreateDirectoryW(vers.c_str(), nullptr); RemoveTree(dir); CreateDirectoryW(dir.c_str(), nullptr);
    if (!WriteBytes(zf, zip.data(), zip.size())) { err = "cannot write to " + W2U(vers); return false; }
    bool ok = Extract(zf, dir, err); DeleteFileW(zf.c_str());
    int copied = 0;
    if (ok) {
        WIN32_FIND_DATAW fd; HANDLE hf = FindFirstFileW((dir + L"*").c_str(), &fd);
        if (hf != INVALID_HANDLE_VALUE) {
            do {
                std::wstring n = fd.cFileName; if (n == L"." || n == L"..") continue;
                bool own = false; for (auto& f : p.files) if (!_wcsicmp(f.c_str(), n.c_str())) own = true;
                if (!own || (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) { Log("update: %s - %ls is not one of its files, left out", p.id.c_str(), n.c_str()); continue; }
                const std::wstring to = plug + L"\\" + n;
                const bool dlo = n.size() > 4 && !_wcsicmp(n.c_str() + n.size() - 4, L".dlo");
                if (dlo && SamePlugin(dir + n, to)) { copied++; continue; }
                if (GetFileAttributesW(to.c_str()) != INVALID_FILE_ATTRIBUTES) DeleteOld(to, 0);
                if (!CopyTree(dir + n, to, 0)) { ok = false; err = "could not replace " + W2U(n); continue; }
                copied++;
                bool hot = false; for (auto& h : p.hot) if (!_wcsicmp(h.c_str(), n.c_str())) hot = true;
                if (dlo && !hot && GetModuleHandleW(n.c_str())) restart = true;   // (a loaded plugin: the new file from the next game start)
            } while (FindNextFileW(hf, &fd));
            if (GetLastError() != ERROR_NO_MORE_FILES) { ok = false; err = "incomplete plugin directory listing"; }
            FindClose(hf);
        }
        if (ok && !copied) { ok = false; err = "the package has none of its files"; }
    }
    RemoveTree(dir);
    if (!ok) return false;
    // the update's own word: "restart": true in its description = the game must restart for it (e.g. a new loader)
    if (p.json.find("\"restart\":true") != std::string::npos) restart = true;
    {   // the plugin's own follow-up (optional): int MXBUI_UpdateApplied(version) - 0 = taken over while the game runs (hotload),
        // 1 = the game must restart for it. E.g. TrackTalk takes its new core at once
        typedef int (*FnApplied)(const char*);
        for (auto& f : p.files) if (HMODULE m = GetModuleHandleW(f.c_str())) {
            if (auto fn = (FnApplied)(void*)GetProcAddress(m, "MXBUI_UpdateApplied")) { if (fn(p.offer.c_str()) == 1) restart = true; }
            else if (auto rl = (void (*)())(void*)GetProcAddress(m, "TrackTalk_Reload")) rl();   // (TrackTalk up to 1.0.14)
        }
    }
    return true;
}
// the ticked plugins (worker thread); a restart note for the main menu when a loaded plugin file was replaced
static void InstallPlugins(const std::string& sel) {
    std::vector<PlugSrc> list; { Lock l; list = plugs; }
    std::string restartNames;
    for (auto& p : list) {
        if (p.offer.empty() || !PlugSelected(sel, p.id)) continue;
        { Lock l; for (auto& q : plugs) if (q.id == p.id) q.status = "installing"; changed = true; }
        std::string err; bool restart = false;
        const bool ok = InstallPlugin(p, err, restart);
        Log("update: %s %s %s%s", p.name.c_str(), p.offer.c_str(), ok ? "installed" : "NOT installed: ", ok ? (restart ? " - used from the next game start" : "") : err.c_str());
        Lock l;
        for (auto& q : plugs) if (q.id == p.id) { q.status = ok ? (restart ? "installed - restart the game" : "installed") : "failed: " + err; if (ok) q.offer.clear(); }
        if (ok) { plugDone[p.id] = p.offer; PlugDoneSave(); plugFail.erase(p.id); } else plugFail[p.id] = p.offer + "\t" + err;
        if (ok && restart) restartNames += (restartNames.empty() ? "" : ", ") + p.name;
        changed = true;
    }
    if (!restartNames.empty()) {
        const std::wstring note = U2W(restartNames + " " + std::string(restartNames.find(',') == std::string::npos ? "was" : "were") + " updated.");
        SetEnvironmentVariableW(L"MXBUI_RESTART_NOTE", note.c_str()); SetEnvironmentVariableW(L"MXBUI_RESTART_ACK", nullptr);
    }
}
// what the window offers: "mxb-ui:1.0.48,tracktalk:1.0.15" (Later / Skip remember exactly this)
static std::string OfferKey() {
    std::string k; Lock l;
    if (state == Available && !offerVersion.empty()) k = "mxb-ui:" + offerVersion;
    for (auto& p : plugs) if (!p.offer.empty()) k += (k.empty() ? "" : ",") + p.id + ":" + p.offer;
    return k;
}
static DWORD WINAPI Work(LPVOID p) {
    bool install = p != nullptr;
    std::string json, sig, err, sel;
    if (install) { Lock l; json = offerJson; sig = offerSig; sel = plugSel; }
    if (!install || json.empty()) {
        Set(Checking);
        bool fetched = Fetch(json, sig, err);
        CheckPlugins();   // (the other plugins' updates - also when MXB-UI's own description could not be fetched)
        { SYSTEMTIME t; GetLocalTime(&t); char hm[8]; snprintf(hm, sizeof hm, "%02u:%02u", t.wHour, t.wMinute); Lock l; lastCheck = GetTickCount64(); checkedAt = hm; }
        if (!fetched) { Set(Failed, err); return 0; }
    }
    std::string v = upd::JsonStr(json, "version");
    { Lock l; offerVersion = v; offerNotes = upd::JsonStr(json, "notes"); offerJson = json; offerSig = sig; }
    // the ticked plugins first: MXB-UI's own install ends with a reload of the core
    if (install) InstallPlugins(sel);
    if (upd::VersionKey(v) <= upd::VersionKey(MXBUI_VERSION)) { Set(None); return 0; }
    long long minLoader = upd::JsonNum(json, "min_loader");
    if (minLoader > (g_hostp ? g_hostp->loaderVersion : 0)) { Set(NeedsInstaller); return 0; }
    if (!install || !PlugSelected(sel, "mxb-ui")) { Set(Available); return 0; }
    if (!Install(json, sig, err)) { Set(Failed, err); return 0; }
    Set(Ready);
    return 0;
}
static bool Busy() { return worker && WaitForSingleObject(worker, 0) == WAIT_TIMEOUT; }
static void Run(bool install) {
    if (Busy()) return;
    if (worker) { CloseHandle(worker); worker = nullptr; }
    cancel = 0;
    worker = CreateThread(nullptr, 0, Work, install ? (LPVOID)1 : nullptr, 0, nullptr);
}

// The data folders' new names ("the plugin should keep mxb_htmlui_data from now on - when it is updated it should
// rename / copy the folder itself"): mxb-ui_data -> mxb_htmlui_data, tracktalk_data -> mxb_tracktalk_data.
//   1. (this start) the new MXB-UI folder is a copy of the old one - the running loader (version 4) still uses the old one;
//   2. (next start) the new loader (5, came with the update) takes the new folder: the old one is removed;
//   TrackTalk's new folder comes with the update; its old one goes once no loaded TrackTalk uses it (its WebView2Loader.dll).
// A folder in use (a DLL of it loaded in the game) stays until the next start; without write access nothing changes (it keeps working).
static bool InUse(const std::wstring& dir) { return GetModuleHandleW((dir + L"\\WebView2Loader.dll").c_str()) != nullptr; }
static bool RemoveOld(const std::wstring& plug, const wchar_t* name) {   // only plugins\<name> itself, never through a reparse point
    const std::wstring dir = plug + L"\\" + name;
    const DWORD a = GetFileAttributesW(dir.c_str());
    if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY) || (a & FILE_ATTRIBUTE_REPARSE_POINT) || InUse(dir)) return false;
    struct D { static bool Del(const std::wstring& d, int depth) {
        if (depth > 12) return false;
        bool ok = true; WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                std::wstring n = fd.cFileName; if (n == L"." || n == L"..") continue;
                const std::wstring p = d + L"\\" + n;
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) { ok = RemoveDirectoryW(p.c_str()) || DeleteFileW(p.c_str()) ? ok : false; continue; }   // (the link only)
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ok = Del(p, depth + 1) && ok;
                else { SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL); ok = DeleteFileW(p.c_str()) && ok; }
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
        return RemoveDirectoryW(d.c_str()) && ok;
    } };
    const bool ok = D::Del(dir, 0);
    Log("update: old folder %ls %s", name, ok ? "removed (new name in use)" : "could not be removed completely (tried again at the next start)");
    return ok;
}
static void MigrateFolders() {
    if (g_pluginDir.empty()) return;
    std::wstring plug = g_pluginDir; if (plug.back() == L'\\' || plug.back() == L'/') plug.pop_back();
    const DWORD pa = GetFileAttributesW(plug.c_str());
    if (pa == INVALID_FILE_ATTRIBUTES || (pa & FILE_ATTRIBUTE_REPARSE_POINT)) return;
    auto has = [&](const wchar_t* rel) { return GetFileAttributesW((plug + L"\\" + rel).c_str()) != INVALID_FILE_ATTRIBUTES; };
    // MXB-UI: copy the old folder under the new name (once)
    if (has(L"mxb-ui_data\\mxbui_core.dll") && !has(L"mxb_htmlui_data\\mxbui_core.dll")) {
        const bool ok = CopyTree(plug + L"\\mxb-ui_data", plug + L"\\mxb_htmlui_data", 0);
        Log("update: MXB-UI's folder %s under the new name mxb_htmlui_data (the old one stays until the next start)", ok ? "copied" : "could NOT be copied completely");
        if (ok) { SetEnvironmentVariableW(L"MXBUI_RESTART_NOTE", L"MXB-UI was updated."); SetEnvironmentVariableW(L"MXBUI_RESTART_ACK", nullptr); }
    }
    // the old ones go once the new ones are in use: MXB-UI's when a loader 5+ runs from the new folder; TrackTalk's when its new one is complete
    const std::wstring inst = g_assetDir;   // (the loader's installation folder)
    if (has(L"mxb-ui_data") && has(L"mxb_htmlui_data\\mxbui_core.dll") && inst.find(L"mxb_htmlui_data") != std::wstring::npos) RemoveOld(plug, L"mxb-ui_data");
    if (has(L"tracktalk_data") && has(L"mxb_tracktalk_data\\web\\voice.js") && has(L"mxb_tracktalk.dlo")) RemoveOld(plug, L"tracktalk_data");
}

// MXB TrackTalk / MXB Runtime Fixes in the game's plugins folder now: remembered at every start, so an update knows the player had
// them. Deleted or disabled (the .dlo renamed or moved) after that = not installed again by MXB-UI's updates (InstallOwnPlugins) - the
// player gets it back from GitHub / mxb-mods.com. (Before, the mark was written only by an update: removed right after the first
// installation, the first update brought it back.)
// The <name>.old files an earlier update moved aside (the module was loaded then). DeleteOld() only ever looked inside folders,
// so these stayed forever: every start removes them from the plugins folder (best effort - one the game still has loaded,
// e.g. right after the update while that game runs, is locked and goes at a later start). Only our own files, never a reparse point.
static void CleanOldPluginFiles(const std::wstring& plug) {
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((plug + L"\\*.old").c_str(), &fd); if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        const std::wstring n = fd.cFileName;
        const bool ours = (_wcsnicmp(n.c_str(), L"mxb_", 4) == 0 && (n.size() > 8 && (_wcsicmp(n.c_str() + n.size() - 8, L".dlo.old") == 0 || _wcsicmp(n.c_str() + n.size() - 8, L".dll.old") == 0)))
                          || _wcsicmp(n.c_str(), L"WebView2Loader.dll.old") == 0;
        if (!ours) continue;
        const std::wstring p = plug + L"\\" + n;
        if (!HasReplacement(p)) continue;
        SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL);
        if (DeleteFileW(p.c_str())) Log("update: removed the leftover %ls", n.c_str());
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}
static void MarkOwnPlugins() {
    if (g_pluginDir.empty() || g_dataDir.empty()) return;
    std::wstring plug = g_pluginDir; if (plug.back() == L'\\' || plug.back() == L'/') plug.pop_back();
    CleanOldPluginFiles(plug);
    if (GetFileAttributesW((plug + L"\\mxb_tracktalk.dlo").c_str()) != INVALID_FILE_ATTRIBUTES) WriteBytes(g_dataDir + L"tracktalk.installed", "1", 1);
    if (GetFileAttributesW((plug + L"\\mxb_fixes.dlo").c_str()) != INVALID_FILE_ATTRIBUTES) WriteBytes(g_dataDir + L"fixes.installed", "1", 1);
}

// --- page
static void Post() {
    std::string s, v, n, e, at; int pr; std::string mode = Mode();
    { Lock l; s = kStateName[state]; v = offerVersion; n = offerNotes; e = error; pr = progress; at = checkedAt; changed = false; }
    auto js = [](const std::string& t) { std::string o = "\""; for (unsigned char c : t) { if (c == '"' || c == '\\') { o += '\\'; o += (char)c; } else if (c == '\n') o += "\\n"; else if (c >= 0x20) o += (char)c; } return o + "\""; };
    // "Later" holds until the game ends - kept in the process environment, so it survives a reload of the core
    wchar_t later[512] = L""; GetEnvironmentVariableW(L"MXBUI_UPDATE_LATER", later, 512);
    // the question (pop-up in the main menu) for every offer - MXB-UI's and the other plugins' together - the player has not put
    // off ("Later", until the game ends) or skipped - whichever check found it (it should always come as a pop-up)
    const std::string key = OfferKey();
    bool prompt = !key.empty() && s != "downloading" && s != "installing" && s != "ready" && key != Skipped() && key != W2U(later);
    std::string pl = "[";
    { Lock l; for (auto& p : plugs) { if (pl.size() > 1) pl += ","; pl += "{\"id\":" + js(p.id) + ",\"name\":" + js(p.name) + ",\"current\":" + js(p.version) + ",\"version\":" + js(p.offer) + ",\"notes\":" + js(p.notes) + ",\"status\":" + js(p.status) + ",\"restart\":" + (p.json.find("\"restart\":true") != std::string::npos ? "true" : "false") + ",\"channel\":" + js(PlugChannel(p.id)) + ",\"set\":" + js(PlugChannelSet(p.id)) + ",\"hasPreview\":" + (p.preview.empty() ? "false" : "true") + ",\"signed\":" + (p.unsig ? "false" : "true") + ",\"host\":" + js(p.host) + "}"; } }
    pl += "]";
    std::string m = "{\"type\":\"update\",\"state\":" + js(s) + ",\"current\":" + js(MXBUI_VERSION) + ",\"version\":" + js(v) +
                    ",\"notes\":" + js(n) + ",\"error\":" + js(e) + ",\"progress\":" + std::to_string(pr) + ",\"mode\":" + js(mode) + ",\"interval\":" + std::to_string(IntervalMin()) + ",\"channel\":" + js(Channel()) +
                    ",\"checked\":" + js(at) + ",\"silent\":" + (silent ? "true" : "false") + ",\"prompt\":" + (prompt ? "true" : "false") + ",\"plugins\":" + pl + "}";
    PostJs(U2W(m).c_str());
}
static void FromPage(const std::string& s) {   // "update\t<check|install|later|skip|mode|channel>\t[value]"
    std::string a = s.substr(7), val; size_t t = a.find('\t'); if (t != std::string::npos) { val = a.substr(t + 1); a.resize(t); }
    std::string offerVersion; { Lock l; offerVersion = update::offerVersion; }   // the worker thread may write it meanwhile
    if (a == "check") { silent = false; Run(false); Log("update: check requested"); }
    else if (a == "install") {   // value: the ticked ids ("mxb-ui,tracktalk"), none = everything offered
        { Lock l; plugSel = val; }
        silent = false; Log("update: install requested (%s)", val.empty() ? "everything offered" : val.c_str()); Run(true);
    }
    else if (a == "later") SetEnvironmentVariableW(L"MXBUI_UPDATE_LATER", U2W(OfferKey()).c_str());
    else if (a == "skip") { const std::string k = OfferKey(); WriteUserSetting(L"update_skip", U2W(k).c_str()); Log("update: %s skipped", k.c_str()); }
    else if (a == "mode") {   // "off", "30" or "1" (minutes between the checks during play)
        WriteUserSetting(L"update_check", val == "off" ? L"off" : L"start");
        if (val == "1" || val == "30") WriteUserSetting(L"update_interval", U2W(val).c_str());
        Post();
    }
    else if (a == "channel") {   // "stable" or "preview": check again on the new channel (an offer from the old one no longer counts)
        if (Busy()) { Post(); return; }
        WriteUserSetting(L"update_channel", val == "preview" ? L"preview" : L"stable");
        { Lock l; offerVersion.clear(); offerNotes.clear(); offerJson.clear(); offerSig.clear(); for (auto& q : plugs) q.offer.clear(); }
        Log("update: channel %s", Channel().c_str());
        silent = false; Run(false);
    }
    else if (a == "plugchannel") {   // "<plugin id>\t<stable|preview|default>": this plugin's own channel (Settings > Interface > Plugin Updates)
        if (Busy()) { Post(); return; }
        const size_t t2 = val.find('\t'); if (t2 == std::string::npos) { Post(); return; }
        const std::string id = val.substr(0, t2), ch = val.substr(t2 + 1);
        bool known = false; { Lock l; for (auto& q : plugs) if (q.id == id) known = true; }
        if (!known || (ch != "stable" && ch != "preview" && ch != "default")) { Post(); return; }   // (only a plugin found at the last check; the id is then a safe name)
        WriteUserSetting(U2W("update_channel_" + id).c_str(), ch == "default" ? L"" : U2W(ch).c_str());
        { Lock l; for (auto& q : plugs) if (q.id == id) { q.offer.clear(); q.notes.clear(); q.json.clear(); q.sig.clear(); } }
        Log("update: %s channel %s", id.c_str(), ch == "default" ? ("default (" + Channel() + ")").c_str() : ch.c_str());
        silent = false; Run(false);
    }
    else if (a == "state") Post();
    else if (a == "open") {   // the Menus page was opened: check again if the last check is more than 5 minutes old
        ULONGLONG last; State st; { Lock l; last = lastCheck; st = state; }
        if (Mode() == "start" && g_lastPage.rfind("home/", 0) == 0 && !Busy() && st != Available && st != Downloading && st != Installing && st != Ready &&
            GetTickCount64() - last > 5 * 60 * 1000ULL) { silent = false; Run(false); Log("update: check (Menus page opened)"); }
        else Post();
    }
}
}   // namespace update

static void UpdateStart() {
    if (!update::csInit) { InitializeCriticalSection(&update::cs); update::csInit = true; }
    {   // the running version's own plugins (an update installed by an older core did not copy them): versions\<active>\plugins
        std::string act; HANDLE f = CreateFileW((g_dataDir + L"versions\\active.txt").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (f != INVALID_HANDLE_VALUE) { char b[64] = {}; DWORD got = 0; ReadFile(f, b, sizeof b - 1, &got, nullptr); CloseHandle(f); act.assign(b, got); }
        while (!act.empty() && (act.back() == '\n' || act.back() == '\r' || act.back() == ' ')) act.pop_back();
        if (act == MXBUI_VERSION) update::InstallOwnPlugins(g_dataDir + L"versions\\" + U2W(act) + L"\\");
    }
    update::MigrateFolders();
    update::MarkOwnPlugins();
    if (g_cfg.updateUrl.empty()) { Log("update: no update_url - checks off"); return; }
    if (update::Mode() == "start") { update::silent = true; update::Run(false); }
}
static void UpdateStop() {
    if (!update::csInit) return;
    update::cancel = 1;
    // (a check stuck in a slow connection - WinHTTP waits up to 30 s - must not hold the game back when it ends or the core is replaced: the thread is let go,
    // the process ends anyway and a stopped core stays loaded for late threads)
    if (update::worker) { WaitForSingleObject(update::worker, 2000); CloseHandle(update::worker); update::worker = nullptr; }
}
static void UpdateFromPage(const std::string& s) { if (update::csInit) update::FromPage(s); }
// the restart notice (see InstallOwnPlugins): in the menus (any home page - never on the track) until the player answers
// "Restart now" or "Later"
static void RestartNotice(bool force) {
    static bool sent = false; if (force) sent = false;
    wchar_t note[256] = L"", ack[8] = L"";
    if (sent || !GetEnvironmentVariableW(L"MXBUI_RESTART_NOTE", note, 256) || GetEnvironmentVariableW(L"MXBUI_RESTART_ACK", ack, 8)) return;
    if (!g_pageReady || g_lastPage.rfind("home/", 0) != 0) return;
    std::string n = W2U(note), j = "{\"type\":\"notice\",\"id\":\"restart\",\"title\":\"Restart MX Bikes\",\"lines\":[\"";
    for (unsigned char c : n) { if (c == '"' || c == '\\') j += '\\'; if (c >= 0x20) j += (char)c; }
    j += "\",\"Game plugins are loaded only when MX Bikes starts - restart the game to use it.\"],\"restart\":true}";
    PostJs(U2W(j).c_str()); sent = true;
    Log("update: restart notice shown (%s)", n.c_str());
}
// "Restart now" on the restart notice: the game closes the normal way (WM_CLOSE - it saves and ends like "Exit"), a small helper
// waits for this process to end and starts the game again: Steam through Steam (steam://rungameid/655500 - its overlay, its login),
// the standalone game from its own exe. The helper is Windows PowerShell, hidden, with a fixed command (no player input in it).
static void RestartGame() {
    wchar_t exe[MAX_PATH] = L""; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring dir = exe; dir = dir.substr(0, dir.find_last_of(L"\\/"));
    auto q = [](const std::wstring& s) { std::wstring o = L"'"; for (wchar_t c : s) { if (c == L'\'') o += L"''"; else o += c; } return o + L"'"; };
    const bool steam = GetModuleHandleW(L"steam_api64.dll") != nullptr;
    // Steam: its own exe with -applaunch (reaches the running Steam client directly; steam:// needs the shell's URL handler)
    wchar_t steamExe[MAX_PATH] = L""; DWORD sz = sizeof steamExe;
    if (steam) RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamExe", RRF_RT_REG_SZ, nullptr, steamExe, &sz);
    std::wstring start = !steam ? L"Start-Process -FilePath " + q(exe) + L" -WorkingDirectory " + q(dir)
                       : steamExe[0] ? L"Start-Process -FilePath " + q(steamExe) + L" -ArgumentList '-applaunch','655500'"
                       : std::wstring(L"Start-Process 'steam://rungameid/655500'");
    // Only offer the tested conflict resolution after exit. Timeout, No and errors leave both files alone.
    const std::wstring conflict = LR"PS(
try {
  $a = Join-Path $game 'plugins\mxbfix.dlo'
  $b = $a + '.disabled'
  $ours = Join-Path $game 'plugins\mxb_fixes.dlo'
  function CanSwitch {
    if ((Get-Process -Name mxbikes -ErrorAction SilentlyContinue) -or (Test-Path -LiteralPath $b) -or !(Test-Path -LiteralPath $ours -PathType Leaf) -or !(Test-Path -LiteralPath $a -PathType Leaf)) { return $false }
    if ((Get-Item -LiteralPath $a).Attributes -band [IO.FileAttributes]::ReparsePoint) { return $false }
    return (Get-FileHash -LiteralPath $a -Algorithm SHA256).Hash -eq '16F74620F911260776D8BEAEEDF649FD5DA99FFD9A8078A43868EF07F31816CB'
  }
  if (CanSwitch) {
    $question = switch ([Globalization.CultureInfo]::CurrentUICulture.TwoLetterISOLanguageName) {
      'de' { 'MXBFix 0.1.8 kann vier Schutzfunktionen blockieren. MXBFix samt Berichten und Trainer-Reparatur deaktivieren? Zum Rückgängigmachen mxbfix.dlo.disabled in mxbfix.dlo umbenennen.' }
      'es' { 'MXBFix 0.1.8 puede bloquear cuatro protecciones. ¿Desactivar MXBFix, sus informes y la reparación del entrenador? Para revertirlo, cambia mxbfix.dlo.disabled a mxbfix.dlo.' }
      'fi' { 'MXBFix 0.1.8 voi estää neljä suojausta. Poistetaanko MXBFix, sen raportit ja harjoitusvastustajan korjaus käytöstä? Voit kumota tämän nimeämällä tiedoston mxbfix.dlo.disabled takaisin nimelle mxbfix.dlo.' }
      'fr' { 'MXBFix 0.1.8 peut bloquer quatre protections. Désactiver MXBFix, ses rapports et la réparation de du simulateur ? Pour annuler, renommez mxbfix.dlo.disabled en mxbfix.dlo.' }
      'it' { 'MXBFix 0.1.8 può bloccare quattro protezioni. Disattivare MXBFix, i rapporti e la riparazione del trainer? Per annullare, rinomina mxbfix.dlo.disabled in mxbfix.dlo.' }
      'pt' { 'MXBFix 0.1.8 pode bloquear quatro proteções. Desativar o MXBFix, os relatórios e a correção do treinador? Para desfazer, renomeie mxbfix.dlo.disabled para mxbfix.dlo.' }
      'ru' { 'MXBFix 0.1.8 может блокировать четыре защиты. Отключить MXBFix вместе с отчётами и исправлением тренера? Для отмены переименуйте mxbfix.dlo.disabled в mxbfix.dlo.' }
      default { 'MXBFix 0.1.8 can leave four Runtime Fixes inactive. Disable MXBFix including its reports and trainer repair? Rename mxbfix.dlo.disabled back to mxbfix.dlo to undo.' }
    }
    $reply = (New-Object -ComObject WScript.Shell).Popup($question,45,'MXB Runtime Fixes',292)
    if ($reply -eq 6 -and (CanSwitch)) { [IO.File]::Move($a,$b); 'MXBFix disabled' }
  }
} catch { 'Plugin switch failed: ' + $_.Exception.Message }
)PS";
    std::wstring cmd = L"& { $game = " + q(dir) + L"; $gameId = " + std::to_wstring(GetCurrentProcessId()) +
        L"; Wait-Process -Id $gameId -Timeout 60 -ErrorAction SilentlyContinue; Start-Sleep -Seconds 2; "
        L"if (Get-Process -Id $gameId -ErrorAction SilentlyContinue) { return }; " + conflict +
        L"\nif (!(Get-Process -Name mxbikes -ErrorAction SilentlyContinue)) { " + start + L"; 'started' } } *> " + q(g_dataDir + L"restart.log");
    wchar_t sys[MAX_PATH] = L""; GetSystemDirectoryW(sys, MAX_PATH);
    std::wstring ps = std::wstring(sys) + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
    std::wstring line = L"\"" + ps + L"\" -NoProfile -NonInteractive -WindowStyle Hidden -Command \"" + cmd + L"\"";
    STARTUPINFOW si = {}; si.cb = sizeof si; PROCESS_INFORMATION pi = {};
    std::vector<wchar_t> buf(line.begin(), line.end()); buf.push_back(0);
    // (out of the game's job, if it has one - else the helper would end with the game)
    if (!CreateProcessW(ps.c_str(), buf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_BREAKAWAY_FROM_JOB, nullptr, dir.c_str(), &si, &pi) &&
        !CreateProcessW(ps.c_str(), buf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, dir.c_str(), &si, &pi)) {
        Log("update: restart helper could not start (%lu) - the game stays open", GetLastError());
        return;
    }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    Log("update: restarting the game (%s)", steam ? "through Steam" : "standalone");
    SetEnvironmentVariableW(L"MXBUI_RESTART_ACK", L"1");
    if (g_hwnd) PostMessageW(g_hwnd, WM_CLOSE, 0, 0);
}
static void UpdatePageReady() { if (update::csInit) update::Post(); RestartNotice(true); }
// every frame (game thread): state to the page, and once installed: reload - not while riding
static void UpdateFrame() {
    if ((g_frame % 30) == 7) RestartNotice(false);
    if (!update::csInit) return;
    bool ch, ready; std::wstring dir; std::string err; update::State st;
    { update::Lock l; ch = update::changed; st = update::state; ready = st == update::Ready; dir = update::readyDir; err = update::error; }
    if (ch) {
        { update::Lock l; update::changed = false; }
        if (g_pageReady) update::Post();
        if (st == update::Failed) Log("update: %s", err.c_str());
        else if (st == update::Available) Log("update: %s available", update::offerVersion.c_str());
        else if (st == update::None) Log("update: up to date (%s)", MXBUI_VERSION);
    }
    {   // during play: check again every update_interval minutes (30, or 1 - Settings > Interface > "Auto check"; only in the menus);
        // a new version then asks in the menus like at start (back in the main menu from a track: below, after 10 minutes)
        static ULONGLONG nextLook = 0;
        const ULONGLONG now = GetTickCount64();
        if (now >= nextLook) {
            nextLook = now + 15 * 1000;   // look every 15 s whether a check is due (Mode() reads the settings file)
            ULONGLONG last; { update::Lock l; last = update::lastCheck; }
            const bool idle = st == update::None || st == update::Failed || st == update::Idle;
            // only in the menus (home/*: main menu, server browser, settings ...) - never on a track, in the pit box or on
            // a server, so nothing pops up while playing
            const ULONGLONG every = (ULONGLONG)update::IntervalMin() * 60 * 1000;
            if (last && now - last > every && idle && !update::Busy() && g_lastPage.rfind("home/", 0) == 0 && update::Mode() == "start") {
                update::silent = true; update::Run(false); Log("update: periodic check");
            }
            // a plugin that was not loaded (or not ready) at the last check: look at it now instead of with the next periodic check
            // (at most 3 times a game session - never a loop if a plugin's data keeps changing)
            else if (last && now - last > 10 * 1000 && idle && !update::Busy() && g_lastPage.rfind("home/", 0) == 0 && update::Mode() == "start") {
                static int again = 0;
                if (again < 3 && update::PluginsChanged()) { again++; update::silent = true; update::Run(false); Log("update: check (a plugin finished loading)"); }
            }
        }
        // back in the main menu from a track / server: check if the last check is older than 10 minutes
        static std::string prevPage;
        if (g_lastPage != prevPage) {
            const bool back = g_lastPage == "home/main_menu" && !prevPage.empty() && prevPage.rfind("home/", 0) != 0 && prevPage != "splash";
            prevPage = g_lastPage;
            ULONGLONG last; { update::Lock l; last = update::lastCheck; }
            const bool idle = st == update::None || st == update::Failed || st == update::Idle;
            if (back && last && now - last > (ULONGLONG)(update::IntervalMin() == 1 ? 1 : 10) * 60 * 1000 && idle && !update::Busy() && update::Mode() == "start") {
                update::silent = true; update::Run(false); Log("update: check (back in the main menu)");
            }
        }
    }
    if (ready && !update::reloadAsked && !RidePage(g_lastPage) && g_hostp) {
        update::reloadAsked = true;
        Log("update: installed in %s - reloading", W2U(dir).c_str());
        g_hostp->RequestReload(dir.c_str());
    }
}

// An update has its own web\ folder: the game's graphics (converted per installation) and themes the player added to
// the installation are copied in (missing ones, or newer theme files).
static void CopyTree(const std::wstring& src, const std::wstring& dst, bool onlyMissing) {
    CreateDirectoryW(dst.c_str(), nullptr);
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((src + L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring n = fd.cFileName; if (n == L"." || n == L"..") continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { CopyTree(src + n + L"\\", dst + n + L"\\", onlyMissing); continue; }
        std::wstring d = dst + n;
        WIN32_FILE_ATTRIBUTE_DATA a;
        bool have = GetFileAttributesExW(d.c_str(), GetFileExInfoStandard, &a) != FALSE;
        if (have && (onlyMissing || CompareFileTime(&a.ftLastWriteTime, &fd.ftLastWriteTime) >= 0)) continue;
        CopyFileW((src + n).c_str(), d.c_str(), FALSE);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}
// the player's own themes live in the installation (plugins\mxb_htmlui_data\web\themes - "Open theme folder"); an update runs from its
// own folder: they are taken over from there - new and changed files, and themes deleted there go here too (only the ones that
// came from the installation, marked .from-installation; the update's own themes stay). At the start, when the theme list is
// asked for (Settings > Interface) and before "Reload interface".
static void SyncThemes(const char* why) {
    if (g_coreDir == g_assetDir && !g_webCopy) return;   // (running from the installation: its themes folder is the one)
    const std::wstring from = g_assetDir + L"web\\themes\\", here = g_webDir + L"themes\\";
    int copied = 0, removed = 0;
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((from + L"*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            std::wstring t = fd.cFileName;
            if (t == L"." || t == L".." || !(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
            if (RetiredTheme(t)) continue;   // (an old theme of MXB-UI still in the installation: not taken over)
            std::wstring dst = here + t + L"\\", mark = dst + L".from-installation";
            const bool own = GetFileAttributesW(dst.c_str()) == INVALID_FILE_ATTRIBUTES || GetFileAttributesW(mark.c_str()) != INVALID_FILE_ATTRIBUTES;
            if (!own) continue;
            CopyTree(from + t + L"\\", dst, false);
            FILE* f = _wfopen(mark.c_str(), L"wb"); if (f) fclose(f);
            copied++;
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    h = FindFirstFileW((here + L"*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            std::wstring t = fd.cFileName;
            if (t == L"." || t == L".." || !(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
            if (GetFileAttributesW((here + t + L"\\.from-installation").c_str()) == INVALID_FILE_ATTRIBUTES) continue;   // (the update's own)
            if (GetFileAttributesW((from + t).c_str()) != INVALID_FILE_ATTRIBUTES) continue;
            // (RemoveTree: only below versions\, no reparse points)
            if (update::RemoveTree(here + t + L"\\")) { removed++; Log("themes: %ls was deleted in the installation - gone here too", t.c_str()); }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    static int lastC = -1, lastR = -1;
    if (removed || copied != lastC || lastR != 0) Log("themes (%s): %d of the installation taken over, %d removed", why, copied, removed);
    lastC = copied; lastR = removed;
}
static void SyncFromInstall() {
    std::wstring from = g_assetDir + L"web\\";
    if (!g_webCopy && GetFileAttributesW((from + L"img").c_str()) != INVALID_FILE_ATTRIBUTES) CopyTree(from + L"img\\", g_webDir + L"img\\", false);   // (a copy of the web files makes its own graphics)
    SyncThemes("start");
}