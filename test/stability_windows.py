"""Regression tests for the actual Win32 subclass and logger functions. Run with Python and MinGW g++ on Windows."""
import subprocess, tempfile, os
from pathlib import Path
src=Path(__file__).resolve().parents[1]/'src'
core=(src/'htmlui.cpp').read_text('latin1')
loader=(src/'loader.cpp').read_text('latin1')
code=r'''
#include <windows.h>
#include <cassert>
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <cstdio>
static HWND g_hwnd, g_subclassWindow;
static WNDPROC g_origProc, overlayNext;
static bool g_procUnicode;
static int visits;
static void Log(const char*,...) {}
static LRESULT CALLBACK SubProc(HWND h,UINT m,WPARAM w,LPARAM l) {
    if(m==WM_APP) ++visits;
    return CallWindowProcW(g_origProc,h,m,w,l);
}
static LRESULT CALLBACK Overlay(HWND h,UINT m,WPARAM w,LPARAM l) {
    return CallWindowProcW(overlayNext,h,m,w,l);
}
'''
code+=core[core.index('static bool Subclass() {'):core.index('// Gamepad (XInput)')]
code+=loader[loader.index('static void (*g_logger)'):loader.index('static std::string W2U(')]
items=(src/'items.h').read_text('latin1')
crash=(src/'crash.h').read_text('latin1')
code+='''
#include <charconv>
#include <limits>
#include "version.h"
static int g_frame;
template<class T> T rd(uintptr_t p) {return *reinterpret_cast<T*>(p);}
'''
code+=items[items.index('template<class T> inline void Number'):items.index('inline void Str(')]
code+=items[items.index('inline bool Readable('):items.index('// Text block from')]
code+=crash[crash.index('static int StartupFaults('):crash.index('// a module that is ours')]
code+=crash[crash.index('struct Known {'):crash.index('// MXB Runtime Fixes is in the plugins folder')]
code+=r'''
static std::atomic<bool> closed, running;
static std::atomic<int> calls;
static void Callback(const char*) { assert(!closed); ++calls; }
int main(){
    std::wstring out;
    Decimal(out, std::numeric_limits<float>::quiet_NaN());
    Decimal(out, std::numeric_limits<float>::infinity());
    Num(out,L"value",INT_MIN); Unum(out,L"u",UINT_MAX);
    assert(out==L"0.000000.00000,\"value\":-2147483648,\"u\":4294967295");
    int n;
    assert(Integer("50",n) && n==50);
    for(auto invalid: {"", "6junk", "999999999999999", "1.5"}) assert(!Integer(invalid,n));
    auto mem=(uintptr_t)VirtualAlloc(nullptr,12288,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    assert(mem && Range(mem,12288));
    DWORD old; assert(VirtualProtect((void*)(mem+4096),4096,PAGE_NOACCESS,&old));
    ++g_frame;
    assert(!Range(mem,12288) && Range(mem,4096) && !Range(mem+4095,2));
    int offset=-1;
    assert(!Entry(mem,(uintptr_t)&offset,0,8192));
    offset=4092; assert(!Entry(mem,(uintptr_t)&offset,0,8192));
    assert(Header(mem) && !Header(mem+4096-100));
    for (int type=1; type<=12; ++type) {
        assert(Payload(type, mem));
        assert(!Payload(type, mem+4096-8));
    }
    assert(!Payload(0,mem) && !Payload(13,mem));
    offset=0;
    *reinterpret_cast<int*>(mem)=8;
    memcpy((void*)(mem+4),"abc",4);
    assert(!Entry(mem,(uintptr_t)&offset,0,7));
    assert(!strcmp(Entry(mem,(uintptr_t)&offset,0,8),"abc"));
    *reinterpret_cast<char*>(mem+7)='x';
    assert(!Entry(mem,(uintptr_t)&offset,0,8));
    const std::string steam="game_build=0x6b09c7ba\nat=mxbikes.exe+0x";
    for (auto [addr,issue] : std::vector<std::pair<std::string,std::string>>{
         {"268700","#36"},{"1f1ba3","#40"},{"25619f","#38"},{"256170","#20"}}) {
        auto matched=Match(steam+addr+"\n");
        assert(matched && matched->issue==issue);
        assert(!Match("game_build=0x1234\nat=mxbikes.exe+0x"+addr+"\n"));
    }
    assert(!Match(steam+"1e5ccc\n") && !Match(steam+"268701\n"));
    puts("PASS item boundaries, dropdown storage and Steam signature matching");
    VirtualFree((void*)mem,0,MEM_RELEASE);
    assert(StartupFaults("\nmxbui=" MXBUI_VERSION "\nui_startup_faults=2\n")==2);
    assert(StartupFaults("\nmxbui=1.2.4\nui_startup_faults=2\n")==0);
    assert(!strcmp(FaultModule("mxbikes.exe+0x100"),"GAME"));
    assert(!strcmp(FaultModule("nvoglv64.dll+0x1"),"GPU_DRIVER"));
    assert(!strcmp(FaultModule("mxb_htmlui.dlo+0x2"),"MXBUI_LOADER"));
    assert(!strcmp(FaultModule("mxbui_core-122-1.dll+0x4"),"MXBUI_CORE"));
    puts("PASS state numbers, malformed input, protected pages, fault classification and recovery threshold");
    g_hwnd=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,10,10,nullptr,nullptr,nullptr,nullptr);
    assert(g_hwnd && Subclass());
    auto base=g_origProc;
    overlayNext=(WNDPROC)SetWindowLongPtrW(g_hwnd,GWLP_WNDPROC,(LONG_PTR)Overlay);
    assert(overlayNext==SubProc);
    for(int i=0;i<100;i++){
        Unsubclass();
        assert(Subclass() && g_origProc==base);
        assert(GetWindowLongPtrW(g_hwnd,GWLP_WNDPROC)==(LONG_PTR)Overlay);
        SendMessageW(g_hwnd,WM_APP,0,0);
    }
    assert(visits==100);
    SetWindowLongPtrW(g_hwnd,GWLP_WNDPROC,(LONG_PTR)overlayNext);
    Unsubclass();
    assert(GetWindowLongPtrW(g_hwnd,GWLP_WNDPROC)==(LONG_PTR)base);
    DestroyWindow(g_hwnd);
    SetLogger(Callback);
    running=true;
    std::thread writer([]{while(running) LogL("concurrent log");});
    while(!calls) Sleep(1);
    for(int i=0;i<1000;i++){
        SetLogger(nullptr);
        closed=true;
        LogL("queued");
        closed=false;
        SetLogger(Callback);
    }
    running=false; writer.join();
    assert(calls>=1001);
    puts("PASS 100 chained window rebuilds, 1000 concurrent logger switches");
}
'''
with tempfile.TemporaryDirectory() as d:
    f=Path(d)/'test.cpp'
    f.write_text(code,encoding='utf8')
    exe=f.with_suffix('.exe')
    subprocess.run([os.environ.get('MXBUI_GXX','g++'),'-std=c++20','-O2','-static','-I',str(src),str(f),'-o',str(exe),'-luser32'],check=True)
    subprocess.run([str(exe)],check=True,timeout=30)
