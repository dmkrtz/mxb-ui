// The game reads the mouse through DirectInput (buttons, motion, wheel) -
// straight from the hardware, past the window messages we route. So a click
// or a wheel turn on our UI also reached the game's camera (it orbited /
// zoomed while the user clicked menu buttons). This filters the mouse device:
// while the UI owns the mouse, the game reads "no buttons, no motion".
#include "../mouse_ownership.h"
#include <cstddef>
#define INITGUID
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>

#include <MinHook.h>

#include <atomic>
#include <mutex>
#include <unordered_map>
#include "headingmod.h"

void logf(const char* fmt, ...);

namespace dimouse {
namespace {

bool (*g_blocked)() = nullptr;
// Captured: the plugin turns the camera itself (e.g. around the rider's head); the game gets no
// mouse, the motion is collected here (only while a button is held: a drag; the wheel always).
std::atomic<bool> g_capture{false};
std::atomic<long> g_dx{0}, g_dy{0}, g_dz{0}, g_zy{0};   // g_zy: up / down with left + right held = zoom (as in the game)
std::atomic<int> g_buttons{0};
// The game's controllers (the same DirectInput hook: every device of the process shares the vtable): buttons the plugin holds back
// from the game (g_padMask) or presses for it (g_padForce) - nav bits 0x10 Menu / Start / Options, 0x20 View / Back / Create.
// For the player view's hold to open (holding Options opened the pause menu at once - the game reads the pad itself).
std::atomic<unsigned> g_padMask{0}, g_padForce{0};   // mask: armed - held back whenever pressed (from the very first poll)
std::atomic<bool> g_padPass{false};    // the armed button is let through (decided: it is the game's)
std::atomic<bool> g_padBlock{false};   // every button and the D-pad held back (on-screen keyboard / player view open)
// our menu is driven with the pad on the track (quick chat, the pause menu): the D-pad and the face / shoulder buttons only for it - the game
// keeps Menu / Start / Options and View / Back / Create (pause on / off, the hold for the player view) and the sticks (the
// head turned in the quick chat, the rider walked while the pause menu was navigated)
std::atomic<bool> g_padBlockNav{false};
// "assign a control" (Settings > Input): the first press is the game's (it assigns it), after that nothing until every button is
// released - else the game's menu took the same button again (B: "discard changes?", L1 / R1: another tab)
std::atomic<bool> g_bindArmed{false}, g_bindBlock{false};
std::atomic<unsigned> g_bindForce{0}, g_bindTap{0};   // g_bindTap: the buffered-event reader gets the press + release itself, once   // Select / Start released alone while "assign a control" waits: a short pulse for the game (0x10 menu, 0x20 view)
bool (*g_own)(void*) = nullptr;   // the plugin's own devices (dipad.h) always see the real state
std::mutex g_vidMx;
std::unordered_map<void*, int> g_padVid;   // device -> USB vendor id (-1: not known)
int padVid(void* dev) {
    {
        std::lock_guard<std::mutex> lk(g_vidMx);
        auto it = g_padVid.find(dev);
        if (it != g_padVid.end()) return it->second;
    }
    DIPROPDWORD pr{}; pr.diph.dwSize = sizeof pr; pr.diph.dwHeaderSize = sizeof pr.diph; pr.diph.dwHow = DIPH_DEVICE;
    const int vid = SUCCEEDED(((IDirectInputDevice8W*)dev)->GetProperty(DIPROP_VIDPID, &pr.diph)) ? (int)LOWORD(pr.dwData) : -1;
    std::lock_guard<std::mutex> lk(g_vidMx);
    g_padVid[dev] = vid;
    return vid;
}
std::atomic<bool> g_padDiag{false};
std::atomic<bool> g_escMask{false}, g_escForce{false};
std::atomic<int> g_keyMask2{0};   // a second one: the key of the plugin's interface switch (Ctrl+Shift+I - the game binds I to the instant replay)
std::atomic<int> g_keyMask{0};   // one key (DirectInput code) hidden from the game: its chat key while the server has the chat switched off
std::atomic<bool> g_keyBlock{false};   // the whole keyboard held back from the game (the plugin's report window is open)   // keyboard Esc: held back from the game / pressed for it   // test mode: log every change of a controller's buttons as the game reads them
void padFilter(void* dev, DWORD cb, void* data) {
    if (!(g_own && g_own(dev))) headingmod::filterDI(dev, cb, data);   // module "Heading dead zone" (off: returns at once)
    if (g_padDiag && !(g_own && g_own(dev))) {
        static std::unordered_map<void*, unsigned> last;
        const BYTE* b = cb == sizeof(DIJOYSTATE2) ? ((DIJOYSTATE2*)data)->rgbButtons : ((DIJOYSTATE*)data)->rgbButtons;
        unsigned bits = 0; for (int i = 0; i < 16; i++) if (b[i] & 0x80) bits |= 1u << i;
        static int n = 0;
        if (last[dev] != bits) { last[dev] = bits; if (++n <= 60) logf("dimouse: game reads controller buttons %04x (mask %x)", bits, (unsigned)g_padMask); }
    }
    const unsigned mask = g_padPass ? 0u : (unsigned)g_padMask, force = g_padForce;
    const bool block0 = g_padBlock, bindArmed = g_bindArmed, bindBlock = g_bindBlock, nav = g_padBlockNav;
    if (!(mask | force) && !block0 && !bindArmed && !bindBlock && !nav) return;
    if (g_own && g_own(dev)) return;
    BYTE* btn = cb == sizeof(DIJOYSTATE2) ? ((DIJOYSTATE2*)data)->rgbButtons : ((DIJOYSTATE*)data)->rgbButtons;
    bool block = block0;
    if (bindArmed && !bindBlock) {   // Start / Back (Options / Create) are the cancel combination, never the assignment
        const bool sonyB = padVid(dev) == 0x054C;
        btn[sonyB ? 9 : 7] = 0; btn[sonyB ? 8 : 6] = 0;
        if (g_bindForce & 0x10) btn[sonyB ? 9 : 7] = 0x80;
        if (g_bindForce & 0x20) btn[sonyB ? 8 : 6] = 0x80;
    }
    if (bindArmed || bindBlock) {
        const int nb = cb == sizeof(DIJOYSTATE2) ? 128 : 32; bool any = false;
        for (int i = 0; i < nb && !any; i++) any = (btn[i] & 0x80) != 0;
        const DWORD* pv = cb == sizeof(DIJOYSTATE2) ? ((DIJOYSTATE2*)data)->rgdwPOV : ((DIJOYSTATE*)data)->rgdwPOV;
        if (LOWORD(pv[0]) != 0xFFFF) any = true;
        if (bindBlock) { if (!any) g_bindBlock = false; else block = true; }   // after the assignment: held back until released
        else if (bindArmed && any) g_bindBlock = true;                       // the press that is assigned: this poll still goes through
    }
    if (!block && !(mask | force) && !nav) return;
    if (nav && !block) {   // menu block: everything but Menu / View (and the axes)
        const bool sony0 = padVid(dev) == 0x054C; const int nb = cb == sizeof(DIJOYSTATE2) ? 128 : 32;
        for (int i = 0; i < nb; i++) if (i != (sony0 ? 9 : 7) && i != (sony0 ? 8 : 6)) btn[i] = 0;
        DWORD* pov = cb == sizeof(DIJOYSTATE2) ? ((DIJOYSTATE2*)data)->rgdwPOV : ((DIJOYSTATE*)data)->rgdwPOV;
        for (int i = 0; i < 4; i++) pov[i] = 0xFFFFFFFF;
    }
    if (block) {   // (sticks and triggers stay: the game keeps its axes; buttons and the D-pad / hats are released)
        memset(btn, 0, cb == sizeof(DIJOYSTATE2) ? 128 : 32);
        DWORD* pov = cb == sizeof(DIJOYSTATE2) ? ((DIJOYSTATE2*)data)->rgdwPOV : ((DIJOYSTATE*)data)->rgdwPOV;
        for (int i = 0; i < 4; i++) pov[i] = 0xFFFFFFFF;
        return;
    }
    // button numbers: Sony pads (VID 054C) 8 Create / 9 Options, everything else (Xbox / Steam Input / generic) 6 Back / 7 Start
    const bool sony = padVid(dev) == 0x054C;
    const int menu = sony ? 9 : 7, view = sony ? 8 : 6;
    if (mask & 0x10) btn[menu] = 0;
    if (mask & 0x20) btn[view] = 0;
    if (force & 0x10) btn[menu] = 0x80;
    if (force & 0x20) btn[view] = 0x80;
}

using StateFn = HRESULT(STDMETHODCALLTYPE*)(void*, DWORD, LPVOID);
using DataFn = HRESULT(STDMETHODCALLTYPE*)(void*, DWORD, LPDIDEVICEOBJECTDATA, LPDWORD, DWORD);
StateFn oStateA = nullptr, oStateW = nullptr;
DataFn oDataA = nullptr, oDataW = nullptr;

std::mutex g_mx;
std::unordered_map<void*, bool> g_isMouse;

// Device type, once per device (the A and W interfaces share the layout here).
bool isMouse(void* dev) {
    {
        std::lock_guard<std::mutex> lk(g_mx);
        auto it = g_isMouse.find(dev);
        if (it != g_isMouse.end()) return it->second;
    }
    DIDEVCAPS caps{};
    caps.dwSize = sizeof caps;
    const bool m = SUCCEEDED(((IDirectInputDevice8W*)dev)->GetCapabilities(&caps)) && GET_DIDEVICE_TYPE(caps.dwDevType) == DI8DEVTYPE_MOUSE;
    std::lock_guard<std::mutex> lk(g_mx);
    g_isMouse[dev] = m;
    return m;
}
bool block(void* dev) { return g_blocked && g_blocked() && isMouse(dev); }

bool captured(void* dev) { return g_capture && !(g_blocked && g_blocked()) && isMouse(dev); }
// diagnosis: which data formats the game's controllers use (once per device and size)
void noteFormat(void* dev, DWORD cb, const char* how) {
    static std::mutex mx; static std::unordered_map<void*, DWORD> seen;
    { std::lock_guard<std::mutex> lk(mx); auto it = seen.find(dev); if (it != seen.end() && it->second == cb) return; seen[dev] = cb; }
    if (isMouse(dev)) return;
    DIDEVCAPS caps{}; caps.dwSize = sizeof caps; ((IDirectInputDevice8W*)dev)->GetCapabilities(&caps);
    logf("dimouse: device type %u reads %s, size %u (standard pad sizes %u / %u)", (unsigned)GET_DIDEVICE_TYPE(caps.dwDevType), how, (unsigned)cb, (unsigned)sizeof(DIJOYSTATE), (unsigned)sizeof(DIJOYSTATE2));
}
unsigned long long g_nCalls = 0;   // (the game's DirectInput reads that pass here - for the sampling profile, src/prof.h)
HRESULT state(StateFn orig, void* dev, DWORD cb, LPVOID data) {
    ++g_nCalls;
    const HRESULT r = orig(dev, cb, data);
    if (SUCCEEDED(r) && cb != 256) noteFormat(dev, cb, "state");
    if (g_padDiag) {   // (diagnosis: which reads arrive here at all - counted, one line every 10 s, a few per session)
        static std::atomic<long> n256{0}, nOther{0}; static std::atomic<DWORD> t0{0}; static int lines = 0;
        if (cb == 256) n256++; else nOther++;
        const DWORD now = GetTickCount(); if (!t0) t0 = now;
        if (now - t0 > 10000 && lines < 6) { lines++; logf("dimouse: reads in 10 s - keyboard %ld, other %ld", n256.exchange(0), nOther.exchange(0)); t0 = now; }
    }
    const bool rawEsc = SUCCEEDED(r) && cb == 256 && data && (((const BYTE*)data)[DIK_ESCAPE] & 0x80) != 0;
    if (SUCCEEDED(r) && cb == 256 && data && g_keyBlock) memset(data, 0, 256);
    if (SUCCEEDED(r) && cb == 256 && data) { const int km = g_keyMask; if (km > 0 && km < 256) ((BYTE*)data)[km] = 0; const int k2 = g_keyMask2; if (k2 > 0 && k2 < 256) ((BYTE*)data)[k2] = 0; }
    if (SUCCEEDED(r) && cb == 256 && data && (g_escMask || g_escForce)) {   // the keyboard: Esc held back / pressed for the game (player view by holding Esc)
        if (g_escForce) ((BYTE*)data)[DIK_ESCAPE] = 0x80; else ((BYTE*)data)[DIK_ESCAPE] = 0;
    }
    if (SUCCEEDED(r) && cb == 256 && data && g_padDiag) {   // (diagnosis: the game's keyboard Esc - e.g. Steam Input turns Options into Esc)
        static bool was = false, wasRaw = false; static int n = 0; const bool esc = (((const BYTE*)data)[DIK_ESCAPE] & 0x80) != 0;
        if (esc != was || rawEsc != wasRaw) { was = esc; wasRaw = rawEsc; if (++n <= 40) logf("dimouse: keyboard Esc - pressed %d, the game reads %d (held back %d, pressed for it %d)", (int)rawEsc, (int)esc, (int)g_escMask.load(), (int)g_escForce.load()); }
    }
    if (SUCCEEDED(r) && data && (cb == sizeof(DIJOYSTATE) || cb == sizeof(DIJOYSTATE2))) { padFilter(dev, cb, data); return r; }   // (a controller)
    if (SUCCEEDED(r) && data && cb >= sizeof(DIMOUSESTATE) && captured(dev)) {
        const DIMOUSESTATE* m = (const DIMOUSESTATE*)data;
        int b = 0;
        for (int i = 0; i < 4; ++i) if (m->rgbButtons[i] & 0x80) b |= 1 << i;
        g_buttons = b;
        if ((b & 3) == 3) g_zy += m->lY;
        else if (b) { g_dx += m->lX; g_dy += m->lY; }
        g_dz += m->lZ;
        memset(data, 0, cb);
        return r;
    }
    if (SUCCEEDED(r) && data && block(dev)) memset(data, 0, cb);   // no motion, no wheel, no buttons
    return r;
}
// A controller of the game (not the mouse, not the keyboard) - its buffered events are filtered like its state (padFilter):
// a short tap is a press AND a release in the event list, the game's menu read them after "assign a control" closed and switched
// the tab (LB / RB tapped -> next tab; held -> fine)
bool isPad(void* dev) {
    static std::unordered_map<void*, bool> pads; static std::mutex mx;
    { std::lock_guard<std::mutex> lk(mx); auto it = pads.find(dev); if (it != pads.end()) return it->second; }
    DIDEVCAPS caps{}; caps.dwSize = sizeof caps; bool p = false;
    if (SUCCEEDED(((IDirectInputDevice8W*)dev)->GetCapabilities(&caps))) {
        const DWORD t = GET_DIDEVICE_TYPE(caps.dwDevType);
        p = t == DI8DEVTYPE_JOYSTICK || t == DI8DEVTYPE_GAMEPAD || t == DI8DEVTYPE_DRIVING || t == DI8DEVTYPE_FLIGHT || t == DI8DEVTYPE_1STPERSON || t == DI8DEVTYPE_SUPPLEMENTAL;
    }
    std::lock_guard<std::mutex> lk(mx); pads[dev] = p; return p;
}
void padEvents(void* dev, DWORD cbObj, LPDIDEVICEOBJECTDATA rg, LPDWORD inOut, DWORD cap) {
    const unsigned mask = g_padPass ? 0u : (unsigned)g_padMask;
    const bool block = g_padBlock, armed = g_bindArmed, nav = g_padBlockNav;
    if (!(mask || block || armed || g_bindBlock || nav) || (g_own && g_own(dev)) || !isPad(dev)) return;
    const bool sony = padVid(dev) == 0x054C;
    const DWORD menuOfs = 48 + (sony ? 9 : 7), viewOfs = 48 + (sony ? 8 : 6);   // rgbButtons start at 48 (DIJOYSTATE / DIJOYSTATE2), hats at 32
    static std::unordered_map<void*, std::unordered_map<DWORD, bool>> held;   // buttons / hats down per device (from the events)
    auto& down = held[dev];
    DWORD out = 0;
    for (DWORD i = 0; i < *inOut; ++i) {
        char* e = (char*)rg + (size_t)i * cbObj;
        const DIDEVICEOBJECTDATA& d = *(const DIDEVICEOBJECTDATA*)e;
        const bool btn = d.dwOfs >= 48 && d.dwOfs < 48 + 128, hat = d.dwOfs >= 32 && d.dwOfs < 48;
        const bool isDown = (btn && (d.dwData & 0x80)) || (hat && LOWORD(d.dwData) != 0xFFFF);
        if (btn || hat) { if (isDown) down[d.dwOfs] = true; else down.erase(d.dwOfs); }
        bool drop = false;
        if ((btn || hat) && g_bindBlock) { drop = true; if (down.empty()) g_bindBlock = false; }   // (everything released: free again)
        else if ((btn || hat) && block) drop = true;
        else if (hat && nav) drop = true;
        else if (btn && nav && d.dwOfs != menuOfs && d.dwOfs != viewOfs) drop = true;
        else if (btn && armed && (d.dwOfs == menuOfs || d.dwOfs == viewOfs)) drop = true;   // (cancel combination: never assigned)
        else if ((btn || hat) && armed) {   // the first press is the one that is assigned - everything after it is held back
            if ((btn && (d.dwData & 0x80)) || (hat && LOWORD(d.dwData) != 0xFFFF)) g_bindBlock = true; else drop = true;
        }
        else if (btn && (((mask & 0x10) && d.dwOfs == menuOfs) || ((mask & 0x20) && d.dwOfs == viewOfs))) drop = true;
        if (drop) continue;
        if (out != i) memmove((char*)rg + (size_t)out * cbObj, e, cbObj);
        out++;
    }
    if (armed && !g_bindBlock) {   // Select / Start released alone: the game gets the press + release now (the real ones were held back)
        const unsigned tap = g_bindTap.exchange(0);
        for (int k = 0; k < 2; k++) {
            const unsigned bit = k ? 0x20u : 0x10u;
            if (!(tap & bit) || out + 2 > cap) continue;
            const DWORD ofs = k ? viewOfs : menuOfs;
            for (int down = 1; down >= 0; down--) {
                char* e = (char*)rg + (size_t)out * cbObj; memset(e, 0, cbObj);
                DWORD* w = (DWORD*)e; w[0] = ofs; w[1] = down ? 0x80 : 0; w[2] = GetTickCount(); w[3] = 0;
                out++;
            }
            g_bindBlock = true;   // (the assignment: everything after it is held back until released - like a real press)
        }
    }
    *inOut = out;
}

HRESULT buffered(DataFn orig, void* dev, DWORD cbObj, LPDIDEVICEOBJECTDATA rg, LPDWORD inOut, DWORD flags) {
    ++g_nCalls;
    const DWORD cap = inOut ? *inOut : 0;
    const HRESULT r = orig(dev, cbObj, rg, inOut, flags);
    if (SUCCEEDED(r) && inOut && rg && *inOut) noteFormat(dev, 100000 + cbObj, "events (100000 + object size)");
    if (SUCCEEDED(r) && inOut && rg && *inOut && !(flags & DIGDD_PEEK) && g_keyBlock && !isMouse(dev) && !isPad(dev)) { *inOut = 0; return r; }   // (no key at all)
    if (SUCCEEDED(r) && inOut && rg && *inOut && !(flags & DIGDD_PEEK) && (g_keyMask > 0 || g_keyMask2 > 0) && !isMouse(dev) && !isPad(dev)) {   // (keyboard events: not the masked keys)
        const DWORD km = (DWORD)g_keyMask.load(), k2 = (DWORD)g_keyMask2.load(); DWORD out = 0;
        for (DWORD i = 0; i < *inOut; ++i) {
            char* e = (char*)rg + (size_t)i * cbObj;
            if (((DIDEVICEOBJECTDATA*)e)->dwOfs == km || (k2 && ((DIDEVICEOBJECTDATA*)e)->dwOfs == k2)) continue;
            if (out != i) memmove((char*)rg + (size_t)out * cbObj, e, cbObj);
            out++;
        }
        *inOut = out;
    }
    if (SUCCEEDED(r) && inOut && rg && *inOut && !(flags & DIGDD_PEEK) && g_escMask && !isMouse(dev) && !isPad(dev)) {   // (keyboard events: no Esc either)
        DWORD out = 0;
        for (DWORD i = 0; i < *inOut; ++i) {
            char* e = (char*)rg + (size_t)i * cbObj;
            if (((DIDEVICEOBJECTDATA*)e)->dwOfs == DIK_ESCAPE) continue;
            if (out != i) memmove((char*)rg + (size_t)out * cbObj, e, cbObj);
            out++;
        }
        *inOut = out;
    }
    if (SUCCEEDED(r) && inOut && rg && !(flags & DIGDD_PEEK) && (*inOut || g_bindTap.load()) && !isMouse(dev)) { padEvents(dev, cbObj, rg, inOut, cap); return r; }
    if (SUCCEEDED(r) && inOut && !(flags & DIGDD_PEEK) && rg && captured(dev)) {
        for (DWORD i = 0; i < *inOut; ++i) {
            const DIDEVICEOBJECTDATA& e = *(const DIDEVICEOBJECTDATA*)((const char*)rg + (size_t)i * cbObj);
            if (e.dwOfs >= DIMOFS_BUTTON0 && e.dwOfs <= DIMOFS_BUTTON3) {
                const int bit = 1 << (e.dwOfs - DIMOFS_BUTTON0);
                g_buttons = (e.dwData & 0x80) ? (g_buttons | bit) : (g_buttons & ~bit);
            } else if (e.dwOfs == DIMOFS_X) { if (g_buttons && (g_buttons & 3) != 3) g_dx += (LONG)e.dwData; }
            else if (e.dwOfs == DIMOFS_Y) { if ((g_buttons & 3) == 3) g_zy += (LONG)e.dwData; else if (g_buttons) g_dy += (LONG)e.dwData; }
            else if (e.dwOfs == DIMOFS_Z) g_dz += (LONG)e.dwData;
        }
        *inOut = 0;   // (the game's camera gets nothing)
        return r;
    }
    if (SUCCEEDED(r) && inOut && isMouse(dev)) {
        // A PEEK must neither expose HTML input nor leave an all-HTML prefix
        // at the front forever (a game may consume only when its peek is nonzero).
        if(block(dev)) {
            if((flags&DIGDD_PEEK) && *inOut) { DWORD drop=*inOut;orig(dev,cbObj,nullptr,&drop,0); }
            *inOut=0;return r;
        }
        if(rg && cbObj>=offsetof(DIDEVICEOBJECTDATA,dwTimeStamp)+sizeof(DWORD)) {
            auto filtered=mouseui::filterEvents(rg,*inOut,cbObj,offsetof(DIDEVICEOBJECTDATA,dwTimeStamp),mouseui::ownership);
            if((flags&DIGDD_PEEK) && filtered.prefix) { DWORD drop=filtered.prefix;orig(dev,cbObj,nullptr,&drop,0); }
            *inOut=filtered.count;
        }
    }
    return r;
}
HRESULT STDMETHODCALLTYPE hStateA(void* d, DWORD cb, LPVOID p) { return state(oStateA, d, cb, p); }
HRESULT STDMETHODCALLTYPE hStateW(void* d, DWORD cb, LPVOID p) { return state(oStateW, d, cb, p); }
HRESULT STDMETHODCALLTYPE hDataA(void* d, DWORD c, LPDIDEVICEOBJECTDATA rg, LPDWORD n, DWORD f) { return buffered(oDataA, d, c, rg, n, f); }
HRESULT STDMETHODCALLTYPE hDataW(void* d, DWORD c, LPDIDEVICEOBJECTDATA rg, LPDWORD n, DWORD f) { return buffered(oDataW, d, c, rg, n, f); }
// The game's own devices may have functions of their own: the Steam overlay puts a stand-in in front of every device, one per device
// type (measured 2026-12-09: the keyboard's GetDeviceState was not the mouse's - Esc and the controllers passed the filter in the
// Steam version). Up to 6 more functions per kind, hooked once the game's devices are found (hookGameDevices).
StateFn oStateX[6] = {}; DataFn oDataX[6] = {};
template <int I> HRESULT STDMETHODCALLTYPE hStateX(void* d, DWORD cb, LPVOID p) { return state(oStateX[I], d, cb, p); }
template <int I> HRESULT STDMETHODCALLTYPE hDataX(void* d, DWORD c, LPDIDEVICEOBJECTDATA rg, LPDWORD n, DWORD f) { return buffered(oDataX[I], d, c, rg, n, f); }
void* const kStateX[6] = { (void*)&hStateX<0>, (void*)&hStateX<1>, (void*)&hStateX<2>, (void*)&hStateX<3>, (void*)&hStateX<4>, (void*)&hStateX<5> };
void* const kDataX[6] = { (void*)&hDataX<0>, (void*)&hDataX<1>, (void*)&hDataX<2>, (void*)&hDataX<3>, (void*)&hDataX<4>, (void*)&hDataX<5> };
int nStateX = 0, nDataX = 0;

// Hooks the device's GetDeviceState / GetDeviceData (vtable slots 9 / 10).
template <class Dev>
int hookDevice(Dev* dev, void* hs, StateFn* os, void* hd, DataFn* od) {
    void** vt = *(void***)dev;
    int ok = 0;
    const unsigned char* p9 = (const unsigned char*)vt[9]; const unsigned char* p10 = (const unsigned char*)vt[10];
    HMODULE m9 = nullptr, m10 = nullptr; char n9[64] = "?", n10[64] = "?";
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)p9, &m9); if (m9) GetModuleFileNameA(m9, n9, sizeof n9);
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)p10, &m10); if (m10) GetModuleFileNameA(m10, n10, sizeof n10);
    MH_STATUS s = MH_CreateHook(vt[9], hs, (void**)os);
    MH_STATUS e = s == MH_OK ? MH_EnableHook(vt[9]) : s;
    if (e == MH_OK) ++ok;
    MH_STATUS s2 = MH_CreateHook(vt[10], hd, (void**)od);
    MH_STATUS e2 = s2 == MH_OK ? MH_EnableHook(vt[10]) : s2;
    if (e2 == MH_OK) ++ok;
    logf("dimouse: device functions %p (%s, %02x %02x %02x %02x %02x) -> %d, %p (%s, %02x %02x %02x %02x %02x) -> %d", (void*)p9, strrchr(n9, 92) ? strrchr(n9, 92) + 1 : n9, p9[0], p9[1], p9[2], p9[3], p9[4], (int)e,
         (void*)p10, strrchr(n10, 92) ? strrchr(n10, 92) + 1 : n10, p10[0], p10[1], p10[2], p10[3], p10[4], (int)e2);
    return ok;
}

}  // namespace

