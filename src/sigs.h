// Version-independent address resolution via byte patterns (signatures).
// Finds functions, their call sites, global data (from RIP-relative accesses
// in the code) and structure offsets (from immediates in the code). This makes the plugin work with
// Standalone, Steam (SteamStub: .text is decrypted at runtime) and future updates,
// as long as PiBoSo does not fundamentally rework these functions. Every signature must match EXACTLY ONCE.
// Derivation of the patterns: Documentation\MXBIKES-HTMLUI-ANALYSIS.md (Standalone beta21g).
#pragma once
#include <windows.h>
#include <stdint.h>
#include <string>
#include <vector>

struct GameLayout {
    // RVAs
    uint32_t fnUiInput = 0, fnUiDraw = 0, fnDlgPtr = 0, fnPostEvt = 0;
    uint32_t callUiInput = 0, callUiDraw = 0;           // address of the E8 instruction
    uint32_t gUiTime = 0, gGuideItem = 0, gStackCnt = 0, gStack = 0, gMenus = 0;
    uint32_t gPageCnt = 0, gPageCtx = 0, gPageNames = 0;  // optional (display/log only)
    uint32_t gPointerOff = 0;     // optional: !=0 -> native mouse pointer is not drawn
    uint32_t gTooltipOn = 0;      // optional: tooltip active
    uint32_t fnApi = 0;           // engine API dispatcher FUN_140121700(cmd, ...) - UI commands 0x100..0x132
    int      uiCmdDelta = 0;      // shift of UI command numbers relative to Standalone beta21g (Steam: +2)
    bool     uiCmdOk = false;     // shift confirmed via two anchors
    uint32_t gLangNames = 0, gLangCount = 0, gLangIdx = 0;   // optional: language list (100 bytes each), count, active language
    uint32_t gStrTable = 0, gStrCap = 0;                      // optional: loaded strings (entries 0x838: +0 used, +4 id, +0x36 text)
    uint32_t gInputHandles = 0;   // optional: control handles (int[], lean, throttle, brake, rear brake, clutch, ..., rider)
    int      cmdInput = 0;        // optional: engine command "read input value" (Standalone 0x2e4), read from the code
    int      cmdKeyState = 0;     // optional: engine command "read key state" (Standalone 0x2e5), from FUN_1400cd630
    int      cmdFill = 0;         // optional: engine command "fill rect" (Standalone 0xef: x1,y1,x2,y2 as double, normalized 1600x900, color ARGB)
    int      cmdPoly = 0;         // optional: engine command "quad/line" (Standalone 0xed: pointer to 4 points {x,y,z} float, color)
    int      cmdText = 0;         // optional: engine command "text" (Standalone 0xb9: font, x, y, size (double), color, text, alignment)
    uint32_t fnDrawItem = 0;      // optional: draws a single item (FUN_1401fff50)
    uint32_t gDrawColor = 0;      // optional: color that ui_draw sets before drawing
    uint32_t gKeyCallback = 0;    // optional: pointer to the UI key callback (Esc/Enter/...)
    uint32_t fnUiSndLoad = 0;     // optional: UI sample by name -> index (loads it from ui.pkz if needed, FUN_1401f9160(int* idx, const char* name))
    uint32_t fnUiSndPlay = 0;     // optional: play UI sample index with the game's UI volume (FUN_1401f9380(int idx))
    uint32_t gReplayCam = 0;      // optional: the replay's selected camera (int): 0 = Auto, 1..N the bike cameras, then Orbit, Free, Free-Roam (the last entry); keys and the dropdown only write this
    uint32_t gCam[2] = {0, 0};    // optional: menu camera sets (profile.ini [ui] home_camera* / home_camera2*): 5 floats dist, anglex, angley, shiftx, shifty
    uint32_t gSpriteMgr = 0, fnSpriteFind = 0;   // optional: the game's sprite table (global) and its lookup FUN_14015c220(table, handle) -> sprite object (+0x108 frames, +0x128 -> frames of 0x10: +8 GL texture)
    uint32_t gLights = 0, gLightsEnd = 0;   // optional: light table (entries 0x3c: +0 on, +4 type (0 = directional), +0x18 dir[3], +0x24 colour[3]); the sun = first directional one
    // Structure offsets (read from the code)
    uint32_t menuDialogs = 0;     // MenuFile -> Dialog*[] (0x108)
    uint32_t dlgInDispatch = 0;   // 0x360
    uint32_t dlgCallback = 0;     // 0x3B8
    uint32_t dlgBlocked = 0;      // 0x3C0
    uint32_t pageCtxSize = 0;     // 0x254
    uint32_t imageSize = 0, textStart = 0, textSize = 0;
    uint8_t  origInput[5] = {}, origDraw[5] = {};
    std::vector<std::string> notes;
};

