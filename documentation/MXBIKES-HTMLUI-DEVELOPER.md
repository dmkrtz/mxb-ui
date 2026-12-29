# MXB-UI – Technical Reference

How to bring an HTML/CSS/JS interface into the game, talk to the game, and build your own themes or tools
(theme maker, custom panels). Updated for MXB-UI 1.2.31 on 29 December 2026 (loader `mxb_htmlui.dlo` + core `mxbui_core.dll`), tested with
MX Bikes Standalone beta21g and Steam.

Related documents:
* `MXBIKES-HTMLUI.md` – User Guide: usage, installation, test status
* `MXBIKES-HTMLUI-PLUGINS.md` – For Developers: Plugin API - the settings API for other plugins, step by step
* `MXBIKES-HTMLUI-EDITOR.md` – UI Editor: building themes visually
* `Tools\mxb-ui\web\themes\README.md` – Themes & Attribute Reference (for designers)
* `MXBIKES-HTMLUI-ANALYSIS.md` – Game Analysis: how the game was analysed, what does what, problems and solutions
* Source code: `Tools\mxb-ui\` (`src\` plugin C++, `web\` interface, `tools\` converter, `test\` test tools)

Labels: **[live]** = verified in the real game, **[analysis]** = derived from the game code, not used live.

---

## Loader 10 and Runtime Fixes 1.0.16

Loader 10 detaches the log callback before the old core closes its log. The plugin API remains at version 5. The 1.2.31 update includes loader 10 and accepts loaders from version 4. Restart the game to load the new loader.

Runtime Fixes publishes a version 1 `stability` object through its existing plugin description. MXB-UI adds the menu page for `mxb-fixes` only when that object validates. The toggle sends a boolean `memory_alerts` setting. An older plugin or an absent description leaves the page unavailable. The measurements use the existing frame callback and a fixed 21-element history. No additional polling thread is needed.

## 1. Overview

```
 MX Bikes (mxbikes.exe, OpenGL)
   │  loads plugins\*.dlo (PiBoSo plugin interface)
   ▼
 mxb_htmlui.dlo  (loader, src\loader.cpp: picks and starts the core, swaps it for updates,
   │                holds other plugins' registrations - section 15)
   ▼
 mxb_htmlui_data\mxbui_core.dll  (core, src\htmlui.cpp)
   ├─ redirects 2 calls in the frame loop: UI input, UI drawing
   ├─ reads dialogs/items directly from game memory  ──►  JSON "state"  ──┐
   ├─ executes commands from the HTML (like a real click)  ◄── "act\t..."  ──┤
   └─ WebView2 (Edge) as a transparent topmost layer over the game window   │
                                                                                ▼
                                   https://mxbui.example/  =  web\ of the running core
                                   (plugins\mxb_htmlui_data\web\ or versions\<x.y.z>\web\)
                                   index.html, app.js, widgets.js, uiglobal.js, fonts.js, i18n.js,
                                   nav.js, osk.js, badge.js, menus*.js, plugins*.js, ...
                                   themes\<name>\theme.css, ui.html, dialogs\*.html
```

Principles the whole system depends on:

1. **The game stays in charge of logic and data.** The HTML only displays what the game currently has and reports
   user interactions back. Every interaction triggers the same path in the game as the original mouse (same engine commands, same events).
2. **No state in the HTML that contradicts the game.** After every action the new state comes from the game; the HTML
   adopts it (exception: briefly, the slider value being dragged and the open dropdown).
3. **Better native than wrong.** If something does not fit (signature, structure, page), the game shows its own UI.

---

## 2. How the plugin gets into the game

### 2.1 MX Bikes plugin interface

At startup the game loads every `*.dlo` in the `plugins` folder (it is a normal Windows DLL, x64). Expected exports
(PiBoSo telemetry interface, in the loader `src\loader.cpp`, end of the file):

| Export | Value / purpose |
|---|---|
| `GetModID()` | `"mxbikes"` |
| `GetModDataVersion()` | `8` |
| `GetInterfaceVersion()` | `9` |
| `int Startup(char* savePath)` | once on load; return `-1` = do not load, `0` = load without telemetry (the loader always returns `0`) |
| `void Shutdown()` | on exit: stops the core |
| `MXBUI_GetApi(int version)` | not part of the game interface: other plugins get the settings API here (`MXBUI_Load()`, section 13) |

The telemetry functions of the interface (RunInit, RunTelemetry …) are not needed – the plugin only uses
`Startup`/`Shutdown` as its entry point. With `-dedicated` on the command line the core stays passive.

### 2.2 Hooking in

Loader `Startup` -> `ChooseCore`/`LoadCore` (section 15) -> core `MXBUICore_Start` -> `Install()`:
1. **Signature scan** (`src\sigs.h`, `sig::Resolve`): finds all required locations in the running game via byte signatures with
   placeholders – no fixed addresses. If a mandatory signature is missing, the plugin stays passive (reason in the log).
2. **Two 5-byte CALLs** in the frame function are redirected to a trampoline within range:
   `HookUiInput` (instead of UI input) and `HookUiDraw` (instead of UI drawing). Beforehand it checks that the
   original bytes are there; `MXBUICore_Stop` (on `Shutdown` or before a reload) writes them back.
3. **Window subclass** on the game window: mouse and some key messages go to the WebView.

Frame sequence of the game **[analysis]**: input (DirectInput) -> **UI input** -> game update -> 3D scene -> **UI drawing**
(msg 5 to all dialogs, dialogs, mouse cursor, tooltip/guide) -> SwapBuffers.

In HTML mode:
* UI input: the native UI receives no mouse/keys; instead the plugin processes the commands from the HTML
  (`RunCommands`).
* UI drawing: msg 5 still goes to all dialogs (so their logic keeps running); only items the game has to draw
  itself are drawn (3D views, runtime textures). After that the state is sent to the HTML (`PushState`).

### 2.3 WebView2

* Microsoft Edge WebView2 (the runtime is included in Windows 11), `WebView2Loader.dll` is located in `plugins\mxb_htmlui_data\`.
* The layer is drawn **into the game's own frame**, like the Steam overlay (since 1.0.66, `src/inframe.cpp`): the WebView
  ("visual hosting", `DefaultBackgroundColor` = transparent) renders into a Windows.UI.Composition visual that is on no
  window; Windows Graphics Capture takes its picture (only when it changed) and the plugin's SwapBuffers hook draws it over
  the finished game frame (premultiplied alpha) - on the graphics card via `WGL_NV_DX_interop2` (NVIDIA, AMD, Intel; the
  Direct3D device is created on the card that runs the game's OpenGL), otherwise through memory. On the graphics card the
  shared texture is locked only when a new picture arrived and copied into a GL texture of its own (`glCopyImageSubData`, or a
  framebuffer blit where the driver refuses that - AMD); every other frame draws that copy without a lock (1.1.1: the lock in
  every frame made the CPU wait for the card, 1 - 9 ms a frame). Whatever is transparent in
  the HTML shows the game image. The interface is part of the game's picture: it shows in every display mode (also a
  borderless full screen game that the driver puts directly on the monitor - nothing over the game window shows there),
  in screenshots and in game capture. The page renders at scale 1 (one page pixel = one pixel of the game's picture).
  Fallback when that is not possible (Windows 10 before 1903, an error - logged `in-frame: ...`) or `in_frame=0`: the
  WebView as a DirectComposition layer on the game window, composed over the OpenGL image by Windows.
* Files: the `web\` folder of the running core is mapped as **`https://mxbui.example/`** (`SetVirtualHostNameToFolderMapping`,
  CORS blocked) - `plugins\mxb_htmlui_data\web\` for the installed core, `%LOCALAPPDATA%\MXBikesHtmlUI\versions\<x.y.z>\web\`
  for an installed update (section 15). Start page from `htmlui.ini` `url=` (default `https://mxbui.example/index.html`),
  theme appended as `?theme=`: the player's choice (`theme=` in `<save path>\mxb-ui\settings.ini`, set on the Interface page)
  wins over `theme=` in `htmlui.ini` (shipped: `mxbui-original` - a new installation starts with it; an existing
  `htmlui.ini` keeps its value on updates); neither (an installation from before 0.9.51) = once `mxbui-original`,
  written to the player's `settings.ini` (not in the self-test); a theme picked later in the game stays.
  Do not use a `.local` host name: WebView2 then waits about 2 s for a name lookup before the first file (measured: page
  ready after 2036 ms with `mxbui.local`, 64 ms with `mxbui.example`). An older INI with `mxbui.local` is corrected in
  memory on load (the file itself is not changed).
