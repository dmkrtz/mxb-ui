// Music module (from the old UI, handoff 02 "Musik"): own files, YouTube and Spotify in the menus.
//  - Own files and YouTube play in the page (web/music.js + web/player/ in an iframe of its own origin - YouTube's scripts
//    never get the page's channel to the plugin). A video YouTube does not allow embedded (official music videos: errors
//    5/101/150/153) goes on in a hidden Microsoft Edge on youtube.com (ytedge.cpp, as in the old UI) - with its playlist;
//    InPrivate there (no sign-in, no cookies kept - ytedge.cpp), everything plays over Edge.
//  - Spotify 1:1 as in the old UI (spotify.cpp): the user's own Spotify app (Client ID), sign-in with PKCE in the
//    browser, the hidden "MX Bikes" player (Edge with Widevine) or the Spotify app, "take over?" when Spotify plays
//    elsewhere, and on exit what played before is put back, paused, on its device.
// This side keeps the settings (config.ini [music] / [spotify], the old UI's keys), the library of the music folder
// (<Documents>\PiBoSo\MX Bikes\music: files = "All tracks", every direct subfolder = a playlist) and the state for the
// settings page. Messages to the page: {"type":"music",...}; from the page: "music\t{json}" (htmlui.cpp).
#include "../detached.h"
#include <windows.h>
#include <shellapi.h>
#include <algorithm>
#include <atomic>
#include <ctime>
#include <mutex>
#include <regex>
#include <string>
#include <vector>
#include "life.h"
#include "modglue.h"
#include "music.h"
#include "musicsrv.h"
#include "spotify.h"
#include "spotify_resume.h"
#include "ytedge.h"