// The plugin drives the camera itself: the game gets no mouse; take() hands over the drag / wheel.
void setCapture(bool on) { if (g_capture.exchange(on) != on) { g_dx = g_dy = g_dz = g_zy = 0; if (!on) g_buttons = 0; } }
// the right stick (bike selection): fed in like a drag / wheel turn, only while captured (turning around a part)
void inject(long dx, long dy, long wheel) { if (g_capture) { g_dx += dx; g_dy += dy; g_dz += wheel; } }
void take(long& dx, long& dy, long& wheel, long& zoomDy) {
    dx = g_dx.exchange(0); dy = g_dy.exchange(0); wheel = g_dz.exchange(0); zoomDy = g_zy.exchange(0);
}

void padMask(unsigned bits) { g_padMask = bits; }
void padDiag(bool on) { g_padDiag = on; }
// The game's own DirectInput devices: pointers in the game's data to objects whose function table points into dinput8.dll or the Steam
// overlay. Their GetDeviceState / GetDeviceData are hooked as well when they are other functions than the ones hooked already (the
// Steam overlay's stand-ins). Looked for until the keyboard is found (the game creates its devices at its start), at most 20 times.
static std::atomic<bool> g_noDeviceScan{false};
void noDeviceScan(bool on) { g_noDeviceScan = on; }   // set at start when a replacement OpenGL is loaded
void hookGameDevices(uintptr_t exeBase) {
    static int tries = 0; static bool keyboard = false;
    // With a replacement OpenGL (Dirtworks RTX) the game's input goes through that mod's own shield, and the game's data holds stale device
    // pointers after a track load: QueryInterface on such an object counts a reference in freed memory (heap corruption, crash 0xC0000374 in
    // QueryInterface from here, 2026-12-17 and 2026-12-25). No scan then.
    if (keyboard || !exeBase || tries >= 20 || g_noDeviceScan) return;
    tries++;
    HMODULE di = GetModuleHandleA("dinput8.dll"), so = GetModuleHandleA("gameoverlayrenderer64.dll");
    auto inMod = [](HMODULE m, const void* p) { if (!m) return false; MEMORY_BASIC_INFORMATION mi; return VirtualQuery(p, &mi, sizeof mi) && mi.AllocationBase == (void*)m; };
    auto readable = [](const void* p, size_t n) { MEMORY_BASIC_INFORMATION mi; return p && VirtualQuery(p, &mi, sizeof mi) && mi.State == MEM_COMMIT && !(mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) && (uintptr_t)p + n <= (uintptr_t)mi.BaseAddress + mi.RegionSize; };
    auto* dos = (IMAGE_DOS_HEADER*)exeBase; auto* nt = (IMAGE_NT_HEADERS64*)(exeBase + dos->e_lfanew); auto* sec = IMAGE_FIRST_SECTION(nt);
    static std::unordered_map<void*, int> hooked;   // function -> 1 (ours, or tried)
    int found = 0;
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        if (!(sec[i].Characteristics & IMAGE_SCN_MEM_WRITE)) continue;
        for (uintptr_t a = exeBase + sec[i].VirtualAddress, e = a + sec[i].Misc.VirtualSize; a + 8 <= e && found < 12; a += 8) {
            void* obj = *(void**)a; if (!readable(obj, 8)) continue;
            void** vt = *(void***)obj; if (!readable(vt, 8 * 12)) continue;
            if (!(inMod(di, vt[9]) || inMod(so, vt[9])) || !(inMod(di, vt[10]) || inMod(so, vt[10]))) continue;
            // only real input devices: the DirectInput object itself also has its table in dinput8.dll (calling a device function on
            // it crashed the game - 2026-12-09, standalone) - asked through COM first, which every one of these objects answers
            IDirectInputDevice8A* dev = nullptr;
            if (FAILED(((IUnknown*)obj)->QueryInterface(IID_IDirectInputDevice8A, (void**)&dev)) || !dev) {
                if (FAILED(((IUnknown*)obj)->QueryInterface(IID_IDirectInputDevice8W, (void**)&dev)) || !dev) continue;
            }
            found++;
            DIDEVCAPS caps{}; caps.dwSize = sizeof caps;
            const HRESULT hc = dev->GetCapabilities(&caps); dev->Release();
            if (FAILED(hc)) continue;
            const unsigned type = GET_DIDEVICE_TYPE(caps.dwDevType);
            if (type == DI8DEVTYPE_KEYBOARD) keyboard = true;
            int add = 0;
            if (!hooked.count(vt[9])) {
                hooked[vt[9]] = 1;
                if (nStateX < 6 && MH_CreateHook(vt[9], kStateX[nStateX], (void**)&oStateX[nStateX]) == MH_OK && MH_EnableHook(vt[9]) == MH_OK) { nStateX++; add++; }
            }
            if (!hooked.count(vt[10])) {
                hooked[vt[10]] = 1;
                if (nDataX < 6 && MH_CreateHook(vt[10], kDataX[nDataX], (void**)&oDataX[nDataX]) == MH_OK && MH_EnableHook(vt[10]) == MH_OK) { nDataX++; add++; }
            }
            if (add) logf("dimouse: the game's device type %u (%s) - %d more function(s) hooked", type, inMod(so, vt[9]) ? "behind the Steam overlay" : "dinput8", add);
        }
    }
    if (keyboard) logf("dimouse: the game's devices checked (%d more functions hooked in all)", nStateX + nDataX);
}
void escMask(bool on) { g_escMask = on; }
void escForce(bool on) { g_escForce = on; }
void keyBlock(bool on) { g_keyBlock = on; }
void keyMask(int dik) { g_keyMask = dik; }
void keyMask2(int dik) { g_keyMask2 = dik; }
unsigned long long calls() { return g_nCalls; }
void padPass(bool on) { g_padPass = on; }
std::atomic<bool> g_blockOsk{false}, g_blockView{false};
void padBindArm(bool on) { g_bindArmed = on; }
void padBindForce(unsigned bits) { if (bits && !g_bindForce) g_bindTap = bits; if (!bits) g_bindTap = 0; g_bindForce = bits; }
void padBlock(bool on) { g_blockOsk = on; g_padBlock = g_blockOsk || g_blockView; }       // on-screen keyboard
void padBlockView(bool on) { g_blockView = on; g_padBlock = g_blockOsk || g_blockView; }  // player view (TAB) open
void padBlockNav(bool on) { g_padBlockNav = on; }   // quick chat / pause menu on the track: our menu takes the D-pad and the face buttons
void padForce(unsigned bits) { g_padForce = bits; }
void setOwnDevices(bool (*own)(void*)) { g_own = own; }

