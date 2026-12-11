#include "idle_animation.h"
#include <windows.h>
#include <atomic>
#include <cstring>
#include <cstdio>
#include <vector>
#include "gamescan.h"
#include "safemem.h"
void logf(const char*,...);
namespace idle_animation {
namespace {
// Found at runtime (every game build): the ui_animlength config reader loads
//   lea r9,["ui_animlength"]; lea r8,[length]; mov ecx,0x2e; call [cfg]
// and a few lines before it the menu animation's model / clip for native op 0x82:
//   mov edx,[model]; lea r9,[..]; lea r8,[clip]; mov ecx,0x82; call [op]
// The model registry: the static table pointer loaded right before code reads an
// object's clip count (+0x228) and clip records (+0x230); candidates are checked live.
char *pLength=nullptr,*pClip=nullptr,*pModel=nullptr,*pRegistry=nullptr;
std::vector<char*> registryCandidates;
char* base=nullptr;
bool enabled=true,checked=false,supported=false,owned=false;
int fps=30,previous=0,written=0,lastModel=0,lastClip=0;
char* lastEntry=nullptr;
ULONGLONG lastPoll=0;
std::atomic<int> frameCount{0},lengthMs{0};
std::atomic<bool> available{false};
HANDLE lease=nullptr;
std::atomic<bool> active{false};
bool acquire() {
    if(active)return true;
    if(!lease){char name[100];snprintf(name,sizeof name,"Local\\MXB.UIAnimLength.v1.%lu",GetCurrentProcessId());
        lease=CreateSemaphoreA(nullptr,1,1,name);}
    if(!lease||WaitForSingleObject(lease,0)!=WAIT_OBJECT_0)return false;
    active=true;logf("idle animation: acquired exclusive fixer lease");return true;
}
bool rd(const void* p,void* out,size_t n){return safemem::read(p,out,n);}
template<class T>bool read(const void* p,T& v){return rd(p,&v,sizeof v);}
bool writeLength(int value){return safemem::write(pLength,&value,4);}
// Read the same model registry used by native animation operations 0x82/0x85.
// The selected clip is 1-based; records have the ANM frame count at +0x64.
bool currentIn(char* registry,int& model,int& clip,int& frames,char*& entry) {
    char* table=nullptr;int count=0;
    if(!read(pModel,model)||model<=0||!read(pClip,clip)||clip<1||
       !read(registry,table)||!table||!read(table,count)||count<1||count>100000)return false;
    for(int i=0;i<count;++i){int id=0;char* object=nullptr;
        if(!read(table+4+i*16,id))return false;
        if(id!=model)continue;
        int clips=0;char* entries=nullptr;
        if(!read(table+4+i*16+8,object)||!object||!read(object+0x228,clips)||clip>clips||clips>10000||
           !read(object+0x230,entries)||!entries)return false;
        entry=entries+(clip-1)*0x98;
        int bones=0;
        return read(entry+0x64,frames)&&read(entry+0x68,bones)&&bones>0&&bones<=512&&durationMs(frames,fps)>0;
    }
    return false;
}
bool current(int& model,int& clip,int& frames,char*& entry) {
    if(pRegistry)return currentIn(pRegistry,model,clip,frames,entry);
    for(char* c:registryCandidates)
        if(currentIn(c,model,clip,frames,entry)){pRegistry=c;
            logf("idle animation: model registry at exe+0x%llx",gamescan::rva(c));return true;}
    return false;
}
bool inImageData(unsigned char* p) {
    unsigned char* b=gamescan::base();
    auto* nt=(IMAGE_NT_HEADERS*)(b+((IMAGE_DOS_HEADER*)b)->e_lfanew);
    auto* sec=IMAGE_FIRST_SECTION(nt);
    for(int i=0;i<nt->FileHeader.NumberOfSections;++i,++sec)
        if((sec->Characteristics&IMAGE_SCN_MEM_WRITE)&&p>=b+sec->VirtualAddress&&p+8<=b+sec->VirtualAddress+sec->Misc.VirtualSize)return true;
    return false;
}
bool locate() {
    unsigned char* key=gamescan::findString("ui_animlength");
    for(unsigned char* q:gamescan::leaRefs(key)){
        if(q[7]!=0x4c||q[8]!=0x8d||q[9]!=0x05)continue;          // lea r8,[length] follows
        unsigned char* length=gamescan::rip(q+10);
        auto mc=gamescan::findAll("8b 15 ? ? ? ? 4c 8d 0d ? ? ? ? 4c 8d 05 ? ? ? ? b9 82 00 00 00 ff 15",q-0x200,q);
        if(mc.empty()||!inImageData(length))continue;
        unsigned char* m=mc.back();                                  // the nearest one before
        pLength=(char*)length;pModel=(char*)gamescan::rip(m+2);pClip=(char*)gamescan::rip(m+16);
        break;
    }
    if(!pLength||!inImageData((unsigned char*)pModel)||!inImageData((unsigned char*)pClip))return false;
    for(unsigned char* h:gamescan::findAll("28 02 00 00",nullptr,nullptr,100000)){
        bool entries=false;
        for(int k=4;k<0x40&&!entries;++k)entries=!memcmp(h+k,"0\x02\x00\x00",4);
        if(!entries)continue;
        for(unsigned char* w=h-0x30;w<h;++w){
            if(w[0]!=0x48||w[1]!=0x8b||w[2]!=0x0d)continue;          // mov rcx,[rip+table]
            char* t=(char*)gamescan::rip(w+3);
            bool known=false;for(char* c:registryCandidates)known|=c==t;
            if(!known&&inImageData((unsigned char*)t))registryCandidates.push_back(t);
        }
    }
    logf("idle animation: ui_animlength at exe+0x%llx, model exe+0x%llx, clip exe+0x%llx, %zu registry candidates",
         gamescan::rva(pLength),gamescan::rva(pModel),gamescan::rva(pClip),registryCandidates.size());
    return !registryCandidates.empty();
}
}
void configure(bool on,int rate){enabled=on;fps=rate>=1&&rate<=240?rate:30;}
void tick(bool inEvent) {
    if(!enabled||inEvent)return;
    const auto now=GetTickCount64();if(now-lastPoll<100)return;lastPoll=now;
    if(!checked){
        checked=true;base=(char*)GetModuleHandleW(nullptr);
        supported=locate();
        available=supported;
        if(!supported)logf("idle animation: ui_animlength code not found in this game build; automatic length disabled");
    }
    if(!supported)return;
    int model=0,clip=0,frames=0,old=0;char* entry=nullptr;
    if(!current(model,clip,frames,entry))return;
    if(!acquire())return; // another standalone/UI instance owns the fix
    if(!read(pLength,old))return;
    const int ms=durationMs(frames,fps);
    if(old!=ms){
        // Preserve a freshly loaded cfg value, rather than our last override.
        if(!owned||old!=written)previous=old;
        if(!writeLength(ms))return;
        owned=true;written=ms;
    }
    if(model!=lastModel||clip!=lastClip||entry!=lastEntry||frames!=frameCount.load())
        logf("idle animation: model %d clip %d, %d frames at %d FPS -> ui_animlength %d ms (live)",model,clip,frames,fps,ms);
    lastModel=model;lastClip=clip;lastEntry=entry;frameCount=frames;lengthMs=ms;
}
void stop(){int current=0;if(owned&&pLength&&read(pLength,current)&&current==written&&previous>0)writeLength(previous);owned=false;
    if(active){active=false;ReleaseSemaphore(lease,1,nullptr);}if(lease){CloseHandle(lease);lease=nullptr;}}
std::string status(){return std::string("{\"enabled\":")+(enabled?"true":"false")+",\"supported\":"+(available?"true":"false")+
    ",\"active\":"+(active?"true":"false")+",\"fps\":"+std::to_string(fps)+",\"frames\":"+std::to_string(frameCount.load())+",\"lengthMs\":"+std::to_string(lengthMs.load())+"}";}
}