namespace music {
namespace {
const int kPort = 8765;              // the old UI's port: the redirect URI in the user's Spotify app
std::string g_ini, g_dir, g_data;    // config.ini of the modules, the music folder, the modules folder (UTF-8)
std::atomic<bool> g_on{false};       // module "music" on
std::recursive_mutex g_mx;
struct Track { std::string title, url; };
struct List { std::string name; std::vector<Track> tracks; };
std::vector<List> g_lib;
// player state (page, Spotify or Edge)
std::string g_title, g_artist, g_src, g_error, g_trackId;
bool g_playing = false;
std::atomic<bool> g_audible{false};  // the page plays (it must not be frozen)
bool g_started = false;              // autostart done (once per game start)
std::atomic<bool> g_exiting{false};
// YouTube over Edge
std::atomic<bool> g_edge{false};     // YouTube plays in the hidden Edge now
// Spotify
std::atomic<bool> g_spotifyOurs{false};      // Spotify plays because of us (else: never touch it)
std::atomic<bool> g_spotifyPagePlaying{false};
std::atomic<int> g_fadeSeq{0};               // fade-out orders for the player page
std::string g_busy;                          // "Spotify plays on another device" (device - track), "" = none
struct SpList { std::string name, uri; };
std::vector<SpList> g_spLists;
std::atomic<bool> g_spListsLoading{false};

std::string get(const char* k, const char* def) {
    char b[8192] = "";
    GetPrivateProfileStringA("music", k, def, b, sizeof b, g_ini.c_str());
    return b;
}
int geti(const char* k, int def) { return GetPrivateProfileIntA("music", k, def, g_ini.c_str()); }
void set(const char* k, const std::string& v) { WritePrivateProfileStringA("music", k, v.c_str(), g_ini.c_str()); }

std::string esc(const std::string& s) {
    std::string o;
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
        else if (c < 0x20) { char u[8]; snprintf(u, sizeof u, "\\u%04x", c); o += u; }
        else o += (char)c;
    }
    return o;
}
std::string u8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0'); WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr); return s;
}
std::wstring wide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0'); MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n); return w;
}
std::string urlPart(const std::string& s) {   // percent-encode one path segment (UTF-8)
    static const char* hex = "0123456789ABCDEF";
    std::string o;
    for (unsigned char c : s) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
        else { o += '%'; o += hex[c >> 4]; o += hex[c & 15]; }
    }
    return o;
}
bool audioFile(const std::wstring& n) {
    const size_t d = n.find_last_of(L'.'); if (d == std::wstring::npos) return false;
    std::wstring e = n.substr(d); for (auto& c : e) c = towlower(c);
    return e == L".mp3" || e == L".wav" || e == L".ogg" || e == L".flac" || e == L".m4a";
}
std::vector<std::wstring> entries(const std::wstring& dir, bool folders) {
    std::vector<std::wstring> out;
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        const std::wstring n = f.cFileName;
        if (n == L"." || n == L"..") continue;
        if (f.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        const bool isDir = (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (folders ? isDir : (!isDir && audioFile(n))) out.push_back(n);
    } while (FindNextFileW(h, &f));
    FindClose(h);
    std::sort(out.begin(), out.end(), [](const std::wstring& a, const std::wstring& b) { return _wcsicmp(a.c_str(), b.c_str()) < 0; });
    return out;
}
void scan() {
    std::vector<List> lib;
    const std::wstring root = wide(g_dir);
    CreateDirectoryW(root.c_str(), nullptr);
    auto add = [&](const std::wstring& sub, const std::string& name) {
        List l; l.name = name;
        for (const auto& f : entries(sub.empty() ? root : root + L"\\" + sub, false)) {
            const std::wstring t = f.substr(0, f.find_last_of(L'.'));
            l.tracks.push_back({u8(t), (sub.empty() ? "" : urlPart(u8(sub)) + "/") + urlPart(u8(f))});
        }
        if (!l.tracks.empty()) lib.push_back(l);
    };
    add(L"", "");
    for (const auto& d : entries(root, true)) add(d, u8(d));
    std::lock_guard<std::recursive_mutex> lk(g_mx);
    g_lib.swap(lib);
}
std::string libJson() {
    std::lock_guard<std::recursive_mutex> lk(g_mx);
    std::string j = "{\"type\":\"music\",\"lib\":[";
    for (size_t i = 0; i < g_lib.size(); i++) {
        j += (i ? ",{\"name\":\"" : "{\"name\":\"") + esc(g_lib[i].name) + "\",\"tracks\":[";
        for (size_t k = 0; k < g_lib[i].tracks.size(); k++)
            j += (k ? ",{\"t\":\"" : "{\"t\":\"") + esc(g_lib[i].tracks[k].title) + "\",\"u\":\"" + esc(g_lib[i].tracks[k].url) + "\"}";
        j += "]}";
    }
    return j + "]}";
}
std::atomic<bool> g_dirty{false};
void dirty() { g_dirty = true; }   // (the settings page changed: modhost describes it again)
void cmd(const char* c, const std::string& extra = "") { server::broadcast("music", std::string("{\"type\":\"music\",\"cmd\":\"") + c + "\"" + extra + "}"); }
void nowPlaying(const std::string& title, const std::string& artist, const std::string& src, const std::string& cover = "") {   // ("Now playing" note of the page)
    server::broadcast("music", "{\"type\":\"music\",\"np\":{\"playing\":true,\"title\":\"" + esc(title) + "\",\"artist\":\"" + esc(artist) + "\",\"src\":\"" + src +
                               "\",\"cover\":\"" + esc(cover) + "\"}}");
}
void position(int t, int d, bool playing) {   // Spotify / Edge: the song's time for the note's timeline
    server::broadcast("music", "{\"type\":\"music\",\"pos\":{\"t\":" + std::to_string(t) + ",\"d\":" + std::to_string(d) + ",\"playing\":" + (playing ? "true" : "false") + "}}");
}
// what the page needs to play: source, playlist / link, modes, volume, a start song
std::string playJson(const char* c, bool fade, const std::string& startId = "") {
    return std::string("{\"type\":\"music\",\"cmd\":\"") + c + "\",\"src\":\"" + esc(get("source", "local")) + "\",\"local\":\"" + esc(get("local", "")) +
           "\",\"youtube\":\"" + esc(get("youtube", "")) + "\",\"shuffle\":" + (geti("shuffle", 1) ? "true" : "false") + ",\"repeat\":\"" + esc(get("repeat", "all")) +
           "\",\"volume\":" + std::to_string(geti("volume", 10)) + ",\"fade\":" + (fade ? "true" : "false") + ",\"popup\":" + (geti("popup", 1) ? "true" : "false") +
           ",\"startId\":\"" + esc(startId) + "\"}";
}
// YouTube history: [music] ythistory = [{"u":link,"n":name}], newest first, max 8 (the old UI's format)
struct Hist { std::string u, n; };
std::vector<Hist> history() {
    std::vector<Hist> h; const std::string s = get("ythistory", "[]");
    size_t p = 0;
    auto str = [&](size_t at, std::string& out) -> size_t {
        out.clear(); size_t i = at + 1;
        for (; i < s.size() && s[i] != '"'; i++) { if (s[i] == '\\' && i + 1 < s.size()) ++i; out += s[i]; }
        return i + 1;
    };
    while ((p = s.find("\"u\":", p)) != std::string::npos) {
        Hist e; p = s.find('"', p + 4); if (p == std::string::npos) break; p = str(p, e.u);
        const size_t q = s.find("\"n\":", p), nx = s.find("\"u\":", p);
        if (q != std::string::npos && (nx == std::string::npos || q < nx)) { size_t a = s.find('"', q + 4); if (a != std::string::npos) p = str(a, e.n); }
        h.push_back(e);
    }
    return h;
}
void saveHistory(const std::vector<Hist>& h) {
    std::string j = "[";
    for (size_t i = 0; i < h.size() && i < 8; i++) j += (i ? ",{\"u\":\"" : "{\"u\":\"") + esc(h[i].u) + "\",\"n\":\"" + esc(h[i].n) + "\"}";
    set("ythistory", j + "]");
}
std::string ytParam(const std::string& u, const char* k) { size_t p = u.find(k); if (p == std::string::npos) return ""; p += strlen(k); size_t e = u.find_first_of("&#", p); return u.substr(p, e == std::string::npos ? std::string::npos : e - p); }
std::string ytKey(const std::string& u) {   // list:<id> or v:<id> (one entry per playlist / video)
    std::string l = ytParam(u, "list="); if (!l.empty()) return "list:" + l;
    std::string v = ytParam(u, "v="); if (!v.empty()) return "v:" + v;
    size_t b = u.find("youtu.be/"); if (b != std::string::npos) return "v:" + u.substr(b + 9, 11);
    return u;
}
void remember(const std::string& link, const std::string& name) {
    auto h = history();
    const std::string k = ytKey(link);
    std::string n = name;
    for (size_t i = 0; i < h.size(); i++) if (ytKey(h[i].u) == k) { if (n.empty()) n = h[i].n; h.erase(h.begin() + i); break; }
    h.insert(h.begin(), {link, n});
    saveHistory(h);
    if (n.empty()) life::spawn([link] {   // (its name: YouTube's oEmbed / the playlist page)
        const std::string t = ytedge::title(link);
        if (t.empty()) return;
        auto hh = history();
        for (auto& e : hh) if (ytKey(e.u) == ytKey(link) && e.n.empty()) { e.n = t; saveHistory(hh); dirty(); break; }
    });
}
bool youtubeLink(const std::string& s) { return s.find("youtube.com/") != std::string::npos || s.find("youtu.be/") != std::string::npos; }
std::string watchUrl(const std::string& v, const std::string& list) {   // youtube.com address for Edge
    std::string u = "https://www.youtube.com/watch?";
    if (!v.empty()) u += "v=" + v;
    if (!list.empty()) u += (v.empty() ? "list=" : "&list=") + list;
    return u;
}

// ---- the cover of an own file: its own picture (ID3v2 APIC: mp3) as a data: address, else the folder's
// cover.jpg / folder.jpg / front.jpg / album.jpg (.png) - "" = none
std::string pctDecode(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size()) { o += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; }
        else o += s[i];
    }
    return o;
}
std::string base64(const unsigned char* d, size_t n) {
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o; o.reserve((n + 2) / 3 * 4);
    for (size_t i = 0; i < n; i += 3) {
        const unsigned v = d[i] << 16 | (i + 1 < n ? d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        o += t[(v >> 18) & 63]; o += t[(v >> 12) & 63]; o += i + 1 < n ? t[(v >> 6) & 63] : '='; o += i + 2 < n ? t[v & 63] : '=';
    }
    return o;
}
std::string embeddedCover(const std::wstring& file) {
    HANDLE f = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return "";
    std::string b(10, '\0'); DWORD got = 0;
    std::string out;
    if (ReadFile(f, &b[0], 10, &got, nullptr) && got == 10 && b.compare(0, 3, "ID3") == 0 && (unsigned char)b[3] >= 3) {
        const int ver = (unsigned char)b[3];
        const DWORD size = ((b[6] & 127) << 21) | ((b[7] & 127) << 14) | ((b[8] & 127) << 7) | (b[9] & 127);
        if (size > 0 && size < 16 * 1024 * 1024) {
            std::string tag(size, '\0');
            if (ReadFile(f, &tag[0], size, &got, nullptr)) {
                tag.resize(got);
                for (size_t p = 0; p + 10 <= tag.size();) {
                    const std::string id = tag.substr(p, 4);
                    if (id[0] == 0) break;
                    const unsigned char* h = (const unsigned char*)tag.data() + p + 4;
                    const size_t len = ver >= 4 ? ((h[0] & 127) << 21) | ((h[1] & 127) << 14) | ((h[2] & 127) << 7) | (h[3] & 127)
                                                : ((size_t)h[0] << 24) | (h[1] << 16) | (h[2] << 8) | h[3];
                    if (len == 0 || p + 10 + len > tag.size()) break;
                    if (id == "APIC") {   // enc, mime\0, type, description\0 (by encoding), the picture
                        const std::string fr = tag.substr(p + 10, len);
                        const int enc = (unsigned char)fr[0];
                        size_t q = fr.find('\0', 1); if (q == std::string::npos) break;
                        const std::string mime = fr.substr(1, q - 1);
                        q += 2;   // (the picture type)
                        if (enc == 1 || enc == 2) { while (q + 1 < fr.size() && (fr[q] || fr[q + 1])) q += 2; q += 2; }
                        else { while (q < fr.size() && fr[q]) ++q; ++q; }
                        if (q < fr.size() && fr.size() - q < 3 * 1024 * 1024)
                            out = "data:" + (mime.find('/') != std::string::npos ? mime : "image/" + (mime.empty() ? std::string("jpeg") : mime)) + ";base64," +
                                  base64((const unsigned char*)fr.data() + q, fr.size() - q);
                        break;
                    }
                    p += 10 + len;
                }
            }
        }
    }
    CloseHandle(f);
    return out;
}
void coverReply(const std::string& id) {   // id: the track's address below the music folder (percent-encoded)
    if (id.empty() || id.find("..") != std::string::npos || id.find(':') != std::string::npos) return;
    life::spawn([id] {
        const std::string rel = pctDecode(id);
        std::wstring file = wide(g_dir) + L"\\" + wide(rel);
        for (auto& c : file) if (c == L'/') c = L'\\';
        std::string url = embeddedCover(file);
        if (url.empty()) {
            const size_t s = id.find_last_of('/');
            const std::string folderUrl = s == std::string::npos ? "" : id.substr(0, s + 1);
            const std::wstring dir = file.substr(0, file.find_last_of(L'\\'));
            for (const char* n : {"cover.jpg", "folder.jpg", "front.jpg", "album.jpg", "cover.png", "folder.png"})
                if (GetFileAttributesW((dir + L"\\" + wide(n)).c_str()) != INVALID_FILE_ATTRIBUTES) { url = "https://mxbmusic.example/" + folderUrl + n; break; }
        }
        server::broadcast("music", "{\"type\":\"music\",\"cover\":\"" + esc(url) + "\",\"for\":\"" + esc(id) + "\"}");
    });
}

// ---- YouTube over Edge
void edgeLeave() { if (g_edge.exchange(false)) life::spawn([] { ytedge::cmd("pause", 0); }); }
void edgePlay(const std::string& url) {
    g_edge = true;
    cmd("stop");   // (the page's own player: quiet)
    const int vol = geti("volume", 10); const bool loop = ytParam(url, "list=").empty() && get("repeat", "all") != "off", shuf = geti("shuffle", 1) != 0;
    life::spawn([url, vol, loop, shuf] {
        if (!ytedge::play(url, vol, loop, shuf)) { std::lock_guard<std::recursive_mutex> lk(g_mx); g_error = "YouTube over Microsoft Edge did not start (is Edge installed?)"; g_edge = false; dirty(); }
    });
}
// (no YouTube sign-in any more - YouTube in Edge is always private: the old setting "ytedge" is ignored)
bool ytSignedIn() { return false; }
// "Now playing": 0 small note bottom left (default), 1 box top right, 2 box bottom right
int npMode() { const int m = geti("npmode", 0); return m < 0 || m > 2 ? 0 : m; }
void ytCmd(const char* c, int v = 0) { const std::string s = c; life::spawn([s, v] { ytedge::cmd(s, v); }); }

// ---- Spotify (the old plugin.cpp's glue, 1:1)
std::string spotifyElsewhere() {   // what Spotify plays on another device right now: "device - track", "" = nothing elsewhere
    std::string st;
    if (spotify::api("GET", "/me/player", "", st) != 200) return "";
    if (spotify_resume::field(st, "is_playing") != "true") return "";
    const std::string device = spotify_resume::text(spotify_resume::field(st, "device"), "name");
    if (device == "MX Bikes") return "";   // (that is us)
    const std::string track = spotify_resume::text(spotify_resume::field(st, "item"), "name");
    return device + (track.empty() ? "" : " - " + track);
}
// gameStart: only if Spotify is not playing on another device already (then the page asks: take over?)
void spotifyStart(const std::string& uri, const std::string& startTrack, bool gameStart, bool takeover) {
    if (uri.empty()) return;
    edgeLeave(); cmd("stop");
    life::spawn([uri, startTrack, gameStart, takeover] {
        if (life::quitting()) return;
        if (gameStart) {
            const std::string other = spotifyElsewhere();
            if (!other.empty()) {
                g_spotifyOurs = false;
                logf("spotify: plays on another device already - not taken over");
                { std::lock_guard<std::recursive_mutex> lk(g_mx); g_busy = other; }
                server::broadcast("music", "{\"type\":\"music\",\"ask\":\"" + esc(other) + "\"}");
                dirty(); return;
            }
        }
        std::string err;
        if ((gameStart || takeover) && !spotify::rememberPlayback()) return;
        if (life::quitting()) return;
        bool ok = spotify::play(uri, geti("shuffle", 1) != 0, get("device", ""), geti("background", 1) != 0, err, startTrack);
        // Spotify sometimes accepts the start but stays paused at 0:00: check, and start it again (up to 3 times)
        for (int attempt = 0; ok && attempt < 3 && !life::quitting(); ++attempt) {
            Sleep(2500);
            std::string st;
            if (spotify::api("GET", "/me/player", "", st) != 200) break;
            if (spotify_resume::field(st, "is_playing") == "true") break;
            logf("spotify: started but not playing - starting again (%d)", attempt + 1);
            ok = spotify::play(uri, geti("shuffle", 1) != 0, get("device", ""), geti("background", 1) != 0, err, startTrack);
        }
        if (ok) { const std::string r = get("repeat", "all"); std::string a; spotify::api("PUT", "/me/player/repeat?state=" + std::string(r == "one" ? "track" : r == "off" ? "off" : "context"), "", a); }
        if (ok && geti("background", 1) == 0) {   // a Spotify app (the background player fades in by itself)
            const int target = geti("volume", 10);
            for (int i = 0; i <= 16 && !life::quitting(); ++i) { std::string a; spotify::api("PUT", "/me/player/volume?volume_percent=" + std::to_string(target * i * i / 256), "", a); Sleep(220); }
        }
        if (ok) g_spotifyOurs = true;
        logf("spotify: play: %s", ok ? "ok" : err.c_str());
        { std::lock_guard<std::recursive_mutex> lk(g_mx); g_error = ok ? "" : err; }
        dirty();
    });
}
void spotifyCmd(const std::string& method, const std::string& path) { life::spawn([method, path] { std::string a; spotify::api(method, path, "", a); }); }
void loadSpotifyLists() {
    if (g_spListsLoading.exchange(true)) return;
    life::spawn([] {
        std::vector<SpList> out;
        std::string ans;
        if (spotify::api("GET", "/me/playlists?limit=50", "", ans) == 200) {
            // every playlist object: ... "name" : "...", ... "uri" : "spotify:playlist:<id>" (its name is the last before its uri)
            static const std::regex uri("\"uri\"\\s*:\\s*\"(spotify:playlist:[A-Za-z0-9]+)\"");
            static const std::regex name("\"name\"\\s*:\\s*\"((?:[^\"\\\\]|\\\\.)*)\"");
            size_t from = 0;
            for (std::sregex_iterator it(ans.begin(), ans.end(), uri), end; it != end; ++it) {
                const size_t at = (size_t)it->position();
                const std::string part = ans.substr(from, at - from);
                std::string n;
                for (std::sregex_iterator nt(part.begin(), part.end(), name), ne; nt != ne; ++nt) n = (*nt)[1].str();
                std::string clean; for (size_t i = 0; i < n.size(); ++i) { if (n[i] == '\\' && i + 1 < n.size()) ++i; clean += n[i]; }
                out.push_back({clean.empty() ? (*it)[1].str() : clean, (*it)[1].str()});
                from = at + it->length();
            }
        }
        { std::lock_guard<std::recursive_mutex> lk(g_mx); g_spLists.swap(out); }
        g_spListsLoading = false;
        dirty();
    });
}
bool spotifySignedIn() { const std::string s = spotify::statusJson(); return s.find("\"signedIn\":true") != std::string::npos; }
bool spotifyHasClient() { const std::string s = spotify::statusJson(); return s.find("\"clientId\":\"\"") == std::string::npos; }
std::string spotifyField(const char* k) { return spotify_resume::text(spotify::statusJson(), k); }

// The hidden player page (the old ui/spotify-player.html; its answers come from musicsrv with the key)
const char* kPlayerPage = R"HTML(<!doctype html>
<!-- The "MX Bikes" Spotify device: Spotify's Web Playback SDK, run by MXB-UI in a hidden Microsoft Edge (it has the DRM
     Spotify needs). Its window is parked off-screen, not hidden: Chromium gives no sound for a hidden window. -->
