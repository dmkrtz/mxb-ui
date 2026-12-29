"""Run production recovery code against controlled clocks, WebView and OpenGL state."""
import os,subprocess,tempfile
from pathlib import Path
src=Path(__file__).resolve().parents[1]/'src'
def part(name,start,end):
 s=(src/name).read_text('utf8')
 i=s.index(start)
 return s[i:s.index(end,i)]
code=r'''
#include <windows.h>
#include <cassert>
#include <atomic>
#include <string>
#include <cstdio>
#include "version.h"
void Log(const char*,...){}
#define LOG Log
'''
code+=part("crash.h","namespace crash {","// at the start (not after")
code+=part("crash.h","static std::string NoteValue","// the known pattern of a crash note")
code+=r'''
}
int calls=0;
LONG WINAPI other(EXCEPTION_POINTERS* p){
 ++calls; assert(calls<=2); return crash::Filter(p);
}
static ULONGLONG ticks=500;
#define GetTickCount64() ticks
int g_gen=1,navigations=0,g_crashes=0;
bool g_stopped=false,g_wvFailed=false,g_pageReady=false;
ULONGLONG g_lastFailure=0;
std::wstring PageUrl(){return L"test";}
struct Page {HRESULT result=S_OK; HRESULT Navigate(const wchar_t*){++navigations;return result;}} page,*g_wv=&page;
using ICoreWebView2ClearBrowsingDataCompletedHandler=int;
const int IID_ICoreWebView2ClearBrowsingDataCompletedHandler=0;
template<class T> struct HandlerBase { HandlerBase(int){} virtual HRESULT STDMETHODCALLTYPE Invoke(HRESULT)=0; };
'''
code+=part('htmlui.cpp','static ULONGLONG g_readyDeadline','static void LoadPage(const char* why) {')
code+='void frame(){\n'+part('htmlui.cpp','    if (cacheDeadline && GetTickCount64()', '    if (g_rebuild) { InterlockedIncrement')+'}\n'
code+=r'''
int g_w=800,g_h=600;
bool g_shown=true,g_failed=false;
ULONGLONG missingContextSince=0;
HGLRC ownerContext=nullptr;
#define wglGetCurrentDC() dc
void draw(HGLRC ctx,HDC dc){
'''
code+=part('inframe.cpp','    if (!ctx || !dc || wglGetCurrentDC()', '    if (!g_capTried && !StartCapture(dc))')
code+=r'''
}
int main(){
 crash::s_prev=other;
 for(int i=0;i<2;++i)assert(crash::Filter(nullptr)==EXCEPTION_CONTINUE_SEARCH);
 assert(calls==2 && !crash::s_inside);
 assert(crash::StartupFaults("\nmxbui=" MXBUI_VERSION "\nui_startup_faults=3\n")==3);
 assert(crash::StartupFaults("\nmxbui=old\nui_startup_faults=3\n")==0);
 assert(crash::HasPlugin("plugins=x, MXBFix.dlo, mxb_fixes.dlo\n","mxbfix.dlo"));
 assert(!crash::HasPlugin("plugins=oldmxbfix.dlo, mxbfix.dlo.disabled\n","mxbfix.dlo"));
 cacheDeadline=ticks+4000;CacheCleared stale; ++g_gen; stale.Invoke(S_OK); assert(!navigations);
 CacheCleared superseded; ++cacheRequest; superseded.Invoke(S_OK); assert(!navigations);
 CacheCleared late; ticks+=3999; frame(); assert(!navigations);
 ++ticks;frame();late.Invoke(S_OK);assert(navigations==1);
 for(int i=1;i<=4;++i){
  ticks+=20001;frame();assert(g_crashes==i && g_rebuild==(i<=3));
  if(i<4){g_rebuild=false;NavigateCurrentPage();}
 }
 assert(g_wvFailed && !g_rebuild && crash::webFaults==4);
 g_wvFailed=false;page.result=E_FAIL;NavigateCurrentPage();assert(g_readyDeadline==ticks);
 draw(nullptr,nullptr);ticks+=4999;draw(nullptr,nullptr);assert(!g_failed);
 draw((HGLRC)1,(HDC)1);assert(!missingContextSince);
 draw(nullptr,nullptr);ticks+=5000;draw(nullptr,nullptr);assert(g_failed);
 puts("PASS handler cycle, startup threshold, plugin names, stale and late callbacks, timeout recovery, native fallback, GL timeout");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'recovery.cpp'
 p.write_text(code,encoding="utf-8")
 subprocess.run([os.environ.get('MXBUI_GXX','g++'),'-std=c++20','-O2','-static','-I',str(src),str(p),'-o',str(p.with_suffix('.exe'))],check=True)
 subprocess.run([str(p.with_suffix('.exe'))],cwd=d,check=True,timeout=15)
