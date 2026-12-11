// MXB-UI - open a web page / folder OUTSIDE the game's process tree.
// a browser opened from the game (ShellExecute) became the game's child and inherited Steam's game variables
// (SteamAppId / SteamGameId ...): Steam injected its overlay into it and showed "MX Bikes running" for as long as the browser
// window stayed open - also after the game had ended (blocking the account elsewhere, e.g. the master server login).
// So: explorer.exe gets the target and hands it to the running Windows shell (explorer exits at once, the browser / folder
// window belongs to the shell, not to us), started with an environment without Steam's game variables.
#pragma once
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <vector>

namespace detached {

inline bool SteamVar(const wchar_t* e) {   // "Name=value"
    static const wchar_t* kNames[] = { L"SteamAppId=", L"SteamGameId=", L"SteamOverlayGameId=", L"SteamClientLaunch=", L"SteamEnv=",
                                       L"SteamNoOverlayUIDrawing=", L"SteamStreamingForceWindowedD3D9=", L"ENABLE_VK_LAYER_VALVE_steam_overlay_1=" };
    for (const wchar_t* n : kNames) if (_wcsnicmp(e, n, wcslen(n)) == 0) return true;
    return false;
}

inline bool Open(const std::wstring& target) {
    if (target.empty() || target.find(L'"') != std::wstring::npos) return false;
    wchar_t win[MAX_PATH] = {}; if (!GetWindowsDirectoryW(win, MAX_PATH)) return false;
    const std::wstring exe = std::wstring(win) + L"\\explorer.exe";
    std::wstring cmd = L"\"" + exe + L"\" \"" + target + L"\"";
    std::vector<wchar_t> env;   // our environment without Steam's game variables (double-0-terminated block)
    if (wchar_t* blk = GetEnvironmentStringsW()) {
        for (const wchar_t* p = blk; *p; p += wcslen(p) + 1) if (!SteamVar(p)) env.insert(env.end(), p, p + wcslen(p) + 1);
        FreeEnvironmentStringsW(blk);
    }
    env.push_back(L'\0'); if (env.size() < 2) env.push_back(L'\0');
    STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi = {};
    std::vector<wchar_t> line(cmd.begin(), cmd.end()); line.push_back(L'\0');
    BOOL ok = CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_UNICODE_ENVIRONMENT | CREATE_BREAKAWAY_FROM_JOB, env.data(), nullptr, &si, &pi);
    if (!ok) ok = CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_UNICODE_ENVIRONMENT, env.data(), nullptr, &si, &pi);   // (a job without breakaway)
    if (ok) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return true; }
    return (INT_PTR)ShellExecuteW(nullptr, L"open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL) > 32;   // (last resort: as before)
}

}   // namespace detached
