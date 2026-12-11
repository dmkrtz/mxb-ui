# Credits and third-party notices

**MXB-UI** is made by **dmkrtz**. Most of its code and documentation was written together with **Claude** (Anthropic),
used as an AI pair programmer through Claude Code. Copyright (c) 2026 dmkrtz – see [`LICENSE`](LICENSE).

MX Bikes is a game by **PiBoSo**. MXB-UI is an independent plugin, not affiliated with or endorsed by PiBoSo. The game's
graphics and fonts are not part of this repository: the build converts them from an installed copy of the game, and the
download package contains copies converted from the game for the default look (they remain PiBoSo's property).

## Third-party parts

| Part | Where | Author | Licence |
|---|---|---|---|
| MinHook 1.3.3 | `third_party/minhook/` | Tsuda Kageyu | BSD 2-Clause (`third_party/minhook/LICENSE.txt`) |
| WebView2 SDK 1.0.4370.26 (headers, `WebView2Loader.dll`) | `third_party/webview2/` | Microsoft | BSD 3-Clause (`third_party/webview2/LICENSE.txt`, `NOTICE.txt`) |
| "Input Prompts" controller and keyboard icons | `web/pad/` | Kenney (www.kenney.nl) | CC0 (`web/pad/LICENSE-kenney-input-prompts.txt`) |
| PlayStation button icon | `web/pad/ps/guide.svg` | SVG Repo (www.svgrepo.com) | MIT (`web/pad/LICENSE-svgrepo-playstation.txt`) |
| Game fixes: the crash fixes and their analysis (ported to search by pattern) | `src/gamefixes.h` | jay (xAmped) - mxbfix (github.com/xAmped/mxbfix) | MIT (`third_party/mxbfix/LICENSE.txt`) |
| Game fixes: crash fingerprints / crash survey | `src/gamefixes.h` | thomas4f - MXBMRP3 (github.com/thomas4f/mxbmrp3) | MIT |
| Track map of the online player view (approach) | `web/players.js` | thomas4f – MXBMRP3 (github.com/thomas4f/mxbmrp3) | MIT |
| Microsoft Edge WebView2 Runtime | installed with Windows / Edge (not shipped) | Microsoft | Microsoft software licence |

MXB TrackTalk (submodule `voice/`) lists its own third-party parts in `voice/THIRD-PARTY-NOTICES.md`.