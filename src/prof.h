// Sampling profile of the game's render thread (htmlui.ini: prof=1, a measuring tool - off by default, costs nothing then).
// A helper thread stops the render thread about every millisecond, reads where it is (the instruction pointer) and
// lets it go on; every 8000 samples the log says in which module the thread was (the game, the graphics driver, this
// core ...) and in which 64-byte blocks of this core (to be looked up in dist\obj\core.map, tools\prof-map.js).
// The thread is stopped only for the read; everything that allocates happens after it is running again.
#pragma once
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include <map>
#include <algorithm>

namespace prof {
typedef void (*LogFn)(const char*, ...);
struct Ctx { HANDLE thread; LogFn log; const char* (*tag)(); void (*stats)(); };

static HMODULE ModuleOf(uintptr_t a) {
    MEMORY_BASIC_INFORMATION mbi;
    return VirtualQuery((void*)a, &mbi, sizeof mbi) ? (HMODULE)mbi.AllocationBase : nullptr;
}
static DWORD WINAPI Run(LPVOID p) {
    Ctx c = *(Ctx*)p; delete (Ctx*)p;
    HMODULE self = nullptr; GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (const char*)&Run, &self);
    HANDLE tm = CreateWaitableTimerExW(nullptr, nullptr, 0x2 /*CREATE_WAITABLE_TIMER_HIGH_RESOLUTION*/, TIMER_ALL_ACCESS);
    if (!tm) tm = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    LARGE_INTEGER due; due.QuadPart = -10000;   // 1 ms
    const size_t N = 8000;
    std::vector<uintptr_t> rips; rips.reserve(N);
    Sleep(3000);
    c.log("prof: sampling the render thread (%u samples a block)", (unsigned)N);
    for (;;) {
        rips.clear();
        const ULONGLONG t0 = GetTickCount64();
        while (rips.size() < N) {
            SetWaitableTimer(tm, &due, 0, nullptr, nullptr, FALSE); WaitForSingleObject(tm, 50);
            if (SuspendThread(c.thread) == (DWORD)-1) continue;
            CONTEXT cx; cx.ContextFlags = CONTEXT_CONTROL;
            const bool ok = GetThreadContext(c.thread, &cx) != 0;
            ResumeThread(c.thread);
            if (ok) rips.push_back((uintptr_t)cx.Rip);
        }
        if (c.stats) c.stats();
        const double sec = (GetTickCount64() - t0) / 1000.0;
        std::map<HMODULE, unsigned> byMod; std::map<uintptr_t, unsigned> ours;
        for (uintptr_t r : rips) {
            HMODULE m = ModuleOf(r); byMod[m]++;
            if (m == self) ours[(r - (uintptr_t)self) & ~(uintptr_t)63]++;
        }
        c.log("prof: block of %zu samples in %.1f s, page %s", rips.size(), sec, c.tag ? c.tag() : "?");
        std::vector<std::pair<unsigned, HMODULE>> v; for (auto& kv : byMod) v.push_back({kv.second, kv.first});
        std::sort(v.rbegin(), v.rend());
        for (size_t i = 0; i < v.size() && i < 8; i++) {
            char nm[MAX_PATH] = "?"; if (v[i].second) GetModuleFileNameA(v[i].second, nm, MAX_PATH);
            const char* b = strrchr(nm, '\\');
            c.log("prof:   %5.1f %%  %s%s", 100.0 * v[i].first / rips.size(), b ? b + 1 : nm, v[i].second == self ? "  (this core)" : "");
        }
        std::vector<std::pair<unsigned, uintptr_t>> o; for (auto& kv : ours) o.push_back({kv.second, kv.first});
        std::sort(o.rbegin(), o.rend());
        for (size_t i = 0; i < o.size() && i < 24; i++) c.log("prof:     core+0x%06llx  %5.2f %%", (unsigned long long)o[i].second, 100.0 * o[i].first / rips.size());
    }
    return 0;
}
static void Start(LogFn log, const char* (*tag)(), void (*stats)() = nullptr) {
    HANDLE th = nullptr;
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &th, THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, 0)) return;
    Ctx* c = new Ctx{th, log, tag, stats};
    CreateThread(nullptr, 0, Run, c, 0, nullptr);
}
}  // namespace prof