<html><head><meta charset="utf-8"><title>MX Bikes - Spotify</title></head>
<body style="background:#111;color:#aaa;font:13px Segoe UI,sans-serif">
<p id="s">Spotify player for MX Bikes - this window is normally hidden.</p>
<script>
  const K = new URLSearchParams(location.search).get('k') || '';
  const api = (p, q = '') => fetch(`/api/spotify/${p}?k=${K}${q}`);
  const say = (k, v = '') => api('device', `&${k}=${encodeURIComponent(v)}`).catch(() => {});
  const show = t => { document.getElementById('s').textContent = t; };
  window.onSpotifyWebPlaybackSDKReady = async () => {
    // Never abrupt: silent until something plays, then a fade up to the user's volume; silent again while paused.
    const ctl = () => api('ctl').then(r => r.json()).catch(() => ({ volume: 10, fade: 0 }));
    const target = () => ctl().then(c => isFinite(c.volume) ? c.volume / 100 : 0.1);
    const player = new Spotify.Player({
      name: 'MX Bikes',
      getOAuthToken: cb => api('token').then(r => r.json()).then(j => cb(j.token || '')).catch(() => cb('')),
      volume: 0,
    });
    let playing = false, fade = 0, fading = false, exiting = false, fadeSeq = -1;
    async function fadeIn(ms) {
      const id = ++fade;
      fading = true;
      const to = await target(), t0 = performance.now();
      const step = () => {
        if (id !== fade) return;
        const k = Math.min(1, (performance.now() - t0) / ms);
        player.setVolume(to * k * k);
        if (k < 1) setTimeout(step, 120); else fading = false;
      };
      step();
    }
    // Spotify remembers this device's last volume (0 after the last exit fade) and may set it again after the start
    setInterval(async () => {
      if (!playing || fading || exiting) return;
      const v = await player.getVolume();
      if (playing && !fading && !exiting && v < 0.005) { say('log', 'volume was 0 while playing - fading in again'); fadeIn(2500); }
    }, 1500);
    player.addListener('player_state_changed', s => {
      const now = !!s && !s.paused;
      if (now && !playing) fadeIn(4000);
      if (!now && playing) { fade++; fading = false; player.setVolume(0); }
      if (now !== playing) say('playing', now ? 1 : 0);
      playing = now;
    });
    // the game closes: fade out (the plugin's order; it waits, then closes this window)
    setInterval(async () => {
      const c = await ctl();
      if (fadeSeq < 0) { fadeSeq = c.fade; return; }
      if (c.fade === fadeSeq) return;
      fadeSeq = c.fade;
      if (!playing) return;
      exiting = true;
      const id = ++fade, from = await player.getVolume(), t0 = performance.now(), ms = c.ms || 1400;
      const step = () => {
        if (id !== fade) return;
        const k = Math.min(1, (performance.now() - t0) / ms);
        player.setVolume(from * (1 - k) * (1 - k));
        if (k < 1) setTimeout(step, 80); else { player.pause(); exiting = false; }
      };
      step();
    }, 400);
    player.addListener('ready', ({ device_id }) => { show('ready'); say('id', device_id); });
    player.addListener('not_ready', () => { show('offline'); say('id', ''); });
    player.addListener('initialization_error', ({ message }) => { show(message); say('error', 'init: ' + message); });
    player.addListener('authentication_error', ({ message }) => {
      show(message); say('error', 'auth: ' + message);
      setTimeout(() => { player.disconnect(); player.connect(); }, 8000);
    });
    player.addListener('account_error', ({ message }) => { show(message); say('error', 'premium: ' + message); });
    player.addListener('playback_error', ({ message }) => { show(message); say('error', 'playback: ' + message); });
    player.connect().then(ok => say('log', 'connect ' + ok));
    navigator.requestMediaKeySystemAccess('com.widevine.alpha', [{ initDataTypes: ['cenc'], audioCapabilities: [{ contentType: 'audio/mp4;codecs="mp4a.40.2"' }] }])
      .then(() => say('log', 'widevine ok')).catch(e => say('log', 'widevine missing: ' + e.message));
  };
