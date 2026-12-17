// MXB-UI "Report a problem": Alt+Shift+F everywhere (menus, track, pause menu), or the button on the MXB-UI
// settings page "Menus". The page (report.js) shows the categories, an optional text and "Show what is sent"; this part builds the
// report and sends it to report_url (htmlui.ini; default: the report service, services/report-worker - it opens a GitHub issue).
// Included by htmlui.cpp (uses its helpers: Log, PostJs, JsonStr, U2W, W2U, g_dataDir, g_lastPage, g_userIni, g_theme ...).
//
// Anonymized BEFORE anything leaves the PC (and before the preview): the Windows user name and the user folder, the computer name,
// the game profile name, the own Steam name, the names of the riders of the session, Steam IDs / MX Bikes GUIDs and IP addresses
// are replaced. Sent: the last 2000 lines of the plugin's log (it never contains chat or field contents), the plugin / game
// version, edition, theme, Windows version, the page and the names of the open dialogs - no field contents, no state file.
//
// Contact (optional, the player ticks it / types it in the report window): name + GUID and a Discord name go as a field of their own
// ("contact"), NOT through the anonymizing and never into the public GitHub issue - the service keeps them privately (worker.js).
// Mailbox: a random key made once on this PC (settings.ini report_inbox) goes with every report; the service keeps only its hash.
// With it the plugin asks the service in the background (at the start, then every 30 minutes while a report is open) for the replies to
// the player's own reports (POST <report_url>mine) and, when the player opens "My Reports", for the public list (GET <report_url>public).
#pragma once
#include <string>
#include <vector>
#include <regex>
#include <algorithm>
#include <atomic>
#include <winhttp.h>
#include <bcrypt.h>

