// Virtual Xbox 360 controller for tests (needs the ViGEmBus driver; client: official nefarius/ViGEmClient source,
// compiled in). Plugs in a pad, plays a sequence of presses, unplugs it (serve:<file>: stays plugged in, presses from the file).
//   padtool.exe [plug:ms] A:120 wait:500 DOWN:120 LB+RB:200 LT:300 LSX:-32767:400 ...
//   name[:ms]    press buttons (joined with +) for ms (default 120), then 150 ms released
//   LT / RT      trigger fully pressed;  LSX:v / LSY:v / RSX:v / RSY:v  stick axis value (-32768..32767)
//   wait:ms      pause;  plug:ms  time for the game to notice the pad before the first press (default 2000)
//   ds4          a DualShock 4 instead (PlayStation; DirectInput/HID, no XInput). The same names: A = cross, B = circle,
//                X = square, Y = triangle, LB/RB = L1/R1, LT/RT = L2/R2, BACK = share, START = options
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "ViGEm/Client.h"

// XUSB report -> DS4 report (the button names stay the Xbox ones)
static DS4_REPORT ToDs4(const XUSB_REPORT& x) {
    DS4_REPORT r; DS4_REPORT_INIT(&r);
    USHORT b = x.wButtons, w = 0;
    if (b & 0x1000) w |= DS4_BUTTON_CROSS;   if (b & 0x2000) w |= DS4_BUTTON_CIRCLE;
    if (b & 0x4000) w |= DS4_BUTTON_SQUARE;  if (b & 0x8000) w |= DS4_BUTTON_TRIANGLE;
    if (b & 0x0100) w |= DS4_BUTTON_SHOULDER_LEFT; if (b & 0x0200) w |= DS4_BUTTON_SHOULDER_RIGHT;
    if (b & 0x0020) w |= DS4_BUTTON_SHARE;   if (b & 0x0010) w |= DS4_BUTTON_OPTIONS;
    if (b & 0x0040) w |= DS4_BUTTON_THUMB_LEFT; if (b & 0x0080) w |= DS4_BUTTON_THUMB_RIGHT;
    if (x.bLeftTrigger) { w |= DS4_BUTTON_TRIGGER_LEFT; r.bTriggerL = x.bLeftTrigger; }
    if (x.bRightTrigger) { w |= DS4_BUTTON_TRIGGER_RIGHT; r.bTriggerR = x.bRightTrigger; }
    r.wButtons = w;
    bool u = b & 1, d = b & 2, l = b & 4, rt = b & 8;
    DS4_DPAD_DIRECTIONS dir = u && rt ? DS4_BUTTON_DPAD_NORTHEAST : u && l ? DS4_BUTTON_DPAD_NORTHWEST : d && rt ? DS4_BUTTON_DPAD_SOUTHEAST :
                              d && l ? DS4_BUTTON_DPAD_SOUTHWEST : u ? DS4_BUTTON_DPAD_NORTH : d ? DS4_BUTTON_DPAD_SOUTH :
                              l ? DS4_BUTTON_DPAD_WEST : rt ? DS4_BUTTON_DPAD_EAST : DS4_BUTTON_DPAD_NONE;
    DS4_SET_DPAD(&r, dir);
    r.bThumbLX = (BYTE)((x.sThumbLX + 32768) >> 8); r.bThumbLY = (BYTE)(255 - ((x.sThumbLY + 32768) >> 8));
    r.bThumbRX = (BYTE)((x.sThumbRX + 32768) >> 8); r.bThumbRY = (BYTE)(255 - ((x.sThumbRY + 32768) >> 8));
    return r;
}
static const struct { const char* n; USHORT b; } BTN[] = {
    {"UP", 0x0001}, {"DOWN", 0x0002}, {"LEFT", 0x0004}, {"RIGHT", 0x0008}, {"START", 0x0010}, {"BACK", 0x0020},
    {"SELECT", 0x0020}, {"VIEW", 0x0020}, {"LS", 0x0040}, {"RS", 0x0080}, {"LB", 0x0100}, {"RB", 0x0200},
    {"GUIDE", 0x0400}, {"A", 0x1000}, {"B", 0x2000}, {"X", 0x4000}, {"Y", 0x8000}};