</script>
<script src="https://sdk.scdn.co/spotify-player.js"></script>
</body></html>)HTML";

bool serve(const musicsrv::Request& r, std::string& type, std::string& body) {
    if (r.path == "/api/spotify/callback") {
        type = "text/html; charset=utf-8";
        bool ok = false;
        body = spotify::callback(r.param("code"), r.param("state"), r.param("error"), &ok);
        // only after a sign-in MXB-UI started: any web page can call this address, and it must change nothing then
        if (ok) {
            spotify::stopWebPlayer();   // (a running player still has the old sign-in: it starts afresh when played)
            loadSpotifyLists(); dirty();
        }
        return true;
    }
    if (r.path == "/spotify-player.html") { type = "text/html; charset=utf-8"; body = kPlayerPage; return true; }
    if (r.path == "/api/spotify/token") { body = "{\"token\":\"" + esc(spotify::accessToken()) + "\"}"; return true; }
    if (r.path == "/api/spotify/ctl") { body = "{\"volume\":" + std::to_string(geti("volume", 10)) + ",\"fade\":" + std::to_string((int)g_fadeSeq) + ",\"ms\":1400}"; return true; }
    if (r.path == "/api/spotify/device") {
        body = "{\"ok\":true}";
        const std::string log = r.param("log"), playing = r.param("playing");
        if (!log.empty()) { logf("spotify page: %s", log.substr(0, 160).c_str()); return true; }
        if (!playing.empty()) { g_spotifyPagePlaying = playing == "1"; return true; }
        spotify::setWebDevice(r.param("id"), r.param("error"));
        dirty();
        return true;
    }
    return false;
}
// The old UI's config of the gaming PC (<game>\plugins\mxb_webui_data\config.ini): its Spotify app and sign-in taken over
// once (the token is encrypted for this Windows user - it works only for the same user; never logged)
void migrate() {
    char id[128] = "";
    GetPrivateProfileStringA("spotify", "client_id", "", id, sizeof id, g_ini.c_str());
    if (id[0]) return;
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring game = exe; game = game.substr(0, game.find_last_of(L"\\/"));
    const std::string old = u8(game) + "\\plugins\\mxb_webui_data\\config.ini";
    char oid[128] = "", tok[4096] = "";
    GetPrivateProfileStringA("spotify", "client_id", "", oid, sizeof oid, old.c_str());
    if (!oid[0]) return;
    GetPrivateProfileStringA("spotify", "token", "", tok, sizeof tok, old.c_str());
    WritePrivateProfileStringA("spotify", "client_id", oid, g_ini.c_str());
    if (tok[0]) WritePrivateProfileStringA("spotify", "token", tok, g_ini.c_str());
    logf("music: Spotify app and sign-in taken over from the old UI");
}
void spotifyPoll() {   // now playing (Spotify) every 3 s while it is the source
    life::spawn([] {
        std::string lastTitle;
        while (!life::quitting()) {
            for (int i = 0; i < 30 && !life::quitting(); ++i) Sleep(100);
            if (!g_on || get("source", "local") != "spotify" || !spotifySignedIn()) continue;
            std::string st;
            const int code = spotify::api("GET", "/me/player", "", st);
            std::string title, artist, cover; bool playing = false; int t = 0, d = 0;
            if (code == 200) {
                const std::string item = spotify_resume::field(st, "item");
                title = spotify_resume::text(item, "name");
                t = atoi(spotify_resume::field(st, "progress_ms").c_str()) / 1000; d = atoi(spotify_resume::field(item, "duration_ms").c_str()) / 1000;
                std::smatch im; static const std::regex img("\"images\"\\s*:\\s*\\[\\s*\\{[^}]*?\"url\"\\s*:\\s*\"([^\"]+)\"");
                const std::string album = spotify_resume::field(item, "album");
                if (std::regex_search(album, im, img)) cover = im[1].str();
                std::smatch m; static const std::regex a("\"artists\"\\s*:\\s*\\[\\s*\\{[^}]*?\"name\"\\s*:\\s*\"((?:[^\"\\\\]|\\\\.)*)\"");
                if (std::regex_search(item, m, a)) artist = m[1].str();
                playing = spotify_resume::field(st, "is_playing") == "true";
            }
            bool changed;
            {
                std::lock_guard<std::recursive_mutex> lk(g_mx);
                changed = title != g_title || playing != g_playing;
                g_title = title; g_artist = artist; g_playing = playing; g_src = "spotify";
                g_trackId = spotify_resume::text(spotify_resume::field(st, "item"), "uri");
            }
            if (changed) dirty();
            if (playing && !title.empty() && title != lastTitle) { lastTitle = title; if (geti("popup", 1)) nowPlaying(title, artist, "spotify", cover); }
            if (code == 200) position(t, d, playing);
        }
    });
}
// the note's timeline: jump to sec in the song (where it plays)
void seek(int sec) {
    if (sec < 0) sec = 0;
    if (get("source", "local") == "spotify") spotifyCmd("PUT", "/me/player/seek?position_ms=" + std::to_string(sec * 1000));
    else if (g_edge) ytCmd("seek", sec);
    else cmd("seek", ",\"v\":" + std::to_string(sec));
}
void edgePoll() {   // YouTube in Edge: its state every second
    life::spawn([] {
        std::string lastTitle;
        while (!life::quitting()) {
            for (int i = 0; i < 10 && !life::quitting(); ++i) Sleep(100);
            if (!g_edge) continue;
            const std::string s = ytedge::stateJson();
            if (s.find("\"busy\"") != std::string::npos) continue;
            const std::string in = spotify_resume::field(s, "s");
            const std::string title = spotify_resume::text(in, "title"), author = spotify_resume::text(in, "author"), id = spotify_resume::text(in, "id");
            const bool playing = spotify_resume::field(in, "playing") == "true", ad = spotify_resume::field(in, "ad") == "true";
            if (!ad) position(atoi(spotify_resume::field(in, "t").c_str()), atoi(spotify_resume::field(in, "d").c_str()), playing);
            bool changed;
            {
                std::lock_guard<std::recursive_mutex> lk(g_mx);
                changed = title != g_title || playing != g_playing;
                g_title = ad ? "(advertisement - muted)" : title; g_artist = ad ? "" : author; g_playing = playing; g_src = "youtube"; g_trackId = id;
            }
            if (changed) { dirty(); logf("music: %s youtube (Edge)%s%s", playing ? "playing" : "stopped", ad ? " - an ad (muted)" : "", title.empty() || ad ? "" : (" - " + title).c_str()); }
            if (playing && !ad && !title.empty() && title != lastTitle) { lastTitle = title; if (geti("popup", 1)) nowPlaying(title, author, "youtube", id.empty() ? "" : "https://i.ytimg.com/vi/" + id + "/mqdefault.jpg"); }
        }
    });
}
}  // namespace

