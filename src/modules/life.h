#pragma once
// Lifetime of the core module (hot reload): every background thread of the
// core is started with life::spawn, long loops check life::quitting(), and the
// unload waits until no such thread runs any more - only then the module may
// be freed (else its code would vanish under a running thread).
#include <atomic>
#include <thread>
#include <utility>

namespace life {
inline std::atomic<bool> g_quit{false};
inline std::atomic<int> g_running{0};      // spawned threads still running
inline std::atomic<int> g_inside{0};       // game threads inside our hooks / window procedure

inline bool quitting() { return g_quit; }

template <class F>
void spawn(F f) {
    ++g_running;
    std::thread([f = std::move(f)]() mutable {
        f();
        --g_running;
    }).detach();
}

// RAII: a game thread runs our code (hooks that call back into the game).
struct Inside {
    Inside() { ++g_inside; }
    ~Inside() { --g_inside; }
};
}
