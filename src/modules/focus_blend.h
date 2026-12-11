#pragma once
#include <array>
#include <algorithm>
#include <cmath>
struct FocusBlend {
    std::array<float,3> weights{};
    void reset(){weights={0,0,0};}
    void step(float dt,bool active,int subject){
        if(!active){reset();return;}
        subject=std::clamp(subject,1,3);
        const float alpha=1.f-std::exp(-std::clamp(dt,0.f,.1f)/.28f);
        for(int i=0;i<3;++i){const float target=i==subject-1?1.f:0.f;
            weights[i]+=(target-weights[i])*alpha;
            if(std::fabs(weights[i]-target)<.0001f)weights[i]=target;}
    }
    float amount()const{return weights[0]+weights[1]+weights[2];}
};