int main(int argc, char** argv) {
    PVIGEM_CLIENT c = vigem_alloc();
    if (!c) { puts("vigem_alloc failed"); return 2; }
    VIGEM_ERROR e = vigem_connect(c);
    if (!VIGEM_SUCCESS(e)) { printf("ViGEmBus not reachable (0x%08x) - driver installed?\n", (unsigned)e); return 2; }
    bool ds4 = false;
    for (int i = 1; i < argc; i++) if (!strcmp(argv[i], "ds4")) ds4 = true;
    PVIGEM_TARGET t = ds4 ? vigem_target_ds4_alloc() : vigem_target_x360_alloc();
    e = vigem_target_add(c, t);
    if (!VIGEM_SUCCESS(e)) { printf("plugging in the pad failed (0x%08x)\n", (unsigned)e); return 2; }
    if (ds4) puts("virtual DualShock 4 plugged in");
    else { ULONG slot = 0; vigem_target_x360_get_user_index(c, t, &slot); printf("virtual Xbox 360 pad plugged in, XInput slot %lu\n", slot); }
    auto send = [&](const XUSB_REPORT& r) { if (ds4) vigem_target_ds4_update(c, t, ToDs4(r)); else vigem_target_x360_update(c, t, r); };
    int plug = 2000;
    for (int i = 1; i < argc; i++) if (!strncmp(argv[i], "plug:", 5)) plug = atoi(argv[i] + 5);
    Sleep(plug);
    auto play = [&](const std::string& a) {
        if (!a.compare(0, 5, "plug:") || a == "ds4" || !a.compare(0, 6, "serve:")) return;
        if (!a.compare(0, 5, "wait:")) { Sleep(atoi(a.c_str() + 5)); return; }
        XUSB_REPORT r; XUSB_REPORT_INIT(&r);
        int ms = 120;
        std::string names = a;
        if (!a.compare(0, 2, "LS") || !a.compare(0, 2, "RS")) {   // axis: LSX:v[:ms]
            size_t p = a.find(':');
            if (p != std::string::npos && a.size() > 3 && (a[2] == 'X' || a[2] == 'Y')) {
                SHORT v = (SHORT)atoi(a.c_str() + p + 1);
                size_t q = a.find(':', p + 1); if (q != std::string::npos) ms = atoi(a.c_str() + q + 1);
                if (a[0] == 'L') { if (a[2] == 'X') r.sThumbLX = v; else r.sThumbLY = v; }
                else { if (a[2] == 'X') r.sThumbRX = v; else r.sThumbRY = v; }
                names.clear();
            }
        }
        if (!names.empty()) {
            size_t p = names.find(':');
            if (p != std::string::npos) { ms = atoi(names.c_str() + p + 1); names.resize(p); }
            size_t s = 0;
            while (s <= names.size()) {
                size_t n = names.find('+', s); if (n == std::string::npos) n = names.size();
                std::string k = names.substr(s, n - s);
                bool ok = false;
                if (k == "LT") { r.bLeftTrigger = 255; ok = true; }
                else if (k == "RT") { r.bRightTrigger = 255; ok = true; }
                else for (auto& b : BTN) if (k == b.n) { r.wButtons |= b.b; ok = true; }
                if (!ok) { printf("unknown button '%s'\n", k.c_str()); }
                s = n + 1;
            }
        }
        send(r);
        printf("%s\n", a.c_str()); fflush(stdout);
        Sleep(ms);
        XUSB_REPORT_INIT(&r); send(r);
        Sleep(150);
    };
    for (int i = 1; i < argc; i++) play(argv[i]);
    // serve:<file> - the pad stays plugged in (e.g. from before the game starts, which looks for controllers only then): the file's
    // words are played whenever it appears (then it is deleted); "quit" unplugs. At most 15 minutes.
    for (int i = 1; i < argc; i++) if (!strncmp(argv[i], "serve:", 6)) {
        const char* file = argv[i] + 6; bool quit = false;
        for (DWORD t0 = GetTickCount(); !quit && GetTickCount() - t0 < 15 * 60 * 1000; Sleep(50)) {
            FILE* f = fopen(file, "rb"); if (!f) continue;
            char buf[1024] = {}; fread(buf, 1, sizeof buf - 1, f); fclose(f); DeleteFileA(file);
            for (char* w = strtok(buf, " \r\n\t"); w; w = strtok(nullptr, " \r\n\t")) { if (!strcmp(w, "quit")) { quit = true; break; } play(w); }
        }
    }
    vigem_target_remove(c, t); vigem_target_free(t);
    vigem_disconnect(c); vigem_free(c);
    puts("pad unplugged");
    return 0;
}
