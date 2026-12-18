#include "skeleton.h"
#include "life.h"
#include "safemem.h"

#include <windows.h>

#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>
#include <algorithm>
#include <thread>

void logf(const char* fmt, ...);

namespace skeleton {
namespace {

const size_t kNode = 1016;        // node size
const size_t kMatrix = 256;       // final matrix offset inside a node

std::mutex g_mx;
std::vector<const char*> g_bones, g_bike;   // node addresses
std::atomic<bool> g_scanning{false}, g_scanned{false};
// The bones don't move in the menus: read once after a scan, then kept.
std::vector<Point> g_boneCache, g_bikeCache;

bool safeRead(const void* p, void* out, size_t n) { return safemem::read(p, out, n); }
// A node name: printable, NUL-terminated, at least 3 characters.
bool nodeName(const char* node, char* out, size_t cap) {
    char b[48];
    if (!safeRead(node, b, sizeof b)) return false;
    size_t n = 0;
    while (n < sizeof b && b[n] && b[n] >= 32 && b[n] < 127) ++n;
    if (n < 3 || n >= sizeof b || b[n] != 0) return false;
    if (out) { const size_t k = n < cap - 1 ? n : cap - 1; memcpy(out, b, k); out[k] = 0; }
    return true;
}
bool nodeMatrix(const char* node, float m[16]) {
    if (!safeRead(node + kMatrix, m, sizeof(float) * 16)) return false;
    if (fabsf(m[15] - 1) > 1e-4f || fabsf(m[12]) > 1e-4f || fabsf(m[13]) > 1e-4f || fabsf(m[14]) > 1e-4f) return false;
    for (int i = 0; i < 16; ++i) if (!(fabsf(m[i]) < 100.f)) return false;
    return true;
}
// All consecutive nodes around `at` (same stride) that have a name and a matrix.
std::vector<const char*> walk(const char* at) {
    const char* first = at;
    for (int i = 0; i < 400; ++i) {
        float m[16];
        if (!nodeName(first - kNode, nullptr, 0) || !nodeMatrix(first - kNode, m)) break;
        first -= kNode;
    }
    std::vector<const char*> out;
    for (const char* p = first; out.size() < 600; p += kNode) {
        float m[16];
        if (!nodeName(p, nullptr, 0) || !nodeMatrix(p, m)) break;
        out.push_back(p);
    }
    return out;
}
// Next occurrence of needle in [p, end), searched in place (memory can go
// away under us: guarded). key = an uncommon character of the needle.
// (MinGW: no __try - the region is copied in chunks with a guarded read, then searched in the copy)
const char* findIn(const char* p, const char* end, const char* needle, size_t len, size_t keyAt) {
    static thread_local std::vector<char> buf;
    const size_t kChunk = 1 << 20;
    buf.resize(kChunk + len);
    while (p + len <= end) {
        size_t n = (size_t)(end - p); if (n > kChunk + len) n = kChunk + len;
        if (!safemem::read(p, buf.data(), n)) return nullptr;
        const char* b = buf.data();
        const char key = needle[keyAt];
        const char* q = b;
        while (q + len <= b + n) {
            const char* k = (const char*)memchr(q + keyAt, key, (b + n - len + 1) - q);
            if (!k) break;
            const char* c = k - keyAt;
            if (!memcmp(c, needle, len)) return p + (c - b);
            q = c + 1;
        }
        if (n < kChunk + len) return nullptr;
        p += kChunk;
    }
    return nullptr;
}
// Scans the committed, writable private memory of this process for a name,
// on all cores (regions are handed out one by one). onHit is called one at a
// time; returning false stops the search.
template <class Fn>
void scanFor(const char* needle, size_t keyAt, Fn onHit, bool urgent = false) {
    const size_t len = strlen(needle) + 1;
    struct R { const char* b; size_t n; };
    std::vector<R> regs;
    MEMORY_BASIC_INFORMATION mbi;
    for (const char* a = nullptr; VirtualQuery(a, &mbi, sizeof mbi); a = (const char*)mbi.BaseAddress + mbi.RegionSize) {
        if (mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE && (mbi.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)) &&
            !(mbi.Protect & PAGE_GUARD) && mbi.RegionSize <= (512u << 20))
            regs.push_back({(const char*)mbi.BaseAddress, mbi.RegionSize});
        if ((const char*)mbi.BaseAddress + mbi.RegionSize < a) break;
    }
    std::atomic<size_t> next{0};
    std::atomic<bool> stop{false};
    std::mutex hitMx;
    auto work = [&] {
        for (size_t i; !stop && !life::quitting() && (i = next++) < regs.size();) {
            const char* rb = regs[i].b, * re = rb + regs[i].n;
            for (const char* p = rb; !stop && (p = findIn(p, re, needle, len, keyAt)); ++p) {
                std::lock_guard<std::mutex> lk(hitMx);
                if (!stop && !onHit(p)) stop = true;
            }
        }
    };
    unsigned n = std::thread::hardware_concurrency();
    n = n < 4 ? 1 : (n > 8 ? 3 : n / 3);   // leave the game its cores
    // urgent (the rider's first search at a game start, he is shown meanwhile): about half of the cores at normal priority -
    // a short burst (the menu is not moving much then) instead of 2+ s of a background search
    const int prio = urgent ? THREAD_PRIORITY_NORMAL : THREAD_PRIORITY_BELOW_NORMAL;
    if (urgent) { const unsigned hc = std::thread::hardware_concurrency(); n = hc < 4 ? 2 : hc / 2; }
    std::vector<std::thread> pool;
    auto low = [&, prio] { SetThreadPriority(GetCurrentThread(), prio); work(); };
    for (unsigned k = 1; k < n; ++k) pool.emplace_back(low);
    SetThreadPriority(GetCurrentThread(), prio);
    work();
    for (auto& t : pool) t.join();
}
bool moving(const char* node) {   // an animated bone (the live skeleton, not a copy)
    float a[16], b[16];
    if (!nodeMatrix(node, a)) return false;
    Sleep(60);
    return nodeMatrix(node, b) && memcmp(a, b, sizeof a) != 0;
}

bool readList(const std::vector<const char*>& nodes, std::vector<Point>& out);
std::string g_ini;
// A static way to the bone array: a pointer in mxbikes.exe's data (rva) to
// an object that points (at off1, level 2) to the array, + delta. Found once
// after a scan, then the bones are there right away at every start.
struct Path { int level = 0; unsigned long long rva = 0; long long off1 = 0, delta = 0; };
bool readPtr(const void* at, const char*& out) { return safeRead(at, &out, sizeof out); }
const char* follow(const Path& p) {
    auto* exe = (const char*)GetModuleHandleA(nullptr);
    const char* q;
    if (!readPtr(exe + p.rva, q) || !q) return nullptr;
    if (p.level == 2 && (!readPtr(q + p.off1, q) || !q)) return nullptr;
    return q + p.delta;
}
bool validBones(const char* first) {
    char n[48];
    return first && nodeName(first, n, sizeof n) && walk(first).size() >= 30;
}
void findPath(const char* first) {
    auto* exe = (const char*)GetModuleHandleA(nullptr);
    auto* nt = (const IMAGE_NT_HEADERS*)(exe + ((const IMAGE_DOS_HEADER*)exe)->e_lfanew);
    const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    const size_t span = 128 * kNode;
    auto inRange = [&](const char* q, const char* lo, size_t n) { return q >= lo && q < lo + n; };
    // heap objects pointing into the array (level 2 candidates), up to a few
    std::vector<std::pair<const char*, long long>> holders;   // (object field address, delta)
    for (int pass = 1; pass <= 2; ++pass) {
        for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
            if (!(sec[i].Characteristics & IMAGE_SCN_MEM_WRITE)) continue;
            const char* b = exe + sec[i].VirtualAddress;
            const size_t n = sec[i].Misc.VirtualSize / 8;
            for (size_t k = 0; k < n; ++k) {
                const char* q;
                if (!readPtr(b + k * 8, q) || !q) continue;
                Path p; p.rva = (unsigned long long)(b + k * 8 - exe);
                if (pass == 1 && inRange(q, first - 64, span)) { p.level = 1; p.delta = first - q; }
                else if (pass == 2) {
                    for (const auto& h : holders)
                        if (inRange(h.first, q, 0x400)) { p.level = 2; p.off1 = h.first - q; p.delta = h.second; break; }
                    if (!p.level) continue;
                } else continue;
                if (follow(p) == first) {
                    char v[96]; snprintf(v, sizeof v, "%d %llx %lld %lld", p.level, p.rva, p.off1, p.delta);
                    WritePrivateProfileStringA("skeleton", "path", v, g_ini.c_str());
                    logf("skeleton: remembered the way to the bones (level %d)", p.level);
                    return;
                }
            }
        }
        if (pass == 1) {   // collect heap pointers into the array for level 2
            MEMORY_BASIC_INFORMATION mbi;
            for (const char* a = nullptr; holders.size() < 64 && VirtualQuery(a, &mbi, sizeof mbi); a = (const char*)mbi.BaseAddress + mbi.RegionSize) {
                if (mbi.State != MEM_COMMIT || mbi.Type != MEM_PRIVATE || !(mbi.Protect & PAGE_READWRITE) || (mbi.Protect & PAGE_GUARD) ||
                    mbi.RegionSize > (512u << 20)) continue;
                const char* rb = (const char*)mbi.BaseAddress;
                for (size_t k = 0; k + 8 <= mbi.RegionSize && holders.size() < 64; k += 8) {
                    const char* q;
                    if (readPtr(rb + k, q) && inRange(q, first - 64, 64 + 8)) holders.push_back({rb + k, first - q});
                }
                if ((const char*)mbi.BaseAddress + mbi.RegionSize < a) break;
            }
        }
    }
    logf("skeleton: no static way to the bones found (they will be searched at each start)");
}
bool fromPath() {
    char v[96] = "";
    if (g_ini.empty()) return false;
    GetPrivateProfileStringA("skeleton", "path", "", v, sizeof v, g_ini.c_str());
    Path p;
    if (sscanf(v, "%d %llx %lld %lld", &p.level, &p.rva, &p.off1, &p.delta) != 4) return false;
    const char* first = follow(p);
    if (!validBones(first)) return false;
    std::vector<const char*> w = walk(first);
    std::vector<Point> bc;
    readList(w, bc);
    std::lock_guard<std::mutex> lk(g_mx);
    g_bones = w; g_boneCache = bc; g_scanned = true;
    return true;
}

