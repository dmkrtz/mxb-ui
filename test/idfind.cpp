// Test tool: where does the game keep a player's MX Bikes GUID ("FF" + SteamID64 in hex) / SteamID64?
// idfind.exe <exe name> <guid hex, 18 chars> [name]
// Searches all committed readable memory for the GUID as text (ASCII) and the SteamID64 as 8 bytes (little endian), and for each hit
// prints the kind of memory and the printable strings in +-160 bytes around it. The ID itself is printed as <GUID> / <SID> (no value).
#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cstdlib>
#include <vector>
#include <string>

static std::string Strings(const unsigned char* b, size_t n, size_t hitAt, size_t hitLen, const char* tag) {
    std::string out, cur; size_t curAt = 0;
    auto flush = [&]() { if (cur.size() >= 3) { char h[32]; snprintf(h, sizeof h, " [%+d]", (int)curAt - (int)hitAt); out += h; out += "\""; out += cur; out += "\""; } cur.clear(); };
    for (size_t i = 0; i < n; i++) {
        if (i == hitAt) { flush(); out += " <"; out += tag; out += ">"; i += hitLen - 1; continue; }
        unsigned char c = b[i];
        if (c >= 32 && c < 127) { if (cur.empty()) curAt = i; cur += (char)c; } else flush();
    }
    flush();
    return out;
}

int main(int argc, char** argv) {
    if (argc < 3 || strlen(argv[2]) != 18) { puts("idfind <exe> <guid18> [name]"); return 1; }
    const char* guid = argv[2]; const char* name = argc > 3 ? argv[3] : nullptr;
    unsigned long long sid = strtoull(guid + 2, nullptr, 16);
    unsigned char sidb[8]; memcpy(sidb, &sid, 8);
    DWORD pid = 0;
    HANDLE sn = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32 pe = { sizeof pe };
    for (BOOL ok = Process32First(sn, &pe); ok; ok = Process32Next(sn, &pe)) if (!_stricmp(pe.szExeFile, argv[1])) pid = pe.th32ProcessID;
    CloseHandle(sn);
    if (!pid) { puts("process not found"); return 2; }
    HANDLE p = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (!p) { printf("OpenProcess %lu\n", GetLastError()); return 2; }
    HMODULE mods[1]; DWORD nm; EnumProcessModules(p, mods, sizeof mods, &nm);
    MODULEINFO mi = {}; GetModuleInformation(p, mods[0], &mi, sizeof mi);
    uintptr_t base = (uintptr_t)mi.lpBaseOfDll, end = base + mi.SizeOfImage;
    int hits = 0, nameHits = 0;
    MEMORY_BASIC_INFORMATION m;
    for (uintptr_t a = 0x10000; VirtualQueryEx(p, (void*)a, &m, sizeof m) && a < 0x7FFFFFFFFFFF; a = (uintptr_t)m.BaseAddress + m.RegionSize) {
        if (m.State != MEM_COMMIT || (m.Protect & (PAGE_GUARD | PAGE_NOACCESS)) || m.RegionSize > (512u << 20)) continue;
        std::vector<unsigned char> buf(m.RegionSize); SIZE_T got = 0;
        if (!ReadProcessMemory(p, m.BaseAddress, buf.data(), buf.size(), &got) || got < 16) continue;
        const char* kind = ((uintptr_t)m.BaseAddress >= base && (uintptr_t)m.BaseAddress < end) ? "image" : m.Type == MEM_IMAGE ? "dll" : m.Type == MEM_MAPPED ? "mapped" : "heap";
        for (size_t i = 0; i + 18 <= got; i++) {
            const char* tag = nullptr; size_t len = 0;
            if ((buf[i] == 'F' || buf[i] == 'f') && !_strnicmp((const char*)&buf[i], guid, 18)) { tag = "GUID"; len = 18; }
            else if (i + 8 <= got && !memcmp(&buf[i], sidb, 8)) { tag = "SID"; len = 8; }
            if (!tag) continue;
            if (++hits > 60) continue;
            size_t from = i > 160 ? i - 160 : 0, to = i + len + 160 < got ? i + len + 160 : got;
            std::string ctx = Strings(&buf[from], to - from, i - from, len, tag);
            bool isNear = name && ctx.find(name) != std::string::npos; if (isNear) nameHits++;
            printf("%s %-6s %p %s%s\n", tag, kind, (void*)((uintptr_t)m.BaseAddress + i), isNear ? "[NAME NEAR] " : "", ctx.c_str());
        }
    }
    printf("hits %d (name near: %d)\n", hits, nameHits);
    return 0;
}
