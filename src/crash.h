// MXB-UI crash reports: when the game crashes, a small note of where it crashed is written; at the next start - only when
// MXB-UI or MXB TrackTalk took part in the crash - it becomes an anonymous report (report.h: the same anonymizing, the same report
// service -> a public GitHub issue in dmkrtz/mxb-ui, label "report: crash"). Setting (Features page, config.ini [crash] reports):
// ask after a crash (default), send automatically, off. Crashes of the game alone (or other plugins) are only logged.
//
// The note: exception code, the crashing address and up to 32 frames of the call stack as "module+offset" (module FILE NAMES only,
// no paths), the game version, the plugins that were loaded, how long the game ran. No memory dump, no registers, no data.
// With the note the log of that session goes along (the log of the previous start: htmlui.prev.log - htmlui.cpp keeps it).
//
// The note is written in the crash itself: no heap, no locks, no C runtime that could lock - a few Win32 calls into static buffers.
// Our filter sits in front of whatever the game / other plugins set (checked every few seconds) and hands the crash on to it.
// Included by htmlui.cpp (Log, PostJs, U2W, W2U, ReportFill, g_dataDir ...).
#pragma once
#include <windows.h>
#include <string>

namespace crash {

static LPTOP_LEVEL_EXCEPTION_FILTER s_prev = nullptr;
static bool s_installed = false;
static wchar_t s_file[MAX_PATH] = {};     // <data>\crash-pending.txt
static char s_buf[24576];                 // the note (built in the crash: static, no heap)
static volatile LONG s_inside = 0;
static ULONGLONG s_startTick = 0;
static const char* s_version = "";

// a module that is ours (MXB-UI / TrackTalk): its file name or its folder
static bool OursW(const wchar_t* path) {
    const wchar_t* n = wcsrchr(path, L'\\'); n = n ? n + 1 : path;
    if (!_wcsnicmp(n, L"mxbui_core", 10) || !_wcsnicmp(n, L"tracktalk_core", 14) || !_wcsnicmp(n, L"mxb_htmlui", 10) || !_wcsnicmp(n, L"mxb_tracktalk", 13)) return true;
    static const wchar_t* const kDirs[] = { L"\\mxb_htmlui_data\\", L"\\mxb_tracktalk_data\\", L"\\mxb-ui_data\\", L"\\MXBikesHtmlUI\\", L"\\MXBTrackTalk\\" };
    wchar_t low[MAX_PATH]; size_t i = 0; for (; path[i] && i < MAX_PATH - 1; i++) low[i] = towlower(path[i]); low[i] = 0;
    for (const wchar_t* d : kDirs) { wchar_t ld[64]; size_t k = 0; for (; d[k] && k < 63; k++) ld[k] = towlower(d[k]); ld[k] = 0; if (wcsstr(low, ld)) return true; }
    return false;
}
// "module+0x1234" into out (file name only); returns whether the module is ours
static bool Where(ULONG64 addr, char* out, size_t cap) {
    HMODULE m = nullptr;
    if (!addr || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)addr, &m) || !m) {
        snprintf(out, cap, "?+0x%llx", (unsigned long long)addr); return false;
    }
    wchar_t path[MAX_PATH] = {}; GetModuleFileNameW(m, path, MAX_PATH);
    const wchar_t* n = wcsrchr(path, L'\\'); n = n ? n + 1 : path;
    char nm[96] = {}; WideCharToMultiByte(CP_UTF8, 0, n, -1, nm, sizeof nm - 1, nullptr, nullptr);
    snprintf(out, cap, "%s+0x%llx", nm, (unsigned long long)(addr - (ULONG64)m));
    return OursW(path);
}
static bool Readable(ULONG64 p) {
    MEMORY_BASIC_INFORMATION mi;
    if (!VirtualQuery((LPCVOID)p, &mi, sizeof mi)) return false;
    return mi.State == MEM_COMMIT && !(mi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) && p + 8 <= (ULONG64)mi.BaseAddress + mi.RegionSize;
}
static LONG WINAPI Filter(EXCEPTION_POINTERS* ep) {
    if (InterlockedExchange(&s_inside, 1) == 0 && ep && ep->ExceptionRecord && ep->ContextRecord && s_file[0]) {
        size_t n = 0; bool ours = false; char w[160];
        auto add = [&](const char* fmt, auto... a) { if (n < sizeof s_buf - 1) { int k = snprintf(s_buf + n, sizeof s_buf - n, fmt, a...); if (k > 0) n += (size_t)k < sizeof s_buf - n ? (size_t)k : sizeof s_buf - n - 1; } };
        const EXCEPTION_RECORD* er = ep->ExceptionRecord;
        ours = Where((ULONG64)er->ExceptionAddress, w, sizeof w);
        add("code=0x%08lx\nat=%s\n", er->ExceptionCode, w);
        if (er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2)
            add("access=%s 0x%llx\n", er->ExceptionInformation[0] == 0 ? "read" : er->ExceptionInformation[0] == 1 ? "write" : "execute", (unsigned long long)er->ExceptionInformation[1]);
        // the call stack: unwound from the crash's context with the modules' unwind data (x64)
        CONTEXT c = *ep->ContextRecord;
        for (int i = 0; i < 32 && c.Rip; i++) {
            const bool o = Where(c.Rip, w, sizeof w); ours = ours || o;
            add("frame%d=%s\n", i, w);
            ULONG64 base = 0; PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &base, nullptr);
            if (f) { PVOID hd = nullptr; ULONG64 est = 0; RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &hd, &est, nullptr); }
            else { if (!Readable(c.Rsp)) break; c.Rip = *(ULONG64*)c.Rsp; c.Rsp += 8; }   // (a leaf function: the return address on top)
            if (!Readable(c.Rsp)) break;
        }
        add("ours=%d\nmxbui=%s\nuptime_s=%llu\n", ours ? 1 : 0, s_version, (unsigned long long)((GetTickCount64() - s_startTick) / 1000));
        {   // the game (its EXE's build stamp) and the plugins that were loaded (file names)
            auto* dos = (IMAGE_DOS_HEADER*)GetModuleHandleW(nullptr); auto* nt = (IMAGE_NT_HEADERS*)((BYTE*)dos + dos->e_lfanew);
            add("game_build=0x%08lx\nplugins=", (unsigned long)nt->FileHeader.TimeDateStamp);
            HMODULE mods[256]; DWORD need = 0; int k = 0;
            typedef BOOL (WINAPI* FnEnum)(HANDLE, HMODULE*, DWORD, LPDWORD);
            static FnEnum en = (FnEnum)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "K32EnumProcessModules");
            if (en && en(GetCurrentProcess(), mods, sizeof mods, &need))
                for (DWORD i = 0; i < need / sizeof(HMODULE) && i < 256; i++) {
                    wchar_t path[MAX_PATH] = {}; GetModuleFileNameW(mods[i], path, MAX_PATH);
                    const wchar_t* nm = wcsrchr(path, L'\\'); nm = nm ? nm + 1 : path;
                    const size_t L = wcslen(nm); if (L < 5 || _wcsicmp(nm + L - 4, L".dlo")) continue;   // (the game's plugins: *.dlo)
                    char a[96] = {}; WideCharToMultiByte(CP_UTF8, 0, nm, -1, a, sizeof a - 1, nullptr, nullptr);
                    add("%s%s", k++ ? ", " : "", a);
                }
            add("\n");
        }
        HANDLE h = CreateFileW(s_file, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE) { DWORD wr = 0; WriteFile(h, s_buf, (DWORD)n, &wr, nullptr); FlushFileBuffers(h); CloseHandle(h); }
    }
    return s_prev ? s_prev(ep) : EXCEPTION_CONTINUE_SEARCH;
}
// at the start (not after a reload of the core: the filter of the previous core was removed at its stop)
static void Install(const std::wstring& dataDir, const char* version) {
    if (dataDir.empty() || dataDir.size() + 20 >= MAX_PATH) return;
    wcscpy(s_file, (dataDir + L"crash-pending.txt").c_str());
    s_version = version; s_startTick = GetTickCount64();
    s_prev = SetUnhandledExceptionFilter(Filter); s_installed = true;
}
// every few seconds: the game or another plugin may have set its own filter after ours - ours goes in front again, theirs follows
static void Keep() {
    static ULONGLONG next = 0;
    if (!s_installed || GetTickCount64() < next) return;
    next = GetTickCount64() + 5000;
    LPTOP_LEVEL_EXCEPTION_FILTER cur = SetUnhandledExceptionFilter(Filter);
    if (cur != Filter) { s_prev = cur; Log("crash: another crash handler was set - ours goes first, then that one"); }
}
// the core stops (game exit, reload after an update): the filter must not point into this DLL any more
static void Uninstall() {
    if (!s_installed) return;
    LPTOP_LEVEL_EXCEPTION_FILTER cur = SetUnhandledExceptionFilter(s_prev);
    if (cur != Filter) SetUnhandledExceptionFilter(cur);   // (someone came after us: theirs stays)
    s_installed = false;
}

// ---- the next start: the note of the last crash
struct Pending { bool have = false, ours = false; std::string note, at; };
static Pending ReadPending() {
    Pending p;
    if (!s_file[0]) return p;
    HANDLE h = CreateFileW(s_file, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return p;
    char b[24576]; DWORD rd = 0; ReadFile(h, b, sizeof b - 1, &rd, nullptr); CloseHandle(h); b[rd] = 0;
    p.have = rd > 0; p.note = b; p.ours = p.note.find("\nours=1") != std::string::npos;
    size_t a = p.note.find("at="); if (a != std::string::npos) { size_t e = p.note.find('\n', a); p.at = p.note.substr(a + 3, e == std::string::npos ? std::string::npos : e - a - 3); }
    return p;
}
static void Forget() { if (s_file[0]) DeleteFileW(s_file); }

}  // namespace crash
