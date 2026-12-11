// Test only: runs src/gameassets.h outside the game.  gameassets_test <game folder\> <out img folder\>
#include <windows.h>
#include <string>
#include <vector>
#include <stdio.h>
static void Log(const char* fmt, ...) { va_list a; va_start(a, fmt); vprintf(fmt, a); va_end(a); printf("\n"); }
static std::string W2U(const std::wstring& w) { int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr); std::string s(n > 0 ? n - 1 : 0, '\0'); if (n > 1) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &s[0], n, nullptr, nullptr); return s; }
#include "../src/gameassets.h"
int wmain(int argc, wchar_t** argv) { if (argc < 3) return 1; return gameassets::Ensure(argv[1], argv[2]) ? 0 : 2; }
