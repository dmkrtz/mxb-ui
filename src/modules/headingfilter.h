// Module "Heading dead zone": the filter maths and the controls.txt reading, without any game or Windows dependency (unit-tested in
// test/heading_filter_test.cpp).
//
// The game stores per control (profiles\<profile>\controls.txt) which axis / key drives it. An axis binding looks like
//   CTRL_HEADING C_AXIS <device guid> <axis index> 1 <dead zone> ...
// axis index = the order of controllers\xinput.cfg / dualshock4.cfg: 0 L Stick X, 1 L Stick Y, 2 R Stick X, 3 R Stick Y, 4 L Trigger, 5 R Trigger.
// The game's Settings > Input has no dead zone for Heading; this module filters the axis before the game reads it.
#pragma once
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace headingfilter {

struct Params {
    bool on = false;
    float dz = 0.f;     // dead zone 0..0.5 of the full deflection (Settings: 0..50 %)
    float lin = 1.f;    // linearity 0..2 (1 = linear: shown 100 %); y = x^(1/lin)... see curve()
    float sp = 0.f;     // smooth press 0..100 % (0 = off)
    float sr = 0.f;     // smooth release 0..100 % (0 = off)
};

// A bound axis of Heading (from controls.txt).
struct Binding {
    bool axis = false;        // Heading is on an axis at all (a key / button binding stays as it is)
    std::string guid;         // lower case, as in the file
    int index = -1;           // 0..5
    bool shared = false;      // another control uses the same axis of the same device - filtering it would change that one too
    bool oneSided() const { return index >= 4; }   // triggers: 0..1 (rest = 0)
};

// dead zone around 0, then rescale so the full deflection is still reached; linearity curve on the result
inline float curve(float a /*0..1*/, float dz, float lin) {
    if (dz >= 0.999f) return 0.f;
    if (a <= dz) return 0.f;
    float y = (a - dz) / (1.f - dz);
    if (y > 1.f) y = 1.f;
    if (lin > 0.001f && std::fabs(lin - 1.f) > 0.001f) y = std::pow(y, 1.f / lin);   // lin > 1: more sensitive near the centre, < 1: softer
    return y;
}
// smoothing in percent: 0 = none, 100 = slowest (400 ms time constant); press = away from the centre, release = back to it
inline float tauMs(float v) { return v <= 0.f ? 0.f : (v > 100.f ? 100.f : v) * 4.f; }

struct State { float cur = 0.f; unsigned t = 0; bool init = false; };

// x: -1..1 (or 0..1 one-sided); returns the filtered value; now in ms
inline float apply(float x, const Params& p, State& s, unsigned now) {
    const float a = std::fabs(x);
    float y = curve(a, p.dz, p.lin);
    float t = x < 0.f ? -y : y;
    if (!s.init) { s.init = true; s.cur = t; s.t = now; return t; }
    const unsigned dtMs = now - s.t; s.t = now;
    const bool press = std::fabs(t) > std::fabs(s.cur) + 1e-4f;
    const float tau = tauMs(press ? p.sp : p.sr);
    if (tau <= 0.f) { s.cur = t; return s.cur; }
    const float k = dtMs > 500 ? 1.f : 1.f - std::exp(-(float)dtMs / tau);   // (a long pause: straight to the target)
    s.cur += (t - s.cur) * k;
    return s.cur;
}

inline std::string lower(std::string s) { for (auto& c : s) c = (char)tolower((unsigned char)c); return s; }

// "CTRL_X C_AXIS <guid> <axis> ..." -> true and the pieces
inline bool parseAxisLine(const char* line, std::string& name, std::string& guid, int& axis) {
    char n[48] = "", k[16] = "", g[80] = ""; int a = -1;
    if (sscanf(line, "%*d %47s %15s %79s %d", n, k, g, &a) != 4) {
        if (sscanf(line, "%47s %15s %79s %d", n, k, g, &a) != 4) return false;   // (without the leading line number)
    }
    if (strcmp(k, "C_AXIS") != 0) return false;
    name = n; guid = lower(g); axis = a; return true;
}

// the whole file (text): the binding of CTRL_HEADING and whether another control shares the axis
inline Binding parseControls(const std::string& text) {
    Binding b;
    std::string nm, g; int ax = 0;
    // pass 1: Heading
    for (size_t p = 0; p <= text.size();) {
        size_t e = text.find('\n', p); if (e == std::string::npos) e = text.size();
        const std::string ln = text.substr(p, e - p); p = e + 1;
        if (parseAxisLine(ln.c_str(), nm, g, ax) && nm == "CTRL_HEADING") { b.axis = ax >= 0 && ax <= 5; b.guid = g; b.index = ax; break; }

    }
    if (!b.axis) return b;
    for (size_t p = 0; p <= text.size();) {
        size_t e = text.find('\n', p); if (e == std::string::npos) e = text.size();
        const std::string ln = text.substr(p, e - p); p = e + 1;
        if (parseAxisLine(ln.c_str(), nm, g, ax) && nm != "CTRL_HEADING" && nm.rfind("CTRL_", 0) == 0 && g == b.guid && ax == b.index) { b.shared = true; break; }
    }
    return b;
}

}  // namespace headingfilter
