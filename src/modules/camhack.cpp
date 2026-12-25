#include "camhack.h"
#include "safemem.h"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <atomic>

void logf(const char* fmt, ...);

namespace camhack {
namespace {

// layout in the game: dist, anglex, angley, shiftx, shifty (floats)
float* g_p[2] = {nullptr, nullptr};
Orbit g_initial[2];
std::mutex g_mx;
bool g_gliding[2] = {false, false};
ULONGLONG g_finalUntil = 0;   // restoreFinal(): the camera values stay as they are until then
bool finalNow() { return g_finalUntil && GetTickCount64() < g_finalUntil; }   // (g_mx held)
Orbit g_target[2], g_cur[2];
Orbit g_start[2];                  // timed glide: from, at, for
float g_u[2] = {0, 0};             // progress 0..1 (advanced per frame: a hang doesn't skip ahead)
float g_dur[2] = {0, 0};
double nowSec() { LARGE_INTEGER n, f; QueryPerformanceCounter(&n); QueryPerformanceFrequency(&f); return double(n.QuadPart) / f.QuadPart; }
inline float angDiff(float to, float from) { return fmodf(fmodf(to - from + 180.f, 360.f) + 360.f, 360.f) - 180.f; }
bool writeFloats(float* p, const float* v, int n);
float* g_sun = nullptr;            // dir[3], col[3]
float g_sunCol0[3];                // colour at start
Sun g_sunInitial, g_sunCur, g_sunTarget;
bool g_sunGliding = false;
const float kDeg = 3.14159265f / 180.f;
Sun sunFromDir(const float* d, float strength) {
    Sun s;
    s.el = asinf(d[1] > 1 ? 1 : d[1] < -1 ? -1 : d[1]) / kDeg;
    s.az = atan2f(d[0], d[2]) / kDeg;
    s.strength = strength;
    return s;
}
static std::atomic<bool> g_sunHackOff{false};
void sunHackOff(bool off) { g_sunHackOff = off; }
bool sunHackIsOff() { return g_sunHackOff; }
void writeSun(const Sun& s) {
    if (g_sunHackOff) return;   // a replacement OpenGL (Dirtworks RTX) lights the scene from the game's sun: never write it
    const float el = s.el * kDeg, az = s.az * kDeg;
    const float v[6] = {cosf(el) * sinf(az), sinf(el), cosf(el) * cosf(az),
                        g_sunCol0[0] * s.strength, g_sunCol0[1] * s.strength, g_sunCol0[2] * s.strength};
    writeFloats(g_sun, v, 6);
}

bool readFloats(const float* p, float* out, int n) { return safemem::read(p, out, sizeof(float) * n); }
bool writeFloats(float* p, const float* v, int n) { return safemem::write(p, v, sizeof(float) * n); }

float iniFloat(const std::string& ini, const char* key, float def) {
    char b[64];
    GetPrivateProfileStringA("ui", key, "", b, sizeof b, ini.c_str());
    return b[0] ? (float)atof(b) : def;
}

inline bool approx(float a, float b) { return fabsf(a - b) <= 1e-4f * (fabsf(b) > 1 ? fabsf(b) : 1); }

// MXB-UI: the places come from the signature scan (sigs.h gCam / gLights), not from a value search + address cache
float* g_lights = nullptr; float* g_lightsEnd = nullptr;
}  // namespace

void setAddresses(float* set0, float* set1, float* lights, float* lightsEnd) {
    std::lock_guard<std::mutex> lk(g_mx);
    g_p[0] = set0; g_p[1] = set1; g_lights = lights; g_lightsEnd = lightsEnd;
}
// The profile's values = what the sets hold before anyone moved them (MXB-UI calls this once the main menu shows)
// The profile's values (what the game shall keep): read from profile.ini like the old UI - the memory is only a
// fallback, and only when it holds a real view (right after the start it can still be all 0: a glide there put the
// bike selection's camera into the bike's fender, 2026-12-06)
static bool plausible(const Orbit& o) { return o.dist > 0.3f && o.dist < 50 && fabsf(o.ax) < 100000 && o.ay > -90 && o.ay < 90 && fabsf(o.sx) < 20 && fabsf(o.sy) < 20; }
static bool g_have[2] = {false, false};
int init(const std::string& ini) {
    std::lock_guard<std::mutex> lk(g_mx);
    int n = 0;
    const char* pre[2] = {"home_camera", "home_camera2"};
    for (int s = 0; s < 2; ++s) {
        if (!g_p[s]) continue;
        ++n;
        if (g_have[s]) continue;
        const std::string k = pre[s];
        Orbit f{iniFloat(ini, (k + "distance").c_str(), -1), iniFloat(ini, (k + "anglex").c_str(), 0), iniFloat(ini, (k + "angley").c_str(), 0),
                iniFloat(ini, (k + "shiftx").c_str(), 0), iniFloat(ini, (k + "shifty").c_str(), 0)};
        float v[5];
        Orbit m{0, 0, 0, 0, 0};
        if (readFloats(g_p[s], v, 5)) m = Orbit{v[0], v[1], v[2], v[3], v[4]};
        if (!ini.empty() && plausible(f)) { g_initial[s] = f; g_have[s] = true; }
        else if (plausible(m)) { g_initial[s] = m; g_have[s] = true; }
    }
    logf("camhack: %d camera set(s), profile values %s/%s (dist %.2f / %.2f)", n, g_have[0] ? "ok" : "-", g_have[1] ? "ok" : "-", g_initial[0].dist, g_initial[1].dist);
    return n;
}

bool found(int s) { return s >= 0 && s < 2 && g_p[s]; }

bool get(int s, Orbit& o) {
    if (!found(s)) return false;
    float v[5];
    if (!readFloats(g_p[s], v, 5)) return false;
    o = Orbit{v[0], v[1], v[2], v[3], v[4]};
    return true;
}

Orbit initial(int s) { return g_initial[s & 1]; }
void setInitial(int s, const Orbit& o) { std::lock_guard<std::mutex> lk(g_mx); g_initial[s & 1] = o; g_have[s & 1] = true; }

void glideTo(int s, const Orbit& o, float seconds) {
    if (!found(s)) return;
    std::lock_guard<std::mutex> lk(g_mx);
    if (finalNow()) return;
    if (!g_gliding[s] && !get(s, g_cur[s])) return;
    g_target[s] = o;
    g_target[s].ax = g_cur[s].ax + angDiff(o.ax, g_cur[s].ax);   // the short way round
    g_start[s] = g_cur[s];
    g_u[s] = 0;
    g_dur[s] = seconds;
    g_gliding[s] = true;
}

// The sun = the first switched-on directional light of the game's light table (entries 0x3c: +0 on, +4 type 0,
// +0x18 direction[3], +0x24 colour[3]) - available as soon as a 3D frame was drawn.
static bool sunFromTable() {
    if (g_sun) return true;
    if (!g_lights || !g_lightsEnd) return false;
    for (unsigned char* e = (unsigned char*)g_lights; e + 0x18 < (unsigned char*)g_lightsEnd; e += 0x3c) {
        float h[2], v[6];
        if (!readFloats((const float*)e, h, 2) || !readFloats((const float*)(e + 0x18), v, 6)) return false;
        if (h[0] == 0.f || h[1] != 0.f) continue;
        const float len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (fabsf(len - 1) > 0.05f) return false;   // nothing drawn yet
        g_sun = (float*)(e + 0x18);
        memcpy(g_sunCol0, v + 3, sizeof g_sunCol0);
        g_sunInitial = g_sunCur = sunFromDir(v, 1);
        logf("camhack: sun at %p (elevation %.1f, azimuth %.1f)", (void*)g_sun, g_sunInitial.el, g_sunInitial.az);
        return true;
    }
    return false;
}
bool sunFind(const float*, const float*) { std::lock_guard<std::mutex> lk(g_mx); return sunFromTable(); }
bool sunFound() { return g_sun != nullptr; }
bool sunUseKnown() { std::lock_guard<std::mutex> lk(g_mx); return sunFromTable(); }
void sunSnap(const Sun& s) {
    if (!g_sun || g_sunHackOff) return;
    std::lock_guard<std::mutex> lk(g_mx);
    g_sunCur = g_sunTarget = s;
    g_sunGliding = false;
    writeSun(s);
}
Sun sunInitial() { return g_sunInitial; }
void sunGlideTo(const Sun& s) {
    if (!g_sun || g_sunHackOff) return;
    std::lock_guard<std::mutex> lk(g_mx);
    g_sunTarget = s;
    g_sunGliding = true;
}

// The game closes and saves its profile now: the profile's values back, and no camera move of ours writes over them. Limited in time, in case the
// game does not close after all.
void restoreFinal() {
    std::lock_guard<std::mutex> lk(g_mx);
    for (int s = 0; s < 2; ++s) {
        g_gliding[s] = false;
        const Orbit& o = g_initial[s];
        if (!found(s) || !(o.dist > 0.3f)) continue;
        g_cur[s] = o;
        const float v[5] = {o.dist, o.ax, o.ay, o.sx, o.sy};
        writeFloats(g_p[s], v, 5);
    }
    g_finalUntil = GetTickCount64() + 15000;
}

void snap(int s, const Orbit& o) {
    if (!found(s)) return;
    std::lock_guard<std::mutex> lk(g_mx);
    if (finalNow()) return;
    g_cur[s] = o;
    g_gliding[s] = false;
    const float v[5] = {o.dist, o.ax, o.ay, o.sx, o.sy};
    writeFloats(g_p[s], v, 5);
}

static float g_spin[2] = {};
void spin(int s, float d) { std::lock_guard<std::mutex> lk(g_mx); if (s >= 0 && s < 2) g_spin[s] = d; }
static DWORD g_holdUntil = 0;
static bool g_heldOk[2] = {};
static Orbit g_held[2];
void hold(unsigned ms) {
    std::lock_guard<std::mutex> lk(g_mx);
    g_holdUntil = GetTickCount() + ms;
}

bool gliding(int s) { std::lock_guard<std::mutex> lk(g_mx); return s >= 0 && s < 2 && g_gliding[s]; }

void tick(bool userMoving) {
    static LARGE_INTEGER last{};
    LARGE_INTEGER now, fq;
    QueryPerformanceCounter(&now); QueryPerformanceFrequency(&fq);
    float dt = last.QuadPart ? float(now.QuadPart - last.QuadPart) / fq.QuadPart : 0.016f;
    last = now;
    if (dt > 0.1f) dt = 0.1f;
    std::lock_guard<std::mutex> lk(g_mx);
    const float k = 1 - expf(-dt / 0.11f);   // ~0.4 s to settle
    if (g_sunGliding) {
        Sun& c = g_sunCur;
        const Sun& t = g_sunTarget;
        float daz = fmodf(t.az - c.az + 540.f, 360.f) - 180.f;   // shortest way round
        c.el += (t.el - c.el) * k; c.az += daz * k; c.strength += (t.strength - c.strength) * k;
        if (fabsf(t.el - c.el) < 0.05f && fabsf(daz) < 0.05f && fabsf(t.strength - c.strength) < 1e-3f) { c = t; g_sunGliding = false; }
        writeSun(c);
    }
    if (finalNow()) return;
    // hold: undo every change the game makes on its own (not ours, not the user's)
    const bool holding = (int)(g_holdUntil - GetTickCount()) > 0 && !userMoving;
    for (int s = 0; s < 2; ++s) {
        Orbit now;
        if (g_spin[s] != 0 && !g_gliding[s] && get(s, now)) {   // showcase: keep turning
            now.ax = fmodf(now.ax + g_spin[s] * dt, 360.f);
            const float v[5] = {now.dist, now.ax, now.ay, now.sx, now.sy};
            writeFloats(g_p[s], v, 5);
            g_heldOk[s] = false;
            continue;
        }
        if (!holding || g_gliding[s] || !get(s, now)) { g_heldOk[s] = false; continue; }
        if (!g_heldOk[s]) { g_held[s] = now; g_heldOk[s] = true; continue; }
        const Orbit& h = g_held[s];
        if (now.dist != h.dist || now.ax != h.ax || now.ay != h.ay || now.sx != h.sx || now.sy != h.sy) {
            const float v[5] = {h.dist, h.ax, h.ay, h.sx, h.sy};
            writeFloats(g_p[s], v, 5);
        }
    }
    for (int s = 0; s < 2; ++s) {
        if (!g_gliding[s]) continue;
        Orbit& c = g_cur[s];
        const Orbit& t = g_target[s];
        if (g_dur[s] > 0) {   // timed: smooth start and stop
            g_u[s] += (dt > 0.033f ? 0.033f : dt) / g_dur[s];
            float u = g_u[s];
            if (u >= 1) { c = t; g_gliding[s] = false; }
            else {
                // short moves (the menu changes, a part's view): fast at once, soft landing, never past the target; long ones (showcase): smoothstep
                u = g_dur[s] <= 1.0f ? 1 - (1 - u) * (1 - u) * (1 - u) : u * u * (3 - 2 * u);
                const Orbit& a = g_start[s];
                c.dist = a.dist + (t.dist - a.dist) * u; c.ax = a.ax + (t.ax - a.ax) * u; c.ay = a.ay + (t.ay - a.ay) * u;
                c.sx = a.sx + (t.sx - a.sx) * u; c.sy = a.sy + (t.sy - a.sy) * u;
            }
            const float v[5] = {c.dist, c.ax, c.ay, c.sx, c.sy};
            writeFloats(g_p[s], v, 5);
            continue;
        }
        c.dist += (t.dist - c.dist) * k;
        c.ax += (t.ax - c.ax) * k;
        c.ay += (t.ay - c.ay) * k;
        c.sx += (t.sx - c.sx) * k;
        c.sy += (t.sy - c.sy) * k;
        if (fabsf(c.dist - t.dist) < 1e-3f && fabsf(c.ax - t.ax) < 0.05f && fabsf(c.ay - t.ay) < 0.05f &&
            fabsf(c.sx - t.sx) < 1e-3f && fabsf(c.sy - t.sy) < 1e-3f) {
            c = t;
            g_gliding[s] = false;   // reached: the game owns the values again
        }
        const float v[5] = {c.dist, c.ax, c.ay, c.sx, c.sy};
        writeFloats(g_p[s], v, 5);
    }
}

}  // namespace camhack
