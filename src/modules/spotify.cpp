// MXB-UI music module, taken over 1:1 from the old UI (src/spotify.cpp, handoff 02 "Spotify"; "Spotify
// kannst du 1:1 uebernehmen"). Changes: the player page and its token / device answers come from musicsrv.cpp and need
// the per-game key (the old /api/spotify/token gave the token to any local caller); names.
//
// Spotify: sign-in in the user's browser (Authorization Code with PKCE - no client
// secret) and control of a Spotify device (usually the Spotify app on this PC) over
// the Web API: playlists, play / pause / next, a playlist at game start.
//
// The user registers their own app at developer.spotify.com (free) and enters its
// Client ID; its redirect URI must be  http://127.0.0.1:8765/api/spotify/callback
// Starting playback needs Spotify Premium (the Web API's rule).
//
// The refresh token is kept in config.ini, encrypted for this Windows user (DPAPI).
//
// Playback without the Spotify app: the plugin starts a hidden Microsoft Edge (it has
// Spotify's DRM, the game's browser has not) with ui/spotify-player.html - Spotify's Web
// Playback SDK, a Spotify device named "MX Bikes" - and plays on it. Edge runs in a job
// object: it ends with the game.
#include "../detached.h"
#include <windows.h>
#include <bcrypt.h>
#include <shellapi.h>
#include <wincrypt.h>
#include <winhttp.h>

#include <atomic>
#include <mutex>
#include <regex>
#include <string>
#include <vector>
#include <ctime>

#include "life.h"
#include "spotify_resume.h"
#include <tlhelp32.h>

void logf(const char* fmt, ...);

