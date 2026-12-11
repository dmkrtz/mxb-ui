// audiopeak <seconds> [file]: which processes play sound on the default output (Windows audio sessions + their peak meter).
// Prints one line per session: pid, exe, highest peak in the time. Used by the live tests: every MX Bikes sound must come from
// mxbikes.exe (SteelSeries Sonar routes per process - the WebView would land on another channel).
// audiopeak <seconds> <file> series: also one line per 20 ms with sound (local time, pid, peak) - to tell events apart.
// Build: g++ -O2 -static -o audiopeak.exe audiopeak.cpp -lole32 -luuid -lpsapi
#include <windows.h>
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <psapi.h>
// IAudioMeterInformation (mingw's endpointvolume.h only declares it)
struct IMeter : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetPeakValue(float* p) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMeteringChannelCount(UINT* n) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetChannelsPeakValues(UINT32 n, float* p) = 0;
    virtual HRESULT STDMETHODCALLTYPE QueryHardwareSupport(DWORD* m) = 0;
};
#include <cstdio>
#include <map>
#include <string>
static const CLSID CLSID_Enum = {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}};
static const IID IID_Enum = {0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}};
static const IID IID_Mgr2 = {0x77AA99A0, 0x1BD6, 0x484F, {0x8B, 0xC7, 0x2C, 0x65, 0x4C, 0x9A, 0x9B, 0x6F}};
static const IID IID_Ctl2 = {0xbfb7ff88, 0x7239, 0x4fc9, {0x8f, 0xa2, 0x07, 0xc9, 0x50, 0xbe, 0x9c, 0x6d}};
static const IID IID_Meter = {0xC02216F6, 0x8C67, 0x4B5B, {0x9D, 0x00, 0xD0, 0x08, 0xE7, 0x3E, 0x00, 0x64}};
static std::string ExeOf(DWORD pid) {
    char n[MAX_PATH] = "?"; HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (h) { DWORD sz = MAX_PATH; char f[MAX_PATH]; if (QueryFullProcessImageNameA(h, 0, f, &sz)) { const char* b = strrchr(f, '\\'); strcpy(n, b ? b + 1 : f); } CloseHandle(h); }
    return pid ? n : "system";
}
int main(int argc, char** argv) {
    const int secs = argc > 1 ? atoi(argv[1]) : 5; FILE* out = argc > 2 ? fopen(argv[2], "w") : stdout; if (!out) out = stdout;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IMMDeviceEnumerator* en = nullptr; IMMDevice* dev = nullptr; IAudioSessionManager2* mgr = nullptr;
    if (FAILED(CoCreateInstance(CLSID_Enum, nullptr, CLSCTX_ALL, IID_Enum, (void**)&en)) || FAILED(en->GetDefaultAudioEndpoint(eRender, eConsole, &dev)) ||
        FAILED(dev->Activate(IID_Mgr2, CLSCTX_ALL, nullptr, (void**)&mgr))) { fprintf(out, "no audio output\n"); return 1; }
    LPWSTR id = nullptr; dev->GetId(&id); fprintf(out, "output %ls\n", id ? id : L"?");
    std::map<DWORD, float> peak; std::map<DWORD, std::string> exe;   // (names at once: the process may be gone at the end)
    const bool series = argc > 3 && !strcmp(argv[3], "series");
    const DWORD end = GetTickCount() + secs * 1000;
    while (GetTickCount() < end) {
        IAudioSessionEnumerator* se = nullptr;
        if (SUCCEEDED(mgr->GetSessionEnumerator(&se))) {
            int n = 0; se->GetCount(&n);
            for (int i = 0; i < n; i++) {
                IAudioSessionControl* c = nullptr; if (FAILED(se->GetSession(i, &c))) continue;
                IAudioSessionControl2* c2 = nullptr; IMeter* m = nullptr; DWORD pid = 0;
                if (SUCCEEDED(c->QueryInterface(IID_Ctl2, (void**)&c2))) { c2->GetProcessId(&pid); c2->Release(); }
                float p = 0; if (SUCCEEDED(c->QueryInterface(IID_Meter, (void**)&m))) { m->GetPeakValue(&p); m->Release(); }
                if (!exe.count(pid)) exe[pid] = ExeOf(pid);
                if (!peak.count(pid) || p > peak[pid]) peak[pid] = p;
                if (series && p > 0.0005f) { SYSTEMTIME t; GetLocalTime(&t); fprintf(out, "t %02d:%02d:%02d.%03d pid=%lu peak=%.4f\n", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, pid, p); }
                c->Release();
            }
            se->Release();
        }
        Sleep(series ? 20 : 10);
    }
    for (auto& kv : peak) fprintf(out, "session pid=%lu exe=%s peak=%.4f\n", kv.first, exe[kv.first].c_str(), kv.second);
    if (out != stdout) fclose(out);
    return 0;
}
