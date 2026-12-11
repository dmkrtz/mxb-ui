#pragma once
#include <array>
#include <cmath>
#include <algorithm>

// Native game matrices are row-major, column vectors, translation at 3/7/11.
namespace rigpose {
struct Vec { float x, y, z; };
using Mat = std::array<float, 16>;
inline Vec sub(Vec a, Vec b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
inline float dot(Vec a, Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline Vec cross(Vec a, Vec b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
inline Vec norm(Vec a) { float n=std::sqrt(dot(a,a)); return n>1e-7f ? Vec{a.x/n,a.y/n,a.z/n}:Vec{0,0,0}; }
inline Mat identity() { return {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}; }
inline Mat mul(const Mat& a, const Mat& b) {
    Mat o{};
    for(int r=0;r<4;++r) for(int c=0;c<4;++c) for(int k=0;k<4;++k) o[4*r+c]+=a[4*r+k]*b[4*k+c];
    return o;
}
inline Vec vector(const Mat& a, Vec v) { return {a[0]*v.x+a[1]*v.y+a[2]*v.z,a[4]*v.x+a[5]*v.y+a[6]*v.z,a[8]*v.x+a[9]*v.y+a[10]*v.z}; }
inline void position(Mat& a, Vec p) { a[3]=p.x;a[7]=p.y;a[11]=p.z; }
inline bool inverse(const Mat& a, Mat& b) {
    const float d=a[0]*(a[5]*a[10]-a[6]*a[9])-a[1]*(a[4]*a[10]-a[6]*a[8])+a[2]*(a[4]*a[9]-a[5]*a[8]);
    if (!std::isfinite(d) || std::fabs(d)<1e-8f) return false;
    b=identity();
    b[0]=(a[5]*a[10]-a[6]*a[9])/d;b[1]=(a[2]*a[9]-a[1]*a[10])/d;b[2]=(a[1]*a[6]-a[2]*a[5])/d;
    b[4]=(a[6]*a[8]-a[4]*a[10])/d;b[5]=(a[0]*a[10]-a[2]*a[8])/d;b[6]=(a[2]*a[4]-a[0]*a[6])/d;
    b[8]=(a[4]*a[9]-a[5]*a[8])/d;b[9]=(a[1]*a[8]-a[0]*a[9])/d;b[10]=(a[0]*a[5]-a[1]*a[4])/d;
    Vec p=vector(b,{a[3],a[7],a[11]});position(b,{-p.x,-p.y,-p.z});return true;
}
inline Mat yaw(float radians) { float c=std::cos(radians),s=std::sin(radians);return {c,0,s,0, 0,1,0,0, -s,0,c,0, 0,0,0,1}; }
inline Mat align(Vec from, Vec to) {
    if(dot(from,from)<1e-10f || dot(to,to)<1e-10f)return identity();
    Vec a=norm(from),b=norm(to);float c=std::clamp(dot(a,b),-1.f,1.f);Vec v=cross(a,b);
    if(c<-.9999f) {
        Vec n=norm(cross(a,std::fabs(a.x)<.8f?Vec{1,0,0}:Vec{0,1,0}));
        return {2*n.x*n.x-1,2*n.x*n.y,2*n.x*n.z,0, 2*n.y*n.x,2*n.y*n.y-1,2*n.y*n.z,0, 2*n.z*n.x,2*n.z*n.y,2*n.z*n.z-1,0, 0,0,0,1};
    }
    float k=1.f/(1.f+c);
    return {c+v.x*v.x*k,v.x*v.y*k-v.z,v.x*v.z*k+v.y,0, v.y*v.x*k+v.z,c+v.y*v.y*k,v.y*v.z*k-v.x,0, v.z*v.x*k-v.y,v.z*v.y*k+v.x,c+v.z*v.z*k,0, 0,0,0,1};
}
}
