# MXB-UI

**The MX Bikes UI total overhaul mod.** MXB-UI replaces the complete user interface of MX Bikes with HTML/CSS/JS – in the
original look, with custom themes, a browser UI editor and a 1:1 converter for PiBoSo's menu files. It works with mouse,
keyboard and gamepad, adds features the game lacks, and gives other plugins a native settings page in the game's menus.

> **Dirtworks RTX / Graphics Overhaul RTX (a replacement `opengl32.dll` beside the game):** it is advisable **not to run MXB-UI together with them**. It works, but with limits: the scene module (the menu sun and background colour) is switched off for the run so the main menu is not lit wrongly (`[modules] replacement_ok=1` in `config.ini` keeps it on - and also the device scan that crashed while a track loads - at your own risk), MXB-UI sets the game's viewport and scissor box back itself, and the picture can still differ from the original look. If something looks wrong, switch the replacement OpenGL off first before you send a report.

Website, documentation, UI editor and downloads: **<https://dmkrtz.github.io/mxb-ui/>**

## Stability in 1.2.31

With Runtime Fixes 1.0.16, open **Settings > Plugins > MXB Runtime Fixes > Stability** for local memory trends and optional alerts. See the [user guide](documentation/MXBIKES-HTMLUI.md#memory-alerts) for recovery and compatibility details.

## Features

All of them with pictures: **[Features](https://dmkrtz.github.io/mxb-ui/features.html)**.

![The server browser with Favorites and History (theme mxbui-original, sample data)](docs/img/features/server-browser.jpg)

- **Every page, rebuilt** – the whole menu interface, the pit box, the riding HUD's chat and the replay, drawn into the
  game's own picture in every display mode (windowed, borderless, exclusive full screen); any window shape (16:9 to
  32:9, 4:3), eight languages. **F9** brings back the game's own menus.
- **Themes** – mxbui-original (default), mxbui-dark, original, original-html; build your own by hand or with the
  **UI editor** in the browser.
- **Controller and keyboard** – every page with the gamepad (Xbox, DualShock, DualSense, DirectInput): focus ring,
  button prompts, on-screen keyboard; actions on release, so no press answers the question it opened.
- **Server browser** – favorites, history, filters (class, track, session, ping, full / password / spam / rude names,
  order, grouping), live riders and TrackTalk counts, **Retry** when joining hangs on "Syncing... / Waiting", Enter joins
  from the password field, Y / X search and info with the controller.
- **Better chat** – your chat look, Steam avatars and names, coloured server messages, the F5 window with its own
  "Say:" line, polls as card / line / banner that show your vote, **quick chat** for the gamepad, private messages, a
  clear note when the server has the chat switched off.
- **Online player view** (Tab) – every rider with lap times and penalties next to a live track map, private message in
  two keys, a TrackTalk mute button.
- **Plugin window** (F8) on the track, **replay** with full controller control, the mouse pointer only while you move it.
- **Main menu** – settings bar, scene and camera per menu, smart camera, sun and background, menu music (files, YouTube,
  Spotify), MXB-Mods widget and in-game browser.
- **Plugin settings in the game** – other plugins describe their settings as JSON and get native pages under
  Settings > Plugins, live cards on the track and one update window
  ([Plugin API](https://dmkrtz.github.io/mxb-ui/plugins.html)).
- **Signed self-update** (Stable / Preview, per plugin via Settings > Interface > Updates > Plugin Updates), installer and uninstaller, settings backup file, report window (Alt+Shift+F),
  optional anonymous crash reports.
- Works with **[MXB TrackTalk](https://github.com/dmkrtz/mxb-tracktalk)** (proximity voice chat, off until you switch it on)
  and **[MXB Runtime Fixes](https://github.com/dmkrtz/mxb-runtime-fixes)** (faster loading, crash fixes) - each a plugin of its
  own with its own repository and download. MXB-UI's ZIP holds MXB-UI only; its setup offers the two as options (not ticked for
  a new installation).

## How it works

| Part | Source | What it does |
|---|---|---|
| Loader | `src/loader.cpp` → `mxb_htmlui.dlo` | What the game loads. Small and stable: picks and verifies the core, replaces it while the game runs (updates, development), keeps the registry of other plugins' settings. |
| Core | `src/htmlui.cpp` + headers → `mxbui_core.dll` | Reads the game's menu state, hosts the HTML layer (WebView2, drawn into the game's own frame like the Steam overlay; a layer composed over the game window as the fallback), turns clicks / keys / pad input into the game's own actions, runs the modules and the updater. |
| Web UI | `web/` | Renders every game page from the state the core sends (`widgets.js`, `app.js`), themes in `web/themes/`. |
| UI editor | `editor/` | The browser editor; it runs the real web UI as its live preview. |

How the game was analysed and why each part works the way it does: [Game Analysis](https://dmkrtz.github.io/mxb-ui/analysis.html)
and the [Technical Reference](https://dmkrtz.github.io/mxb-ui/developer.html) (also in `documentation/`).

## Services

| Service | Purpose |
|---|---|
| Update check (`update_url` in `htmlui.ini`) | Signed update description; nothing is installed without a valid signature (for MXB-UI, MXB TrackTalk, MXB Runtime Fixes and every plugin that names a key; a third-party plugin without its own key is trusted by its pinned https address and SHA-256 and shown as "Not signed" in the update window, installed only after your click). `off` disables it. |
| `servers.mxb-mods.com` | Online Services (optional, can be switched off): live server list, player presence. |
| `mxb-mods.com` API | MXB-Mods widget (trending / popular / new mods). |
| Problem reports (`report_url`) | When the player sends a report (anonymised, with a preview; an optional private contact) - and crash reports: by default after a question, optionally automatically (Features > Crash reports). "My Reports" (the bell) asks the same service for the replies: at the start, then every 30 minutes while a report is open; can be switched off. |
| MXB-Mods browser | A second WebView2 window on `mxb-mods.com` and file hosts, only after a click. |
| YouTube / Spotify (Music module) | Only when the player plays a YouTube link or signs in to Spotify with their own client id. |
| MXB TrackTalk | Off until switched on: room request to `servers.mxb-mods.com`, signalling at `voice.mxb-mods.com`, STUN (only if you allow direct connections), the voice relay (Cloudflare Realtime TURN, mxb-mods.com's own relay as a second route; TrackTalk 1.0.28+ - direct peer to peer with the riders of the room only if you allow it; 1.0.27 and older always connected directly). |
| Full list with data, timing and switches | [Privacy & Safety](documentation/MXBIKES-HTMLUI-SAFETY.md) |
| Untested setups (AMD / Intel graphics, Windows 10, other game builds) and known limitations | [Known issues](documentation/MXBIKES-HTMLUI-KNOWN-ISSUES.md) |

## Updates

Every plugin updates on its own: it lives in its own repository with its own releases and its own signed update channel (the release `updates`). MXB-UI only reads the channels and offers what is new in one window (Settings > Interface > Updates; the channel, Stable or Preview, can be chosen per plugin). Nothing is copied from one repository into another.

| Plugin | Repository | Stable | Preview |
|---|---|---|---|
| MXB-UI | [dmkrtz/mxb-ui](https://github.com/dmkrtz/mxb-ui) | [update.json](https://github.com/dmkrtz/mxb-ui/releases/download/updates/update.json) | [update-preview.json](https://github.com/dmkrtz/mxb-ui/releases/download/updates/update-preview.json) |
| MXB TrackTalk | [dmkrtz/mxb-tracktalk](https://github.com/dmkrtz/mxb-tracktalk) | [tracktalk-update.json](https://github.com/dmkrtz/mxb-tracktalk/releases/download/updates/tracktalk-update.json) | [tracktalk-update-preview.json](https://github.com/dmkrtz/mxb-tracktalk/releases/download/updates/tracktalk-update-preview.json) |
| MXB Runtime Fixes | [dmkrtz/mxb-runtime-fixes](https://github.com/dmkrtz/mxb-runtime-fixes) | [fixes-update.json](https://github.com/dmkrtz/mxb-runtime-fixes/releases/download/updates/fixes-update.json) | [fixes-update-preview.json](https://github.com/dmkrtz/mxb-runtime-fixes/releases/download/updates/fixes-update-preview.json) |
| MXB FPV Drone | [dmkrtz/mxb-fpvdrone](https://github.com/dmkrtz/mxb-fpvdrone) | [fpvdrone-update.json](https://github.com/dmkrtz/mxb-fpvdrone/releases/download/updates/fpvdrone-update.json) | (Stable only) |

Each description is signed with the plugin's own key; its public key is compiled into the plugin (`MXBUI_UPDATE_INFO`), and MXB-UI installs nothing whose signature, SHA-256 or core hash does not match. The current version of a channel is the `version` in its `.json`. This release's `tools\Publish-Site.ps1` publishes only MXB-UI and the website; the plugins publish themselves (`tools\Publish-Update.ps1` in TrackTalk and Runtime Fixes, `release.ps1` in FPV Drone).

Each plugin repository has an `UPDATES.md` (channel addresses, what is checked, installing by hand). Plugin authors: [Plugin updates for authors](documentation/PLUGIN-UPDATES-FOR-AUTHORS.md).

The `tracktalk-*` / `fixes-*` files in MXB-UI's release `updates` are a frozen bridge for old installations (TrackTalk 1.0.25 and older, Runtime Fixes 1.0.8 and older still look there); they are no longer updated.

## Building

Windows, MinGW-w64 g++ (winlibs, UCRT, posix-seh; GCC 16) – path in `MXBUI_GXX` or on `PATH`, Node.js and Python 3 for the
documentation. The build needs both submodules (`voice\`, `fixes\`) and also builds MXB TrackTalk and MXB Runtime Fixes.

```
.\build.ps1                       # -> dist\plugins\ (MXB-UI, MXB TrackTalk, MXB Runtime Fixes)
.\Deploy.ps1                      # into a local game installation (test)
python tools\docs2html.py --out <folder>    # the documentation website
```

Third-party parts and their licences: `third_party/` (MinHook, WebView2 SDK), libdeflate (from `fixes/third_party`), `web/pad/` (Kenney input prompts,
SVG Repo icon). Game graphics are not part of this repository or of the download: the plugin makes them at its first start from the player's own `ui.pkz`.

## Credits

MXB-UI is made by **dmkrtz**, developed together with **Claude** (Anthropic) as an AI pair programmer.
Third-party parts, their authors and licences: [`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md).

## Licence

Source-available, not open source: you may read, analyse, review and build this code to verify the releases – see
[`LICENSE`](LICENSE). Copyright (c) 2026 dmkrtz.
