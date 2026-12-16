// Race data of the game's plugin interface (loader 4+, src/loader.cpp hands it on): riders, classification, lap times, penalties, track
// positions and the track's centerline - for the online player view (TAB, web/players.js). Included by htmlui.cpp (uses PostJs, Log,
// JsonStr). Structures as in the game's mxb_api.h (interface 9): only the fields used here are read, at their documented offsets.
#pragma once
#include <map>
#include <string>
#include <vector>
#include <cmath>

namespace racedata {

struct Entry { int num = 0; std::string name, bike, category; bool active = true; int pos = 0, best = 0, last = 0, laps = 0, penalty = 0, state = 0, pit = 0, bestLap = -1, gap = 0, gapLaps = 0; bool lastInvalid = false; float tpos = -1; int crashed = 0; float x = 0, z = 0; bool hasXZ = false; float yaw = 0, fwd = 0; ULONGLONG posAt = 0; ULONGLONG backAt = 0; };
static std::map<int, Entry> g_riders;
static std::vector<float> g_line;            // centerline as x, y pairs (meters)
static float g_sf = 0, g_len = 0;            // start / finish along the centerline, its length (meters) - rider positions are S/F-relative (as in MXBMRP3's map)
static std::string g_track, g_event;
static int g_session = 0, g_sessionState = 0, g_sessionLaps = 0, g_type = 0;
static bool g_listDirty = true, g_lineDirty = true, g_have = false;
static ULONGLONG g_timingAt = 0;   // last new lap / classification (online.h: live timing to servers.mxb-mods.com)
static ULONGLONG g_lastList = 0, g_lastPos = 0;
// Direction of travel (quick chat: D-pad down while walking the bike backwards must not open it): the speed along the bike's heading from
// two track positions (fwd, m/s, < 0 = backwards). The yaw convention of the game is learned while riding (displacement direction vs yaw,
// circular mean, only at > 4 m/s - that is forwards) so no assumption on north / sign is needed. backAt = last time it moved backwards.
static double g_yawS = 0, g_yawC = 0;   // sum of sin / cos of (displacement angle - yaw)
static const float kBackSpeed = 0.5f;   // m/s backwards that counts as walking backwards (rolling / standing: below)

static std::string Str(const void* p, int max) { const char* s = (const char*)p; size_t n = 0; while (n < (size_t)max && s[n]) n++; return std::string(s, n); }
static int I(const void* p, int off) { return *(const int*)((const char*)p + off); }
static float F(const void* p, int off) { return *(const float*)((const char*)p + off); }

// centerline: straights and curves -> a polyline. Like MXBMRP3 (map_hud: advanceAlongArc): the first segment's start point and
// heading, then every segment continues from the end of the one before (length, radius < 0 = left) - the start values of the
// later segments are not used (on one server the map did not match the track)
static void BuildLine(const void* seg, int size, int n) {
    g_line.clear(); g_len = 0;
    if (n <= 0) { g_lineDirty = true; return; }
    float x = F(seg, 16), y = F(seg, 20), head = F(seg, 12);   // degrees, 0 = north
    g_line.push_back(x); g_line.push_back(y);
    auto advance = [&](float radius, float dist) {
        const double h0 = head * 3.14159265358979 / 180.0;
        if (std::fabs(radius) < 0.01f) { x += (float)(std::sin(h0) * dist); y += (float)(std::cos(h0) * dist); return; }
        const double th = dist / radius;
        x += (float)(radius * (std::cos(h0) - std::cos(h0 + th))); y += (float)(radius * (std::sin(h0 + th) - std::sin(h0)));
        head += (float)(th * 180.0 / 3.14159265358979);
    };
    for (int i = 0; i < n; i++) {
        const char* s = (const char*)seg + (size_t)i * size;
        const int type = I(s, 0); const float len = F(s, 4), rad = type == 0 ? 0.f : F(s, 8);
        g_len += len;
        const int steps = std::fabs(rad) < 0.01f ? 1 : (std::max)(2, (int)(len / 4));
        for (int k = 0; k < steps; k++) { advance(rad, len / steps); g_line.push_back(x); g_line.push_back(y); }
    }
    g_lineDirty = true;
}

static void Game(int id, const void* a, int an, const void* b, int bn, int c) {
    g_have = true;
    switch (id) {
    case MXBUI_GAME_EVENT:   // type, name[100], track name[100], track length
        if (a && an >= 204) { g_type = I(a, 0); g_event = Str((const char*)a + 4, 100); g_track = Str((const char*)a + 104, 100); }
        g_riders.clear(); g_listDirty = true; break;
    case MXBUI_GAME_DEINIT: g_riders.clear(); g_line.clear(); g_track.clear(); g_listDirty = g_lineDirty = true; break;
    case MXBUI_GAME_ADDENTRY:   // race num, name[100], bike name[100], short name[100], category[100], unactive
        {   // diagnosis ("the GUID of the riders may be in the plugin interface by now"): the size the game passes
            // (documented: 416 bytes, no GUID) and whether a GUID ("FF" + 16 hex) stands beyond it - once per size, no values in the log
            static int loggedSize = -1;
            if (a && an != loggedSize) {
                loggedSize = an; int guidAt = -1;
                for (int o = 0; o + 18 <= an && guidAt < 0; o++) {
                    const char* q = (const char*)a + o; if (q[0] != 'F' || q[1] != 'F') continue;
                    int k = 2; while (k < 18 && isxdigit((unsigned char)q[k])) k++; if (k == 18) guidAt = o;
                }
                Log("race data: rider entry %d bytes from the game (documented 416), GUID text %s%d", an, guidAt >= 0 ? "at offset " : "not found ", guidAt);
            }
        }
        if (a && an >= 416) {   // diagnosis (2026-12-10: riders shown as "left" while in the results): the raw unactive / gears / rpm values
            static int lines = 0;
            if (lines < 3) { lines++; Log("race data: entry #%d unactive=%d gears=%d maxrpm=%d", I(a, 0), I(a, 404), I(a, 408), I(a, 412)); }
        }
        if (a && an >= 404) { Entry& e = g_riders[I(a, 0)]; e.num = I(a, 0); e.name = Str((const char*)a + 4, 100); e.bike = Str((const char*)a + 104, 100); e.category = Str((const char*)a + 304, 100); e.active = true;   /* (m_iUnactive: online every entry comes with 1 - also riders on the track; who leaves gets RaceRemoveEntry) */ g_listDirty = true; }
        break;
    case MXBUI_GAME_REMOVEENTRY: if (a && an >= 4) { g_riders.erase(I(a, 0)); g_listDirty = true; } break;
    case MXBUI_GAME_SESSION: if (a && an >= 16) { g_session = I(a, 0); g_sessionState = I(a, 4); g_sessionLaps = I(a, 12); g_listDirty = true; } break;
    case MXBUI_GAME_SESSIONSTATE: if (a && an >= 8) { g_session = I(a, 0); g_sessionState = I(a, 4); g_listDirty = true; } break;
    case MXBUI_GAME_LAP:   // session, race num, lap index, invalid, lap time, splits[2], best
        if (a && an >= 20) { auto it = g_riders.find(I(a, 4)); if (it != g_riders.end()) { it->second.last = I(a, 16); it->second.lastInvalid = I(a, 12) != 0; g_listDirty = true; g_timingAt = GetTickCount64(); } }
        break;
    case MXBUI_GAME_CLASSIFICATION:   // header: session, state, time, entries; elements: num, state, best, best lap, laps, gap, gap laps, penalty, pit
        if (a && an >= 16 && b && bn >= 36) {
            const int n = I(a, 12);
            for (auto& r : g_riders) r.second.pos = 0;
            for (int i = 0; i < n; i++) {
                const char* e = (const char*)b + (size_t)i * bn;
                auto it = g_riders.find(I(e, 0)); if (it == g_riders.end()) continue;
                Entry& r = it->second; r.pos = i + 1; r.state = I(e, 4); r.best = I(e, 8); r.bestLap = I(e, 12); r.laps = I(e, 16); r.gap = I(e, 20); r.gapLaps = I(e, 24); r.penalty = I(e, 28); r.pit = I(e, 32);
            }
            g_listDirty = true; g_timingAt = GetTickCount64();
        }
        break;
    case MXBUI_GAME_TRACKPOSITION:   // elements: num, x, y, z, yaw, track pos 0..1, crashed
        for (int i = 0; b && bn >= 28 && i < c; i++) {
            const char* e = (const char*)b + (size_t)i * bn;
            auto it = g_riders.find(I(e, 0)); if (it == g_riders.end()) continue;
            it->second.tpos = F(e, 20); it->second.crashed = I(e, 24);
            {   // direction of travel from the step since the last position
                Entry& r = it->second; const float nx = F(e, 4), nz = F(e, 12), yaw = F(e, 16) * 0.0174532925f; const ULONGLONG t = GetTickCount64();
                if (r.hasXZ && r.posAt && t > r.posAt + 15 && t - r.posAt < 1500) {
                    const float dt = (t - r.posAt) / 1000.f, dx = nx - r.x, dz = nz - r.z, sp = sqrtf(dx * dx + dz * dz) / dt;
                    const float off = (float)atan2(g_yawS, g_yawC);
                    if (sp > 4.f) { const float a = atan2f(dx, dz) - yaw; g_yawS = g_yawS * 0.995 + sin(a); g_yawC = g_yawC * 0.995 + cos(a); }
                    const float h = yaw + off, f = (dx * sinf(h) + dz * cosf(h)) / dt;
                    r.fwd = sp < 0.15f ? 0.f : f;
                    if (r.fwd < -kBackSpeed) r.backAt = t;
                }
                r.yaw = yaw; r.posAt = t;
            }
            it->second.x = F(e, 4); it->second.z = F(e, 12); it->second.hasXZ = true;   // (world position: the dot exactly where the rider is - like MXBMRP3)
        }
        break;
    case MXBUI_GAME_CENTERLINE: if (b && bn >= 28 && c > 0) { g_sf = a && an >= 4 && F(a, 0) > 0 ? F(a, 0) : 0; BuildLine(b, bn, c); } break;
    }
}

// to the page: the list (when it changed, at most 4 / s), the centerline (once), positions (10 / s) - only while the view is open
static void Send(bool open, bool force) {
    if (!open) return;
    const ULONGLONG now = GetTickCount64();
    if (g_lineDirty || force) {
        std::string j = "{\"type\":\"players\",\"line\":[";
        char t[48];
        for (size_t i = 0; i + 1 < g_line.size(); i += 2) { snprintf(t, sizeof t, "%s%.1f,%.1f", i ? "," : "", g_line[i], g_line[i + 1]); j += t; }
        snprintf(t, sizeof t, "],\"sf\":%.1f,\"len\":%.1f}", g_sf, g_len); j += t;   // (once per track / open)
        PostJs(U2W(j).c_str()); g_lineDirty = false;
    }
    // (the list goes with the places, on the same tick: one change of the page instead of two)
    const bool tick = now - g_lastPos >= 250;
    if ((g_listDirty && tick) || force) {
        std::wstring j = L"{\"type\":\"players\",\"data\":" + std::wstring(g_have ? L"true" : L"false") + L",\"track\":"; JsonStr(j, g_track.c_str(), 100);
        wchar_t t[160]; swprintf(t, 160, L",\"session\":%d,\"sessionState\":%d,\"sessionLaps\":%d,\"list\":[", g_session, g_sessionState, g_sessionLaps); j += t;
        bool first = true;
        for (auto& r : g_riders) {
            const Entry& e = r.second;
            swprintf(t, 160, L"%s{\"num\":%d,\"pos\":%d,\"best\":%d,\"last\":%d,\"laps\":%d,\"penalty\":%d,\"state\":%d,\"pit\":%d,\"name\":", first ? L"" : L",", e.num, e.pos, e.best, e.last, e.laps, e.penalty, e.state, e.pit);
            j += t; JsonStr(j, e.name.c_str(), 100); j += L",\"bike\":"; JsonStr(j, e.bike.c_str(), 100); j += L"}"; first = false;
        }
        j += L"]}";
        static std::wstring sentList;   // the classification comes several times a second: only a real change goes to the page
        if (force || j != sentList) { PostJs(j.c_str()); sentList = j; }
        g_listDirty = false; g_lastList = now;
    }
    // the riders' places on the map: 4 a second (was 10 - every change of the page costs a copy into the game's picture, measured
    // about 5 ms each on a Radeon 760M; the open view cost 10 fps on a server with 21 riders)
    if (tick) {
        std::string j = "{\"type\":\"players\",\"pos\":[";
        char t[112]; bool first = true;
        for (auto& r : g_riders) if (r.second.tpos >= 0) {
            if (r.second.hasXZ) snprintf(t, sizeof t, "%s[%d,%.4f,%d,%.2f,%.2f]", first ? "" : ",", r.second.num, r.second.tpos, r.second.crashed, r.second.x, r.second.z);
            else snprintf(t, sizeof t, "%s[%d,%.4f,%d]", first ? "" : ",", r.second.num, r.second.tpos, r.second.crashed);
            j += t; first = false;
        }
        j += "]}";
        PostJs(U2W(j).c_str()); g_lastPos = now;
    }
}

}  // namespace racedata
