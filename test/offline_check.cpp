// Offline check of the signature scan (sigs.h) against EXE images, without running the game.
// Usage: offline_check.exe [exe ...]   (default: Standalone + Steam)
// For Standalone beta21g the results are checked against values determined manually in Ghidra.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../src/sigs.h"

static int check(const char* exe) {
    printf("=== %s\n", exe);
    HMODULE m = nullptr;
    size_t L = strlen(exe);
    if (L > 4 && !_stricmp(exe + L - 4, ".bin")) {   // memory dump of a running game (memscan.exe)
        FILE* f = fopen(exe, "rb");
        if (f) { fseek(f, 0, SEEK_END); size_t n = ftell(f); fseek(f, 0, SEEK_SET);
                 void* p = VirtualAlloc(nullptr, n, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); fread(p, 1, n, f); fclose(f); m = (HMODULE)p; }
    } else m = LoadLibraryExA(exe, nullptr, DONT_RESOLVE_DLL_REFERENCES);
    if (!m) { printf("ERROR: cannot load (%lu)\n", GetLastError()); return 1; }
    GameLayout g;
    bool ok = sig::Resolve((uintptr_t)m, g);
    for (auto& n : g.notes) printf("  Note: %s\n", n.c_str());
    printf("  %s\n", sig::Describe(g).c_str());
    int fails = ok ? 0 : 1;
    auto dos = (IMAGE_DOS_HEADER*)m;
    auto nt = (IMAGE_NT_HEADERS64*)((uint8_t*)m + dos->e_lfanew);
    if (nt->OptionalHeader.CheckSum == 0x3BF5BB) {   // Standalone beta21g: reference values from Ghidra
        struct { const char* n; uint32_t got, want; } ref[] = {
            {"ui_input", g.fnUiInput, 0x2006E0}, {"ui_draw", g.fnUiDraw, 0x200A90}, {"dlg", g.fnDlgPtr, 0x1F9E90},
            {"post", g.fnPostEvt, 0x1F9ED0}, {"call_in", g.callUiInput, 0x1362BC}, {"call_draw", g.callUiDraw, 0x1362E7},
            {"ui_time", g.gUiTime, 0x57ADF8}, {"guide", g.gGuideItem, 0x57AEB0}, {"stack_cnt", g.gStackCnt, 0x57AC48},
            {"stack", g.gStack, 0x57AC4C}, {"menus", g.gMenus, 0x57AAB0}, {"menu_dialogs", g.menuDialogs, 0x108},
            {"dispatch", g.dlgInDispatch, 0x360}, {"cb", g.dlgCallback, 0x3B8}, {"blocked", g.dlgBlocked, 0x3C0},
            {"page_cnt", g.gPageCnt, 0x4CF754}, {"page_ctx", g.gPageCtx, 0xE55620}, {"ctx_size", g.pageCtxSize, 0x254},
            {"page_names", g.gPageNames, 0x3953F0}};
        for (auto& r : ref) if (r.got != r.want) { printf("  ERROR %s: %#x instead of %#x\n", r.n, r.got, r.want); fails++; }
        printf("  Reference comparison Standalone beta21g: %s\n", fails ? "MISMATCH" : "all 19 values equal");
    }
    if (ok && g.gPageNames) {
        printf("  Pages:");
        for (int id = 1; id <= 40; id++) {
            uintptr_t p = *(uintptr_t*)((uint8_t*)m + g.gPageNames + (id - 1) * 0x28);
            if (p < (uintptr_t)m || p >= (uintptr_t)m + g.imageSize) break;
            printf(" %d=%s", id, (const char*)p);
        }
        printf("\n");
    }
    printf("  => %s\n", fails ? "NOT OK" : "OK");
    return fails;
}

int main(int argc, char** argv) {
    int f = 0;
    if (argc > 1) for (int i = 1; i < argc; i++) f += check(argv[i]);
    else {
        f += check("C:\\Program Files\\MX Bikes\\mxbikes.exe");
        // Steam: the file is encrypted with SteamStub -> check the memory dump of the running game (test\memscan.exe)
        f += check("analysis\\steam\\mxbikes_steam_runtime.bin");
    }
    return f ? 2 : 0;
}
