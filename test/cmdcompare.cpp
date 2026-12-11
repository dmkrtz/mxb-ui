// Compares the UI API command numbers between Standalone (EXE image) and Steam (memory dump):
// finds code that loads a known string via LEA and reads the nearest "mov ecx, imm32" before it.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include <string>
#include <cstdint>

struct Img { uint8_t* b; size_t n; uint32_t textStart, textSize; };

static Img Map(uint8_t* base, size_t n) {
    Img i{base, n, 0, 0};
    auto nt = (IMAGE_NT_HEADERS64*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto s = IMAGE_FIRST_SECTION(nt);
    for (int k = 0; k < nt->FileHeader.NumberOfSections; k++)
        if (!memcmp(s[k].Name, ".text", 5)) { i.textStart = s[k].VirtualAddress; i.textSize = s[k].Misc.VirtualSize; }
    return i;
}

static void Scan(const Img& im, const char* str, const char* tag) {
    size_t L = strlen(str) + 1;
    std::vector<uint32_t> sr;
    for (size_t i = 0; i + L < im.n; i++) if (!memcmp(im.b + i, str, L) && (i == 0 || im.b[i - 1] == 0)) sr.push_back((uint32_t)i);
    for (uint32_t s : sr) {
        for (uint32_t p = im.textStart; p + 7 < im.textStart + im.textSize; p++) {
            uint8_t* q = im.b + p;
            if (!((q[0] == 0x48 || q[0] == 0x4C) && q[1] == 0x8D && (q[2] & 0xC7) == 0x05)) continue;
            if (p + 7 + *(int32_t*)(q + 3) != s) continue;
            int cmd = -1;
            for (int back = 1; back < 40 && cmd < 0; back++) {
                uint8_t* m = q - back;
                if (m[0] == 0xB9 && m[3] == 0 && m[4] == 0 && m[2] < 0x10) cmd = *(int32_t*)(m + 1);
            }
            int after = -1;
            for (int f = 7; f < 40 && after < 0; f++) { uint8_t* m = q + f; if (m[0] == 0xB9 && m[3] == 0 && m[4] == 0 && m[2] < 0x10) after = *(int32_t*)(m + 1); }
            printf("  %-9s %-16s LEA@%#x  mov ecx before=%#x after=%#x\n", tag, str, p, cmd, after);
        }
    }
}

int main() {
    HMODULE m = LoadLibraryExA("C:\\Program Files\\MX Bikes\\mxbikes.exe", nullptr, DONT_RESOLVE_DLL_REFERENCES);
    auto nt = (IMAGE_NT_HEADERS64*)((uint8_t*)m + ((IMAGE_DOS_HEADER*)m)->e_lfanew);
    Img a = Map((uint8_t*)m, nt->OptionalHeader.SizeOfImage);
    FILE* f = fopen("analysis\\steam\\mxbikes_steam_runtime.bin", "rb");
    fseek(f, 0, SEEK_END); size_t n = ftell(f); fseek(f, 0, SEEK_SET);
    std::vector<uint8_t> buf(n); fread(buf.data(), 1, n, f); fclose(f);
    Img b = Map(buf.data(), n);
    const char* strs[] = {"ID_MULTIPLAYER", "ID_PROFILES", "ID_ERROR", "main_menu", "exit_confirm", "ID_PLACEHOLDER"};
    for (auto s : strs) { Scan(a, s, "Standalone"); Scan(b, s, "Steam"); }
    return 0;
}
