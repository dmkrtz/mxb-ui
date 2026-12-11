#pragma once
#include <string>
#include <cmath>
namespace idle_animation {
inline int durationMs(int frames,int fps) {
    if(frames<2 || frames>1000000 || fps<1 || fps>240)return 0;
    return (int)std::lround((frames-1)*1000.0/fps);
}
void configure(bool enabled,int fps);
void tick(bool inEvent);
void stop();
std::string status();
}
