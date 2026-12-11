// Test tool: where does a text lie in a running process? memfind.exe <exe name> <text>
// Lists every copy with the kind of memory (image section / heap / mapped) and its protection.
#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cstdlib>
#include <vector>
#include <string>
int main(int argc, char** argv) {
    if (argc < 3) { puts("memfind <exe> <text>"); return 1; }
    DWORD pid = 0;
    HANDLE sn = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32 pe = { sizeof pe };
    for (BOOL ok = Process32First(sn, &pe); ok; ok = Process32Next(sn, &pe)) if (!_stricmp(pe.szExeFile, argv[1])) pid = pe.th32ProcessID;
    CloseHandle(sn);
    if (!pid) { puts("process not found"); return 2; }
    HANDLE p = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (!p) { printf("OpenProcess %lu\n", GetLastError()); return 2; }
    HMODULE mods[1]; DWORD n; EnumProcessModules(p, mods, sizeof mods, &n);
    MODULEINFO mi = {}; GetModuleInformation(p, mods[0], &mi, sizeof mi);
    uintptr_t base = (uintptr_t)mi.lpBaseOfDll;
    if (!strcmp(argv[2], "--ctrlv")) {   // the Ctrl+V version flag: "mov edx,0x2f ... mov edx,[flag]; xor edx,1; mov [flag],edx"
        std::vector<unsigned char> img(mi.SizeOfImage); SIZE_T got = 0;
        for (size_t off = 0; off < img.size(); off += 4096) ReadProcessMemory(p, (void*)(base + off), img.data() + off, 4096, &got);
        for (size_t i = 0x1000; i + 80 < img.size(); i++) {
            if (!(img[i] == 0xBA && img[i+1] == 0x2F && !img[i+2] && !img[i+3] && !img[i+4])) continue;
            for (size_t j = i; j < i + 80; j++) if (img[j] == 0x8B && img[j+1] == 0x15 && img[j+6] == 0x83 && img[j+7] == 0xF2 && img[j+8] == 0x01 && img[j+9] == 0x89 && img[j+10] == 0x15) {
                int32_t d; memcpy(&d, &img[j+2], 4); size_t flag = j + 6 + d; int v; memcpy(&v, &img[flag], 4);
                printf("candidate at rva %zx: flag rva %zx = %d\n", i, flag, v); break;
            }
        }
        return 0;
    }
    if (argc > 3 && !strcmp(argv[3], "--refs")) {   // code references (rel32) to the first copy inside the exe: memfind <exe> <rva hex> --refs
        uintptr_t target = base + strtoull(argv[2], nullptr, 16);
        std::vector<unsigned char> img(mi.SizeOfImage); SIZE_T got = 0;
        for (size_t off = 0; off < img.size(); off += 4096) ReadProcessMemory(p, (void*)(base + off), img.data() + off, 4096, &got);
        int hits = 0;
        for (size_t i = 0x1000; i + 4 < img.size() && i < 0x330000; i++) {
            int32_t d; memcpy(&d, &img[i], 4);
            for (int tail = 0; tail <= 4; tail++) {
                uintptr_t t = base + i + 4 + tail + d;
                if (t + 0x40 >= target && t <= target + 8) { printf("ref at rva %zx (tail %d) -> rva %llx  bytes", i, tail, (unsigned long long)(t - base)); for (int k = -3; k < 4; k++) printf(" %02x", img[i + k]); puts(""); if (++hits > 30) return 0; }
            }
        }
        printf("%d refs\n", hits); return 0;
    }
    std::string pat = argv[2];
    if (argc > 3 && !strcmp(argv[3], "--utf16")) { std::string w; for (char ch : pat) { w += ch; w += (char)0; } pat = w; }
    const char* needle = pat.data(); size_t tl = pat.size();
    MEMORY_BASIC_INFORMATION m; uintptr_t a = 0; int hits = 0;
    while (VirtualQueryEx(p, (void*)a, &m, sizeof m) == sizeof m) {
        if (m.State == MEM_COMMIT && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD)) && m.RegionSize < (512u << 20)) {
            std::vector<char> buf(m.RegionSize); SIZE_T got = 0;
            if (ReadProcessMemory(p, m.BaseAddress, buf.data(), buf.size(), &got)) {
                for (size_t i = 0; i + tl <= got; i++) if (!memcmp(buf.data() + i, needle, tl)) {
                    uintptr_t at = (uintptr_t)m.BaseAddress + i;
                    char ctx[64] = {}; size_t k = 0; for (size_t j = i; j < got && k < 60 && buf[j]; j++) ctx[k++] = (buf[j] >= 32 && buf[j] < 127) ? buf[j] : '.';
                    printf("%p %s prot %08lx %s rva %llx \"%s\"\n", (void*)at, m.Type == MEM_IMAGE ? "image" : m.Type == MEM_MAPPED ? "mapped" : "private",
                           m.Protect, (at >= base && at < base + mi.SizeOfImage) ? "exe" : "", (unsigned long long)(at - base), ctx);
                    if (++hits > 40) return 0;
                }
            }
        }
        a = (uintptr_t)m.BaseAddress + m.RegionSize;
    }
    printf("%d hits, exe base %p\n", hits, (void*)base);
    return 0;
}