namespace report {

static bool g_open = false;
static std::wstring g_logFile;   // the log this core writes (set where it is opened)
static std::wstring g_url;       // report_url
static const char* const kCats[] = { "display", "input", "sound", "chat", "players", "menu", "crash", "performance", "other" };

struct Job {
    bool send = false;           // false: preview only
    bool quiet = false;          // a crash report sent by itself: the result only to the log (crash.h)
    std::string category, text, page, dialogs, game, edition, theme, windows;
    std::string contactName, contactGuid, contactDiscord;   // private contact (only what the player chose) - not anonymised, not in the public issue
    std::string inbox;           // the mailbox key (64 hex characters; empty = the player switched the mailbox off)
    std::vector<std::string> names;   // replaced by <name>
    std::string screenshot; int shotW = 0, shotH = 0; bool shotDropped = false;   // JPEG of the game (option, reportshot.h) - not anonymised: the player chose it
    std::wstring logFile, url;
};
static std::atomic<int> s_state{0};   // 0 idle, 1 busy, 2 result ready
static std::string s_resultJson;      // the message for the page (built by the worker)
static std::atomic<bool> s_quiet{false};   // the result of a quiet job: not to the page
static std::atomic<bool> s_sentOk{false};  // a report was sent (the mailbox then looks for it)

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
static bool HasContact(const Job& j) { return !j.contactName.empty() || !j.contactGuid.empty() || !j.contactDiscord.empty(); }
static std::string BuildPayload(const Job& j, std::string& readable) {
    const std::string log = Anonymize(LogTail(j.logFile, 2000), j);
    const std::string text = Anonymize(j.text, j), page = Anonymize(j.page, j), dialogs = Anonymize(j.dialogs, j);
    std::string p = "{";
    auto field = [&](const char* k, const std::string& v, bool last = false) { p += '"'; p += k; p += "\":"; JsonEsc(p, v); if (!last) p += ','; };
    field("category", j.category); field("text", text); field("plugin", MXBUI_VERSION); field("game", j.game); field("edition", j.edition);
    field("theme", j.theme); field("windows", j.windows); field("page", page); field("dialogs", dialogs);
    if (!j.screenshot.empty()) field("screenshot", reportshot::Base64(j.screenshot));
    if (!j.inbox.empty()) field("inbox", j.inbox);
    if (HasContact(j)) {   // (a field of its own: not anonymised - the player chose to leave it - and never part of the issue text)
        p += "\"contact\":{"; bool first = true;
        auto cf = [&](const char* k, const std::string& v) { if (v.empty()) return; if (!first) p += ','; first = false; p += '"'; p += k; p += "\":"; JsonEsc(p, v); };
        cf("name", j.contactName); cf("guid", j.contactGuid); cf("discord", j.contactDiscord);
        p += "},";
    }
    field("log", log, true);
    p += "}";
    int lines = 0; for (char c : log) lines += c == '\n';
    readable = "Problem: " + j.category + "\nText: " + (text.empty() ? "(none)" : text) + "\nMXB-UI " MXBUI_VERSION ", game " + j.game + " (" + j.edition +
               "), theme " + j.theme + ", " + j.windows + "\nWhere: " + page + "\nOpen dialogs: " + dialogs +
               (j.screenshot.empty() ? std::string() : "\nScreenshot of the game: " + std::to_string(j.shotW) + " x " + std::to_string(j.shotH) + " JPEG, " +
                std::to_string(j.screenshot.size() / 1024) + " KB (as it was on the screen - names on it are not removed)") +
               (HasContact(j) ? "\n\nPrivate contact - goes only to the maintainers, NOT into the public issue (not anonymised, you chose it):" +
                                 (j.contactName.empty() ? std::string() : "\n  Name: " + j.contactName) + (j.contactGuid.empty() ? std::string() : "\n  GUID: " + j.contactGuid) +
                                 (j.contactDiscord.empty() ? std::string() : "\n  Discord: " + j.contactDiscord) : std::string()) +
               (j.inbox.empty() ? std::string() : "\n\nMailbox: a random key made on this PC goes along (only its hash is kept) - so you can read the replies under My Reports.") +
               "\n\nLog (last " + std::to_string(lines) + " lines, anonymized):\n" + log;
    return p;
}
static bool Request(const wchar_t* method, const std::wstring& url, const std::string& body, int& status, std::string& answer, size_t maxAnswer = 4096) {
    URL_COMPONENTS u = {}; u.dwStructSize = sizeof u; wchar_t host[256] = {}, path[1024] = {};
    u.lpszHostName = host; u.dwHostNameLength = 256; u.lpszUrlPath = path; u.dwUrlPathLength = 1024;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u) || u.nScheme != INTERNET_SCHEME_HTTPS) { answer = "report_url must be https"; return false; }
    HINTERNET s = WinHttpOpen((L"MXB-UI/" + U2W(MXBUI_VERSION)).c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    HINTERNET c = s ? WinHttpConnect(s, host, u.nPort, 0) : nullptr;
    HINTERNET r = c ? WinHttpOpenRequest(c, method, path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    bool ok = false;
    if (r) {
        WinHttpSetTimeouts(r, 5000, 10000, 15000, 15000);
        WinHttpSetOption(r, WINHTTP_OPTION_CLIENT_CERT_CONTEXT, WINHTTP_NO_CLIENT_CERT_CONTEXT, 0);   // (the site's TLS front asks for one - error 12044 - none is sent, like the update check)
        const wchar_t* hdr = body.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : L"Content-Type: application/json\r\n";
        if (WinHttpSendRequest(r, hdr, body.empty() ? 0 : (DWORD)-1L, body.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0) && WinHttpReceiveResponse(r, nullptr)) {
            DWORD code = 0, sz = sizeof code;
            WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &sz, WINHTTP_NO_HEADER_INDEX);
            status = (int)code;
            char buf[1024]; DWORD got = 0;
            while (WinHttpReadData(r, buf, sizeof buf, &got) && got && answer.size() < maxAnswer) answer.append(buf, got);
            ok = true;
        } else answer = "no connection (" + std::to_string(GetLastError()) + ")";
    } else answer = "no connection";
    if (r) WinHttpCloseHandle(r); if (c) WinHttpCloseHandle(c); if (s) WinHttpCloseHandle(s);
    return ok;
}
static bool Post(const std::wstring& url, const std::string& body, int& status, std::string& answer) { return Request(L"POST", url, body, status, answer); }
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
        if (ok) s_sentOk = true;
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

