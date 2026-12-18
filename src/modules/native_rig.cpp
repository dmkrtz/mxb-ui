#include "gamescan.h"
#include <algorithm>
#include <string>
#include <vector>
#include "skeleton.h"
#include "rig_pose_math.h"
#include "life.h"
#include "safemem.h"
#include "nativetext.h"
#include <windows.h>
#include <MinHook.h>
#include <atomic>
#include <cstring>
#include <functional>
#include <mutex>
#include <unordered_map>
#include <map>

void logf(const char* fmt, ...);
namespace skeleton {
namespace {
constexpr size_t kStride=1016, kLocal=0xc0, kWorld=0x100;
bool rd(const void* p,void* out,size_t n) { return safemem::read(p,out,n); }
bool wr(void* p,const void* in,size_t n) { return safemem::write(p,in,n); }
template<class T> bool read(const void* p,T& out){return rd(p,&out,sizeof out);}
using Update=int(*)(void*);
Update original=nullptr;
std::atomic<bool> installed{false}, wanted{false};
std::atomic<unsigned long long> updates{0};
struct Pose {
    std::vector<std::string> names;
    std::vector<rigpose::Vec> before,after;
    std::vector<std::pair<int,int>> segments;
    float yaw=0;
};
Pose pose;
std::mutex poseMx, rigsMx;
struct Rig {
    char* nodes=nullptr; char* rig=nullptr;
    std::vector<rigpose::Mat> baseline,written;
    bool applied=false;
    uint64_t frame=~uint64_t(0);
};
// per (object, rig): one object switches between two rigs (its level of detail: 73 / 72 bones) - keyed by the object alone it
// was linked anew on every call (a log line each time, and the pose captured again)
std::map<std::pair<void*,void*>,Rig> rigs;
struct BoneFrame { rigpose::Mat before,after,delta; };
std::unordered_map<std::string,BoneFrame> boneFrames;
std::atomic<void*> masterObject{nullptr};
std::atomic<uint64_t> masterFrame{0};   // the frame (nativetext::frameNumber) in which the master rider object was last handed to the hook
struct Mount {
    char* object=nullptr;char* rig=nullptr;
    rigpose::Mat baseline{},written{};
    bool applied=false;uint64_t frame=~uint64_t(0);
};
std::unordered_map<void*,Mount> mounts;
std::atomic<unsigned long long> mountUpdates{0};
// how many rigs / mounts hold our pose right now: with none and no pose wanted, the hook hands every call straight on (the game
// calls this function very often - Best Laps' category switch hung for minutes while every call read the bones' names)
std::atomic<int> appliedCount{0};
void setApplied(bool& flag,bool v){if(flag!=v){flag=v;appliedCount+=v?1:-1;}}
// what an object is, worked out once per (object, rig, nodes, count) - not per call: 0 other, 1 master, 2 mounted model, 3 rider copy
struct Cls{char* rig=nullptr;char* nodes=nullptr;int count=0;int kind=0;const char* anchor=nullptr;};
std::unordered_map<void*,Cls> classes; std::mutex clsMx;
void dirty(char* rig) { const int zero=0;for(int off:{0xd0,0xd4,0xd8})wr(rig+off,&zero,4); }
bool restore(Rig& r) {
    bool changed=false;
    if(!r.applied)return false;
    for(size_t i=0;i<r.baseline.size();++i) {
        rigpose::Mat now;
        if(read(r.nodes+i*kStride+kLocal,now) && now==r.written[i])
            changed=wr(r.nodes+i*kStride+kLocal,r.baseline[i].data(),64)||changed;
    }
    if(changed)dirty(r.rig);
    setApplied(r.applied,false);return changed;
}
bool restoreMount(Mount& m) {
    if(!m.applied)return false;
    rigpose::Mat current;bool changed=read(m.object+0x11c,current) && current==m.written && wr(m.object+0x11c,m.baseline.data(),64);
    if(changed)dirty(m.rig);setApplied(m.applied,false);return changed;
}
const char* mountBone(char* nodes) {
    char name[64]{};if(!rd(nodes,name,63))return nullptr;
    for(char& c:name)if(c>='A'&&c<='Z')c+=32;
    if(!strcmp(name,"boot_l"))return "riderRIG_LeftAnkle";
    if(!strcmp(name,"boot_r"))return "riderRIG_RightAnkle";
    if(!strcmp(name,"helmet")||!strcmp(name,"goggles")||!strcmp(name,"helmet_cam")||!strcmp(name,"helmetcam"))return "riderRIG_Head";
    // body protection: "protection", and the parts of the full kit ("armour" chest protector, "neckbrace") - MXB-UI 2026-12-06:
    // without them the chest protector stayed floating in the air when the rider walked out
    if(!strcmp(name,"protection")||!strcmp(name,"armour")||!strcmp(name,"armor")||!strcmp(name,"neckbrace"))return "riderRIG_Spine4";
    return nullptr;
}
bool riderCopy(char* nodes,int n) {
    bool head=false,pelvis=false;
    for(int i=0;i<n && !(head&&pelvis);++i){char name[64]{};if(!rd(nodes+i*kStride,name,63))return false;head|=!strcmp(name,"riderRIG_Head");pelvis|=!strcmp(name,"riderRIG_Pelvis");}
    return head&&pelvis;
}
bool closeMatrix(const rigpose::Mat& a,const rigpose::Mat& b) {
    for(size_t i=0;i<16;++i)if(std::fabs(a[i]-b[i])>1e-4f)return false;return true;
}
// A separately skinned/shadow copy may have been populated before or after our
// master pose. Use actual bone deltas, and never apply them twice to a copy
// which already received the posed native matrices.
bool applyCopy(Rig& r,const std::vector<rigpose::Mat>& world) {
    const size_t n=world.size();std::vector<int> parent(n,-1),state(n,0);std::vector<rigpose::Mat> posed(n),local(n);
    std::vector<std::string> names(n);
    for(size_t i=0;i<n;++i) {
        char name[64]{};if(!rd(r.nodes+i*kStride,name,63))return false;names[i]=name;
        int count=0;const int* children=nullptr;
        if(!read(r.nodes+i*kStride+0x290,count)||!read(r.nodes+i*kStride+0x298,children)||count<0||count>512)return false;
        for(int j=0;j<count;++j){int child=-1;if(!read(children+j,child)||child<0||child>=(int)n||child==(int)i)return false;parent[child]=(int)i;}
    }
    std::function<bool(size_t)> build=[&](size_t i) {
        if(state[i]==2)return true;if(state[i]==1)return false;state[i]=1;
        if(parent[i]>=0&&!build(parent[i]))return false;
        rigpose::Mat baseParent;
        if(parent[i]>=0)baseParent=posed[parent[i]];
        else {rigpose::Mat inv;if(!rigpose::inverse(r.baseline[i],inv))return false;baseParent=rigpose::mul(world[i],inv);}
        auto found=boneFrames.find(names[i]);
        if(found!=boneFrames.end())posed[i]=closeMatrix(world[i],found->second.after)?world[i]:rigpose::mul(found->second.delta,world[i]);
        else posed[i]=parent[i]>=0?rigpose::mul(baseParent,r.baseline[i]):world[i];
        rigpose::Mat inv;if(!rigpose::inverse(baseParent,inv))return false;local[i]=rigpose::mul(inv,posed[i]);
        for(float f:local[i])if(!std::isfinite(f)||std::fabs(f)>1000)return false;
        state[i]=2;return true;
    };
    for(size_t i=0;i<n;++i)if(!build(i))return false;
    r.written=local;setApplied(r.applied,true);
    for(size_t i=0;i<n;++i)if(!wr(r.nodes+i*kStride+kLocal,local[i].data(),64)){restore(r);return false;}
    dirty(r.rig);return true;
}
bool apply(Rig& r,const Pose& p,const std::vector<rigpose::Mat>& world) {
    const size_t n=r.baseline.size();
    if(p.names.empty()||p.names.size()!=p.after.size()||p.before.size()!=p.after.size())return false;
    std::vector<int> parent(n,-1),target(n,-1),state(n,0);
    for(size_t i=0;i<n;++i) {
        char name[64]{};if(!rd(r.nodes+i*kStride,name,63))return false;
        for(size_t j=0;j<p.names.size();++j)if(!p.names[j].empty() && p.names[j]==name){target[i]=(int)j;break;}
        int count=0;const int* children=nullptr;
        if(!read(r.nodes+i*kStride+0x290,count)||!read(r.nodes+i*kStride+0x298,children)||count<0||count>512)return false;
        for(int j=0;j<count;++j){int child=-1;if(!read(children+j,child)||child<0||child>=(int)n||child==(int)i)return false;parent[child]=(int)i;}
    }
    // Every unlisted/finger/twist bone follows its REAL parent, retaining the
    // current custom animation and the game's original vertex weights.
    const rigpose::Mat Y=rigpose::yaw(p.yaw);
    rigpose::Mat root=Y;
    rigpose::position(root,rigpose::sub(p.after[0],rigpose::vector(Y,p.before[0])));
    std::vector<rigpose::Mat> posed(n),local(n);
    std::function<bool(size_t)> build=[&](size_t i) {
        if(state[i]==2)return true;if(state[i]==1)return false;state[i]=1;
        if(parent[i]>=0 && !build(parent[i]))return false;
        rigpose::Mat baseParent;
        if(parent[i]>=0)baseParent=posed[parent[i]];
        else {rigpose::Mat inv;if(!rigpose::inverse(r.baseline[i],inv))return false;baseParent=rigpose::mul(world[i],inv);}
        if(target[i]>=0) {
            const int t=target[i];rigpose::Mat rotation=Y;
            for(auto [a,b]:p.segments)if(a==t && a>=0 && b>=0 && a<(int)p.before.size() && b<(int)p.before.size()) {
                rotation=rigpose::mul(rigpose::align(rigpose::vector(Y,rigpose::sub(p.before[b],p.before[a])),rigpose::sub(p.after[b],p.after[a])),Y);break;
            }
            posed[i]=rigpose::mul(rotation,world[i]);rigpose::position(posed[i],p.after[t]);
        } else posed[i]=parent[i]>=0?rigpose::mul(baseParent,r.baseline[i]):rigpose::mul(root,world[i]);
        rigpose::Mat inv;if(!rigpose::inverse(baseParent,inv))return false;
        local[i]=rigpose::mul(inv,posed[i]);
        for(float f:local[i])if(!std::isfinite(f)||std::fabs(f)>1000)return false;
        state[i]=2;return true;
    };
    for(size_t i=0;i<n;++i)if(!build(i))return false;
    // All calculations and validation completed before changing any bone.
    r.written=local;setApplied(r.applied,true);
    for(size_t i=0;i<n;++i)if(!wr(r.nodes+i*kStride+kLocal,local[i].data(),64)){restore(r);return false;}
    dirty(r.rig);return true;
}
int hooked(void* object) {
    // nothing posed and nothing to put back: straight on, without touching any memory (the common case - the game calls this a lot)
    if(!wanted.load(std::memory_order_relaxed) && appliedCount.load(std::memory_order_relaxed)<=0) return original(object);
    life::Inside inside;
    // the object, its rig and its node array: the game is updating exactly these right now - read directly (a system call per value
    // for every call made the hook the slowest part of the frame)
    char* obj=(char*)object;
    const int lod=*(const int*)(obj+0x1e8);
    if(lod<0||lod>8)return original(object);
    char* rig=*(char* const*)(obj+0x1f0+lod*8);
    if(!rig)return original(object);
    const int count=*(const int*)(rig+0x10); char* nodes=*(char* const*)(rig+0x18);
    if(count<1||count>512||!nodes)return original(object);
    const bool master=ownsBoneArray(nodes,count);
    const char* anchor=nullptr;
    if(!master) {   // mounted model / rider copy / other: once per object and rig, not per call
        Cls c; bool have=false;
        {std::lock_guard<std::mutex> g(clsMx);auto it=classes.find(object);if(it!=classes.end()&&it->second.rig==rig&&it->second.nodes==nodes&&it->second.count==count){c=it->second;have=true;}}
        if(!have) {
            c.rig=rig;c.nodes=nodes;c.count=count;c.anchor=mountBone(nodes);
            c.kind=c.anchor?2:(count>=30&&riderCopy(nodes,count))?3:0;
            if(!c.kind) {   // (diagnostic, once per name: models of the rider scene that are not followed)
                static std::mutex lm; static std::vector<std::string> seen; char nm[64]{};
                if(count<30 && rd(nodes,nm,63)){std::lock_guard<std::mutex> g(lm);if(std::find(seen.begin(),seen.end(),std::string(nm))==seen.end()&&seen.size()<64){seen.push_back(nm);logf("native rig: other model '%s' (%d nodes)",nm,count);}}
            }
            std::lock_guard<std::mutex> g(clsMx);if(classes.size()>4096)classes.clear();classes[object]=c;
        }
        anchor=c.anchor;
        if(!c.kind)return original(object);
    }
    if(master){masterObject=object;masterFrame=nativetext::frameNumber();}
    else if(wanted) {
        // Attachments may be evaluated BEFORE the rider draw. Make the native
        // master pose current first, rather than following last frame's bones.
        // The remembered master object is used only when the game handed it to this hook in the current or the previous frame. After a
        // track / scene change the game frees the menu rider; the pointer (and its bone array, which can still look valid in the
        // freed memory) must not be called into any more (crash mxbikes.exe+0x243548 with two core frames above it, issue #34).
        char* source=(char*)masterObject.load();int slod=0,sn=0;char* sr=nullptr;char* sb=nullptr;
        {const uint64_t seen=masterFrame.load(),now=nativetext::frameNumber();
         if(source && (now<seen || now-seen>1)){masterObject.store(nullptr);source=nullptr;}}
        if(source && read(source+0x1e8,slod) && slod>=0 && slod<=8 && read(source+0x1f0+slod*8,sr) && sr &&
           read(sr+0x10,sn) && read(sr+0x18,sb) && ownsBoneArray(sb,sn))hooked(source);
    }
    std::lock_guard<std::mutex> lk(rigsMx);
    if(anchor) {
        Mount& m=mounts[object];
        if(m.object!=obj||m.rig!=rig){setApplied(m.applied,false);m=Mount{};m.object=obj;m.rig=rig;logf("native rig: mounted model '%s' follows %s (all %d nodes)",nodes,anchor,count);}
        if(!wanted||life::quitting()){restoreMount(m);return original(object);}
        const auto found=boneFrames.find(anchor);if(found==boneFrames.end())return original(object);
        if(m.applied&&m.frame==nativetext::frameNumber()&&*(const int*)(rig+0xd0))return original(object);
        restoreMount(m);if(!read(obj+0x11c,m.baseline))return original(object);
        m.written=rigpose::mul(found->second.delta,m.baseline);
        for(float f:m.written)if(!std::isfinite(f)||std::fabs(f)>1000)return original(object);
        if(!wr(obj+0x11c,m.written.data(),64))return original(object);
        setApplied(m.applied,true);m.frame=nativetext::frameNumber();dirty(rig);++mountUpdates;
        return original(object);
    }
    Rig& r=rigs[{object,(void*)rig}];
    if(r.nodes!=nodes || r.rig!=rig || r.baseline.size()!=size_t(count)) {
        setApplied(r.applied,false);r=Rig{};r.nodes=nodes;r.rig=rig;r.baseline.resize(count);r.written.resize(count);
        logf("native rig: %s rider linked (object %p, %d bones)",master?"master":"copied/shadow",object,count);
    }
    if(!wanted || life::quitting()) {restore(r);return original(object);}
    if(r.applied && r.frame==nativetext::frameNumber() && *(const int*)(rig+0xd0)) return original(object); // stable across every render pass
    restore(r);
    for(int i=0;i<count;++i)if(!read(nodes+i*kStride+kLocal,r.baseline[i]))return original(object);
    dirty(rig);const int result=original(object); // obtain the current game's unmodified world pose
    std::vector<rigpose::Mat> world(count);
    for(int i=0;i<count;++i)if(!read(nodes+i*kStride+kWorld,world[i]))return result;
    bool applied=false;
    // Animation-set changes can replace the visible model while the scanned
    // source remains allocated. Pose every complete rider hierarchy directly;
    // its own current bones and weights remain authoritative. A relative delta
    // from the retired source can be identity and leave the new body standing.
    Pose next;{std::lock_guard<std::mutex> lock(poseMx);next=pose;}
    bool alreadyPosed=false;
    if(!master)for(int i=0;i<count;++i) {
        char name[64]{};if(!rd(nodes+i*kStride,name,63))continue;
        if(strcmp(name,"riderRIG_Pelvis"))continue;
        auto source=boneFrames.find(name);
        alreadyPosed=source!=boneFrames.end() &&
            !closeMatrix(source->second.before,source->second.after) &&
            closeMatrix(world[i],source->second.after);
        break;
    }
    applied=alreadyPosed?applyCopy(r,world):apply(r,next,world);
    if(!applied) {static bool warned=false;if(!warned){warned=true;logf("native rig: pose rejected (invalid bone hierarchy or matrix)");}return result;}
    r.frame=nativetext::frameNumber();
    if(updates.fetch_add(1)==0)logf("native rig: first full bone pose applied (%d bones; native skinning follows)",count);
    // Native recursion also rebuilds each skin matrix (world * inverse bind),
    // so all custom weighted meshes and subsequent attachment copies follow.
    const int posedResult=original(object);
    if(master) {
        boneFrames.clear();
        for(int i=0;i<count;++i){char name[64]{};rigpose::Mat after,inv;
            if(rd(nodes+i*kStride,name,63)&&read(nodes+i*kStride+kWorld,after)&&rigpose::inverse(world[i],inv))
                boneFrames[name]=BoneFrame{world[i],after,rigpose::mul(after,inv)};
        }
    }
    return posedResult;
}
}
bool installNativeAnimation() {
    // Found at runtime (every game build): the hierarchy function's prologue reads the
    // object's lod (+0x1e8) and its rig from the table at +0x1f0 - unique in the code.
    auto* target=gamescan::findUnique("40 53 48 83 ec 20 48 63 81 e8 01 00 00 48 8b 9c c1");
    if(!target) {logf("native rig: hierarchy function not found in this game build - animation left off");return false;}
    const bool ok=MH_CreateHook(target,(void*)hooked,(void**)&original)==MH_OK && MH_EnableHook(target)==MH_OK;
    installed=ok;logf("native rig: pre-skinning hierarchy hook %s (exe+0x%llx)",ok?"ready":"failed",gamescan::rva(target));return ok;
}
bool nativeAnimationReady(){return installed;}
bool nativePoseActive(){return wanted;}
bool nativeMasterPosed(){std::lock_guard<std::mutex> lk(rigsMx);return !boneFrames.empty();}
bool readStandingPose(std::vector<Point>& bones) {
    std::lock_guard<std::mutex> lk(rigsMx);bones.clear();
    for(const auto& [name,frame]:boneFrames)bones.push_back(Point{name,{frame.before[11],frame.before[7],frame.before[3]}});
    return !bones.empty();
}
unsigned long long nativePoseUpdates(){return updates;}
unsigned long long nativeMountUpdates(){return mountUpdates;}
void setBonePose(int n,const char* const* names,const float* before,const float* after,int segs,const int* pairs,float yaw) {
    if(n<1||n>128||!names||!before||!after||segs<0||segs>256)return;
    Pose p;p.yaw=yaw;
    for(int i=0;i<n;++i){p.names.emplace_back(names[i]?names[i]:"");p.before.push_back({before[3*i],before[3*i+1],before[3*i+2]});p.after.push_back({after[3*i],after[3*i+1],after[3*i+2]});}
    for(int i=0;i<segs;++i)p.segments.emplace_back(pairs[2*i],pairs[2*i+1]);
    {std::lock_guard<std::mutex> lk(poseMx);pose=std::move(p);}wanted=true;
}
void clearBonePose(){wanted=false;}
void stopNativeAnimation(){wanted=false;masterObject.store(nullptr);std::lock_guard<std::mutex> lk(rigsMx);for(auto& entry:rigs)restore(entry.second);for(auto& entry:mounts)restoreMount(entry.second);boneFrames.clear();}
}
