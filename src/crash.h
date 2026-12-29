// MXB-UI crash reports: when the game crashes, a small note of where it crashed is written; at the next start it becomes an anonymous
// report (report.h: the same anonymizing, the same report service -> a public GitHub issue in dmkrtz/mxb-ui, label "report: crash").
// Setting (Features page, config.ini [crash] reports): ask after a crash (default), send automatically, off. Automatically = only for
// a crash in which MXB-UI or MXB TrackTalk took part; a crash of the game alone (or of other plugins) is always only ASKED, never
// sent by itself; off sends nothing.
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
#include <atomic>
#include <string>

namespace crash {

static std::atomic<LPTOP_LEVEL_EXCEPTION_FILTER> s_prev{nullptr};
static bool s_installed = false;
static wchar_t s_file[MAX_PATH] = {};     // <data>\crash-pending.txt
static char s_buf[24576];                 // the note (built in the crash: static, no heap)
static volatile LONG s_inside = 0;
static ULONGLONG s_startTick = 0;
static const char* s_version = "";
static int loaderVersion = 0, priorStartupFaults = 0;
static int StartupFaults(const std::string& note) {
    if (note.find("\nmxbui=" MXBUI_VERSION "\n") == std::string::npos) return 0;
    for (int n : {3, 2, 1})
        if (note.find("\nui_startup_faults=" + std::to_string(n) + "\n") != std::string::npos) return n;
    return 0;
}
static volatile LONG recoveries = 0, lastAction = 0, webFaults = 0, glFallbacks = 0;
static const char* FaultModule(const char* w) {
    if (!_strnicmp(w, "mxbui_core", 10)) return "MXBUI_CORE";
    if (!_strnicmp(w, "mxb_htmlui.dlo+", 15)) return "MXBUI_LOADER";
    if (!_strnicmp(w, "tracktalk_core", 14) || !_strnicmp(w, "mxb_tracktalk.", 14)) return "TRACKTALK";
    if (!_strnicmp(w, "mxbikes.exe+", 12)) return "GAME";
    if (!_strnicmp(w, "nvoglv64.dll+", 13) || !_strnicmp(w, "atio6axx.dll+", 13) ||
        !_strnicmp(w, "ig9icd64.dll+", 13)) return "GPU_DRIVER";
    return "UNKNOWN";
}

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
    wchar_t path[MAX_PATH] = {}; GetModuleFileNameW(m, path, MAX_PATH - 1);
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
    // A second plugin can chain back to this filter. Guard forwarding as well as writing.
    if (InterlockedExchange(&s_inside, 1) != 0) return EXCEPTION_CONTINUE_SEARCH;
    struct Reset { ~Reset() { InterlockedExchange(&s_inside, 0); } } reset;
    if (ep && ep->ExceptionRecord && ep->ContextRecord && s_file[0]) {
        size_t n = 0; bool ours = false; char w[160];
        auto add = [&](const char* fmt, auto... a) { if (n < sizeof s_buf - 1) { int k = snprintf(s_buf + n, sizeof s_buf - n, fmt, a...); if (k > 0) n += (size_t)k < sizeof s_buf - n ? (size_t)k : sizeof s_buf - n - 1; } };
        const EXCEPTION_RECORD* er = ep->ExceptionRecord;
        ours = Where((ULONG64)er->ExceptionAddress, w, sizeof w);
        add("code=0x%08lx\nat=%s\n", er->ExceptionCode, w);
        add("fault_module=%s\nloader=%d\nwebview_rebuilds=%ld\nlast_ui_event=%ld\n",
            FaultModule(w), loaderVersion, recoveries, lastAction);
        add("webview_faults=%ld\ngraphics_fallbacks=%ld\n", webFaults, glFallbacks);
        if (GetTickCount64() - s_startTick < 60000 && (!_strnicmp(w, "mxbui_core", 10) || !_strnicmp(w, "mxb_htmlui.dlo+", 15)))
            add("ui_startup_faults=%d\n", priorStartupFaults >= 2 ? 3 : priorStartupFaults + 1);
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
                    wchar_t path[MAX_PATH] = {}; GetModuleFileNameW(mods[i], path, MAX_PATH - 1);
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
    const auto previous = s_prev.load();
    return previous && previous != Filter ? previous(ep) : EXCEPTION_CONTINUE_SEARCH;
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
    LPTOP_LEVEL_EXCEPTION_FILTER cur = SetUnhandledExceptionFilter(s_prev.load());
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

// ---- known patterns: crashes that MXB Runtime Fixes (mxb_fixes.dlo, repo dmkrtz/mxb-runtime-fixes) fixes
// A pattern = a game build (the EXE's link time, "game_build=" of the note) + where the crash is: a function range of mxbikes.exe
// ("at=" - the first frame) or a return address anywhere on the stack ("frame<N>="). The offsets are the ones of the fixes (analysis\crash-2026-12-18):
// the same code sits at other offsets in the Steam and in the standalone build. Another game build = no known pattern (nothing is guessed).
// "id" is the module's key in mxb_fixes.ini [modules] (enabled by default in Runtime Fixes 1.0.15).
struct Known { const char* id; const char* title; const char* issue; unsigned long build; bool anyFrame; unsigned long lo, hi; };
static const Known kKnown[] = {
    // Steam beta21g (0x6b09c7ba). Match specific faults before broader ranges.
    { "crash_anim_phase",      "an invalid animation phase while riding",          "#36", 0x6b09c7ba, false, 0x268700, 0x268701 },
    { "crash_texture_null",    "a missing mip level buffer while loading",        "#38", 0x6b09c7ba, false, 0x25619f, 0x2561a0 },
    { "crash_ground_nan",      "an invalid rider position in terrain lookup",     "#40", 0x6b09c7ba, false, 0x1f1ba3, 0x1f1ba4 },
    { "crash_join_bike",       "joining a server (bike check of the Join button)", "#18", 0x6b09c7ba, false, 0x4580,   0x4652 },
    { "crash_texture_null",    "a texture without pixel data (while loading)",     "#20", 0x6b09c7ba, false, 0x256120, 0x256220 },
    { "crash_tyre_lookup",     "an unknown tyre type (loading a bike)",            "#30", 0x6b09c7ba, true,  0x41b78,  0x41b79 },
    { "crash_trainer_cleanup", "leaving or cancelling a server join",              "#33", 0x6b09c7ba, false, 0x11d6cf, 0x11d6e0 },
    // standalone beta21g (0x6b09d01a)
    { "crash_join_bike",       "joining a server (bike check of the Join button)", "#18", 0x6b09d01a, false, 0x45c0,   0x4692 },
    { "crash_texture_null",    "a texture without pixel data (while loading)",     "#20", 0x6b09d01a, false, 0x256670, 0x256770 },
    { "crash_tyre_lookup",     "an unknown tyre type (loading a bike)",            "#30", 0x6b09d01a, true,  0x42088,  0x42089 },
    { "crash_trainer_cleanup", "leaving or cancelling a server join",              "#33", 0x6b09d01a, false, 0x11e17b, 0x11e1be },
};
// the offset of a "mxbikes.exe+0x1234" value (the game's own EXE only), or -1
static long long GameOffset(const std::string& v) {
    if (v.size() < 15 || _strnicmp(v.c_str(), "mxbikes.exe+0x", 14) != 0) return -1;
    return (long long)strtoull(v.c_str() + 14, nullptr, 16);
}
static std::string NoteValue(const std::string& note, const std::string& key) {   // "key=value" at the start of a line
    size_t p = 0;
    while ((p = note.find(key, p)) != std::string::npos) {
        if (p == 0 || note[p - 1] == '\n') { size_t e = note.find('\n', p + key.size()); return note.substr(p + key.size(), e == std::string::npos ? std::string::npos : e - p - key.size()); }
        p += key.size();
    }
    return "";
}
static bool HasPlugin(const std::string& note, const char* name) {
    const auto plugins = NoteValue(note, "plugins=");
    size_t i = 0;
    while (i < plugins.size()) {
        const auto end = plugins.find(',', i);
        auto file = plugins.substr(i, end == std::string::npos ? end : end-i);
        const auto start = file.find_first_not_of(" \t");
        if (start != std::string::npos) {
            file.erase(file.find_last_not_of(" \t\r") + 1);
            if (start < file.size() && !_stricmp(file.c_str()+start, name)) return true;
        }
        if (end == std::string::npos) break;
        i = end+1;
    }
    return false;
}
// the known pattern of a crash note, or nullptr
static const Known* Match(const std::string& note) {
    const std::string gb = NoteValue(note, "game_build=");
    if (gb.empty()) return nullptr;
    const unsigned long build = strtoul(gb.c_str(), nullptr, 16);
    for (const Known& k : kKnown) {
        if (k.build != build) continue;
        if (!k.anyFrame) { const long long o = GameOffset(NoteValue(note, "at=")); if (o >= (long long)k.lo && o < (long long)k.hi) return &k; continue; }
        for (int i = 0; i < 32; i++) {
            const long long o = GameOffset(NoteValue(note, "frame" + std::to_string(i) + "="));
            if (o >= (long long)k.lo && o < (long long)k.hi) return &k;
        }
    }
    return nullptr;
}
// MXB Runtime Fixes is in the plugins folder and the module is on (config: the plugins folder's mxb_fixes\mxb_fixes.ini, or - when that
// folder is not writable - %LOCALAPPDATA%\MXBRuntimeFixes\mxb_fixes.ini; a key that is not there = the module's default: on)
enum class Fix { Missing, Off, On };
static Fix FixState(const std::wstring& pluginDir, const char* id) {
    std::wstring plug = pluginDir; while (!plug.empty() && (plug.back() == L'\\' || plug.back() == L'/')) plug.pop_back();
    if (plug.empty() || GetFileAttributesW((plug + L"\\mxb_fixes.dlo").c_str()) == INVALID_FILE_ATTRIBUTES) return Fix::Missing;
    std::wstring ini = plug + L"\\mxb_fixes\\mxb_fixes.ini";
    if (GetFileAttributesW(ini.c_str()) == INVALID_FILE_ATTRIBUTES) {
        wchar_t la[MAX_PATH] = {};
        if (GetEnvironmentVariableW(L"LOCALAPPDATA", la, MAX_PATH)) ini = std::wstring(la) + L"\\MXBRuntimeFixes\\mxb_fixes.ini";
    }
    wchar_t w[64] = {}; MultiByteToWideChar(CP_UTF8, 0, id, -1, w, 63);
    return GetPrivateProfileIntW(L"modules", w, 1, ini.c_str()) ? Fix::On : Fix::Off;
}

}  // namespace crash