namespace spotify {
namespace {
std::mutex g_mx;
std::string g_ini, g_clientId, g_redirect;
std::string g_access, g_refresh;      // tokens (access: about an hour)
ULONGLONG g_accessUntil = 0;
// the sign-ins in progress: state -> PKCE verifier, the last few (Connect pressed twice: either browser tab works) for 15 min,
// also in [spotify] pending (DPAPI, like the token) - a core reloaded meanwhile (an update) still knows them. g_doneState: the
// sign-in that just worked (the browser coming back a second time shows "connected", not an error)
struct Pending { std::string state, verifier; long long at; };
std::vector<Pending> g_pending;
std::string g_doneState; long long g_doneAt = 0;
std::string g_error;                  // the last problem, for the UI
std::string g_webDevice;              // the "MX Bikes" device (hidden Edge), "" = not ready
std::string g_webError;
DWORD g_webPid = 0;
HANDLE g_job = nullptr;               // Edge's job: killed when the game ends
int g_port = 8765;
std::string g_edgeProfile;
std::string g_key;                    // the player page's key (musicsrv.cpp)
std::mutex g_resumeMx;
std::string g_resumeJson,g_resumeFile;
bool g_resumeChecked=false;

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
std::string b64url(const unsigned char* d, size_t n) {
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string o;
    for (size_t i = 0; i < n; i += 3) {
        const unsigned v = d[i] << 16 | (i + 1 < n ? d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        o += t[(v >> 18) & 63]; o += t[(v >> 12) & 63];
        if (i + 1 < n) o += t[(v >> 6) & 63];
        if (i + 2 < n) o += t[v & 63];
    }
    return o;
}
std::string randomUrl(size_t bytes) {
    std::vector<unsigned char> b(bytes);
    BCryptGenRandom(nullptr, b.data(), (ULONG)b.size(), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    return b64url(b.data(), b.size());
}
std::string sha256url(const std::string& s) {
    unsigned char h[32] = {};
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0) {
        BCryptHash(alg, nullptr, 0, (PUCHAR)s.data(), (ULONG)s.size(), h, sizeof h);
        BCryptCloseAlgorithmProvider(alg, 0);
    }
    return b64url(h, sizeof h);
}
// DPAPI: readable only by this Windows user on this PC; stored as hex.
std::string protect(const std::string& s) {
    DATA_BLOB in{(DWORD)s.size(), (BYTE*)s.data()}, out{};
    if (!CryptProtectData(&in, L"mxb-webui spotify", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return "";
    std::string hex;
    for (DWORD i = 0; i < out.cbData; ++i) { char b[3]; snprintf(b, sizeof b, "%02x", out.pbData[i]); hex += b; }
    LocalFree(out.pbData);
    return hex;
}
std::string unprotect(const std::string& hex) {
    std::vector<BYTE> raw;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) raw.push_back((BYTE)strtol(hex.substr(i, 2).c_str(), nullptr, 16));
    DATA_BLOB in{(DWORD)raw.size(), raw.data()}, out{};
    if (raw.empty() || !CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return "";
    std::string s((char*)out.pbData, out.cbData);
    LocalFree(out.pbData);
    return s;
}
// A field of a flat JSON answer ("key": "text" or number).
std::string jsonStr(const std::string& s, const char* key) {
    const std::string k = std::string("\"") + key + "\"";
    size_t p = s.find(k);
    if (p == std::string::npos) return "";
    p = s.find(':', p + k.size());
    if (p == std::string::npos) return "";
    ++p;
    while (p < s.size() && isspace((unsigned char)s[p])) ++p;
    if (p < s.size() && s[p] == '"') {
        std::string o;
        for (size_t i = p + 1; i < s.size() && s[i] != '"'; ++i) { if (s[i] == '\\' && i + 1 < s.size()) ++i; o += s[i]; }
        return o;
    }
    size_t e = p;
    while (e < s.size() && (isalnum((unsigned char)s[e]) || s[e] == '.' || s[e] == '-')) ++e;
    return s.substr(p, e - p);
}

// One HTTPS request; returns the status (0: no answer).
int https(const wchar_t* host, const std::string& method, const std::string& path, const std::string& headers,
          const std::string& body, std::string& out) {
    int status = 0;
    HINTERNET ses = WinHttpOpen(L"MXB-UI", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
    if (!ses) return 0;
    WinHttpSetTimeouts(ses, 4000, 4000, 8000, 8000);
    HINTERNET con = WinHttpConnect(ses, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET req = con ? WinHttpOpenRequest(con, widen(method).c_str(), widen(path).c_str(), nullptr, nullptr,
                                             WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    if (req) {
        const std::wstring hdr = widen(headers);
        if (WinHttpSendRequest(req, hdr.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : hdr.c_str(), (DWORD)-1,
                               body.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0) &&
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
        WinHttpCloseHandle(req);
    }
    if (con) WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);
    return status;
}

// [spotify] pending = DPAPI of "state verifier time;..." (g_mx held)
void savePending() {
    std::string raw;
    for (const auto& p : g_pending) raw += p.state + " " + p.verifier + " " + std::to_string(p.at) + ";";
    WritePrivateProfileStringA("spotify", "pending", raw.empty() ? "" : protect(raw).c_str(), g_ini.c_str());
}
void loadPending() {   // (g_mx held)
    char b[8192] = "";
    GetPrivateProfileStringA("spotify", "pending", "", b, sizeof b, g_ini.c_str());
    g_pending.clear();
    if (!b[0]) return;
    const std::string raw = unprotect(b); const long long now = (long long)time(nullptr);
    size_t at = 0;
    while (at < raw.size()) {
        size_t e = raw.find(';', at); if (e == std::string::npos) break;
        const std::string one = raw.substr(at, e - at); at = e + 1;
        const size_t a = one.find(' '), c = one.rfind(' ');
        if (a == std::string::npos || c == a) continue;
        Pending p{one.substr(0, a), one.substr(a + 1, c - a - 1), atoll(one.c_str() + c + 1)};
        if (now - p.at < 900) g_pending.push_back(p);
    }
}
void saveRefresh() {   // (g_mx held)
    WritePrivateProfileStringA("spotify", "token", g_refresh.empty() ? nullptr : protect(g_refresh).c_str(), g_ini.c_str());
}
// Tokens from an answer of the token endpoint.
bool takeTokens(const std::string& ans) {
    const std::string at = jsonStr(ans, "access_token");
    if (at.empty()) { g_error = jsonStr(ans, "error_description"); if (g_error.empty()) g_error = jsonStr(ans, "error"); return false; }
    g_access = at;
    g_accessUntil = GetTickCount64() + (ULONGLONG)(std::max)(60, atoi(jsonStr(ans, "expires_in").c_str()) - 60) * 1000;
    const std::string rt = jsonStr(ans, "refresh_token");
    if (!rt.empty()) { g_refresh = rt; saveRefresh(); }
    g_error.clear();
    return true;
}
bool refreshNow() {   // (g_mx held)
    if (g_refresh.empty() || g_clientId.empty()) return false;
    std::string ans;
    const std::string body = "grant_type=refresh_token&refresh_token=" + urlEnc(g_refresh) + "&client_id=" + urlEnc(g_clientId);
    const int st = https(L"accounts.spotify.com", "POST", "/api/token", "Content-Type: application/x-www-form-urlencoded\r\n", body, ans);
    if (st == 200 && takeTokens(ans)) return true;
    if (st == 400) { g_refresh.clear(); saveRefresh(); g_access.clear(); }   // revoked: sign in again
    logf("spotify: token refresh failed (%d)", st);
    return false;
}
bool token(std::string& t) {
    std::lock_guard<std::mutex> lk(g_mx);
    if (g_access.empty() || GetTickCount64() > g_accessUntil) { if (!refreshNow()) return false; }
    t = g_access;
    return true;
}
}  // namespace

// ---- public ----
void init(const std::string& configIni, int port, const std::string& key) {
    std::lock_guard<std::mutex> lk(g_mx);
    g_ini = configIni;
    g_resumeFile=configIni.substr(0,configIni.find_last_of("\\/"))+"\\spotify-resume.json";
    {std::lock_guard<std::mutex> resumeLock(g_resumeMx);
        HANDLE f=CreateFileA(g_resumeFile.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        if(f!=INVALID_HANDLE_VALUE){DWORD size=GetFileSize(f,nullptr),got=0;
            if(size>0&&size<2*1024*1024){g_resumeJson.resize(size);if(ReadFile(f,g_resumeJson.data(),size,&got,nullptr)&&got==size)g_resumeChecked=true;else g_resumeJson.clear();}
            CloseHandle(f);}}
    g_port = port;
    g_key = key;
    g_edgeProfile = configIni.substr(0, configIni.find_last_of("\\/")) + "\\edge-spotify";
    g_redirect = "http://127.0.0.1:" + std::to_string(port) + "/api/spotify/callback";
    char id[128] = "", tok[4096] = "";
    GetPrivateProfileStringA("spotify", "client_id", "", id, sizeof id, g_ini.c_str());
    GetPrivateProfileStringA("spotify", "token", "", tok, sizeof tok, g_ini.c_str());
    g_clientId = id;
    g_refresh = tok[0] ? unprotect(tok) : "";
    logf("spotify: client id %s, %s", g_clientId.empty() ? "missing" : "set", g_refresh.empty() ? "not signed in" : "signed in before");
}
std::string redirectUri() { std::lock_guard<std::mutex> lk(g_mx); return g_redirect; }
bool configured() { std::lock_guard<std::mutex> lk(g_mx); return !g_clientId.empty(); }

void setClientId(const std::string& id) {
    std::lock_guard<std::mutex> resumeLock(g_resumeMx);
    std::lock_guard<std::mutex> lk(g_mx);
    std::string clean;
    for (char c : id) if (isalnum((unsigned char)c)) clean += c;
    if (clean == g_clientId) return;
    DeleteFileA(g_resumeFile.c_str());g_resumeJson.clear();g_resumeChecked=false;
    g_clientId = clean;
    WritePrivateProfileStringA("spotify", "client_id", clean.c_str(), g_ini.c_str());
    g_refresh.clear(); g_access.clear(); saveRefresh();   // another app: sign in again
}

// Opens Spotify's sign-in page in the default browser.
bool login() {
    std::string url;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        if (g_clientId.empty()) { g_error = "no client id"; return false; }
        loadPending();   // (another core may have started one: kept)
        const std::string verifier = randomUrl(48), state = randomUrl(16);
        g_pending.push_back({state, verifier, (long long)time(nullptr)});
        while (g_pending.size() > 4) g_pending.erase(g_pending.begin());
        savePending();
        const char* scopes = "user-read-playback-state user-modify-playback-state user-read-currently-playing "
                             "playlist-read-private playlist-read-collaborative user-library-read "
                             "streaming user-read-email user-read-private";   // (the last three: the Web Playback SDK)
        url = "https://accounts.spotify.com/authorize?response_type=code&client_id=" + urlEnc(g_clientId) +
              "&redirect_uri=" + urlEnc(g_redirect) + "&code_challenge_method=S256&code_challenge=" + sha256url(verifier) +
              "&state=" + state + "&scope=" + urlEnc(scopes);
    }
    detached::Open(widen(url));   // (the login page outside the game)
    return true;
}

// The browser comes back with ?code=&state= : exchanged for tokens. Returns a page for the browser.
std::string callback(const std::string& code, const std::string& state, const std::string& error, bool* signedIn) {
    if (signedIn) *signedIn = false;
    // (the text is HTML-escaped: it can come from the address the browser was sent to - never markup from outside)
    auto esc = [](const std::string& s) {
        std::string o;
        for (char ch : s) {
            if (ch == '<') o += "&lt;"; else if (ch == '>') o += "&gt;"; else if (ch == '&') o += "&amp;";
            else if (ch == '"') o += "&quot;"; else if (ch == 0x27) o += "&#39;"; else o += ch;
        }
        return o;
    };
    auto page = [esc](const char* title, const std::string& raw) {
        const std::string text = esc(raw.size() > 200 ? raw.substr(0, 200) : raw);
        return std::string("<!doctype html><html><head><meta charset=\"utf-8\"><title>MXB-UI</title></head>"
                           "<body style=\"font-family:Segoe UI,sans-serif;background:#111318;color:#f2f3f5;display:grid;place-items:center;height:100vh;margin:0\">"
                           "<div style=\"text-align:center\"><h2>") + title + "</h2><p style=\"color:#aaa\">" + text + "</p></div></body></html>";
    };
    std::string verifier, client, redirect;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        // only the answer to a sign-in MXB-UI started (its state) counts - also an error: any web page could call this address
        if (!state.empty() && state == g_doneState && (long long)time(nullptr) - g_doneAt < 300 && !g_refresh.empty())
            return page("Spotify connected &#10004;", "You can close this tab and go back to MX Bikes.");   // (the same answer again: a reload)
        loadPending();
        size_t k = 0; while (k < g_pending.size() && (state.empty() || g_pending[k].state != state)) k++;
        if (k == g_pending.size()) {
            logf("spotify: sign-in answer with an unknown state (%d sign-in(s) open) - not taken", (int)g_pending.size());
            return page("Spotify: not connected", "The sign-in did not come from MXB-UI (state). Press Connect with Spotify again in the game and use the newest browser tab.");
        }
        verifier = g_pending[k].verifier; client = g_clientId; redirect = g_redirect;
        g_pending.erase(g_pending.begin() + k); savePending();
        if (!error.empty()) { g_error = error.substr(0, 100); return page("Spotify: not connected", error); }
    }
    std::string ans;
    const std::string body = "grant_type=authorization_code&code=" + urlEnc(code) + "&redirect_uri=" + urlEnc(redirect) +
                             "&client_id=" + urlEnc(client) + "&code_verifier=" + urlEnc(verifier);
    const int st = https(L"accounts.spotify.com", "POST", "/api/token", "Content-Type: application/x-www-form-urlencoded\r\n", body, ans);
    std::lock_guard<std::mutex> lk(g_mx);
    if (st == 200 && takeTokens(ans)) {
        logf("spotify: signed in");
        g_doneState = state; g_doneAt = (long long)time(nullptr);
        g_pending.clear(); savePending();
        if (signedIn) *signedIn = true;
        return page("Spotify connected &#10004;", "You can close this tab and go back to MX Bikes.");
    }
    logf("spotify: sign-in failed (%d) %s", st, g_error.c_str());
    return page("Spotify: not connected", g_error.empty() ? "The token exchange failed." : g_error);
}

void logout() {
    std::lock_guard<std::mutex> resumeLock(g_resumeMx);
    std::lock_guard<std::mutex> lk(g_mx);
    g_refresh.clear(); g_access.clear(); saveRefresh();
    DeleteFileA(g_resumeFile.c_str());g_resumeJson.clear();g_resumeChecked=false;
}

// GET / PUT / POST on api.spotify.com/v1 (the answer's JSON as it comes). Returns the status.
int api(const std::string& method, const std::string& path, const std::string& body, std::string& out) {
    std::string t;
    if (!token(t)) return 401;
    std::string hdr = "Authorization: Bearer " + t + "\r\n";
    if (!body.empty() || method == "PUT" || method == "POST") hdr += "Content-Type: application/json\r\n";
    const int st = https(L"api.spotify.com", method, "/v1" + path, hdr, body, out);
    if (st == 401) { std::lock_guard<std::mutex> lk(g_mx); g_access.clear(); }
    return st;
}

// ---- the "MX Bikes" device (hidden Edge) ----
// Snapshot BEFORE device activation or any shuffle/play/volume mutation. Never
// replace the original snapshot with the game's playlist on retries/hot reload.
bool rememberPlayback() {
    std::lock_guard<std::mutex> lock(g_resumeMx);
    if(g_resumeChecked&&spotify_resume::parse(g_resumeJson).valid())return true;
    g_resumeChecked=false;g_resumeJson.clear();
    std::string state;int code=api("GET","/me/player","",state);
    if(code==204 || (code==200&&!spotify_resume::parse(state).valid())) {
        // A closed desktop app often removes the only Connect device. Its
        // previous selection is NOT represented by a 204 response. Bring that
        // app back without starting a track or changing its context.
        logf("spotify: no playback state; opening desktop app to recover paused selection");
        ShellExecuteW(nullptr,L"open",L"spotify:",nullptr,nullptr,SW_HIDE);
        std::string desktop;
        for(int i=0;i<12&&!life::quitting();++i) {
            Sleep(500);
            code=api("GET","/me/player","",state);
            if(spotify_resume::canCapture(code,state))break;
            if(desktop.empty()) {
                std::string devices;
                if(api("GET","/me/player/devices","",devices)==200) {
                    const std::regex objects("\\{[^{}]*\\}");
                    for(std::sregex_iterator it(devices.begin(),devices.end(),objects),end;it!=end;++it){
                        const auto obj=it->str();
                        if(spotify_resume::text(obj,"type")=="Computer"&&spotify_resume::text(obj,"name")!="MX Bikes") {
                            desktop=spotify_resume::text(obj,"id");if(!desktop.empty())break;
                        }
                    }
                    if(!desktop.empty()){std::string answer;
                        api("PUT","/me/player","{\"device_ids\":[\""+desktop+"\"],\"play\":false}",answer);}
                }
            }
        }
    }
    if(!spotify_resume::canCapture(code,state)) {
        logf("spotify: could not capture restorable playback (%d); autostart skipped",code);return false;
    }
    const auto tmp=g_resumeFile+".tmp";
    HANDLE f=CreateFileA(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    DWORD written=0;bool ok=f!=INVALID_HANDLE_VALUE;
    if(ok){ok=WriteFile(f,state.data(),(DWORD)state.size(),&written,nullptr)&&written==state.size();CloseHandle(f);}
    if(ok)ok=MoveFileExA(tmp.c_str(),g_resumeFile.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
    if(!ok){DeleteFileA(tmp.c_str());logf("spotify: could not persist playback snapshot; autostart skipped");return false;}
    g_resumeJson=state;g_resumeChecked=true;
    const auto saved=spotify_resume::parse(state);
    logf("spotify: saved actual pre-game playback (context %s, track %s, position %d ms)",saved.context.c_str(),saved.track.c_str(),saved.position);return true;
}
// What was playing before the game took Spotify over, back on its device: the same playlist / album,
// the same track at the same place, paused, at the same volume, shuffle and repeat as before.
// Order: our player paused -> playback moved to that device (not playing) -> muted there -> the track
// loaded and paused at once -> place, shuffle, repeat -> its volume back. The volume is ALWAYS put
// back at the end, whatever failed on the way (never leave someone's Spotify at 0).
void restorePlayback() {
    std::lock_guard<std::mutex> lock(g_resumeMx);
    if(!g_resumeChecked)return;
    const auto saved=spotify_resume::parse(g_resumeJson);
    if(!saved.valid()){DeleteFileA(g_resumeFile.c_str());g_resumeJson.clear();g_resumeChecked=false;return;}
    const auto device="device_id="+urlEnc(saved.device);
    std::string answer;
    auto put=[&](const std::string& path,const std::string& body="") {
        const int code=api("PUT",path,body,answer);return code>=200&&code<300;
    };
    auto current=[&]{std::string now;if(api("GET","/me/player","",now)!=200)return spotify_resume::State();return spotify_resume::parse(now);};
    auto playing=[&]{std::string now;if(api("GET","/me/player","",now)!=200)return false;return spotify_resume::field(now,"is_playing")=="true";};
    put("/me/player/pause");                                                  // (ours, wherever it is)
    bool moved=false;
    for(int i=0;i<3&&!moved;++i){
        put("/me/player","{\"device_ids\":[\""+saved.device+"\"],\"play\":false}");
        for(int k=0;k<10&&!moved;++k){Sleep(200);moved=current().device==saved.device;}
    }
    if(!moved)logf("spotify: restore: the device of before did not take the playback - trying anyway");
    const bool muted=put("/me/player/volume?volume_percent=0&"+device);
    if(muted)Sleep(250);
    const bool loaded=put("/me/player/play?"+device,saved.body());
    bool paused=false;
    for(int i=0;i<10&&!paused;++i){
        put("/me/player/pause?"+device);Sleep(200);
        const auto now=current();
        paused=now.track==saved.track&&!playing();
    }
    bool ok=loaded&&paused;
    ok=put("/me/player/seek?position_ms="+std::to_string(saved.position)+"&"+device)&&ok;
    ok=put("/me/player/shuffle?state="+std::string(saved.shuffle?"true":"false")+"&"+device)&&ok;
    if(saved.repeat=="off"||saved.repeat=="track"||saved.repeat=="context")ok=put("/me/player/repeat?state="+saved.repeat+"&"+device)&&ok;
    const int vol=saved.volume>=0&&saved.volume<=100?saved.volume:-1;
    if(vol>=0){
        bool back=false;
        for(int i=0;i<4&&!back;++i){back=put("/me/player/volume?volume_percent="+std::to_string(vol)+"&"+device);if(!back)Sleep(300);}
        if(!back)logf("spotify: restore: could not put the volume back to %d%%",vol);
    }
    // (one attempt: a snapshot kept for "next time" would be applied to whatever plays then)
    DeleteFileA(g_resumeFile.c_str());g_resumeJson.clear();g_resumeChecked=false;
    logf("spotify: restore of the music before the game %s (moved %d, muted %d, loaded %d, paused %d, volume %d)",
         ok?"done":"incomplete",moved,muted,loaded,paused,vol);
}
// The game never had Spotify this time: a saved state of before is not ours to put back.
void forgetPlayback() {
    std::lock_guard<std::mutex> lock(g_resumeMx);
    if(g_resumeChecked)logf("spotify: saved music of before dropped (Spotify was not taken over)");
    DeleteFileA(g_resumeFile.c_str());g_resumeJson.clear();g_resumeChecked=false;
}
// Is the device Spotify plays on (or paused on) right now our own "MX Bikes" player?
bool activeIsOurs() {
    std::string st;
    if(api("GET","/me/player","",st)!=200)return false;
    return spotify_resume::text(spotify_resume::field(st,"device"),"name")=="MX Bikes";
}
void setWebDevice(const std::string& id, const std::string& error) {
    std::lock_guard<std::mutex> lk(g_mx);
    if (!error.empty()) { g_webError = error; logf("spotify: web player: %s", error.c_str()); return; }
    if (id != g_webDevice) logf("spotify: web player device %s", id.empty() ? "gone" : "ready");
    g_webDevice = id;
    if (!id.empty()) g_webError.clear();
}
std::string accessToken() { std::string t; return token(t) ? t : ""; }
static std::wstring edgePath() {
    for (const wchar_t* key : {L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\msedge.exe",
                               L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\chrome.exe"}) {
        wchar_t v[MAX_PATH] = L"";
        DWORD sz = sizeof v;
        for (HKEY root : {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER})
            if (RegGetValueW(root, key, nullptr, RRF_RT_REG_SZ, nullptr, v, &sz) == ERROR_SUCCESS && v[0]) return v;
    }
    return L"";
}
// Edge's job: named per game process, so a new core (after a swap) finds the same one.
// Edge's starter exits at once and hands over to a child: "running" = processes in the job.
static HANDLE theJob() {   // (g_mx held)
    if (g_job) return g_job;
    const std::wstring name = L"MXB_UI_Spotify_" + std::to_wstring(GetCurrentProcessId());
    g_job = OpenJobObjectW(JOB_OBJECT_ALL_ACCESS, FALSE, name.c_str());
    if (!g_job) {
        g_job = CreateJobObjectW(nullptr, name.c_str());
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;   // ends with the game
        if (g_job) SetInformationJobObject(g_job, JobObjectExtendedLimitInformation, &li, sizeof li);
    }
    return g_job;
}
static bool playerRunning() {   // (g_mx held)
    HANDLE job = theJob();
    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION ai{};
    return job && QueryInformationJobObject(job, JobObjectBasicAccountingInformation, &ai, sizeof ai, nullptr) && ai.ActiveProcesses > 0;
}
// Its windows: out of sight - those of every process in Edge's job (Edge hands the start on
// to a child process). NOT hidden: Chromium gives no sound for a hidden window. Instead
// parked far off-screen as a tool window (no taskbar button, never activated); the game
// keeps the keyboard focus. Watched while the player runs (Edge may move or show some).
static void hideWindowsOf(DWORD) {
    static std::atomic<bool> watching{false};
    if (watching.exchange(true)) return;
    const HWND game = GetForegroundWindow();
    life::spawn([game] {
        for (int i = 0; !life::quitting(); ++i) {
            HANDLE job;
            { std::lock_guard<std::mutex> lk(g_mx); job = playerRunning() ? g_job : nullptr; }
            if (!job) break;   // (as long as the player runs)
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
                if (!(ex & WS_EX_TOOLWINDOW) || r.left > -30000) {
                    ShowWindow(w, SW_HIDE);   // (the taskbar button goes with the style change only while hidden)
                    SetWindowLongW(w, GWL_EXSTYLE, (ex | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE) & ~WS_EX_APPWINDOW);
                    SetWindowPos(w, HWND_BOTTOM, -32000, -32000, 420, 240, SWP_NOACTIVATE);
                    ShowWindow(w, SW_SHOWNOACTIVATE);
                    if (c.game && IsWindow(c.game) && GetForegroundWindow() == w) SetForegroundWindow(c.game);
                }
                return TRUE;
            }, (LPARAM)&ctx);
            Sleep(i < 100 ? 50 : 1000);   // (quick at the start, then now and then)
        }
        watching = false;
    });
}
// Starts the hidden Edge with the player page (if not running yet). False: no Edge / Chrome.
bool startWebPlayer() {
    std::wstring exe, profile;
    int port;
    std::string key;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        key = g_key;
        if (playerRunning()) { if (g_webPid) {} else g_webPid = 1; hideWindowsOf(0); return true; }
        g_webDevice.clear();
        exe = edgePath();
        profile = widen(g_edgeProfile);
        port = g_port;
    }
    if (exe.empty()) { logf("spotify: no Edge / Chrome found for the web player"); return false; }
    std::wstring cmd = L"\"" + exe + L"\" --user-data-dir=\"" + profile + L"\" --app=http://127.0.0.1:" + std::to_wstring(port) +
                       L"/spotify-player.html?k=" + widen(key) + L" --autoplay-policy=no-user-gesture-required --no-first-run --no-default-browser-check"
                       L" --disable-background-timer-throttling --disable-renderer-backgrounding --disable-backgrounding-occluded-windows"
                       L" --disable-extensions --disable-sync --disable-features=msImplicitSignin,msEdgeSyncConsent"   // (an own, bare profile: no synced extensions / tabs)
                       L" --window-position=-32000,-32000 --window-size=420,240";
    STARTUPINFOW si{sizeof si};
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_SHOWNOACTIVATE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi)) {
        logf("spotify: cannot start the web player (%lu)", GetLastError());
        return false;
    }
    {
        std::lock_guard<std::mutex> lk(g_mx);
        if (HANDLE job = theJob()) AssignProcessToJobObject(job, pi.hProcess);
        g_webPid = pi.dwProcessId;
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    hideWindowsOf(pi.dwProcessId);
    logf("spotify: web player started (Edge %lu)", pi.dwProcessId);
    return true;
}
// The web player's device id: started and waited for (~20 s at most). "" = not available.
static std::string webDevice(std::string& err) {
    if (!startWebPlayer()) { err = "no Microsoft Edge / Chrome for the background player"; return ""; }
    for (int i = 0; i < 80 && !life::quitting(); ++i) {
        {
            std::lock_guard<std::mutex> lk(g_mx);
            if (!g_webDevice.empty()) return g_webDevice;
            if (!g_webError.empty()) { err = g_webError; return ""; }
        }
        if (i == 4) {   // (a player from before a core reload: it told the old core its device - ask Spotify)
            std::string ans;
            std::smatch m;
            static const std::regex mine("\"id\"\\s*:\\s*\"([^\"]+)\"[^}]*?\"name\"\\s*:\\s*\"MX Bikes\"");
            if (api("GET", "/me/player/devices", "", ans) == 200 && std::regex_search(ans, m, mine)) {
                std::lock_guard<std::mutex> lk(g_mx);
                g_webDevice = m[1].str();
                return g_webDevice;
            }
        }
        Sleep(250);
    }
    err = "the background player did not come up";
    return "";
}
void stopWebPlayer() {
    std::lock_guard<std::mutex> lk(g_mx);
    if (HANDLE job = theJob()) TerminateJobObject(job, 0);
    g_webPid = 0;
    g_webDevice.clear();
}

bool webPlayerRunning() { std::lock_guard<std::mutex> lk(g_mx); return playerRunning(); }

// Continue after a pause. A plain "play" without a device failed once the web player had been paused for a moment
// (Spotify drops it as the active device: 404 "no active device"), so pause worked but play did not.
static std::string pickDevice(const std::string& preferName);
// Like play: without a device_id the call fails ("no active device") while the web player is paused / not active.
bool setVolume(int percent) {
    std::string dev; { std::lock_guard<std::mutex> lk(g_mx); dev = g_webDevice; }
    std::string ans;
    int st = api("PUT", "/me/player/volume?volume_percent=" + std::to_string(percent) + (dev.empty() ? "" : "&device_id=" + dev), "", ans);
    if (st < 200 || st >= 300) logf("spotify: volume answered %d", st);
    return st >= 200 && st < 300;
}
bool resume() {
    std::string dev; { std::lock_guard<std::mutex> lk(g_mx); dev = g_webDevice; }
    std::string ans;
    int st = api("PUT", dev.empty() ? "/me/player/play" : "/me/player/play?device_id=" + dev, "", ans);
    if (st >= 200 && st < 300) return true;
    logf("spotify: resume answered %d - transferring playback", st);
    if (dev.empty()) dev = pickDevice("");
    if (dev.empty()) return false;
    ans.clear();
    st = api("PUT", "/me/player", "{\"device_ids\":[\"" + dev + "\"],\"play\":true}", ans);
    if (st < 200 || st >= 300) logf("spotify: resume by transfer answered %d", st);
    return st >= 200 && st < 300;
}

std::string statusJson() {
    std::lock_guard<std::mutex> lk(g_mx);
    auto esc = [](const std::string& s) { std::string o; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; if ((unsigned char)c >= 32) o += c; } return o; };
    return std::string("{\"clientId\":\"") + esc(g_clientId) + "\",\"signedIn\":" + (g_refresh.empty() ? "false" : "true") +
           ",\"redirect\":\"" + esc(g_redirect) + "\",\"error\":\"" + esc(g_error) + "\",\"webDevice\":" +
           (g_webDevice.empty() ? "false" : "true") + ",\"webError\":\"" + esc(g_webError) + "\"}";
}

// The device to play on: the active one, else the remembered one, else a computer (this PC's
// Spotify app). With none at all, the Spotify app is started and waited for (~15 s).
static std::string pickDevice(const std::string& preferName) {
    for (int attempt = 0; attempt < 2; ++attempt) {
        for (int i = 0; i < 30; ++i) {
            std::string ans;
            if (api("GET", "/me/player/devices", "", ans) != 200) return "";
            static const std::regex dev("\\{[^{}]*\"id\"\\s*:\\s*\"([^\"]+)\"[^{}]*\\}");
            std::string active, named, computer, any;
            for (std::sregex_iterator it(ans.begin(), ans.end(), dev), end; it != end; ++it) {
                const std::string obj = (*it)[0], id = (*it)[1];
                if (obj.find("\"is_active\" : true") != std::string::npos || obj.find("\"is_active\":true") != std::string::npos) active = id;
                if (!preferName.empty() && jsonStr(obj, "name") == preferName) named = id;
                if (jsonStr(obj, "type") == "Computer" && computer.empty()) computer = id;
                if (any.empty()) any = id;
            }
            if (!active.empty()) return active;
            if (!named.empty()) return named;
            if (!computer.empty()) return computer;
            if (!any.empty()) return any;
            if (attempt == 0 && i == 0) {
                logf("spotify: no device - starting the Spotify app");
                ShellExecuteW(nullptr, L"open", L"spotify:", nullptr, nullptr, SW_SHOWMINNOACTIVE);
            }
            Sleep(500);
        }
    }
    return "";
}

// Plays a playlist / album (spotify:playlist:... or an open.spotify.com link) on a device.
// startTrack: a track uri of it to begin with (the user's start song), else random (shuffle) / the first.
bool play(const std::string& uriOrLink, bool shuffle, const std::string& deviceName, bool background, std::string& err,
          const std::string& startTrack) {
    std::string uri = uriOrLink;
    std::smatch m;
    static const std::regex link("open\\.spotify\\.com/(?:intl-[a-z]+/)?(playlist|album|artist)/([A-Za-z0-9]+)");
    if (std::regex_search(uriOrLink, m, link)) uri = "spotify:" + m[1].str() + ":" + m[2].str();
    std::string dev;
    if (background) {   // the hidden "MX Bikes" player; falls back to a Spotify app
        std::string werr;
        dev = webDevice(werr);
        if (dev.empty()) logf("spotify: background player: %s - using a Spotify app", werr.c_str());
        if (dev.empty() && werr.rfind("premium", 0) == 0) { err = "Spotify Premium is needed (" + werr + ")"; return false; }
    }
    if (dev.empty()) dev = pickDevice(deviceName);
    if (dev.empty()) { err = "no Spotify device (is the Spotify app running and signed in?)"; return false; }
    std::string ans;
    api("PUT", "/me/player/shuffle?state=false&device_id=" + dev, "", ans);   // (off while starting: the start offset counts exactly; shuffle goes on afterwards)
    // Spotify starts a context at its first track even with shuffle on, and its shuffled order is the
    // same every time: with shuffle, start at a random track. The track count: playlists from the
    // user's list (a development app may not read a foreign playlist's tracks), albums directly;
    // unknown (a pasted playlist not in the list): a random one of the first 10.
    std::string body = uri.empty() ? "" : "{\"context_uri\":\"" + uri + "\",\"position_ms\":0}";
    int pos = -1;
    const bool fixedStart = !uri.empty() && startTrack.rfind("spotify:track:", 0) == 0;
    if (fixedStart) {
        body = "{\"context_uri\":\"" + uri + "\",\"offset\":{\"uri\":\"" + startTrack + "\"},\"position_ms\":0}";
        pos = 1;   // (if the track is gone from the list: start without it)
        logf("spotify: start at the chosen track %s", startTrack.c_str());
    } else if (shuffle && !uri.empty()) {
        std::smatch k;
        static const std::regex ctx("^spotify:(playlist|album):([A-Za-z0-9]+)$");
        int total = 0;
        if (std::regex_match(uri, k, ctx)) {
            const std::string id = k[2].str();
            if (k[1] == "album") {
                ans.clear();
                std::smatch n;
                static const std::regex tt("\"total_tracks\"\\s*:\\s*(\\d+)");
                if (api("GET", "/albums/" + id, "", ans) == 200 && std::regex_search(ans, n, tt)) total = atoi(n[1].str().c_str());
            } else {
                const std::regex tot("playlists/" + id + "/(?:items|tracks)\"\\s*,\\s*\"total\"\\s*:\\s*(\\d+)");
                for (int off = 0; off < 200 && !total; off += 50) {
                    ans.clear();
                    if (api("GET", "/me/playlists?limit=50&offset=" + std::to_string(off), "", ans) != 200) break;
                    std::smatch n;
                    if (std::regex_search(ans, n, tot)) total = atoi(n[1].str().c_str());
                    if (ans.find("\"next\" : null") != std::string::npos || ans.find("\"next\":null") != std::string::npos) break;
                }
            }
        }
        unsigned r = 0;
        BCryptGenRandom(nullptr, (PUCHAR)&r, sizeof r, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
        pos = (int)(r % (unsigned)(total > 1 ? total : 10));
        body = "{\"context_uri\":\"" + uri + "\",\"offset\":{\"position\":" + std::to_string(pos) + "},\"position_ms\":0}";
        logf("spotify: shuffle start at track %d of %d", pos + 1, total);
    }
    ans.clear();
    int st = api("PUT", "/me/player/play?device_id=" + dev, body, ans);
    if (pos > 0 && !(st == 204 || st == 202 || st == 200)) {   // (the guess was past the end)
        ans.clear();
        st = api("PUT", "/me/player/play?device_id=" + dev, "{\"context_uri\":\"" + uri + "\",\"position_ms\":0}", ans);
    }
    if (st == 204 || st == 202 || st == 200) {
        if (shuffle) { std::string a2; api("PUT", "/me/player/shuffle?state=true&device_id=" + dev, "", a2); }   // (a new context may reset it)
        return true;
    }
    err = jsonStr(ans, "message");
    if (st == 403) err = "Spotify Premium is needed to start playback (" + err + ")";
    if (err.empty()) err = "playback failed (" + std::to_string(st) + ")";
    return false;
}
}  // namespace spotify
