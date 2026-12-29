"""Run production updater functions on temporary Windows files."""
from pathlib import Path
import tempfile, subprocess, os
s=(Path(__file__).resolve().parents[1]/'src/update.h').read_text('utf8')
code=r'''
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <cassert>
#include <vector>
#include <string>
namespace fs=std::filesystem;
using namespace std;
wstring g_pluginDir=L"live",g_dataDir=L"data/";
void Log(const char*,...) {}
void WriteBytes(const wstring&p,const char*s,int){ofstream(fs::path(p))<<s;}
string readfile(const char*p){string x;ifstream(p)>>x;return x;}
bool simulate=false;
BOOL moveTest(LPCWSTR a,LPCWSTR b,DWORD flags){return !simulate && MoveFileExW(a,b,flags);}
BOOL renameTest(LPCWSTR a,LPCWSTR b){return !(simulate && wstring(a).find(L".pending-")!=wstring::npos) && MoveFileW(a,b);}
#define MoveFileW renameTest
#define MoveFileExW moveTest
'''
code+=s[s.index('static const wchar_t* kOwnPlugins'):s.index('static bool Install(const std::string& json')]
code+=s[s.index('static void CleanOldPluginFiles(const std::wstring& plug) {'):s.index('static void MarkOwnPlugins() {')]
code+=r'''
int main(){
 fs::create_directories("release/plugins");fs::create_directory("live");fs::create_directory("data");
 ofstream("live/mxb_fixes.dlo")<<"original";
 assert(!CopyReplace(L"missing",L"live/mxb_fixes.dlo"));
 assert(readfile("live/mxb_fixes.dlo")=="original");
 ofstream("release/plugins/mxb_fixes.dlo")<<"new";
 ofstream("release/plugins/mxb_htmlui.dlo")<<"ui";
 simulate=true;
 assert(!CopyReplace(L"release/plugins/mxb_fixes.dlo",L"live/mxb_fixes.dlo"));
 assert(readfile("live/mxb_fixes.dlo")=="original");
 simulate=false;
 HANDLE lock=CreateFileW(L"live/mxb_fixes.dlo",GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
 assert(lock!=INVALID_HANDLE_VALUE);
 InstallOwnPlugins(L"release/");
 assert(!fs::exists("release/plugins2.done")&&readfile("live/mxb_htmlui.dlo")=="ui");
 CloseHandle(lock);
 assert(readfile("live/mxb_fixes.dlo")=="original");
 InstallOwnPlugins(L"release/");
 assert(fs::exists("release/plugins2.done")&&readfile("live/mxb_fixes.dlo")=="new");
 ofstream("live/mxb_only.dlo.old")<<"backup";
 ofstream("live/mxb_fixes.dlo.old")<<"obsolete";
 CleanOldPluginFiles(L"live");
 assert(fs::exists("live/mxb_only.dlo.old")&&!fs::exists("live/mxb_fixes.dlo.old"));
 for(auto &e:fs::directory_iterator("live"))assert(e.path().string().find(".pending-")==string::npos);
 puts("PASS missing source, rollback, locked target, partial retry, backup retention, cleanup");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'update.cpp'
 p.write_text(code,encoding='utf8')
 subprocess.run([os.environ.get('MXBUI_GXX','g++'),'-std=c++20','-static',str(p),'-o',str(p.with_suffix('.exe'))],check=True)
 subprocess.run([str(p.with_suffix('.exe'))],cwd=d,check=True)
