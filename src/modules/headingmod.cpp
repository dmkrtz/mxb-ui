#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>
#include <atomic>
#include <cstdio>
#include <mutex>
#include <string>
#include <unordered_map>
#include "headingmod.h"
#include "headingfilter.h"

void logf(const char* fmt, ...);

namespace headingmod {
namespace {
using namespace headingfilter;

std::atomic<bool> g_on{false};
std::atomic<float> g_dz{0.f}, g_lin{1.f}, g_sp{0.f}, g_sr{0.f};
std::string g_save;
std::mutex g_mx;               // binding + per-device state
Binding g_bind;                // what controls.txt says
std::atomic<int> g_gen{0};     // counts binding changes (devices match their guid again)
std::atomic<bool> g_diHit{false};   // a DirectInput device with the bound guid is read by the game: XInput stays untouched
DWORD g_checkAt = 0; FILETIME g_mtime{}; std::string g_file;
State g_xs[4];

Params params() { Params p; p.on = g_on; p.dz = g_dz; p.lin = g_lin; p.sp = g_sp; p.sr = g_sr; return p; }

std::string controlsPath() {
    char prof[128] = ""; GetPrivateProfileStringA("profile", "lastprofile", "", prof, sizeof prof, (g_save + "\\global.ini").c_str());
    return g_save + "\\profiles\\" + prof + "\\controls.txt";
}
// controls.txt again when it (or the active profile) changed - looked at once a second at most; g_mx held by the caller
void refresh() {
    const DWORD now = GetTickCount();
    if (g_checkAt && now - g_checkAt < 1000) return;
    g_checkAt = now ? now : 1;
    const std::string path = controlsPath();
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &a)) { if (g_bind.axis) { g_bind = Binding(); g_gen++; } g_file.clear(); return; }
    if (path == g_file && !memcmp(&a.ftLastWriteTime, &g_mtime, sizeof g_mtime)) return;
    g_file = path; g_mtime = a.ftLastWriteTime;
    std::string text;
    if (FILE* f = fopen(path.c_str(), "rb")) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) text.append(b, n); fclose(f); }
    const Binding nb = parseControls(text);
    if (nb.axis != g_bind.axis || nb.guid != g_bind.guid || nb.index != g_bind.index || nb.shared != g_bind.shared) {
        g_bind = nb; g_gen++; g_diHit = false;
        logf("heading dead zone: Heading %s%s%s axis %d%s", nb.axis ? "on device " : "not on an axis", nb.axis ? nb.guid.c_str() : "", nb.axis ? "," : "", nb.index, nb.shared ? " (shared with another control - not filtered)" : "");
    }
}

std::string guidStr(const GUID& g) {
    char b[48]; snprintf(b, sizeof b, "%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x", g.Data1, g.Data2, g.Data3, g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3], g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7]);
    return b;
}
struct Dev { int gen = -1; bool match = false; LONG lo[6], hi[6]; State st; };
std::unordered_map<void*, Dev> g_dev;

const DWORD kOfs[6] = { DIJOFS_X, DIJOFS_Y, DIJOFS_Z, DIJOFS_RZ, DIJOFS_RX, DIJOFS_RY };   // axis index 0..5 as in dualshock4.cfg / xinput.cfg
}  // namespace

void setSavePath(const std::string& p) { std::lock_guard<std::mutex> lk(g_mx); g_save = p; g_checkAt = 0; g_file.clear(); }
void configure(bool on, float dz, float lin, float sp, float sr) {
    g_dz = dz < 0.f ? 0.f : dz > 0.5f ? 0.5f : dz; g_lin = lin < 0.05f ? 0.05f : lin > 2.f ? 2.f : lin;
    g_sp = sp < 0.f ? 0.f : sp > 100.f ? 100.f : sp; g_sr = sr < 0.f ? 0.f : sr > 100.f ? 100.f : sr;
    g_on = on;
    std::lock_guard<std::mutex> lk(g_mx); g_checkAt = 0;   // (read the file again at once)
}
bool enabled() { return g_on; }
int status() {
    if (!g_on) return 0;
    std::lock_guard<std::mutex> lk(g_mx);
    if (!g_save.empty()) refresh();
    return !g_bind.axis ? 1 : g_bind.shared ? 3 : 2;
}

