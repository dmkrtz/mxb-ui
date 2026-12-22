// Menu navigation with controllers that have no XInput (PlayStation 4/5, many generic pads): read through DirectInput
// (as the game itself does) and translated into the same bits as an Xbox pad, so nav.js needs no changes.
// XInput pads are skipped here (they come through XInput - otherwise every press would arrive twice).
// Non-exclusive, background access: the game's own (exclusive) use of the pad is not disturbed.
// Devices are enumerated at start and after WM_DEVICECHANGE only (enumeration takes milliseconds).
#pragma once
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <set>
#include <map>

namespace dipad {

struct Dev { IDirectInputDevice8W* d; WORD vid, pid; std::wstring name; };
static IDirectInput8W* g_di = nullptr;
static std::vector<Dev> g_devs;
static bool g_rescan = true, g_failed = false;
static WORD g_lastVid = 0, g_lastPid = 0;   // VID / PID of the DirectInput pad that was pressed last
static WORD g_sonyPid = 0;      // PID of a connected Sony controller (PS4: 05C4 / 09CC / 0BA0, PS5: 0CE6 / 0DF2)
static bool g_sony = false;     // a Sony controller is connected (raw HID, VID 054C) - also when Steam Input / DS4Windows shows it as an Xbox pad
static HWND g_wnd = nullptr;

// PS4 controller (DualShock 4) by product id - everything else from Sony counts as PS5 (DualSense / Edge)
static bool IsPs4(WORD pid) { return pid == 0x05C4 || pid == 0x09CC || pid == 0x0BA0; }
// is any Sony HID device (DS4 / DualSense) connected?
static bool SonyPresent() {
    g_sonyPid = 0;
    UINT n = 0;
    if (GetRawInputDeviceList(nullptr, &n, sizeof(RAWINPUTDEVICELIST)) != 0 || !n) return false;
    std::vector<RAWINPUTDEVICELIST> l(n);
    if (GetRawInputDeviceList(l.data(), &n, sizeof(RAWINPUTDEVICELIST)) == (UINT)-1) return false;
    for (UINT i = 0; i < n; i++) {
        if (l[i].dwType != RIM_TYPEHID) continue;
        wchar_t name[512]; UINT sz = 512;
        if (GetRawInputDeviceInfoW(l[i].hDevice, RIDI_DEVICENAME, name, &sz) == (UINT)-1) continue;
        std::wstring s = name; for (auto& c : s) c = towupper(c);
        if (s.find(L"VID_054C") != std::wstring::npos) { const size_t p = s.find(L"PID_"); g_sonyPid = p != std::wstring::npos ? (WORD)wcstoul(s.c_str() + p + 4, nullptr, 16) : 0; return true; }
    }
    return false;
}
// VID/PID of XInput devices (raw input names contain "IG_")
static std::set<DWORD> XInputIds() {
    std::set<DWORD> ids;
    UINT n = 0;
    if (GetRawInputDeviceList(nullptr, &n, sizeof(RAWINPUTDEVICELIST)) != 0 || !n) return ids;
    std::vector<RAWINPUTDEVICELIST> l(n);
    if (GetRawInputDeviceList(l.data(), &n, sizeof(RAWINPUTDEVICELIST)) == (UINT)-1) return ids;
    for (UINT i = 0; i < n; i++) {
        if (l[i].dwType != RIM_TYPEHID) continue;
        wchar_t name[512]; UINT sz = 512;
        if (GetRawInputDeviceInfoW(l[i].hDevice, RIDI_DEVICENAME, name, &sz) == (UINT)-1) continue;
        std::wstring s = name; for (auto& c : s) c = towupper(c);
        if (s.find(L"IG_") == std::wstring::npos) continue;
        size_t v = s.find(L"VID_"), p = s.find(L"PID_");
        if (v == std::wstring::npos || p == std::wstring::npos) continue;
        ids.insert(MAKELONG(wcstoul(s.c_str() + v + 4, nullptr, 16), wcstoul(s.c_str() + p + 4, nullptr, 16)));
    }
    return ids;
}

static bool IsOwn(void* p) { for (auto& d : g_devs) if ((void*)d.d == p) return true; return false; }   // (dimouse: real state for these)
static void Release() {
    for (auto& d : g_devs) { d.d->Unacquire(); d.d->Release(); }
    g_devs.clear();
}

static BOOL CALLBACK EnumCb(LPCDIDEVICEINSTANCEW inst, LPVOID ctx) {
    auto* xin = (std::set<DWORD>*)ctx;
    WORD vid = LOWORD(inst->guidProduct.Data1), pid = HIWORD(inst->guidProduct.Data1);
    if (xin->count(MAKELONG(vid, pid))) return DIENUM_CONTINUE;   // an Xbox pad: XInput reads it
    IDirectInputDevice8W* d = nullptr;
    if (FAILED(g_di->CreateDevice(inst->guidInstance, &d, nullptr)) || !d) return DIENUM_CONTINUE;
    if (FAILED(d->SetDataFormat(&c_dfDIJoystick2)) ||
        FAILED(d->SetCooperativeLevel(g_wnd, DISCL_BACKGROUND | DISCL_NONEXCLUSIVE))) { d->Release(); return DIENUM_CONTINUE; }
    d->Acquire();
    g_devs.push_back({ d, vid, pid, inst->tszProductName });
    Log("Gamepad (DirectInput): %s, VID %04X PID %04X%s", W2U(inst->tszProductName).c_str(), vid, pid, vid == 0x054C ? " - PlayStation layout" : "");
    return g_devs.size() < 4 ? DIENUM_CONTINUE : DIENUM_STOP;
}

static void Scan(HWND wnd) {
    g_rescan = false;
    if (!g_di && !g_failed) {
        if (FAILED(DirectInput8Create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, IID_IDirectInput8W, (void**)&g_di, nullptr)) || !g_di) {
            g_failed = true; Log("Gamepad: DirectInput not available"); return;
        }
    }
    if (!g_di) return;
    Release();
    g_wnd = wnd;
    std::set<DWORD> xin = XInputIds();
    g_sony = SonyPresent();
    g_di->EnumDevices(DI8DEVCLASS_GAMECTRL, EnumCb, &xin, DIEDFL_ATTACHEDONLY);
}

