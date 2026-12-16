// Module "Heading dead zone" (runtime part, see headingfilter.h for the maths): filters the axis that Heading is bound to, before the game
// reads it - DirectInput devices (dimouse padFilter) and the game's XInput plugin (htmlui GameXInputGetState). Off = nothing is touched.
#pragma once
#include <string>

namespace headingmod {
void setSavePath(const std::string& savePath);            // Documents\PiBoSo\MX Bikes (global.ini lastprofile -> profiles\<p>\controls.txt)
void configure(bool on, float dz, float lin, float sp, float sr);   // dz 0..0.5, lin 0..2 (1 = linear), sp / sr 0..100 % (0 = no smoothing)
bool enabled();
// 0 = off, 1 = Heading is not on an axis (nothing to filter), 2 = filtering, 3 = another control uses the same axis (not filtered)
int status();
void filterXInput(unsigned char* lt, unsigned char* rt, short* lx, short* ly, short* rx, short* ry, unsigned pad);
void filterDI(void* dev, unsigned long cb, void* data);   // DIJOYSTATE / DIJOYSTATE2 of one of the game's devices
}  // namespace headingmod
