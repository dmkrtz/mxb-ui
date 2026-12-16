#include "../src/modules/headingfilter.h"
#include <cassert>
#include <cstdio>
using namespace headingfilter;
static bool near(float a, float b) { return std::fabs(a - b) < 1e-3f; }
int main() {
    Params p; p.on = true; p.dz = 0.2f;
    assert(near(curve(0.1f, 0.2f, 1.f), 0.f));
    assert(near(curve(0.2f, 0.2f, 1.f), 0.f));
    assert(near(curve(1.0f, 0.2f, 1.f), 1.f));          // full deflection stays reachable
    assert(near(curve(0.6f, 0.2f, 1.f), 0.5f));         // rescaled
    assert(near(curve(0.5f, 0.f, 2.f), std::sqrt(0.5f)));
    assert(near(curve(0.3f, 1.f, 1.f), 0.f));           // max dead zone: nothing
    State s; assert(near(apply(-0.5f, p, s, 0), -0.375f));   // sign kept
    p.sp = 50.f; p.sr = 0.f; State s2; apply(0.f, p, s2, 0);
    float v = apply(1.f, p, s2, 100); assert(v > 0.f && v < 1.f);   // smoothed press
    State s3; Params q; q.on = true; apply(0.f, q, s3, 0); assert(near(apply(1.f, q, s3, 1), 1.f));   // smoothing off
    const char* f =
        "9\tCTRL_LEAN C_AXIS 47F219DC-2CB8-4AFC-B670-56C637F64A5A 0 1 0.2 0 0 0 0 0 0 0 0 0\n"
        "10\tCTRL_FBLEAN C_AXIS 47f219dc-2cb8-4afc-b670-56c637f64a5a 3 1 0.1 0 0 0 0 0 0 1 0 0\n"
        "16\tCTRL_HEADING C_AXIS 47f219dc-2cb8-4afc-b670-56c637f64a5a 2 1 0 0 0 0 0 0 0 0 0 0\n"
        "29\tRPLY_LEFT C_AXIS 47f219dc-2cb8-4afc-b670-56c637f64a5a 2 1 0 0 0 0 0 0 0 0 0 0\n";
    Binding b = parseControls(f);
    assert(b.axis && b.index == 2 && b.guid == "47f219dc-2cb8-4afc-b670-56c637f64a5a" && !b.shared);   // (a replay control on the axis does not count)
    b = parseControls(std::string(f) + "30\tCTRL_LRLEAN C_AXIS 47f219dc-2cb8-4afc-b670-56c637f64a5a 2 1 0\n");
    assert(b.shared);
    b = parseControls("16\tCTRL_HEADING KEY 51 52 0 0 0 0 10 10 0 1 0 0\n"); assert(!b.axis);
    b = parseControls("CTRL_HEADING C_AXIS g 4 1 0\n"); assert(b.axis && b.oneSided());
    puts("heading filter tests ok"); return 0;
}