namespace sig {

struct Pat { std::vector<int> b; };   // -1 = wildcard
inline Pat Parse(const char* s) {
    Pat p;
    while (*s) {
        while (*s == ' ') s++;
        if (!*s) break;
        if (s[0] == '?') { p.b.push_back(-1); s += (s[1] == '?') ? 2 : 1; continue; }
        auto hx = [](char c) { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; };
        p.b.push_back(hx(s[0]) * 16 + hx(s[1]));
        s += 2;
    }
    return p;
}

// Returns all matches (max. 4) in the range
inline std::vector<uintptr_t> FindAll(uintptr_t start, size_t size, const Pat& p) {
    std::vector<uintptr_t> r;
    const uint8_t* m = (const uint8_t*)start;
    size_t n = p.b.size();
    if (size < n) return r;
    int first = p.b[0];
    for (size_t i = 0; i + n <= size && r.size() < 4; i++) {
        if (first >= 0 && m[i] != first) continue;
        size_t k = 1;
        for (; k < n; k++) if (p.b[k] >= 0 && m[i + k] != p.b[k]) break;
        if (k == n) r.push_back(start + i);
    }
    return r;
}

inline uint32_t Rel(uintptr_t base, uintptr_t instr, int dispOff, int instrLen) {
    int32_t d = *(const int32_t*)(instr + dispOff);
    return (uint32_t)(instr + instrLen + d - base);
}
inline uint32_t Imm(uintptr_t at) { return *(const uint32_t*)at; }

// Main function: base = image base of mxbikes.exe (in memory or loaded as an image)
inline bool Resolve(uintptr_t base, GameLayout& g) {
    auto dos = (const IMAGE_DOS_HEADER*)base;
    auto nt = (const IMAGE_NT_HEADERS64*)(base + dos->e_lfanew);
    g.imageSize = nt->OptionalHeader.SizeOfImage;
    auto sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
        if (!memcmp(sec[i].Name, ".text", 5)) { g.textStart = sec[i].VirtualAddress; g.textSize = sec[i].Misc.VirtualSize; }
    if (!g.textSize) { g.notes.push_back("no .text section"); return false; }
    uintptr_t ts = base + g.textStart;
    bool ok = true;
    auto one = [&](const char* name, const char* pat) -> uintptr_t {
        auto hits = FindAll(ts, g.textSize, Parse(pat));
        if (hits.size() != 1) {
            g.notes.push_back(std::string(name) + ": " + std::to_string(hits.size()) + " matches (expected 1)");
            return 0;
        }
        return hits[0];
    };

    // UI input FUN_1402006e0: ADD [ui_time],ECX ; ... MOV RAX,[guide] ; ... CMP [RAX+blocked],R14D
    uintptr_t a = one("ui_input",
        "41 54 41 55 41 56 48 83 EC 20 01 0D ?? ?? ?? ?? 44 8B E9 E8 ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 45 33 F6 "
        "4C 89 35 ?? ?? ?? ?? 4C 89 35 ?? ?? ?? ?? 48 85 C0 74 ?? 8B 08 E8 ?? ?? ?? ?? 44 39 B0 ?? ?? ?? ??");
    if (a) {
        g.fnUiInput = (uint32_t)(a - base);
        g.gUiTime = Rel(base, a + 0x0A, 2, 6);
        g.gGuideItem = Rel(base, a + 0x18, 3, 7);
        g.dlgBlocked = Imm(a + 0x3F);
    } else ok = false;

    // UI draw FUN_140200a90: MOV EDX,[stack_cnt] ; ... LEA RSI,[stack]
    a = one("ui_draw",
        "48 83 EC 38 8B 15 ?? ?? ?? ?? 48 89 5C 24 40 48 89 6C 24 48 48 89 74 24 50 33 ED 48 89 7C 24 30 "
        "4C 89 6C 24 20 48 8D 35 ?? ?? ?? ?? 8B FD 85 D2");
    if (a) {
        g.fnUiDraw = (uint32_t)(a - base);
        g.gStackCnt = Rel(base, a + 0x04, 2, 6);
        g.gStack = Rel(base, a + 0x25, 3, 7);
    } else ok = false;

    // Dialog from handle FUN_1401f9e90: LEA R9,[menus] ; MOV RAX,[RAX+RCX*8+dialogs]
    a = one("dlg_from_handle",
        "8B C1 C1 F9 0C C1 F8 14 44 0F B6 C1 0F B6 C0 85 C0 74 ?? 84 C9 74 ?? FF C8 4C 8D 0D ?? ?? ?? ?? "
        "41 8D 48 FF 49 8B 04 C1 48 8B 84 C8 ?? ?? ?? ??");
    if (a) {
        g.fnDlgPtr = (uint32_t)(a - base);
        g.gMenus = Rel(base, a + 0x19, 3, 7);
        g.menuDialogs = Imm(a + 0x2C);
    } else ok = false;

    // Post event FUN_1401f9ed0: CALL dlg_from_handle ; CMP [RAX+in_dispatch],0 ; ... MOV RAX,[RAX+callback]
    a = one("post_event",
        "48 89 5C 24 08 57 48 83 EC 20 4D 8B D9 41 8B D8 8B F9 E8 ?? ?? ?? ?? 4C 8B D0 83 B8 ?? ?? ?? ?? 00 74");
    if (a) {
        g.fnPostEvt = (uint32_t)(a - base);
        g.dlgInDispatch = Imm(a + 0x1C);
        // Callback offset: "48 8B 80 imm32 48 85 C0" inside the function (max. 0x90 bytes)
        auto h = FindAll(a, 0x90, Parse("48 8B 80 ?? ?? ?? ?? 48 85 C0"));
        if (h.size() == 1) g.dlgCallback = Imm(h[0] + 3);
        else { g.notes.push_back("post_event: callback offset not found"); ok = false; }
        // The CALL in post_event must target dlg_from_handle (cross-check)
        if (g.fnDlgPtr && Rel(base, a + 0x12, 1, 5) != g.fnDlgPtr) { g.notes.push_back("post_event does not call dlg_from_handle"); ok = false; }
    } else ok = false;

    // Call sites: exactly one "E8 rel32" to ui_input and ui_draw respectively
    auto findCall = [&](uint32_t target, const char* name) -> uint32_t {
        if (!target) return 0;
        const uint8_t* m = (const uint8_t*)ts;
        std::vector<uint32_t> hits;
        for (size_t i = 0; i + 5 <= g.textSize; i++) {
            if (m[i] != 0xE8) continue;
            uint32_t rva = g.textStart + (uint32_t)i;
            if (rva + 5 + *(const int32_t*)(m + i + 1) == target) hits.push_back(rva);
        }
        if (hits.size() != 1) { g.notes.push_back(std::string("Call ") + name + ": " + std::to_string(hits.size()) + " sites (expected 1)"); return 0; }
        return hits[0];
    };
    g.callUiInput = findCall(g.fnUiInput, "ui_input");
    g.callUiDraw = findCall(g.fnUiDraw, "ui_draw");
    if (!g.callUiInput || !g.callUiDraw) ok = false;
    else {
        memcpy(g.origInput, (const void*)(base + g.callUiInput), 5);
        memcpy(g.origDraw, (const void*)(base + g.callUiDraw), 5);
        // Plausibility: both calls in the same frame function, input before draw, < 0x100 bytes apart
        if (!(g.callUiInput < g.callUiDraw && g.callUiDraw - g.callUiInput < 0x100)) {
            g.notes.push_back("Call sites are not in a single frame function as expected"); ok = false;
        }
    }

    // --- optional: page navigation (display only, "home/main_menu") ---
    a = one("page_ctx",
        "8B 05 ?? ?? ?? ?? FF C8 48 63 D0 48 8D 05 ?? ?? ?? ?? 48 69 D2 ?? ?? ?? ?? 48 03 D0 83 7A 04 00");
    if (a) {
        g.gPageCnt = Rel(base, a, 2, 6);
        g.gPageCtx = Rel(base, a + 0x0B, 3, 7);
        g.pageCtxSize = Imm(a + 0x15);
    }
    a = one("page_names", "4C 8D 3D ?? ?? ?? ?? 0F 1F 40 00 BA 2F 00 00 00 48 8B CD E8");
    if (a) g.gPageNames = Rel(base, a, 3, 7);

    // --- optional: mouse pointer/tooltip flag (for "hide only replaced dialogs") ---
    a = one("pointer_flag", "48 83 EC 78 83 3D ?? ?? ?? ?? 00 0F 85 ?? ?? ?? ?? F3 0F 10 05");
    if (a) g.gPointerOff = Rel(base, a + 4, 2, 7);
    // the replay dialog's update: MOV R9D,[camera index] before the pull item call (the command number after "MOV ECX" differs per build)
    a = one("replay_cam", "44 8B 0D ?? ?? ?? ?? 8B 94 24 90 00 00 00 48 8D 84 24 A0 00 00 00 4C 8D 84 24 10 0D 00 00 B9 ?? ?? 00 00 48 89 44 24 20 FF 15");   // (Standalone)
    if (!a) a = one("replay_cam (Steam)", "44 8B 0D ?? ?? ?? ?? 8B 54 24 70 48 8D 84 24 A0 00 00 00 4C 8D 84 24 10 0D 00 00 B9 ?? ?? 00 00 48 89 44 24 20 FF 15");
    if (a) g.gReplayCam = Rel(base, a, 3, 7);
    a = one("tooltip_flag", "B8 C8 10 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 ?? ?? ?? ?? 83 3D ?? ?? ?? ?? 00");
    if (a) g.gTooltipOn = Rel(base, a + 0x1F, 2, 7);

    // API dispatcher: prologue + jump table; cross-check: must contain case 0x108 -> FUN dlg item lookup (not checked)
    a = one("api", "48 8B C4 89 48 08 48 89 50 10 4C 89 40 18 4C 89 48 20 53 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ?? ?? ?? ?? 0F 29 70 ?? 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 ?? ?? ?? ?? 81 F9");
    if (a) g.fnApi = (uint32_t)(a - base);
    // Languages/strings (loader FUN_1402048e0 "%s%s.str")
    a = one("lang_list", "33 DB 48 8B F1 48 8D 2D ?? ?? ?? ?? 39 1D ?? ?? ?? ?? 8B FB 7E ?? ?? 48 63 D7 48 8B CE 48 6B D2 64");
    if (a) { g.gLangNames = Rel(base, a + 5, 3, 7); g.gLangCount = Rel(base, a + 0xC, 2, 6); }
    a = one("lang_idx", "4C 63 CF 4C 8D 05 ?? ?? ?? ?? 48 8D 15 ?? ?? ?? ?? 48 8D 4C 24 ?? 89 3D ?? ?? ?? ?? 4D 6B C9 64 4C 03 CD E8");
    if (a) g.gLangIdx = Rel(base, a + 0x16, 2, 6);
    a = one("str_table", "C7 05 ?? ?? ?? ?? 64 00 00 00 E8 ?? ?? ?? ?? 4C 63 05 ?? ?? ?? ?? ?? ?? ?? ?? ?? 48 89 05 ?? ?? ?? ??");
    if (a) { g.gStrCap = Rel(base, a, 2, 10); g.gStrTable = Rel(base, a + 0x1B, 3, 7); }
    // Input display (Settings > Input, ID_CONTROLS): the throttle query after the steering bar (color 0xff00ffff)
    a = one("input_query", "C7 44 24 20 FF FF 00 FF E8 ?? ?? ?? ?? 8B 15 ?? ?? ?? ?? 4C 8D 44 24 ?? B9 ?? ?? 00 00 FF 15");
    if (a) { g.gInputHandles = Rel(base, a + 0x0D, 2, 6) - 4; g.cmdInput = (int)Imm(a + 0x19); }
    // Key indicators (Settings > Input 2/3, ID_*_STATE, FUN_1400cd630): read state, fill rect when pressed
    a = one("key_state", "41 83 E8 01 8B E9 48 8B F2 B9 ?? ?? 00 00 49 63 D9");
    if (a) g.cmdKeyState = (int)Imm(a + 10);
    a = one("fill_rect", "B9 ?? ?? 00 00 C7 44 24 28 FF 00 00 FF 66 0F 6E 44 24 ?? 66 0F 6E 6C 24 ??");
    if (a) g.cmdFill = (int)Imm(a + 1);
    // Gearing chart (Garage > Drivetrain, FUN_1400a5970 / FUN_1400a5b20): line as quad and axis labels
    a = one("poly_draw", "41 0F 28 DA 48 8D 54 24 20 B9 ?? ?? 00 00 F3 0F 59 05");
    if (a) g.cmdPoly = (int)Imm(a + 10);
    a = one("text_draw", "C7 44 24 38 02 00 00 00 48 8D 84 24 80 00 00 00 F3 41 0F 5E F7 48 89 44 24 30 4D 8B C4 B9 ?? ?? 00 00 C7 44 24 28 00 00 00 FF");
    if (a) g.cmdText = (int)Imm(a + 30);
    a = one("draw_item", "40 53 48 83 EC 20 83 79 3C 00 48 8B D9 74 0B B8 01 00 00 00 48 83 C4 20 5B C3 83 C8 FF 48 3B 1D ?? ?? ?? ?? B9 FF 00 00 FF 0F 44 C1 89 05");
    if (a) { g.fnDrawItem = (uint32_t)(a - base); g.gDrawColor = Rel(base, a + 0x2C, 2, 6); }
    // Menu sounds (sample1/sample2/sample in the .mnu files): the game keeps a table of loaded UI samples (names +
    // OpenAL buffer/source); load = find/load by name -> index 1..100, play = stop the others, set UI volume, play
    a = one("ui_snd_load", "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 48 81 EC 40 01 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 30 01 00 00 33 F6 48 8B FA 48 8B E9 48 8D 1D ?? ?? ?? ?? 4C 8D 25 ?? ?? ?? ?? 89 31");
    if (a) g.fnUiSndLoad = (uint32_t)(a - base);
    a = one("ui_snd_play", "48 83 EC 28 FF C9 83 F9 63 0F 87 ?? ?? ?? ?? 48 89 5C 24 30 48 8D 1D ?? ?? ?? ?? 48 63 C1 48 83 3C C3 00 48 89 7C 24 20 48 8D 3C C3 75");
    if (a) g.fnUiSndPlay = (uint32_t)(a - base);
    // Menu camera: the profile reader stores "home_cameradistance" via LEA R11,[global] / LEA R9,["key"] - the global is
    // the first of 5 floats (dist, anglex, angley, shiftx, shifty). Found per key string, both sets the same way.
    {
        auto globalForKey = [&](const char* key) -> uint32_t {
            size_t L = strlen(key) + 1;
            const uint8_t* img = (const uint8_t*)base;
            uint32_t str = 0;
            for (uint32_t i = g.textStart + g.textSize; i + L < g.imageSize; i++)
                if (img[i] == (uint8_t)key[0] && !memcmp(img + i, key, L) && img[i - 1] == 0) { str = i; break; }
            if (!str) return 0;
            const uint8_t* m = (const uint8_t*)ts;
            uint32_t found = 0; int votes = 0, other = 0;
            for (uint32_t p = 16; p + 7 < g.textSize; p++) {
                if (!(m[p] == 0x4C && m[p + 1] == 0x8D && m[p + 2] == 0x0D)) continue;                 // LEA R9,[rip+d]
                if (g.textStart + p + 7 + *(const int32_t*)(m + p + 3) != str) continue;
                for (uint32_t b = 7; b <= 16; b++) {                                                   // LEA R11,[rip+d] just before
                    const uint8_t* q = m + p - b;
                    if (q[0] == 0x4C && q[1] == 0x8D && q[2] == 0x1D) {
                        uint32_t t = g.textStart + (p - b) + 7 + *(const int32_t*)(q + 3);
                        if (!found || t == found) { found = t; votes++; } else other++;
                        break;
                    }
                }
            }
            return votes && !other ? found : 0;
        };
        g.gCam[0] = globalForKey("home_cameradistance");
        g.gCam[1] = globalForKey("home_camera2distance");
        if (!g.gCam[0] || !g.gCam[1]) g.notes.push_back("menu camera not found (scene module off)");
    }
    // Lights (FUN_14023fc10 averages the directional lights): LEA RDX,[table+0x18] / LEA R8,[table end]
    a = one("lights", "F3 44 0F 10 15 ?? ?? ?? ?? F3 0F 10 64 24 28 48 8D 15 ?? ?? ?? ?? 4C 8D 05 ?? ?? ?? ?? 0F 28 FE");
    if (a) { g.gLights = Rel(base, a + 15, 3, 7) - 0x18; g.gLightsEnd = Rel(base, a + 22, 3, 7); }
    // Sprites by handle (an image cell of a list holds the game's sprite handle): the start of the sprite draw FUN_14023d200 -
    // MOV EDX,ECX / MOV RCX,[sprite table] ... CALL lookup
    a = one("sprite_draw", "8B D1 48 8B 0D ?? ?? ?? ?? 44 0F 29 40 C8 0F 28 F2 0F 28 F9 44 0F 28 C3 E8 ?? ?? ?? ?? 48 8B D8 48 85 C0 75 08 8D 43 01 E9 ?? ?? ?? ?? 48 89 BC 24 F0 00 00 00 48 8B B8 28 01 00 00");
    if (a) { g.gSpriteMgr = Rel(base, a + 2, 3, 7); g.fnSpriteFind = Rel(base, a + 24, 1, 5); }
    a = one("key_callback", "89 05 ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? F3 0F 11 05 ?? ?? ?? ?? 48 85 C0 74 ?? 4C 8D 0D");
    if (a) g.gKeyCallback = Rel(base, a + 6, 3, 7);

    // --- UI command numbers: builds shift the block (Steam +2). Read them from the code:
    //     LEA to "main_menu" -> next "mov ecx, imm" = create dialog (Standalone 0x102)
    //     LEA to "ID_PROFILES" -> next "mov ecx, imm" = find item (Standalone 0x108)
    {
        auto cmdAfter = [&](const char* str) -> int {
            size_t L = strlen(str) + 1;
            std::vector<uint32_t> strs;
            const uint8_t* img = (const uint8_t*)base;
            for (uint32_t i = g.textStart + g.textSize; i + L < g.imageSize; i++)
                if (img[i] == (uint8_t)str[0] && !memcmp(img + i, str, L) && img[i - 1] == 0) strs.push_back(i);
            int votes[0x80] = {0};
            const uint8_t* m = (const uint8_t*)ts;
            for (uint32_t p = 0; p + 7 < g.textSize; p++) {
                if (!((m[p] == 0x48 || m[p] == 0x4C) && m[p + 1] == 0x8D && (m[p + 2] & 0xC7) == 0x05)) continue;
                uint32_t tgt = g.textStart + p + 7 + *(const int32_t*)(m + p + 3);
                bool hit = false;
                for (uint32_t s2 : strs) if (s2 == tgt) hit = true;
                if (!hit) continue;
                for (uint32_t f = 7; f < 48 && p + f + 5 < g.textSize; f++) {
                    const uint8_t* q = m + p + f;
                    if (q[0] == 0xB9 && q[2] == 0x01 && q[3] == 0 && q[4] == 0) { int c = *(const int32_t*)(q + 1); if (c >= 0x100 && c < 0x180) votes[c - 0x100]++; break; }
                }
            }
            int best = -1, bv = 0;
            for (int i = 0; i < 0x80; i++) if (votes[i] > bv) { bv = votes[i]; best = 0x100 + i; }
            return best;
        };
        int create = cmdAfter("main_menu"), find = cmdAfter("ID_PROFILES");
        if (create > 0 && find > 0 && (create - 0x102) == (find - 0x108)) { g.uiCmdDelta = create - 0x102; g.uiCmdOk = true; }
        else g.notes.push_back("UI command numbers not determinable (create=" + std::to_string(create) + ", find=" + std::to_string(find) + ") -> actions via the engine API disabled");
    }

    // Check bounds
    uint32_t* all[] = {&g.gUiTime, &g.gGuideItem, &g.gStackCnt, &g.gStack, &g.gMenus};
    for (auto p : all) if (*p == 0 || *p >= g.imageSize) { g.notes.push_back("data address outside the image"); ok = false; }
    if (g.dlgCallback < 0x100 || g.dlgCallback > 0x1000 || g.dlgBlocked < 0x100 || g.dlgBlocked > 0x1000 ||
        g.dlgInDispatch < 0x100 || g.dlgInDispatch > 0x1000 || g.menuDialogs > 0x1000) {
        g.notes.push_back("structure offsets implausible"); ok = false;
    }
    return ok;
}

inline std::string Describe(const GameLayout& g) {
    char b[1600];
    snprintf(b, sizeof b,
        "ui_input=%#x ui_draw=%#x dlg=%#x post=%#x call_in=%#x call_draw=%#x ui_time=%#x guide=%#x "
        "stack_cnt=%#x stack=%#x menus=%#x(+%#x) dlg{dispatch=%#x cb=%#x blocked=%#x} page{cnt=%#x ctx=%#x/%#x names=%#x} pointer=%#x tooltip=%#x keys=%#x draw_item=%#x api=%#x ui_cmd_delta=%d%s lang{names=%#x count=%#x idx=%#x table=%#x cap=%#x} input{handles=%#x cmd=%#x key=%#x fill=%#x poly=%#x text=%#x} snd{load=%#x play=%#x} scene{cam=%#x/%#x lights=%#x-%#x}",
        g.fnUiInput, g.fnUiDraw, g.fnDlgPtr, g.fnPostEvt, g.callUiInput, g.callUiDraw, g.gUiTime, g.gGuideItem,
        g.gStackCnt, g.gStack, g.gMenus, g.menuDialogs, g.dlgInDispatch, g.dlgCallback, g.dlgBlocked,
        g.gPageCnt, g.gPageCtx, g.pageCtxSize, g.gPageNames, g.gPointerOff, g.gTooltipOn, g.gKeyCallback, g.fnDrawItem, g.fnApi, g.uiCmdDelta, g.uiCmdOk ? "" : "(unconfirmed)", g.gLangNames, g.gLangCount, g.gLangIdx, g.gStrTable, g.gStrCap, g.gInputHandles, g.cmdInput, g.cmdKeyState, g.cmdFill, g.cmdPoly, g.cmdText, g.fnUiSndLoad, g.fnUiSndPlay, g.gCam[0], g.gCam[1], g.gLights, g.gLightsEnd);
    return b;
}
}  // namespace sig