void scan() {
    const DWORD t0 = GetTickCount();
    std::vector<const char*> bones, bike;
    const bool quick = fromPath();
    if (quick) { std::lock_guard<std::mutex> lk(g_mx); bones = g_bones; logf("skeleton: %zu bones via the remembered way (%lu ms)", bones.size(), GetTickCount() - t0); }
    // rider first (the smart camera needs it): the array whose head moves
    // (there are copies, e.g. other levels of detail); 'R' is rare in memory
    if (!quick) scanFor("riderRIG_Head", 5, [&](const char* p) {
        std::vector<const char*> w = walk(p);
        if (w.size() < 30) return true;
        float m[16];
        if (!nodeMatrix(p, m) || fabsf(m[7]) < 0.05f) return true;   // all-zero copies
        const bool live = moving(p);
        if (bones.empty() || live) bones = w;
        return !live;
    }, !g_scanned);
    if (!quick) {
        std::vector<Point> bc;
        if (!bones.empty()) readList(bones, bc);
        {
            std::lock_guard<std::mutex> lk(g_mx);
            g_bones = bones; g_boneCache = bc;
            g_scanned = true;
        }
        logf("skeleton: %zu bones (%lu ms)", bones.size(), GetTickCount() - t0);
        (void)&findPath;   // (pointer path search: found none, cost a full memory pass - off)
    }
}
std::atomic<bool> g_wantBike{false}, g_bikeScanning{false};
void scanBike() {
    const DWORD t0 = GetTickCount();
    std::vector<const char*> bike;
    for (const char* key : {"steer", "rsusp", "fsusp", "chassis", "rwheel", "fwheel", "swingarm"}) {
        scanFor(key, 0, [&](const char* p) {
            std::vector<const char*> w = walk(p);
            if (w.empty()) return true;
            for (const char* n : w) if (std::find(bike.begin(), bike.end(), n) == bike.end()) bike.push_back(n);
            return false;
        });
    }
    std::vector<Point> kc;
    if (!bike.empty()) readList(bike, kc);
    std::lock_guard<std::mutex> lk(g_mx);
    g_bike = bike; g_bikeCache = kc;
    logf("skeleton: %zu bike nodes (%lu ms)", bike.size(), GetTickCount() - t0);
}

