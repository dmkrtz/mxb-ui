# Credits and third-party notices

**MXB-UI** is made by **dmkrtz**. Most of its code and documentation was written together with **Claude** (Anthropic),
used as an AI pair programmer through Claude Code. Copyright (c) 2026 dmkrtz – see [`LICENSE`](LICENSE).

MX Bikes is a game by **PiBoSo**. MXB-UI is an independent plugin, not affiliated with or endorsed by PiBoSo. The game's
graphics, fonts and texts are not part of this repository or of the download: the plugin makes them at its first start
from the player's own copy of the game (`ui.pkz`), on the player's PC (they remain PiBoSo's property). The theme preview pictures in the download and the
background pictures of the website's editor show the game (its logo, a bike, a rider) so that a theme can be recognised; they are PiBoSo's property, shown only to
identify the game.

## Third-party parts

| Part | Where | Author | Licence |
|---|---|---|---|
| MinHook 1.3.3 | `third_party/minhook/` | Tsuda Kageyu | BSD 2-Clause (`third_party/minhook/LICENSE.txt`) |
| WebView2 SDK 1.0.4370.26 (headers, `WebView2Loader.dll`) | `third_party/webview2/` | Microsoft | BSD 3-Clause (`third_party/webview2/LICENSE.txt`, `NOTICE.txt`) |
| "Input Prompts" controller and keyboard icons | `web/pad/` | Kenney (www.kenney.nl) | CC0 (`web/pad/LICENSE-kenney-input-prompts.txt`) |
| "Enter Sansman" Bold / Bold Italic (the typeface MX Bikes draws its menus with - used by the themes that render text as a real font; the four files are included unchanged, with the licence) | `web/fonts/enter-sansman/` | Digital Graphic Labs (www.digitalgraphiclabs.com) | Freeware: free to use, copy and distribute if not sold and all original files incl. the licence are kept (`web/fonts/enter-sansman/!license.txt`) |
| PlayStation button icon | `web/pad/ps/guide.svg` | SVG Repo (www.svgrepo.com) | MIT (`web/pad/LICENSE-svgrepo-playstation.txt`) |
| Track map of the online player view (approach; no code copied) | `web/players.js` | thomas4f – MXBMRP3 (github.com/thomas4f/mxbmrp3) | MIT (`licenses/MXBMRP3-LICENSE.txt`) |
| libdeflate 1.26 (decompressor: reads the player's `ui.pkz`) | `fixes/third_party/libdeflate/` | Eric Biggers | MIT (`fixes/third_party/libdeflate/COPYING`) |
| MinGW-w64 runtime (libgcc, libstdc++, winpthreads), linked into the plugin files | the built `.dlo` / `.dll` | the GCC project, the MinGW-w64 project | GPL 3 with the GCC Runtime Library Exception (libgcc, libstdc++); MIT + BSD notices (winpthreads) - texts shipped in `licenses` (`fixes/third_party/mingw-runtime/`) |
| Microsoft Edge WebView2 Runtime | installed with Windows / Edge (not shipped) | Microsoft | Microsoft software licence |

MXB TrackTalk (submodule `voice/`) lists its own third-party parts in `voice/THIRD-PARTY-NOTICES.md`.