void start(const std::string& cfgIni, const std::string& savePath, bool on) {
    g_ini = cfgIni; g_dir = savePath + "\\music"; g_on = on;
    g_data = cfgIni.substr(0, cfgIni.find_last_of("\\/"));
    g_exiting = false;
    scan();
    migrate();
    spotify::init(g_ini, kPort, musicsrv::key());
    ytedge::init(g_data);
    // the local helper (127.0.0.1, Spotify sign-in and background player) runs only for a player who set a Spotify client id - nobody else has a listening socket
    if (spotify::configured()) musicsrv::start(kPort, serve);
    spotifyPoll();
    edgePoll();
    if (on && spotifySignedIn()) loadSpotifyLists();
}
// the music module's game start (first core start, not a reload): Spotify's background player needs a few seconds -
// started now when the game start will play Spotify (after the snapshot of what played before)
void gameStart() {
    const std::string src = get("startsrc", "").empty() ? get("source", "local") : get("startsrc", "");
    if (!g_on || !geti("autostart", 0) || src != "spotify" || !geti("background", 1)) return;
    life::spawn([] {
        if (!spotify::accessToken().empty() && spotifyElsewhere().empty() && spotify::rememberPlayback() && !life::quitting()) {
            logf("spotify: background player started after the playback of before was saved");
            spotify::startWebPlayer();
        }
    });
}
std::string folder() { return g_dir; }
// the page: the module on (the "Music" button of the main menu) and the volume (the box's slider)
void pageState() { server::broadcast("music", std::string("{\"type\":\"music\",\"on\":") + (g_on ? "true" : "false") + ",\"vol\":" + std::to_string(geti("volume", 10)) + "}"); }
void setOn(bool on) {
    g_on = on;
    if (!on) { cmd("stop"); g_audible = false; edgeLeave(); if (g_spotifyOurs) spotifyCmd("PUT", "/me/player/pause"); }
    else { scan(); server::broadcast("music", libJson()); if (spotifySignedIn()) loadSpotifyLists(); }
    pageState();
}
void pageReady() { pageState(); if (g_on) { server::broadcast("music", libJson()); cmd("npmode", ",\"v\":" + std::to_string(npMode())); } }
// first main menu after the game start: autostart (once)
void screen(const char* top) {
    if (!g_on || g_started || !top || _stricmp(top, "main_menu")) return;
    g_started = true;
    if (!geti("autostart", 0)) return;
    // the chosen start playlist (else the last one played); its source becomes the current one
    const std::string src = get("startsrc", ""), list = get("startlist", "");
    if (!src.empty() && !list.empty()) { set("source", src); set(src == "spotify" ? "spotify" : src == "youtube" ? "youtube" : "local", list); }
    const std::string cur = get("source", "local"), startTrack = src == cur ? get("starttrack", "") : "";
    logf("music: autostart (%s)", cur.c_str());
    if (cur == "spotify") spotifyStart(get("spotify", ""), startTrack, true, false);
    else if (cur == "youtube" && ytSignedIn()) edgePlay(get("youtube", ""));
    else server::broadcast("music", playJson("start", true, startTrack));
}
void track(bool on) {
    if (!g_on || !geti("pauseontrack", 1)) return;
    logf("music: %s (pause outside the menus: %s)", on ? "left the menus" : "back in the menus", g_edge ? "Edge" : get("source", "local").c_str());
    cmd("track", std::string(",\"on\":") + (on ? "true" : "false"));
    if (g_edge) ytCmd(on ? "pause" : "resumefade");
    if (get("source", "local") == "spotify" && g_spotifyOurs) { if (on) spotifyCmd("PUT", "/me/player/pause"); else life::spawn([] { spotify::resume(); }); }   // (never someone's music on another device)
}
// The game exits (window closed / Exit > Yes): everything fades out; what Spotify played before the game is put back
// (only if the game had Spotify), the hidden Edge windows end. Blocks a moment (the old UI did it in its Shutdown).
void gameExit() {
    if (g_exiting.exchange(true)) return;
    const bool ours = g_spotifyOurs || (spotifySignedIn() && spotify::activeIsOurs());
    const bool sp = g_spotifyPagePlaying || (get("source", "local") == "spotify" && spotify::webPlayerRunning());
    const bool app = ours && !geti("background", 1) && get("source", "local") == "spotify";
    const bool yt = ytedge::active(), page = g_audible;
    if (sp || app || yt || page) {
        const DWORD t0 = GetTickCount();
        ++g_fadeSeq;
        if (page) cmd("fade", ",\"ms\":1400");
        if (yt) ytedge::cmd("fadeout", 1400);
        if (app) {
            const int from = geti("volume", 10);
            for (int i = 7; i >= 0; --i) { std::string a; spotify::api("PUT", "/me/player/volume?volume_percent=" + std::to_string(from * i * i / 49), "", a); Sleep(120); }
            std::string a; spotify::api("PUT", "/me/player/pause", "", a);
            std::string b; spotify::api("PUT", "/me/player/volume?volume_percent=" + std::to_string(from), "", b);   // (next time at the user's volume)
        }
        while (GetTickCount() - t0 < 1600) Sleep(50);
        logf("music faded out (%lu ms)", GetTickCount() - t0);
    }
    if (ours) spotify::restorePlayback(); else spotify::forgetPlayback();
    spotify::stopWebPlayer();
    ytedge::stop();
}
void stop() { musicsrv::stop(); }
bool takeDirty() { return g_dirty.exchange(false); }
bool audible() { return g_on && g_audible; }

