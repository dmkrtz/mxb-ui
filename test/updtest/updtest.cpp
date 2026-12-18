// Offline test of the plugin update logic (src/update.h): signed / unsigned descriptions, host pinning, SHA check, .update file.
// Build: see test/updtest/Run-UpdTest.ps1. Compiles update.h with small stand-ins for what htmlui.cpp provides.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>
#include <vector>
#include <cstdio>
#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <algorithm>
#define MXBUI_VERSION "9.9.9"
static std::wstring g_pluginDir, g_assetDir, g_dataDir, g_coreDir, g_webDir, g_userIni; static std::string g_lastPage; static HWND g_hwnd = nullptr; static bool g_pageReady = false; static int g_frame = 0;
static bool WriteUserSetting(const wchar_t* key, const wchar_t* value) { return WritePrivateProfileStringW(L"htmlui", key, value, g_userIni.c_str()) != FALSE; }
struct Cfg { std::wstring updateUrl; } g_cfg;
static std::wstring U2W(const std::string& s) { if (s.empty()) return L""; int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w; }
static std::string W2U(const std::wstring& w) { if (w.empty()) return ""; int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr); std::string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr); return s; }
static void Log(const char* fmt, ...) { char b[1024]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a); printf("  log: %s\n", b); }
static void PostJs(const wchar_t*) {}
struct HostP { void (*ExtVersions)(char*, int); int loaderVersion; void (*RequestReload)(const wchar_t*); };
static HostP* g_hostp = nullptr;
static bool g_webCopy = false; static bool RetiredTheme(const std::wstring&) { return false; }
static bool RidePage(const std::string&) { return false; }
#include "../../src/update.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
using namespace update;
int main(int argc, char** argv) {
    csInit = true; InitializeCriticalSection(&cs);
    // --- pure helpers
    CHECK(UrlHost("https://Mods.Example.com:8443/x/y.json") == "mods.example.com");
    CHECK(UrlHost("http://a.b/x").empty()); CHECK(UrlHost("https://a b/x").empty()); CHECK(UrlHost("https:///x").empty());
    CHECK(SafeHttpsUrl("https://a.example/x.zip?y=1")); CHECK(!SafeHttpsUrl("https://user@a.example/x")); CHECK(!SafeHttpsUrl("https://a.example/x y"));
    CHECK(JsonCompact("\xEF\xBB\xBF{ \"a\": \"x y\",\n \"b\" : 5 }") == "{\"a\":\"x y\",\"b\":5}");
    std::string sp, sg;
    CHECK(SplitSig("{\"version\":\"1.0.0\",\"sig\":\"AbC+/=\"}\n", sp, sg) && sp == "{\"version\":\"1.0.0\"}" && sg == "AbC+/=");
    CHECK(!SplitSig("{\"version\":\"1.0.0\"}", sp, sg)); CHECK(!SplitSig("{\"sig\":\"a b\"}", sp, sg));
    // --- ParsePlugin: signed / unsigned
    PlugSrc p; std::string why;
    CHECK(ParsePlugin("{\"id\":\"x\",\"version\":\"1.0.0\",\"stable\":\"https://a.example/u.json\",\"files\":[\"x.dlo\"]}", L"x.dlo", p, why) && p.unsig);
    { PlugSrc p2; CHECK(ParsePlugin("{ \"id\": \"x\", \"version\": \"1.0.0\", \"stable\": \"https://a.example/u.json\", \"files\": [ \"x.dlo\" ] }", L"x.dlo", p2, why) && p2.unsig && p2.files.size() == 1); }
    CHECK(ParsePlugin("{\"id\":\"x\",\"version\":\"1.0.0\",\"key\":\"\",\"stable\":\"https://a.example/u.json\",\"files\":[\"x.dlo\"]}", L"x.dlo", p, why) && !p.unsig && p.key.empty());
    CHECK(!ParsePlugin("{\"id\":\"tracktalk\",\"version\":\"1.0.0\",\"stable\":\"https://a.example/u.json\",\"files\":[\"x.dlo\"]}", L"x.dlo", p, why));
    CHECK(!ParsePlugin("{\"id\":\"x\",\"version\":\"1.0.0\",\"stable\":\"https://a.example/u.json\",\"files\":[\"mxb_tracktalk.dlo\"]}", L"x.dlo", p, why));
    CHECK(!ParsePlugin("{\"id\":\"x\",\"version\":\"1.0.0\",\"stable\":\"https://a.example/u.json\",\"files\":[\"mxb_htmlui.dlo\"]}", L"x.dlo", p, why));
    CHECK(!ParsePlugin("{\"id\":\"x\",\"version\":\"1.0.0\",\"stable\":\"http://a.example/u.json\",\"files\":[\"x.dlo\"]}", L"x.dlo", p, why));
    CHECK(!ParsePlugin("{\"id\":\"x\",\"version\":\"1.0.0\",\"stable\":\"https://a.example/u.json\",\"preview\":\"https://b.example/u.json\",\"files\":[\"x.dlo\"]}", L"x.dlo", p, why));
    // MergePlug: unsigned never replaces signed
    { std::vector<PlugSrc> o; PlugSrc a, b; ParsePlugin("{\"id\":\"x\",\"version\":\"1.0.0\",\"key\":\"\",\"stable\":\"https://a.example/u.json\",\"files\":[\"x.dlo\"]}", L"x.dlo", a, why);
      ParsePlugin("{\"id\":\"x\",\"version\":\"9.0.0\",\"stable\":\"https://a.example/u.json\",\"files\":[\"y.dlo\"]}", L"y.dlo", b, why);
      MergePlug(o, a); MergePlug(o, b); CHECK(o.size() == 1 && !o[0].unsig && o[0].version == "1.0.0"); }
    if (argc > 3) {   // --- network test: updtest.exe <assets dir> <skeleton.dlo> <work dir>
        const std::wstring assets = U2W(argv[1]) + L"\\", skel = U2W(argv[2]), work = U2W(argv[3]) + L"\\";
        CreateDirectoryW(work.c_str(), nullptr);
        g_pluginDir = work + L"plugins\\"; g_dataDir = work + L"data\\"; g_userIni = work + L"settings.ini"; g_coreDir = g_dataDir;
        CreateDirectoryW(g_pluginDir.c_str(), nullptr); CreateDirectoryW(g_dataDir.c_str(), nullptr); DeleteFileW(g_userIni.c_str());
        const char* ids[] = { "upt-unsigned", "upt-signed", "upt-badsig", "upt-badsha" };
        for (const char* id : ids) {
            std::string stem = id; for (auto& c : stem) if (c == '-') c = '_';
            const std::wstring dlo = g_pluginDir + U2W(stem) + L".dlo";
            CopyFileW(skel.c_str(), dlo.c_str(), FALSE);
            CopyFileW((assets + U2W(stem) + L".update.installed").c_str(), (g_pluginDir + U2W(stem) + L".update").c_str(), FALSE);
            CHECK(LoadLibraryW(dlo.c_str()) != nullptr);
        }
        auto find = [&](const char* id) -> PlugSrc* { for (auto& q : plugs) if (q.id == id) return &q; return nullptr; };
        auto st = [&](const char* id) { auto* q = find(id); return q ? q->status : std::string("(none)"); };
        std::vector<PlugSrc> sc = ScanPlugins(); CHECK(sc.size() == 4);
        for (auto& q : sc) printf("  scanned %s %s %s\n", q.id.c_str(), q.version.c_str(), q.unsig ? "UNSIGNED" : "signed");
        CheckPlugins();
        printf("status: unsigned=[%s] signed=[%s] badsig=[%s] badsha=[%s]\n", st("upt-unsigned").c_str(), st("upt-signed").c_str(), st("upt-badsig").c_str(), st("upt-badsha").c_str());
        CHECK(st("upt-unsigned") == "available"); CHECK(st("upt-signed") == "available");
        CHECK(st("upt-badsig") == "signature invalid"); CHECK(st("upt-badsha") == "available");
        CHECK(find("upt-unsigned") && find("upt-unsigned")->offer == "0.2.0" && find("upt-unsigned")->host == "github.com");
        wchar_t pin[256]; GetPrivateProfileStringW(L"htmlui", L"update_host_upt-unsigned", L"", pin, 256, g_userIni.c_str()); CHECK(W2U(pin) == "github.com");
        GetPrivateProfileStringW(L"htmlui", L"update_host_upt-signed", L"", pin, 256, g_userIni.c_str()); CHECK(pin[0] == 0);   // (signed: held by its key, not by the host)
        for (const char* id : { "upt-unsigned", "upt-signed", "upt-badsha" }) {
            std::string err; bool restart = false; PlugSrc* q = find(id); if (!q) { CHECK(false); continue; }
            const bool ok = InstallPlugin(*q, err, restart);
            printf("install %s -> %s %s%s\n", id, ok ? "OK" : "FAILED", err.c_str(), restart ? " (restart)" : "");
            if (std::string(id) == "upt-badsha") { CHECK(!ok && err.find("checksum") != std::string::npos); }
            else {
                CHECK(ok);
                std::string stem = id; for (auto& c : stem) if (c == '-') c = '_';
                std::vector<unsigned char> u; upd::ReadFile(g_pluginDir + U2W(stem) + L".update", u, 16384);
                CHECK(std::string(u.begin(), u.end()).find("\"0.2.0\"") != std::string::npos);   // the new .update came with the ZIP
            }
        }
        // host changed: the pinned host is another one -> blocked, nothing fetched
        WritePrivateProfileStringW(L"htmlui", L"update_host_upt-unsigned", L"other.example", g_userIni.c_str());
        CheckPlugins(); printf("after a host change: [%s]\n", st("upt-unsigned").c_str());
        CHECK(st("upt-unsigned") == "update source changed - update blocked");
        // an id that once had a key must never be accepted unsigned
        WritePrivateProfileStringW(L"htmlui", L"update_host_upt-unsigned", L"github.com", g_userIni.c_str());
        WritePrivateProfileStringW(L"htmlui", L"update_key_upt-unsigned", L"00", g_userIni.c_str());
        CheckPlugins(); printf("unsigned after a key was pinned: [%s]\n", st("upt-unsigned").c_str());
        CHECK(st("upt-unsigned") == "update source changed - update blocked");
        // a signed plugin whose key differs from the pinned one
        WritePrivateProfileStringW(L"htmlui", L"update_key_upt-signed", L"ff", g_userIni.c_str());
        CheckPlugins(); printf("signed with another key than pinned: [%s]\n", st("upt-signed").c_str());
        CHECK(st("upt-signed") == "signing key changed - update blocked");
    }
    printf(fails ? "FAILED: %d\n" : "all helper checks passed\n", fails);
    return fails ? 1 : 0;
}
