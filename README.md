# MXB-UI

**The MX Bikes UI total overhaul mod.** MXB-UI replaces the complete user interface of MX Bikes with HTML/CSS/JS – in the
original look, with custom themes, a browser UI editor and a 1:1 converter for PiBoSo's menu files. It works with mouse,
keyboard and gamepad, adds features the game lacks, and gives other plugins a native settings page in the game's menus.

Website, documentation, UI editor and downloads: **<https://dmkrtz.github.io/mxb-ui/>**

## Features

- **Native look, any theme** – every game page is drawn from the game's own menu data; themes restyle or rearrange it.
- **UI editor** in the browser – move elements, change fonts, colours and sprites, export a theme.
- **Controller navigation** with button prompts, on-screen keyboard.
- **Plugin settings in the game** – other plugins describe their settings as JSON and appear under Settings > Plugins and
  in a floating window while riding ([Plugin API](https://dmkrtz.github.io/mxb-ui/plugins.html)).
- **Modules** – scene and camera, menu music, better chat, online player view, server browser with live riders,
  MXB-Mods widget and in-game browser, problem reports.
- **Signed self-update** – updates are installed only with a valid signature of the author's key.
- Ships **MXB TrackTalk**, proximity voice chat (its own repository).

## How it works

| Part | Source | What it does |
|---|---|---|
| Loader | `src/loader.cpp` → `mxb_htmlui.dlo` | What the game loads. Small and stable: picks and verifies the core, replaces it while the game runs (updates, development), keeps the registry of other plugins' settings. |
| Core | `src/htmlui.cpp` + headers → `mxbui_core.dll` | Reads the game's menu state, hosts the HTML layer (WebView2, composited over the game), turns clicks / keys / pad input into the game's own actions, runs the modules and the updater. |
| Web UI | `web/` | Renders every game page from the state the core sends (`widgets.js`, `app.js`), themes in `web/themes/`. |
| UI editor | `editor/` | The browser editor; it runs the real web UI as its live preview. |

How the game was analysed and why each part works the way it does: [Game Analysis](https://dmkrtz.github.io/mxb-ui/analysis.html)
and the [Technical Reference](https://dmkrtz.github.io/mxb-ui/developer.html) (also in `documentation/`).

## Services

| Service | Purpose |
|---|---|
| Update check (`update_url` in `htmlui.ini`) | Signed update description; nothing is installed without a valid signature. `off` disables it. |
| `servers.mxb-mods.com` | Online Services (optional, can be switched off): live server list, player presence. |
| `mxb-mods.com` API | MXB-Mods widget (trending / popular / new mods). |
| Problem reports (`report_url`) | Only when the player sends a report; anonymised before the preview. |

## Building

Windows, MinGW-w64 g++ (winlibs, UCRT, posix-seh; GCC 16) – path in `MXBUI_GXX` or on `PATH`, Python 3 for the
documentation. MXB TrackTalk is built along when its repository is checked out as `voice\`.

```
.\build.ps1                       # -> dist\plugins\ (mxb_htmlui.dlo, mxb_htmlui_data\, TrackTalk)
.\Deploy.ps1                      # into a local game installation (test)
python tools\docs2html.py --out <folder>    # the documentation website
```

Third-party parts and their licences: `third_party/` (MinHook, WebView2 SDK), `web/pad/` (Kenney input prompts,
SVG Repo icon). Game graphics are not part of this repository: the build converts them from an installed game.

## Credits

MXB-UI is made by **dmkrtz**, developed together with **Claude** (Anthropic) as an AI pair programmer.
Third-party parts, their authors and licences: [`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md).

## Licence

Source-available, not open source: you may read, analyse, review and build this code to verify the releases – see
[`LICENSE`](LICENSE). Copyright (c) 2026 dmkrtz.