// the page's player: {"playing":bool,"title":"","artist":"","src":"","error":"","ytname":"","ytlink":"","edge":{v,list}}
// the volume (0..100): kept, to the page's player, YouTube in Edge, our Spotify player
void setVolume(int k) {
    k = k < 0 ? 0 : k > 100 ? 100 : k;
    set("volume", std::to_string(k)); cmd("volume", ",\"v\":" + std::to_string(k));
    if (g_edge) ytCmd("volume", k);
    if (get("source", "local") == "spotify" && g_spotifyOurs) spotifyCmd("PUT", "/me/player/volume?volume_percent=" + std::to_string(k));
}
void fromPage(const char* j) {
    if (!j) return;
    if (const char* c = strstr(j, "\"cmd\":\"")) {   // a button of the "Now playing" note
        c += 7;
        if (!strncmp(c, "cover\"", 6)) { const char* id = strstr(j, "\"id\":\""); if (id) coverReply(std::string(id + 6, strcspn(id + 6, "\""))); return; }
        if (!strncmp(c, "seek\"", 5)) { const char* v = strstr(j, "\"v\":"); seek(v ? atoi(v + 4) : 0); return; }
        if (!strncmp(c, "takeover\"", 9)) { event("press", "mu_takeover", 0, 0, false, ""); dirty(); return; }   // (the page's note: Spotify plays elsewhere)
        if (!strncmp(c, "leave\"", 6)) { event("press", "mu_leave", 0, 0, false, ""); dirty(); return; }
        if (!strncmp(c, "vol\"", 4)) { const char* v = strstr(j, "\"v\":"); setVolume(v ? atoi(v + 4) : geti("volume", 10)); dirty(); return; }   // (the box's slider)
        if (!strncmp(c, "toggle\"", 7)) event("press", "mu_toggle", 0, 0, false, "");
        else if (!strncmp(c, "next\"", 5)) event("press", "mu_next", 0, 0, false, "");
        else if (!strncmp(c, "prev\"", 5)) event("press", "mu_prev", 0, 0, false, "");
        dirty();
        return;
    }
    auto str = [&](const char* k) {
        std::string key = std::string("\"") + k + "\":\""; const char* p = strstr(j, key.c_str()); if (!p) return std::string();
        p += key.size(); std::string o; for (; *p && *p != '"'; ++p) { if (*p == '\\' && p[1]) ++p; o += *p; } return o;
    };
    if (strstr(j, "\"edge\":{")) {   // the embedded player may not play this video: on youtube.com in Edge, with its playlist
        const std::string v = str("v"), list = str("list");
        logf("music: YouTube does not allow this video embedded - it plays on in Edge");
        edgePlay(watchUrl(v, list));
        return;
    }
    const std::string src = str("src");
    if (g_edge && src == "youtube") return;   // (Edge has it: its state counts)
    if (src == "local" || src == "youtube") {
        std::lock_guard<std::recursive_mutex> lk(g_mx);
        const bool playing = strstr(j, "\"playing\":true") != nullptr;
        const std::string t = str("title"), e = str("error");
        if (t != g_title || playing != g_playing || e != g_error)
            logf("music: %s %s%s%s", playing ? "playing" : "stopped", src.c_str(), t.empty() ? "" : (" - " + t).c_str(), e.empty() ? "" : (" (error: " + e + ")").c_str());
        g_playing = playing; g_audible = playing;
        g_title = t; g_artist = str("artist"); g_src = src; g_error = e; g_trackId = str("id");
    }
    const std::string yn = str("ytname"), yl = str("ytlink");
    if (!yn.empty() && !yl.empty()) {   // a YouTube title found: into the history (for the "Recent" list)
        auto h = history();
        for (auto& e : h) if (ytKey(e.u) == ytKey(yl) && e.n.empty()) { e.n = yn; saveHistory(h); break; }
    }
}