* INI keys (`plugins\mxb_htmlui_data\htmlui.ini`, section `[htmlui]`, read in `LoadConfig`; since 0.10.28 in the save folder `Documents\PiBoSo\MX Bikes\mxb-ui\htmlui.ini`, next to the player's `settings.ini`; written by the plugin with the built-in defaults when missing, an older one from the plugin folder / `%LOCALAPPDATA%` taken over; the keys / pages of a newer version added once - `written_by=<version>` -, `EnsureIni`):

| Key | Default (missing key) | Meaning |
|---|---|---|
| `toggle_key` | `F9` | classic UI <-> HTML: `F1`..`F24` or one letter, optionally `Ctrl+` in front |
| `plugins_key` | `F8` | floating plugin window while riding (section 13); `F1`..`F24`, a letter/digit, anything else (`off`) = none |
| `start_html` | `1` | 1 = MXB-UI at game start, 0 = classic UI |
| `pages` | none (classic UI everywhere) | pages handled by the HTML (`,` or `;` separated; the written / shipped INI lists menus, loading, pit, riding, replay, gate selection, multiplayer pit and riding online). When `written_by` differs from the running version, the default pages that are new since `pages_known` are added (`LoadConfig`) - a page you removed stays removed |
| `devtools` | `0` | DevTools/context menu, test mode (see below and section 10) |
| `in_frame` | `1` | 1 = the layer drawn into the game's frame, 0 = DirectComposition layer on the game window (see above) |
| `in_frame_gpu` | `1` | 0 = the in-frame picture always through memory (a driver whose graphics-card path shows nothing) |
| `ui_fps_limit` | `1` | 1 = Chromium keeps its 60 frames a second limit for the page; 0 = lifted (`--disable-frame-rate-limit`): the page then runs at thousands of frames a second (measured), so only for tests |
| `plugin_huds` | `1` | other plugins' live status cards (MXB TrackTalk ...) drawn by MXB-UI in the theme (`src/pluginhud.h`); 0 = the plugins draw their own |
| `report_url` | `https://reports.mxb-mods.com/` | see "Report a problem" below |
| `slowcpu` | `0` | test only, see below |
| `written_by` | - | written by the plugin: the version that last added its keys / pages |
| `pages_known` | - | written by the plugin: the default pages of that version (a file without it gets every missing default page once) |
| `perf` | `0` | performance log line every 10 s (section 14) |
| `url` | `https://mxbui.example/index.html` | start page; `?selftest` in it switches on test mode and `perf` |
| `theme` | empty (= `mxbui-original`, saved once to the player's `settings.ini`) | installation default; the player's `settings.ini` wins |
| `update_url` | `https://github.com/dmkrtz/mxb-ui/releases/download/updates/update.json` | signed update description; `off` = no checks (section 15) |

* The player's own choices are in `<save path>\mxb-ui\settings.ini` (section `[htmlui]`): `theme`, `update_check`
  (`start`/`off`), `update_interval` (`30`/`1` minutes), `update_channel` (`stable`/`preview`), `update_channel_<plugin id>` (`stable`/`preview`; empty = like `update_channel`, set on Settings > Interface > Updates > Plugin Updates), `update_skip` (skipped
  version), `welcome` (`1` or missing = the welcome dialog is still to come and Online Services send nothing -
  `OnlineConsentPending`; `0` after "Let's ride". A missing key counts as "not chosen", so an installation upgraded from a
  version without the dialog asks too).
* Seamless switch (game start, every page that changes from the game's UI to the HTML): the layer replaces the
  game's menu only once the page has drawn the new state. Every `state` carries a number (`seq`); the page answers
  `painted\t<seq>` when the state is drawn completely (no dialog template still loading, all game fonts loaded) and
  two animation frames have passed. Until then the WebView renders off screen (not drawn into the frame; with the
  DirectComposition fallback its visual is moved to x = -32000; controller visible) and the game keeps drawing its own menu; limit 400 ms, then the layer is shown
  anyway (logged: `HTML layer ready after N ms`). Measured on the test machine: 47-78 ms at game start.
* Hold (game start for 20 s, after a theme switch / page reload / WebView restart for 5-8 s): while the page is not
  ready or has not drawn yet, the classic menu is not drawn at all - only what stays native (3D bike, background) -
  and the menu ignores input. During the game's splash the loaded page already renders off screen, so its first
  picture comes quickly. If the hold lasts longer than 300 ms, a line `MXB-UI loading...` is drawn in the game's own
  font (engine command `0xb8` loads `ui/main.fnt` - result 0 = loaded, 1 = not found; `0xb9` draws the text, screen
  coordinates 0..1, size relative to the height). After the hold time the classic menu comes back (WebView2 very slow
  or missing).
* WebView2 crashes: `ProcessFailed` - page process ended or hanging -> the page is reloaded; browser process ended ->
  the whole layer is rebuilt on the next frame; after 3 failures the classic menus stay for this game session.
  `NavigationStarting` resets "page ready", so a page that reloads itself is also waited for.
* Steam overlay (Shift+Tab): Steam draws it into the game's own frame, under our layer, so the layer is hidden while
  it is open. Detected through Steam's overlay renderer injected into the game (`gameoverlayrenderer64.dll` exports
  `SteamOverlayIsUsingMouse` / `SteamOverlayIsUsingKeyboard`, polled every frame) - tested with a real Shift+Tab; the
  steam_api callback `GameOverlayActivated_t` (id 331) is registered as well but did not arrive in that test.
  Steam's corner notifications stay under a shown HTML page.
* Version badge (Ctrl+V): the engine draws the game version from a texture made once at start - its text cannot be
  extended. The plugin finds the game's switch (code pattern `mov edx,0x2F` ... `mov edx,[flag]; xor edx,1;
  mov [flag],edx`) and the version (the string after `mxbikes.ico`). The game passes the switch to the engine every
  frame; on HTML pages the plugin holds it at 0 (the engine draws nothing) and keeps the player's Ctrl+V state itself
  (the switch moving to 1 = a press); on leaving the HTML (riding, classic UI, core stop) the player's state goes back.
  The page (`web/badge.js`, `{"type":"badge","on","text"}`) draws `<game> - <plugins> - MXB-UI x.y.z` in a closed
  shadow DOM (no theme/editor access), first child of the stage with z-index 0 - under every dialog, like the
  original - bottom right, max. half the width, wrapping upwards; values of the original bottom bar (`ID_DARKBOX1`
  0x7F000000, 30/900 per line; text main.fnt 20/900, #F0F0F0, 10 units padding), bar colour only where the page has
  no bar. The plugin list comes from the loader (`HostExtVersions`): per loaded `plugins\*.dlo`, once, from (1) its `Register()` (the
  calling module is noted), (2) the export `MXBUI_PluginInfoData` (macro `MXBUI_PLUGIN_INFO`), (3) its Windows version
  resource (ProductName + ProductVersion); plugins without any of these are left out.
* WebView user data (`WebView2\`), log (`htmlui.log`, or `htmlui-<pid>.log` if another game instance holds it), test
  files, installed updates (`versions\`) and the private core copies (`run\`): `%LOCALAPPDATA%\MXBikesHtmlUI\`.
* `devtools=1` in the INI: right-click "Inspect" / F12. Test mode (`devtools=1` or `?selftest` in the url) in addition
  writes `state.json` (contains field contents – only for development) and `plugin-<id>.json` (each changed plugin
  description, section 13).
* `report_url=` in the INI: where "Report a problem" (Alt+Shift+F, `src/report.h`, `web/report.js`) sends its JSON
  (https only; default `https://reports.mxb-mods.com/`). Anonymized in the plugin before the preview and the
  sending: Windows user / computer / profile name, own Steam name, riders' names, Steam IDs, MX Bikes GUIDs, IP addresses
  (four numbers starting with 10+ or with a port - versions like `1.36.1.1` stay). Each report becomes an issue of the MXB-UI repository (label `report`).
  Since 1.2.15 two fields go beside the report: `contact` `{name, guid, discord}` (only what the player ticked / typed; not anonymised, never in the
  issue - the worker keeps it under `contact:<issue>`, read with `GET /contact/<issue>` and the secret `ADMIN_TOKEN`) and `inbox` (a random 64-hex
  mailbox key in settings.ini `report_inbox`; the worker keeps its SHA-256). The plugin (`report.h`, thread `MbWorker`) reads the replies:
  `POST <report_url>mine {key}` at the start and every 30 minutes while a report is open, `GET <report_url>public` when "My Reports" opens, and
  hands the answers to the page (`{"type":"reports",...}`, `web/myreports.js`). settings.ini: `report_mailbox` (1/0), `report_seen` (highest
  comment id read - the bell's number), `report_contact`, `report_discord`. Release notes carry "Fixed issues: #12, #15"
  (`tools/Check-FixedIssues.ps1`; `.github/workflows/fixed-issues.yml` comments "Fixed in v..." on a published release).
* MXB Runtime Fixes (`fixes\`, its own repository and plugin `mxb_fixes.dlo`, shipped and updated with MXB-UI like TrackTalk): faster loading and the crash fixes of mxbfix, every fix found by a pattern of the game's bytes and only where the slow / faulty code is there exactly once. Its settings come through the plugin settings interface (Settings > Plugins > MXB Runtime Fixes). The crash fixes lived in MXB-UI (`src/gamefixes.h`, page "Game fixes") until 1.0.21.
* Crash reports (`src/crash.h`, `web/crashprompt.js`): an unhandled-exception filter (kept in front of the game's / other plugins' filters,
  chained to them) writes `crash-pending.txt` in the data folder: exception code, the crashing address and up to 32 stack frames as
  `module+offset` (file names only), the game build, the loaded `.dlo` plugins. At the next start in the main menu - a crash in which a frame
  is in MXB-UI or MXB TrackTalk (`mxbui_core*`, `tracktalk_core*`, `mxb_htmlui*`, `mxb_tracktalk*` or their data folders) can be
  sent without a question when the setting is "automatically"; a crash of the game alone is always only ASKED (the question says that MXB-UI and TrackTalk did not take part), and "off" sends nothing. It is
  sent through `report_url` as category `crash` (label `report: crash`) together with the log of the crashed session
  (`htmlui.prev.log`), anonymized like every report. Features page "Crash reports": ask after a crash (default) / send automatically /
  off (`config.ini` `[crash] reports=0|1|2`).
* **Problem reports**: the report service (`services/report-worker/`, a Cloudflare Worker) takes the reports (JSON POST up
  to 512 KB; 6 per hour and sender, 300 a day; no IP addresses stored) and opens an issue in the MXB-UI repository: label
  `report` + one label per category, the text and the environment in the issue, the game state and the log as collapsed
  comments. Its GitHub token can only write issues. `ENABLED=0` switches it off.
* `slowcpu=N` in the INI (test only, 2..20): the HTML runs N times slower (DevTools CPU throttling) - a slow PC on a fast
  test machine. `test\Live-Explore.ps1 -SlowCpu 6` sets it for one run. Renders over 30 ms are logged (`js: render ...`).
  Rule for page code: never read sizes or computed styles (`getBoundingClientRect`, `clientWidth`, `getComputedStyle`)
  between DOM changes of a render - collect the reads and do them once the page is complete (each read in between makes
  the browser lay out the whole page again).

### 2.4 Mouse and keyboard

* Mouse: the subclass forwards mouse messages to the WebView (`SendMouseInput`). The HTML reports with
  `hover\t1` / `hover\t0` whether the mouse is over an HTML element. If it is not (empty area, e.g. the bike in the
  main menu), **the game also** receives the mouse (dragging the camera). A drag that starts on an empty area stays
  with the game until the button is released.
* Keys: Esc, Enter, Space, arrows, Tab, Backspace, PageUp/PageDown arrive in the HTML as `{"type":"key","vk":<code>}`.
  The HTML decides (`web/nav.js`: spatial focus navigation; Esc in a focused input field = cancel, otherwise `esc` to the game).
* Gamepad: the plugin polls XInput (loaded at runtime: xinput1_4 / 1_3 / 9_1_0) while the HTML is in control and the game
  is in the foreground, and sends `{"type":"pad","b":<bits>}` on every change - XInput button bits (0x1 up, 0x2 down,
  0x4 left, 0x8 right, 0x10 Start, 0x20 View, 0x100 LB, 0x200 RB, 0x1000 A, 0x2000 B, 0x4000 X, 0x8000 Y) plus
  0x10000/0x20000/0x40000/0x80000 left stick up/down/left/right (not sent by the plugin since 0.9.39 - no menu navigation), 0x100000/0x200000 LT/RT and 0x400000/0x800000/
  0x1000000/0x2000000 right stick up/down/left/right (XInput rx/ry; DirectInput: PlayStation Z/Rz, others Rx/Ry). The
  right stick only scrolls (`nav.js` rsScroll: open dropdown list, the scrolling area, a focused table via a wheel
  event; held: every 90 ms), never navigates. In the browser/editor
  `nav.js` reads the standard Gamepad API instead. Controllers without XInput (PlayStation, generic) are read by the
  plugin through DirectInput (`src/dipad.h`: background, non-exclusive - the game's own use is not disturbed; XInput
  devices are skipped by their raw-input name `IG_`; enumerated at start and on `WM_DEVICECHANGE`) and translated into
  the same bits (Sony VID 054C: cross/circle/square/triangle = A/B/X/Y, L1/R1, L2/R2, Share = View, Options = Start;
  generic: buttons 0-7 = A B X Y LB RB View Start; hat = D-pad).
  On-screen keyboard `web/osk.js` (`MXBOsk.open({input})`): edits the field live (its own `input` events), Done/Cancel =
  Enter/Esc on the field; while open, `nav.js` routes every input there. Settings in localStorage (`mxbui.osk.on`,
  `mxbui.osk.layout` = auto/en/de; auto = the game language). On the Settings > Input pages (`idd_input*_options`) `nav.js` ignores the
  left stick and LT/RT, and LB/RB switch the tab only on a short tap (released within 350 ms; holding tests the
  control), so trying a control only moves the game's input display (replaces the controller test
  mode that had to be switched on with View/Select); View/Select switches the keyboard layout while it is open. While a
  live input display is drawn, the plugin sends the state 60 times a second instead of 20. B goes from a page's content to its active tab (`.w-tab`), from there Esc.
* While `idd_wait_control` (key binding) or `idd_calibration` is visible, neither keys nor gamepad are taken - the game
  gets every input. A page action caused by Enter, Space or pad A reaches the game only once that key is released
  (plugin, `HookUiInputImpl`, at most 2 s): otherwise the binding dialog opened while the key was still held and the
  game took exactly that key as the new binding (reported: "Lean Left" got "XInput A" with the gamepad).
* Value controls (slider, arrow field, dropdown with arrows) change only in edit mode, on every page - also with one
  column (Bike Selection): first A (green ring), then left/right; on a yellow (only focused) control left/right move the
  focus or do nothing (since 1.0.68; before, one-column pages changed the value at once).
* Characters the game fonts lack (all three have only a box for Windows-1252 0x80-0xA0: typographic quotes, dashes,
  ellipsis, euro, non-breaking space ...) are drawn as their plain forms (`MXBFont.plain()`, used by mask / measure /
  draw / width and the vector labels); values sent back to the game are not changed.
* Slider edit mode (`nav.js`, `.nav-edit`, theme variables `--nav-edit-ring` / `--nav-edit-glow`): left/right on a
  focused slider move the focus; A / Enter toggles edit mode, in which left/right (LT/RT: 10) change the value; B, A,
  up/down end it. Scrolling areas (the rows of the Plugins page / floating window): `MXBNav.setScroller({contains(el),
  scroll(dy), rect()})` - up/down stay inside and scroll it, only at its top/bottom the focus leaves it; from outside,
  up/down go into the area first when it lies between the control and the target, left/right never slip diagonally
  into it. The rows have a scrollbar: own item type 13 (`mx_sb`: `count`, `vis`, `top`, `sb` like a list's) with
  exactly the DOM and classes of a list's scrollbar (`.w-list .scrollbar .track .knob`), so every theme styles it like
  its tables; action `scroll` with the new top row. Elements of own dialogs are keyed by name (not by position), so
  scrolling does not recreate them (no flicker). Tab switching with LB/RB moves the focus along.
  The game only remembers its own settings tabs: `menus.js` remembers "Menus"/"Plugins" for the game session (Settings
  left on one of them -> entering Settings opens it again in the same picture), and from one of our pages to a game tab
  our page stays until the game reports that tab active (max. 1.5 s) - no flash of the game's previous page.
  Own pages are laid out from their template before their first picture (`MXBGeneric.prefetch`, `templateRect`), so
  nothing jumps after the first frame. Lists (tables) the same: A enters (green), up/down page the rows, A then opens/applies the row
  (`dbl`), B or left/right leave. When a list's selection changes (keyboard/gamepad or the game), the list scrolls so
  that the selected row is visible. Moving: a control counts as "in that direction" only if its near edge lies beyond the
  middle of the current one (a tall table that starts above is not "below"). After mouse use, the first direction
  press continues from the control clicked last. The browser's own Gamepad API is only polled without the game
  (preview/editor) - in the game the plugin is the only pad source.
* "Assign a control" (`idd_wait_control`): the plugin reads the Guide (Xbox) button with `XInputGetStateEx` (ordinal 100
  of xinput1_4/1_3, button bit 0x0400) - the game reads pads through DirectInput and the normal XInput state, where the
  Guide button does not exist - and clicks `ID_CANCEL` through the game's own event. The page shows a banner
  (`#pad-hint`, text `htmlui.pad_cancel_binding`, theme variables `--pad-banner-back/-text`) when a controller was used
  in this session. If Steam uses the Guide button (Big Picture / overlay), it must be turned off in Steam for MX Bikes. Test input (developer mode): a file `pad.req` with a bit mask in the data folder presses once
  (`test\Live-Explore.ps1` step `pad:<bits>`). A real (virtual) Xbox 360 pad: ViGEmBus driver + `test\padtool.exe`
  (built from the official ViGEmClient source), step `xpad:RIGHT DOWN:120 LB+RB:200 BACK`. In test mode (selftest url /
  devtools) the plugin also reads the pad when the game window is not in the foreground.
* Text input: when the HTML focuses an input field, it sends `kbd\t1` -> the plugin gives the keyboard to the WebView;
  `kbd\t0` gives it back to the game.
* Toggle key (F9, `toggle_key`, optionally `Ctrl+`): the plugin polls it itself (only when the game window is in the foreground).

---

## 3. The game's data model

* **Menu files** (`*.mnu` in `ui.pkz`) define **dialogs**; dialogs contain up to 100 **items**.
  `ui.ui` defines global things (aspect ratio, mouse cursor, tooltip, guide box). 15 menu files, 132 dialogs.
* **Handles** **[analysis]**: dialog = `(file+1)<<20 | (dialog+1)<<12`, item = dialog handle `| (index+1)`.
  The HTML only uses the dialog handle `h` plus the item name.
* **Dialog stack**: the currently created dialogs, each `{handle, visible, modal, blocked}`. `blocked` = an exclusive dialog
  lies on top of it, input is blocked.
* **Pages**: the game navigates via paths such as `home/settings`, `pit/setup`. The plugin reads the current path
  (`page` in the state) and compares it with `pages=` from the INI (`home/*` = everything under home, `*` = everything).
  Known pages: splash, login, home, viewer, pit, background, chat, main_menu, settings, multisetup, world_connection,
  multi_world, hostsetup, time_trial, profiles, view_replay, best_laps, multi_pit, testing_setup, setup, setup_test, replay,
  connection, data_mismatch, mtrack, mtrackm, multi_racesetup, bike_choose, bike_info, gate_choose, password, photo,
  testingday_pit, straightrhythm_pit, errorpage.
* **Item types** (number in the state field `type`):

| No. | Type | HTML placeholder | No. | Type | HTML placeholder |
|---|---|---|---|---|---|
| 1 | Button | `mx-button` | 7 | Editbox (input field) | `mx-edit` |
| 2 | Tab | `mx-tab` | 8 | List (table) | `mx-list` |
| 3 | Spin (value with arrows) | `mx-spin` | 9 | Pull (dropdown) | `mx-pull` |
| 4 | Slider | `mx-slider` | 10 | Text | `mx-text` |
| 5 | Checkbox | `mx-checkbox` | 11 | Bitmap (image/area) | `mx-bitmap` |
| 6 | Radio | `mx-radio` | 12 | Darkbox (dimming) | `mx-darkbox` |

* **Events** to the dialog callback `cb(dialog, msg, value, itemName)`: 1 created, 2 destroyed, 3 shown, 4 hidden,
  5 every frame, 6 Esc, 7 Enter, 9 button click, 10 tab, 0xB spin, 0xC slider, 0xD checkbox, 0xE radio, 0xF list,
  0x10 sort header, 0x11 input field, 0x12 dropdown, 0x13 item draws itself, 0x14 guide. The game logic (e.g. "on
  click on ID_TESTING open page home/testing_setup") lives in these callbacks – that is why the plugin triggers exactly
  these events.

---

## 4. Game -> HTML: messages

All messages arrive as JSON via `window.chrome.webview.addEventListener("message", e => e.data)`.

### 4.1 `state` – complete UI state

Rebuilt every frame for 10 frames after input, a page change or showing the layer, otherwise at most 20 times a second
while shown (or while the switch to the layer is prepared) and 5 times a second while hidden (none while the WebView is
frozen, section 14); sent **only when it changes**, with a running number in front: `{"seq":17,"type":"state",...}`
(answered with `painted`, section 2.3).

```json
{ "type": "state", "active": true, "toggleKey": "F9", "page": "home/settings", "guide": "ID_BIKECHOOSE",
  "dialogs": [
    { "h": 1056768, "name": "idd_options", "visible": 1, "modal": 0, "blocked": 0,
      "items": [ { "type": 2, "name": "id_gfx_tab", "hidden": 0, "disabled": 0, "rect": [0.38125, 0.50625, 0.91111, 0.94444],
                   "active": 1, "text": "Graphics", ... } ] } ] }
```

| Field | Meaning |
|---|---|
| `active` | `true` = HTML mode active and page supported (otherwise the game shows its UI) |
| `toggleKey` | the configured toggle key as text, e.g. `"F9"`, `"Ctrl+F9"` |
| `page` | the game's page path |
| `guide` | name of the item a guide box is currently attached to, otherwise `null` |
| `dialogs[]` | dialog stack from bottom to top; `h` handle, `name` (from the .mnu), `visible`, `modal`, `blocked` |
| `items[]` | all items of the dialog in original order (= drawing order) |

**Fields of every item:**

| Field | Meaning |
|---|---|
| `type`, `name` | type (table above), name from the .mnu (unique within the dialog, case-insensitive) |
| `hidden`, `disabled` | hidden / disabled by the game |
| `rect` | **`[x1, x2, y1, y2]`** normalized 0..1 to the 16:9 stage (watch the order!) |
| `tooltip`, `guide` | text ID for tooltip / guide box (text via the language table) |
| `native` | `true` = the game draws this area itself (3D, runtime texture) -> leave it empty in the HTML |
| `draw` | 2D content drawn by the game itself, captured (section 7) |
| `monitor` | `"input"` only with `kHtmlMonitor` on (section 4.3) |
| `font`, `fs`, `align`, `px`, `py` | text style: font file, size (fraction of the stage height), 0 left/1 right/2 center, text offset (fraction of width/height) |

**Type-specific fields** (colors always as **0xAABBGGRR**, i.e. byte order as in OpenGL – not ARGB!):

| Type | Fields |
|---|---|
| Button | `text`, `textid`, `on`, `s1`/`s2`/`s3` (sprites normal/hover/pressed), `c1`/`c2`/`c3` (text colors) |
| Tab | `group`, `active`, `text`, `s1`/`s2`, `c1`/`c2` |
| Spin | `text` (displayed value), `b1`/`b2` (arrow buttons), `layout` (0 = both arrows on the left, otherwise on the outside), `btnSize`, `color` |
| Slider | `value`, `count` (steps; value 0..count), `min`/`max`, `readonly`, `inactive`, `vertical`, `arrows`, `knob` (knob size), `pos` (knob position), `s1` (knob), `s2` (track), `track` (track rectangle), `b1`/`b2` |
| Checkbox | `checked`, `text`, `s1`/`s2`, `spx`/`spy`/`ssx`/`ssy` (checkbox box position/size), `color` |
| Radio | like Checkbox + `group` |
| Editbox | `text`, `password`, `focused`, `readonly`, `multiline`, `maxlen`, `c1`/`c2`/`back`; multi-line additionally `lineText: [[color, text], ...]` and `firstLine` (e.g. chat history) |
| List | `selectable`, `count`, `scroll`, `visRows`, `rowH`, `sortbar`, `sortbarH`, `sortCol`, `sortDesc`, `sel` (selected row), `cols: [{w, type, head}]`, `rows: [{i, d, c: [{k: color, v, t: text}]}]` (in display order, `i` = row index for actions), colors `c1`..`c3`, `back`, header row `hs` (text style), `hc1`..`hc3`, `hback`, `sortFlag`, `fit`, `fitRows`, scrollbar width `sbw` and scrollbar `sb` |
| Pull | `entries: ["...", ...]`, `sel` (-1 = none), `text` (display), `open`, `noSel`, `search` (searchable; then also `ec1`/`ec2`/`eback` = colors of the search field), `visRows`, `color`, `back`, `pullBack`, `pullC1`, `pullC2`, `box`, `arrowRect`, with paging arrows `b1`/`b2`/`layout` |
| Text | `text`, `textid`, `color`, `back` |
| Bitmap | `sprite` |
| Darkbox | `color` |

Sub-button (`b1`/`b2`): `{rect, hover, down, s1, s2, s3}`. Scrollbar `sb`: `{rect, inactive, knob, pos, s1, s2, b1, b2}`
(`b1`/`b2` only with arrows). Lists are limited to 3000 rows, as are pull entries.

### 4.2 `strings` – the game's language table

```json
{ "type": "strings", "lang": "english", "langs": ["english", "deutsch", ...], "map": { "settings": "Settings", ... } }
```
Arrives at startup and whenever the game switches language. Key = text ID in lowercase. In `web\i18n.js`:
`MXB.t("textid")` returns the game's text. Multi-line game texts separate lines with `/r`. Since 1.0.47 the message also has
`"sys": "de-DE"` (the Windows display language).

MXB-UI's own texts: `MXB.tr("English text")` gives them in the interface language (`MXB.uiLang()`: the player's choice, else
the game's language file by name or content - English when the game is in English; Windows only for a file that cannot be
recognised; else English); own dialogs (`own: true`, or items with `own`)
are translated when drawn (`MXB.localizeDialog`, widgets.js), the own views that build HTML (TAB view, quick chat, keyboard,
hints, badges, voice list) by a MutationObserver. Packs: `web/lang/<code>.json` (`{ "English": "translation" }`, keys with
`{0}` are templates), `web/lang/index.json` = the packs offered. Texts without a translation are logged once each
(`i18n: missing (<code>) "..."`). Tools: `node tools/i18n.js scan | check | prune | todo <code> | merge <code> <file>`;
`node test/i18n_test.js`.

### 4.3 `inputs` – input values (only while the input display is visible)

`{"type":"inputs","v":[steer, throttle, brake, rearBrake, clutch, riderX, riderY]}`, about 30 times per second.
**Currently disabled:** since 03.12. the HTML draws the input display from `draw` (exactly like the original), and
`inputs` is tied to the old re-implementation. To re-enable: `kHtmlMonitor = true` in `src\items.h` (the display then arrives
as `monitor:"input"` instead of `draw`). For a custom interface, `PushInputs` could also be enabled independently of that.

### 4.4 `key`

`{"type":"key","vk":27}` – Esc (27), Enter (13), Space (32), arrows (37–40), Tab (9), Backspace (8), PageUp/PageDown (33/34).
`{"type":"pad","b":4096}` – gamepad buttons as a bit mask (see "Gamepad" above), sent on every change; while a button
is held also `{"type":"pad","b":<bits>,"h":1}` about every 80 ms. `nav.js` repeats a held direction only while these
heartbeats arrive: when the game stalls (e.g. loading another bike model after a step) they stop, so the stall is not
taken for a long press (before: one press = a burst of steps that still ran after A). Left/right on a value control
show its arrow button pressed for a moment (`.sub-btn.pressed`, themes style it like `:active`).
`{"type":"themes","list":["mxbui-dark","original",...],"current":"mxbui-dark"}` – installed themes (folders with a theme.css), sent after "ready".

### 4.5 Further messages

| Message | When / meaning | Handled in |
|---|---|---|
| `{"type":"idle"}` | right before the WebView is frozen (section 14): empty the stage until the next `state` | `app.js` |
| `{"type":"plugins","list":[{h,id,name,version,author}]}` | registered plugins with settings (after "ready" and on every change) | `plugins.js` |
| `{"type":"plugin","h":<handle>,"json":"<description>"}` | a plugin's settings description (as text), when it changes or its page opens | `plugins.js` |
| `{"type":"float","open":true\|false}` | floating plugin window opened/closed (key, pause menu, page, `float.req`) | `plugins.js` |
| `{"type":"update",...}` | self-update state / question (section 15) | `menus.js` |
| `{"type":"badge","on":0\|1,"text":"..."}` | version badge, Ctrl+V (section 2.3) | `badge.js` |

HTML -> plugin for the "Interface" page: `theme\t<name>` (writes `theme=` to the player's `mxb-ui\settings.ini` and
reloads the page with the new theme; unknown names are ignored), `reload` (reloads the page).

### 4.6 Own dialogs (extensions of the game's menus)

The plugin can add its own dialogs that behave like game dialogs: `web/menus-dialog.js` describes `idd_mxbui_options`, `web/plugins-dialog.js` describes `idd_mxbui_plugins` (section 13)
(the "Menus" settings page) with the same item data the game sends (type, rect, colors, sprites, list rows ...);
`web/menus.js` adds the tab and the behaviour and hands the dialog to the generic renderer (`app.js`: own dialogs are
rendered together with the game's, `dlg.onAct` handles their actions). Because it is a normal dialog it has a template
(`themes/original/dialogs/idd_mxbui_options.html`, generated by `tools/own_dialogs.js` from the same data) that every
theme can override, and the UI editor shows it as the page "Settings - idd_mxbui_options". Since 0.10.16 the Interface page is generated:
its template has only the panel (`ID_BITMAP`) and the area `mx_menus_area`; `menus-dialog.js` lays the page out inside that
rectangle in two columns (left: Theme, Interface; right: Updates, Controller, Credits - the credits box takes the rest of
the column and scrolls). Item names stay the same, so theme CSS can still style single elements. In the editor its actions are
never applied (only reported in the test mode).
Own dialogs and their handles (far away from the game's handles): `idd_mxbui_options` 0x7F00A001, `idd_mxbui_plugins`
0x7F00A002, `idd_mxbui_window` 0x7F00A004 (the plugin window, `plugins-dialog.js`; the update question uses the popup module) (update
question, `menus-dialog.js`).

**Popups: one look for all (`widgets.js` renderPopup, `web/popup.js`).** Every small dialog is laid out by the
theme's one popup look instead of the game positions, like a SweetAlert call: `popupParts()` turns a dialog into a
configuration `{ title, rows: [{ texts } | { label, fields }], buttons, bar, extra, outside, opts }` - exactly one
dialog box (400..640 x 140..320) with a button and a text/field inside, inside only texts / buttons / edits / pulls /
darkboxes / bitmaps (25 game dialogs: `exit_confirm`, `idd_error`, `idd_switch`, `idd_wait_control`, `idd_login`,
`idd_password`, `idd_profilemodify`, `connection_dialog`, the delete/overwrite/save questions ...). Items on the same
height form a row: one text = message line (the top one = title), text + field(s) = form row. Items outside the box
stay at game positions (`.pop-outside`). `renderPopup()` fills the areas of `themes/<theme>/popup.html` (theme chain,
built-in default; `mx-slot="box|title|text|buttons"`); width from the widest line / form row / button row between
the minimum and `--modal-max-w`, longer text word-wrapped with the game font (`.pop-line`), height grows. Sizes: theme
standard `--modal-min-w/-min-h/-max-w`; the game box is passed relative to 600 x 200 (`opts.minWidthF/minHeightF`);
own calls pass `width/minWidth/maxWidth/minHeight` (`dlg.popOpts`). Elements are only moved when their place changes
(an input field keeps its focus). Look only through CSS (`--modal-*`, themes/README.md
"Popups"); clicks, keys and gamepad still go to the game's elements (same widgets). A theme's own
`dialogs/<dialog>.html` for a popup wins (not the generated ones of `original`). Own popups: `MXBPopup.build({ name,
handle, title, text: "..." | [...], inputs: [{ name, label, value, password, maxlen }], buttons: [{ name, text }],
width, minWidth, maxWidth, minHeight })` only delivers content as game-like items (dim, box, title, up to 8 lines,
up to 4 input rows, buttons) - the renderer does the rest. The root gets `.mx-popup` (modal for the navigation).
New popups use this module - never hand-placed items. Not covered: the "MXB-UI Loading" line (drawn by the plugin
before the page exists).

**Optional modules (`src/modules/`, from the old UI).** The old UI's scene code (handoff 0.6.294) is taken over as it was, only adapted where the new plugin differs:
* `scene_old.inc` = the old `plugin.cpp` scene part (scene groups, sun, rider walk, camera model, part shots, swing,
  part orbit, focus queue, idle showcase, start intro, rider back cam) - unchanged logic; `scenecore.cpp` wraps it and
  offers what the old Startup / HTTP routes did (`scenecore::start`, `setModule`, `onScreen`, `focusField`, ...).
* Library files as in the old UI: `glcap` (OpenGL capture: camera measurement, objects, sun, backdrop), `skeleton`
  (rider bones / bike nodes), `native_rig` (rider walk via the game's rig; MXB-UI adds the chest protector `armour` /
  `neckbrace` to the parts that follow `riderRIG_Spine4`), `dimouse` (DirectInput mouse), `graphics`
  (the menu animation length fix moved to MXB Runtime Fixes 1.0.5),
  `camhack` (the 5 orbit floats per camera set + the sun - MXB-UI gives it the addresses from the signature scan,
  no value search / address cache). MSVC-only bits replaced: `__try` -> `safemem.h` (Read/WriteProcessMemory),
  `_ReturnAddress` -> `__builtin_return_address`.
* `modglue.h` / `modhost.cpp`: what the old core got from its HTTP server and overlay - `server::broadcast` -> page
  messages (`modules.js`: curtain, vignette, showcase fades the menu out), `overlay::lastUserInput/lastGameDrag/
  setCurtain/setVignette`, hooks (MinHook 1.3.3, `third_party/minhook`, BSD-2: SwapBuffers -> `graphics::endFrame`,
  `glcap::onSwap`, `camhack::tick` like the old overlay; OpenGL capture, DirectInput mouse, rider rig) - installed only
  once a module is switched on, removed on stop / hot reload (all threads ended first).
* Core wiring (`htmlui.cpp` ModStart/ModFrame/ModStop): the top visible dialog is the old "screen" (`main_menu`,
  `idd_bikechoose2`, `idd_viewer` ...), ride pages = a track (sceneEvent), clicks on `ID_BIKE` / `ID_HOME` / `id_back` /
  `id_done` and Esc hand the camera set over before the game switches (old `scene/prepare`), a bike selection field
  opened or changed (`field\t<item>`, pick / step) focuses its part (old `bikes.js` field -> part table), profile
  editing open = rider back cam, any real key / click / move / pad press ends the showcase (swallowed), the old
  Ctrl+Shift / Ctrl+Alt hotkeys. The start curtain is also drawn into the game picture (engine fill) so the menu
  cannot flash in the frame before the HTML layer is uncovered.
* Settings: MXB-UI registers itself as plugin "MXB-UI" (pages Modules / Camera / Sun and background / Rider, the old
  scene panel's controls and step sizes); F8 opens it over the 3D menus. Saved where the old UI did, now in
  `<save path>\mxb-ui\modules\` (`config.ini` [modules] (all on until switched off, see "Keys of the module settings" in section 10), [scene], [smartcam], [graphics];
  `ui\scene.json` own views + sun).
* Camera model: learnt from still views (now also saved from the third one on); without a stored model the measured
  rig of the game is used (ANALYSIS section 24).
* Profile safety (MXB-UI): the game writes the current menu camera into profile.ini when it exits, so before that
  (Exit "Yes", WM_CLOSE / Alt+F4, module off, core stop) the profile's own values are written back
  (`scenecore::restoreGame`). A menu without an own view glides to the game's view of its set (after the handoff from
  the other set the camera stayed far away). Standard views = a fresh profile (main menu 2.75 m / -30 / 10 / -0.2,
  bike selection 3.3 m / -40 / 5): button "Standard views (all menus)" and once automatically after the update
  (`config.ini [smartcam] standard_v1`), because 0.9.32 could leave far views in the profile.
* Hot loading: modules are switched on / off in the running game (hooks installed on demand), the core (with the
  modules) is replaced by updates without a restart, themes copied into `web\themes` while the game runs are listed
  as soon as the Interface page is opened (message `themes`).
* Test hook: `%LOCALAPPDATA%\MXBikesHtmlUI\modules.req` (test mode) = one settings event, Live-Explore step `mod:<json>`.

**Menu sounds (`web/sound.js`).** Like the game: button over / click (`ui_button_over` / `ui_button_click`), tab,
checkbox, radio, dropdown (open, pick, arrow step: `ui_pullswitch`), slider (`ui_slider`). `app.js` plays the sound of
every action on an element (mouse, keyboard and gamepad alike), buttons also on mouse over and when the gamepad focus
moves onto them. The page sends `sound	<name>`; the plugin lets the game play its own sample with its UI volume
(ANALYSIS section 22) - nothing is extracted. Theme switch `--ui-sounds: off` mutes the menus; `--ui-sounds: modern`
(mxbui-original, mxbui-dark) plays MXB-UI's own sounds instead (hover, click, tab, open, a tick for sliders - after the old UI):
WAV files `web/sounds/mxbui_<kind>.wav` (`tools/make_sounds.js`, run by `build.ps1`). **Every sound comes from mxbikes.exe**
(players route apps to audio channels, e.g. SteelSeries Sonar "Game") and **nothing is written into the game's folder**:
`OwnUiSample` (htmlui.cpp) builds a sample entry like `ui_snd_load` does, through the game's own sound system - the helpers
(malloc, new sample, sample data (sample, channels, bits, data, size, rate, 3), new voice, voice uses sample) are found by
byte patterns in `ui_snd_load` / its file loader - and puts it into a free slot of the sample table from the top; then
`ui_snd_play` plays it with the UI volume. The page never plays audio itself in the game (only the UI editor plays the
files). The music module (Edge / WebView / Spotify) is separate and may run on another channel.

**Mouse pointer.** The game's pointer from `ui.ui` is the default (`--pointer` / `--pointer-shadow`, set by `uiglobal.js`). A
theme draws its own with `--pointer-image`, `--pointer-image-shadow` (picture or `none`) and `--pointer-image-w` / `-h`; the
tip is the top left corner. `var(--mx-pointer-modern)` (web/base.css) is MXB-UI's arrow. In the game the picture becomes the
real Windows pointer (hardware pointer: `app.js` draws #cursor's look into BGRA pixels -> `hwcur img`, `HwCursorFromPage`
-> CreateIconIndirect, WM_SETCURSOR) - moved by Windows at the display's rate. In a borderless / fullscreen
window, where the hardware pointer stayed invisible on some PCs, `inframe::DrawPointer` draws the same pixels over the layer at the end of every game frame
(position read there, so it does not wait for the page or the capture). `#cursor` is only the fallback (`hw_pointer=0`, `in_frame=0`). The UI
editor's test mode sets the same picture as a CSS cursor. Note: on a PC without a mouse (headless) Windows draws no pointer
at all (CURSOR_SUPPRESSED).

**Tables: one standard (`web/table.js`).** Own tables take their colours from `MXBTable.style(own)` - the standard of
the game's tables (c1 0xFF505050 text, c2 0xFF283CF0 selected = red, c3 black under the mouse, back 0xFFDCDCDC,
header 0xFFB4B4B4 / black) plus this table's own values. The theme then decides for all tables (`--list-*` on
`.w-list`) or for single ones (`.w-list[data-item=...]`, `.g-dlg[data-name=...] .w-list`); `--list-sel-bold: 1`
draws the selected row bold (off by default); `--list-font-scale` and `--list-row-scale` (factors, 0.5 to 3, e.g. `1.3`, on `:root` or `body`)
scale the text and the row height (header bar included) of the game's lists, without them lists look as before. The MXB-Mods widget of the
main menu takes its number of cards from `--mods-cards` (1 to 8; without it the width of the page area decides) and draws no empty cards. `tools/own_dialogs.js` loads `table.js` / `popup.js` first.

**Rows that cannot be chosen.** A list row with `skip: true` (group headings on the Plugins page) is stepped over by
the keyboard/gamepad (`nav.js` listStep); at the list's end the focus leaves the list as usual.

---

## 5. HTML -> game: commands

Sending: `window.chrome.webview.postMessage("<command>\t<arg>\t...")` – plain text, fields separated by **tab**.
Only messages from the own origin `https://mxbui.example/` are accepted (section 11). Game commands (`click`, `act`,
`esc`, `enter`, `native`) are queued (at most 32) and processed on the next frame during UI input; all other messages
are handled immediately when they arrive. Unknown commands are ignored.

| Command | Effect | |
|---|---|---|
| `ready` | page loaded (after that the plugin sends state, texts, themes, plugins, update state) | immediate |
| `click\t<h>\t<item>` | click a button (same as `act ... click`) | queued |
| `act\t<h>\t<item>\t<action>\t<value>` | action on an item (table below) | queued |
| `esc` / `enter` | Esc or Enter to the topmost dialog that accepts it (like the original, from top to bottom) | queued |
| `native` | switch to the classic UI | queued |
| `hover\t1` / `hover\t0` | mouse over an HTML element yes/no (mouse forwarding to the game) - sent only when it changes | immediate |
| `painted\t<seq>` | the state with number `seq` is completely on the screen (section 2.3, seamless switch) | immediate |
| `kbd\t1` / `kbd\t0` | keyboard to the HTML input field / back to the game | immediate |
| `log\t<text>` | line into the log (`js: ...`) | immediate |
| `theme\t<name>` / `reload` | switch theme (saved in the player's settings.ini) / reload the page (section 4.4) | immediate |
| `plugin\t<h>\t<event json>` | event for another plugin (section 13); JSON must start with `{`, max. 64 KB, at most 256 queued per plugin | immediate |
| `float\t1` / `float\t0` | open / close the floating plugin window (section 13) | immediate |
| `frect\t<x>\t<y>\t<w>\t<h>` | rectangle of the floating window in client pixels: while it is an overlay, only there the mouse goes to the HTML | immediate |
| `update\t<check\|install\|later\|skip\|state\|mode>\t[start\|off]` | self-update (section 15) | immediate |

**Before every action the plugin checks, like the original:** dialog visible and not blocked, item present, visible and
not disabled, type structure verified. Otherwise nothing happens (reason in the log: `... rejected: ...`).

### 5.1 Actions per type

| Type | Action | Value | What happens in the game | |
|---|---|---|---|---|
| Button | `click` | – | event 9 (like releasing the mouse on the button) | [live] |
| Tab | `select` | – | API 0x10D -> event 10 to the old (1) and new (0) tab | [live] |
| Spin | `dec` / `inc` | – | event 0xB with 0 / 1 (left / right arrow); the game changes the value | [live] |
| Slider | `set` | step 0..count | API 0x12D (sets and sends 0xC/0); not when readonly | [live] |
| Checkbox | `set` | 0 / 1 | API 0x10D + event 0xD with the new state | [live] |
| Radio | `select` | – | API 0x10D (group) + event 0xE/0 | [live] |
| Editbox | `input` | text | set text (API 0x110) + 0x11/3 – while typing | [live] |
| | `commit` | text | the same + 0x11/1 – Enter (also for multi-line fields, e.g. sending chat) | [live] |
| | `cancel` | text | 0x11/2 – Esc | implemented, not verified live |
| | `blur` | text | 0x11/4 – focus lost, text stays, **is not submitted** | [live] |
| List | `select` | row index `i` | API 0x122 + event 0xF/0 | [live] |
| | `dbl` | row index `i` | like select + 0xF/1 (double-click, e.g. join server) | implemented, not verified live (test joining only on LAN) |
| | `sort` | column | event 0x10 – the game sorts by itself | [live] |
| | `scroll` | first visible row | set the scroll position directly (no event) | |
| Pull | `pick` | entry index (in `entries`) | set selection (API 0x129) + event 0x12 | [live] |
| | `step` | -1 / 1 | paging arrows: next entry in display order | [live] |

Texts are sent to the plugin as UTF-8 and converted to the game's Windows-1252 (cut to `maxlen` - 2 characters); field
contents are **never** logged (only the length).

### 5.2 Recipes (JavaScript)

```js
const send = (...f) => window.chrome.webview.postMessage(f.join("\t"));
let state = null;
window.chrome.webview.addEventListener("message", e => {
  const m = e.data;
  if (m.type === "state") { state = m; render(m); }
  if (m.type === "strings") MXB.setGameStrings(m);
});
send("ready");

// Find an item (topmost visible dialog first)
function find(name) {
  for (const d of [...state.dialogs].reverse()) {
    if (!d.visible) continue;
    const it = d.items.find(i => i.name.toLowerCase() === name.toLowerCase());
    if (it) return { d, it };
  }
}

// Read a dropdown and choose (the game does the "filling" – the HTML displays entries and reports the choice)
const { d, it } = find("ID_SCREENRATIO");
console.log(it.entries, it.entries[it.sel]);          // ["Resolution", "4:3", "16:9", ...], current entry
send("act", d.h, it.name, "pick", it.entries.indexOf("16:9"));

// More interactions
send("act", d.h, "id_gfx_tab", "select");             // tab
send("act", d.h, "id_bikesshadow", "set", 0);         // checkbox off
send("act", d.h, "ID_ANTIALIAS", "set", 2);           // slider to step 2
send("act", d.h, "id_resolution", "inc");             // spin forward
send("act", d.h, "id_sessionlist", "select", row.i);  // list row (row from it.rows)
send("act", d.h, "ID_CHATTEXT", "commit", "hello");   // send chat
send("click", d.h, "ID_DONE");                       // button
send("esc");                                          // back
```

Important when building your own:
* After an action, do **not** change the state yourself – wait for the next `state` (arrives on the next frame).
* Lists: actions take the row index `i`, not the position in `rows` (which is already sorted).
* Dropdown entries, list rows, texts, disabled states and visibility are **always determined by the game**. Inserting your own entries into a
  game dropdown is not possible via the protocol (see 8.2).

---

## 6. The default interface (web\)

| File | Purpose |
|---|---|
| `index.html` | skeleton: stage `#stage` (16:9) with `#main-menu` (custom main menu of the `modern` theme, button `#btn-native` sends `native`) and `#generic` (dialogs), `#cursor`, `#devbar` (preview info); loads the theme CSS and the scripts |
| `app.js` | connection to the plugin (messages, commands, keys, mouse hover), preview mode without the game |
| `nav.js` | keyboard/gamepad focus navigation, edit modes of sliders and tables (section 2.4) |
| `osk.js` | on-screen keyboard for the gamepad |
| `badge.js` | version badge (Ctrl+V), closed shadow DOM |
| `menus.js`, `menus-dialog.js` | own tabs "Menus"/"Plugins" in the game's Settings (added before rendering as items `mx_menus_tab` / `mx_plugins_tab` of the game's dialog `idd_options` - drawn, dimmed and focused exactly like the game's tabs; templates place them after the last game tab, `tools\own_dialogs.js`), update question, "Plugin settings" button under the pause menu; dialog data `idd_mxbui_options`, `idd_mxbui_update` |
| `plugins.js`, `plugins-dialog.js` | page "Plugins" and the plugin window (section 13); dialog data `idd_mxbui_plugins`, `idd_mxbui_window` |
| `sliders.js` | slider value texts (generated by `tools\slider_map.py`) |
| `editor-bridge.js` | hooks for the browser UI editor, active only with `?editor` |
| `widgets.js` | builds each dialog from the theme template, one widget per type (create/update), actions -> `ctx.act` |
| `uiglobal.js` | mouse cursor, tooltip, guide box (from `ui.html`, position/timing as in the game code) |
| `fonts.js` | game fonts (`main`, `chat`, `data`): vector font `img\fonts\<name>.otf` (traced from the atlas by `tools\fnt2otf.py`, same advance widths, line box = the game's cell), until it has loaded or without it the bitmap atlas `<name>.png/.json` |
| `i18n.js` | language texts (`MXB.t`) |
| `base.css` | mechanics (position, mouse behavior) – no colors |
| `themes\<name>\` | look and structure (see section 9) |
| `img\ui\`, `img\fonts\` | game graphics/fonts, converted from `ui.pkz` (property of PiBoSo); not in the repository, the build or the download: the plugin makes them at its first start from the player's `ui.pkz` (`src\gameassets.h`: PNGs, font atlases + metrics, traced vector fonts, `strings-<language>.json`; made again when `ui.pkz` or a loose `ui\*.str` changes - `img\source.txt`). `tools\Convert-MxbUiAssets.ps1` / `tools\fnt2otf.py` are the older offline tools (same output) |

Sequence in `widgets.js` (`renderDialog`): load template `themes/<theme>/dialogs/<dialog>.html` (if missing: `original`) ->
for each item look for the placeholder `<mx-TYPE item="NAME">` -> insert the widget -> `applyTemplate()` lays the
template attributes over the game values (the template wins, unless the game changes the value at runtime) -> `update()`.
Items without a placeholder appear at the game position (`rect`), so nothing gets lost.

Scale: `--u` = 1 pixel of the 1600 x 900 template. All edges are rounded to whole pixels, as in the engine.

---

## 7. What the game draws itself

Some items are drawn by the game itself via callback event 0x13 (item `+0x90` set, API 0x106) – e.g.
key displays, input display, gearbox diagram, tire display, replay telemetry, 3D bike, track map.

The plugin lets them draw the first time and **captures along the way** (the game's API pointer points to a pass-through
function only for this one call, `ApiSpy`):
* only 2D commands (fill, frame, quad, text) or reading input -> **2D**: the HTML redraws it, field `draw`;
* other commands (3D) -> stays **native**: field `native`, the HTML leaves the area empty.

`draw` format (coordinates relative to the item rectangle, 0..1, may extend far beyond it):
`["f", x1, y1, x2, y2, color]` fill, `["r", x1, y1, x2, y2, color]` 1 px frame (inclusive of x2/y2),
`["p", x0, y0, x1, y1, x2, y2, x3, y3, color]` quad/line, `["t", x, y, size, color, align, text]` text

The HTML converts them into stage coordinates (otherwise the item's pixel rounding would be multiplied).

---

## 8. Engine API (reference)

The game calls its engine through a dispatcher `api(command, ...)` (variadic). UI commands are at 0x100–0x150.
**The numbers shift per build** (Steam = Standalone **+2**). The plugin determines the shift at startup from
the code (two anchors) and computes with `items::C(standaloneNumber)`. Numbers below = Standalone beta21g.

| Command | Meaning | |
|---|---|---|
| 0x102 / 0x103 | create dialog (name -> handle) / destroy | [analysis] |
| 0x104 / 0x105 | show dialog (flags 1 exclusive, 2 covering) / hide | [analysis] |
| 0x106 | mark item as self-drawn (`+0x90`) | [analysis] |
| 0x107 | query item rectangle (window scale) | [analysis] |
| 0x108 | find item by name -> item handle | [live] (self-test at startup) |
| 0x109 / 0x10A | show / hide item | [analysis] |
| 0x10B | enable / disable item | [analysis] |
| 0x10D | set state (tab active, checkbox, radio) | [live] |
| 0x110 / 0x112 | set text (Button, Spin, Editbox, Text) | 0x110 [live] for Editbox |
| 0x116 | append colored line to multi-line field (chat history) | [analysis] |
| 0x122 | select list row | [live] |
| 0x129 | set dropdown selection by text | [live] |
| 0x12D | set slider value | [live] |
| 0x131 / 0x132 | set / remove guide box (guide) on item | [analysis] |
| 0xEF / 0xF0 / 0xED / 0xB9 | draw fill / frame / quad / text (2D) | [live] captured |
| 0x2E5 | read key/input state | [live] |

Outside the UI: 0x25/0x28 read/write INI, 0x3AD load plugins **[analysis]**.

### 8.1 Fixed structure offsets

The only fixed values in the plugin are the fields in the item structures (`src\items.h`, type data from item `+0x88`).
Each type is verified against real data the first time it appears (`CheckType`: rectangle within 0..1, counters plausible,
pointers readable). If a type does not fit, dialogs containing that type stay in the original UI. Every pointer is checked via
`VirtualQuery` before reading. The complete field list is in `src\items.h` (functions `Json`, `ListJson`, `PullJson`, `Act`)
and in the analysis, section 9.

### 8.2 Limits of the current protocol (and how to extend it)

Currently **not** possible via the protocol: creating your own dialogs/items in the game, inserting entries into game dropdowns or
lists, setting texts of game items (except input fields), reading telemetry/riding data.

Extending always works the same way:
1. In `RunCommands` (`src\htmlui.cpp`) accept a new command, or in `items::Act` a new action.
2. Work only through the engine API (`Api()(C(0x1xx), handle, ...)`) and post the same event that the native interaction
   produces (`Post(item, msg, value)`) – then the game logic reacts as usual.
3. Check beforehand like `FindActiveItem` does (dialog active, item enabled), clamp values, log nothing secret.
4. Always use numbers via `C()`, never hard-coded; new engine locations via signature in `sigs.h`, never as an address.
5. Verify against both versions with `test\offline_check.exe` (standalone file) and `test\memscan.exe` (Steam memory dump).

---

## 9. Themes and the mnu2html converter

Two separate building blocks:

1. **`tools\mnu2html.py`** converts the menu files 1:1 into HTML templates: every .mnu setting (rect, colors, font,
   sprites, sizes, arrangement, tooltip/guide text ID) becomes an attribute. Also `ui.ui` -> `ui.html`.
   Values that differ between Standalone and Steam are omitted (the runtime value then applies).
2. **Theme `original`** = 132 dialogs + `theme.css` + `ui.html`, verified pixel-exact against the original. The basis for everything.

**Own elements without code:** a theme can put its own content into a game element (icon instead of text), add
elements that trigger any game action (`mx-item` + `mx-act` + optional `mx-value`, same actions as section 5.1) and
show live values (`mx-text`). The script resolves the target item in the topmost visible dialog, applies the same
checks as the plugin (hidden/disabled/blocked = nothing happens) and exposes `data-mx-state` for styling. Details and
examples: Themes guide, "Custom elements and actions".
Custom themes contain only what they change. Missing files (dialogs, `ui.html`) are looked up along the **theme chain**:
`themes\<name>\theme.json` with `{"extends": "<basis>"}` (without the file: directly `original`). CSS inherits via `@import`.
Behavior switches for themes: `--slider-steps: fields`, `--scroll-knob: proportional` (see the theme README).

| Theme | Content | generated from |
|---|---|---|
| `original-html` | the original 1:1 without state textures: arrows, boxes, icons, replay buttons as CSS masks + `--state-*` colors, states via `:hover`/`:active`/`.checked`; base `original` | `tools\make_original_html.py` |
| `mxbui-original` | MXB-UI's theme: every page rebuilt with Flexbox / Grid (16:9 like the game, adaptive to other window shapes, texts that fit their fields, the real typeface) + all improvements and widgets (`improvements.css`: step sliders with fields, typeable values, proportional scrollbars; vertical settings tabs); base `original-html`. Replaces `original-mxbui` (until 1.0.88; that name is an ALIAS folder now) | by hand: `dialogs\`, `fam\*.css`, `LAYOUT.md` |
| `mxbui-dark` | `mxbui-original` with a dark palette (`palette.css`). Replaces `dark-mxbui` (ALIAS folder now) | by hand |

Regenerate: `tools\Build-Themes.ps1` (`original` + every `fixes-<theme>.json`, there are none at the moment); `original-html\theme.css` separately
with `python tools\make_original_html.py`; then `build.ps1` and `Deploy.ps1`.

Format of a change list (`tools\fixes-<theme>.json`):
```json
{ "_theme": "Header comment for the generated files",
  "idd_multi_world": {
    "id_sessionlist": { "attrs": "scrollbar=\"left\" grow=\"1\"", "why": "reason" },
    "id_refreshlist": { "rect": [240, 130, 200, 30], "why": "moved next to Host" } } }
```
`attrs` replaces attributes of the same name, `rect` sets position/size (template pixels) and marks the item as `moved`.

Attribute reference and all CSS hooks: `web\themes\README.md`.

---

## 10. Tools for development and testing

| Tool | Purpose |
|---|---|
| `build.ps1` | build loader + core (MinGW-w64 g++ from `MXBUI_GXX`, `..\mingw-winlibs`, or PATH; node from PATH; static) -> `dist\plugins\mxb_htmlui.dlo` + `dist\plugins\mxb_htmlui_data\` (`mxbui_core.dll`, `version.txt` from `src\version.h`, `WebView2Loader.dll`, `web\` without `img\`, no `htmlui.ini`: the core writes it - the repository's `htmlui.ini` is built in as `dist\obj\htmlui_ini.h`, `EnsureIni` in `src\htmlui.cpp`); runs `tools\theme_index.py` (`themes\index.json`) and `tools\own_dialogs.js` (own dialog templates) first |
| `Deploy.ps1` | install the build into the local game folders (an existing `htmlui.ini` is kept) and convert the game graphics/fonts there; `-Check` compares loader and core with the build, `-Uninstall` (changed files backed up first); `deploy.json` `{"gameDirs":[...]}` for other game folders; the game must be closed |
| `package\Build-Package.ps1` | download package (only the `plugins` folder, with the game graphics) + SDK ZIP (`mxb-ui-sdk.zip`) + signed update (section 15); `-Notes`, `-Out`, `-Assets`, `-NoUpdate`, `-Channel preview` (default) / `stable` |
| `package\Build-Installer.ps1`, `package\MXB-UI.nsi` | the wizard installer `MXB-UI-Setup.exe` (NSIS 3.x via `winget install NSIS.NSIS`): game folder detection (Steam / standalone), parts MXB-UI / TrackTalk / Runtime Fixes, `Uninstall MXB-UI.exe` in `plugins\`, one Installed-apps entry; silent `/S /NOTRACKTALK /NOFIXES /D=<folder>`. Built for Stable releases; `tools\Publish-Site.ps1` uploads it next to the ZIP |
| `tools\Sign-Update.ps1` | signs `update.json` / `update-preview.json` (`-Name`) (section 15) |
| `tools\Make-ThemePreviews.ps1` | theme previews: main menu, settings, bike selection of every theme rendered by the real runtime at 1600 x 900 (published editor runtime + headless Edge, `tools\make_previews.js`) -> `web\themes\<theme>\preview-1..3.jpg` + `preview.png`; run after `Build-Editor.ps1`, before a release |
| `tools\Promote-Stable.ps1` | moves the current Preview release to Stable (section 15) |
| `tools\Convert-MxbUiAssets.ps1`, `tga2png.exe`, `fnt2otf.py` | convert `ui.pkz` graphics/fonts into `web\img\` (used by Deploy and the installer) |
| `web\index.html` in the browser | preview without the game using sample data (parameters below) |
| `test\Render-Preview.ps1` | render a recorded state as PNG (Edge headless), e.g. for theme images |
| `test\Live-Test.ps1` | main menu test in the real game (9 checks) |
| `test\Live-Explore.ps1` | start the game, open pages, click through steps, record images + state (`live\*-state.json`); parameters and steps below |
| `test\Run-InSession.ps1`, `Console-Session.ps1`, `wintool.exe`, `padtool.exe`, `memfind.exe`, `vdd.exe` | helpers for the live tests (section 15, "Test tools") |
| `test\Compare-Shots.ps1`, `Zoom-Compare.ps1` | comparison images with 1 px tolerance, magnified crops |
| `test\dupcap.exe` (`dupcap.cpp`) | records what the screen really shows (DXGI Desktop Duplication: the composed picture incl. the HTML layer), every changed frame as a 1/4 BMP + `frames.csv` (time of every presented frame); starts commands at given delays; reconnects after mode changes |
| `test\Rec-Sheet.ps1` | contact sheet of a recording with times, and gaps between presented frames (stutter) |
| `test\frame-check.py` | flags frames of a recording without the game picture (`BLACK scene`) or without menu (`NO MENU`, calibrated on the main menu) |
| `test\Coverage.ps1` | which dialogs have already been seen live |
| `test\Run-FullPass.ps1` | complete pass through all areas (menus, settings, testing/pit box/garage/replay/riding, LAN race) per theme, with pixel comparison for `original`; result `live\pass-summary.txt` |
| `tools\docs2html.py` | builds this documentation as a website (HTML + Markdown + ZIP; sources: `documentation\` + the TrackTalk page from `voice\docs\`): `python tools\docs2html.py --out <folder> [--download-base <url>]`; `tools\Publish-Site.ps1` publishes it on GitHub Pages (https://dmkrtz.github.io/mxb-ui/) with the downloads as release assets |
| `tools\Build-Editor.ps1` | publishes the browser UI editor (`editor\` + the runtime `web\` without game assets + scrubbed recorded states from `tools\editor_states.py`) (published with the website: https://dmkrtz.github.io/mxb-ui/editor/) and adds `?v=` cache-busting stamps. Runtime side: `web\editor-bridge.js` (active only with `?editor`) plus the hooks `MXB_TEMPLATE_OVERRIDE`, `MXB_ASSETS`, `MXBGeneric.reloadTemplates`, `MXBFont.reset`, `[mx-free]` |
| `tools\slider_map.py` | builds `web\sliders.js` (slider -> value text, observed step/number pairs) from the recorded states in `test\live` - start data for the slider value input; the runtime keeps learning in `localStorage` (`mxbui-slider-values`) |
| `tools\Build-Themes.ps1` | regenerate the bundled themes from `mnu2html` + `fixes-<theme>.json` (`original-html\theme.css`: `tools\make_original_html.py`) |
| `test\offline_check.exe`, `memscan.exe` | signature scan against the standalone file / Steam memory dump |
| `tools\mnu_keys.py` | all .mnu keys per type with example values |

**Browser preview parameters** (`web\index.html?...`):

| Parameter | Effect |
|---|---|
| `state=<file>` | replay a recorded state (e.g. from `test\live\`) |
| `theme=<name>` | theme |
| `clean` | hide the preview info bar (`#devbar`) |
| `lang=<language>` | game texts from `img\strings-<language>.json` (default `english`) |
| `bg=<image>` | game image as background (`Render-Preview.ps1 -Background`) |
| `exit` | built-in sample: main menu with the exit question |
| `plugins-demo` | demo plugin on the "Plugins" page |
| `selftest` | test mode: reports element positions (`RECT ...`) and render times to the log |
| `editor` / `noassets` | UI editor mode (`editor-bridge.js`) / without the original graphics |

**Test files** in the data folder `%LOCALAPPDATA%\MXBikesHtmlUI\` (the plugin looks every 30 frames and deletes the file):

| File (content) | Effect | Needs test mode (`?selftest` or `devtools=1`) |
|---|---|---|
| `shot.req` | game image without the HTML layer -> `gl-shot.bmp` | no |
| `html.req` | HTML layer -> `html-shot.png` | no |
| `reload.req` | load the core again (section 15) | no |
| `mode.req` (`html`/`native`) | switch modes like the toggle key | yes |
| `float.req` (`1`/`0`) | open/close the floating plugin window | yes |
| `size.req` (`1920x1080`) | resize the game window's client area, also beyond the screen | yes |
| `pad.req` (bit mask) | press gamepad buttons once (section 2.4) | yes |
| `api.req` (`cmd a b c`, standalone numbering) | call the game API once | yes, and only while the HTML layer is off |
| `spy.req` | write one complete native frame (engine commands) into the log | yes, and only while the HTML layer is off |
| `slowstart.req` | the next "ready" of the page is delivered 4 s late - a very slow PC (hold, loading line) | yes |
| `pagereload.req` | reload the page like "Reload interface" / a theme switch | yes |

**`test\Live-Explore.ps1`** - parameters: `-Edition steam|standalone` (default steam), `-Pages` (written to `pages=`,
default `home/*`), `-Open` (first click in the main menu, default `ID_SETTINGS`), `-Steps` (list below), `-Prefix`
(file name prefix), `-Theme`, `-Res <W>x<H>` (window size), `-Compare` (pixel comparison of HTML against the original
in the same state), `-KeepRunning`. It switches the INI to `?selftest` and windowed mode and restores `mxbikes.ini`,
`htmlui.ini`, the player's `mxb-ui\settings.ini` and the game settings at the end (not with `-KeepRunning`).
`-FullscreenValue 0|2|1` (windowed, borderless, fullscreen), `-RecordStart <ms>` records the screen frame by frame from
before the game starts (`dupcap.exe`, folder `live\rec-<prefix>-start`). After every step a shot (+ state) is taken
(the shot moves the mouse - that ends keyboard/gamepad navigation, so the next A press only shows the focus). Steps:

| Step | Effect |
|---|---|
| `ITEM` | click the HTML element of that game item (position from the selftest report) |
| `at:x,y` | click at a window position (e.g. in the classic UI) |
| `hover:ITEM` | move the mouse onto an item |
| `key:<key>` / `skey:<vk>[:ms]` | key via window message / real key press (SendInput) |
| `type:<text>` | type text into the focused game window (+ Enter) |
| `mode:html` / `mode:native` | switch UI (`mode.req`) |
| `float:1` / `float:0` | floating plugin window (`float.req`) |
| `sdrag:x1,y1,x2,y2` | drag with the real mouse (SendInput, `wintool sdrag`), client pixels - e.g. the replay timeline; the end point of `wintool`'s drag is not exact (steps) |
| `size:WxH` / `place:x,y` | resize the game window (`size.req`) / move it on the screen |
| `pad:<bits>` | gamepad bits through the plugin (`pad.req`) |
| `xpad:<buttons>` | real virtual Xbox 360 pad (`padtool.exe`, ViGEmBus) |
| `tipat:x,y` / `spyat:x,y` | mouse to x,y and shoot with tooltip / record one native frame (`spy.req`) |
| `screen:<name>` | real screen capture (`wintool.exe screen`) |
| `api:<cmd a b c>` | call the game API (`api.req`) |
| `reload` | reload the core (`reload.req`) |
| `away:<ms>` | another window in front for ms, then back to the game (Alt+Tab) |
| `rec:<name>:<ms>[:<delay>=<wintool args>;...]` | record the screen for ms (`dupcap.exe`, `live\rec-<prefix>-<name>`), with wintool commands (or `!<command line>`) at their delays, e.g. `rec:nav:6000:500=click mxbikes.exe 204 804;3000=sendkey mxbikes.exe 27 120` |
| `wait:<s>` | wait |

Recorded states for previews and a theme maker: `Tools\mxb-ui\test\live\*-state.json` (all pages
visited so far, test profile – no personal data except the profile name).

---

**Mouse ownership (floating plugin window, F8).** A floating plugin window has `g_active == false`, so a click on it used to be consumed as a window message while the game's DirectInput
reader could still get the same click (a slider in a plugin's window also pressed the game's replay frame buttons). Gesture ownership is now shared by the window-message path and the
DirectInput filter (`src/mouse_ownership.h`, platform independent): the filter hit-tests the floating window / HUD regions at hardware polling time, a press that began on the HTML side stays HTML across the panel edge
and across close / focus / capture changes until release, a drag that began outside stays native, buffered events consumed by the HTML side are filtered by their timestamp (the DirectInput clock = `GetTickCount`),
and PEEK reads drain discarded prefixes so old UI clicks cannot starve the next native read. Gamepad and keyboard routing are not touched. Tests: `test/mouse_ownership_test.cpp` (logic) and `test/dimouse_mouse_test.cpp`
(the real DirectInput hook against an in-memory device queue, no hook installed); `build.ps1` compiles and runs both. Since 1.2.23.
Acceptance in the game, after a change here: open F8 while spectating / riding / in a replay and change a value by arrows, slider drag and wheel - nothing native may happen; drags that cross the panel edge keep their owner;
Alt+Tab or closing with a button held leaves no delayed click.

**Keys of the module settings** (`<save path>\mxb-ui\modules\config.ini`; the settings pages write them, edit by hand only with the game closed):

| Section | Key | Default | Meaning |
|---|---|---|---|
| `[modules]` | `camera`, `scene`, `rider`, `graphics`, `music`, `spotify`, `youtube`, `chat`, `mods` | 1 | module on (1) / off (0) |
| `[scene]` | `riderwalk` | 0 | the rider walks out of / into the picture |
| `[scene]` | `hiderider` | 0 | hide the rider in the menus (not in the bike selection) |
| `[scene]` | `showcase_auto` | 15 | seconds of idle until the main menu showcase starts (0 = off) |
| `[scene]` | `background` | empty | menu background colour |
| `[smartcam]` | `autohome` | 5 | seconds of idle until the smart camera returns to the menu's own view |
| `[smartcam]` | `standard_v1` | - | set once when the standard views were written |
| `[graphics]` | `enabled` | 0 | the graphics module requested by the player |
| `[graphics]` | `ao` / `menuAO` | 1 / 0 | ambient occlusion / also in the menus |
| `[graphics]` | `strength` | 45 | AO strength 0-100 |
| `[graphics]` | `quality` | 16 | AO samples, 16 or 32 |
| `[graphics]` | `bloom` | 0 | bloom |
| `[graphics]` | `dof` / `dofStrength` | 0 / 55 | depth of field in the menus / its strength 0-100 (the plugin API 5 scene focus uses the player's strength) |
| `[mods]` | `style` | - | look of the MXB-Mods strip: attached to the main menu or a theme window |
| `[online]` | `install_id`, `lan_addr` | - | random install id for the online services; address of a server in the own network |
| `[crash]` | `reports` | 0 | crash reports: 0 ask, 1 send, 2 off |
| `[spotify]` | `client_id`, `token`, `pending` | empty | Spotify sign-in (the token is DPAPI-protected) |
| `[skeleton]` | `path` | - | rider skeleton file |

## 11. Hardening your own interface – checklist

Lessons from this plugin that apply to any MXB-UI in the game:

1. **No fixed addresses, no fixed command numbers.** Signatures + self-test; stay passive on any mismatch.
2. **Check every pointer** (`VirtualQuery`), clamp counters, sanity-check structures per type against real data.
3. **Check the original bytes and write them back**; only two small redirects, no large patches.
4. **Accept commands from the HTML only from a fixed list** and check them like the original before executing
   (dialog active, item enabled). Never execute arbitrary addresses/command numbers from the HTML.
5. **No secrets in the log** (passwords, chat): only lengths. `state.json` only in developer mode.
6. **Third-party content** (e.g. Spotify, mod previews from the web) must not be loaded into the main page, but into an
   `<iframe sandbox>` without `allow-same-origin`; only your own page may use `chrome.webview.postMessage`.
   The plugin accepts messages only from its own origin `https://mxbui.example/` (`WebMessageReceived` checks `Source`,
   since 2026-12-04); messages from other origins are dropped and logged.
7. **Better native than wrong:** every page/type that does not fit automatically falls back to the original UI.
8. **After every game update:** `offline_check`/`memscan`, `Live-Test.ps1`, a comparison run (`-Compare`).

---

## 12. For a theme maker

A theme maker (in the browser or as a plugin view) needs exactly these building blocks:

* **Data for display without the game:** `web\index.html?state=<recorded-state>&theme=<name>` renders every page
  the way it looks in the game. States are in `test\live\`.
* **What can be changed:** placeholder attributes (position `--x/--y/--w/--h`, all .mnu attributes, variants) in
  `dialogs\*.html`, the look via CSS variables in `theme.css` (sprite table `--sprite-*`, `--round-*`, colors),
  global parts in `ui.html`. Reference: `web\themes\README.md`.
* **Saving:** a theme is just a folder – changed dialog files + `theme.css` (+ optionally `ui.html`).
  Reproducible as a change list for `mnu2html --fixes` (section 9).
* **Trying it in the game:** copy the folder to `plugins\mxb_htmlui_data\web\themes\` and choose it in Settings > Interface (saved
  in the player's `mxb-ui\settings.ini`, which wins over `htmlui.ini` `theme=`); with `devtools=1` live in the game via F12.
* **Don't forget:** item names (`item="..."`) must not be changed, otherwise the game can no longer find its item
  (it then appears at the game position).

## 13. Settings of other plugins (page "Plugins")

Tutorial with examples and pictures: `MXBIKES-HTMLUI-PLUGINS.md` (For Developers: Plugin API). This section is the reference.

Other MX Bikes plugins can put their settings into the game's Settings: tab **Plugins**, a dropdown at the top chooses
the plugin, its pages are listed on the left, its settings on the right - drawn with the game's own controls in the
active theme, usable with mouse, keyboard and gamepad. Plugin authors only add a small header to their plugin; MXB-UI
never guesses another plugin's settings.

**Principle.** The plugin stays the owner of its settings: it *describes* them (JSON), MXB-UI shows them and reports
what the player did (events); the plugin applies the change, saves it where it wants and describes the new state.
Header: `src/mxbui_plugin_api.h` (plain C, header only, no link dependency - without MXB-UI `MXBUI_Load()` returns
NULL and the plugin keeps its own menu). Complete example plugin: `examples/settings-plugin/` (every item type,
two pages, profiles, footer actions, status line, own INI).

```c
static const MXBUI_Api* ui; static int h;
static void OnEvent(int handle, const char* ev, void* user) { Apply(ev); ui->Publish(handle, Describe()); }
int Startup(char* savePath) {                 // return 0 - -1 makes the game unload the plugin
    if ((ui = MXBUI_Load()) && (h = ui->Register("myplugin", "My Plugin", "1.0", "Me")) > 0) {
        ui->SetCallback(h, OnEvent, NULL);    // events arrive on the game thread, also in the menus
        ui->Publish(h, Describe());
    }
    return 0;
}
void Shutdown(void) { if (ui) ui->Unregister(h); }
```

| Function | Purpose |
|---|---|
| `MXBUI_Load()` | finds MXB-UI in the game process (loads it from `plugins\` if the game has not yet - plugins load in any order) and calls the loader export `MXBUI_GetApi(MXBUI_API_VERSION)` (the version of your header); it returns the table only if `api->version >= MXBUI_API_MIN_VERSION` (2), else NULL. Check `api->version >= 3 / 4 / 5` before using the functions of that version - an older MXB-UI has a shorter table |
| `Register(id, name, version, author)` | id `[a-z0-9_-]{1,32}`; name/version/author appear in the dropdown. Same id again = same handle |
| `Publish(h, json)` | the current description; replaces the previous one, the page updates within a frame (max. 2 MB) |
| `SetCallback(h, fn, user)` | events by callback (game thread, at most 64 per frame); you may publish inside it |
| `Poll(h, buf, size)` | alternative to the callback: next event, 0 = none, -n = buffer too small |
| `IsShown(h)` | 1 while the page shows your plugin (publish only then if describing is expensive) |
| `Unregister(h)` | in Shutdown |
| `ShowWindow(h, page)` | API 2 (check `api->version >= 2`): asks MXB-UI to open its plugin window on your plugin at that page, e.g. a first-start setup page. MXB-UI opens it in the main menu once nothing else is in front (its welcome dialog, an update question). Use it rarely - MXB TrackTalk asks once, on a new installation |
| `GetUiHidden()` / `SetUiHidden(h, hidden)` / `ToggleUiHidden(h)` / `AddUiListener(fn, user)` / `RemoveUiListener(fn, user)` | API 3 (check `api->version >= 3`): the interface switch - hides everything MXB-UI draws (key Ctrl+Shift+I, or a plugin). The state lives in the loader (survives a core reload), a change is queued as `{"type":"ui","hidden":true,"by":"key"}` for every registered plugin and as `fn(hidden, by, user)` for the listeners (no `Register` needed); the core polls the state every frame (`UiHiddenFrame`) and `HtmlOn()` (= mode switch F9 on and not hidden) replaces `g_htmlMode` in every place that decides about the HTML layer. See PLUGINS.md "The interface switch" |
| `OpenWindow(h, page)` / `CloseWindow(h)` / `GetWindowState(h, &state)` / `GetInputCapture()` / `GetSettingsKey(name, size)` | API 4 (check `api->version >= 4`; loader 7; since loader 9 `GetWindowState` also fills the window's rectangle `x`, `y`, `w`, `h`, `w` = 0: not known): the plugin window from the plugin, the input capture and the key of the window - see "Plugin API 4" below and PLUGINS.md "Plugin window from your plugin, input capture, settings key" |
| `SetMenuButton(h, id, tooltip, iconPath, on)` / `SetSceneFocus(h, on, x, y, z, radius, height)` | API 5 (check `api->version >= 5`; loader 8; MXB-UI 1.2.24 and newer): an own button in the main menu's top bar, and the menu camera plus depth of field on a point of the 3D menu scene - see "Plugin API 5" below and PLUGINS.md "Functions" |
| `MXBUI_DataDir(name, out, size)` / `MXBUI_UserDir(savePath, name, out, size)` | `<folder of your .dlo>\<name>_data\` / `<save path>\<name>\` (created); both work without MXB-UI and return `out` with a trailing backslash or NULL (size below 16, path does not fit) - see "Where files are stored" |
| `MXBUI_PLUGIN_INFO(name, version, author)` | macro (file level): name and version for the version badge (Ctrl+V) without `Register()`; exports `MXBUI_PluginInfoData` (`MXBUI_PluginInfo`: `size`, `name`, `version`, `author`) |
| `MXBUI_UPDATE_INFO(json)` | macro: exports `MXBUI_UpdateInfo`, so MXB-UI's update window checks and installs the plugin - see section 15 and PLUGINS.md "Updates through MXB-UI" |
| `MXBUI_WindowState` | filled by `GetWindowState` (set `size` first): `open`, `side` (1 = docked side window in the menus, 0 = free window over the picture), `shown` (handle of the plugin whose page is shown, 0 = none / MXB-UI's own), `mine` (1 = it shows the plugin of the handle you passed), `plugin[40]` (id), `page[68]` (page id), loader 9: `x`, `y`, `w`, `h` (the window's rectangle in pixels of the game picture, `w` = 0: not known; clear the struct first) - to draw an own preview beside the window, MXB-UI draws above your overlay |
| `MXBUI_CAPTURE_KEYS` = 1 / `MXBUI_CAPTURE_PAD` = 2 | the bits of `GetInputCapture()`; `MXBUI_UiFn` = `void fn(int hidden, const char* by, void* user)` for `AddUiListener` |

**Optional by design - three ways to use it.** MXB-UI is never a requirement of the interface itself: without it
`MXBUI_Load()` returns NULL and nothing else is called.
1. *Additionally* (recommended): keep your own settings menu and also offer the settings on the Plugins page. Players
   without MXB-UI notice nothing; with it they can use either - both change the same values (publish after changes
   made in your own menu, so the page stays current). MXB TrackTalk and MXB Runtime Fixes (F7 menu without MXB-UI) work this way.
2. *Preferred*: if `MXBUI_Load()` succeeds, hide or shorten your own menu (e.g. a hint "Settings > Plugins") - fall
   back to it when MXB-UI is missing.
3. *Exclusively*: ship no own menu and require MXB-UI for changes (say so in your readme; without it the plugin runs
   with its saved or default settings).
The game calls plugins only while riding; in the menus MXB-UI's callback is the only way to get the player's actions.
A module that set a callback stays loaded until the game exits (protection against calls into an unloaded plugin).

**Description.** `pages` (`id`, `label`, optional `group` = heading in the list, `items`), optional `page` + `items`
(lazy plugins send only the items of the page shown), `profiles` (`label`, `list`, `active` - presets, e.g. per
session type), `actions` (footer buttons, e.g. Reset page / Copy profile), `status` (one line, e.g. "Saved"). Also optional: `lang` (translations of your texts, English text = key, `{0}` = placeholder; or ship `lang\<code>.json`), `menu: 1` on a page (or on the whole description) = about the menus only, not offered in the window on the track.
Item types and fields: see the header. Common fields: `id`, `label`, `tooltip`, `enabled:false` (greyed),
`modified:true` (marked with a dot - differs from the default).

| Type | Shown as | Event |
|---|---|---|
| `heading` | section heading | - |
| `note` | grey text, wrapped | - |
| `toggle` | check box | `set` true/false |
| `choice` | arrows (2 options or `style:"arrows"`) or dropdown | `set` index |
| `number` | slider (`slider:true`, `min/max/step`) + value text, else arrows | `set` value / `step` ±1 |
| `stepper` | arrows with a text the plugin decides | `step` ±1 |
| `text` | input field (`maxlen`) | `set` text (Enter or leaving the field) |
| `color` | swatch + hex field, or dropdown of a `palette` | `set` "#rrggbb" |
| `key` | button; click, then press a key or a controller button (Esc cancels); optional `vk` (Windows key code) and `pad` (`a b x y lb rb up down left right view menu`) show the key / Xbox / PlayStation icon instead of `text` | `bind` key name + `vk`; a controller button: `"key":"Pad A","vk":0,"pad":"a","padbit":4096` (XInput bit) - plugins that only take keys ignore events with `padbit` |
| `meter` | a live level 0..100 as a bar (display only): `value`, optional `mark` (threshold line), `on` (fill green, e.g. "would send"), `text`; publish again as often as it changes (30 times a second is fine) | - |
| `button` | button (`confirm`: second click needed) | `press` |
| `link` | button with a text (open it yourself) | `press` |

Further events: `open` (page shown / plugin chosen - publish now), `close` (page left - a good moment to save),
`page` (another page of yours), `profile`, `action`, `preview` (floating window, below), and the events to every registered plugin: `ui` (API 3, the interface switch), `window` (API 4), `lang` (the interface language, `{"type":"lang","code":"de"}`), and for API 5 `menubar` and `button`. Ignore event types you do not know. Unknown item types are left
out, so newer plugins still work with older MXB-UI versions.

**Wire format** (page <-> plugin, through the core to the loader's registry): the page receives
`{"type":"plugins","list":[...]}` and `{"type":"plugin","h","json"}` (section 4.5) and sends every event as
`plugin\t<handle>\t<event json>` (section 5), e.g. `{"type":"set","id":"scale","value":1.2}`. The loader queues at most
256 events per plugin and hands at most 64 per frame to a callback; `open` also marks the plugin as shown (`IsShown`)
and sends its description again.

**Where files are stored** - the layout MXBMRP3 uses, so all plugins look alike: what the installation brings in
`plugins\<name>_data\` next to the .dlo (`MXBUI_DataDir`; MXB-UI: `plugins\mxb_htmlui_data\` - web pages, WebView2Loader.dll,
`htmlui.ini` with the installation's defaults), what the player changes in `<save path>\<name>\` (`MXBUI_UserDir`;
`Documents\PiBoSo\MX Bikes\<name>\` - per Windows user, writable without admin rights, kept on reinstall and Steam's
file check; MXB-UI: `mxb-ui\settings.ini`, e.g. the theme). Recommendations learnt
from MXBMRP3 (a plugin with several hundred settings): one INI with a section per area, profiles as override sections
that only contain what differs, defaults captured once at start (reset = replay them), every value parsed
defensively (hand editing), save on `close` or on change.

**Plugin window (menus and riding, one window since 0.9.56).** HUD plugins draw only on the track, so there - and in the
menus - the settings open in a window: key `plugins_key` in `htmlui.ini` (default `F8`, `off` = none), the button
"Plugin settings" under the pause menu, or the "Scene" button of MXB-UI. It docks to the right edge (full height, slides
in) or floats (**Undock** / **Dock**; the title moves it, the corner resizes it); the menus and riding each remember their
own state (menus start docked, riding floating). Plugin and page are chosen by dropdown / page tabs. In the menus the
menu stays visible next to it; while riding everything else of the HTML layer is hidden and - if the game draws its
own UI at that moment - the HTML layer is only an overlay: the game keeps all input except where the mouse is over the
window. Every change goes to the plugin at once, so the HUD updates live; the event `preview` (`on`, `page`) lets the
plugin show the HUD being edited. The window is **not editable**: dialog `idd_mxbui_window` (`plugins-dialog.js`
`WINDOW`) is built from code and filled through the API / module logic, has no theme template and follows the standard
dialog / popup look (`--modal-*`, the standard elements); only its measures are theme variables `--mxw-*`. The page reports
the window's rectangle with `frect	...` (mouse routing while it is an overlay) and opens/closes it with
`float	1`/`float	0`. Test hook: `float.req` ("1"/"0") in the data folder, test step `float:1`.
**Plugin API 4 (loader 7, MXB-UI 1.2.20).** The table of the API (`MXBUI_Api`) lives in the loader, like the registry; the core reports to it,
the plugins' calls are answered from the loader's state (it survives a core reload; `CoreGone()` clears it while a core is replaced).
*Host table (`host.h`, `MXBUI_HOST_SIZE_V7`):* `WindowState(open, side)` - the core calls it at every change of `g_floatOpen` (`SetFloat`, `TeardownWebView`),
`InputCapture(flags)` - every UI frame: `MXBUI_CAPTURE_KEYS` / `MXBUI_CAPTURE_PAD` (on the track and in the replay: the plugin window open, or - interface
not hidden - a chat line, quick chat, player view, report window) plus `MXBUI_HOSTCAP_CAN_OPEN` (0x100: HTML layer on, page ready, WebView alive - what
`OpenWindow` needs), `SettingsKey(vk)` - once after `LoadConfig` (`plugins_key`). A core with an older loader (size < `MXBUI_HOST_SIZE_V7`) simply
reports nothing (`HostHasApi4()`); a loader 7 with an older core answers with the defaults (no capture, F8, `OpenWindow` refused).
*Window.* `OpenWindow` checks the handle and the page id (`[A-Za-z0-9_-]`, up to 64) and `CAN_OPEN`, queues the request on the plugin entry, and the next `ExtFlush` posts
`{"type":"plugopen","h","id","page"}` to the page (`plugins.js apiOpen`): closed - `want = {p, g}` and the page message `float\t2`, which the core answers with `SetFloat(true)`
only while the HTML layer is on (otherwise it logs the refusal; the page forgets `want` after 1.5 s); open - the window switches plugin / page with the same event
order as a choice of the player. `CloseWindow` is accepted only while the window shows that plugin (`plugclose` -> `closeFloat`). *State:* the loader tracks the plugin and the page
of the window from the page's own events for it (`preview on` / `off`, `page`; `WinTrack`), the core tells open / side; `WinNotify` (start of each `ExtFlush`)
compares with what the plugins were last told and queues ONE `{"type":"window","on","side","plugin","page"}` per frame for every registered plugin
(`GetWindowState` gives the same data any time; `MXBUI_WindowState` carries its own `size`, so it can grow). `GetSettingsKey` names F1..F24 and a letter / digit.
Test plugin: `test/api4-plugin` (commands in `api4test.cmd`, log `api4test.log`; `-OldHeader` builds it against the API 3 header).
**Plugin API 5 (loader 8, MXB-UI 1.2.24; Stable since 1.2.30).** `MXBUI_API_VERSION 5`, `MXBUI_LOADER_VERSION 8`; it needs the new loader (`mxb_htmlui.dlo`), the
core is replaced with it. An older core with a loader 8 simply gets no scene focus (the host table is checked with `MXBUI_HOST_SIZE_V8`; `host.h` `SceneFocus`).
*SetMenuButton(h, id, tooltip, iconPath, on).* The loader keeps the buttons per plugin entry (`ExtBarBtn`: id, tooltip, icon, on; up to 4 per plugin). Checks: id `[a-z0-9_-]{1,32}`,
tooltip up to 96 bytes (`NULL` removes the button; an unknown id with `NULL` is accepted and does nothing), icon = SVG path data only (`MmLlHhVvCcSsQqTtAaZz`, digits, space, comma, `.`, `+`, `-`, up to 1024 bytes;
`NULL` = a dot). A change sets `g_barDirty`; the next `ExtFlush` posts the whole list of all plugins to the page as `{"type":"barbtns","list":[...]}`
(`app.js` -> `MXBMusic.plugButtons` in `web/music.js`), which draws the buttons in front of the gear in the main menu's bar (line-art, 32 grid, 2.2 stroke, round ends, in the bar's colour).
A press goes back as the plugin event `{"type":"button","id":"..."}`; the plugin gets `{"type":"menubar","on":bool,"menu":bool}` when the bar appears or disappears (a pop-up in front, another
menu) and once when the button is set (`menu`: the main menu is the current screen, also under a pop-up). The button changes nothing by itself - a switch is set again with `on`.
*SetSceneFocus(h, on, x, y, z, radius, height).* The loader holds ONE focus (`g_focusH`, `g_focusPt[5]`; last call wins, `on = 0`, `Unregister` or leaving the screen clears it) and the core asks it
every frame through `host->SceneFocus(float xyz[5])`. Coordinates are the game's world coordinates (bike at the origin); `modhost::pluginFocus` converts them to the smart camera's reference frame
(x = the game's z, z = the game's x). `radius` / `height` (0 or invalid = no size / as the radius) tell the camera how much has to be in the picture: it picks the distance at which everything fits with a margin,
circles slowly (drag / wheel / right stick turn and zoom by hand) and `graphics::pluginFocus` sets the depth of field (the player's "Blur of the background"; it also works with the Graphics module off).
The camera part needs the camera module (Scene > Camera). The target is the free part of the picture: `web/music.js freeArea()` cuts the screen by the open plugin window, the MXB-Mods strip, the main menu's column
and the bar (the largest remaining rectangle) and sends it with the page message `farea` (`scenecore::focusArea`) 330 ms after a layout change. A second press, a pop-up or another menu ends the focus;
closing the window while the showcase camera runs restores the player's own view (`camhack::restoreFinal`).
**Theming.** The page is the own dialog `idd_mxbui_plugins` (`web/plugins-dialog.js`, behaviour `web/plugins.js`).
Its template `themes/original/dialogs/idd_mxbui_plugins.html` holds the fixed parts (plugin dropdown, profile
dropdown, page list, footer) and the element `mx_items_area`: the plugin's rows are laid out inside its rectangle, so
a theme decides where they go. In the browser preview `?plugins-demo` adds a demo plugin; the UI editor has the page
"Settings - idd_mxbui_plugins" with sample data.

## 14. Performance

The plugin must cost the game as little as possible. Measured on the GMKtec test machine (Steam, 170 fps), plugin time
per frame WITHOUT the game's own functions:

| Where | Before | Now |
|---|---|---|
| Main menu (HTML) | 128 µs | 54 µs |
| Testing menu (HTML) | 330 µs | 80 µs |
| Pit box (HTML) | - | 38 µs |
| Riding (HTML off, frozen) | 25 µs | 29 µs, no state builds |

How: the UI state is built right after input / a page change (10 frames), otherwise at most 20 times a second while
shown and 5 times a second in advance while hidden. While riding (pages `mtrack*`) the HTML layer is only on for the
pause menu (`test_panel`), an open chat (input field) and chat/message lines with text - a dialog with only pictures
(the reset hint) stays with the game. After 3 s off, the WebView is frozen (`TrySuspend`, memory target low) and wakes
up the moment something is to be shown (the page empties its stage before freezing, so nothing old flashes up).

Measure it yourself: `perf=1` in `htmlui.ini` (always on with the test url `?selftest`) writes one line every 10 s to
the log: own time per frame (average, maximum), state builds, messages. With `perf` a frame of more than 15 ms own
time is logged as `spike:` with the step that took the time (`webview start`, `plugins`, `update`, `badge`,
`per-frame`, `evaluate`, `commands`, `kept items`, `build state` ...); the game's reaction to a click (it builds the
next page, e.g. 116 ms for Settings, about 30 s for "Race" on the test machine - the same with the classic UI) is
counted as game time and logged as `game reaction to the input took N ms` from 50 ms on.
Findings that were fixed: the first DirectInput device search (~20 ms) ran in the frame in which the first HTML menu
appeared - now during the splash; the state summary line and the removal of `state.json` ran on every state change;
the test file checks (`shot.req`, `html.req`) ran in normal play; `reload.req` 5x a second instead of once.
Known: plugging a controller in or out while a menu is shown costs one frame of 25-45 ms (DirectInput search).

## 15. Updates and hot reload

**Other plugins' updates (since 1.0.48).** A plugin that exports `MXBUI_UpdateInfo` (a JSON text - macro
`MXBUI_UPDATE_INFO` in `mxbui_plugin_api.h`, where the format is described) is updated through MXB-UI: at every check
`update.h` scans the loaded modules for the export (so it survives MXB-UI's own reload; one entry per id, the highest
version), fetches the plugin's description for the player's channel, checks its signature (the plugin's `key`, or MXB-UI's
key when it has none) and puts every newer version into the update message (`"plugins": [{id, name, current, version,
notes, status}]`). The page shows MXB-UI's and the plugins' offers in one window with a tick each (`menus-dialog.js`
`prompt`); "Install selected" sends `update\tinstall\t<ids>` (`mxb-ui` = MXB-UI itself). The plugins are installed first:
download, SHA-256, unpacked to `versions\.plugin-<id>\`, and only the top-level entries named in `files` are copied into the
game's plugins folder (no `mxb_htmlui*`, no junctions; a loaded file is moved to `<name>.old` - restart notice). Then the
plugin's optional export `MXBUI_UpdateApplied(version)` is called (MXB TrackTalk: takes its new core at once). Later / Skip
remember the whole offer ("mxb-ui:1.0.48,tracktalk:1.0.15"). MXB TrackTalk and MXB Runtime Fixes no longer ride along in
MXB-UI's package: since TrackTalk 1.0.26 / Runtime Fixes 1.0.9 each has its own channel and key - `tracktalk-update(-preview).json`
in dmkrtz/mxb-tracktalk's release `updates`, `fixes-update(-preview).json` in dmkrtz/mxb-runtime-fixes' (notes = the version's points
of the repository's CHANGELOG.md; `package\Build-Package.ps1` writes them to `plugin-repos\`). MXB-UI's own release `updates` keeps
the same files signed with MXB-UI's key as a bridge for 1.0.25 / 1.0.8 and older, which still look there. A failed plugin install
keeps its reason for the session (`plugFail`, shown even after the next check), and a write-protected plugins folder is reported
before downloading. Every plugin's check result is logged ("up to date (url, its own key)").

**Unsigned plugins, `.update` files, embedded signatures (since 1.2.18).** `ParsePlugin` reads a description with its whitespace
removed (`JsonCompact`: a hand-written file with spaces, line breaks or a BOM works). A plugin whose description has **no `"key"`**
is *unsigned* (`PlugSrc::unsig`); `"key":""` stays MXB-UI's own key for the official plugins before their own keys (the built-in
fallback list adds it explicitly - a missing key never means MXB-UI's key). Unsigned plugins: the https host of the description
(`UrlHost`, Stable and Preview must share it) is pinned at first sight in settings.ini `update_host_<id>`; another host later, or an id
that ever had `update_key_<id>` pinned, gives "update source changed - update blocked" (`PinHost`, before anything is fetched). The
SHA-256 and size of the description are always checked. Reserved: the ids `tracktalk`, `runtime-fixes`, `fpvdrone` and the file
names `mxb_tracktalk*`, `mxb_fixes*`, `mxb_fpvdrone*` (plus the old `mxb_htmlui*` rule) cannot be used by an unsigned plugin; an unsigned
entry never replaces a signed entry of the same id (`MergePlug`). Signature: besides `<description>.sig`, the **last member** may be
`,"sig":"<base64>"` before the closing brace (`SplitSig`: signed bytes = the text up to that comma + `}`; no other form is accepted).
`"file"` may be a whole https address (`SafeHttpsUrl`: no blanks, quotes, user info; redirects as before). `<plugin>.update` (the same
JSON, at most 16 KB, next to a loaded `.dlo` of the plugins folder) is read in addition to the `MXBUI_UpdateInfo` export in
`ScanPlugins`. The update window gets `signed` and `host` per plugin and shows "Not signed: <name> (source: <host>)". Tested offline by
`test/updtest/Run-UpdTest.ps1` (update.h compiled into a small program; real https, signed by the browser tool own code).

The plugin has two parts:

| File | Role |
|---|---|
| `plugins\mxb_htmlui.dlo` | **loader** (`src/loader.cpp`): what the game loads. Small and stable: chooses and starts the core, replaces it while the game runs, holds the registry of other plugins' settings (section 13), so their handles and callbacks survive a reload |
| `plugins\mxb_htmlui_data\mxbui_core.dll` | **core** (`src/htmlui.cpp` + `update.h`): everything else. Exports `MXBUICore_Start(host)`, `MXBUICore_Stop()`, `MXBUICore_Version()`; interface in `src/host.h` |

**Choosing the core.** The loader takes the installed core (`mxb_htmlui_data\version.txt`), or a newer update from
`%LOCALAPPDATA%\MXBikesHtmlUI\versions\<x.y.z>\` named in `versions\active.txt` - but only if its `update.json` is
signed and the core file matches the signed hash (`src/updsig.h` `CheckVersionFolder`, checked before every load - at
start, on `reload.req` and on the reload right after an install). It loads a private copy
(`...\run\mxbui_core-<pid>-<n>.dll`): the files stay free for Deploy/updates, and every load has fresh state.

**Replacing the core (hot reload).** `RequestReload(dir)` marks it; the core calls `SafePoint()` first thing in every UI
frame, and there the loader stops the old core (hooks back to the original bytes, window subclass, WebView, Steam
callback, update thread), starts the new one (which patches the call sites again) and the old core only passes that
frame on. The old module is **not unloaded**: late WebView2 callbacks or a window procedure someone chained after ours
could otherwise jump into freed code (about 1 MB per reload; once stopped its window procedure only passes messages on).
If the new core does not load, the loader starts the previous one again. Measured: stop -> new core running 0.06-0.25 s,
page ready about 0.6 s later.

**Update flow** (`src/update.h`, background thread, WinHTTP):

**Channels:** *Stable* (default) gets only releases that were tested and confirmed, *Preview* gets every release.
The player chooses in Settings > Interface > Updates ("Channel: Stable / Preview", page `update\tchannel\t<stable|preview>`,
player's settings.ini `update_channel`); switching checks again at once. Stable reads `update_url` as it is
(`update.json`), Preview the file next to it with `-preview` before `.json` (`update-preview.json`). Both are signed
with the same key; a stable release is always written to both, so Preview is never older than Stable. A player who
goes back from Preview to Stable keeps the newer preview until Stable passes it (no downgrade).
**Per plugin (since 1.1.3):** every plugin that updates through MXB-UI can have its own channel: page -> plugin
`update	plugchannel	<plugin id>	<default|stable|preview>` (Settings > Interface > Updates > "Plugin Updates", `menus-dialog.js`),
saved as `update_channel_<id>` in the player's settings.ini (empty = `update_channel`). Only an id found at the last check is
accepted; the plugin's offer is dropped and checked again at once. The update message's `plugins` entries carry `channel` (the one used),
`set` (the player's own choice, `""` = default) and `hasPreview` (the plugin's description names a Preview address; else the list shows "Stable only").

1. `update_url` (htmlui.ini; default the GitHub release `updates`) -> `update.json` + `update.json.sig`. Signature: ECDSA P-256 /
   SHA-256 over the exact bytes, base64 of r|s. The public key is built in (`src/update_pubkey.h`); the private key lies
   DPAPI-protected on the build machine. No valid signature -> nothing happens.
2. Newer than the running core (`x.y.z`)? `min_loader` above the loader's version -> "needs the full download" (the
   loader lies in Program Files and cannot replace itself).
3. Page: `{"type":"update","state":"idle|checking|none|available|downloading|installing|ready|error|installer",
   "current","version","notes","progress","error","mode","checked","silent","prompt"}` (`silent` = result of an
   automatic check; `checked` = local time "HH:MM" of the last check; `mode` = `start`/`off`). Automatic checks: at
   start, every 30 or 1 minutes (player's settings.ini `update_interval`, page `update\tmode\t<off|30|1>`) on `home/*`
   pages (only when idle/up to date/failed), on the way back to `home/main_menu` from a non-menu page (last check older
   than 10 minutes, 1 with the 1-minute setting) and on `update\topen` (Interface page opened, older than 5
   minutes). Every request carries a changing query (`?t=<tick>`) so no cache (the IIS kernel cache served an old
   update.json for minutes after a release) can answer with an old file. The question (own dialog `idd_mxbui_update`,
   handle 0x7F00A004, modal for the navigation, focus on "Later", no input in its first second) for every offered
   version, only in `home/main_menu`; "Later" holds until the game ends (process
   environment `MXBUI_UPDATE_LATER`, survives a reload), "Skip this version" is saved (`update_skip` in the player's
   settings.ini). Whether to check at start: `update_check=start|off` in the player's settings.ini (Settings > Interface).
   Page -> plugin: `update\tcheck`, `install`, `later`, `skip`, `state` (send the state again), `open` (Interface page
   opened: check if due), `mode\t<start|off>`. All items of the Updates block always exist (hidden when not needed),
   so theme templates place every one of them; colours on own dialogs are ABGR like the game's.
4. Install: ZIP (SHA-256 and size from update.json; update.json max. 1 MB, ZIP max. 64 MB) -> Windows' own `tar.exe` (no absolute paths, no `..`) into
   `versions\.tmp-<v>\` -> core hash checked -> folder renamed -> `active.txt` -> reload, but never while riding. Older
   update folders are removed (the new one and the running one stay).
5. The new core copies the game graphics (`web\img\`, converted per installation) and the player's own themes from the
   installation into its `web\`.

**Publishing an update:** raise `MXBUI_VERSION` in `src/version.h`, `build.ps1`, `package\Build-Package.ps1 -Notes "..."`:
next to the full ZIP it writes `mxb-ui-update-<v>.zip` (core + `web\` without `img\`) and signs it
(`tools\Sign-Update.ps1 -Name update-preview|update` -> `<name>.json` with `version`, `file`, `sha256`, `core_sha256`,
`size`, `min_loader`, `date`, `notes`, plus `<name>.json.sig`). By default (`-Channel preview`) only the Preview channel
gets it; `-Channel stable` writes both files. A preview that was tested and confirmed later goes to Stable with
`tools\Promote-Stable.ps1 -Version <x.y.z>` (copies `update-preview.json` + `.sig` to `update.json` + `.sig` - same
bytes, so the signature stays valid; checks version, ZIP hash and that Stable is not newer; `-WhatIf`).
Build-Package passes `min_loader` = `MXBUI_MIN_LOADER` from `src/version.h` (falls back to `MXBUI_LOADER_VERSION`): if a core needs a newer loader, raise it
there, so older loaders are offered the full download.
Release flow - new versions go to Preview first, Stable only by decision:
* Preview: `package\Build-Package.ps1 -Channel preview` -> `tools\Publish-Site.ps1 -Preview` (only `update-preview.json` + its
  package; Stable, the website's download and the download release stay as they are).
* Stable: `tools\Promote-Stable.ps1 -Version <x.y.z>` (the tested preview) or `package\Build-Package.ps1 -Channel stable` ->
  `tools\Publish-Site.ps1` (website, download release `v<x.y.z>`, both channels). It stops when `update.json` is not the version
  of `src/version.h` - a preview can never become the website's download by mistake.
* `-UpdatesOnly` uploads only the channel files; `-NoRelease` only the website.

Publishing: `tools\Publish-Site.ps1` uploads `update.json`, `update-preview.json` (each with `.sig`) and the update ZIPs
they name to the release `updates` of this repository (dmkrtz/mxb-ui) (a pre-release whose assets are replaced
on every release); `update_url` points at its `update.json`. GitHub redirects the downloads to its file servers - the
plugin follows redirects, and the signature is checked as always. An `update_url` of the former docs server is moved to
GitHub when the plugin starts.

**Development:** a file `reload.req` in `%LOCALAPPDATA%\MXBikesHtmlUI\` (Live-Explore step `reload`) loads the core
again - after `Deploy.ps1` a new build runs without restarting the game (the loader `.dlo` itself is locked while the
game runs). `reload.req` works without test mode. Test hooks: `api.req` ("cmd a b c", calls the game API once; test
mode, HTML layer off), Live-Explore steps `api:`, `xpad:` (virtual Xbox 360 pad via ViGEmBus + `test\padtool.exe`);
all test files: section 10.

### Controller button icons (third-party, shipped)

| Content | Source / licence | Use |
|---|---|---|
| "Input Prompts" 1.5 by Kenney - Xbox Series and PlayStation icons (SVG), 30 files | www.kenney.nl, CC0 1.0 (public domain); licence file `web\pad\LICENSE-kenney-input-prompts.txt`; ZIP SHA-256 ac2fcf599080b0f3ba2d174c9474db6df1a0e96ff0662580e2da79a122ab78a1 | `web\pad\xbox|ps\<name>.svg` via `web\padicons.js` (quick chat, on-screen keyboard; set chosen in Settings > Interface > Controller) |

### Test tools for gamepad and screen (third-party, credited)

| Tool | Source / licence | Use |
|---|---|---|
| ViGEmBus 1.22.0 (driver) | github.com/nefarius/ViGEmBus, BSD-3-Clause, signed Nefarius Software Solutions | virtual Xbox 360 / DualShock 4 pads for the tests |
| ViGEmClient (compiled into `test\padtool.exe`) | github.com/nefarius/ViGEmClient, MIT | `padtool.exe [ds4] A:120 DOWN ...`, Live-Explore step `xpad:` |
| `test\wintool.exe` (own) | - | `sendkey <vk>[+<vk>]` real key presses incl. combinations (scan codes, reach DirectInput), `screen <bmp>` screen capture incl. what the engine draws last (FPS, version), `fg` foreground diagnostics |
| `test\memfind.exe` (own) | - | text or code references in the running game (`--refs`, `--ctrlv`) |
| Virtual Display Driver 26.12.3 (optional) | github.com/VirtualDrivers/Virtual-Display-Driver, MIT, signed SignPath Foundation | a virtual monitor for a headless test machine (`test\vdd.exe install <MttVDD.inf>`), so OpenGL runs on the GPU and real key presses reach the game (`test\Console-Session.ps1 -Attach/-Detach`; without a monitor OpenGL falls back to "GDI Generic" 1.1 and the game does not start). Installed on the test machine 2026-12-04 (publisher trusted only for the installation). `test\Run-InSession.ps1` starts commands through `conhost --headless` - on Windows 11 `cmd.exe` would open in Windows Terminal and take the foreground from the game |

None of these ship with the plugin.
