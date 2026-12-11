// Test screen: creates / removes the root device of the virtual display driver (VirtualDrivers/Virtual-Display-Driver,
// MIT, signed by SignPath Foundation) - what "devcon install <inf> Root\MttVDD" does.
//   vdd.exe install <path\MttVDD.inf>     vdd.exe remove     vdd.exe status
#include <windows.h>
#include <setupapi.h>
#include <newdev.h>
#include <cstdio>
#include <cwchar>
static const wchar_t* kHwId = L"Root\\MttVDD";
static const GUID kDisplay = { 0x4d36e968, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };

static int ForEach(bool remove) {
    HDEVINFO s = SetupDiGetClassDevsW(&kDisplay, nullptr, nullptr, 0);
    if (s == INVALID_HANDLE_VALUE) return 0;
    SP_DEVINFO_DATA d = { sizeof d }; int n = 0;
    for (DWORD i = 0; SetupDiEnumDeviceInfo(s, i, &d); i++) {
        wchar_t ids[512] = {}; DWORD t;
        if (!SetupDiGetDeviceRegistryPropertyW(s, &d, SPDRP_HARDWAREID, &t, (BYTE*)ids, sizeof ids - 4, nullptr)) continue;
        if (_wcsicmp(ids, kHwId) != 0) continue;
        n++;
        if (remove) { BOOL r = SetupDiCallClassInstaller(DIF_REMOVE, s, &d); printf("removed device: %d (%lu)\n", r, r ? 0 : GetLastError()); }
    }
    SetupDiDestroyDeviceInfoList(s);
    return n;
}
int wmain(int argc, wchar_t** argv) {
    if (argc < 2) { puts("vdd install <inf> | remove | status"); return 1; }
    if (!wcscmp(argv[1], L"status")) { printf("devices: %d\n", ForEach(false)); return 0; }
    if (!wcscmp(argv[1], L"remove")) { printf("devices: %d\n", ForEach(true)); return 0; }
    if (wcscmp(argv[1], L"install") || argc < 3) return 1;
    if (ForEach(false) == 0) {
        HDEVINFO s = SetupDiCreateDeviceInfoList(&kDisplay, nullptr);
        SP_DEVINFO_DATA d = { sizeof d };
        if (!SetupDiCreateDeviceInfoW(s, L"Display", &kDisplay, nullptr, nullptr, DICD_GENERATE_ID, &d)) { printf("create: %lu\n", GetLastError()); return 2; }
        wchar_t hw[64] = {}; wcscpy(hw, kHwId);   // REG_MULTI_SZ: id + two terminators
        if (!SetupDiSetDeviceRegistryPropertyW(s, &d, SPDRP_HARDWAREID, (BYTE*)hw, (DWORD)((wcslen(hw) + 2) * sizeof(wchar_t)))) { printf("hwid: %lu\n", GetLastError()); return 2; }
        if (!SetupDiCallClassInstaller(DIF_REGISTERDEVICE, s, &d)) { printf("register: %lu\n", GetLastError()); return 2; }
        SetupDiDestroyDeviceInfoList(s);
        puts("device node created");
    }
    BOOL reboot = FALSE;
    if (!UpdateDriverForPlugAndPlayDevicesW(nullptr, kHwId, argv[2], INSTALLFLAG_FORCE, &reboot)) { printf("driver install: %lu (0x%lx)\n", GetLastError(), GetLastError()); return 3; }
    printf("driver installed, reboot needed: %d\n", reboot);
    return 0;
}