// ---------------------------------------------------------------- settings page "Music"
namespace {
std::string tf(bool b) { return b ? "true" : "false"; }
std::string item(const char* type, const char* id, const char* label, const std::string& more, bool en, const char* tip) {
    return std::string("{\"type\":\"") + type + "\",\"id\":\"" + id + "\",\"label\":\"" + label + "\"" + more + ",\"enabled\":" + tf(en) + ",\"tooltip\":\"" + esc(tip) + "\"}";
}
std::string opts(const std::vector<std::string>& o) { std::string s = ",\"options\":["; for (size_t i = 0; i < o.size(); i++) s += (i ? ",\"" : "\"") + esc(o[i]) + "\""; return s + "]"; }
std::string note(const std::string& t) { return "{\"type\":\"note\",\"text\":\"" + esc(t) + "\"}"; }
std::string heading(const char* t) { return std::string("{\"type\":\"heading\",\"label\":\"") + t + "\"}"; }
}
std::string page() {
    const bool on = g_on;
    std::string j = "{\"id\":\"music\",\"label\":\"Music\",\"items\":[";
    if (!on) return j + note("Music is switched off (page Features).") + "]}";
    std::string title, artist, err, busy; bool playing;
    { std::lock_guard<std::recursive_mutex> lk(g_mx); title = g_title; artist = g_artist; err = g_error; playing = g_playing; busy = g_busy; }
    const std::string src = get("source", "local");
    // (laid out in sections: what plays and its buttons first, then where the music comes from, how it plays, the game start, the look)
    j += heading("Now playing") + ",";
    j += note(title.empty() ? "Nothing is playing." : (playing ? "Now playing: " : "Paused: ") + title + (artist.empty() ? "" : " - " + artist)) + ",";
    if (!err.empty()) j += note("Error: " + err) + ",";
    if (!busy.empty()) {   // the old UI's "Spotify plays elsewhere - take over?"
        j += note("Spotify plays on another device: " + busy) + ",";
        j += item("button", "mu_takeover", "Take it over", "", true, "Plays your start playlist here; what played there comes back when you leave the game") + ",";
        j += item("button", "mu_leave", "Leave it", ",\"inline\":true", true, "") + ",";
    }
    j += item("button", "mu_prev", "Previous", "", true, "More than 3 s played: back to its start") + ",";
    j += item("button", "mu_toggle", playing ? "Pause" : "Play", ",\"inline\":true", true, "") + ",";
    j += item("button", "mu_next", "Next", ",\"inline\":true", true, "") + ",";
    j += item("stepper", "mu_vol", "Volume", ",\"text\":\"" + std::to_string(geti("volume", 10)) + " %\"", true, "1 per click, 10 with right click / Shift+click") + ",";
    j += heading("Source") + ",";
    j += item("choice", "mu_src", "Source", ",\"value\":" + std::to_string(src == "youtube" ? 1 : src == "spotify" ? 2 : 0) + opts({"My music (folder)", "YouTube", "Spotify"}), true, "") + ",";
    if (src == "youtube") {
        j += item("text", "mu_link", "YouTube link", ",\"value\":\"" + esc(get("youtube", "")) + "\",\"maxlen\":200", true, "A video or a playlist (youtube.com / youtu.be)") + ",";
        j += item("button", "mu_ytplay", "Play this link", "", true, "") + ",";
        auto h = history();
        if (!h.empty()) {
            std::vector<std::string> o{"-"};
            for (const auto& e : h) o.push_back(e.n.empty() ? e.u : e.n);
            j += item("choice", "mu_recent", "Recent", ",\"value\":0" + opts(o), true, "Play one of the last links again") + ",";
        }
        j += heading("Privacy") + ",";
        j += note("YouTube plays privately: no sign-in, ad and tracking addresses are blocked. Videos YouTube does not allow embedded play on youtube.com in a hidden private Microsoft Edge window that keeps nothing.") + ",";
    } else if (src == "spotify") {
        if (!spotifyHasClient()) {
            // (Spotify lets an app's developer unlock only a few accounts - every player uses an app of his own: free, two minutes)
            j += heading("Set up Spotify (once, about 2 minutes)") + ",";
            j += note("Spotify only lets you play from MXB-UI through a (free) Spotify app of your own. Starting playback needs Spotify Premium.") + ",";
            j += note("1. Open the Spotify developer dashboard (button below) and sign in with your Spotify account.") + ",";
            j += item("button", "mu_spdash", "Open developer.spotify.com", "", true, "Opens in your browser") + ",";
            j += note("2. Create app: any name and description (e.g. MXB-UI). Redirect URI - exactly: " + spotify::redirectUri() + " - then Add. Tick Web API, accept the terms, Save.") + ",";
            j += note("3. In the app's Settings copy the Client ID and paste it here:") + ",";
            j += item("text", "mu_spclient", "Client ID", ",\"value\":\"\",\"maxlen\":64", true, "From your app's settings on developer.spotify.com") + ",";
            j += note("4. Then Connect with Spotify and allow the access in your browser.") + ",";
        } else if (!spotifySignedIn()) {
            j += note("Connect with Spotify: the sign-in opens in your browser. Starting playback needs Spotify Premium.") + ",";
            j += item("button", "mu_splogin", "Connect with Spotify", "", true, "") + ",";
            const std::string e = spotifyField("error");
            if (!e.empty()) j += note("Spotify: " + e) + ",";
            j += item("button", "mu_spclear", "Use another Spotify app", "", true, "Forget the Client ID") + ",";
        } else {
            std::vector<std::string> names{"-"}; int sel = 0;
            const std::string cur = get("spotify", "");
            { std::lock_guard<std::recursive_mutex> lk(g_mx); for (size_t i = 0; i < g_spLists.size(); i++) { names.push_back(g_spLists[i].name); if (g_spLists[i].uri == cur) sel = (int)i + 1; } }
            j += item("choice", "mu_splist", "Playlist", ",\"value\":" + std::to_string(sel) + opts(names), true, "Your Spotify playlists") + ",";
            j += item("text", "mu_splink", "Spotify link", ",\"value\":\"\",\"maxlen\":200", true, "A playlist / album / artist (open.spotify.com or spotify:...)") + ",";
            j += item("button", "mu_spplay", "Play this link", "", true, "") + ",";
            j += item("toggle", "mu_bg", "Play in the background (without the Spotify app)", ",\"value\":" + tf(geti("background", 1) != 0), true, "A hidden player \"MX Bikes\" (Microsoft Edge); off: the Spotify app plays") + ",";
            const std::string we = spotifyField("webError");
            if (!we.empty()) j += note("Background player: " + we) + ",";
            j += item("button", "mu_splists", "Read my playlists again", "", true, "") + ",";
            j += item("button", "mu_splogout", "Sign out of Spotify", ",\"inline\":true", true, "") + ",";
        }
    } else {
        std::vector<std::string> names; int sel = 0;
        const std::string cur = get("local", "");
        { std::lock_guard<std::recursive_mutex> lk(g_mx);
          for (size_t i = 0; i < g_lib.size(); i++) { names.push_back(g_lib[i].name.empty() ? "All tracks" : g_lib[i].name); if (g_lib[i].name == cur) sel = (int)i; } }
        if (names.empty()) j += note("No music files yet: put .mp3 / .ogg / .wav / .flac files into the music folder - every subfolder is a playlist.") + ",";
        else j += item("choice", "mu_list", "Playlist", ",\"value\":" + std::to_string(sel) + opts(names), true, "The files in the folder; every subfolder is a playlist") + ",";
        j += item("button", "mu_open", "Open the music folder", "", true, "") + ",";
        j += item("button", "mu_rescan", "Read the folder again", ",\"inline\":true", true, "") + ",";
    }
    j += heading("Playback") + ",";
    j += item("toggle", "mu_shuffle", "Shuffle", ",\"value\":" + tf(geti("shuffle", 1) != 0), true, "") + ",";
    const std::string rep = get("repeat", "all");
    j += item("choice", "mu_repeat", "Repeat", ",\"value\":" + std::to_string(rep == "one" ? 1 : rep == "off" ? 2 : 0) + opts({"All", "One", "Off"}), true, "") + ",";
    j += item("toggle", "mu_pause", "Only in the menus", ",\"value\":" + tf(geti("pauseontrack", 1) != 0), true, "Pauses on a server and on the track; back in the menus it fades in again") + ",";
    j += heading("Game start") + ",";
    j += item("toggle", "mu_auto", "Play when the game starts", ",\"value\":" + tf(geti("autostart", 0) != 0), true, "The start playlist below, else the last one played") + ",";
    const std::string sname = get("startname", ""), stn = get("starttrackname", "");
    j += note(sname.empty() ? "Start playlist: the last one played." : "Start playlist: " + sname + (stn.empty() ? "" : " - starting with " + stn)) + ",";
    j += item("button", "mu_startlist", "Use the current playlist", "", true, "At the game start") + ",";
    if (!title.empty()) j += item("button", "mu_starttrack", "Start with the current song", ",\"inline\":true", true, "") + ",";
    if (!sname.empty()) j += item("button", "mu_startclear", "No start playlist (the last one)", "", true, "") + ",";
    j += heading("Display") + ",";
    j += note("The Music button top right in the main menu shows the song with its buttons and the volume.") + ",";
    j += item("toggle", "mu_popup", "\\\"Now playing\\\" popup", ",\"value\":" + tf(geti("popup", 1) != 0), true, "A short note at every new song") + ",";
    // how it shows: a small note bottom left for a few seconds (default - the old UI's toast), or the box with the buttons top / bottom right
    j += item("choice", "mu_npmode", "Style", ",\"value\":" + std::to_string(npMode()) + opts({"Small note (bottom left)", "Box with buttons (top right)", "Box with buttons (bottom right)"}),
              geti("popup", 1) != 0, "How \\\"Now playing\\\" shows");
    return j + "]}";
}

