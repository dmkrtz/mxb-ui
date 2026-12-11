// Waits for mxbikes.exe, reads the image from the running process (after SteamStub decryption)
// and runs the signature scan (sigs.h) on it. Optionally saves the image (for Ghidra).
// Usage: memscan.exe [dump.bin] [timeout_s]
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <vector>
#include "../src/sigs.h"

int main(int argc, char** argv) {
    const char* dumpPath = argc > 1 ? argv[1] : nullptr;
    int timeout = argc > 2 ? atoi(argv[2]) : 90;
    DWORD pid = 0; uintptr_t base = 0;
    for (int t = 0; t < timeout * 50 && !base; t++) {
        HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        PROCESSENTRY32 e = {sizeof e};
        for (BOOL ok = Process32First(s, &e); ok; ok = Process32Next(s, &e))
            if (!_stricmp(e.szExeFile, "mxbikes.exe")) pid = e.th32ProcessID;
        CloseHandle(s);
        if (pid) {
            HANDLE m = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, pid);
            MODULEENTRY32 me = {sizeof me};
            if (m != INVALID_HANDLE_VALUE && Module32First(m, &me)) base = (uintptr_t)me.modBaseAddr;
            if (m != INVALID_HANDLE_VALUE) CloseHandle(m);
        }
        if (!base) Sleep(20);
    }
    if (!base) { printf("no mxbikes.exe found\n"); return 1; }
    HANDLE p = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!p) { printf("OpenProcess %lu\n", GetLastError()); return 1; }
    printf("pid %lu base %p\n", pid, (void*)base);
    IMAGE_DOS_HEADER dos; IMAGE_NT_HEADERS64 nt; SIZE_T rd;
    ReadProcessMemory(p, (void*)base, &dos, sizeof dos, &rd);
    ReadProcessMemory(p, (void*)(base + dos.e_lfanew), &nt, sizeof nt, &rd);
    std::vector<uint8_t> img(nt.OptionalHeader.SizeOfImage);
    for (int attempt = 0; attempt < 400; attempt++) {
        // read page by page (unreadable pages stay 0)
        for (size_t o = 0; o < img.size(); o += 4096) ReadProcessMemory(p, (void*)(base + o), img.data() + o, 4096, &rd);
        GameLayout g;
        bool ok = sig::Resolve((uintptr_t)img.data(), g);
        if (ok || attempt == 399) {
            printf("Attempt %d: %s\n", attempt, ok ? "SIGNATURE SCAN COMPLETE" : "incomplete");
            for (auto& n : g.notes) printf("  Note: %s\n", n.c_str());
            printf("  %s\n", sig::Describe(g).c_str());
            if (ok && g.gPageNames) {
                printf("  Pages:");
                for (int id = 1; id <= 40; id++) {
                    uint64_t ptr = *(uint64_t*)(img.data() + g.gPageNames + (id - 1) * 0x28);
                    if (ptr < base || ptr >= base + img.size()) break;
                    printf(" %d=%s", id, (const char*)(img.data() + (ptr - base)));
                }
                printf("\n");
            }
            if (dumpPath) { FILE* f = fopen(dumpPath, "wb"); fwrite(img.data(), 1, img.size(), f); fclose(f); printf("  Image saved: %s (base %p)\n", dumpPath, (void*)base); }
            return ok ? 0 : 2;
        }
        DWORD code; if (GetExitCodeProcess(p, &code) && code != STILL_ACTIVE) { printf("Process exited after %d attempts, signature scan incomplete\n", attempt);
            for (auto& n : g.notes) printf("  Note: %s\n", n.c_str()); return 3; }
        Sleep(5);
    }
    return 2;
}
