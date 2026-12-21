// Exercise the actual Windows DirectInput hook with an in-memory device queue.
// The device classification cache avoids invoking COM or installing any hook.
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <vector>
#include <iostream>
#include <stdexcept>
#define NOMINMAX
#include "../src/modules/dimouse.cpp"
void logf(const char*,...) {}
// No hook is installed by this test; reject accidental attempts explicitly.
extern "C" MH_STATUS WINAPI MH_CreateHook(LPVOID,LPVOID,LPVOID*){std::abort();}
extern "C" MH_STATUS WINAPI MH_EnableHook(LPVOID){std::abort();}
namespace headingmod{void filterDI(void*,unsigned long,void*){}}
#define CHECK(x) do{if(!(x))throw std::runtime_error("failed line "+std::to_string(__LINE__)+": " #x);}while(0)
static bool blocked=false;
static std::vector<DIDEVICEOBJECTDATA> queue;
static HRESULT STDMETHODCALLTYPE readState(void*,DWORD cb,LPVOID data){std::memset(data,0,cb);auto*m=(DIMOUSESTATE*)data;m->lX=10;m->rgbButtons[0]=0x80;return DI_OK;}
static HRESULT STDMETHODCALLTYPE readEvents(void*,DWORD stride,LPDIDEVICEOBJECTDATA out,LPDWORD count,DWORD flags){
    const DWORD n=std::min<DWORD>(*count,DWORD(queue.size()));
    for(DWORD i=0;out&&i<n;i++)std::memcpy((char*)out+i*stride,&queue[i],stride);
    if(!(flags&DIGDD_PEEK))queue.erase(queue.begin(),queue.begin()+n);
    *count=n;return DI_OK;
}
static DIDEVICEOBJECTDATA event(DWORD time,DWORD value){DIDEVICEOBJECTDATA e{};e.dwOfs=DIMOFS_BUTTON0;e.dwData=value;e.dwTimeStamp=time;return e;}
int main(){void* device=(void*)0x1234;dimouse::g_isMouse[device]=true;dimouse::g_blocked=[](){return blocked;};
    DIMOUSESTATE state{};blocked=true;
    CHECK(SUCCEEDED(dimouse::state(readState,device,sizeof state,&state)));CHECK(state.lX==0&&state.rgbButtons[0]==0);
    blocked=false;dimouse::state(readState,device,sizeof state,&state);CHECK(state.lX==10&&state.rgbButtons[0]==0x80);
    DIDEVICEOBJECTDATA out[4]{};DWORD n=4;
    // While UI owns the click, PEEK returns no event and drains its prefix.
    blocked=true;queue={event(90,0x80),event(95,0)};
    dimouse::buffered(readEvents,device,sizeof(*out),out,&n,DIGDD_PEEK);CHECK(n==0&&queue.empty());
    // After UI close, PEEK removes only old UI events. Native events stay queued
    // and a following non-PEEK receives them exactly once, with intact payloads.
    blocked=false;mouseui::ownership.consumed(100);queue={event(90,0x80),event(95,0),event(110,0x80),event(115,0)};n=4;
    dimouse::buffered(readEvents,device,sizeof(*out),out,&n,DIGDD_PEEK);CHECK(n==2&&queue.size()==2&&out[0].dwTimeStamp==110);
    n=4;dimouse::buffered(readEvents,device,sizeof(*out),out,&n,0);CHECK(n==2&&queue.empty()&&out[0].dwData==0x80&&out[1].dwTimeStamp==115);
    // Count-only queries do not expose queued clicks while blocked either.
    blocked=true;queue={event(120,0x80)};n=INFINITE;dimouse::buffered(readEvents,device,sizeof(*out),nullptr,&n,DIGDD_PEEK);CHECK(n==0&&queue.empty());
    // Older 16-byte event layout retains a fresh native event after compaction.
    blocked=false;mouseui::ownership.consumed(200);queue={event(190,0x80),event(210,0)};DWORD small[8]{};n=2;
    dimouse::buffered(readEvents,device,16,(LPDIDEVICEOBJECTDATA)small,&n,0);CHECK(n==1&&small[2]==210&&queue.empty());
    // A PEEK with a small buffer must make progress through an all-UI queue.
    queue={event(190,0x80),event(191,0),event(210,0x80)};n=1;
    dimouse::buffered(readEvents,device,sizeof(*out),out,&n,DIGDD_PEEK);CHECK(n==0&&queue.size()==2);
    n=1;dimouse::buffered(readEvents,device,sizeof(*out),out,&n,DIGDD_PEEK);CHECK(n==0&&queue.size()==1);
    n=1;dimouse::buffered(readEvents,device,sizeof(*out),out,&n,DIGDD_PEEK);CHECK(n==1&&queue.size()==1&&out[0].dwTimeStamp==210);
    std::cout<<"PASS actual DirectInput hook: immediate state, PEEK/non-PEEK, queue progress, native payload preservation, count-only query, legacy event size\n";
}