// events of the page "Music" (type, id, number value, step direction / big step, text value). true: handled
bool event(const std::string& type, const std::string& id, double v, double dir, bool big, const std::string& text) {
    if (id.rfind("mu_", 0) != 0) return false;
    if (!g_on) return true;
    const std::string src = get("source", "local");
    if (type == "press" && id == "mu_toggle") {
        if (src == "spotify") {
            bool playing; { std::lock_guard<std::recursive_mutex> lk(g_mx); playing = g_playing; }
            if (playing) spotifyCmd("PUT", "/me/player/pause");
            else if (g_spotifyOurs || spotify::webPlayerRunning()) life::spawn([] { spotify::resume(); });
            else spotifyStart(get("spotify", ""), "", false, false);
        }
        else if (g_edge) { bool playing; { std::lock_guard<std::recursive_mutex> lk(g_mx); playing = g_playing; } ytCmd(playing ? "pause" : "resume"); }   // (pause / play at once - only the start fades in)
        else if (src == "youtube" && ytSignedIn()) edgePlay(get("youtube", ""));
        else server::broadcast("music", playJson("toggle", true));   // (nothing loaded yet: the page starts the source)
    }
    else if (type == "press" && (id == "mu_next" || id == "mu_prev")) {
        const bool next = id == "mu_next";
        if (src == "spotify") spotifyCmd("POST", next ? "/me/player/next" : "/me/player/previous");
        else if (g_edge) ytCmd(next ? "next" : "prev");
        else cmd(next ? "next" : "prev");
    }
    else if (type == "step" && id == "mu_vol") setVolume(geti("volume", 10) + (dir > 0 ? 1 : -1) * (big ? 10 : 1));
    else if (type == "set" && id == "mu_src") {
        const char* s = v == 1 ? "youtube" : v == 2 ? "spotify" : "local";
        set("source", s);
        if (v == 2 && spotifySignedIn()) loadSpotifyLists();
    }
    else if (type == "set" && id == "mu_list") {
        std::string name; { std::lock_guard<std::recursive_mutex> lk(g_mx); if (v >= 0 && v < (double)g_lib.size()) name = g_lib[(size_t)v].name; }
        set("local", name); set("source", "local"); edgeLeave();
        if (g_spotifyOurs) spotifyCmd("PUT", "/me/player/pause");
        server::broadcast("music", playJson("play", true));
    }
    else if (type == "set" && id == "mu_link") { if (text.size() < 400) set("youtube", text); }   // (never logged)
    else if (type == "press" && id == "mu_ytplay") {
        const std::string l = get("youtube", "");
        if (!youtubeLink(l)) { std::lock_guard<std::recursive_mutex> lk(g_mx); g_error = "that is not a YouTube link"; }
        else {
            set("source", "youtube"); remember(l, "");
            if (g_spotifyOurs) spotifyCmd("PUT", "/me/player/pause");
            if (ytSignedIn()) edgePlay(l); else { edgeLeave(); server::broadcast("music", playJson("play", true)); }
        }
    }
    else if (type == "set" && id == "mu_recent" && v >= 1) {
        auto h = history(); const size_t i = (size_t)v - 1;
        if (i < h.size()) {
            set("youtube", h[i].u); set("source", "youtube"); remember(h[i].u, h[i].n);
            if (g_spotifyOurs) spotifyCmd("PUT", "/me/player/pause");
            if (ytSignedIn()) edgePlay(h[i].u); else { edgeLeave(); server::broadcast("music", playJson("play", true)); }
        }
    }
    // Spotify
    else if (type == "set" && id == "mu_spclient") { spotify::setClientId(text); if (spotify::configured()) musicsrv::start(kPort, serve); else musicsrv::stop(); }   // (never logged)
    else if (type == "press" && id == "mu_splogin") { if (spotify::configured()) musicsrv::start(kPort, serve); spotify::login(); }
    else if (type == "press" && id == "mu_spclear") { spotify::setClientId(""); musicsrv::stop(); }
    else if (type == "press" && id == "mu_splogout") { spotify::stopWebPlayer(); spotify::logout(); g_spotifyOurs = false; }
    else if (type == "press" && id == "mu_splists") loadSpotifyLists();
    else if (type == "set" && id == "mu_splist" && v >= 1) {
        std::string uri; { std::lock_guard<std::recursive_mutex> lk(g_mx); const size_t i = (size_t)v - 1; if (i < g_spLists.size()) uri = g_spLists[i].uri; }
        if (!uri.empty()) { set("spotify", uri); set("source", "spotify"); spotifyStart(uri, "", false, false); }
    }
    else if (type == "set" && id == "mu_splink") { if (text.size() < 400) set("spotifylink", text); }
    else if (type == "press" && id == "mu_spplay") {
        const std::string l = get("spotifylink", "");
        if (l.find("open.spotify.com/") != std::string::npos || l.rfind("spotify:", 0) == 0) { set("spotify", l); set("source", "spotify"); spotifyStart(l, "", false, false); }
        else { std::lock_guard<std::recursive_mutex> lk(g_mx); g_error = "that is not a Spotify link"; }
    }
    else if (type == "set" && id == "mu_bg") { set("background", v ? "1" : "0"); if (!v) spotify::stopWebPlayer(); }
    else if (type == "press" && (id == "mu_takeover" || id == "mu_leave")) {
        { std::lock_guard<std::recursive_mutex> lk(g_mx); g_busy.clear(); }
        if (id == "mu_takeover") { const std::string s = get("startsrc", ""); spotifyStart(get("spotify", ""), s == "spotify" ? get("starttrack", "") : "", false, true); }
    }
    // playback / game start
    else if (type == "press" && id == "mu_open") { CreateDirectoryW(wide(g_dir).c_str(), nullptr); detached::Open(wide(g_dir)); }
    else if (type == "press" && id == "mu_rescan") { scan(); server::broadcast("music", libJson()); }
    else if (type == "set" && id == "mu_shuffle") {
        set("shuffle", v ? "1" : "0"); cmd("shuffle", std::string(",\"on\":") + tf(v != 0));
        if (g_edge) ytCmd("shuffle", v ? 1 : 0);
        if (src == "spotify" && g_spotifyOurs) spotifyCmd("PUT", std::string("/me/player/shuffle?state=") + (v ? "true" : "false"));
    }
    else if (type == "set" && id == "mu_repeat") {
        const char* r = v == 1 ? "one" : v == 2 ? "off" : "all"; set("repeat", r); cmd("repeat", std::string(",\"v\":\"") + r + "\"");
        if (g_edge) ytCmd("repeat", v == 1 ? 1 : v == 2 ? 0 : 2);
        if (src == "spotify" && g_spotifyOurs) spotifyCmd("PUT", std::string("/me/player/repeat?state=") + (v == 1 ? "track" : v == 2 ? "off" : "context"));
    }
    else if (type == "set" && id == "mu_auto") set("autostart", v ? "1" : "0");
    else if (type == "press" && id == "mu_startlist") {
        std::string list = src == "spotify" ? get("spotify", "") : src == "youtube" ? get("youtube", "") : get("local", ""), name = list;
        if (src == "local") name = list.empty() ? "All tracks" : list;
        if (src == "spotify") { std::lock_guard<std::recursive_mutex> lk(g_mx); for (const auto& l : g_spLists) if (l.uri == list) name = l.name; }
        if (src == "youtube") { for (const auto& e : history()) if (ytKey(e.u) == ytKey(list) && !e.n.empty()) name = e.n; }
        set("startsrc", src); set("startlist", list); set("startname", name); set("starttrack", ""); set("starttrackname", ""); set("autostart", "1");
    }
    else if (type == "press" && id == "mu_starttrack") {
        std::string idv, t; { std::lock_guard<std::recursive_mutex> lk(g_mx); idv = g_trackId; t = g_title; }
        if (get("startsrc", "") != src) event("press", "mu_startlist", 0, 0, false, "");
        set("starttrack", idv); set("starttrackname", t);
    }
    else if (type == "press" && id == "mu_startclear") { for (const char* k : {"startsrc", "startlist", "startname", "starttrack", "starttrackname"}) set(k, ""); }
    else if (type == "set" && id == "mu_pause") set("pauseontrack", v ? "1" : "0");
    else if (type == "set" && id == "mu_popup") { set("popup", v ? "1" : "0"); cmd("popup", std::string(",\"on\":") + tf(v != 0)); }
    else if (type == "set" && id == "mu_npmode") { const int m = v < 0 || v > 2 ? 0 : v; set("npmode", std::to_string(m)); cmd("npmode", ",\"v\":" + std::to_string(m)); }
    else if (type == "press" && id == "mu_spdash") detached::Open(L"https://developer.spotify.com/dashboard");
    return true;
}
}  // namespace music