void filterXInput(unsigned char* lt, unsigned char* rt, short* lx, short* ly, short* rx, short* ry, unsigned pad) {
    if (!g_on || pad > 3 || g_diHit) return;
    int idx; { std::lock_guard<std::mutex> lk(g_mx); if (g_save.empty()) return; refresh(); if (!g_bind.axis || g_bind.shared) return; idx = g_bind.index; }
    const Params p = params(); const DWORD now = GetTickCount();
    State& s = g_xs[pad];
    auto stick = [&](short* v) { const float x = *v < 0 ? *v / 32768.f : *v / 32767.f; const float y = apply(x, p, s, now); *v = (short)(y < 0 ? y * 32768.f : y * 32767.f); };
    auto trig = [&](unsigned char* v) { const float y = apply(*v / 255.f, p, s, now); *v = (unsigned char)(y * 255.f + 0.5f); };
    switch (idx) { case 0: stick(lx); break; case 1: stick(ly); break; case 2: stick(rx); break; case 3: stick(ry); break; case 4: trig(lt); break; case 5: trig(rt); break; }
}

void filterDI(void* devp, unsigned long cb, void* data) {
    if (!g_on || !devp || !data) return;
    Binding b; { std::lock_guard<std::mutex> lk(g_mx); if (g_save.empty()) return; refresh(); b = g_bind; }
    if (!b.axis) return;
    Dev* d; { std::lock_guard<std::mutex> lk(g_mx); d = &g_dev[devp]; }
    IDirectInputDevice8W* dev = (IDirectInputDevice8W*)devp;
    if (d->gen != g_gen) {
        d->gen = g_gen; d->st = State(); d->match = false;
        DIDEVICEINSTANCEW inst{}; inst.dwSize = sizeof inst;
        if (SUCCEEDED(dev->GetDeviceInfo(&inst))) d->match = guidStr(inst.guidInstance) == b.guid || guidStr(inst.guidProduct) == b.guid;
        for (int i = 0; i < 6; i++) {
            DIPROPRANGE r{}; r.diph.dwSize = sizeof r; r.diph.dwHeaderSize = sizeof r.diph; r.diph.dwHow = DIPH_BYOFFSET; r.diph.dwObj = kOfs[i];
            if (SUCCEEDED(dev->GetProperty(DIPROP_RANGE, &r.diph))) { d->lo[i] = r.lMin; d->hi[i] = r.lMax; } else { d->lo[i] = 0; d->hi[i] = 65535; }
        }
        if (d->match) { g_diHit = true; logf("heading dead zone: the game's DirectInput device matches (axis %d)", b.index); }
    }
    if (!d->match || b.shared) return;
    DIJOYSTATE* js = (DIJOYSTATE*)data;   // (DIJOYSTATE2 starts with the same members)
    LONG* f[6] = { &js->lX, &js->lY, &js->lZ, &js->lRz, &js->lRx, &js->lRy };
    LONG* v = f[b.index]; const LONG lo = d->lo[b.index], hi = d->hi[b.index];
    if (hi <= lo) return;
    const Params p = params(); const DWORD now = GetTickCount();
    if (b.oneSided()) {
        const float x = (float)(*v - lo) / (float)(hi - lo), y = apply(x < 0 ? 0 : x > 1 ? 1 : x, p, d->st, now);
        *v = lo + (LONG)(y * (hi - lo) + 0.5f);
    } else {
        const float c = (lo + hi) / 2.f, h = (hi - lo) / 2.f;
        float x = (*v - c) / h; x = x < -1 ? -1 : x > 1 ? 1 : x;
        *v = (LONG)(c + apply(x, p, d->st, now) * h + 0.5f);
    }
    (void)cb;
}
}  // namespace headingmod
