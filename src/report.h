// MXB-UI "Report a problem": Alt+Shift+F everywhere (menus, track, pause menu), or the button on the MXB-UI
// settings page "Menus". The page (report.js) shows the categories, an optional text and "Show what is sent"; this part builds the
// report and sends it to report_url (htmlui.ini; default: the report service, services/report-worker - it opens a GitHub issue).
// Included by htmlui.cpp (uses its helpers: Log, PostJs, JsonStr, U2W, W2U, g_dataDir, g_lastPage, g_userIni, g_theme ...).
//
// Anonymized BEFORE anything leaves the PC (and before the preview): the Windows user name and the user folder, the computer name,
// the game profile name, the own Steam name, the names of the riders of the session, Steam IDs / MX Bikes GUIDs and IP addresses
// are replaced. Sent: the last 2000 lines of the plugin's log (it never contains chat or field contents), the plugin / game
// version, edition, theme, Windows version, the page and the names of the open dialogs - no field contents, no state file.
#pragma once
#include <string>
#include <vector>
#include <regex>
#include <algorithm>
#include <atomic>
#include <winhttp.h>

namespace report {

static bool g_open = false;
static std::wstring g_logFile;   // the log this core writes (set where it is opened)
static std::wstring g_url;       // report_url
static const char* const kCats[] = { "display", "input", "sound", "chat", "players", "menu", "crash", "performance", "other" };

struct Job {
    bool send = false;           // false: preview only
    bool quiet = false;          // a crash report sent by itself: the result only to the log (crash.h)
    std::string category, text, page, dialogs, game, edition, theme, windows;
    std::vector<std::string> names;   // replaced by <name>
    std::string screenshot; int shotW = 0, shotH = 0; bool shotDropped = false;   // JPEG of the game (option, reportshot.h) - not anonymised: the player chose it
    std::wstring logFile, url;
};
static std::atomic<int> s_state{0};   // 0 idle, 1 busy, 2 result ready
static std::string s_resultJson;      // the message for the page (built by the worker)
static std::atomic<bool> s_quiet{false};   // the result of a quiet job: not to the page

// ---- anonymizing
static std::string Lower(std::string s) { for (auto& c : s) c = (char)tolower((unsigned char)c); return s; }
static void ReplaceAllCi(std::string& s, const std::string& what, const char* with) {
    if (what.size() < 3) return;   // (very short names would hit ordinary words)
    const std::string ls = Lower(s), lw = Lower(what);
    std::string out; size_t from = 0, at;
    while ((at = ls.find(lw, from)) != std::string::npos) { out.append(s, from, at - from); out += with; from = at + what.size(); }
    if (!from) return;
    out.append(s, from, std::string::npos); s.swap(out);
}
static std::string Anonymize(std::string s, const Job& j) {
    for (const auto& n : j.names) ReplaceAllCi(s, n, "<name>");
    static const std::regex steamId("7656119\\d{10}"), guid("FF0110000[0-9A-Fa-f]{7}"),
        ip("\\b(?:\\d{1,3}\\.){3}\\d{1,3}(?::\\d{1,5})?\\b");
    s = std::regex_replace(s, steamId, "<steamid>");
    s = std::regex_replace(s, guid, "<guid>");
    {   // IP addresses (with a port, if any) - four numbers that are a version stay ("MXBMRP3 1.36.1.1"): an address starts with 10 or
        // more, or has a port
        std::string out; size_t last = 0;
        for (std::sregex_iterator it(s.begin(), s.end(), ip), end; it != end; ++it) {
            const std::string m = it->str(); int bad = 0; size_t q = 0;
            for (int k = 0; k < 4; k++) { const int v = atoi(m.c_str() + q); if (v > 255) bad = 1; q = m.find('.', q); if (q == std::string::npos) break; q++; }
            if (bad || (atoi(m.c_str()) < 10 && m.find(':') == std::string::npos)) continue;
            out.append(s, last, it->position() - last); out += "<ip>"; last = it->position() + it->length();
        }
        if (last) { out.append(s, last, std::string::npos); s.swap(out); }
    }
    return s;
}
static std::string LogTail(const std::wstring& file, int lines) {
    FILE* f = _wfsopen(file.c_str(), L"rb", _SH_DENYNO);
    if (!f) return "(log not readable)";
    std::string all; char buf[65536]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) { all.append(buf, n); if (all.size() > 8u << 20) all.erase(0, all.size() - (4u << 20)); }
    fclose(f);
    size_t pos = all.size(); int count = 0;
    while (pos > 0 && count <= lines) { pos = all.rfind('\n', pos - 1); if (pos == std::string::npos) { pos = 0; break; } count++; }
    std::string tail = all.substr(pos ? pos + 1 : 0);
    if (tail.size() > 400000) tail.erase(0, tail.size() - 400000);
    return tail;
}
static void JsonEsc(std::string& out, const std::string& s) {   // UTF-8 in, JSON string out
    out += '"';
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { out += '\\'; out += (char)c; }
        else if (c == '\n') out += "\\n"; else if (c == '\r') out += "\\r"; else if (c == '\t') out += "\\t";
        else if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); out += b; }
        else out += (char)c;
    }
    out += '"';
}
static std::string BuildPayload(const Job& j, std::string& readable) {
    const std::string log = Anonymize(LogTail(j.logFile, 2000), j);
    const std::string text = Anonymize(j.text, j), page = Anonymize(j.page, j), dialogs = Anonymize(j.dialogs, j);
    std::string p = "{";
    auto field = [&](const char* k, const std::string& v, bool last = false) { p += '"'; p += k; p += "\":"; JsonEsc(p, v); if (!last) p += ','; };
    field("category", j.category); field("text", text); field("plugin", MXBUI_VERSION); field("game", j.game); field("edition", j.edition);
    field("theme", j.theme); field("windows", j.windows); field("page", page); field("dialogs", dialogs);
    if (!j.screenshot.empty()) field("screenshot", reportshot::Base64(j.screenshot));
    field("log", log, true);
    p += "}";
    int lines = 0; for (char c : log) lines += c == '\n';
    readable = "Problem: " + j.category + "\nText: " + (text.empty() ? "(none)" : text) + "\nMXB-UI " MXBUI_VERSION ", game " + j.game + " (" + j.edition +
               "), theme " + j.theme + ", " + j.windows + "\nWhere: " + page + "\nOpen dialogs: " + dialogs +
               (j.screenshot.empty() ? std::string() : "\nScreenshot of the game: " + std::to_string(j.shotW) + " x " + std::to_string(j.shotH) + " JPEG, " +
                std::to_string(j.screenshot.size() / 1024) + " KB (as it was on the screen - names on it are not removed)") + "\n\nLog (last " + std::to_string(lines) + " lines, anonymized):\n" + log;
    return p;
}
static bool Post(const std::wstring& url, const std::string& body, int& status, std::string& answer) {
    URL_COMPONENTS u = {}; u.dwStructSize = sizeof u; wchar_t host[256] = {}, path[1024] = {};
    u.lpszHostName = host; u.dwHostNameLength = 256; u.lpszUrlPath = path; u.dwUrlPathLength = 1024;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u) || u.nScheme != INTERNET_SCHEME_HTTPS) { answer = "report_url must be https"; return false; }
    HINTERNET s = WinHttpOpen((L"MXB-UI/" + U2W(MXBUI_VERSION)).c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    HINTERNET c = s ? WinHttpConnect(s, host, u.nPort, 0) : nullptr;
    HINTERNET r = c ? WinHttpOpenRequest(c, L"POST", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    bool ok = false;
    if (r) {
        WinHttpSetTimeouts(r, 5000, 10000, 15000, 15000);
        WinHttpSetOption(r, WINHTTP_OPTION_CLIENT_CERT_CONTEXT, WINHTTP_NO_CLIENT_CERT_CONTEXT, 0);   // (the site's TLS front asks for one - error 12044 - none is sent, like the update check)
        const wchar_t* hdr = L"Content-Type: application/json\r\n";
        if (WinHttpSendRequest(r, hdr, (DWORD)-1L, (LPVOID)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0) && WinHttpReceiveResponse(r, nullptr)) {
            DWORD code = 0, sz = sizeof code;
            WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &sz, WINHTTP_NO_HEADER_INDEX);
            status = (int)code;
            char buf[1024]; DWORD got = 0;
            while (WinHttpReadData(r, buf, sizeof buf, &got) && got && answer.size() < 4096) answer.append(buf, got);
            ok = true;
        } else answer = "no connection (" + std::to_string(GetLastError()) + ")";
    } else answer = "no connection";
    if (r) WinHttpCloseHandle(r); if (c) WinHttpCloseHandle(c); if (s) WinHttpCloseHandle(s);
    return ok;
}
static DWORD WINAPI Worker(void* p) {
    Job* j = (Job*)p;
    std::string readable, body = BuildPayload(*j, readable), msg;
    if (!j->send) {
        msg = "{\"type\":\"report\",\"preview\":"; JsonEsc(msg, readable); msg += "}";
    } else {
        int status = 0; std::string answer;
        bool ok = Post(j->url, body, status, answer) && status == 200 && answer.find("\"ok\":true") != std::string::npos;
        // the service took no picture (too large for it): sent once more without it - the page says so
        if (!ok && status == 413 && !j->screenshot.empty()) {
            j->screenshot.clear(); body = BuildPayload(*j, readable); answer.clear(); status = 0;
            ok = Post(j->url, body, status, answer) && status == 200 && answer.find("\"ok\":true") != std::string::npos;
            if (ok) j->shotDropped = true;
        }
        std::string id; { size_t a = answer.find("\"id\":\""); if (a != std::string::npos) { a += 6; size_t e = answer.find('"', a); if (e != std::string::npos && e - a < 40) id = answer.substr(a, e - a); } }
        std::string err; if (!ok) { size_t a = answer.find("\"error\":\""); if (a != std::string::npos) { a += 9; size_t e = answer.find('"', a); if (e != std::string::npos && e - a < 200) err = answer.substr(a, e - a); } if (err.empty()) err = status ? "server answered " + std::to_string(status) : answer; }
        msg = std::string("{\"type\":\"report\",\"sent\":") + (ok ? "true" : "false") + ",\"id\":"; JsonEsc(msg, id); msg += ",\"error\":"; JsonEsc(msg, err);
        msg += ",\"bytes\":" + std::to_string(body.size()) + (j->shotDropped ? ",\"noshot\":true" : "") + "}";
    }
    s_resultJson = msg; s_quiet = j->quiet;
    delete j;
    s_state = 2;
    return 0;
}
static void Start(Job* j) {
    if (s_state != 0) { delete j; return; }
    s_state = 1;
    HANDLE h = CreateThread(nullptr, 0, Worker, j, 0, nullptr);
    if (h) CloseHandle(h); else { s_state = 0; delete j; }
}
// game thread, every frame: hand a finished result to the page
static void Frame() {
    if (s_state != 2) return;
    const std::string m = s_resultJson; const bool quiet = s_quiet; s_state = 0;
    if (!quiet) PostJs(U2W(m).c_str());
    Log("report%s: %s", quiet ? " (crash)" : "", m.find("\"preview\"") != std::string::npos ? "preview built" : m.find("\"sent\":true") != std::string::npos ? "sent" : "sending failed");
}

}  // namespace report
