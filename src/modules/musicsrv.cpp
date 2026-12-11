// A small HTTP server on 127.0.0.1:8765 for Spotify (the old UI's port: the redirect URI registered in the user's Spotify
// app is http://127.0.0.1:8765/api/spotify/callback). Only what Spotify needs, nothing else:
//   /api/spotify/callback?code&state&error   the browser back from Spotify's sign-in (the PKCE state protects it)
//   /spotify-player.html?k=KEY                the hidden "MX Bikes" player page (Edge with Widevine, see spotify.cpp)
//   /api/spotify/token?k=KEY                  its access token        (only with the key - the old UI gave it to anyone)
//   /api/spotify/device?k=KEY&id|error|log|playing   its reports
//   /api/spotify/ctl?k=KEY                    volume and fade orders for the page (the old UI's WebSocket "musicFade")
// KEY: random per game process (kept in an environment variable of the game, so a reloaded core keeps the player page).
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>

#include <atomic>
#include <functional>
#include <mutex>
#include <string>

#include "life.h"
#include "musicsrv.h"

void logf(const char* fmt, ...);

namespace musicsrv {
namespace {
SOCKET g_sock = INVALID_SOCKET;
std::string g_key;
Handler g_handler;
std::atomic<bool> g_run{false};

std::string newKey() {
    char env[80] = "";
    if (GetEnvironmentVariableA("MXBUI_SPOTIFY_KEY", env, sizeof env) && strlen(env) >= 32) return env;
    unsigned char b[24]; BCryptGenRandom(nullptr, b, sizeof b, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    static const char* hex = "0123456789abcdef";
    std::string k; for (unsigned char c : b) { k += hex[c >> 4]; k += hex[c & 15]; }
    SetEnvironmentVariableA("MXBUI_SPOTIFY_KEY", k.c_str());
    return k;
}
std::string decode(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '+') o += ' ';
        else if (s[i] == '%' && i + 2 < s.size()) { o += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; }
        else o += s[i];
    }
    return o;
}
void reply(SOCKET c, int code, const char* type, const std::string& body) {
    const char* text = code == 200 ? "OK" : code == 403 ? "Forbidden" : "Not Found";
    std::string h = "HTTP/1.1 " + std::to_string(code) + " " + text + "\r\nContent-Type: " + type + "\r\nContent-Length: " +
                    std::to_string(body.size()) + "\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n";
    h += body;
    send(c, h.data(), (int)h.size(), 0);
}
void serve(SOCKET c) {
    std::string req; char buf[4096];
    for (int i = 0; i < 8 && req.find("\r\n\r\n") == std::string::npos && req.size() < 16384; ++i) {
        const int n = recv(c, buf, sizeof buf, 0); if (n <= 0) break; req.append(buf, n);
    }
    // "GET /path?query HTTP/1.1" - only GET, only from this PC (the socket is bound to 127.0.0.1)
    if (req.rfind("GET ", 0) != 0) { reply(c, 404, "text/plain", ""); return; }
    const size_t e = req.find(' ', 4);
    const std::string target = req.substr(4, e == std::string::npos ? std::string::npos : e - 4);
    const size_t q = target.find('?');
    const std::string path = target.substr(0, q), query = q == std::string::npos ? "" : target.substr(q + 1);
    auto param = [&](const char* k) {
        const std::string key = std::string(k) + "=";
        size_t p = 0;
        while (p <= query.size()) {
            size_t a = query.find('&', p); if (a == std::string::npos) a = query.size();
            if (query.compare(p, key.size(), key) == 0) return decode(query.substr(p + key.size(), a - p - key.size()));
            p = a + 1;
        }
        return std::string();
    };
    const bool keyed = param("k") == g_key && !g_key.empty();
    if (path != "/api/spotify/callback" && !keyed) { reply(c, 403, "text/plain", "forbidden"); return; }
    Request r{path, param};
    std::string type = "application/json", body;
    if (!g_handler || !g_handler(r, type, body)) { reply(c, 404, "text/plain", ""); return; }
    reply(c, 200, type.c_str(), body);
}
}  // namespace

std::string key() { if (g_key.empty()) g_key = newKey(); return g_key; }

bool start(int port, Handler h) {
    g_handler = std::move(h);
    key();
    if (g_run) return true;
    WSADATA w; WSAStartup(MAKEWORD(2, 2), &w);
    g_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (g_sock == INVALID_SOCKET) return false;
    BOOL excl = TRUE; setsockopt(g_sock, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char*)&excl, sizeof excl);
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons((u_short)port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(g_sock, (sockaddr*)&a, sizeof a) != 0 || listen(g_sock, 8) != 0) {
        logf("music: port %d on 127.0.0.1 is taken - Spotify sign-in / background player not available (%d)", port, WSAGetLastError());
        closesocket(g_sock); g_sock = INVALID_SOCKET; return false;
    }
    g_run = true;
    life::spawn([] {
        while (g_run && !life::quitting()) {
            fd_set fs; FD_ZERO(&fs); FD_SET(g_sock, &fs);
            timeval tv{0, 200000};
            if (select(0, &fs, nullptr, nullptr, &tv) <= 0) continue;
            SOCKET c = accept(g_sock, nullptr, nullptr);
            if (c == INVALID_SOCKET) continue;
            DWORD to = 3000; setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, (const char*)&to, sizeof to);
            serve(c);
            shutdown(c, SD_BOTH); closesocket(c);
        }
    });
    logf("music: Spotify helper on http://127.0.0.1:%d/", port);
    return true;
}
void stop() {
    if (!g_run) return;
    g_run = false;
    if (g_sock != INVALID_SOCKET) { closesocket(g_sock); g_sock = INVALID_SOCKET; }
}
}  // namespace musicsrv
