# MXB-UI – User Guide

*The MX Bikes UI total overhaul mod*

Replaces the entire menu UI in **both the standalone and the Steam version** (all pages under `home/*`: main menu, settings,
testing, bike selection, profiles, best times, server browser ...) with an HTML/CSS/JS interface in the **original look**
(layout, colors, sprites and font taken from the game files). All 12 control types are implemented.
No hard-coded addresses: on every start the plugin locates the relevant places in the game via byte patterns (see the analysis, section 8),
so it survives updates as long as PiBoSo does not fundamentally rework the affected UI functions. If a pattern does not match,
the plugin stays passive and the game runs normally (the reason is written to the log).
In the game, the buttons trigger **the same engine path as a real mouse click** – no mouse-click simulation,
no screen coordinates. Switch between the classic UI and MXB-UI at any time with **F9**.
Technical analysis: `MXBIKES-HTMLUI-ANALYSIS.md`. **Building your own interfaces/themes/tools, and the protocol to the game: `MXBIKES-HTMLUI-DEVELOPER.md`.**

## Usage

* Install: close the game, open the download (`mxb-htmlui-latest.zip`) and copy its `plugins` folder into the MX Bikes
  folder (next to `mxbikes.exe`, e.g. `C:\Program Files\MX Bikes` or `...\steamapps\common\MX Bikes`), allow replacing
  files. That is all - updates come through the game afterwards. Remove: delete `plugins\mxb_htmlui.dlo` and the folder
  `plugins\mxb_htmlui_data` (and `%LOCALAPPDATA%\MXBikesHtmlUI` for installed updates and settings of the interface,
  and `mxb-ui` in the game's profile folder, `Documents\PiBoSo\MX Bikes\mxb-ui`, for your settings, music and downloads).
  MXB TrackTalk (`mxb_tracktalk.dlo`, `mxb_tracktalk_data`) and MXB Runtime Fixes (`mxb_fixes.dlo`, `mxb_fixes`) come
  with MXB-UI and are removed the same way.
  The download is always the newest release (Preview); the game then follows the channel chosen in Settings > Interface.
* First start after installing: a welcome dialog in the main menu explains MXB-UI and offers the first choices (theme,
  menu background, update channel); "Let's ride" closes it for good (player's settings.ini `welcome=0`).
* Development: `Tools\mxb-ui\Deploy.ps1` (`-Check`, `-Uninstall`) installs the build into all installations found (standalone `C:\Program Files\MX Bikes`, Steam folder from the registry; to override: `Tools\mxb-ui\deploy.json` with `{"gameDirs": ["..."]}`). Close the game first.
* In the game: the main menu appears as HTML. **F9** switches to the original UI and back (key set in `htmlui.ini`).
  Settings > Interface > "Classic interface" does the same.
* **Settings > Interface** (extra tab after the game's tabs): the plugin's own settings page, works with mouse, keyboard and gamepad:
  * **Theme:** table of all installed themes (folders with a `theme.css`, also ones added later) with a 16:9 preview and
    the theme's details (description, author, version, game version it was made for). Apply / double-click: saved for
    your Windows user in `<game save path>\mxb-ui\settings.ini` (normally `Documents\PiBoSo\MX Bikes\mxb-ui\settings.ini`),
    the interface reloads at once. This choice overrides `theme=` in `htmlui.ini` (that is only the installation's default).
  * **Interface:** "Reload interface", "Classic interface" (like F9).
  * **Updates:** installed version, status in colour (green up to date, orange update available, red error) with the
    time of the last check, a short note on what is new, "Check now", "Auto check: On/Off", and "Install <version> now"
    while an update is offered (see below).
  * **Settings file:** the choices the interface remembers itself (favourites, server history / filters, language, keyboard, button icons,
    display ratio, UI scale ...) are mirrored into `<save path>\mxb-ui\store\ui-settings.js` - a backup you can copy to another PC;
    while the game is closed it can be edited (one JSON object after `window.__MXB_USER=`). The file wins over the WebView's own storage.
  * **UI scale:** (themes with the fluid layout) 80 - 200 % of the menu pages; above 100 % only as far as the window has room.
  * **Controller:** "On-screen keyboard: On/Off", "Layout: Auto (game language) / English (QWERTY) / Deutsch (QWERTZ)".
  `settings.ini` keys: `theme`, `update_check` (`start`/`off`), `update_interval` (`30`/`1` minutes), `update_skip` (skipped version). The on-screen keyboard
  settings are kept in the WebView's local storage, not in an INI file.
* **Settings > Plugins**: the settings of other plugins that support MXB-UI - a dropdown chooses the plugin, its pages
  are listed on the left, its settings on the right, drawn with the game's controls in the active theme. The plugins
  keep and save their settings themselves (each in `plugins\<name>_data\`). For plugin authors: the page For Developers: Plugin API (`MXBIKES-HTMLUI-PLUGINS.md`); section 13.
* **Plugin settings while riding**: `F8` (setting `plugins_key` in `htmlui.ini`) or "Plugin settings" under the pause menu
  opens the plugin settings as a small window over the game - move it by its title, change a HUD and see it live.
* **mxbui-original and mxbui-dark**: the Settings have a vertical tab list on the left, like the pit box (room for more tabs). `original` and `original-html` stay 1:1 like the game.
* **On-screen keyboard for the gamepad** (couch mode without a keyboard): **A** on a text field opens a keyboard laid out
  like on Xbox/PlayStation - letter grid QWERTY (English) or QWERTZ (German, with ä ö ü ß) and a symbol page.
  D-pad/stick move, A type, B cancel, X delete, Y space, LB/RB cursor, LT Shift (twice = caps lock), RT symbols,
  View/Share switch the layout, Start done. A dropdown opened with the gamepad shows its list first (D-pad, LT/RT = 10
  entries, A picks, hint "Y: search"); **Y** - or up past the first entry - searches it with the keyboard.
  Settings > Interface > Controller: keyboard on/off, layout Auto (game language) / English / Deutsch. Mouse and a real keyboard keep working.
* **PlayStation and other controllers**: besides Xbox/XInput pads the menu also understands DualShock 4, DualSense
  (cross = A, circle = B, square = X, triangle = Y, L1/R1, L2/R2, Share = View, Options = Start) and generic DirectInput
  pads (buttons in the usual order A B X Y LB RB View Start, D-pad, left stick; no LT/RT).
  The game itself reads controllers through DirectInput anyway - for riding, bind them in Settings > Input as usual.
* **Version badge** (Ctrl+V in the game, bottom right): in the HTML menus it replaces the game's version text with the
  game version, the plugins and MXB-UI, e.g. `beta21g - MXBMRP3 1.36.1.1 - MXB-UI 0.9.7` - bottom right, growing to the
  left and, when long, upwards in further lines; line height, colour and font of the bottom bar. Like the original it
  lies under all other elements (readable in the main menu). Not changeable by themes or the editor. While riding the
  game's own badge (game version only) shows as usual.
* **Steam overlay** (Shift+Tab): the HTML layer steps aside while it is open.
* **Updates without restarting the game**: at start MXB-UI checks in the background whether a newer version exists and
  asks in the main menu ("Install and reload" / "Later" / "Skip this version"; own dialog `idd_mxbui_update`). With
  "Auto check" on it also checks every 30 minutes (default) or every minute (to try it; the button cycles
  30 min / 1 min / Off) while you are in the menus (never on a track, in the pit box or on a server), when you come back
  to the main menu from a track or server (if the last check is older than 10 minutes, 1 with "1 min") and
  when you open Settings > Interface (older than 5 minutes) - a version released while the game runs is found without a
  restart. Every version found is offered as a pop-up in the main menu, unless you chose "Later" (until the game is
  closed) or "Skip" (saved in `settings.ini`). The pop-up takes no input in its first second and puts the focus on
  "Later", so a key press meant for the menu never installs anything.
* **Plugins update in the same window**: MXB TrackTalk, MXB Runtime Fixes - and any other plugin that uses MXB-UI's update
  interface (`MXBUI_UpdateInfo`, see the developer documentation) - are checked together with MXB-UI. One window lists
  everything that has an update, with a tick each: "Install selected", "Later", "Skip these versions". MXB-UI checks each
  plugin's signed description and download and replaces only that plugin's own files; a plugin file the game has loaded is
  used from the next game start (a notice says so). The channel (Stable / Preview) is the same for all.
  Settings > Interface > Updates shows the installed version, the status, "Check now", "Auto check: On/Off" and, while an
  update is offered, "Install <version> now". An update is downloaded, checked (signed by the author - anything
  else is refused), installed into `%LOCALAPPDATA%\MXBikesHtmlUI\versions\` and loaded at once, the game keeps running.
  Never while riding. An update that needs a newer loader is not installed in the game; the page then points to the full
  download. `update_url=off` in `htmlui.ini` turns checks off completely.
* **Keyboard and gamepad (couch mode)** - the whole menu works without a mouse (the original UI cannot do this):

  | | Keyboard | Gamepad (XInput: Xbox and most PC pads) |
  |---|---|---|
  | move to the next control in that direction | arrows (Tab = down) | d-pad (the left stick does not navigate, since 0.9.39) |
  | press, tick, open a dropdown, pick | Enter / Space | A |
  | back: from a page's content to its tabs, then close (main menu: "Quit?") | Esc / Backspace | B |
  | Settings > Input: try your controls - the left stick and the triggers only move the input display there; LB/RB: a short tap switches the tab, holding tests the control (D-pad and buttons navigate) | - | stick, LT/RT, LB/RB |
  | switch the on-screen keyboard's layout (while it is open) | - | Select / View |
  | change a value: slider, arrow field, dropdown with arrows - first switch it to edit mode (ring turns green), then left/right change the value (LT/RT = 10 steps); A, B / Esc, up / down end it. A dropdown with arrows: A again opens its list. The same on every page, also Bike Selection | Enter / Space, then left / right | A, then left / right |
  | scroll: the plugin settings rows, a table, an open dropdown list (held: keeps scrolling) | mouse wheel | right stick |
  | table (theme list, server list, replays ...): go in (green ring), then up/down page the rows, A opens/applies the row, B or left/right leave it | Enter / Space | A |
  | cancel "assign a control" (Settings > Input: every other button would become the binding) | Esc | Xbox (Guide) button |
  | previous / next row in a list | up / down | up / down |
  | previous / next tab | PageUp / PageDown | LB / RB |
  | page's main action (Done / Start / Continue) | - | Start |

  The tab list and the page content are separate: up/down stay in the content, "left" from the leftmost control goes to
  the tabs, "right" from the tabs goes back to where you were. A dropdown opens in place; typing searches in the value
  field (Esc restores the old value). Left/right page a dropdown's value only when it has arrow buttons; a plain
  dropdown (only ▼) changes through its list (A / Enter / click). In an open list, Y searches with the on-screen keyboard;
  B on the keyboard closes only the keyboard - the typed filter stays and the pad pages through the filtered list, A
  picks. After using the mouse, the keyboard/gamepad continues at the control clicked last (e.g. clicked the tab
  "Simulation", then right = into its settings). On a slider, left/right move on to the next control like everywhere else - only
after A / Enter (green ring) do they change its value. The first key press only shows where the focus is (yellow ring); moving the mouse hides it again. While the game waits
  for a key or button to assign (Settings > Input: "press a key ...") or calibrates, navigation is off and every key
  and button goes to the game - key bindings work exactly as before. While riding the gamepad is not used for the menu.
* Mouse over an empty area (bike/rider): goes to the game as in the original (drag/rotate the camera); mouse over HTML elements: HTML only.
* Logo and all game graphics/fonts: in `plugins\mxb_htmlui_data\web\img\` (vector fonts `img\fonts\*.otf`). The download
  package brings them already converted. `Deploy.ps1` (development) always converts them from the installation's own
  `ui.pkz` and traces the vector fonts.
* Pages that are not listed in `pages`, or whose elements fail the structure check, **automatically show the original UI**.
  Enabled by default: menus, loading, pit box/garage, riding, replay, starting gate selection, multiplayer pit box with
  chat and riding online (see below).
* Log: `%LOCALAPPDATA%\MXBikesHtmlUI\htmlui.log` (signature scan with all addresses found, page changes, clicks, state); if a second instance is running, it writes `htmlui-<PID>.log`.
* Diagnostics: place an empty file `shot.req` in this folder -> the plugin saves the game's OpenGL image as `gl-shot.bmp`.
  Development: `reload.req` reloads the core in the running game; `mode.req` (content `html`/`native`, only with
  `devtools=1` or in test mode) switches like F9.

## Files in the game folder

```
C:\Program Files\MX Bikes\plugins\mxb_htmlui.dlo        Plugin (loader: loads the core, replaces it for updates)
C:\Program Files\MX Bikes\plugins\mxb_htmlui_data\mxbui_core.dll   the plugin itself (core)
C:\Program Files\MX Bikes\plugins\mxb_htmlui_data\version.txt    installed version
Documents\PiBoSo\MX Bikes\mxb-ui\htmlui.ini      the configuration (keys, pages, start page ...) - written by the plugin at its first start, next to settings.ini (like MXBMRP3's folder); a newer version adds its new keys and pages once (written_by). One from an older version (plugin folder / %LOCALAPPDATA%) is taken over.
C:\Program Files\MX Bikes\plugins\mxb_htmlui_data\WebView2Loader.dll   Microsoft (NuGet Microsoft.Web.WebView2 1.0.4370.26, signed)
C:\Program Files\MX Bikes\plugins\mxb_htmlui_data\web\           (= https://mxbui.example/) index.html, base.css, app.js, widgets.js, uiglobal.js, fonts.js, i18n.js, sliders.js,
                                                              nav.js, osk.js, badge.js, menus.js, menus-dialog.js, plugins.js, plugins-dialog.js, editor-bridge.js,
                                                              lang\ (own texts), img\ (game graphics/fonts), preview\ (browser preview only)
C:\Program Files\MX Bikes\plugins\mxb_htmlui_data\web\themes\    Themes: <name>\theme.css, theme.json, preview.png, ui.html, dialogs\*.html (original, original-html, mxbui-original, mxbui-dark), index.json, README.md
<game save path>\mxb-ui\settings.ini                          the player's choices (theme, update_check, update_skip)
```

`htmlui.ini` (missing keys use the default in brackets): `toggle_key` (F9; F1..F24 or a letter, optionally `Ctrl+`, e.g. `Ctrl+F9`),
`plugins_key` (F8; floating plugin window while riding, `off` = none), `start_html` (1; 0 = classic UI at start),
`pages` (pages for MXB-UI, `*` = all – for development only; without the line only `home/main_menu`),
`devtools` (0; 1 = right-click "Inspect", F12), `perf` (0; timing measurements in the log), `url` (an old host `mxbui.local` is changed to `mxbui.example`),
`theme` (installation default, folder `web\themes\<name>\`, empty = original; the choice in Settings > Interface overrides it),
`update_url` (signed update description, default `https://github.com/dmkrtz/mxb-ui/releases/download/updates/update.json`, `off` = no update checks).

Installed updates: `%LOCALAPPDATA%\MXBikesHtmlUI\versions\<x.y.z>\` (core + `web\`; the game graphics and your own themes
are copied in from the installation), `versions\active.txt` names the one in use. Delete the folder to go back to the
installed version.

## Building your own interface

**Theme = folder** `web\themes\<name>\` with `theme.css` (appearance) and `dialogs\<dialog>.html` (structure, one file per dialog; missing ones are looked up along the `extends` chain in `theme.json`, finally in `original`).
The 132 original dialogs are generated 1:1 by the translator `tools\mnu2html.py` from the menu files of standalone + Steam (values only where both are identical;
otherwise the runtime value). Theme `original` = pixel-exact like the game; deviations only in other themes (e.g. `mxbui-original`). Placeholder `<mx-TYPE item="NAME" style="--x;--y;--w;--h">` (pixels 1600x900);
game elements without a placeholder appear at their game position, and differences between template and game end up in the log ("Template ...: game position differs by N px").
Guide: `web\themes\README.md`. Separation of concerns:
`widgets.js` only defines position, values and clicks, and attaches classes, `data-item`/`data-sprite` and the game values as CSS variables
(`--text1/2/3`, `--back`, `--bg1/2/3` = `var(--sprite-<name>, original PNG)`, `--round`, `--frame1/2/3`). `base.css` = technical basics,
`themes\original\theme.css` = complete original look (all values from the TGAs, sizes in `--u` = 1 px of the 1600x900 template).
Lists are drawn by a canvas using the colors from `--list-*`; the scrollbar is HTML. Preview of a recorded page with a theme:
`test\Render-Preview.ps1 -State live\set-3-state.json -Theme dark -Out screens\x.png`.

Source: `web\` in the repository. Afterwards run `build.ps1` (always ships the current `htmlui.ini`, incl. `update_url`) and `Deploy.ps1`.
Quick try-out without the game: open `web\index.html` in a browser (preview mode with sample data, `?exit` shows the quit dialog).

On every change, the game sends the complete state:

```json
{ "type":"state", "active":true, "page":"home/main_menu", "guide":"id_profiles", "toggleKey":"F9",
  "dialogs":[ { "h":1052672, "name":"main_menu", "visible":1, "modal":0, "blocked":0,
               "items":[ { "type":1, "name":"id_testing", "text":"Testing", "textid":"Testing",
                           "hidden":0, "disabled":0, "rect":[0,0.2778,0.2125,0.3222] } ] } ] }
```

Back to the game (`window.chrome.webview.postMessage`): `click`, `act` (all 12 types), `esc`, `enter`, `native` and others –
full description of all fields and actions: `MXBIKES-HTMLUI-DEVELOPER.md`, sections 4 and 5.
Before every action the plugin checks the same things as the original: dialog visible and not blocked, item present, visible, not disabled.
Enabling more pages: add them to `pages` in `htmlui.ini` (for page names see the Technical Reference (`MXBIKES-HTMLUI-DEVELOPER.md`), section 3).

## Architecture / technology (brief)

* Two CALLs in the frame function are redirected (UI input, UI drawing); the original bytes are verified and written back on exit.
* Rendering: Edge WebView2 in "Visual Hosting" mode, placed via DirectComposition as a transparent topmost layer on the game window.
  The game's 3D image remains visible behind it. Mouse input arrives via a window subclass, keys via the window/WebView.
* In HTML mode the game keeps drawing; only the replaced dialogs, mouse cursor, tooltip and guide box are hidden for the draw call (the 3D bike in the main menu is drawn by the UI itself).
* The game window is located at runtime (largest window of the game thread).

## Languages / texts

* Game texts come **live from the game**: the plugin reads the text table loaded by the game (active language from the
  profile, `ui\<language>.str` or `ui.pkz`) and sends it to the HTML; if the language is changed in the game, the HTML follows automatically.
  No language is hard-coded in the HTML; new language files from the game work without any changes.
* MXB-UI's own texts (its pages, popups, the welcome dialog, the settings pages of MXB-UI, MXB TrackTalk and MXB Runtime
  Fixes) come in the languages the MX Bikes community translates the game into: English, German, French, Spanish, Italian,
  Portuguese (Brazil), Russian, Finnish and Polish (`web\lang\<code>.json`). Which one: **Settings > Interface > MXB-UI
  language** - **Auto** (default) takes the game's language (Profile > Language: the language file by its name - `deutsch`,
  `German`, `de`, `de-DE`, `francais` ... - or a modded file with any other name by its words). The game in English = MXB-UI
  in English; a language without a pack: English; only a file that cannot be recognised at all: the Windows language. Quick chat messages stay as they are (they go to the chat).
* For developers: the English text is the key (`MXB.tr(text)`, templates with `{0}`); `tools\i18n.js` finds every own
  text (`scan`), lists what a language still needs (`todo <code>`) and checks the packs (`check`) - see
  `tools\i18n\TRANSLATING.md`. Game texts by ID: `<span data-str="settings"></span>`, `data-str-placeholder`,
  `data-str-title`; in JS `MXB.t("id")`.
* Tested: language in the profile set to German -> plugin sends `deutsch, 705 Texte`, settings show Eingabe/Grafik/Sonstiges/Zurueck/Fertig (German for Input/Graphics/Misc/Back/Done).

## Version resilience (standalone, Steam, future updates, dedicated)

* Addresses, call sites, global data, dialog offsets, language table: via byte patterns at runtime (`src\sigs.h`).
* API command numbers: shift per build determined from the code (Steam +2) + read self-test.
* Item structure fields (the only fixed offsets): verified per type against real data; if a type does not match, dialogs containing
  this type automatically stay in the original UI. Pointers are checked with `VirtualQuery` before reading.
* Dedicated server (`-dedicated`): the plugin stays passive.
* If a required pattern is missing: plugin passive, game runs normally, reason in the log. After an update, check:
  `test\offline_check.exe` (standalone file, Steam via a `test\memscan.exe` dump), then `test\Live-Test.ps1`.
* Limits: if PiBoSo fundamentally reworks the UI functions, a pattern has to be updated - but in that case the plugin prevents
  misbehavior instead of reacting incorrectly.

## Test status (2026-12-04, Steam version in the real game, test screen with real key presses)

| Check | Result |
|---|---|
| Update in the game: signed test update found, question, installed (0.35 s), core swapped while running (0.25 s), other plugins stay registered | ok |
| Development reload (`reload.req`) of a new build in the running game | ok (0.06 s) |
| On-screen keyboard: virtual Xbox pad, Profiles > Nickname (text reaches the game, Start confirms); German layout, dropdown search (browser) | ok |
| Menu with a virtual DualShock 4 (DirectInput, no XInput) | ok |
| Controller: binding rows on Settings > Input, test mode (Select), B to the tabs, tab "Plugins" | ok |
| Steam overlay (real Shift+Tab): layer hidden while open, back afterwards | ok |
| Version badge (real Ctrl+V): replaces the game's text on HTML pages, original while in the classic UI, wraps upwards | ok |
| Plugin versions in the badge: registration (MXBMRP3), `MXBUI_PLUGIN_INFO`, Windows version resource (test plugins) | ok |
| Live test (`test\Live-Test.ps1`) | 9/9 |
| **Not tested:** fallback to the previous core after a broken update (code in place), GitHub as update source, a real PS5 pad | open |

## Test status (2026-12-03, Steam version in the real game)

| Check | Result |
|---|---|
| Signature scan standalone (file) / Steam (memory dump), incl. API shift 0 / +2 | ok |
| Main menu live test (`test\Live-Test.ps1`) | 9/9 |
| Simulator (`test\simhost.exe`) | 16/16 |
| Switch tab (settings Input/Graphics/Misc) | ok, game shows the page |
| Checkbox (3D Grass), slider arrow (Antialiasing 0->1), spin (Filtering Trilinear->Bilinear) | ok |
| Open dropdown + select (Screen Ratio -> 4:3), paging arrow (track Assen -> Enduro, preview changes) | ok |
| Type into input field + Enter (profile name), filter field in server browser (list filters) | ok |
| List: select row (server browser), sort header; rendering in original look (canvas, game font, scrollbar) | ok |
| Radio with group (date format) | ok |
| Comparison original/HTML: settings, testing, bike selection, best times, server browser | Images `Tools\mxb-ui\test\live\ref-*`, `html-*` |
| **Not tested:** F9 on a real screen, fullscreen, standalone in-game, in-game menus (intentionally native) | open |

Test tools: `test\Live-Explore.ps1 -Pages <..> -Open <main-menu button> -Steps <ITEM | ITEM:B1 | ITEM:ROW0 | ITEM:HC0 | OPT:n | type:Text>`
(backs up and restores game and profile settings), state playback in the browser: `web\index.html?state=<state.json>`.
Note: with a disconnected RDP session, WebView2 only produces new frames after an input - relevant only for screenshots.
## Building

`Tools\mxb-ui\build.ps1` (MinGW g++ 16.2 from `Tools\mingw-winlibs`, statically linked) -> `dist\plugins\`.
Simulator: see the header of `test\simhost.cpp`; runs only in a desktop session (DWM), e.g. via a one-time scheduled task as the logged-on user.

## Game pages (in-game)

Enabled by default (`pages` in `htmlui.ini`): `home/*` (menus), `connection` (loading), `pit/*` (pit box `pit/time_trial`, garage `pit/setup`, settings `pit/settings`), `mtrack` (riding, dialog `testing_hud`; without controls there is no mouse cursor, all input goes to the game), `replay` (replay viewer), `gate_choose` (starting gate selection), `chat/*` (multiplayer pit box with chat), `mtrackm` (riding online). The first five were checked live on 2026-12-03 (Steam, testing mode). Not yet checked: game modes Straight Rhythm / Testday.

* 2D content drawn by the game itself (key displays, gearbox diagram, tire wear, telemetry bars) is captured by the plugin during drawing (area/quad/text, patterns `fill_rect`/`poly_draw`/`text_draw`) and sent as `draw` relative to the element; the HTML renders it as SVG/text. Real 3D views and runtime textures (track map) remain native; their areas are also left out in all dialogs beneath them.
* Lists as in the original (`FUN_1401ff770`): flag `+0x128` = background only as tall as the rows; columns with type bit 1 have no background.
* Sliders without a thumb sprite (replay timeline) = progress bar (`.progress`).
* When the game gives focus to an input field (e.g. chat), the HTML field automatically receives the keyboard.
* Privacy: the contents of input fields are not written to the log (only their length); `state.json` is now only written with `devtools=1` or in test mode.

## Troubleshooting

* **The old menus stay, no HTML interface:** look at `%LOCALAPPDATA%\MXBikesHtmlUI\htmlui.log`.
  * `CAUSE: Windows compatibility mode ... is set for mxbikes.exe` - the game runs in a compatibility mode such as
    "Windows 7" (the Holeshot launcher sets it, for example). The HTML interface cannot run in it (WebView2 refuses its display
    layer). Turn it off: right-click `mxbikes.exe` > Properties > Compatibility, also under "Change settings for all
    users". The game shows this as well: once per start, a message in its own error box in the main menu ("MXB-UI:
    Windows compatibility mode is on"; Close, Esc or Enter).
  * `Signature scan INCOMPLETE` - a game version the plugin does not know yet; the game runs normally with its own UI.
  * `WebView2Loader.dll missing` - copy the `plugins` folder from the download again.
* **`MXB-UI loading...` at the bottom left at game start:** the interface is still loading (first start, slow PC);
  it replaces the menu by itself. If the classic menu comes instead after about 20 s, look at the log.
* **Steam overlay or a notification under the menu:** the overlay hides the HTML layer while it is open; Steam's corner
  notifications cannot be detected and may stay under a shown HTML page.
* **Interface gone after Alt+Tab (borderless window):** since 0.9.10 the plugin attaches its layer again whenever the
  game window becomes active. If it still happens, send `htmlui.log` (lines "Game window activated" / "Layer attached
  again") and your graphics card; as a workaround switch to windowed mode and back, or restart the game.

## Online player view (TAB)

On a multiplayer track, **Tab** (keyboard, always) or **holding Menu / Options** (gamepad, 0.7 s; or the Xbox / PS button or
View / Create, page "Players" - Steam opens its overlay with the Xbox / PS button unless "Guide button focuses Steam" is off) opens a list of every rider of the session: avatar,
name and race number, bike, best lap, last lap, position and penalty - next to a map of the track with every rider's
position - in the look of the theme's tables (the game's list colours and table font, mapped by the theme). Up / down
(D-pad) chooses a rider, who is highlighted on the map. **Enter** (or the **@** button) closes the
view and opens the game's own chat line with `@#<race number> ` in front: type and send as usual - the game delivers
it to that rider only (PiBoSo: "@#7 Hello"; `@Name` works too). (Chat commands like `!kick` work for regular players
only when the server has polls enabled - then they start a poll.) With a gamepad, **A** opens the on-screen keyboard.
Private messages (lines starting with `@`) are shown in their own colour with the addressed rider as a tag.
Esc / B / Tab close it. Settings > Plugins > MXB-UI > **Players**: keys, map, avatars, size.

The data comes from the game's plugin interface (riders, classification, laps, track positions, centerline) and is
turned into JSON and drawn **only while the view is open** - closed, it costs nothing. Needs loader 4 (MXB-UI 0.10.0:
install once with the full installer; the self-update replaces only the core and says so). The map follows MXBMRP3's track map
(thomas4f, MIT): centerline from the track segments, positions relative to start / finish.

## Online Services (live server list, riders, avatars)

On by default (public) - switch it off or to anonymous in Settings > Plugins > **MXB-UI** > **Online** (also in the F8
window). The welcome dialog says so. Two parts, each with its own switch:

* **Share the server list:** when you open the server browser, the list the game gets from the master server (name,
  address, track, classes, players, event, weather, rules - only public server data) goes to
  [servers.mxb-mods.com](https://servers.mxb-mods.com), at most every 2 minutes. While you are on a server, its current
  number of players goes there too. Nothing is asked from any server: MXB-UI reads only what the game receives anyway.
* **Me as a player (Online Services):** while you are on a multiplayer server about once a minute - every 15 s while
  lap times change - and in the menus every 5 minutes: your Steam ID (the game GUID), your rider name and number, the
  server (address, name, track, session) and the event's rider list and timing that every player sees in the game: each
  rider's name, number, bike, category, race position, laps, last and best lap time, gaps and status. In return MXB-UI gets the Steam IDs of the other MXB-UI
  riders on your server who show themselves - their Steam avatars appear in the chat and the player view (the game itself
  gives no other riders' IDs). (MXB TrackTalk gets its voice room itself - Online Services play no part in it.)
  * **Public:** your name and Steam avatar appear on servers.mxb-mods.com and for other MXB-UI riders.
  * **Anonymous:** your Steam ID is not sent - only a random id of this installation, so you are counted once; no name,
    no ID is shown anywhere.
  * **Off:** nothing is sent.

The welcome dialog of a new installation offers the three (Public is preselected and says what it is for).

**Privacy:** nothing about your PC, no positions on the track (map coordinates), no chat. The service keeps the presence only in memory: it ends 3
minutes after the last message; public players keep only the time "last seen" for 24 hours. IP addresses are used only
for rate limits, never stored or shown. **Delete my data now** (page Online) removes everything about you at once and
switches Online Services off. Details and the interface: servers.mxb-mods.com.

## MXB TrackTalk - proximity voice (experimental)

A plugin of its own in the same download (`plugins\mxb_tracktalk.dlo` + `plugins\mxb_tracktalk_data\`; an MXB-UI update brings
it along once - a player who deletes it does not get it back): talk to the riders
near you on the same server - the closer, the louder, from their direction (3D sound). Settings > Plugins > **MXB TrackTalk**: on / off, volume, range, mute everyone, microphone (push to talk / voice activation / always on / off),
push-to-talk key (default P), microphone volume, voice activation level. While riding a **TrackTalk card** shows
state, range and push-to-talk (Auto / Always / Off; key I pins it, then + / - change the range) - with MXB-UI drawn in your
theme, without it by the plugin itself (`htmlui.ini plugin_huds=0` lets the plugin draw it). It also runs **without MXB-UI** (settings then in
`Documents\PiBoSo\MX Bikes\tracktalk\settings.ini`). The room is your server: TrackTalk asks servers.mxb-mods.com for it itself (with or without MXB-UI) with the server name,
track, your Steam ID and race number; the voice service shows its operator race number, name and Steam ID (abuse reports). Spectators do not talk. **Volume per rider:** TrackTalk settings > page **Riders** (also in the F8 window while riding) - one slider per rider with TrackTalk on your server, saved by rider name (`tracktalk\rider_volume.txt`). With MXB-UI the TAB player view has a **Mic** column: the microphone button (or M / the controller's X on the selected rider) mutes a rider for you - the same as 0 % on the Riders page. The voice range is 5-50 m (default 30 m). While you type in the chat or use an MXB-UI view, TrackTalk ignores its keys (no talking when you type "p"; with MXB-UI). The card key works only on the track. In the server browser a green microphone with a number shows how many riders use TrackTalk on a server (with MXB-UI and "Share the server list" on). TrackTalk finds the server's address itself (the busiest destination of the game's network packets) and sends it with the room request, so servers with the same name are told apart. The sound goes directly from rider to rider (WebRTC, encrypted); the voice service (voice.mxb-mods.com)
only introduces the riders of a server to each other. Riders without headphones may echo.

**TrackTalk privacy:**

* **What is sent, and when:** only while TrackTalk is on and you ride on a multiplayer server.
  * To servers.mxb-mods.com (only without Online Services, see above): the server name, the track, your Steam ID and race
    number, to get the room.
  * To voice.mxb-mods.com: your race number and rider name, and every few seconds a short status (TrackTalk version,
    microphone on/off, talking yes/no, push to talk / voice activation, range, number of working links, riders in range).
  * Never sent: your position, your PC, the chat, and never any sound.
* **Who sees it:** the operator of the voice service has a password-protected status page. It shows which riders (Steam ID,
  name, number) are in which server's room, and their status. This is for debugging only; there is no way to listen in.
* **Storage:** the voice service keeps all of it only in memory. It is gone when you leave the server or the service
  restarts, and its debug log keeps only the last 300 events (join / leave / link state). IP addresses are used only for
  rate limits.
* **Sound:** it is end-to-end encrypted (WebRTC, DTLS-SRTP), from rider to rider.
* **Your IP address:** the sound goes directly between the riders (peer to peer). So the riders in your voice room can see
  your internet IP address, as with most voice chats in games. If you do not want that, switch TrackTalk off. A relay
  that hides the addresses may come later.
  Addresses inside your home network (for example 192.168.x.x) never leave your PC: TrackTalk does not send them.
* **Your microphone:** it is only opened while TrackTalk is on and you are on a server, or while its settings page shows
  the level meter (that stays on your PC). "Listen only" never opens it.

## MXB-Mods in the main menu

The main menu shows mods from [mxb-mods.com](https://mxb-mods.com): **Trending** (most viewed in the last 7 days), **Popular** (all time) and **Newest**, five each with picture, category, rating and views. Click a mod to open its page in the Steam overlay (you stay in the game; without Steam it opens in your browser); **Browse mxb-mods.com** opens the whole site. It is made of the game's own elements, so it takes the look of your theme. It hides while a dialog is open, during the idle camera and while the side menu is open, and shows three mods while "Now playing" is visible. Off: Settings > Plugins > MXB-UI > **Features** > MXB-Mods.

**MXB-Mods browser:** a click on a mod (or Browse) opens mxb-mods.com in a browser inside the game: a toolbar in your theme (Back, < >, Reload, Home, the page and its address, Open in browser) and the site below it. Log in there like in any browser - the login stays. Downloads go without a "Save as" straight into `Documents\PiBoSo\MX Bikes\downloads` and show in a strip under the browser (progress, Cancel, Show in the folder). The browser opens only mxb-mods.com, the login pages of Discord / Google / Steam and the file hosts the download buttons lead to (MediaFire, Google Drive, MEGA, Dropbox, OneDrive, GitHub); other links open in your normal browser, pop-ups of those sites are dropped. Esc or Back closes it.

**Privacy:** MXB-UI asks mxb-mods.com for these lists (at most every 5 minutes, nothing about you is sent); the pictures load from mxb-mods.com.

## Optional modules

MXB-UI brings the 3D-menu features of the old UI as optional modules - all of them are **on** for a new player (or one
who never changed them), switch off what you do not need: Settings > Plugins > **MXB-UI** > Features. A player who never
chose a theme gets MXB-UI's own theme (mxbui-original), saved once as the choice; a chosen theme stays.

* **Camera:** every 3D menu (main menu, bike selection, viewer) has its own view, the camera glides between them
  (also across the game's two camera sets, without a jump). Smart camera in the bike selection: opening / changing a
  field swings to its part (helmet, goggles, gloves, boots, protection, jersey back, bike, number plate, tyres);
  helmet and goggles are circled slowly; after a few idle seconds back to the own view. Main menu: after N idle
  seconds the menu fades out and the camera circles the bike with close-ups (any input ends it). Start intro: the game
  starts black and the camera flies in. Profile editing: the camera looks at the jersey's back.
* **Sun and background:** height, direction and strength of the sun, menu background colour (the track keeps its own).
* **Rider:** the rider walks out of / into the picture; hide him in the menus (except the bike selection).
* **Music:** your own music files, YouTube or Spotify in the menus (Settings > Plugins > **MXB-UI** > Music, or F8 > Music):
  a start playlist at the game start, shuffle / repeat, pause on the track. At every new song a small **Now playing** note
  fades in bottom left for a few seconds; instead you can choose the box with the buttons (top right or bottom right) or
  switch the note off. The **settings bar** top right in the main menu shows the song while one is loaded: cover, title,
  artist, Previous / Play-Pause / Next and the volume (else a button with a music note starts the music); its gear opens
  MXB-UI's side menu (scene, music, chat ...). A theme change does not stop the music. If Spotify already plays on another device when the game starts, MXB-UI asks bottom left: **Take
  it over** (what played there comes back when you leave the game) or **Leave it**. YouTube plays privately: no sign-in,
  ad and tracking addresses are blocked.

### Setting up Spotify (once, about 2 minutes)

Spotify lets you start music from other programs only through a (free) Spotify app of your own - an app's developer can
unlock just a few accounts, so MXB-UI cannot bring one for everybody. Starting playback needs **Spotify Premium**.

1. In the game: Settings > Plugins > **MXB-UI** > Music, Source **Spotify** - the page shows these steps too. Press
   **Open developer.spotify.com** (or open <https://developer.spotify.com/dashboard> yourself) and sign in with your
   Spotify account.
2. **Create app**: any name and description (e.g. "MXB-UI"). **Redirect URI** - exactly
   `http://127.0.0.1:8765/api/spotify/callback`, then **Add**. Tick **Web API**, accept the terms, **Save**.
3. Open the app's **Settings**, copy the **Client ID** and paste it into the field **Client ID** on the Music page.
4. Press **Connect with Spotify** and allow the access in your browser. Done - your playlists appear in the list.

Your app stays yours: nothing goes through MXB-UI's servers, the sign-in (PKCE, no secret) and the access stay on your
PC (the token is encrypted for your Windows user). "Use another Spotify app" forgets the Client ID.

In a 3D menu press **F8**: the settings open over the scene, every change shows at once. Hotkeys as in the old UI:
Ctrl+Shift + arrows / + / - / Page Up / Page Down / wheel / R (camera), Ctrl+Alt + arrows / + / - (sun).