// MinHook must be initialised. blocked(): the UI owns the mouse right now.
void install(bool (*blocked)()) {
    g_blocked = blocked;
    HMODULE m = LoadLibraryA("dinput8.dll");
    using CreateFn = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);
    auto create = m ? (CreateFn)GetProcAddress(m, "DirectInput8Create") : nullptr;
    if (!create) { logf("dimouse: no DirectInput"); return; }
    int ok = 0;
    IDirectInput8W* w = nullptr;
    if (SUCCEEDED(create(GetModuleHandleA(nullptr), DIRECTINPUT_VERSION, IID_IDirectInput8W, (void**)&w, nullptr))) {
        IDirectInputDevice8W* d = nullptr;
        if (SUCCEEDED(w->CreateDevice(GUID_SysMouse, &d, nullptr))) { ok += hookDevice(d, (void*)hStateW, &oStateW, (void*)hDataW, &oDataW); d->Release(); }
        w->Release();
    }
    IDirectInput8A* a = nullptr;
    if (SUCCEEDED(create(GetModuleHandleA(nullptr), DIRECTINPUT_VERSION, IID_IDirectInput8A, (void**)&a, nullptr))) {
        IDirectInputDevice8A* d = nullptr;
        if (SUCCEEDED(a->CreateDevice(GUID_SysMouse, &d, nullptr))) { ok += hookDevice(d, (void*)hStateA, &oStateA, (void*)hDataA, &oDataA); d->Release(); }
        a->Release();
    }
    logf("dimouse: %d DirectInput mouse hooks", ok);
}

}  // namespace dimouse