// one device -> Xbox bits (nav.js: 0x1 up 0x2 down 0x4 left 0x8 right 0x10 Start 0x20 View 0x100 LB 0x200 RB
// 0x1000 A 0x2000 B 0x4000 X 0x8000 Y, 0x10000.. left stick up/down/left/right, 0x100000/0x200000 LT/RT)
static float g_rx = 0, g_ry = 0;   // right stick of the last poll, -1..1 (up +), the strongest of all pads
static DWORD Bits(const Dev& dv, const DIJOYSTATE2& s) {
    DWORD b = 0;
    auto btn = [&](int i) { return i < 128 && (s.rgbButtons[i] & 0x80); };
    if (dv.vid == 0x054C) {   // Sony DS4 / DualSense: 0 square 1 cross 2 circle 3 triangle 4 L1 5 R1 6 L2 7 R2 8 share 9 options
        if (btn(1)) b |= 0x1000; if (btn(2)) b |= 0x2000; if (btn(0)) b |= 0x4000; if (btn(3)) b |= 0x8000;
        if (btn(4)) b |= 0x100; if (btn(5)) b |= 0x200; if (btn(6)) b |= 0x100000; if (btn(7)) b |= 0x200000;
        if (btn(8)) b |= 0x20; if (btn(9)) b |= 0x10;
        if (btn(10)) b |= 0x40; if (btn(11)) b |= 0x80;   // L3 / R3
        if (btn(12)) b |= 0x400;                          // PS button (= Xbox guide)
    } else {                  // generic: the most common order (A B X Y LB RB View Start)
        if (btn(0)) b |= 0x1000; if (btn(1)) b |= 0x2000; if (btn(2)) b |= 0x4000; if (btn(3)) b |= 0x8000;
        if (btn(4)) b |= 0x100; if (btn(5)) b |= 0x200; if (btn(6)) b |= 0x20; if (btn(7)) b |= 0x10;
        if (btn(8)) b |= 0x40; if (btn(9)) b |= 0x80;   // L3 / R3
    }
    DWORD pov = s.rgdwPOV[0];
    if (LOWORD(pov) != 0xFFFF) {   // hat in hundredths of a degree, 0 = up, clockwise
        if (pov >= 31500 || pov <= 4500) b |= 0x1;
        if (pov >= 4500 && pov <= 13500) b |= 0x8;
        if (pov >= 13500 && pov <= 22500) b |= 0x2;
        if (pov >= 22500 && pov <= 31500) b |= 0x4;
    }
    // left stick: DirectInput default range 0..65535, centre 32767
    // (left stick: no menu navigation)
    // right stick: PlayStation pads report it as Z / Rz, most other pads as Rx / Ry (same bits as XInput above)
    const LONG rx = dv.vid == 0x054C ? s.lZ : s.lRx, ry = dv.vid == 0x054C ? s.lRz : s.lRy;
    // (hysteresis per device: on at < 12000 / > 53500, off again only at > 17000 / < 48500 - a drifting stick must not flicker or stay on)
    static std::map<const Dev*, DWORD> sticks;
    DWORD& o = sticks[&dv]; DWORD n = 0;
    if (ry < ((o & 0x400000) ? 17000 : 12000)) n |= 0x400000; if (ry > ((o & 0x800000) ? 48500 : 53500)) n |= 0x800000;
    if (rx < ((o & 0x1000000) ? 17000 : 12000)) n |= 0x1000000; if (rx > ((o & 0x2000000) ? 48500 : 53500)) n |= 0x2000000;
    o = n; b |= n;
    const float fx = (rx - 32767) / 32767.f, fy = (32767 - ry) / 32767.f;
    if (std::fabs(fx) > std::fabs(g_rx)) g_rx = fx;
    if (std::fabs(fy) > std::fabs(g_ry)) g_ry = fy;
    return b;
}

static DWORD Poll(HWND wnd) {
    if (g_rescan || g_padRescan || wnd != g_wnd) { g_padRescan = false; Scan(wnd); }
    DWORD bits = 0;
    g_rx = g_ry = 0;
    for (auto& dv : g_devs) {
        DIJOYSTATE2 s;
        dv.d->Poll();
        HRESULT hr = dv.d->GetDeviceState(sizeof s, &s);
        if (hr == DIERR_INPUTLOST || hr == DIERR_NOTACQUIRED) { dv.d->Acquire(); continue; }
        if (FAILED(hr)) continue;
        { const DWORD b1 = Bits(dv, s); if (b1) { g_lastVid = dv.vid; g_lastPid = dv.pid; } bits |= b1; }
    }
    return bits;
}

static void Shutdown() { Release(); if (g_di) { g_di->Release(); g_di = nullptr; } g_rescan = true; }

}   // namespace dipad