// ---- the mailbox: replies to the player's own reports (and the public list), asked in a thread of its own - never on the game thread
static std::string s_mbResult;               // the message for the page ({"type":"reports",...}), built by the thread
static std::atomic<int> s_mbState{0};        // 0 idle, 1 busy, 2 result ready
static std::atomic<bool> s_mbLastOpen{false}; // the last answer for "mine" held an open report
struct MbJob { bool pub; std::wstring url; std::string key; };
// a random key: 32 bytes as 64 hex characters (empty when the system gives none)
static std::string NewKey() {
    unsigned char b[32] = {};
    if (BCryptGenRandom(nullptr, b, sizeof b, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) return "";
    static const char* hx = "0123456789abcdef"; std::string k;
    for (unsigned char c : b) { k += hx[c >> 4]; k += hx[c & 15]; }
    return k;
}
static DWORD WINAPI MbWorker(void* p) {
    MbJob* j = (MbJob*)p;
    int status = 0; std::string answer;
    const bool ok = (j->pub ? Request(L"GET", j->url + L"public", "", status, answer, 1u << 20)
                            : Request(L"POST", j->url + L"mine", "{\"key\":\"" + j->key + "\"}", status, answer, 1u << 20)) &&
                    status == 200 && answer.size() > 2 && answer.size() < (1u << 20) && answer[0] == '{' && answer.find("\"ok\":true") != std::string::npos;
    // (anything else - an older service without these routes, no connection - is "not available": the page shows a calm empty state)
    std::string m = std::string("{\"type\":\"reports\",\"kind\":\"") + (j->pub ? "public" : "mine") + "\",\"ok\":" + (ok ? "true" : "false") + ",\"status\":" + std::to_string(status);
    if (ok) m += ",\"data\":" + answer;
    m += "}";
    if (ok && !j->pub) s_mbLastOpen = answer.find("\"state\":\"open\"") != std::string::npos;
    s_mbResult = m; delete j; s_mbState = 2;
    return 0;
}
static bool MbStart(bool pub, const std::wstring& url, const std::string& key) {
    if (s_mbState != 0 || url.empty() || (!pub && key.empty())) return false;
    s_mbState = 1;
    HANDLE h = CreateThread(nullptr, 0, MbWorker, new MbJob{ pub, url, key }, 0, nullptr);
    if (h) { CloseHandle(h); return true; }
    s_mbState = 0; return false;
}
static void Start(Job* j) {
    if (s_state != 0) { delete j; return; }
    s_state = 1;
    HANDLE h = CreateThread(nullptr, 0, Worker, j, 0, nullptr);
    if (h) CloseHandle(h); else { s_state = 0; delete j; }
}
// game thread, every frame: hand a finished result to the page
static void Frame() {
    if (s_mbState == 2) { const std::string m = s_mbResult; s_mbState = 0; PostJs(U2W(m).c_str()); Log("reports: %s", m.find("\"ok\":true") != std::string::npos ? (m.find("\"public\"") != std::string::npos ? "public list read" : "mailbox read") : "service not available"); }
    if (s_state != 2) return;
    const std::string m = s_resultJson; const bool quiet = s_quiet; s_state = 0;
    if (!quiet) PostJs(U2W(m).c_str());
    Log("report%s: %s", quiet ? " (crash)" : "", m.find("\"preview\"") != std::string::npos ? "preview built" : m.find("\"sent\":true") != std::string::npos ? "sent" : "sending failed");
}

}  // namespace report