bool readList(const std::vector<const char*>& nodes, std::vector<Point>& out) {
    out.clear();
    for (const char* n : nodes) {
        Point pt;
        char name[48];
        float m[16];
        if (!nodeName(n, name, sizeof name) || !nodeMatrix(n, m)) return false;
        pt.name = name;
        pt.p[0] = m[11]; pt.p[1] = m[7]; pt.p[2] = m[3];   // model (x, y, z) -> reference (z, y, x)
        out.push_back(pt);
    }
    return !out.empty();
}

}  // namespace

void rescan() {
    if (g_scanning.exchange(true)) return;
    life::spawn([] { scan(); g_scanning = false; });
}

bool read(std::vector<Point>& bones, std::vector<Point>& bikeNodes) {
    if (!g_scanned) { rescan(); return false; }
    std::vector<const char*> b, k;
    { std::lock_guard<std::mutex> lk(g_mx); b = g_bones; k = g_bike; bikeNodes = g_bikeCache; }
    // the addresses are kept; the pose is read now (another animation = other positions)
    if (!b.empty() && !readList(b, bones)) { bones.clear(); rescan(); }   // moved: find again
    if (!k.empty()) readList(k, bikeNodes);
    return !bones.empty() || !bikeNodes.empty();
}
void wantBikeNodes() {
    if (!g_scanned || g_bikeScanning.exchange(true)) return;
    { std::lock_guard<std::mutex> lk(g_mx); if (!g_bike.empty()) { g_bikeScanning = false; return; } }
    life::spawn([] { scanBike(); g_bikeScanning = false; });
}
void setConfig(const std::string& ini) { g_ini = ini; }
bool ready() { std::lock_guard<std::mutex> lk(g_mx); return g_scanned && !g_bones.empty(); }
bool ownsBoneArray(const void* nodes, int count) {
    std::lock_guard<std::mutex> lk(g_mx);
    if (g_bones.empty() || count < 30 || count > 512) return false;
    const uintptr_t begin = (uintptr_t)nodes, bone = (uintptr_t)g_bones.front();
    return bone >= begin && bone < begin + size_t(count) * kNode && (bone - begin) % kNode == 0;
}

static bool zeroRotation(char* node) {
    // both matrices of the bone: +0xc0 (used for the skinned mesh) and the final one at +0x100
    for (int off : {0xc0, 0x100}) {
        float m[16];
        if (!safemem::read(node + off, m, sizeof m)) return false;
        m[0] = m[1] = m[2] = m[4] = m[5] = m[6] = m[8] = m[9] = m[10] = 0;
        if (!safemem::write(node + off, m, sizeof m)) return false;
    }
    return true;
}
void collapseRider() {
    std::unique_lock<std::mutex> lk(g_mx, std::try_to_lock);   // (never wait on the render thread)
    if (!lk.owns_lock()) return;
    for (const char* n : g_bones) if (!zeroRotation(const_cast<char*>(n))) return;
}

}  // namespace skeleton
