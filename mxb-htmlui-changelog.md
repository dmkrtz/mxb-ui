# Changelog

All notable changes to MXB-UI, newest first, in three parts:

- **Plugin** - the mod in the game. Only these get a version number; the game installs them by itself (signed, with a pop-up in the main menu).
- **UI Editor** - the online editor (changes are live at once, nothing to install).
- **Website & documentation** - this site.

## UI Editor

### 2026-12-22
- **Theme options:** declare colour, number, choice and image options of your theme (Theme CSS tab), try values in the preview, export and import them with the theme; the options of the base theme are shown. Needs MXB-UI 1.2.19 or newer in the game.
- The engine's theme switches (`--text-fit`, `--content-fit`, `--unplaced`, `--anchor`, `--modal-widgets`) are drop-downs in Variables, also when the base theme does not set them.
- A plain theme import reads the theme's info, options and `preview.png`; the export notes say which MXB-UI version supports theme options and reload without a restart; a hidden preview picture no longer shows a broken image.

### 2026-12-16
- The README in an exported theme ZIP and the editor's guide name the right folder for themes (`plugins\mxb_htmlui_data\web	hemes`).

### 2026-12-14
- Layout per dialog: **automatic** (the theme's flex layout) or **free** (every element keeps its place and is moved by X / Y / W / H and dragging, like in the classic themes) - switch with "make free" / "back to automatic" under the dialog's name in the element list. See "Layout per dialog" in the editor guide.
- New bases **mxbui-original** and **mxbui-dark** (MXB-UI's themes since 1.0.89); projects on original-mxbui / dark-mxbui open on them.
- Layout themes (mxbui-original, mxbui-dark): the element list is a tree of the page's containers (title bar, body, bottom bar, panels, rows, columns) and their elements - everything selectable.
- Layout elements are moved by dragging them between their neighbours (a line shows where they land); the handles set width / height in template pixels.
- Element > Layout: width, height, fill the free room, margin, alignment - and for a container direction, gap, spread, alignment, padding, wrap.
- Window shape (toolbar "Window"): 16:9, 21:9, 32:9, 16:10, 4:3, 5:4 - see how a layout theme adapts (only for layout themes).
- New form "Typeface & adaptive layout" (Global styles): the game's real typeface, texts that fit their fields, the layout's spacing and panels.
- The theme variables of a base include its imported files (the dark palette of mxbui-dark, the improvements, the layout families).
- All recorded pages of the current version (popups, welcome, MXB-UI pages ...).

### 2026-12-09
- New modal page: "Welcome (new installation)".
- Calibration is in the Modals area and edited like every modal: elements selectable, the modal styles apply, the positions come from the system (here the game's layout) and are not moved.
- The left column scrolls as a whole ("Pages" and the area dropdown stay at the top) - long page lists no longer hide the element list.
- Settings > Plugins: only the page area (`mx_plugins_area`, "scripted") is edited, like Menus - the page is laid out inside it.
- The plugin's own pages sit in their areas: Menus and Plugins under Settings, Scene button, Plugin window and Now playing under Main menu.
- New modal pages: "Update available", "Report a problem" and "What is sent (report)" - with sample contents, styled like every modal.
- Settings > Menus shows the Updates section like in the game (installed version, "Up to date", Channel, Report a problem under the credits).
- Areas a script fills (the Menus / Plugins page area, plugin window, footer) are listed as "scripted" instead of "bitmap".
- "Text position (own fonts)": texts can be put at the top, in the middle or at the bottom of their element (plain CSS, any font).
- After an update of the editor the pages always load in their new version (before, the server could hand out the previous one for a while).
- New form "Text position (own fonts)" (Styles): put every text in the middle of its element - measured from the font, for any font you choose - and keep button texts away from the edge.

### 2026-12-08
- Test mode: the theme's mouse pointer is the browser's own pointer now (moves smoothly; before, a drawn pointer followed the mouse a little behind).
- "Mouse pointer & menu sounds": clearer form - a list for pointer and shadow (like the theme, MXB-UI pointer, game pointer, no shadow, own picture with a preview).
- Test mode plays MXB-UI's own menu sounds for themes that use them.
- The test mode shows the theme's mouse pointer, like in the game.
- New form "Mouse pointer & menu sounds" (Styles): pointer picture (game graphics or your own images), shadow, size, "MXB-UI pointer" / "Game pointer", menu sounds (game / MXB-UI / off).
- Settings - idd_mxbui_options (Menus): only the panel and the page's area (`mx_menus_area`) are edited; the page is laid out inside it like in the game.
- Test mode: every "Settings" button leads to the settings; the pit's settings are the same pages (no separate "Pit settings" area).
- "Corrupted Paints" is in the modals.
- Big areas show their pages in groups (Main, Results, Chat, Garage, Admin, Gate); clearer page names (Pit frame, Garage frame, Gate selection ...).
- Every dialog of the game now has a page (126 of 128 - only the standalone license login is missing): confirmations, overwrite questions, garage tabs, all result views, server info, password, polls, error messages, Straight Rhythm and Testing Day. Built from the game's own menu files where there was no recording.
- Pages sorted into the areas where they belong (garage, admin, gate and bike info in "Multiplayer pit", photo in "Pit box"); test mode clicks lead into and out of the new dialogs.
- New page: "Share Setup" (multiplayer pit, from the chat's client list).
- New page: pit box > Photo.
- Multiplayer garage pages: the garage itself, Save As, Copy, Shared, Export and the bike info - recorded in a hosted session, with the pit picture behind.
- New sample pages for the quick chat designs Center cross and Floating.
- New toolbar choice "Input": see the pages with the prompts of the mouse (none), the keyboard, an Xbox, PlayStation 5 or PlayStation 4 controller.
- Pit pages (offline pit box, multiplayer pit, admin setup) show the bike at the track behind them, the gate selection the starting gate - like in the game, instead of the main menu picture.
- Multiplayer pit: new pages Results, Track Info, Admin (race setup) and Gate Selection; the pit frame and Event Info no longer show the chat on top of them.
- All input prompts have one size everywhere (menus, player view, quick chat, on-screen keyboard; themes: --prompt-size). White icons (D-pad, shoulder buttons, View / Menu, keys) stay readable on light panels. The player view's corner hint says what it does ("Show / hide"). Comes into the game with the next plugin version.
- Keyboard hints use proper key caps (Esc, Enter, Tab, PgUp / PgDn, arrow keys - "Input Prompts" by Kenney), dark on light themes, white on dark ones. Comes into the game with the next plugin version.
- Online player view page: Enter and the @ button show what happens in the game (the chat opens with "@#<race number>" typed in) instead of closing the view.
- The player view uses the theme's table font from the start (before: only after another page had loaded it).

## Website & documentation

### 2026-12-26
- The documents describe Stable 1.2.30: the design engine and the theme checks (`web/themes/README.md`), theme options, plugin API 4 and 5 (`MXBIKES-HTMLUI-PLUGINS.md`), mouse ownership and the render path in the developer reference, the crash window and report diagnostics, the report service (contact, mailbox, admin dashboard).

### 2026-12-18 (2)
- New document **Plugin updates for authors** (`PLUGIN-UPDATES-FOR-AUTHORS.md`, update pages per plugin and a guide for third-party plugin authors) and the draft **MXB-Mods update service** (`MXBMODS-UPDATE-SERVICE-SPEC.md`).

### 2026-12-18
- New page **Plugin update tool**: makes the `<plugin>.update` file and the signed or unsigned description of a release in the browser (nothing is uploaded); the Plugin API document starts the update chapter with the easy way (no GitHub, no key, no code), the signed way and the restart rules.

### 2026-12-16 (3)
- Texts checked against the code: TrackTalk's installer text, the Privacy & Safety page and the guide now say that STUN is contacted only with "Direct connections" on and that the voice service writes anonymous relay usage sums (numbers only) to disk; the status line lists all its fields; the channel list is called "Standard" like in the game.

### 2026-12-16 (2)
- All documents describe the Stable release 1.1.3 with MXB TrackTalk 1.0.28 (relay by default, "Direct connections" setting, connection quality, noise guard) and MXB Runtime Fixes 1.0.10: the "Preview" notes for 1.1.3 and TrackTalk 1.0.28 are gone, the downloads are the Stable release 1.1.3, and the release text names what is new in 1.1.3.

### 2026-12-16
- All documents brought to the state of the code of that day: MXB-UI 1.1.3 (Preview; Stable 1.1.2), MXB TrackTalk 1.0.28 (Preview; Stable 1.0.27) with relay by default, connection quality and noise guard, MXB Runtime Fixes 1.0.10, the per-plugin update channel ("Plugin Updates"), the channel choice in the welcome window, and what a Stable (ZIP, setup, SDK) and a Preview (plugin ZIP only) release contain. Removed statements that were no longer true ("no relay yet", "a relay is planned").
- The website: the "MX" mark in the header is gone; the Download button is now two buttons - **Installer** (`MXB-UI-Setup.exe`) and **ZIP** - in the header, the mobile menu and on the start page; the start page names the Stable version of the downloads and the newer Preview.

### 2026-12-11 (2)
- The website, the UI editor and the downloads are now on GitHub: https://dmkrtz.github.io/mxb-ui/ (downloads: the newest release of dmkrtz/mxb-ui).

### 2026-12-11
- New page **MXB TrackTalk: Proximity Voice & API**: how the voice chat works (positions from the game, rooms, peer to peer, ranges, hitches, talking modes, hot-swap updates) and how other plugins read its state with `TrackTalk_State` - C++ examples, the JSON, drawing ranges on a map, the header.

### 2026-12-10 (2)
- Phones: the site fits the screen (nothing sticks out to the right any more), the menu is one row you can swipe, the contents of a page fold away behind "Contents", and the download is the first thing on the start page (big button).
- The menu link to the editor itself is called "Open Editor" (the guide is "UI Editor").
- User Guide: TrackTalk volume per rider, keys while typing, riders in the server browser, home network addresses stay private.
### 2026-12-10
- User Guide: MXB TrackTalk section with a privacy part (what is sent and when, who sees it, storage, encrypted sound, when the microphone is open).
### 2026-12-09
- The download holds only the `plugins` folder - copy it into your MX Bikes folder, done (no installer any more). It is always the newest release. The plugin SDK is its own download (`mxb-ui-sdk.zip`).
- New page: [Problem reports](reports/) - the reports sent from the game ("Report a problem"), anonymized, newest first, with their log.

### 2026-12-08
- New name everywhere: **MXB-UI - The MX Bikes UI total overhaul mod** (was "MX Bikes HTML-UI").
- The changelog is split into Plugin, UI Editor and Website & documentation.

## Plugin

### 1.2.31 - 2026-12-29

- **Recovery at startup.** MXB-UI retries an unresponsive WebView. After two recorded early UI faults on the same version, the next start uses the original theme and window composition for that session.
- With three qualifying startup faults, classic menus open first. F9 switches back to HTML. The count comes from the pending report for the same version and only covers core or loader faults within 60 seconds.
- **Menus and graphics.** The renderer checks OpenGL functions and incomplete textures and falls back to window composition after repeated capture failures. Invalid slider values, damaged list entries and callbacks from an old page are ignored.
- **Updates and exit.** Loader 10 stops forwarding messages before the old core closes its log. Restart the game to load it. Steam restarts use the Steam client. If the restart helper cannot start, the game stays open.
- **Plugin conflicts.** When both plugins are present, the update restart can offer to disable the verified xAmped MXBFix 0.1.8 by renaming its file. The choice is reversible and also disables its reports and trainer repair.
- **Optional memory alerts.** With Runtime Fixes 1.0.16, open Settings > Plugins > MXB Runtime Fixes > Stability. Alerts use the active theme and language and wait until you are in a menu or the pits. Turning them off leaves the crash guards active.
- **Crash reports.** Reports distinguish the faulting module from other modules on the stack and include the loader version, WebView rebuild count and last UI event category without the input value.

### 1.2.30 - 2026-12-26
MXB TrackTalk 1.0.31 and MXB Runtime Fixes 1.0.15 come with this release (the setup installs them as options). This **Stable** release covers everything since Stable 1.2.4 (the previews 1.2.5 to 1.2.29, each with its own entry below, and 1.2.30). The loader goes to **9** (installed with the update; MX Bikes has to be restarted once for the new loader).

#### New since Stable 1.2.4
- **Plugin API 4 and 5** (for plugin authors, details below): plugins can open the plugin window (F8) themselves, learn when it opens or closes, ask whether MXB-UI has taken keyboard or controller, and read the key that opens the window (API 4); put their own buttons into the bar at the top right of the main menu and point the menu camera at something in the 3D scene (API 5). Without such a plugin the main menu looks as before.
- **Theme options:** a theme can offer the player a few choices (colours, a corner radius, a choice list, the pictures of its tiles) in **Settings > Menus > Customize ...**; themes copied, installed or changed while the game runs are picked up without a restart.
- **Reports work both ways:** a bell in the main menu and **My Reports** (your reports and the public list, with "Fixed in" and the developers' replies), a private contact (name and GUID, Discord name; never part of the public issue), release notes that name the reports they fix, and report diagnostics for a small or misplaced game picture (window and monitor sizes, DPI, replacement OpenGL, compatibility flags).
- **The crash window** got a new layout, can also report a crash of the game alone, and points to MXB Runtime Fixes when the crash is one it fixes, with an install guide (details below).
- **Updates for plugins without GitHub, key or code:** a text file `<plugin>.update` next to the plugin is read like a signed description; the new browser page **Plugin update tool** makes it. Such an update is shown as "Not signed" and held to the host it came from first.
- **Translations complete in all 8 languages** (crash report, Runtime Fixes, update guide, Heading, plugin updates, theme options, the badge on a plugin card).
- **Replacement OpenGL (Dirtworks RTX, Graphics Overhaul RTX):** the picture no longer shrinks into the bottom-left corner in menus over the track, the menu sun and background colour are left alone, the scene module is off while such an `opengl32.dll` is loaded, and the crash while a track loads (heap corruption in the DirectInput device scan) is fixed.
- **Menu camera:** quick again (0.5 s between menus, 0.7 s to a part and back, no swing past the target; the move waits while the game is busy); the wheel over the plugin window no longer zooms it; leaving the bike selection no longer keeps the camera on a part.
- **Top-right bar:** one line-art icon set (32 grid, 2.2 stroke, round ends) for all tiles, the media buttons and plugin buttons; the media buttons are a little bolder, the mute cross is bigger.
- **MXB-Mods browser:** only the download pages of MediaFire, Google Drive, MEGA, Dropbox, OneDrive and GitHub open in the game's window; a sign-in page of those hosts opens in the default browser, so no password is typed into the game.
- **Faster:** the in-frame capture asks Windows 11 for every picture (`MinUpdateInterval` 0, 3 buffers in the frame pool) instead of at most one about every 16 ms; the page's real frame rate can be logged (see "Server and tools").

#### For theme authors
- **Design engine** (`web/themeenv.js`; `original` and `original-html` ignore it, they stay exactly like the game; every window shape is handled, a theme never assumes 16:9):
  - **Runtime values as CSS variables** on `:root`: `--win-w`, `--win-h`, `--win-ratio`, `--stage-w`, `--stage-h`, `--stage-ratio`, `--mx-w`, `--ui-scale` (next to `--u`), and the attributes `data-shape` (`narrow`, `standard`, `wide`, `ultrawide`) and `data-orient` on `<html>`.
  - **`data-role` / `data-state` / `data-slot`** on every game item and on the three regions (head, body, foot) of a page of the fluid themes, so CSS can select a button that is off, a focused tab, a list ...
  - **Cascade layers** `mxl.engine`, `mxl.theme`, `mxl.user`: soft defaults that a derived theme or the player's options override without `!important`.
  - **Content fit** (`--content-fit`): `stretch` (default, the original dialogs 1:1), `fit` (the height of the content), `fill` (fills the row, content spread evenly), a number (template pixels) or a length (`60vh`); per theme, per page or per panel (`data-fit`). `fit` never applies to panels whose content cannot tell its height (lists, scroll areas, items pinned to a corner); `mxbui-original` keeps the race info panels and the garage at full height.
  - **Anchor** (`--anchor: block`): a dialog of the 16:9 stage is anchored as ONE block (to the top or bottom edge only when all of it lies in one band) instead of top and bottom parts moving separately; the confirmation card is no page header any more (4:3: the card stayed at the top).
  - **Modal widgets** (`--modal-widgets: keep`): the main menu's widgets (MXB-UI bar, MXB-Mods row, Scene button) stay, dimmed with the page, while a modal is open; `mxbui-original` and `mxbui-dark` use it.
  - **`--unplaced: hide`** hides game items that have no placeholder; bars (`.mxl-head`, `.mxl-foot`) without content are not drawn in the MXB-UI themes; list tokens `--list-zebra` and `--list-line`; `--text-fit: on` (labels fit their fields).
  - **Theme options** (`"options"` in `theme.json`: colour, number, choice, image) with their safety rules; the CSS variables reach the theme in the layer `mxl.user`; the texts are translatable.
  - Themes are picked up without a restart: the web cache is emptied on every page load, a stale `theme.flat.css` is ignored, the active theme's files are watched.
  - All of it is documented in `web/themes/README.md` ("Design engine", "Theme options").
- **Checks and pictures of a theme:**
  - `npm run theme:check` (`tools/theme-check.js`): measures `mxbui-original` and `mxbui-dark` in three window shapes (16:9, 4:3, 21:9) in the theme's own panel mode plus `fill` and `--anchor: block`, with the pages that have a modal, and the theme options test (`tools/theme-options-test.js`): items without a placeholder, bars without content, clipped texts, items outside the window or their panel; exit code 1 on a finding. `theme:check:quick` is 16:9 only.
  - `npm run theme:preview` / `tools/theme-shots.js <theme> <out>`: every recorded state of the UI as a PNG (Edge headless via playwright-core, time fixed and settled); `--size WxH` for another window shape, `--css <rules>` tries a switch without editing the theme (for example `:root:root{--content-fit:fill}`), `--check` measures.
  - `npm run theme:diff` / `tools/theme-diff.js <dirA> <dirB>`: pixel comparison of two shot folders (prints the region of the differences, `--out` writes diff pictures, `--ignore` skips pages with late content) - it keeps the original themes pixel-identical.
  - The layout checks (`tools/layout-check`: ratios, overlaps, modals) stay as the checks for every window shape.
- **UI Editor:** theme options (declare them, try values in the preview, export / import with the theme ZIP; inherited options of the base theme are shown), the engine's switches (`--text-fit`, `--content-fit`, `--unplaced`, `--anchor`, `--modal-widgets`) as drop-downs in Variables, a plain theme import reads `theme.json` (info, options) and `preview.png`, notes on which MXB-UI version supports theme options and reload without a restart, and a hidden preview picture no longer shows a broken image.
- **List rows of themes with their own row size** (`--list-row-scale`): the header is centred in its band, rows are whole pixels (all lines and zebra rows the same height), the sort triangle is as big as the header text; the original themes are pixel-identical.
- Open dropdown lists in `mxbui-original` / `mxbui-dark` are opaque.

#### For plugin authors
- **Plugin API 4** (loader 7): `OpenWindow` / `CloseWindow` (also on the track, in the replay and with the interface hidden), `GetWindowState` (open, docked or floating, whose page), the window event, `GetInputCapture` (`MXBUI_CAPTURE_KEYS` / `MXBUI_CAPTURE_PAD`: ignore your own keys or pad while MXB-UI has them), `GetSettingsKey` (the key that opens the window, for hints instead of a fixed "F8"). `OpenWindow` wakes a frozen page (interface hidden) and does nothing in the menus while hidden.
- **Plugin API 5** (loader 8): `SetMenuButton` (up to 4 line-art buttons per plugin in the main menu's top bar, a `menubar` event on a press, changed in place so the controller focus stays on the pressed button) and `SetSceneFocus` (x / y / z in game metres, radius, height, distance).
  - The menu camera swings in, circles the point slowly and blurs what is nearer and farther (lens blur by distance, rider and bike with their outlines); the point wanders steadily to the middle on the way in; it shows the whole thing (radius / height) in the free part of the picture beside the menu, the plugin window, the MXB-Mods strip and the bar.
  - It comes as close as a plugin asks, down to **0.2 m**, looks down at a steeper angle (22 to 26 degrees) so a close distance stays possible, and is turned and zoomed by hand (drag, wheel, right stick). Since 1.2.30 it uses the **exact menu camera model with no limit on the orbit distance** (the correction stays in world metres; a large miss of the point is walked in step by step and logged).
  - The way back starts and ends softly (1.4 s). A question in front of the main menu ends it, a second press, a pop-up or another menu brings the camera back to your own view, and closing the game window while it moves keeps the profile's camera. Scrolling a list in the plugin window while it circles no longer zooms it (the whole window counts as the interface for the mouse).
- **`GetWindowState` gives the window's rectangle** (`x`, `y`, `w`, `h`; loader 9) so a plugin can attach its own preview to the window and follow it; `MXBUI_WindowState` carries its own `size`, so older plugins keep working. `MXBUI_Load` asks for the version of your header; use only what `api->version` allows (3, 4, 5).
- **Updates without GitHub, key or code:** `<plugin>.update` next to the `.dlo`, an unsigned description (no `"key"`), `"file"` may be a whole https address, the signature may be the description's last member `"sig"`; "Not signed: <plugin> (source: <host>)", the first host is pinned ("update source changed - update blocked"), the SHA-256 must match the ZIP, the files and ids of MXB TrackTalk, MXB Runtime Fixes and MXB FPV Drone are reserved, hand-written descriptions work (spaces, line breaks, BOM ignored). Signed plugins work as before. Details: `documentation/PLUGIN-UPDATES-FOR-AUTHORS.md` and the update chapter of `documentation/MXBIKES-HTMLUI-PLUGINS.md`; `documentation/MXBMODS-UPDATE-SERVICE-SPEC.md` is a draft for a later third way (not built).
- **Languages:** a plugin translates its own texts (`lang\<code>.json` or `lang` in the description, the English text is the key); MXB-UI sends `{"type":"lang","code":"de"}`. The plugin API reference matches the header (meter, pad bind, structs, `MXBUI_Load`, `UserDir`, events).

#### Crash window and reports
- **Crash window:** laid out through the theme's popup system (title, the sentence about the crash, wide **Download MXB Runtime Fixes** button with its caption, separator, "Send an anonymous crash report?", a fold "View report details", one button bar); all buttons identical in every theme, the height follows the content. A crash of **the game alone** (or of other plugins) can be reported too: it is always asked, never sent by itself, and the text says MXB-UI was not involved. When the crash is a known pattern that MXB Runtime Fixes fixes (joining a server #18, a texture without pixels #20, an unknown tyre type #30, leaving or cancelling a server join #33; the Steam and the standalone build of beta21g), the window says so; "Download" closes the question, opens the release page and shows a short install guide (download, install, restart the game); when the fix is installed but switched off it says where to switch it on. Another game build shows no hint.
- **Report diagnostics (1.2.5 to 1.2.14):** the log gets the window rectangle, client area, monitor and work area, screen mode, DPI and DPI awareness and every viewport the game used in a frame whenever the drawable size changes or the main viewport differs from the window (and the viewport and scissor left at the end of a frame); the screen's saved and largest modes and a display mode changed by a fullscreen game; windows and monitors as a DPI-aware program sees them (also a game that is told smaller sizes than the screen has), the graphics card, the compatibility flags Windows applies to the exe (user, all users, in effect), the foreground window and the pointer flags; a replacement OpenGL (for Dirtworks also its picture sizes and newest log lines, again when the report window opens); the report names the page of the screenshot when it differs from the sending page; `hw_pointer` in `htmlui.ini` chooses who draws the mouse pointer.
- **My Reports and the mailbox:** the mailbox is a random key made on your PC with the first report (the service keeps only its hash); the plugin asks the service in a thread of its own at the start and then every 30 minutes while a report of yours is open; the bell shows how many answers are unread; a tick box switches the look-up off. The pop-up parts got `tabs`, `heading` and `late` inputs for it.
- **Release notes name the reports they fix** ("Fixed issues: #12, #15"): the update window lists them and marks your own reports; a workflow (`.github/workflows/fixed-issues.yml`) comments "Fixed in v<version>" when a release is published (a Stable release also closes the issues), and the build checks the line with `tools\Check-FixedIssues.ps1`.

#### Changed in 1.2.30
- **Mouse pointer in borderless / fullscreen is drawn into every game frame by the plugin** (it was part of the page's picture and moved only 16 to 50 times a second). In a window with a title bar the hardware pointer is used as before (`hw_pointer`: 0 the page draws it, 1 default, 2 Windows' pointer always).
- **Plugin API:** `GetWindowState` also gives the plugin window's rectangle (loader 9, see above).
- A scroll fix for the plugin window (F8) while the menu camera circles a plugin's point, and the plugin focus keeps the exact menu camera model with no limit on the orbit distance.
- **F8 mouse ownership (1.2.23):** the floating plugin window (F8) and HUD cards keep mouse clicks, slider drags and wheel input from also reaching the game's camera and replay controls through DirectInput; a mouse gesture keeps its original owner across panel edges, closing the window or changing focus while pressed does not hand a held click to the game, and old buffered clicks are discarded after the window closes (`src/mouse_ownership.h`, tested against the real DirectInput mouse hook and the PEEK queue).
- Ending the game or replacing the core waits 2 s at most for a running update check (it was up to 15 s).
- Code and documentation tidied up: unused C++ and JavaScript helpers removed, docs reconciled with the code (module settings keys, module defaults, plugin API reference, mouse ownership in `DEVELOPER.md`, `ANALYSIS.md` marked as a snapshot).

#### Fixed since Stable 1.2.4
- **Crashes:** after changing the track in Testing and starting (issue #34: the rider hook used a remembered menu rider the game had freed; it is now used only when seen in the current or the previous frame); the report's screenshot running out of memory (issue #24; an exception there means no screenshot); the heap corruption in `dimouse::hookGameDevices` while a track loads with a replacement OpenGL (the device scan is skipped then).
- **Spotify:** connecting works again (the sign-in link was cut off at `&st`; web links are handed whole to the Windows shell) and playback continues after a pause (play and the volume slider name the MX Bikes player and fall back to transferring playback to it).
- **Replacement OpenGL:** the picture no longer shrinks into the bottom-left corner (viewport, scissor box and draw buffer are set back by explicit calls); the main menu is lit right (scene module off), the sun and the menu background colour are left alone.
- **Hide Rider** hides the rider completely from the first frame (his area is kept from the last start, bones found in 1.1 s instead of 2.1 s); open dropdown lists in the MXB-UI themes are opaque; list rows and headers of themes with their own row size are pixel-exact.
- **Right stick / held pad directions no longer scroll menus endlessly** when the release message is lost (a heartbeat watchdog stops them).
- The badge on a plugin card (e.g. MIC OFF) is translated in every language; Heading is named after the game's own term in German (Blickrichtung), Italian (Direzione), Portuguese (Olhar para os Lados) and Finnish (Suunta); French, Spanish and Russian stay English.
- Closing the game window while the menu camera moves by itself (idle showcase) no longer saves that view; leaving the bike selection while the camera is on a part of the bike or rider no longer keeps the menu at that part.

#### Server and tools
- **Report worker admin dashboard** (`services/report-worker`, `https://reports.mxb-mods.com/admin`, password = the secret `ADMIN_TOKEN`; only in the worker, nothing of it is in the game): a themed dashboard with a KPI strip, a 14-day chart of reports and reads (reports from GitHub before the counters existed are counted too), a report table with tabs, search, filters, sort and paging, category icons, copyable private contact (revealed on request), an Inbox with two columns and tabs Overview / Crash log / Discussion, a detail panel (description, environment, crash details with the fault location and stack offsets next to the module, the game screenshot, the GitHub comments), a **reply box** (a public GitHub comment), open / close (done or not planned), the single label `game-related` set by hand (no automatic crash labels), an Analytics page and an Event log (reports, admin logins, failures; filters). GitHub reads are never cached (replies show at once), wrong passwords are limited to 10 an hour per sender, the page is never cached or indexed. Also in the worker: the mailbox endpoints (`POST /mine`, `GET /public`) and `GET /contact/<issue>`; `node test.mjs` covers contact, admin token, mailbox hash, replies filter and public list.
- **Plugin update tool** (`tools/update-tool`, the website page `update-tool.html`): in the browser, nothing uploaded; makes `<plugin>.update` and the description of a release (id, name, files, hot files, addresses, version, notes), calculates the ZIP's SHA-256 and size, can make a signing key pair and sign the description (signature inside as `"sig"`), and checks the same limits as the game (ZIP up to 64 MB, 16 files, https addresses, Preview on the same host as Stable).
- **Performance work:** the render path (1.2.1, in 1.2.4) stays; the in-frame capture takes every picture (above); `ui_fps_limit` in `htmlui.ini` (default 1 = Chromium's 60 fps limit stays; 0 lifts it, measured: the page then spins at thousands of frames a second without a visible gain, so only for tests); `perf=1` also logs the page's real frame rate every 5 s ("ui frames: n in ms = fps, worst gap").
- **Release and test tools:** `tools/Release-Preview.ps1` (build, package, release, update channel and check of a Preview in one step; keeps `update-preview.json` in the site's download folder), `tools/Publish-Site.ps1` publishes only MXB-UI and the website (plugins publish to their own repositories), the build workflow checks the "Fixed issues" line, the test tool Live-Explore addresses only the game of its own edition (by path / PID), new tests for the DirectInput mouse ownership, the plugin API 4 and the update window.

Fixed issues: #21, #22, #23, #24, #25, #26, #29, #31, #34

### 1.2.29 - 2026-12-25 - Preview
MXB TrackTalk 1.0.30 and MXB Runtime Fixes 1.0.13 are unchanged. This Preview covers everything since Preview 1.2.24 (1.2.25 to 1.2.29); every version has its own entry below.

#### What is new since 1.2.24
- **Replacement OpenGL (Dirtworks RTX, Graphics Overhaul RTX):** MXB-UI no longer touches the game's sun or the menu background colour, the scene module is switched off while such an `opengl32.dll` is loaded (the main menu was lit wrongly), and the crash while a track loads (heap corruption in the DirectInput device scan) is fixed.
- **Menu camera and mouse:** the mouse wheel over the plugin window no longer zooms the menu camera (the whole window counts as UI for the mouse); a menu change while the camera is on a part no longer leaves the new menu at that close-up.
- **Top-right bar:** one line-art icon set for all tiles, media buttons and plugin buttons; the media buttons are a little bolder, the mute cross is bigger.
- **Controller:** stick scrolling and held directions stop when the release message is lost (confirmed on the pad).
- **Code, documentation and the UI Editor** were tidied up: theme options and theme-reload notes in the editor, the plugin API reference matches the header.

#### Fixed
- **Right stick / held pad directions no longer scroll menus endlessly** when the release message is lost (a watchdog stops them).

#### Changed
- Code, documentation and the theme editor tidied up (theme options in the editor, plugin API reference matches the header).

### 1.2.28 - 2026-12-25 - Preview
MXB TrackTalk 1.0.30 and MXB Runtime Fixes 1.0.11 are unchanged.

#### Fixed
- **Crash while a track loads with a replacement OpenGL (Dirtworks RTX): heap corruption (0xC0000374) in `dimouse::hookGameDevices`.** The search for the game's own DirectInput devices (needed behind the Steam overlay) runs every 3 seconds and asks every object it finds in the game's data whether it is a device (`QueryInterface`). After a track load the game's data can hold pointers to devices that were freed; the call then counted a reference inside freed memory. The search is skipped when a replacement OpenGL is loaded (its mod has its own input handling).

### 1.2.27 - 2026-12-25 - Preview
MXB TrackTalk 1.0.30 and MXB Runtime Fixes 1.0.11 are unchanged.

#### Fixed
- **With a replacement OpenGL (Dirtworks RTX) the main menu was lit wrongly.** The scene module (menu sun and background colour) wrote into the game's menu scene and broke the lighting there (tested: scene alone on = wrong light; camera and rider alone are fine). The scene module is now off for the run when such an `opengl32.dll` is loaded (`config.ini` stays as it is, `[modules] replacement_ok=1` keeps it on). Camera, rider and the rest of the interface stay as they are.

### 1.2.26 - 2026-12-25 - Preview
MXB TrackTalk 1.0.30 and MXB Runtime Fixes 1.0.11 are unchanged.

#### Fixed
- **With a replacement OpenGL (Dirtworks RTX, Graphics Overhaul RTX) MXB-UI no longer touches the game's sun or the menu background colour.** The main menu's own sun (and the menu background colouring) is written into the game's light data; a replacement OpenGL lights its whole picture from that sun, so the sun stayed wrong after leaving a menu (it only came back after switching between Testing and the main menu) and presets turned to night (reported with Graphics Overhaul RTX). The sun and background colour are now left alone as soon as a replacement `opengl32.dll` is detected; without one nothing changes. Not yet checked on the reporter's setup.

### 1.2.25 - 2026-12-24 - Preview
MXB TrackTalk 1.0.30 and MXB Runtime Fixes 1.0.11 are unchanged.

#### Fixed
- Scrolling a list in the plugin window (F8) while the menu camera circles a plugin's point (the drone button) no longer zooms the camera: the whole window, not only its items, now counts as the interface for the mouse.

### 1.2.24 - 2026-12-22 - Preview
MXB TrackTalk 1.0.30 and MXB Runtime Fixes 1.0.11 are unchanged. The loader goes to 8 (installed with the update).

#### New
- **Plugin API 5:** plugins can put their own buttons into the bar at the top right of the main menu, next to music, reports and settings (up to 4 per plugin), and can point the menu camera at something in the 3D scene: it swings in, circles it slowly and blurs what is nearer and farther, in the part of the picture that the menu and the plugin window leave free. You can turn it by dragging and zoom with the wheel. A second press, a pop-up or another menu brings the camera back to your own view. Needs the new loader (installed with the update). Details: `documentation/MXBIKES-HTMLUI-PLUGINS.md`.
- The next test version of MXB FPV Drone uses it: a drone button in the main menu shows your drone up close. Without such a plugin the main menu looks as before.

#### Fixed
- Closing the game window while the menu camera moves by itself (idle showcase) no longer saves that view: the main menu starts from your own camera view again.
- Leaving the bike selection while the camera is on a part of the bike or rider (for example the helmet), or on its way back from it: the main menu shows its own camera view again instead of staying close to that part.

Fixed issues: none

### 1.2.23 - 2026-12-21 - Preview
- Floating plugin settings (F8) and HUD cards now keep mouse clicks, slider drags and wheel input from also reaching the native game camera/replay controls through DirectInput.
- Mouse gestures keep their original owner across panel edges; closing the window or changing focus/capture while pressed does not hand a held UI click to the game. Old buffered clicks are discarded after the window closes.
- Added regression coverage for ownership, release ordering, immediate/buffered DirectInput reads and PEEK queue progress. The separate FPV Follow close-up remains under investigation; flight tuning is not changed by this UI fix.

### 1.2.22 - 2026-12-19 - Preview
MXB TrackTalk 1.0.30 and MXB Runtime Fixes 1.0.11 are unchanged; the loader stays at 7.

#### Fixed
- Themes copied, installed or changed while the game runs are picked up without a restart: the web cache is emptied on every page load, a stale `theme.flat.css` (older than the theme's CSS files) is ignored, the active theme's files are watched and the page reloads itself when they change.

Fixed issues: none

### 1.2.21 - 2026-12-19 - Preview
MXB TrackTalk 1.0.30 and MXB Runtime Fixes 1.0.11 are unchanged; the loader stays at 7.

#### Fixed
- Themes with their own list row size (--list-row-scale): the table header is centred in its band, the rows are whole pixels so all lines and zebra rows are the same height, and the sort triangle is as big as the header text. The original themes are pixel-identical.

Fixed issues: none

### 1.2.20 - 2026-12-19 - Preview
MXB TrackTalk 1.0.30 and MXB Runtime Fixes 1.0.11 are unchanged. The loader goes to 7 (installed with the update).

#### New
- **Plugin API 4:** plugins can open the plugin window themselves (also on the track), learn when it opens or closes, ask whether MXB-UI has taken keyboard or controller for its own interface, and read the key that opens the window. Needs the new loader (installed with the update). Details: `documentation/MXBIKES-HTMLUI-PLUGINS.md`.
- **Translations complete in all 8 languages:** crash report, Runtime Fixes, update guide, Heading and plugin updates; the texts of theme options are translatable; the plugin API docs describe the language system for plugin authors.

#### Fixed
- The badge on a plugin card (e.g. MIC OFF) is translated in every language; the symbol stands in front of the text.
- Heading is named after the game's own term in German, Italian, Portuguese and Finnish.

Fixed issues: none

### 1.2.19 - 2026-12-18 - Preview
MXB TrackTalk 1.0.30 and MXB Runtime Fixes 1.0.11 are unchanged; the loader stays at 6.

#### New
- **Theme options.** A theme can offer the player a few choices - colours, a corner radius, a choice list and the pictures of its tiles - by declaring them in its `theme.json` (`"options"`). The player changes them in **Settings > Menus > Customize ...** (the button appears for the active theme when it declares options): colour fields with a chip of the current and the default colour, drop-down lists, a list of his own picture files (from `<save path>\mxb-ui\store\theme-images\<theme>\`, with an entry that opens the folder), "Reset all". Everything applies at once, is stored per theme (also in `store\ui-settings.js`) and survives a restart. The values reach the theme as CSS variables in the cascade layer `mxl.user` with `!important`, so they win over the theme's own rules. Safety: only options the theme declared, values are checked by type (colour pattern, number range, declared choices, plain picture file names), nothing typed is put into the CSS as text, pictures only from the player's folder, no external addresses. `original` and `original-html` offer no options. Details for theme makers: `web/themes/README.md`, "Theme options"; offline test: `node tools/theme-options-test.js` (part of `npm run theme:check`).

#### Fixed
- **Crash after changing the track in Testing and starting** (`mxbikes.exe+0x243548`, issue #34). The native rider hook re-evaluated the remembered menu rider before posing attachments; after a track change the game had freed that rider, so the hook called into freed memory. The remembered object is now used only when the game handed it to the hook in the current or the previous frame, and it is forgotten when the native animation stops.

Fixed issues: #34

### 1.2.18 - 2026-12-18 - Preview
MXB TrackTalk 1.0.30 and MXB Runtime Fixes 1.0.11 are unchanged; the loader stays at 6.

#### New
- **Updates for plugins without GitHub, without a key, without code.** A plugin author can publish on any https address (own website, file host) and still be offered in the update window: a text file `<plugin>.update` next to the plugin's `.dlo` is read like the `MXBUI_UpdateInfo` export, a description without `"key"` is *unsigned*, `"file"` may be a whole https address, and the signature may sit inside the description as its last member `"sig"`. The window says **"Not signed: <plugin> (source: <host>)"** (all 7 languages). An unsigned plugin is held by its host: MXB-UI remembers the host it saw first and blocks a different one ("update source changed - update blocked"); the SHA-256 of the description must always match the ZIP; the files and ids of MXB TrackTalk, MXB Runtime Fixes and MXB FPV Drone are reserved. Signed plugins work as before (own key, pinned at first sight).
- Hand-written descriptions work: spaces, line breaks and a BOM are ignored.

Fixed issues: none

### 1.2.17 - 2026-12-18 - Preview
MXB TrackTalk 1.0.29 and MXB Runtime Fixes 1.0.11 are unchanged; the loader stays at 6.

#### New
- **The crash window points to MXB Runtime Fixes.** When the game crashed in a place that MXB Runtime Fixes fixes (joining a server, a texture without pixels, an unknown tyre type, leaving or cancelling a server join), the window at the next start adds "This pattern is known, mxb-runtime-fixes could fix it (Download here)" with a button that opens the release page. It only appears when Runtime Fixes is not installed or that fix is switched off in its settings, and also when the game alone crashed (then only the hint and OK, nothing is sent). The places are known for the Steam and the standalone build of beta21g; another build shows no hint.

Fixed issues: none

### 1.2.16 - 2026-12-18 - Preview
MXB TrackTalk 1.0.29 and MXB Runtime Fixes 1.0.10 are unchanged; the loader stays at 6.

#### Fixed
- **Hide Rider hides the rider completely from the first frame.** After a game start the helmet, boots and chest protector stayed visible for 2 to 3 seconds, and sometimes floated at the bike until the game updated the rider's rig. The rider's area is now kept from the last start, his bones are found in about half the time (1.1 s instead of 2.1 s), and the start curtain and the intro swing wait until he is really gone.
- **The menu camera is quick again.** A move between menus takes 0.5 s and starts at once (0.9 s with a slow start before). Looking at a part (skin, helmet ...) and going back take 0.7 s straight to the target; the swing past the target and back and the second correction move are gone. The move advances per drawn frame, so it waits while the game is busy (a skin loads) and goes on from where it stopped instead of jumping ahead.

Fixed issues: none

### 1.2.15 - 2026-12-17 - Preview
MXB TrackTalk 1.0.29 and MXB Runtime Fixes 1.0.10 are unchanged; the loader stays at 6.

#### New
- **Reports work both ways: a bell in the main menu and "My Reports".** The bell sits in the settings bar between the music and the gear and shows how many answers to your reports you have not read yet. It opens **My Reports**, built like every other window of your theme, with two choices: *My reports* (every report you sent from this PC: number, title, open / closed, "Fixed in", and the replies of the developers) and *All reports* (the public list). Opening it marks everything as read. It can also be opened from Settings > Interface (button *My Reports*) and from the report window (*My reports*). A tick box switches the background look-up off.
  The plugin asks the report service in a thread of its own: at the start, then every 30 minutes while a report of yours is open. The mailbox is a random key made on your PC with your first report; the service keeps only its hash, nothing that names you. Needs the updated report service; an older service just shows an empty list.
- **Leave a contact, privately.** The report window has a block *Contact (optional)*: a tick box *Send my name and GUID so you can reach me* and a *Discord name* field (both are remembered). They go as a field of their own, are **never** part of the public issue (it only says "Contact left: yes"), and *Show what is sent* lists them under "Private contact". Off unless you tick / type it.
- **Release notes name the reports they fix**: "Fixed issues: #12, #15". The update window lists them and marks your own reports; when a release is published, a workflow comments "Fixed in v1.2.15" on them (a Stable release also closes them), which is what *My Reports* shows.

#### Changed
- The pop-up parts (`popup.js`) got `tabs` (a row of radio buttons for the views of a window), a `heading` for an option and `late` inputs - used by My Reports and the contact block; every theme draws them with the check box look of its pop-ups.

### 1.2.14 - 2026-12-17 - Preview
MXB TrackTalk 1.0.29 and MXB Runtime Fixes 1.0.10 are unchanged; the loader stays at 6.

#### Fixed
- **With Dirtworks RTX the picture could shrink to the bottom-left corner in menus over the track (pit, chat) (#21-#26, #29, #31).** MXB-UI draws its layer with its own viewport and set the game's back with `glPopAttrib`, which a replacement OpenGL does not see (Dirtworks reported "frame tracking had drifted from the real OpenGL state"); it then kept a wrong picture size. With a replacement opengl32.dll the viewport, scissor box and draw buffer are now also set back by explicit calls. Not tested with Dirtworks here (no RTX card on the test PC).

### 1.2.13 - 2026-12-17 - Preview
MXB TrackTalk 1.0.29 and MXB Runtime Fixes 1.0.10 are unchanged; the loader stays at 6.

#### Fixed
- **Connecting Spotify works again.** The sign-in link was cut off at `&st` when opened in the browser, so the `state` value never reached Spotify and the return failed MXB-UI's state check. Web links are now handed whole to the Windows shell (`rundll32 url.dll,FileProtocolHandler`, still outside the game's process tree). The state check is unchanged. Thanks to Aidyn for the find.
- **Spotify continues after a pause.** Pause worked, play did nothing: Spotify drops a paused web player as the active device, so a plain "play" found no device. Play now names the MX Bikes player and falls back to transferring playback to it. The volume slider works the same way (it did nothing for the paused player).

### 1.2.12 - 2026-12-17 - Preview
MXB TrackTalk 1.0.29 and MXB Runtime Fixes 1.0.10 are unchanged; the loader stays at 6.

#### Changed
- **A report records the picture state of that moment.** When the report window opens, the log gets the game's viewport, the window and screen sizes and, with a replacement OpenGL such as Dirtworks RTX, that mod's newest log lines (`glcap: report diagnosis`, `Dirtworks log (report)`). Before, the mod's log was read only at the start, so a picture that shrank later left no trace.

### 1.2.11 - 2026-12-17 - Preview
MXB TrackTalk 1.0.29 and MXB Runtime Fixes 1.0.10 are unchanged; the loader stays at 6.

#### Changed
- **Reports say where the screenshot was taken.** The screenshot is taken when the report window opens (it shows the game's own picture plus MXB-UI's layer, as before the window opened); the report is sent later, and its "Page" field is the page at sending time. When the two differ, the report now says `(screenshot taken at: <page>)`. Note: with a replacement OpenGL such as Dirtworks RTX the screenshot is the game's picture at full size, not what the player sees in the window, so it cannot show a shrunken picture.

### 1.2.10 - 2026-12-17 - Preview
MXB TrackTalk 1.0.29 and MXB Runtime Fixes 1.0.10 are unchanged; the loader stays at 6.

#### Fixed
- **Open dropdown lists (themes mxbui-original / mxbui-dark) are opaque.** The game's list colour is translucent; in a long list (e.g. Rider on the Bike Selection page) the rows below showed through, so the labels behind it looked like overlapping rows. The list now has the same colour, fully opaque. The original look is unchanged.

### 1.2.9 - 2026-12-17 - Preview
MXB TrackTalk 1.0.29 and MXB Runtime Fixes 1.0.10 are unchanged; the loader stays at 6.

#### Fixed
- **The report's screenshot can no longer crash the game.** Putting the picture together ran out of memory on one PC (a replacement OpenGL with large buffers) and the unhandled C++ exception closed the game (issue #24, crash 226 s after the start); an exception there now means no screenshot, and the size of the read picture is checked first.
- **Mouse pointer in a borderless / fullscreen window.** The theme's pointer was shown as Windows' hardware pointer; in fullscreen it stayed invisible on one PC (visible in a window with a title bar). The hardware pointer is now only used in a window with a title bar, in borderless / fullscreen the page draws the pointer itself. `hw_pointer` in `htmlui.ini`: 0 never, 1 (default) only in a window with a title bar, 2 always.
- The log keeps up to 40 pointer state lines (6 before).

### 1.2.8 - 2026-12-17 - Preview
MXB TrackTalk 1.0.29 and MXB Runtime Fixes 1.0.10 are unchanged; the loader stays at 6.

#### Added
- The report's log says when the game loads a replacement OpenGL (an `opengl32.dll` beside `mxbikes.exe`, e.g. Dirtworks RTX, which draws the game into its own buffer, may draw it smaller for DLSS and shows it through Vulkan) and, for Dirtworks, the picture sizes from its own log (window size, picture buffer, scene pass, DLSS).

### 1.2.7 - 2026-12-17 - Preview
MXB TrackTalk 1.0.29 and MXB Runtime Fixes 1.0.10 are unchanged; the loader stays at 6.

#### Added
- The report's display diagnostic also shows the window and the monitors as a DPI-aware program sees them (physical sizes, scaling per monitor, all modes of the game's own monitor) and says so when the game is told smaller sizes than the screen has (DPI scaling with a DPI-unaware game), plus the game's OpenGL viewport and the graphics card.
- The log notes the viewport and scissor box the game leaves at the end of a frame when they differ from the window (a picture drawn into a viewport smaller than the window shows small in the bottom left).
- The report's display diagnostic names what Windows applies to the game's exe (compatibility flags of the user and of all users, those in effect, e.g. "disable fullscreen optimisations", a DPI override, run as administrator), whether the game is the foreground window and the mouse pointer's flags.
- `hw_pointer=0` in `htmlui.ini` makes the page draw the theme's mouse pointer instead of Windows showing it (for a screen mode or driver where the hardware pointer stays invisible).

### 1.2.6 - 2026-12-17 - Preview
The display line of 1.2.5's report diagnostic got the screen's own modes: the saved desktop mode, the largest mode the screen offers, the monitor's position, and a note when a fullscreen game has changed the display mode. MXB TrackTalk 1.0.29 and MXB Runtime Fixes 1.0.10 are unchanged; the loader stays at 6.

### 1.2.5 - 2026-12-17 - Preview
MXB TrackTalk 1.0.29 and MXB Runtime Fixes 1.0.10 are unchanged; the loader stays at 6.

#### Added
- **Reports for a small or misplaced game picture carry the sizes that decide it.** Whenever the drawable size changes, or the game's main viewport differs from the window's client area, the log (and with it a problem report) gets a line with the window rectangle, the client area, the monitor and its work area, the screen mode, the window's DPI and DPI awareness and all viewport sizes the game used in that frame.
- **MXB-Mods browser: no sign-in pages of the file hosts.** Only the download pages of MediaFire, Google Drive, MEGA, Dropbox, OneDrive and GitHub open in the game's window; a sign-in page of those hosts (an address with "login", "signin", "oauth", "account" ...) opens in the default browser like every other outside link, so no password is typed into the game.

#### Fixed
- Ending the game (or replacing the core) no longer waits up to 15 s for a stuck update check - 2 s at most.

### 1.2.4 - 2026-12-17
MXB TrackTalk 1.0.29 and MXB Runtime Fixes 1.0.10 are unchanged. Stable gets everything of the previews 1.2.1 (faster rendering, below) to 1.2.3; the loader stays at 6 (no restart needed for the loader).

#### Added
- **Lists: text size and row height by theme.** The CSS variables `--list-font-scale` and `--list-row-scale` (factors from 0.5 to 3, e.g. `1.3`, on `:root`) make the text and the rows (header bar included) of the game's lists - server browser, best laps, replays, lap times - larger or smaller. Without them nothing changes (the original themes stay as they are).
- **MXB-Mods widget (main menu):** a theme can set the number of cards with the CSS variable `--mods-cards` (1 to 8); without it the width of the page area decides as before. When the feed has fewer mods than slots, the empty cards are no longer drawn.

### 1.2.3 and 1.2.2 - 2026-12-17 - Preview
Replaced by 1.2.4 (an unused replay camera function of the plugin API was taken out again; the replay camera is set by the game from one number, which plugins can write themselves).

### 1.2.1 - 2026-12-17 - Preview
Faster rendering on the game's render thread (Preview channel only). MXB TrackTalk 1.0.29 and MXB Runtime Fixes 1.0.10 are unchanged.

#### Fixed
- **MXB-UI no longer makes the graphics driver wait in the render path.** Every `glGet*` call makes the driver finish all queued work; with NVIDIA's "threaded optimisation" on, the game's thread then waits for the driver thread each time. MXB-UI asked the driver at every `glActiveTexture` (the bound texture), when it looked up texture sizes, when its interface was drawn into the game's picture and for the projection matrix. It now keeps that state itself (read from the driver once and compared every 600 frames; a difference is logged as "tracked GL state differed"); only a texture whose size was never seen is still asked for (at most once per 120 frames), and the debug view still reads the projection matrix while it is open. Measured on a gaming PC (RTX 5070, a server with 3D grass, threaded optimisation on): 26 fps before, 99 - 102 with the first of these queries switched off.
- **Things that ran in the wrong places** now run only where they are meant for: the menu background colouring and the search for the sky dome and floor textures (at every 3D draw) only work in menus (the colouring only while an own colour is chosen; the search for the dome and the floor runs in the menus whatever the colour setting); the smart camera (recording and sorting every 3D object each frame) works only in the main menu, the bike selection and the profiles - not on the track, in the pit box, in the replay or in the settings; the game's text quads are only put together while a font is loaded (none is); texture sizes that are already known are recognised without a lock.
- A **sampling profile** of the render thread for developers: `prof=1` in `htmlui.ini` (off by default).

### 1.2.0 - 2026-12-17

The Stable release of everything from 1.1.4 to 1.1.17 (the content is that of 1.1.17; only the version changed). New since 1.1.3:

- **Clean interface**: Ctrl+Shift+I hides everything MXB-UI draws and, in the main menu, pit box, pause menu, replay and while riding, the game's own interface too; F8 (the plugin window) works with it, a chat line in the replay does not bring it back. Plugin interface 3 (`GetUiHidden`, `SetUiHidden`, `ToggleUiHidden`, `AddUiListener`) lets other plugins do the same.
- **Settings > Interface**: the keys "Switch interface key" and "Hide interface key" one below the other, both with the usual "Waiting for key ..." window.
- **Replay**: Space, Tab and F8 work in the replay on a server too; the standings show the bike's team picture and the rider's status (P in the pit, chequered flag), also in the MXB-UI themes.
- **Heading dead zone** (module, off by default): Settings > Input > Advanced gets a Heading entry with dead zone, linearity and smoothing.
- **Quick chat** stays closed, and shows no bar, while the bike rolls backwards.
- **Updates**: "Install now" installs a single plugin update of any plugin; leftover `.old` files of earlier updates are deleted at the start; other authors' plugins are signed with their own key, which MXB-UI remembers per plugin and refuses when it changes (`tools\Sign-PluginUpdate.ps1`, PLUGINS.md).
- **Chat notes** of a plugin (MXB TrackTalk: connecting / connected / lost / off) replace each other and follow the game's language.
- **Faster rendering**: fewer calls on the game's render thread.
- The setup carries MXB TrackTalk 1.0.29 and MXB Runtime Fixes 1.0.10.

### 1.1.17 - 2026-12-17 - Preview

- **Settings > Interface**: the "Waiting for key ..." window of the two interface keys was not shown (the Settings page hid every window that was not its own) - it is now, with Cancel / Esc.
- **Quick chat**: while the bike moves backwards the "Opening quick chat ..." bar no longer appears (before, only the menu was held back).

### 1.1.16 - 2026-12-16 - Preview

- **Heading dead zone** (new module, Features > "Heading dead zone", off by default): Settings > Input > Advanced gets a **Heading** entry in the control list, with its own Dead zone, Linearity and Smooth press / release. For Heading on a stick axis (e.g. the right stick left / right while leaning forward / back on the same stick): the plugin filters that axis before the game reads it (XInput pads and DirectInput controllers; a dead zone with the full deflection still reachable). The axis is read from the profile (controls.txt), nothing is hard-coded; Heading on a key or button stays as it is, and when another control uses the same axis (e.g. Lean) nothing is filtered (the Features page says so). The game's own entries and values are not touched. With the module off the page looks exactly as before.
- **Settings > Interface**: the "Hide interface key" sits under the "Switch interface key"; clicking either opens the usual "Waiting for key ..." window (Cancel / Esc cancel it).
- **Quick chat**: D-pad down held while the bike moves backwards (walking back with the D-pad) no longer opens it.
- **Plugin updates for other authors' plugins**: the signing key a plugin names is remembered per plugin id; a different key later blocks that plugin's update ("signing key changed - update blocked"). `MXBUI_UPDATE_INFO` may name `hotFiles`. New: `tools\Sign-PluginUpdate.ps1` and a how-to in PLUGINS.md.
- **Faster rendering**: fewer calls on the game's render thread (the hooked GL calls).
- **MXB TrackTalk 1.0.29** (own download): the close code and errors of the voice service are written to its log; nothing else changed.

### 1.1.15 - 2026-12-16 - Preview

- **Update window**: "Install now" did nothing when the only update on offer was another plugin's (e.g. MXB FPV Drone) - it was "not ticked" and the button had nothing to install. A single update is installed whatever plugin it is; the click is written to the log.
- **Replay standings** (MXB-UI themes): the team picture and the status icon (P / chequered flag) sit on the row's background like the other cells, the status icon without its own translucent box.

### 1.1.14 - 2026-12-16 - Preview

- **Clean interface**: the plugin window (F8) also opens while the interface is hidden. A chat line in the replay (on a server) no longer brings pieces of the interface back: only the main menu's and the pit box's 3D views are drawn while hidden, every other page (also with the chat layer) draws nothing.

### 1.1.13 - 2026-12-16 - Preview

- **Plugin window (F8) in the replay**, offline and on a server (before: on the track only).
- Includes the clean interface of 1.1.12 (Ctrl+Shift+I hides the game's own menus and HUD too).

### 1.1.12 - 2026-12-16 - Preview

- **Clean interface**: Ctrl+Shift+I now hides the game's own interface as well - main menu, pit box, pause menu, replay bar, the riding HUD (map, messages) - not only MXB-UI's. What other plugins draw into the HUD stays, and so do their status cards (MXB TrackTalk). In the menus keys and clicks are ignored while it is hidden; on the track and in the replay the game's keys work as usual.

### 1.1.11 - 2026-12-16 - Preview

- **Hide the interface**: **Ctrl+Shift+I** hides and shows everything MXB-UI draws over the game - menus, pause menu, chat, status cards of other plugins, windows - and gives every key and click to the game (the game's own menus show where it has them). The key is yours to change: Settings > Interface > Hide interface key. The game's instant replay (I) does not start from it: while Ctrl+Shift are held the key stays away from the game.
- **Plugin interface 3**: `GetUiHidden`, `SetUiHidden`, `ToggleUiHidden` - plugins (a drone, a photo mode) can hide and show the interface and ask for its state; `AddUiListener` tells them every change (a callback, no settings entry needed), registered plugins also get it as an event. Older plugins run as before. The loader is new (6) and is taken over by this update - it is used from the next game start.

### 1.1.10 - 2026-12-16 - Preview

- **Replay standings**: the two image columns of the list are drawn like in the game - the bike's team picture between number and name, and the rider's status (P in the pit, chequered flag at the finish) on the right. The pictures are the game's own, read from its sprite table.

### 1.1.9 - 2026-12-16 - Preview

- **Replay on a server**: Space (hide / show the replay interface), Tab and the other replay keys reach the game there like in the offline replay; before, Space selected a field of the page.
- **Cancel hint of "assign a control"**: sharp icons, a white plus, everything on one line.
- **Updates**: the `.old` files an update leaves behind (a plugin the game had loaded) are deleted at the next start.

### 1.1.8 - 2026-12-16 - Preview

- **Chat**: the status line of a plugin ("TrackTalk: connecting ...", "connected", "connection lost - reconnecting ...") replaces its previous line instead of piling up in the chat.

### 1.1.7 - 2026-12-16 - Preview

- **The key that switches between MXB-UI and the classic interface can be chosen** (Settings > Interface > "Switch interface key"; was fixed to F9, which other plugins use too): click the button, press the new key - any F-key, or Ctrl + a key; Esc cancels. Refused: F8 (the plugin window), F10 (Windows) and a key that another plugin shows as its own binding in Settings > Plugins. The choice is kept in the player's `settings.ini` (`toggle_key`) and wins over `toggle_key` in `htmlui.ini` (default F9). The welcome dialog names the chosen key.
- **Assigning controls**: Select and Start (Share / Options) can be assigned again - they count when released; only both held together cancel, shown as "icon + icon" on Cancel.
- **Leaving Settings** (main menu, garage, pause menu, replay): Options / Done saves and closes without a question; Back / B / Esc with changes asks "Unsaved changes" - Save / Discard / Back; without changes it simply closes. In an open pop-up B / Esc / Options only close the pop-up.

### 1.1.6 - 2026-12-16 - Preview

- **Version line (Ctrl+V)**: breaks only between the entries, never inside a name ("MXB TrackTalk 1.0.28" stays in one piece), and its background is darker so page elements behind it do not shine through.
- **Replay > Settings** is the themed Settings page now (mxbui-original, mxbui-dark, original-html, original) - the replay's own page `replay/background/settings` was missing from the pages MXB-UI handles, so the game's old Settings menu opened.
- **Settings opened from the garage, the pause menu or the replay**: Esc / B / Options / Start act like the Cancel button, once; "Discard Changes?" is asked when something was changed (it was answered "Yes" silently there) and Esc / B / Options in that question only close the question.

### 1.1.5 - 2026-12-16 - Preview
Setup pages at wide windows and controller fixes (Preview channel only). MXB TrackTalk 1.0.28 and MXB Runtime Fixes 1.0.10 are unchanged.

#### Fixed
- **Testing Setup and Race Setup (also Host World) at 21:9 and 5:4** in MXB-UI's own themes (mxbui-original, mxbui-dark): the cut-out that lets the game's own track picture show through also cut the whole page at the 16:9 picture (title bar, track bar and bottom bar ended at its edges), and the panel around the track picture sat at the window's edge while the game draws the picture at the 16:9 picture's edge - so the picture hung half outside its panel. The page now uses the whole window and the track panel starts where the game draws the picture. At 16:9 nothing changes; the original and original-html themes still show the game's 16:9 picture centred.
- **Controller, "assign a control"**: the pressed button is held back until it is released, so A no longer opened the dialog again and LB / RB no longer switched the tab right after the assignment. Cancel is **Select + Options** held together (the Xbox / PS button never worked: Steam and Windows take it); Start / Back cannot be assigned by accident.
- **Controller / keyboard in Settings and pop-ups**: Options, Esc and B act as **Cancel** like the Back button (the game took Esc / Options as "Done": the whole dialog closed and saved, also while a pop-up was open). A pop-up on top is answered with its negative button first.

### 1.1.4 - 2026-12-16 - Preview
Replay fixes (Preview channel only). MXB TrackTalk 1.0.28 and MXB Runtime Fixes 1.0.10 are unchanged.

#### Fixed
- **Space in the replay** hides and shows the replay interface again, like in the game. MXB-UI used it to press the focused button of its own page instead (the replay looked as if it clicked through a menu). The game's other replay keys work as well: **Tab** (rating), **Ctrl+Tab** (telemetry), the numeric keypad (play, pause, rewind, fast forward, frame by frame) and **1 - 4 / 0** (camera and rider range) - also with the mouse over the replay's buttons, where the game got no keys before. Enter and the controller's A button still press the focused button; a text field of the page (the name of a replay to save) keeps its keys.
- **The replay timeline has its handle back**: the game's own knob (`r_box`) on a light bar, as in the original - MXB-UI drew a bar that filled up to the position and gave nothing to grab.
- **Start and end marks of the replay** (green and red buttons) were drawn as a wide light area under the timeline. Now each is the small triangle of the original (`markerstart`, `markerend`) at its position.
- **The replay page at other window shapes** (5:4, 16:10, 21:9) in MXB-UI's own themes (mxbui-original, mxbui-dark): the timeline stayed in the middle of the window while the buttons sat at its lower edge, and the page had no layout of its own. It is now built like the other replay pages (Flexbox / Grid): the rider panel hangs at the upper right, the timeline, marks, buttons and the Help / Settings / Done row at the lower edge over the whole width. At 16:9 every element stays at the original's pixels. The original and original-html themes show the game's 16:9 picture centred, as before.

### 1.1.3 - 2026-12-16 - Stable
New: the update channel can be chosen for each plugin. The Stable release after 1.1.2 (it was tested as a Preview first, unchanged). It ships MXB TrackTalk 1.0.28 (its own changelog: voice through a relay by default, connection quality, noise guard) and MXB Runtime Fixes 1.0.10 (unchanged) - the setup installs them, and players on 1.1.2 get TrackTalk 1.0.28 through the update window.

#### Added
- **Settings > Interface > Updates > "Plugin Updates"**: a window with one list per plugin that updates through MXB-UI (MXB TrackTalk, MXB Runtime Fixes): Standard (the channel set under Updates), Stable or Preview. A plugin without a Preview of its own shows "Stable only". After a choice the plugins are checked again; the choice is saved as `update_channel_<id>` in `settings.ini` (`[htmlui]`).

### 1.1.2 - 2026-12-16 - Stable
The Stable release after 1.1.0 - it also brings everything from the preview 1.1.1 (below). Built by GitHub Actions from the tag with build provenance; it ships MXB TrackTalk 1.0.27 and MXB Runtime Fixes 1.0.10 (program files unchanged).

#### Fixed
- **Retry when joining hangs** joined another server of the same name (e.g. one of several "unnamedSession" servers, which was in qualifying). Retry now finds the server again by its track, class, length, rider limit and the D / P / W columns as well, and by the nearest ping when two still look the same.
- **Player view (Tab) costs less**: the riders' places on its track map move 4 times a second instead of 10, and the list changes on the same beat - each change of the interface is copied into the game's picture. Measured with an AMD Radeon 760M: before, the open view cost about 10 fps (a server with 21 riders); now about 3 fps (a server with 11 riders).

### 1.1.1 - 2026-12-16 - Preview
Fixes for 1.1.0 (Preview channel only; Stable got them with 1.1.2), built by GitHub Actions from the tag with build provenance; it ships MXB TrackTalk 1.0.27 and MXB Runtime Fixes 1.0.10 (their program files unchanged; the licence texts in this release's setups now also name each plugin's own repository releases and own signed update as official releases).

#### Fixed
- **Frame rate while MXB-UI shows something** (menus, pit, pause menu, chat, player view, cards on the track): drawing the interface into the game's picture locked a texture shared between Direct3D and OpenGL in every frame, and each lock made the game wait for the graphics card. Now it is locked only when the interface's picture changed. Measured on an AMD Radeon 760M (integrated, 1600 x 900 window): in the pit 77 -> 170 fps, the cost per frame 8.7 ms -> 0.02 ms (main menu 2.5 ms -> 0.02 ms); riding with nothing of MXB-UI on the screen was not affected (168 fps before and after). The way through memory (`in_frame_gpu=0`) had no such lock. Thanks to thomas4f for the hint.
- **Settings opened from the pause menu** (Esc > Settings while riding, in practice or offline) now use the themed Settings pages like the main menu - the page `background/settings` was missing from the pages MXB-UI handles. An existing `htmlui.ini` gets it added once; a page you removed from `pages` yourself stays removed.

#### Changed
- **SDK download**: the example plugin in `mxb-ui-sdk.zip` is built by the release workflow from the example's source in the ZIP (reproducible; its hash is in the CI build's `SHA256SUMS.txt`, and it has build provenance).

### 1.1.0 - 2026-12-14 - Stable
The first Stable release since 1.0.0, collecting everything from the previews 1.0.1 - 1.0.115, built by GitHub Actions from the tag with build provenance; it ships MXB TrackTalk 1.0.26 and MXB Runtime Fixes 1.0.9. Tested on three PCs (NVIDIA desktop 21:9, Surface on ARM, a 1080p PC) - untested setups and what to do are on the page [Known issues](known.html).

#### Added
- **Run a setup again**: Settings > Interface > "Welcome dialog" shows MXB-UI's welcome dialog once more (in the main menu); MXB TrackTalk has "Run the setup again" on its General page. Settings > Plugins opens right on a page a plugin asks for (e.g. TrackTalk's setup).
- **New themes mxbui-original and mxbui-dark**: every page rebuilt with an adaptive layout that looks like the original at 16:9 and uses the extra room on 21:9, 32:9, 16:10, 4:3 or 5:4 windows (panels, lists and columns grow, controls keep their size). New installations start with mxbui-original.
- **The game's real typeface** (themes mxbui-original / mxbui-dark): Enter Sansman (included with its licence) and Arial Bold are drawn sharp at every size; a text that is too long widens its element where there is room, and only gets a slightly smaller font where there is none.
- **After MXB-UI updated itself** the reloaded interface is dimmed for a moment with "Applying the new MXB-UI update ... Reloading" - no blind presses on buttons while the menus are replaced (clicks and keys are held for that time).
- **Plugins translate themselves**: every plugin brings the translations of its own texts - language files in its data folder (`lang\<code>.json`) or `"lang"` in its settings description, see the plugin documentation, "Translations" - and MXB-UI shows them in the interface language. MXB TrackTalk (1.0.27) and MXB Runtime Fixes (1.0.10) do; their texts are no longer part of MXB-UI's language packs. Page names in the list on the left and in the plugin window are translated too (they stayed English).
- **Wide screens (21:9, 32:9)** in the themes mxbui-original / mxbui-dark: the main menu's widgets use the whole width - the settings bar (gear, music) and "Now playing" sit at the right edge of the screen instead of the 16:9 picture's, and the MXB-Mods widget reaches from the menu to the right edge and shows more mods (7 at 21:9, up to 8 at 32:9; 5 at 16:9 as before).
- **Display ratio** (Settings > Interface): the pages can use a fixed shape (Auto, Game, 4:3 to 32:9). (The "UI scale" setting of the previews is not offered in this release: the pages are not made to scroll or wrap yet, so other sizes squeezed them. A stored value is ignored; it comes back when the pages can handle it.)
- **MXB-UI in your language**: all of MXB-UI's own texts (pages, popups, welcome dialog, settings of MXB-UI, MXB TrackTalk and MXB Runtime Fixes) in English, German, French, Spanish, Italian, Brazilian Portuguese, Russian and Finnish. "Auto" follows the game's language (Profile > Language); the game's "On" / "Off" values follow it too.
- **Server browser favourites and history**: a star in front of every server name with a "Favorites" tab, and a "History" tab with the last 80 servers you joined (online ones show players and ping and join with a double click, offline ones show "Last visit").
- **Server browser filters**: class and track next to "Host World", and a **Filter ...** window for hide full / password / spam / rude names (own word list), session, ping, order (most riders, lowest ping, best choice ...) and grouping by provider. The button shows the number of active filters, and the choices are remembered.
- **Server browser with the controller**: the tab row is part of the page, the focus starts on the server list, **Y / Triangle** jumps into the name filter with the on-screen keyboard, **X / Square** opens the server's Info.
- **Retry when joining hangs**: 2 s after "Syncing... / Waiting" a Retry button reconnects to the same server (also after a double click, also with a password - kept in memory only); a "Reconnecting ..." window with Cancel covers the steps in between.
- **Password fields**: every password field (also the game's own) shows * with an eye to show / hide it, and Enter joins - OK in the password dialog, Join in the server browser ("Done" on the on-screen keyboard does the same).
- **Chat window (F5) with its own "Say:" line**: T writes in the log itself, in a dark text field with the chat font.
- **Poll design** (page Chat): polls like the game, as a **Card**, **Compact** line or **Banner**; Yes / No work with mouse, keyboard and controller. Your vote is plain to see: the keys become two choices (e.g. [F2 Yes] [F4 No], in the game's language and with your keys), and the one you voted lights up green or red with "Your vote" while the other fades; in the pit the chosen button is marked.
- **Chat notes**: MXB TrackTalk's connection state as your own blue line in time order with the server's lines; on a server with the chat switched off (recognised in every game language) the chat key and quick chat say "Chat is disabled on this server." once, and the pit's chat field is greyed out.
- **Replay with a controller**: the standings table is selectable, LB / RB previous / next rider, X play / pause, Y camera, LT / RT rewind / fast forward, with a hint bar.
- **Mic column in the TAB player view**: mute a MXB TrackTalk rider for you with its microphone button, M or the controller's X.
- **Settings bar in the main menu** (top right): a gear opens MXB-UI's side menu (the "Scene" button moved there), next to it the music with cover, title, Previous / Play-Pause / Next, volume and mute.
- **Settings > Input icons for any controller**: pads the game has no profile for show stick, trigger, bumper and button icons; D-pad bindings with two directions show both arrows, and a pressed direction lights only its arm.
- **Open theme folder** (Settings > Interface): the theme list follows the folder while the page is open; Reload interface picks up changed theme files.
- **Installer and uninstaller**: `MXB-UI-Setup.exe` (next to the ZIP) finds the game, lets you choose MXB-UI / MXB TrackTalk / MXB Runtime Fixes and adds one "Installed apps" entry - no administrator rights unless the `plugins` folder is protected. `Uninstall MXB-UI.exe` asks which parts and whether your settings go, and moves your own themes to `Documents\PiBoSo\MX Bikes\MXB-UI themes (kept)`.
- **MXB Runtime Fixes comes with MXB-UI**: a plugin of its own for faster loading and known crash fixes (see below); settings under Settings > Plugins > MXB Runtime Fixes. A player who deletes it does not get it back.
- **Crash reports and screenshots**: after a crash in which MXB-UI or MXB TrackTalk took part, MXB-UI offers to send an anonymous report (no names, no IP addresses; ask / automatic / off on the Features page); Report a problem can attach an optional screenshot of the game (off by default).
- **Privacy & Safety page** (documentation / website): every connection with its switch, what listens, identifiers, files, every change to the game and why, updates and their signature, third-party parts and what is not perfect.
- **Plugin interface**: `MXBUI_UpdateInfo` (plugins join the update window), `ShowWindow` (open MXB-UI's plugin window on a page once), buttons side by side (`"inline": true`) and pages for the menus only (`"menu": 1`).

#### Changed
- **Update window, clearer**: "Install selected (2)" says how many are ticked (off when none), a line says that what you untick stays on offer, each plugin's own points of what is new are listed in a box sized for them, and the restart note is no longer cut off. With several updates, Settings > Interface shows "Choose updates" (the same window, right there) instead of installing everything.
- **Downloads per plugin**: the MXB-UI ZIP holds MXB-UI only. MXB-UI's setup offers MXB TrackTalk and MXB Runtime Fixes as options - not ticked for a new installation, still ticked when they are already installed so an update keeps them current (silent: `/TRACKTALK`, `/FIXES`). TrackTalk and Runtime Fixes get their own setups (`MXB-TrackTalk-Setup.exe`, `MXB-Runtime-Fixes-Setup.exe`) with MXB-UI as the option; each setup's uninstaller removes its own plugin and offers the others.
- **Online Services main switch** (Settings > Plugins > MXB-UI > Features): off now means nothing is sent - neither you as a player nor the server list; the page Online keeps the single parts.
- **One update window for all plugins**: MXB-UI, MXB TrackTalk, MXB Runtime Fixes and any plugin with the update interface are listed with a tick - "Install selected", "Later", "Skip these versions"; each plugin has its own signed package. Updates of other plugins are not ticked by default, and parts you did not choose are not installed by an update. An "Installing the update" window with progress stays until MXB-UI has restarted. After an update that needs it, one restart window names every plugin concerned, with **Restart now** (Steam or standalone).
- **Online Services consent**: three choices - Public, Anonymous (no Steam ID or avatar) and Off (really nothing, also no server list). Nothing is sent until the welcome dialog is answered, also on an upgrade, and nothing is sent outside a multiplayer server.
- **Welcome dialog rearranged**: what you get first, then Online Services with a box to agree ("Let's ride" stays locked until you agree or choose Off) and the update channel; your interface (theme, background, language) on the right.
- **Settings stored in a file**: favourites, history, filters, language, on-screen keyboard, button icons, display ratio, table sorting and UI scale are kept in `Documents\PiBoSo\MX Bikes\mxb-ui\store\ui-settings.js` - it survives a reinstall, can be backed up and edited by hand.
- **Game graphics made on your PC**: the game's pictures and fonts are no longer in the download; MXB-UI makes them from your own `ui.pkz` at the first start (in `%LOCALAPPDATA%\MXBikesHtmlUI` when the game folder is read-only).
- **Interface page**: the tab "Menus" is called "Interface" (in the game's language); theme across the top, Interface and Controller side by side with dropdowns, Updates in one row, Credits & licenses in their own window, Report a problem at the bottom. Settings > Plugins lists MXB-UI's own plugins first.
- **Plugin window (F8) on the track**: offers only Music, Chat, Players and Online; Esc closes it, T closes it and opens the chat; Undock and Close are icon buttons, and live values (microphone level) move in place without disturbing clicks.
- **Mouse pointer on the track**: shows only while you move the mouse (and 2.5 s after); Windows' white arrow is hidden over the game.
- **Controller and keyboard**: sliders, arrow fields and dropdowns change only after A (green ring); in the menus, actions by A, B, Esc and Backspace happen on release, so a question opened by a press is not answered by the same press. Exit questions use A = Yes and B = No.
- **Music**: plays on while you join a server and through a theme change (same song, same place), stops in the pit ("Only in the menus"); "Now playing" is a small note bottom left by default, the box with buttons is a choice; Spotify on another device asks Take it over / Leave it.
- **YouTube plays privately**: no YouTube sign-in, YouTube / Google ad and tracking addresses are never loaded, and videos that do not allow embedding play in a hidden Edge InPrivate window.
- **Spotify setup**: uses an app of your own, explained step by step on the Music page; the local helper (127.0.0.1:8765) runs only once a Spotify client id is entered.
- **MXB TrackTalk runs its voice chat on its own**: MXB-UI no longer hands out voice tokens and no longer searches the game's memory for Steam IDs (names and avatars come from Steam and from riders who show themselves through Online Services).
- **Text drawing**: italic letters are no longer cut at their box, and open dropdown lists are as wide as their longest entry (opening upwards when there is no room).
- **Game start**: the menu is there right after the splash, the 3D scene fades in when ready, with a small spinner while the game loads the rider and bike.
- **Report a problem** opens with Alt+Shift+F (was Ctrl+Shift+F, which also toggled the game's frame counter).

#### Fixed
- **Better chat on the track**: a new chat line or a poll no longer shows for a moment in the game's own look before ours replaces it (most visible at low frame rates) - the game's lines and poll box are held back until MXB-UI draws them.
- **Windows and Display ratios taller than 16:9** (16:10, 3:2, 4:3, 5:4 - the window's shape, or Settings > Interface > Display ratio, "Game" following the Graphics page's Screen ratio): the pages without a fluid layout of their own - viewer, replay, loading screen, popups, the Scene button, Now playing - put their top and bottom bars at the edges of the page area like the other pages (the bars floated in the middle, the Scene button hung above the bottom bar). Every dim - behind popups, modals, the welcome dialog - and the loading picture cover the whole screen, also the sides of a narrower ratio (16:9 on a 21:9 monitor) and the start curtain; nothing of the game shows through at an edge. Popups and modals are always in the middle of the screen and never larger than it - automatically in every theme, also own themes (Calibration, password, server info and error cards sat above the middle). The docked plugin window (F8) sits at the page area's right edge over its whole height and slides in there (it hung at the monitor's edge with 16:9 on 21:9 - or came in from it and jumped to the page area's edge - and was short with 4:3).
- **Plugin windows**: a window a plugin asks for (e.g. TrackTalk's first-start setup) stays requested until it is open - a page reload meanwhile (theme change, reload) no longer drops it; with Settings > Plugins open it shows right there.
- **A plugin update that fails says why**: the message did not come when it failed within 2 s; a game folder that cannot be written (C:\Program Files without administrator rights) is now reported before anything is downloaded, with what to do.
- **After MXB-UI updated itself**: no clicks or keys for 2.5 s while the page loads again and the restart notice comes - a press reached a half-loaded menu or the menu under the notice.
- **htmlui.ini**: a page you removed from `pages` stays removed - every update added all default pages back.
- **Update window**: a plugin that was just installed (e.g. MXB TrackTalk from the ZIP) is no longer offered again as "installed: 0.0.0" when the update check runs before the plugin has finished loading - it is checked again later.
- **Page Online**: the two texts about "Show me as" are translated into every language (they stayed English).
- **Settings > Plugins**: the page list on the left no longer turns light grey (without the selected page) when the page is opened a second time - it keeps the theme's colours.
- **Menus invisible in borderless or exclusive full screen** (e.g. RTX 4070, 3440x1440): the interface is now drawn into the game's own picture like the Steam overlay, in every display mode, and appears in screenshots and captures (the MXB-Mods browser site too). Graphics cards where this fails switch to a slower way by themselves (`in_frame_gpu=0` in `htmlui.ini` forces it). Also drawn 1:1 with Windows scaling (e.g. 300 %), where it showed as a quarter in the top left.
- **Best Laps**: switching the category no longer hangs the game, and one click on an arrow is one step (it could repeat up to 30 times).
- **Stability**: an update while the game runs switches the old version's hooks off instead of freeing them (a rare crash), and the settings file is no longer read every frame.
- **Dialogs on top**: the game's questions and MXB-UI's own (update, crash report ...) lie above the MXB-Mods widget and Scene button, as do the plugin window and the version list (Ctrl+V); the pause menu's panel behind "Plugin settings" is one surface.
- **Chat**: the typed line empties right after Enter (a second Enter sent it again), and Esc in the open chat line only closes the chat.
- **Esc and the keyboard**: Esc on the Plugins / Interface page leaves the Settings, Esc no longer toggles the key prompts, Ctrl+V pastes in text fields, the browser's own keys (Ctrl+F) are off, and the TAB view opens right after Alt+Tab.
- **Readability**: long texts in the game's dialogs and check boxes run on like in the game instead of being cut, and the dark theme's table rows (Best Laps, pit tables, setups, replays) are light.
- **Idle camera**: the click that ends it no longer swallows the next clicks; it waits while a question is open and counts controller / keyboard navigation as activity.
- **Main menu**: the rider walks out again after a server, the menu background colour stays after the server browser and settings, and the focus returns to the menu item you left.
- **MXB TrackTalk connects in the pits** (issue #10): MXB-UI found the server address only late while TrackTalk was running.
- **Music**: the volume setting reaches the player, and the start playlist plays at the game start.
- **MXB-Mods browser**: other sites' sign-in pages (Discord, Google, Steam) no longer open inside the game.
- **Classic interface (F9)**: the menu effects step aside so they cannot cover the game's menu; a loose `ui` folder next to `ui.pkz` (issue #9) is noted in the log.
- **Server browser**: the column explanation shows only over the column headers, not over the list.
- **Security of the Spotify sign-in page** (127.0.0.1:8765): it accepts only the sign-in MXB-UI started and no longer shows text from the address unescaped; MXB-UI's player script is never put into Google's sign-in page.

#### Removed
- **Old themes**: original-mxbui and dark-mxbui became mxbui-original / mxbui-dark, and the example themes "modern" and "example-variants" are gone; players who used them are moved over automatically, and themes built on them keep working.
- **Language packs** without a community game translation (added in the previews); with one of them chosen, MXB-UI shows English.
- **Game fixes page** in MXB-UI and the menu animation fix: both moved into MXB Runtime Fixes.
- **YouTube sign-in**, the presence message sent from the menus, and the `MXBUI_VoiceInfo` export.
- **Install scripts**: nothing is installed through a script; the ZIP is again just the `plugins` folder to copy.

#### MXB TrackTalk 1.0.27
- **Own translations**: TrackTalk brings its texts in German, French, Spanish, Italian, Portuguese, Russian and Finnish itself - MXB-UI shows its settings pages, status line and "About" text in the interface language.

#### MXB TrackTalk 1.0.26
- **Own update channel**: updates come from its own repository (dmkrtz/mxb-tracktalk), signed with its own key - independent of MXB-UI.
- **First-start setup**: the setup window opens also for a settings file that has no `setup_done` key (one from before it, or the copy of the old `proxvoice` settings); "Done" sets it, and nothing is copied from the old `proxvoice` folder any more.

#### MXB TrackTalk 1.0.25
- **Range is the speaker's** (5 - 50 m, default 30 m): it says how far your voice goes, and your voice is sent only to riders in that range.
- **Mute key** Ctrl+M (changeable, also controller buttons), shown as MIC OFF on the card and "Muted" in the voice list.
- **Hear yourself** test, noise filter Off / Normal / Strong, echo cancellation and automatic gain.
- **Off on new installations**, with a setup window in MXB-UI at the first start; without MXB-UI, hold I on the track to switch it on or off.
- **Voice only while riding and with the game in front**: the microphone is closed in the pit, replays and when spectating (the room stays joined), and push to talk, keys and sending work only while the game window is in front (option "Talk while the game is in the background").
- **Works fully on its own**: it finds its voice room itself, also on servers in your own network, connects sooner after joining, frees your race number at once when you leave, and updates only through MXB-UI's update window (without MXB-UI nothing is downloaded by itself).
- **Privacy**: the documentation states what is sent and kept; the voice service's operator sees race number, name and Steam ID only in memory while you are connected, for abuse reports; keys pressed in other programs are not logged, the log is limited, and settings are in `settings.ini`.

#### MXB Runtime Fixes 1.0.10
- **Own translations**: the plugin brings its texts in the same seven languages itself - every fix's name and state show in the interface language.

#### MXB Runtime Fixes 1.0.9
- **Own update channel**: updates come from its own repository (dmkrtz/mxb-runtime-fixes), signed with its own key - independent of MXB-UI.

#### MXB Runtime Fixes 1.0.8
- **Faster loading**: Best Laps INI cache, checksum, libdeflate, "Fast archive reading", archive RAM cache, mip levels on all cores, no splash minimum time - each only where the game still has the slow code and no other plugin (mxbfix) already changed it.
- **Crash fixes** (from mxbfix by xAmped): the two inside the physics are under "Possible gameplay changes (might cause online bans - use wisely)" and off by default.
- **Menu animation length**: the 3D menu animation plays exactly once, also in the standalone game.
- **Protected game folders**: config and logs go to `%LOCALAPPDATA%\MXBRuntimeFixes`; a module whose hooks cannot all be switched on stays off.

### 1.0.115 - 2026-12-14
- **Graphics fallback for cards nobody has tested yet** (AMD / Intel): when drawing into the game's frame on the graphics card keeps failing while the game runs, MXB-UI switches to the slower way through memory by itself (before, the interface could stay invisible). `in_frame_gpu=0` in `htmlui.ini` forces that way from the start - for a driver that shows nothing without reporting a failure.
- **MXB Runtime Fixes 1.0.8**: a module whose hooks cannot all be switched on stays off (never half enabled).
- Privacy & Safety: a new section on which of your key presses MXB-UI holds back or decides about, and what the Retry button does with a server password (kept in memory only, for that server and that button).
- Credits: the layout of the game's plugin interface structures (PiBoSo's `mxb_example.c`), MinHook's disassembler (Vyacheslav Patkov).

### 1.0.114 - 2026-12-14
- **Plugin window undocked: Dock and Close work** - a press on them started moving the window (the title's box reached under them), so the click was lost - most of all on pages with a live level.
- **Online Services on a server in your own network** (or any server whose event has another name than the server): the status said "waiting for a multiplayer server". The server's public address is now found by the server you picked in the server browser (its name in the list), not only by the event's name and track.

### 1.0.113 - 2026-12-14
- **Esc on the track opens the pause menu every time**: when the page had the keyboard (after using the chat window or the plugin window), it saw the same Esc as the game and closed the pause menu the game had just opened - it seemed to open only sometimes. That Esc of the page is now dropped while the press that opened the menu is held.
- Plugin window: its click area includes everything it shows (title bar with Dock / Close), not only the panel behind it.

### 1.0.112 - 2026-12-14
- **Plugin window with a live level (MXB TrackTalk "Talking"): only the level moves** - the bar and the number beside it are updated in place; the rest of the window is not touched at all any more (Close, Dock, tabs and buttons jittered under the mouse and could not be pressed - the window was still rebuilt for the number 4 times a second).
- **Esc on the track opens the pause menu again with the plugin window's live level running** - since 1.0.107 the game did not get the Esc while the page had anything queued (only meant for "Discard changes?" in the menus; now limited to the menus).

### 1.0.111 - 2026-12-14
- **Enter in a password field joins**: in the password dialog it presses OK, in the server browser's password field it presses Join (when a server is chosen) - no extra click. With the controller, "Done" on the on-screen keyboard does the same.
- **T with the plugin window (F8) open also works when the chat window (F5) was opened first** - the chat window's own box counted as an open chat line, so the plugin window stayed open and the typed line was not visible.

### 1.0.110 - 2026-12-14
- **Chat with the plugin window (F8) open**: the chat key (T) closes the window and opens the chat as always - with the window open the typed line did not show (it was sent, but you could not see what you typed). In a text field of the window T still types there.
- **MXB TrackTalk 1.0.25**: no TrackTalk card for changes made in the settings window (it came up bottom right as soon as the window was closed - the window shows them already).
- Server browser: the Y prompt on the name filter sits at the field's right end (it covered the typed text).

### 1.0.109 - 2026-12-14
- **Server browser with the controller**: the focus starts on the server list - also after switching tabs with LB / RB - and up from the tab row goes straight to the list. **Y / Triangle** jumps into the name filter with the on-screen keyboard (search at once), **X / Square** opens the server's Info (was Y).
- **Right stick in a table**: the chosen row moves along with the view - D-pad down then continues where you are instead of jumping back.

### 1.0.108 - 2026-12-14
- **Server browser with the controller: the tab row (Local / World / Favorites / History) is part of the page** - up from a tab reaches Refresh and the list, down from Refresh reaches the tabs (it jumped to Back), left / right walk along the row, and B goes back at once instead of first moving to the tabs. Tab columns (Settings) work as before.

### 1.0.107 - 2026-12-14
- **B / Esc that opens a question no longer answers it**: B on Settings with changes opens "Discard changes?" - the game saw the still held B and cancelled the question at once. Like A already does, an action by B, Esc or Backspace now happens when the key is released, and the question waits for the next press.

### 1.0.106 - 2026-12-14
- **Esc opens the pause menu at once again** - since 1.0.101 the same press reached the game twice while riding and closed the pause menu it had just opened (it took several presses).
- **Plugin window (F8) usable on pages with live values** (MXB TrackTalk "Talking" with its microphone level): the window was rebuilt for every update (~30 per second), clicks, check boxes, tabs and dropdowns did not get through and the window flickered. Now an update that changes only a live value moves just that bar, in place; the window itself is rebuilt only for real changes (the numbers next to a bar at most 4 times a second), and never while a mouse button is held.
- **Our pointer while the plugin window is open on the track** - everywhere, not only over the window (1.0.105 hid Windows' arrow, which left no pointer outside the window).

### 1.0.105 - 2026-12-14
- **No Windows mouse pointer while riding**: the white arrow could show on the track (the pointer's display count was left visible after loading); MXB-UI now hides Windows' pointer over the game whenever it does not show its own (plugins that draw their own pointer into the picture, like MXBMRP3, are not affected).
- **Retry in wide windows (21:9 ...)**: the sides stay black like the game's own connection screen while it reconnects (the menu showed through for a moment).

### 1.0.104 - 2026-12-14
- **Retry without the flicker**: while it reconnects, a "Reconnecting ... <server>" window stays on the screen; the server browser and the password dialog it goes through stay hidden behind it. Cancel there stops the retry.
- **Chat window (F5): the "Say:" line is a dark text field** - white text on the light game picture was hard to read; it has the size, font and left edge of the chat lines above it, the caret sits right after the text.

### 1.0.103 - 2026-12-14
- **Retry only when joining hangs**: it shows 2 s after the connection window says "Waiting" under "Syncing..." - no longer while the game is still loading (bike graphics, tyres, track).

### 1.0.102 - 2026-12-14
- **Plugin window on the track (F8): MXB-UI offers exactly Music, Chat, Players and Online** - the page list no longer shows Scene, MXB-Mods and Features (choosing one of them jumped to Music).
- **Spinner values ("Show me as" ...) run only when they really do not fit** - they are measured again once the font is loaded and whenever the field changes size (a value measured too early ran although it fitted), and a running value stays inside its box instead of sliding behind the arrows.
- **Retry on "Syncing... / Waiting" after 2 s** (was 6 s; joining takes 2-3 s normally) - and it works for **password-protected servers**: the server is remembered from Join / double click through the password dialog, and Retry types the password again (kept in memory only, never written or logged).
- **Pit in a window taller than 16:9** (3:2, 16:10 - fluid themes): the "Chat" button sits in the bottom bar again, the chat box fills the panel's height, and "Reset Track" / "Admin" sit at the panel's bottom (they floated in the middle).

### 1.0.101 - 2026-12-14
- **Installer and uninstaller need no administrator rights any more**: they start as the normal user and write their "Installed apps" entry for the current user. Only when the game's `plugins` folder is protected, they start themselves again through Windows' administrator prompt.
- **Esc with the plugin window (F8) open while riding closes that window** - it used to open the pause menu hidden behind the window (the game paused with nothing to see), and with the chat window (F5) shown as well Esc did nothing at all. The next Esc opens the pause menu as always.
- **Plugin window on the track: only what is worth setting while riding** - MXB-UI's pages "Scene" and "MXB-Mods" and MXB Runtime Fixes are offered in the menus only. Other plugins can mark a page with `"menu": 1` (plugin API).
- **Main menu in a window taller than 16:9** (3:2, 16:10, 4:3 - e.g. a Surface): the MXB-Mods bar and "Now playing" sit at the window's bottom edge and the music / settings buttons at its top edge, like the menu's panel (fluid themes).
- **Server browser**: leaving "History" for World / Favorites shows the normal list again at once (the "Last visit" column and the history's order stayed until the list was refreshed).
- **"Retry" on "Syncing... / Waiting"** also appears after joining with a double click on the server (only the Join / Spectate buttons counted).
- **Chat window (F5)**: the "Say:" line uses the chat font like the lines above it (it was bold).
- **UI scale**: sizes that do not fit the window's shape say so in the list ("150 % (102 % fits)") instead of silently doing nothing.
- Fixed: the copy of the page for a read-only game folder did not mark the shipped themes and did not remove the copies of older versions (three wrong paths, since 1.0.98).

### 1.0.100 - 2026-12-14
- **Server browser: grouping works at once**, also when the table was sorted by a column header (the table re-sorted the group headings in with the servers; the game's column order now applies inside the groups).
- **MXB Runtime Fixes 1.0.7**: the menu animation length is found by patterns that must match exactly once and now **works in the standalone game, too**; config and logs go to `%LOCALAPPDATA%\MXBRuntimeFixes` when the game folder is protected (they were silently lost). The uninstaller removes that folder with MXB Runtime Fixes.

### 1.0.99 - 2026-12-14
- **First-start window: "Off - nothing is sent" now really is**: it also switches off the sharing of the server list (it stayed on).
- **Installer and uninstaller keep your own themes**: the installer overwrites an older install file by file instead of deleting its folder (your themes in `web\themes` stay); the uninstaller moves your own themes to `Documents\PiBoSo\MX Bikes\MXB-UI themes (kept)` before removing the folder. A part you do not choose in the installer (TrackTalk, Runtime Fixes) is no longer installed by the first update.
- **Update window:** an update of another plugin is no longer ticked by default (MXB-UI, TrackTalk and Runtime Fixes are).
- **MXB TrackTalk 1.0.24**: the card key (I) and the mute key (Ctrl+M) are read only while the game is in front (they were read first and thrown away); the game's `sendto` is swapped only after the slot was checked to hold `ws2_32`'s real `sendto` - else it is left alone.
- **Documentation corrected after a strict pre-release check** (MXB Facts rules, run by our own agents): the Safety page, TrackTalk's and Runtime Fixes' pages now state what the code does where they were too rosy or silent - the hidden Edge helper for YouTube (debugging port on 127.0.0.1, injected script, consent click), the PowerShell helper of "Restart now", places that use fixed offsets or export names instead of byte patterns, hooks on the Steam overlay and the controller plugin, keys read before the focus test, the status line TrackTalk sends (on every change, with "transmitting now"), TrackTalk's browser engine running while it is off, an installer that always asks for administrator rights, the menu animation fix's looser check (and that it stays off in the standalone game), the Public riders' Steam IDs the service returns.

### 1.0.98 - 2026-12-14
- **A new installation in a protected game folder (C:\Program Files ...) showed the menus without the game's graphics** (no logo, no buttons, Arial instead of the game font): the plugin makes the graphics from your own `ui.pkz` into its web folder, and a game that is not run as administrator may not write there. Now the page runs from a copy of the web files in `%LOCALAPPDATA%\MXBikesHtmlUI\web\<version>\` whenever the installation's folder is read-only, and the graphics are made there (found with a test installation on a clean game).
- **Online Services wait for your choice also on an upgrade**: the first-start window held them back only on a brand-new installation; an installation from an older version (or one whose settings were reset) sent presence and the server list from the first frame. Now nothing is sent until the window has been answered (agree / anonymous / off) - and when no settings file can be written, nothing is sent at all.
- **Online Services send only while you are on a multiplayer server**: in the menus a presence message (install id, version, nickname) was still sent every few minutes, although the note says "while you are on a server". It is gone; when you leave a server the service is told once.
- "Anonymous" is described exactly: it leaves out your Steam ID and avatar - your rider name and number are in the event's rider list every player sees, and are sent.
- **The local helper for Spotify (127.0.0.1:8765) is only started for a player who entered a Spotify client id** - before, the socket was open at every start for everybody.
- **MXB TrackTalk 1.0.23**: the game's `sendto` is watched only while TrackTalk is switched on (before: always); the log is moved aside above 1 MB; the program name in its requests shows the real version. Documentation made complete: what is sent (install id, Steam ID, name, the status line every 10 s, your public IP to the riders in the room and the STUN server), what is kept on disk, that the microphone device stays open (muted) while you are not riding.
- **MXB Runtime Fixes 1.0.6**: documentation made complete (how spots are found and checked, the process-wide `CreateFile` hook, the stall profiler, the F7 menu without MXB-UI, `stalls.log`), the log is limited, MXBMRP3's licence text added.
- **New page "Privacy & Safety"** (documentation / website): every connection with its switch, what listens, identifiers, files, every change to the game and why, updates and their signature, third-party parts, defaults, and what is not perfect.
- **An installer and an uninstaller** (Stable releases will offer both next to the ZIP): `MXB-UI-Setup.exe` is a wizard (NSIS) that finds the game, lets you choose MXB-UI / MXB TrackTalk / MXB Runtime Fixes (preselected) and installs them into `plugins\`, with `Uninstall MXB-UI.exe` next to them and one "Installed apps" entry. The uninstaller asks which parts go and - separately, ticked by default - whether your settings and data go too; it removes only the files and folders it names, and never your music or downloads. The ZIP stays what it was: the `plugins` folder to copy into the game folder (a preview 1.0.98 ZIP briefly contained script files for this - they are gone again; nothing is installed through a script).
- Licence texts: MXBMRP3's (MIT) and the icon's MIT text added; the notes now say that the theme previews and the website editor show the game (PiBoSo's property).

### 1.0.97 - 2026-12-14
- **Settings file**: what the interface remembers (favourites, server history and filters, language, on-screen keyboard, button icons, display ratio, menu sound route, table sorting, UI scale) is now also kept in a file, `Documents\PiBoSo\MX Bikes\mxb-ui\store\ui-settings.js` (next to `settings.ini`). It survives a deleted WebView profile or a reinstall, can be copied to another PC as a backup, and can be edited by hand while the game is closed. The file is read before the interface starts and is the master; the first start with this version writes your current settings into it, so nothing is lost.
- **UI scale** (Settings > Interface, themes mxbui-original / mxbui-dark): 80 - 200 % for the menu pages (not while riding or in a replay). Above 100 % only as far as the window has room: a 16:9 window stays at 100 %, a wider one (21:9, 32:9) can go up to about 130 % and more. Smaller sizes give the pages more room.
- (1.0.96 was a tag without changes - this is the release.)

### 1.0.95 - 2026-12-14
- Server browser: while a filter is set, the **Filter ...** button is lit in the theme's active colour and shows the number ("Filter (2) ...") - also after a restart, because the filters are remembered (class, track, hide options, session, ping, order, grouping, own words).
- The own words are saved while you type; the window's list refreshes when you leave the field.

### 1.0.94 - 2026-12-14
- Server browser, filter bar reworked: no extra rows any more. Class and track sit in the free room next to "Host World"; the button **Filter ...** (same look as Refresh / Info, the number of active filters in its text) opens a window with everything else: hide full / password / spam / rude names, session, ping, order, grouping, and the own words to hide as a multi-line field. The window shows how many servers are left and has Reset.

### 1.0.93 - 2026-12-14
- Server browser filter bar: less crowded - two rows with more room (class, track, session, ping, order, grouping and Reset on the first; "Hide" options and the word list on the second).
- Dropdowns (all pages): the text stays inside the field's own box, it no longer runs out under the arrow.

### 1.0.92 - 2026-12-14
- **Server browser - History**: a new tab remembers the servers you joined (the last 80, newest first); servers that are online show their current players and ping and join with a double click, the ones that are not are dimmed with "Last visit". Quick re-join of the server you were on yesterday.
- **Server browser - filter bar and order** under the tabs: class, track, session, ping, order (game order, most riders, lowest ping, running first, name A-Z, best choice), grouping by provider (folding headings with the server count), hide full / password servers, a spam filter (shouting, endless symbols, ad texts), a language filter for rude words (own word list, editable) and a reset. The choices are remembered.
- **Chat log (F5)**: pressing T writes in the log itself - an own "Say:" line at the bottom of the log; the messages at the top are hidden while the log is open.
- **Replay**: the standings table is selectable (mouse, keyboard, controller) with a visible highlight, and the whole replay UI is controllable with a pad: LB / RB previous / next rider, X play / pause, Y camera, LT / RT rewind / fast forward, up / down in the table, A selects. A hint bar shows the keys while a pad is used.
- The menu animation length fix moved to **MXB Runtime Fixes 1.0.5** (module "Menu animation length", on by default): the 3D menu animation plays exactly once, start to end. MXB-UI no longer contains it - update Runtime Fixes with the update window.
- New texts translated in all languages.

### 1.0.91 - 2026-12-14
- Better chat: polls in the chat's style - setting "Poll design" on the page Chat: like the game, **Card** (top centre: a "Poll" tag, who asked, the question, the vote keys and your vote), **Compact** (one line under the chat) or **Banner** (wide at the top centre, big buttons). On the track and in the pit (Yes / No still work with mouse, keyboard and controller), in the background, corner radius and shape of the chat messages. The modern chat starts with Card, the classic one like the game.
- On the track the mouse pointer only shows while you move the mouse (and 2.5 s after) - it no longer stands in the picture while riding.
- MXB TrackTalk 1.0.22: the voice chat works only while riding - in the pit menus, a replay or when spectating (also a server's live replay) the microphone is closed and nobody is heard; the room stays joined, so the voice is there at once on the track. The microphone test on the settings page works everywhere.

### 1.0.90 - 2026-12-14
- Replay (also the live replay on a server): the red info button showed "Connecting to the server ..." over the Rider row - that text belongs only to the connection window.
- Replay: no MXB TrackTalk badges / card over it any more - the replay counted as "on the track" (MXB TrackTalk 1.0.21: draws its badges and card only while riding - not in a replay and not when spectating, which is what the live replay on a server is; also without MXB-UI. MXB-UI hides its voice list there too).
- Theme mxbui-original / mxbui-dark: a settings tab whose text is too long widens the whole tab column (the panel gets narrower) instead of being cut.
- Windows scaling (e.g. 300 % with "High DPI scaling: Application" for mxbikes.exe): the interface is drawn 1:1 in the game's picture also on the fallback path over the game window - it showed as a quarter in the top left.
- Texts that fit their fields: also checked when a font has finished loading and after the window changed size.

### 1.0.89 - 2026-12-14
- Themes cleaned up: MXB-UI now has two themes of its own, **mxbui-original** (the original look as the new adaptive layout with every improvement - the former test theme mxbui) and **mxbui-dark** (the same in dark), next to the game's look **original** and **original-html**. The old themes original-mxbui and dark-mxbui are gone - a player who had chosen one of them gets mxbui-original / mxbui-dark automatically, and themes made on top of them (UI editor) keep working on the new ones.
- New installations start with mxbui-original.

### 1.0.88 - 2026-12-14
- Theme mxbui: the texts use the game's real typeface, Enter Sansman Bold Italic (included with its licence), and Arial Bold for the data font - drawn by the browser, sharp at every size, placed and sized like the game's own letters (measured against its font pictures). Lists (server browser, results ...) too.
- Theme mxbui: texts fit their fields. A text that is too long makes its element wider where there is room: a button at the end of a bar or a heading grows into the free space, and a label in front of its control widens the label column of the whole panel - the controls move right together and the rows stay in line. Only where there is no room the text gets a slightly smaller font (down to 75 %). With the English texts at 16:9 the layout stays as it is (a few texts get a slightly smaller font where the real typeface is a little wider than the game's letters). Values of spinners and dropdowns fit as well (e.g. "Game default (grey)" in the plugin window).
- New test theme **mxbui-dark**: the modern layout of mxbui in the dark palette of dark-mxbui (both dark themes use the same palette file).
- Settings > Interface: the controller hint shows all three prompts again ("Open keyboard" was cut off - the line sat half its width too far left).
- The plugin window (F8) always lies above the main menu's widgets - the MXB-Mods widget could draw over it.
- Theme mxbui: error and info popups (Corrupted Paints, Error, missing bikes / track, login error) lie above the main menu's widgets and dim them, and their single "Close" button has its text in the middle like in original-mxbui.

### 1.0.87 - 2026-12-14
- Chat: the line you typed empties right after Enter (it stayed until a second Enter - which sent the message a second time). All text fields take the game's answer after Enter.
- Better chat: no empty lines between MXB-UI's notes and the server's messages (the game's blank lines are left out).
- Theme mxbui: the rows of a plugin page (Settings > Plugins) scroll smoothly again - they are placed like in the other themes instead of being laid out anew on every scroll step (they jumped and left a gap at the top).

### 1.0.86 - 2026-12-13
- MXB-Mods browser in borderless full screen: the site shows again while the game has the focus (only the toolbar showed, the site came when the game lost the focus). The browser is drawn into the game's frame like the rest of MXB-UI; the mouse goes to it over its area.
- The settings bar (music, gear) hides while the MXB-Mods browser is open - it lay over the browser's toolbar.
- Polish: MXB-UI's own texts without Polish special letters (like the game's Polish translation - the game fonts do not have them; they showed in another font or broken, e.g. "Wyl.").

### 1.0.85 - 2026-12-13
- MXB-UI's own texts come in the languages the MX Bikes community plays the game in: English, German, French, Spanish, Italian, Portuguese, Russian, Finnish and Polish (these have game translations on mxb-mods.com, Polish follows). The other packs were removed - with one of them chosen, MXB-UI shows English.
- Portuguese is now Brazilian Portuguese, like the game's community translation (tela, arquivo, salvar ...).

### 1.0.84 - 2026-12-13
- Chat switched off: no more false alarm on servers with the chat on. The game keeps a hidden "Chat Disabled" line in the pit's event info on every server and only shows it when the chat is really off - MXB-UI counted the hidden line too ("Chat is disabled on this server." everywhere, the chat key blocked).
- Better chat: MXB-UI's own notes (TrackTalk connecting / connected, chat disabled) stand in time order between the server's lines - a later line such as "! mox connected" is below them, not above. Back in the main menu they are cleared, so the next server starts with an empty chat.

### 1.0.83 - 2026-12-13
- Theme mxbui, Display ratio (fixed shape or Game): the main menu follows it as well - its menu column hung at the window's left edge and the Now playing note at its bottom left; now both sit in the page area like the rest.

### 1.0.82 - 2026-12-13
- Settings > Interface: the controller hint (Open keyboard / Search / Layout) stays centred under the Controller settings for every icon set - it moved sideways when switching between Xbox and PlayStation (its offset was computed for the button names, which are longer on PlayStation).

### 1.0.81 - 2026-12-13
- Controller prompts on buttons (Yes / No of "Discard changes?", Back, Done, the tabs) sit beside the button's text again - since 1.0.69 (game font drawn as a picture) they stood at the button's left edge, over "Yes". All themes.
- Open dropdown lists are as wide as their longest entry (no cut entries such as "Game (follows the game's screen ratio)"), stay inside the window and open upwards when there is no room below. All themes.
- Settings > Interface > Updates: "Checked ..." starts under "Up to date" (it was indented for no reason).
- Theme mxbui: the tabs "Interface" / "Plugins" are as wide as the game's tabs (the game's own tab width overwrote the theme's); on wide windows the Interface and Controller columns grow side by side - the buttons fill their column, the controller hint stays centred under the Controller settings.

### 1.0.80 - 2026-12-13
- Settings > Interface: the hint under the on-screen keyboard setting (A Open keyboard, Y Search, View Layout) was drawn extra bold and extra slanted (the game font got a second bold / italic on top) - now like the other texts.

### 1.0.79 - 2026-12-13
- **New test theme "mxbui"** (Settings > Interface, pick it and Apply): every page rebuilt with Flexbox / Grid instead of fixed coordinates, and it looks exactly like the original at 16:9 (measured: 130 of 134 recorded pages differ by less than 0.3 % of the pixels from original-mxbui, the rest sit behind other widgets). The difference shows at other window shapes: on 21:9 / 5:4 the panels, lists and columns use the extra space, controls keep their size, the main menu column stays at the left edge. All dialogs of the game and MXB-UI's own pages (Menus, Plugins, plugin window) are done; the small widgets of the main menu (MXB-Mods, Now playing, Scene, welcome) follow.
- **Display ratio** (Settings > Interface, themes with the fluid layout): Auto (follows the window), Game (follows the game's Screen ratio from Graphics - the value last seen there), or a fixed shape (4:3, 5:4, 16:10, 15:9, 16:9, 21:9, 32:9). The pages then use a centred area of that shape.
- The typeface of the game's menus, "Enter Sansman" (freeware by Digital Graphic Labs), is included with its licence in web/fonts; the themes will use it as a real font.
- Internal: tools/mxbui-shot.js renders recorded pages in any window size, compares themes pixel by pixel and audits the layout.

### 1.0.78 - 2026-12-13
- Server browser: the explanation of the columns (D, P, Comp, Cat ...) appears only while the mouse is over the column headers - over the rows it covered the list all the time.

### 1.0.77 - 2026-12-13
- Server browser, World tab: the game (and the whole PC) froze while the list filled, up to a reload of the page. Since 1.0.71 every letter of a list was drawn with its own soft-edge filter - thousands of filter passes per redraw. Each text is now drawn once with the soft edges and only copied after that (same look; tested: 175 frames/s instead of 9 with 25 s stalls).

### 1.0.76 - 2026-12-13
- TAB player view: new **Mic** column with MXB TrackTalk - mute a rider for you with its microphone button, M or the controller's X (riders without TrackTalk show "-"). The same setting as 0 % on TrackTalk's Riders page.
- MXB TrackTalk 1.0.20: voice range 5-50 m (was 10-100 m), default 30 m; the TAB view, the card and the settings use the same limits.
- Music plays on while you join a server and stops in the pit (it stopped already on "Join").
- Chat switched off on a server: the chat key and the quick chat show a short note "Chat is disabled on this server." on the screen; the note in the chat comes once per server (it came again every time you went back to the pit).
- TAB player view opens again right after switching back to the game with Alt+Tab (it needed Esc, Esc first).
- The plugin window (float) is drawn over the MXB-Mods widget instead of pushing it aside.
- Settings bar and TAB view: the first and last letters of the italic game font are no longer cut.

### 1.0.75 - 2026-12-13
- Updates: the "Installing the update" window closes by itself also when a plugin is installed within a second or two (it could stay for good); after MXB-UI's own update it no longer asks again for a plugin installed a moment before.
- Music plays in the menus only: it pauses when you enter a server (not only on the track). The option is called "Only in the menus".
- Music: after a theme change / reload the same song of a YouTube playlist plays on at its place (it started another one).
- Chat switched off on a server: the game no longer gets its chat key ("Say:" still opened and a message could be sent), a chat line that opens anyway is closed, the pit's chat field is gone, and the note comes as soon as it is known.
- Main menu: the MXB-Mods widget and the settings bar come back right after the idle showcase; the MXB-Mods widget stays next to the open side menu (3 cards).
- Plugin window: Undock and Close are two icon buttons in the title row; one spacing rhythm for all rows of the plugin pages (headings, notes, buttons).

### 1.0.74 - 2026-12-13
- Settings bar of the main menu rebuilt as real HTML (flex): it follows its content - a long title ends in "...", nothing overlaps - in the theme's modal surface and the game's table font; reachable with the controller (the volume like every slider: A, then left/right).
- Degree sign and the other Latin-1 symbols (20 deg in the scene's camera rows) are drawn by the fallback font instead of the game font's empty box.
- Plugin window: Undock / Close as wide as their translated text ("Abdocken" ran over its button); a full-width button with a long text gets a smaller font instead of being cut.
- The scene page's note is translated (it was put together at run time).

### 1.0.73 - 2026-12-13
- Chat switched off: also recognised while the pit shows another tab (the event info is read from the game's dialogs even when it is not on the screen) - only on a server's pages.

### 1.0.72 - 2026-12-13
- Chat switched off on a server: recognised in every game language - by the game's own text ("Chat Disabled", "Chat deaktiviert" ...), from the pit's event info already, not only from the server's answer in the chat (tested on our own server: the German "! Chat deaktiviert" was not recognised before). The pit's chat field is then greyed out; on the track the chat key shows the note; the server's line stays on its own.

### 1.0.71 - 2026-12-13
- MXB-UI settings bar top right in the main menu (like the player's mockup, in the colours of the active theme): a gear opens MXB-UI's side menu (scene, music, chat ...) - the "Scene" button of the main menu moved into it. Next to it the music: while a song is loaded cover, Now Playing, title, artist, Previous / Play-Pause / Next, a volume slider and a mute button; else a single button with a music note that starts the music. Only with the music module on.
- Text: soft edges like the game's own (it draws its font atlas scaled down with mipmaps) instead of jagged ones.
- Music: "Pause on the track" works again (1.0.69 swallowed the command).
- Chat: "TrackTalk: connecting ..." no longer twice in a row.
- MXB TrackTalk 1.0.19: on a server in your own network (LAN) TrackTalk sends its port; the voice service finds the server by your public address (or gives a LAN room) - before, LAN servers with a common name never got a room ("ambiguous"). A failed room request is retried after 30 s instead of 60 s.

### 1.0.70 - 2026-12-13- Text was jagged / pixelated in 1.0.69 (most visible in window mode): the game's font atlas is much larger than the text and was scaled down without smoothing - now smooth again, still in the game's weight.

### 1.0.69 - 2026-12-13
- Text looks like the game's own again: labels are drawn from the game's font atlas the way the game draws it (the traced vector font looked bolder - measured 13.6 % more bright pixels in the main menu, now 3.9 %). Input fields and the chat keep the vector font.
- Version list (Ctrl+V) on top of everything - the MXB-Mods widget no longer covers it.
- Music: a "Music" button top right in the main menu opens the song with Previous / Play-Pause / Next, the timeline and a volume slider; the box follows song changes while it is open.
- Music plays on when the theme changes (or the interface reloads): same song, same position.
- Music page sorted into sections (Now playing, Source, Playback, Game start, Display); Previous / Play / Next in one row.
- Plugin settings: buttons grow with their (translated) text instead of cutting it; plugins can put buttons next to each other ("inline": true).
- Chat: Esc in the open chat line only closes the chat - a second Esc opens the menu.
- Chat switched off on a server: the game's "Chat Disabled" line is no longer glued to your own message; the chat key then shows "Chat is disabled on this server." (better chat), a Backspace right after it no longer opens the pause menu, quick chat stays closed.

### 1.0.68 - 2026-12-13- Controller / keyboard: sliders, arrow fields and dropdowns with arrows change only after A (green ring) on every page - also in Bike Selection; on a yellow (only focused) control left/right no longer change the value.
- The interface in the game's picture is taken pixel for pixel (no smoothing while it is as big as the window).

### 1.0.67 - 2026-12-13
- The interface is now drawn into the game's own picture, like the Steam overlay: it shows in every display mode - also borderless full screen on a monitor at the graphics card, where it was invisible while the game was in front (reported: RTX 4070, 3440x1440) - and is part of screenshots and game capture. Where that is not possible (Windows 10 before version 1903) it is laid over the game window as before.
- Removed the test options layer_window and fs_gap (htmlui.ini) - no longer needed.

### 1.0.66 - 2026-12-13
- Borderless full screen on a monitor at the graphics card: new test option fs_gap in htmlui.ini (fs_gap=1 with layer_window=0) - the borderless game window is made 1 pixel lower than the monitor, so the graphics driver no longer shows it directly and the interface stays visible while the game is in front.

### 1.0.65 - 2026-12-13
- layer_window=2 / 3: the keyboard works again (arrows, Esc) - the layer window never keeps the focus, it hands it straight back to the game, and counts as the game being in front.

### 1.0.64 - 2026-12-13
- Borderless full screen on a monitor at the graphics card (reported: RTX 4070, the interface invisible while the game is in front): two more ways to try in htmlui.ini - layer_window=2 a normal window over the game (the mouse still reaches the game), layer_window=3 the same, kept on top while the game is in front.

### 1.0.63 - 2026-12-13
- Borderless window that fills the monitor (e.g. 3440x1440): the interface was invisible while the game was in front (Windows showed the game's frame directly) and only appeared with something else on top. There the interface now lives in a click-through window of its own over the game; windowed stays as it was. htmlui.ini layer_window=0 switches this off.
- Plugin settings: arrows and dropdowns as wide as their text needs (up to the page's edge); what still does not fit runs back and forth in its field instead of being cut.
- Quick chat overview: the direction marks are dark D-pads with the red direction, without a box (1.0.62 put them on cut grey boxes).

### 1.0.62 - 2026-12-13
- Settings > Interface: the controller hint shows the button icons of your set (A / Y / View); Apply and Open theme folder end flush with the theme list; the Updates row no longer prints the notes over "Checked" (they are in the update window).
- Chat > Quick chat overview: the direction marks are readable (small dark keys - the white D-pads vanished on the light list), the D-pad sits in the middle.
- Plugin settings: with a dropdown open, the mouse wheel scrolls its list, not the page behind it.

### 1.0.61 - 2026-12-13
- Spotify sign-in: "The sign-in did not come from MXB-UI (state)" no longer happens when Connect was pressed twice or MXB-UI reloaded meanwhile (an update): the open sign-ins are kept (encrypted) until they are used. After updating, restart the game once before connecting.
- Music: the volume setting works again (it never reached the player). Pause / play continue at once at the set volume - only the start fades in.
- Ctrl+V in a text field pastes, without switching the version badge on. The badge sits above the bottom bar (no longer under "Done"), on its own dark surface, without MXB-UI twice.
- MXB TrackTalk and MXB Runtime Fixes from before the update interface (TrackTalk up to 1.0.14, Runtime Fixes up to 1.0.3) are offered in the update window too - they were stuck on their version.

### 1.0.60 - 2026-12-13
- "Now playing" is a small note bottom left again by default (like the old UI): it fades in at every new song for a few seconds. The box with the buttons stays a choice (Settings > Music > Style: top right / bottom right).
- Spotify plays on another device when the game starts: a note bottom left asks Take it over / Leave it (before: only on the settings page).
- Spotify: back to an app of your own (Spotify lets an app's developer unlock only a few accounts). The Music page and the User Guide explain the setup step by step (about 2 minutes), with a button that opens developer.spotify.com.

### 1.0.59 - 2026-12-13
- Spotify works without setting anything up: MXB-UI's own Spotify app is used ("Connect with Spotify" at once). Your own app (Client ID) stays possible, under "Own Spotify app (optional)".
- "Now playing" shows top right by default, so the MXB-Mods widget at the bottom keeps its full width. Settings > Music: Position (top right / bottom right).

### 1.0.58 - 2026-12-12
- Music: the start playlist plays again at the game start, with "Now playing". Its start command came before the interface had loaded and was lost - messages of the modules now wait until the page is ready.
- MXB-Mods in the main menu: its header no longer overlaps while "Now playing" makes it narrower (shorter browse button, narrower tabs); the browse button is as wide as its text in every language.

### 1.0.57 - 2026-12-12
- YouTube plays privately: no YouTube sign-in any more; the ad and tracking addresses of YouTube / Google are never loaded (MXB-UI's WebView also uses Edge's strict tracking prevention); videos YouTube does not allow embedded play in a hidden Microsoft Edge InPrivate window that keeps nothing (no cookies, no history).
- Game check boxes inside a theme's layout run on as well ("Schaltvorspannung" was still cut in 1.0.53).

### 1.0.56 - 2026-12-12
- MXB TrackTalk 1.0.18: leaving a server, switching TrackTalk off or closing the game frees your race number in the voice service at once (before: after up to 10 minutes).

### 1.0.55 - 2026-12-12
- MXB TrackTalk 1.0.17: off on a new installation. At its first start MXB-UI opens its setup window in the main menu (after the welcome dialog): what TrackTalk is, switch it on, microphone, how to talk, push-to-talk key, live level, Done. Players who already use it see nothing new. Without MXB-UI: hold the card key (I) on the track for a second to switch it on or off.
- Plugin interface 2: `ShowWindow` - a plugin may ask once for MXB-UI's plugin window on one of its pages (e.g. a first-start setup).
- Plugin settings: long labels and notes are translated as a whole before they are broken into lines ("Mikrofon-Gerät:" instead of "Mikrofon device:").

### 1.0.54 - 2026-12-12
- MXB TrackTalk 1.0.16: updates only through MXB-UI's update window. Without MXB-UI it no longer downloads or installs anything by itself (its settings keep working: the TrackTalk card with I on the track); a new version then comes from GitHub or mxb-mods.com.

### 1.0.53 - 2026-12-12
- Italic text no longer loses the corner of its first letter (the slant reaching out of its box: "Design:", "Sprache:" in the welcome dialog, and everywhere else a text starts at the edge of its box).
- Game check boxes with a longer translation run on like in the game instead of being cut ("Schaltvorspannung").
- MXB TrackTalk / MXB Runtime Fixes deleted or disabled right after installing MXB-UI: the first update no longer brings them back (only MXB-UI's own updates install them again when they are there).

### 1.0.52 - 2026-12-12
- Welcome dialog in a new order: what you get first, then Online Services and Updates; your interface on the right. A check box text over two lines: the second line in line with the first.

### 1.0.51 - 2026-12-12
- Language "Auto" follows the game (Profile > Language): the game in English = MXB-UI in English, whatever language Windows has. A language without a translation: English. Only a language file that cannot be recognised at all falls back to the Windows language.

### 1.0.50 - 2026-12-12
- Welcome dialog, rearranged: left Online Services - what they are for, how you show up (public / anonymous / off) and a box you tick to agree ("Let's ride" stays locked until you agree or choose Off, and a new installation sends nothing before), then the update channel and what you get; right your interface - preview, theme, background and now the language.
- Update window: grows with what is new (with a minimum size), every text in your language, also in the dark themes.
- Translations: tooltips and values of the settings pages ("76 deg (default)", "1 degree per click ..."), labels with a colon, the thank-you line.

### 1.0.49 - 2026-12-12
- The restart window after plugin updates in every language (also when several plugins were updated).

### 1.0.48 - 2026-12-12
- Restart or not, decided in one place: a plugin's update can say it needs a restart (shown before installing), a plugin can report after installing whether it took the update over while the game runs, and a replaced plugin file the game has loaded counts too. If any installed update needs it, ONE restart window ("Restart now" / "Later") names them all.
- MXB TrackTalk 1.0.15 and MXB Runtime Fixes 1.0.4 announce themselves to the update window.
- One update window for all plugins: MXB-UI checks MXB TrackTalk, MXB Runtime Fixes and any plugin that uses its new update interface (`MXBUI_UpdateInfo` in mxbui_plugin_api.h) together with itself, and lists every update with a tick - "Install selected", "Later", "Skip these versions". Settings > Interface > Updates shows plugin updates too. MXB TrackTalk and MXB Runtime Fixes no longer come inside MXB-UI's update: each has its own signed package, and you choose.
- Better chat no longer searches the game's memory for Steam IDs: Steam names and avatars come for you (Steam tells your own ID) and for MXB-UI riders who show themselves through Online Services (each sends only his own). A test as a spectator on a full server found no other rider's ID there anyway.
- Interface page: Credits & licenses and Report a problem at the bottom edge.
- The game's own dialogs: a text longer than its box runs on like in the game instead of being cut (German "Abstimmungen deaktiviert", "Strecke zurücksetzen"); the values "On" / "Off" that the game writes in English in every language follow MXB-UI's language (German: An / Aus).

### 1.0.47 - 2026-12-12
- MXB-UI speaks your language: all its own texts - pages, popups, the welcome dialog, the settings pages of MXB-UI, MXB TrackTalk and MXB Runtime Fixes - in 27 languages (English, German, Dutch, Danish, Swedish, Norwegian, French, Spanish, Italian, Portuguese, Romanian, Polish, Czech, Slovak, Slovenian, Croatian, Serbian, Russian, Ukrainian, Bulgarian, Greek, Turkish, Hungarian, Finnish, Estonian, Latvian, Lithuanian). Auto follows the game's language file (also modded ones like German, de, de-DE, francais ...), and while the game is in English the Windows language; Settings > Interface > MXB-UI language chooses one. Quick chat messages stay as they are.
- The Interface page, rearranged: Theme across the top (list, preview, Apply), Interface and Controller side by side with dropdowns instead of buttons that cycle, Updates in one row, Credits & licenses in a window of their own, Report a problem.
- MXB-Mods browser: other sites' sign-in pages (Discord, Google, Steam) no longer open inside the game - mxb-mods.com signs in with a code from your own browser.

### 1.0.46 - 2026-12-12
- Welcome dialog tidied up: the three preview views are tabs on top of the picture, the choices sit closer together, and where to change things later is one line in the bottom bar (Online Services: Settings > Plugins > MXB-UI > Online).

### 1.0.45 - 2026-12-12
- The tabs Interface and Plugins follow the game's language (German: Oberfläche); German texts with proper umlauts.

### 1.0.44 - 2026-12-12
- The settings tab "Menus" is called "Interface".
- Welcome dialog: where to change things later is said correctly (theme, background and updates: Settings > Interface; Online Services: F8 > MXB-UI > Online).

### 1.0.43 - 2026-12-11
- Clear roles: MXB TrackTalk runs the voice chat on its own - MXB TrackTalk 1.0.14 always gets its voice room itself, also with MXB-UI (connected about 10 s after joining, as before). MXB-UI no longer hands out voice tokens (the export MXBUI_VoiceInfo is gone); its Online Services are only for the live server browser, live values and avatars. MXB-UI still shows TrackTalk in its views (riders in voice, talking, range - read from TrackTalk) and the TrackTalk riders per server in the server browser.
- Welcome dialog and Online page: the texts say what Online Services are for without TrackTalk.

### 1.0.42 - 2026-12-11
- Online Services: three choices - Public (default), Anonymous and Off. Anonymous now sends no Steam ID at all (only a random id of the installation). The welcome dialog explains what Online Services are for and offers the three.
- MXB Runtime Fixes 1.0.3: the module for protected mod archives is called "Fast archive reading".

### 1.0.41 - 2026-12-11
- Security: the local Spotify sign-in address no longer does anything for an answer that is not the sign-in MXB-UI started (it used to restart the Spotify player and reload the playlists even then).
- YouTube sign-in: MXB-UI's player script is removed before Google's sign-in page opens and is never put into it.
- Docs and the Online page say exactly what Online Services send: every 15 s while lap times change, the event's timing (positions, laps, lap times, gaps); with Anonymous your Steam ID is still sent but shown nowhere. The removal steps name every folder.
- MXB TrackTalk 1.0.13: a key pressed in another program is no longer written to the log; all settings in a new settings.ini; a missing Stable release is logged as such; the import-table watch on sendto is documented; licence texts of Inter and the MinGW-w64 runtime.
- MXB Runtime Fixes 1.0.2: loads.log is trimmed; licence texts of the MinGW-w64 runtime; docs corrected.
- The licences folder has the MinGW-w64 runtime's licence texts.

### 1.0.40 - 2026-12-11
- MXB TrackTalk 1.0.12: the voice service shows its operator your race number, name and Steam ID again (memory only, while you are connected), so abuse can be reported - besides the settings and connection quality since 1.0.11. The About text and the docs say so.

### 1.0.39 - 2026-12-11
- MXB TrackTalk 1.0.11: your microphone sends only while the game window is in front - in push to talk, voice activation and always on (new option "Talk while the game is in the background", off by default). The voice service gets an anonymous status only: no name, no Steam ID, no race numbers - plugin version, settings, how many links work and their round trip / loss.

### 1.0.38 - 2026-12-11
- The game's own graphics, fonts and texts are no longer in the download: MXB-UI makes them at its first start from your game's `ui.pkz` (under a second, again only when the game's files change). Same pictures and fonts as before; the vector fonts are traced by the plugin itself.

### 1.0.37 - 2026-12-11
- MXB TrackTalk 1.0.10: push to talk only while the game window is in front - a key held in another program no longer opens the microphone. The status sent to the voice service no longer lists the riders in your range (it was only shown to its operator; proximity is decided on your PC). The About text and the docs say what the voice service keeps (a short status per rider, in memory).
- MXB Runtime Fixes 1.0.1: the two crash fixes inside the physics (rider position, thin fence) are in a new section "Possible gameplay changes (might cause online bans - use wisely)" and are off by default - also switched off once in existing settings.
- Licences: the third-party notices, the WebView2 licence and notice, and the licences of MXB Runtime Fixes ship in the plugin's `licenses` folder; the MinGW-w64 runtime is credited.

### 1.0.36 - 2026-12-11
- Security: the local Spotify sign-in page (127.0.0.1:8765) takes only the answer to a sign-in MXB-UI started, and shows no text from the address unescaped - a web page in your browser could put its own text (and script) into that page.

### 1.0.35 - 2026-12-11
- MXB TrackTalk 1.0.9: on a server in your own network it is connected before you reach the pits (about 11 s after Join instead of 33 s) - it waits at most 10 s for a public address, then finds the room by the server name. "No microphone" is logged once instead of ten times a second.

### 1.0.34 - 2026-12-11
- Server browser: favourite servers (issue #12). A star in front of every server name in the World list - outlined, or gold for a favourite; a click on it switches. A new tab "Favorites" next to Local / World shows only your favourites. The last tab (World / Favorites) and your favourites are remembered. No favourites yet: a note how it works; favourites set, none online: "Your favorite servers seem to be offline". In every theme.

### 1.0.33 - 2026-12-11
- The TrackTalk lines in the chat (1.0.32) really show now - the page did not pass them on to the chat.

### 1.0.32 - 2026-12-11
- Chat (module "Chat"): MXB TrackTalk's connection as your own blue line, only on your PC - "TrackTalk: connecting ...", "TrackTalk: connected" and "connection lost - reconnecting ...". Already in the pits, so you see when the voice room is ready (the TrackTalk card only shows on the track).

### 1.0.31 - 2026-12-11
- Password fields: the eye takes the field's text colour (in every theme, also while typing).

### 1.0.30 - 2026-12-11
- MXB TrackTalk 1.0.8: without MXB-UI it no longer waits 10 s for MXB-UI's voice room - it finds the room itself at once (TrackTalk works on its own; with MXB-UI the settings, the card in your theme and the updates are just more convenient).

### 1.0.29 - 2026-12-11
- Password fields show * again in every theme - also the game's own ones (server browser World / LAN, the join window, Host setup), which the game does not mark as password fields - with an eye at the right end to show / hide the password.

### 1.0.28 - 2026-12-11
- MXB TrackTalk connects in the pits now (issue #10): MXB-UI never found the server address while TrackTalk was running - TrackTalk watches the game's packets in between, and MXB-UI took them for someone else's. So the voice room came only from TrackTalk's own way, up to 40 s later. MXB-UI now counts every packet while you are on a server.
- MXB TrackTalk 1.0.7: on a server in your own network (no public address) it no longer waits 30 s for an address that cannot come - the room is found by the server name at once.

### 1.0.27 - 2026-12-11
- MXB TrackTalk connects sooner after joining a server: MXB-UI asks the service for the voice room at once when the server becomes known (within the service's 4 requests a minute) instead of waiting up to 15 s for its next turn - so the room is usually ready while you are still in the pits. Talking and hearing in the pits stay as before.

### 1.0.26 - 2026-12-11
- Game start: menu and 3D scene appear together again (the menu alone on black looked unfinished); the black wait - the game loading the rider and bike - now shows a small spinner.
- The log notes a loose `ui` folder next to `ui.pkz` in the game folder: the game takes its files instead of ui.pkz, and an old one can leave the classic interface empty (that was the cause in issue #9).

### 1.0.25 - 2026-12-11
- Classic interface (Settings > Menus, F9): the graphics module's menu effects step aside while the game shows its own menu (a safeguard: their end-of-frame pass could cover it).
- Game start: the menu is there right after the splash - the start curtain now lies under the menu (it covered the menu too: seconds of a black screen until the rider and bike were loaded). The 3D scene still fades in once it is ready.
- Main menu rider: one rider model switches between two levels of detail; it was linked anew on every call (a log line each time, and its pose captured again). Now kept per level of detail.

### 1.0.24 - 2026-12-11
- "Restart MX Bikes" after an update: shown at once in every menu (not only in the main menu), with a **Restart now** button - the game closes the normal way and starts again by itself (Steam through Steam, the standalone game from its exe). "Later" keeps playing.
- Report a problem: the screenshot of the game no longer shows "not available" when the picture takes longer - the window waits up to 3 s for it, and a picture finished after that is offered as soon as it is there.

### 1.0.23 - 2026-12-11
- MXB Runtime Fixes is really installed now: the update to 1.0.22 was unpacked by the older version, which did not know the new plugin, and 1.0.22 then took the step as done - mxb_fixes.dlo never reached the plugins folder and no "Restart MX Bikes" notice came. This update installs it (the notice asks for a game restart).

### 1.0.22 - 2026-12-11
- New: **MXB Runtime Fixes** comes with MXB-UI - a plugin of its own (`mxb_fixes.dlo`, own repository github.com/dmkrtz/mxb-runtime-fixes) for faster loading (INI cache for Best Laps, checksum, libdeflate, archive reading, archive RAM cache, mip levels on all cores, no splash minimum time) and the crash fixes. Every fix is used only where the game still has the slow or faulty code; hooked by another plugin or fixed by mxbfix: left alone. Its settings: Settings > Plugins > MXB Runtime Fixes. Installed by the update, used from the next game start; a player who deletes it does not get it back.
- The crash fixes moved from MXB-UI (page "Game fixes") into MXB Runtime Fixes; the page is gone.
- Settings > Plugins: MXB-UI's own plugins (MXB-UI, MXB TrackTalk, MXB Runtime Fixes) first, then the others.

### 1.0.21 - 2026-12-11
- Report a problem: new option "Send a screenshot of the game". The picture is taken the moment before the report window opens (the game and its menus, without the report window), at most 1600 pixels wide. Off by default - names on the screen stay visible on it; "Show what is sent" lists it. If the report service takes no picture, the report goes without it.

### 1.0.20 - 2026-12-11
- Dark theme: the rows of the game's tables (Best Laps, the pit tables, setups, replays ...) are light now - they were dark grey on dark and looked empty.
- Settings: Esc on the Plugins / Menus page leaves the Settings like on the game's own pages (it went to the last game page, e.g. MISC). The page comes back the next time the Settings open.
- Idle camera: the click that ends it no longer swallows the following clicks - a click on e.g. Settings right after it works again.

### 1.0.19 - 2026-12-11
- Best Laps: one click on the Category arrow is one step again. While the game was busy reading the records (seconds per category) the arrow kept repeating - up to 30 steps from one click. Arrow buttons now send the next step only after the game has answered the last one; when the game takes longer than a moment the repeat ends, and clicks meanwhile are dropped instead of queued. Applies to every arrow field of the menus.
- Safer update while the game runs: the old core now only switches its hooks off instead of freeing them. Before, a game thread that was inside a hook at that very moment could jump into freed memory - a rare crash right after an automatic update.

### 1.0.18 - 2026-12-11
- Best Laps: switching the category no longer hangs the game. MXB-UI's rider hook (main menu rider walk / hide) read the bones of every model with a system call on every call of the game's rig update - the game calls it very often there. Now the hook hands calls straight on when nothing is posed, reads the game's objects directly and works out once per model what it is.

### 1.0.17 - 2026-12-11
- Game fixes page tidied up: one switch per fix with its state right after the name (active / fixed by another plugin / not needed in this game version), the details in the tooltip, notes and credits under About.

### 1.0.16 - 2026-12-11
- New: Game fixes - known crashes of MX Bikes fixed in the game's code in memory (nothing on disk changes): broken rider position while riding (the physics contact crash), the crash right after riding out, the bike blow-up at a thin fence, the track-loading crash with a damaged trainer file, and the crash when leaving / cancelling a server join after riding offline. Each one only where this game version still has exactly the faulty code (found by its bytes, exactly once); a fix another plugin (mxbfix) already made is left alone. Settings > Plugins > MXB-UI > Game fixes: the state of each, switch one off (from the next game start). The fixes and their analysis come from mxbfix by xAmped (MIT), the crash fingerprints from MXBMRP3.

### 1.0.15 - 2026-12-11
- Main menu: the MXB-Mods widget is never chosen by itself - back from Settings / Bike / Profiles with Esc the focus is on that menu item again (it was on Trending). Its LB / RB (PgUp / PgDn) prompts sit in its first and last tab (they were hidden behind Browse mxb-mods.com).
- Idle camera: navigating with the controller or the keyboard counts as activity; the mouse passing over the game while another window is in front does not.
- Much less disk access: MXB-UI read its settings file every frame (MXB-Mods look, Online Services switches - also for MXB TrackTalk ten times a second); now kept in memory.

### 1.0.14 - 2026-12-11
- Esc only goes back / closes: it no longer switches the key prompts on the buttons on or off - they show once you navigate with the keyboard.

### 1.0.13 - 2026-12-11
- Dark MXB-UI: key bindings and the keys of the plugin settings light up in the accent colour on mouse over - text and icons (the icons did not react at all).
- Original MXB-UI / Dark MXB-UI, Settings > Input: the bindings start on one line with the furthest dropdown of their column (Rider Lean Tracking).

### 1.0.12 - 2026-12-11
- Settings > Input: D-pad bindings of controllers without a profile with two directions ("C0 POV1 S-N", e.g. Push Bike) show both arrows.

### 1.0.11 - 2026-12-11
- The game's own questions (Exit?, errors) lie over MXB-UI's widgets too: the MXB-Mods widget and the Scene button were not dimmed under them.

### 1.0.10 - 2026-12-11
- Install now: a window over everything (Installing the update - downloading x % - with a turning ring) until MXB-UI has restarted; nothing can be clicked meanwhile. A failed update says why.
- Joining a server that hangs on Syncing... (e.g. after Alt+F4 the server still had you): after a few seconds a Retry button - it cancels, finds the same server in the list again and joins (or spectates) like before.
- Settings > Menus: Open theme folder (the folder for your own themes). The theme list follows it while the page is open - themes copied in or deleted show up without a restart; Reload interface takes changed theme files.
- Game start: the start curtain covers the menu from its first frame (the scene flashed once before it went black).
- Report a problem: Alt+Shift+F (Ctrl+Shift+F also switched the game's frame counter, and did not work while a text field had the keyboard).
- The browser's own keys are off (Ctrl+F opened Edge's search bar over the game).
- MXB-UI's questions (update, crash report ...) are always on top - the MXB-Mods widget showed above their dimmed background.
- MXB TrackTalk 1.0.6: updates itself when it runs WITHOUT MXB-UI (Stable / Preview: settings.ini update_channel; auto_update=0 switches it off). With MXB-UI, MXB-UI keeps updating it.

### 1.0.9 - 2026-12-11
- After an update installed while the game runs, MXB TrackTalk is part of MXB-UI again at once: its card in your theme (mouse works), the voice range in the TAB view, the room from Online Services. Before, the old MXB-UI (stopped, still loaded) answered TrackTalk until the game was restarted. MXB TrackTalk 1.0.5 finds the running MXB-UI.
- MXB TrackTalk 1.0.5: Hear yourself plays exactly what is sent (closed voice activation = silence) and nobody else hears you while it is on.
- MXB TrackTalk: in the voice list your row says Muted (red) when you muted your microphone; ready and not talking shows a grey microphone, talking a green one.
- MXB TrackTalk: noise filter Strong also makes the voice activation stricter - a clap and its echo do not open it.

### 1.0.8 - 2026-12-11
- MXB TrackTalk 1.0.4: Ctrl+M mutes / unmutes your microphone at once - everywhere in the game (pause menu, pits, quick chat). The card shows MIC OFF, the others see your microphone as off. The key can be changed (also Ctrl / Shift / Alt combinations or a controller button): F8 > MXB TrackTalk > Talking.
- MXB TrackTalk: Hear yourself (test) on the Talking page - you hear what the others would hear, with your filters and voice activation. New filters: Noise filter Off / Normal / Strong (Strong: only the voice band goes out), Echo cancellation, Automatic gain.
- Main menu: the rider walks out again after a server (the game sometimes needs 6 s for his skeleton - MXB-UI gave up after 4 s and he stayed).
- Plugin settings: key bindings take Ctrl / Shift / Alt combinations and show them as keys.

### 1.0.7 - 2026-12-11
- Crash reports: when the game crashes and MXB-UI or MXB TrackTalk took part, MXB-UI asks at the next start whether to send an anonymous crash report (where it crashed, versions, the plugin's log of that session - no names, no IP addresses). It becomes a public GitHub issue (label report: crash). Features page > Crash reports: ask after a crash / send automatically / off. Crashes of the game alone are not sent.

### 1.0.6 - 2026-12-11
- MXB TrackTalk 1.0.3: the range is now the SPEAKER's - it says how far your voice goes. Set 10 m and only riders within 10 m hear you, whatever their own range; you hear another rider while you are within his range. Your voice is only sent to riders within your range.

### 1.0.5 - 2026-12-11
- MXB TrackTalk 1.0.2: your own race number also comes from the voice service - the voice range on the TAB map (ring, Voice range -/+) was missing when your bike was not found by its position (e.g. a rider with a broken position on the server).
- Diagnosis in the log: when the TrackTalk card takes the mouse while riding, and where a click goes.

### 1.0.4 - 2026-12-11
- Pause menu on the track: the panel behind "Plugin settings" is one surface again (with see-through theme panels the game's panel lay on top of ours - a visible step).
- MXB TrackTalk 1.0.1: diagnosis in tracktalk.log - every change of what decides whether you are heard (room, connection, microphone, own position, per rider: link, heard, sending) and every 10 s how often the voice activation opened. Race numbers only, no names, no sound.

### 1.0.3 - 2026-12-11
- The update question shows what is new as a list in its own box.
- Menu background colour (Scene): it stays after the server browser and the settings (it turned grey again when the game loaded its background anew).
- The idle camera waits while one of MXB-UI's questions is open (update, notices, welcome).
- Settings > Input: a D-pad direction shows the pressed arm, the rest of the pad faint (before, the whole pad looked pressed).

### 1.0.2 - 2026-12-11
- Controller: the exit questions ("Exit MX Bikes?", "Exit from Race?") are answered with A = Yes and B = No - Start no longer answers them, and the buttons show A / B.

### 1.0.1 - 2026-12-11
- Settings > Input: controllers the game has no profile for (Controller Profile "--------", bindings like "C0 Axis1", "C0 Slider2", "C0 Button6") show controller icons too - sticks with their direction, triggers, bumpers and buttons, drawn for the pad you use.
- Settings > Input: D-pad bindings with two directions ("XInput D-Pad Down-Up", e.g. Push Bike) show both arrows in the binding's order instead of the text.
- Themes Original MXB-UI and Dark MXB-UI: the binding buttons in Settings > Input are left-aligned - texts and icons start on the same line.
- Settings > Menus: the theme list shows MXB-UI's own themes first (original-mxbui, dark-mxbui), then the game's look (original, original-html) below a separator.
- The example themes "modern" and "example-variants" are gone; a player who used one of them gets original-mxbui.

### 1.0.0 - 2026-12-11
- MXB-UI 1.0.0 and MXB TrackTalk 1.0.0 - the first release with the source code on GitHub: https://github.com/dmkrtz/mxb-ui (MXB TrackTalk: https://github.com/dmkrtz/mxb-tracktalk), source-available licence.
- Website, documentation, UI editor and downloads: https://dmkrtz.github.io/mxb-ui/. Updates come from the repository's releases; installations switch over by themselves.

### 0.11.8 - 2026-12-11
- Updates now come from GitHub, signed as before. Installations switch over by themselves.
- "Report a problem": reports go to the new report service and become issues on GitHub (anonymised in the plugin as before).

### 0.11.7 - 2026-12-11
- MXB TrackTalk: a new version is taken over only in the menus, never during a race - or at once when you install the update yourself.
- MXB TrackTalk: a rider who briefly drops out of the game's position data (a hitch of the game's netcode) is no longer muted - his last position is kept for up to 1.5 s and carried on with his speed and direction.
- MXB TrackTalk: less upload on full servers - your voice only goes to riders whose range reaches you (each rider hears the others within his own range).

### 0.11.6 - 2026-12-11
- MXB TrackTalk 0.4.0 is hot-swappable: `mxb_tracktalk.dlo` is now a small loader, the voice chat itself (`mxb_tracktalk_data\tracktalk_core.dll`) is replaced while the game runs. This update needs one more game restart (for the new loader); after that, TrackTalk updates work without one.
- "Restart MX Bikes" only appears when an update really changes a game plugin file.
- Links and folders opened from the game (MXB-Mods pages, browser links, Spotify login, music folder) no longer belong to the game: Steam showed "MX Bikes running" for as long as such a browser window stayed open.
- MXB-Mods (look "Like the main menu"): goes further down and stays square in every theme (dark rounded it).
- Settings > Input: controller icons take the colour of the binding text (also on hover), like the keys. Stick axes show the stick pushed each way in the binding's order - also reversed axes ("><"), which showed nothing before.
- Profiles: the GUID is no longer cut off.
- Settings > Menus: after applying a theme or reloading, you are back on the Menus page (was Input).
- In-game browser: scales with the game's window instead of Windows' display scaling - no more zoomed-in pages on laptops with 150 %.
- Dark themes: Refresh in the world server list is back at its original place; the microphone level bar has its colours again.

### 0.11.5 - 2026-12-11
- "Report a problem" from Settings > Menus opens at once on top of the settings (before, it only appeared after Done).
- Pop-ups with a dark background are always on top - the MXB-Mods widget no longer lies over it.
- MXB-Mods has its own page: on / off and its look - "Like the main menu" (the menu's panel, attached to it at the bottom) or "Window" (the theme's dialog look, fits every theme and own main menus). More room around the content.
- The in-game browser identifies itself to mxb-mods.com again (like the old MXB-WebUI): log in with "Connect Game" and a code instead of typing your password in the game.
- MXB TrackTalk: smarter voice activation - it listens all the time (every 10 ms, speech band only), keeps sending through short pauses between words, adapts to the noise of your room, ignores clicks and knocks, and no longer cuts off the first syllable.
- MXB TrackTalk: an API for other plugins (`TrackTalk_State`, header `tracktalk_api.h`): connected / talking / microphone off / voice range of every rider - e.g. for a talk radius on a track map.

### 0.11.4 - 2026-12-11
- The data folders are now named like their plugins: `mxb_htmlui.dlo` + `mxb_htmlui_data`, `mxb_tracktalk.dlo` + `mxb_tracktalk_data` (were `mxb-ui_data` and `tracktalk_data`). The update moves them by itself: the new folder is created now, the old one is removed at the next game start.
- An update that brings a game plugin (MXB TrackTalk) or MXB-UI's loader now says so: "Restart MX Bikes" - the game loads plugins only when it starts. MXB TrackTalk is also installed when an older version of MXB-UI installed the update.
- MXB-Mods browser: "Close" top right; correct size and position with Windows display scaling (e.g. 150 % on laptops).
- TrackTalk card while riding: the mouse works on it (MXB-UI's pointer over the card - with MXBMRP3 its pointer stayed under it) and the voice range slider changes the range.
- TrackTalk card: "Auto" shows it only when settings change - no longer when someone talks (the voice list shows that).
- TrackTalk settings: the live microphone level is a level bar like the input displays of Settings > Input, about 30 times a second; with voice activation a line marks the level, green = it would send.
- Plugin API: new item type "meter" (a live level bar).

### 0.11.3 - 2026-12-10
- New: **MXB-Mods browser in the game.** A click on a mod in the main menu (or "Browse mxb-mods.com") opens the site inside the game, with a toolbar in your theme (Back, < >, Reload, Home, Open in browser). Log in like in any browser - the login stays. Esc or Back closes it.
- **Downloads** from the browser go straight into `Documents\PiBoSo\MX Bikes\downloads` (no "Save as"), with progress, Cancel and Show in the folder. The download buttons' file hosts work in the browser (MediaFire, Google Drive, MEGA, Dropbox, OneDrive, GitHub); other links open in your normal browser, pop-ups of those sites are blocked.

### 0.11.2 - 2026-12-10
- New: **MXB-Mods** in the main menu - trending (last 7 days), popular and new mods from mxb-mods.com, five each with picture, category, rating and views. A click opens the mod's page in the Steam overlay, so you stay in the game (without Steam: in your browser); "Browse mxb-mods.com" opens the whole site. It is built from the game's own elements, so every theme draws it in its own look. Hides when a dialog is open, during the idle camera and while the side menu is open; three mods while "Now playing" is shown. Switch it off in Settings > Plugins > MXB-UI > Features > MXB-Mods.

### 0.11.1 - 2026-12-10
- MXB TrackTalk without MXB-UI: servers with the same name are told apart - TrackTalk finds the address of your server itself and joins its room.
- MXB TrackTalk: addresses of your home network (192.168.x.x and the like) are never sent to the other riders.
- MXB TrackTalk: volume per rider - new settings page "Riders" (also in the F8 window while riding), 0-200 % per rider, saved by rider name.
- MXB TrackTalk: while you type in the chat or use the player view / F8 window, its keys do nothing (typing "p" no longer talks, "i" no longer opens the card). The card key works only on the track.
- Server browser: a green microphone with a number shows how many riders are in TrackTalk on a server right now.
- TrackTalk card: the text sits right next to the key.
### 0.11.0 - 2026-12-10
- **New: MXB TrackTalk - proximity voice (experimental).** A plugin of its own that comes with MXB-UI (`plugins\mxb_tracktalk.dlo` + `plugins\tracktalk_data\`; the update installs it once - delete it and it stays gone). Talk to the riders near you on the same server: the closer, the louder, from their direction. Push to talk (key P or a controller button), voice activation, always on or listen only; range 10-100 m (default 50); microphone device choice. It also runs without MXB-UI (settings in `Documents\PiBoSo\MX Bikes\tracktalk\settings.ini`). Spectators do not talk.
- TrackTalk card on the track (key I pins it, + / - change the range): drawn in your theme by MXB-UI; the push-to-talk key is shown as its icon (keyboard key or controller button) instead of a button.
- Plugin cards on the track no longer stay away until they change when the interface wakes up on the track.
- Voice list (who is in range, who speaks, microphone off, no TrackTalk, no link yet) - drawn by MXB-UI in HTML, with Steam avatars.
- Player view (TAB): "YOU" on your dot and in your row, smaller dots, your voice range as a ring on the map and a range control under it (- / +, arrow keys, D-pad left / right).
- Settings > Plugins: MXB-UI and MXB TrackTalk first, then a line, then MXBMRP3 and the others. Plugin key settings look like Options > Input and can take a controller button.
- Settings > Input / Input 2 / Input 3: the bindings are shown as icons (keyboard keys in the text colour, Xbox / PlayStation buttons and sticks); unknown devices keep their text.
- Online Services: live timing per rider (position, laps, last / best lap, gap, status; invalid laps marked) for servers.mxb-mods.com; your race number is sent as empty while you spectate.
### 0.10.34 - 2026-12-09 (Preview)
- "Opening quick chat ..." now shows while the D-pad is held on the track (the interface was off while riding, so it was not visible).
- "Report a problem" is always on top (above the player view, the quick chat and the chat).
- Steam avatars: your own avatar via your Steam ID; the log tells how many of the Steam IDs Steam could name and whether they match the riders (to find out where the other riders' IDs are).

### 0.10.33 - 2026-12-09 (Preview)
- Chat on a multiplayer track: the first letter after "T" is no longer lost ("T", "Hi" arrived as "i" on some PCs) - only the chat key itself is held back when it comes late.
- Steam avatars of the other riders: the Steam IDs the game holds are matched by their Steam names (online the game shows the Steam name as the rider name).
- Quick chat: the D-pad direction that opens it stays with the game until it is released (walking back keeps working); "Opening quick chat ..." while it is held, like the player view.
- Pause menu with a controller: the button prompts (Options on "Continue" ...) stay - the layer coming on counted as a mouse movement and hid them.
- A DualSense / DualShock 4 behind Steam Input (or DS4Windows) gets the PlayStation button icons: a connected Sony pad is recognised while the game reads it as an Xbox pad.
- Report a problem: "What happened?" takes line breaks (Enter; Ctrl+Enter sends) and up to 4000 characters.

### 0.10.32 - 2026-12-09 (Preview)
- Pause menu on a multiplayer track: a tap shows the plain pause menu again; the riders and the map below it are an option now (Players > "Also in the pause menu", off). Holding Menu / Options or Esc still opens the player view.
- The quick chat and the pause menu take the D-pad and the face / shoulder buttons for themselves - the rider no longer turns his head or walks while you choose there. Menu / Options and View / Back stay with the game.
- Better chat: the chat input on the track is a bubble of the chat feed ("Say: ..."), a private message shows "Whisper to #283: ..." - the game's grey line across the screen is gone.
- Server browser: the controller focus starts on the server list (it was on the tab bar).
- Report a problem: after sending, "Cancel" becomes "Close".
- Steam avatars of other riders: the search also looks for the GUID as text; it stops after five searches without a hit (it read several GB of memory every 15 s) and the log says how many Steam IDs it saw.
- Log: the keys after "T" on a track are written down (to find the first letter that goes missing in the chat).

### 0.10.31 - 2026-12-09 (Preview)
- Welcome dialog: "Let's ride" is on Start / Options / Menu (with its prompt), like "Start" in the bike selection; B / Esc do nothing there (before, B closed it).
- The plugin window (F8 / Scene button) closes with B / Esc as well - before only with the Scene button or "Close".

### 0.10.30 - 2026-12-09 (Preview)
- Old copies of `htmlui.ini` (plugin folder, `%LOCALAPPDATA%` - from 0.10.26 / 0.10.27) are removed once the file lives in the save folder; where the game may not delete (Program Files without admin rights) the log says that the old copy is not used any more.

### 0.10.29 - 2026-12-09 (Preview)
- Welcome dialog with a controller: the focus stays inside the dialog (it could land on the main menu behind it), B / Esc closes it like the other dialogs, and after picking a theme (the interface reloads) the focus is back on the theme dropdown.
- Log: no more wrong "htmlui.ini could not be written" line when the file is there.

### 0.10.28 - 2026-12-09 (Preview)
- The welcome dialog comes until it was closed once ("Let's ride") - also when the first start was an older version that then updated itself in the game (it did not come then). Existing installations see it once after this update.
- The configuration `htmlui.ini` lives in the game's save folder now, next to the player's settings (`Documents\PiBoSo\MX Bikes\mxb-ui\`, like MXBMRP3); an existing one is taken over. New keys and pages of an update are added once - a page you remove from `pages` stays removed.
- Welcome dialog redesigned in the game's style: "What you get" (five features with icons) next to "Your choices" (theme with a preview in three views - main menu, settings, bike selection -, menu background, updates); "Let's ride" in the modals' button bar like the game's own dialogs.
- Every theme has three previews (main menu, settings, bike selection), rendered from the real interface.

### 0.10.27 - 2026-12-09 (Preview)
- Welcome dialog after a new installation (once, in the main menu, after a possible update question): what MXB-UI is and what it brings, then the first choices - theme (applied at once), menu background and update channel. "Let's ride" (Esc / B) closes it for good; everything can be changed later in Settings > Menus.
- An own menu background (`misc\bg.pkz`, or a folder `misc\bg\` that is not empty) is recognised: the colouring of the menu background (made for the game's standard background) stays off and the option shows "Your own (misc\bg)".

### 0.10.26 - 2026-12-09 (Preview)
- The plugin writes its configuration (`htmlui.ini`) itself at the first start and adds the keys and pages of a new version on its own - the download is only the plugin and its data folder, no installer. If the plugin folder is not writable, the file goes to `%LOCALAPPDATA%\MXBikesHtmlUI\`.

### 0.10.25 - 2026-12-09

- Update channels: Settings > Menus > Updates > "Channel: Stable / Preview". Stable (default) only gets releases that were tested and confirmed; Preview gets every release as soon as it is out. Switching checks again at once.
- Dark theme: titles, buttons and other texts no longer jump up and down when the game updates the page (e.g. ticking "Hide Missing Contents" in the server browser). Texts are now placed top / middle / bottom with plain CSS (the text box is trimmed to the capital letters), no more measuring.
- Settings > Input > Calibration looks like every modal of the theme (box, text colour, button bar, field styles; the positions stay the game's); the axis markers are small boxes at the axis value like in the game (they were drawn as white bars); in the dark theme in the accent colour.
- Settings > Plugins is laid out by MXB-UI like the Menus page: a theme places only the page area (`mx_plugins_area`); plugin / profile pickers, page list, the plugin's rows and the footer are arranged inside it. Older themes that place every element themselves keep working.
- Settings > Menus: the update buttons share the column, no text is cut off any more; "Report a problem" is under the credits (the credits box scrolls when it is too short).

### 0.10.24 - 2026-12-09

**New**
- **Report a problem**: Ctrl+Shift+F everywhere (menus, track, pause menu) or the button on Settings > Menus. It is a popup in your theme's look, like every other dialog: tick one or more kinds of problem (check boxes - your check box settings apply), describe what happened in a three-line field if you like, see exactly what is sent, then send. Esc / B closes it. The report holds the last part of the MXB-UI log, the versions and where you are - names, Steam IDs, IP addresses and your Windows user are removed before it leaves the PC. While the window is open the game gets no keys.
- Hold Esc for the player view: on a multiplayer track a tap opens the pause menu as always; held, no pause menu shows - "Opening player view ..." fills at the bottom and after 1.5 s the player list with the map opens (like the game's reset: tap = reset, hold = hard reset). Released earlier, the pause menu appears. Esc in the view closes it.
- Hold Menu / Options for the player view works the same way (pause menu at once, held 1.5 s = player view), also with the game's "XInput" controller setting and in the Steam version.
- Player list and track map in the pause menu: on a multiplayer track the pause menu (Esc / Menu / Options) shows the riders and the map below it. Holding Menu / Options is gone; the Xbox / PS button (if chosen) and the Tab key still open the separate view.

**Fixed**
- No more visible transitions when menus switch: the game's classic menu is no longer shown for a moment first (main menus and the pause menu on the track, also in the very first frame). A new dialog shows complete in its first frame: templates and pictures are loaded ahead of time, the game's button pictures are decoded before it shows, and button fades no longer start from "no background".
- Menus build about twice as fast, which matters most on slower PCs (settings tabs: half the time or less). The page no longer makes the browser lay out the whole page again in the middle of building it (stage size, sliders, the chat design and the "anything to operate?" check are read once, when the page is complete). The look is unchanged (checked pixel by pixel).
- Steam version: buttons and keys the plugin holds back from the game (assigning a control, on-screen keyboard, player view) reach the game no longer - the Steam overlay puts a stand-in in front of the keyboard and controllers, which went past the plugin.
- Popups can have sections now (a heading, more space, full-width multi-line fields; themes: `--modal-section-gap`, `--modal-check-gap`) - the game's own popups keep their look.
- Theme dark-mxbui: every text sits in the middle of its element - buttons, tabs, check boxes, heading bars, dropdown and spinner values - measured from the font itself, and button texts keep space to the edge (the game's text offsets are made for its pixel font). New theme switches for themes with their own font: `--text-valign: center`, `--button-pad-x` (`--button-valign: center` for buttons only). original and original-mxbui are unchanged.
- Theme dark-mxbui: popups with clearer contrast - an opaque box with an edge and a shadow, a darker button bar, fields sunk in with an edge (orange when focused), title and headings white, notes muted.
- Our own popups (update question, report) close with Esc / B like the game's - before, Esc went to the game behind them.
- Settings > Input: after assigning a control with the keyboard or the controller, the focus is back on that control (it was gone).
- The mouse pointer shows only when the mouse is moved - not after keyboard / controller input and not when the pause menu opens (it showed a frame before the menu).
- Log: every step of the start intro (curtain, main menu reached, why a swing did not run, curtain lifted) - to find the black intro on some starts.
- Esc opens the pause menu also while the chat history (F5) is shown - before, the same key press closed it again at once.
- Settings > Input: a short tap on LB / RB while assigning a control no longer switches the tab.
- Better chat: Steam avatars and names also as a client on other servers - the riders are now found by their names in the game's memory (the old place is empty in this game version).

### 0.10.23 - 2026-12-08

**Fixed**
- Settings > Input: after assigning a control, the game no longer takes the same button again (B asked "discard changes?", L1 / R1 switched the tab).
- Player view (TAB): opens / closes when the button is released (hold it 0.7 s, then let go) - it no longer closes again at once, also with lag. The Tab key works the same way.
- Settings > MXB-UI: the previews (chat, quick chat) are cut off at the top and the bottom of the scrolling area.

**Diagnosis**
- Better chat: when no rider is found on a server, the log tells where the game keeps your own Steam ID - to make the Steam avatars work with this game version.

### 0.10.22 - 2026-12-08

**Fixed**
- Better chat knows every rider of the event (also when no Steam ID is found for them): messages are one line again instead of yellow server lines. Avatars still need the rider's Steam ID.
- Player view (TAB) with the controller: hold the button (Menu / Options or View / Create) 0.7 s to open it - a short press stays the game's (e.g. pause). While it is open the game gets no buttons and no D-pad (the D-pad moved the rider).
- Windows on ARM: the start intro, the menu background colour and hiding the rider work again (no code patch: the game's own pointers to the graphics driver are used).
- Server browser: rows that arrive after Refresh are sorted in, too.
- Settings > MXB-UI > Chat: the chat preview is cut off when scrolled half out (it lay over the row above).

### 0.10.21 - 2026-12-08

**Fixed**
- The dimming behind dialogs covers the whole screen - on screens that are not 16:9 (3:2, 4:3, ultrawide) the strips outside the menu stayed light.

### 0.10.20 - 2026-12-08

**Improved**
- Better chat: servers that show a message as "> name:" with the text on the next line (also your own messages) - name and text are one line again, with the avatar; server lines keep their colour and are never glued to a message; the same indent for every line; no empty strip at the top of the pit chat; a lighter text shadow and no artificial bold (the text looked smeared).
- Online player view: the track map is built like MXBMRP3's and the riders are placed by their real position - the map matches every track.
- Controller: "Hold Menu / Options" no longer opens the pause menu at once - a short press still pauses (after the release), holding opens the player view. "View / Create": a short press opens the player view, holding is the game's own (e.g. reset).
- Controller: Y / Triangle opens "Info" of the selected server in the server browser.
- Controller: tables with sortable columns (server browser ...) - in the table, left / right choose a column header, A sorts by it.
- The server browser keeps the sort order you chose (also after Refresh).
- Settings > Input: A acts when it is released, and after a control was assigned nothing counts until every button is released - the assigned button (e.g. LB / RB) no longer also switches the tab.
- The on-screen keyboard: while it is open the game gets no buttons and no D-pad (before, e.g. the D-pad also turned the rider's head).
- Touchpad scrolling is as fast as the mouse wheel (it scrolled 3 rows on every small step).
- Loading screen: the whole tip is shown, without a scrollbar.
- Settings > MXB-UI > Chat: the chat preview no longer vanishes when scrolled half out; the quick chat overview is a cross in the theme's colours.

### 0.10.19 - 2026-12-08

**New**
- Smooth mouse pointer: the theme's pointer is now the real Windows pointer - it moves at your display's refresh rate, without lag.
- Menu sounds of original-mxbui and dark are played by the game itself, like the game's own sounds: same audio output (apps that route sound per program, e.g. SteelSeries Sonar, keep them on the game's channel), Settings > Sound > UI applies, volume like the original sounds. Settings > Menus > "Menu sounds: through the game / through the browser" - the browser is a fallback.
- Keyboard and controller make the same sounds as the mouse, also on the Menus and Plugins tabs.

**Fixed**
- Windows on ARM: the game crashed right after the PiBoSo splash (Microsoft's OpenGL mapping layer). MXB-UI runs there now; the start intro, the menu background colour and hiding the rider are not available on ARM yet.
- Faster start (especially on Windows on ARM).

### 0.10.18 - 2026-12-08

**Changed**
- Settings > Menus: the "Button icons" button shows A / B or Cross / Circle of the chosen set inside the button instead of the name ("Auto" and "PS4" stay as words; the row of icons next to it is gone).

### 0.10.17 - 2026-12-08

**New**
- Themes original-mxbui and dark have MXB-UI's own mouse pointer (a white arrow with a dark outline and a soft shadow) and their own menu sounds: short, soft hover / click / tab / open sounds at the game's UI volume (Settings > Sound). original and original-html keep the game's pointer and sounds.
- Themes can set their pointer and sounds: `--pointer-image`, `--pointer-image-shadow`, `--pointer-image-w` / `-h`, `--ui-sounds: modern` (or `off`). MXB-UI's arrow is `var(--mx-pointer-modern)`.
- Settings > Menus: "Button icons" shows the face buttons of the icon set in use - A B X Y or Cross Circle Square Triangle - instead of only the name.

### 0.10.16 - 2026-12-08

**Changed**
- Settings > Menus is laid out by MXB-UI itself and fits every theme: left the themes with Apply and below them "Interface" (Reload / Classic interface), right Updates, Controller and Credits. Themes only place the page's area (template element `mx_menus_area`, like `mx_items_area` on the Plugins page) - templates that placed every element one by one are no longer used.
- The credits are one text box that wraps long lines and scrolls (mouse wheel, right stick).

**Fixed**
- Keyboard / controller: with Menus or Plugins open, the game's tab underneath (e.g. Graphics) showed no focus ring when the focus moved onto it.

### 0.10.15 - 2026-12-08

**Changed**
- Button icons "Auto": PlayStation icons only when the controller is certainly a PlayStation controller (connected directly). Generic controllers and everything that is not certain - also a DualSense behind Steam Input or DS4Windows - get Xbox icons. You can always choose PlayStation 4 / 5 by hand in Settings > Menus.

### 0.10.14 - 2026-12-08

**Improved**
- The PS button hint uses the PlayStation logo (icon from SVG Repo, MIT - credited in Settings > Menus).

### 0.10.13 - 2026-12-08

**Fixed**
- "Press a key" (assigning a control): its Cancel shows the Xbox / PS button (keyboard: Esc) again - B would be taken as the new binding there. The hint above says "PS button" on PlayStation controllers.

### 0.10.12 - 2026-12-08

**Improved**
- Dialogs with the controller: Yes = A (Cross), No / Cancel / Close = B (Circle), OK / Join stay on Start - with the matching hints on the dialog's own buttons (before, the B hint could sit on the page's Back under the dialog). The keyboard works the same: Enter = Yes, Esc = No / Cancel / Close.
- Wider message boxes like "Corrupted Paints" are shown as dialogs too.

### 0.10.11 - 2026-12-08

**Fixed**
- Esc closes dialogs with a text field (Save As, Export ...) at once - before, the first Esc only ended the typing.
- Checkboxes in dialogs (e.g. "Common" in Save Setup) no longer run into their label.
- Quick chat and player view: the descenders of g / p / y are no longer cut off.
- Pit box > Photo works like the main menu's Viewer: Space hides / shows the interface, the mouse turns the camera.

### 0.10.10 - 2026-12-08

**Fixed**
- Private messages from the player view use your own chat key (Settings > Controls "Chat"), not always T.
- Quick chat and player view: the first and the last letter of the italic game font are no longer cut off.

### 0.10.9 - 2026-12-08

**Improved**
- Quick chat: a sent message turns green and the window fades out - no check mark and no "Sent" text any more, nothing moves.

### 0.10.8 - 2026-12-08

**New**
- Quick chat in three designs (page "Chat"): **Adapt to the theme** (looks like the theme's menus and tables, with the game's font), **Center cross** (the four messages where the D-pad points, a D-pad in the middle that lights up the pressed direction) and **Floating** (the theme's buttons on a veil as transparent as the chat lines).
- Quick chat with the keyboard: arrow keys like the D-pad, X for the auto chat, PgUp / PgDn for its pages, Esc / Backspace to go back or close - with key hints.
- Optional: open the quick chat by holding the arrow key of the same direction (off by default - keyboard riders steer with the arrows).

### 0.10.7 - 2026-12-08

**Fixed**
- Controller reading: a possible memory overwrite when reading Xbox controllers (since 0.10.1) is fixed.

**Improved**
- Quick chat: the auto chat texts are read again only after the settings were saved (or the profile changed), not each time the quick chat opens.

### 0.10.6 - 2026-12-08

**Fixed**
- Quick chat: auto chat texts follow Settings > Misc as soon as you leave Settings with Done; texts changed and then discarded with Back are not used (0.10.5 took them over too early).

### 0.10.5 - 2026-12-08

**Fixed**
- Quick chat: auto chat texts changed in Settings > Misc during the game are picked up.

### 0.10.4 - 2026-12-08

**New**
- Online player view on the gamepad: hold Menu / Options (0.7 s) to open and close it - Tab always works on the keyboard. The Xbox / PS button and View / Create can be chosen on the page "Players" (the Xbox / PS button also opens the Steam overlay unless that is switched off in Steam).
- PlayStation 4 and PlayStation 5 controllers are told apart: Options / Share (PS4) and Options / Create (PS5) get their own icons. Button icons: Auto, Xbox, PlayStation 5, PlayStation 4.

**Improved**
- LB / RB (L1 / R1) hints sit inside the first and the last tab, beside the text - also on tab columns (Settings, multiplayer pit) and on tab rows over the full width.

**Fixed**
- Quick chat: the game's auto chat texts are read exactly where the game keeps them (the active profile, fields 1 - 10).

### 0.10.3 - 2026-12-08

**Fixed**
- Player view: the heads of the list and of the track map have the same height and font; "Penalty" in the head is no longer greyed out.

### 0.10.2 - 2026-12-08

**Improved**
- Keyboard hints use real key caps (Esc, Enter, Tab, PgUp / PgDn, arrow up / down - "Input Prompts" by Kenney).
- All input prompts have one size everywhere: menus, player view, quick chat, on-screen keyboard.
- White controller icons (D-pad, shoulder buttons, View / Menu) and keys stay readable on light panels.
- Player view: the corner hint says what the key does ("Show / hide").

### 0.10.1 - 2026-12-08

**New**
- Input prompts everywhere for the device you use: Xbox or PlayStation buttons with a controller, key caps (Esc, PgUp / PgDn) with the keyboard, nothing with the mouse.
- Button icons "Auto" (new default, Settings > Menus): Xbox or PlayStation icons follow the controller you use - also a DualSense / DS4 behind Steam Input or DS4Windows.
- The Xbox / PS button can open the online player view (page "Players"). Default stays View, because Steam opens its overlay with that button.
- The player view's hints follow the device in use.

**Changed**
- New name in the game's texts: MXB-UI - The MX Bikes UI total overhaul mod.

**Fixed**
- The player view uses the theme's table font from the first moment.

### 0.10.0 - 2026-12-08

**Important**
- This version needs the **full installer** once: it brings a new loader (the part in the game's plugins folder), which the in-game update cannot replace. The update in Settings > Menus tells you so instead of installing. Everything from 0.9.109 / 0.9.110 (online player view, private messages, theme-table look) works only with the new loader.

### 0.9.110 - 2026-12-08

**Improved**
- Online player view: the list and the map now look like the theme's own tables - same colours, same game font, same selection and hover colours.

### 0.9.109 - 2026-12-08

**New**
- Online player view: press Tab (or View / Back on the gamepad) on a multiplayer track to see every rider with avatar, bike, best and last lap, position and penalty, plus a track map with every rider's position. The chosen rider is highlighted on the map.
- Private messages from the player view: Enter opens the game's chat with "@#<race number> " already typed in - write and send as usual. With a gamepad: A and the on-screen keyboard.
- Private messages in the chat get their own colour and a tag with the addressed rider.
- New settings page "Players" (keys, map, avatars, size) and an editor page with sample riders.

**Note**
- This version needs the full installer once (new loader). The automatic update alone keeps everything else working, but without the player view.
- The track map follows MXBMRP3 by thomas4f - thanks! (credited in Settings > Menus).

### 0.9.108 - 2026-12-08

**Improved**
- Motocross sample texts in the UI editor and the chat preview.

**Fixed**
- Opening the chat settings with the gear keeps the chat window visible, so you see your changes on the real chat.

### 0.9.107 - 2026-12-08

**Fixed**
- Quick chat: no size jump when it first appears (it waits until the game font is loaded).

### 0.9.106 - 2026-12-08

**Changed**
- Better chat text settings made simpler: choose the font for the whole chat (the game's chat or menu font, or Arial, Segoe UI, Verdana, Impact and more), one text size, and a style per part (names, messages, server messages).

### 0.9.105 - 2026-12-08

**New**
- Better chat: text size and style (normal, italic, bold, bold italic) separately for names, messages and server messages, plus the text size of the quick chat (Settings > Plugins > Chat > Text).

### 0.9.104 - 2026-12-08

**Fixed**
- Quick chat and chat messages use the game's chat font right away (in the UI editor they only got it after a second click).

### 0.9.103 - 2026-12-08

**Improved**
- Quick chat: a clean black overlay (50 %), the chosen row is filled like a pressed button of your theme.

### 0.9.102 - 2026-12-08

**Fixed**
- Quick chat: the D-pad symbols sit exactly in the middle of their rows.

### 0.9.101 - 2026-12-08

**Improved**
- New quick chat window: a title bar, rows with D-pad symbols, the chosen row on a slanted red bar (green once sent) and a hint bar.
- Quick chat texts for motocross: Racing (Go ahead!, Ready?, Waiting at the gate, One more moto?), Props (Nice pass!, Nice save!, Sick whip!, Great moto!), Reactions (Holeshot!, Send it!, Close one!, Big air!) and Sorry (Sorry!, My bad, Didn't see you, No worries) - more to choose from in Settings > Plugins > Chat.

**Fixed**
- The quick chat closes when you leave the track or the page changes.

### 0.9.100 - 2026-12-08

**Improved**
- Chat window: a slim header with the move bar and a small gear - nothing covers the first line any more; avatars sit exactly at the height of the text, long messages wrap neatly beside them.

### 0.9.99 - 2026-12-08

**New**
- UI editor: the pages under "Riding online" show Better chat (messages, chat window) and the quick chat with sample riders, and their colours can be edited in Global styles > "Chat (Better chat / quick chat)".

**Fixed**
- The focus frame of tabs (gamepad / keyboard) sits cleanly on the tab instead of running into the neighbouring tab.
- The online UI editor was not updated since 0.9.88 - it is current again.

### 0.9.98 - 2026-12-08

**New**
- Controller prompts in the menus while you use a gamepad: B beside the Back / Cancel button, Start beside the page's main button (Done, Start, OK, To Track, Join ...) and LB / RB beside the tabs. They disappear when you use the mouse or the keyboard.
- Start on the gamepad now also means "To Track" in the pit and "Join" in the server browser.

**Fixed**
- Button icons sit at the height of the text (they looked a bit too low).

### 0.9.97 - 2026-12-08

**Fixed**
- Controller button icons and their texts sit on one line (quick chat, on-screen keyboard).

### 0.9.96 - 2026-12-08

**Fixed**
- The tip on the loading screen is centred like in the game.
- Quick chat: changed auto chat messages show up right after saving the settings.

### 0.9.95 - 2026-12-08

**New**
- Quick chat: X (Square) opens your auto chat messages from the game settings, four per page (X / RB next page, LB back).

**Improved**
- Quick chat feels better: it slides in, the pressed row lights up, a sent message turns green with a tick and "Sent", rows fade in when you switch groups, and the list keeps its size instead of jumping.

### 0.9.94 - 2026-12-08

**Fixed**
- The hints on the loading screen got the chat look of Better chat (gear, line spacing, yellow, first line cut off) - Better chat now only touches the chat windows.

### 0.9.93 - 2026-12-08

**New**
- Settings > Menus shows the credits of third-party content used by the plugin: controller icons "Input Prompts" by Kenney (CC0), Microsoft Edge WebView2, MinHook by Tsuda Kageyu (BSD 2-Clause).

### 0.9.92 - 2026-12-08

**Fixed**
- The controller icons were missing in 0.9.91.

### 0.9.91 - 2026-12-08

**Improved**
- Controller icons now use the "Input Prompts" set by Kenney (www.kenney.nl, CC0): proper Xbox and PlayStation buttons and D-pads in the quick chat and the on-screen keyboard.

### 0.9.90 - 2026-12-08

**Fixed**
- Controller button icons are drawn as clean vector graphics: letters and PlayStation shapes sit exactly in the middle of their circles.

**Changed**
- The quick chat looks the same in every theme - like the game's own chat lines.

### 0.9.89 - 2026-12-08

**Improved**
- The quick chat window matches the theme: like the game's chat in original / original-html, like the theme's own windows in original-mxbui and dark-mxbui.

### 0.9.88 - 2026-12-08

**New**
- Controller button icons: the hints of the quick chat and the on-screen keyboard show real Xbox buttons (coloured A / B / X / Y, LB, RB, ...) or PlayStation buttons (Cross, Circle, Square, Triangle, L1, R1, ...). Choose the set in Settings > Menus > Controller > Button icons.

### 0.9.87 - 2026-12-08

**Improved**
- Quick chat in the style of console games: a small list on the left ("QUICK CHAT", the group, four short messages with a D-pad mark). Groups: Information (up), Compliments (left), Reactions (right), Apologies (down).
- Choose all 16 messages yourself in Settings > Plugins > Chat: from a list of short messages and your 10 auto chat messages. An overview shows all four groups at a glance.

### 0.9.86 - 2026-12-08

**Improved**
- Quick chat as a D-pad menu: a big D-pad in the middle and a small one per group around it, each with its four messages. The first press picks the group, the second press sends the message in that direction. Groups: Cool, Friendly, Salty and Auto chat (with pages).

### 0.9.85 - 2026-12-08

**New**
- **Quick chat with the gamepad.** On a multiplayer track, hold the D-pad down (direction and time can be changed) and a small D-pad menu opens: up Cool, left Friendly, right Salty, down Auto chat (the game's own 10 auto chat messages). In a group, up / left / right send a message, down shows the next page, holding down goes back. B closes it.
- Press Y (Triangle) in the quick chat to type any message with the on-screen keyboard - chatting from the couch, without a keyboard.
- Settings > Plugins > Chat > Quick chat: on/off, which D-pad direction opens it and how long to hold it.

### 0.9.84 - 2026-12-08

**New**
- Better chat: the chat window (F5) can be moved (bar at its top) and resized (lower right corner). It always stays inside the visible screen - also on 4:3 and 21:9 screens - and remembers its place per theme. "Chat window (F5): back to its place" on the page Chat puts it back.

### 0.9.83 - 2026-12-08

**Fixed**
- Better chat showed a wrong race number ("#1") - it now shows the rider's real race number.

### 0.9.82 - 2026-12-08

**New**
- Better chat remembers its settings per theme: switching the theme switches the chat look as well.
- "Copy the chat design of" on the page Chat: take over the complete chat look of another theme you have used.
- Theme makers can predefine the chat: `:root { --bc-design: classic | modern; --bc-start-gap: 8; --bc-start-back: 60; ... }` (keys as on the page Chat).

### 0.9.81 - 2026-12-08

**Fixed**
- Better chat, classic design (original / original-html): the chat lines at the top have the game's black 50 % bar across the whole screen again.

**New**
- Chat setting "Background over the whole width" - for every design.

### 0.9.80 - 2026-12-08

**Improved**
- Better chat: the theme only gives the start values (classic in original / original-html, modern in original-mxbui / dark-mxbui). Every setting can still be changed in every theme - position, spacing, background, shape, width, wrapping and more. Changed values are marked with * and stay; "Standard values" goes back to the theme's look.
- New chat settings: inner space of the messages and line height.

### 0.9.79 - 2026-12-08

**New**
- Better chat follows the theme: in `original` and `original-html` the chat looks like the game's own (plain lines at their usual place, just with avatar, names and colours); in `original-mxbui` and `dark-mxbui` it uses the modern design with backgrounds, shapes and its own position. Settings > Plugins > Chat > Design lets you choose Classic or Modern for every theme.
- Theme makers: `:root { --bc-design: classic | modern; }` sets the chat design of a theme.

**Changed**
- The theme `dark` is now called `dark-mxbui`. A saved choice "dark" switches over by itself; themes built on `dark` keep working.

### 0.9.78 - 2026-12-08

**Improved**
- Better chat: by default the chat messages keep the same distance from the side and from the top (16 px).

### 0.9.77 - 2026-12-08

**Improved**
- Better chat: more space between the chat messages and the screen edges.

**New**
- Position of the chat messages while riding: top left, top centre, top right, bottom left or bottom right, with adjustable distance from the side and from the top / bottom (Settings > Plugins > Chat).

### 0.9.76 - 2026-12-07

**New**
- Better chat: shape of the messages - Square, Rounded (with adjustable corner radius) or Pill with round avatars (Settings > Plugins > Chat).

### 0.9.75 - 2026-12-07

**Fixed**
- Better chat: the chat lines at the top have the same space on all sides, also around the avatar.
- The chat window kept extra line spacing even with Better chat switched off - removed.

### 0.9.74 - 2026-12-07

**New**
- Better chat is fully configurable on its own page "Chat" in the plugin window, with a live preview at the top: name format, Steam avatars on/off, rider colours (like the game, or an own colour per rider - never two riders with the same colour - on the name or the whole line), colouring of server messages on/off with selectable colours for normal messages, kick / ban / eject / disqualification and session starts, space between messages, text size, background, rounded corners and width of the feed at the top, wrapping or cutting long messages, and "Standard values".
- A small gear in the chat window (F5 on the track, the chat in the pit) opens these settings directly.

### 0.9.73 - 2026-12-07

**Improved**
- Better chat: more space between the chat lines, at the top of the screen and in the chat window (F5).

### 0.9.72 - 2026-12-07

**New**
- Better chat: riders are shown with their race number ("Name #42"). The name format can be chosen in Settings > Plugins > Features: Name #42 (default), Name #42 (Steam name), Name (Steam name), #42 Name, Name or Steam name.
- Server messages are coloured: yellow for normal messages, red for kick / ban / eject / disqualification / penalty, green when a session or race starts.

### 0.9.71 - 2026-12-07

**Improved**
- Better chat: every line reads "game name (Steam name): message", all in full.
- The chat lines at the top of the screen are now a modern feed: avatar, full names, and long messages wrap onto the next line instead of being cut off at the screen edge.
- Chat window (F5): a long message that the game split over several lines is shown as one message again, wrapping cleanly.

### 0.9.70 - 2026-12-07

**New**
- Module **Better chat** (Settings > Plugins > Features, on by default): in multiplayer every chat line of a rider shows their Steam avatar and name - in the chat window (F5) and in the chat lines at the top of the screen. Click a name in the chat window to open that rider's Steam profile in the Steam overlay. Steam edition only; the data stays on your PC.

### 0.9.69 - 2026-12-07

**Fixed**
- Chat on the track: the T that opens the chat is never typed into it. The game sometimes opened the chat and then also took that same key press as the first letter ("tHello") - this also happened without MXB-UI. Messages that really start with a t are not touched.

### 0.9.68 - 2026-12-07

**Improved**
- Chat window: long messages wrap onto the next line instead of being cut off at the window edge (the original cuts them).
- The chat line shows the end of a long text while you type. Messages keep the game's limit of 97 characters.

### 0.9.67 - 2026-12-07

**Fixed**
- Chat on the track now works exactly like the original: T opens it, the game takes your typing, Enter sends and closes, Esc closes. Before, the HTML layer took Enter itself, so the game stayed in its chat mode and ignored every further key. While riding the game keeps all its keys; the HTML only shows the chat.

### 0.9.66 - 2026-12-07

**Fixed**
- Chat on the track: the chat line keeps its focus while you type (T). Previously every typed letter ended the game's own editing, so the field lost its focus after the first character. Enter sends the message, Esc closes the chat.

**Improved**
- While riding, the keyboard and controller menu navigation is completely off - chat (T), chat history (F5) and messages only take typing, and the keys and the pad keep driving the bike. Navigation works only in the pause menu (Esc / Start) and in the plugin window.

### 0.9.65 - 2026-12-07

**Fixed**
- Softlock after using the chat on the track (T, type, Enter): the hidden chat field now releases keyboard focus, a passive page resets focus and keyboard navigation, and the plugin hands focus back to the game window when the HTML layer deactivates. Edit boxes on the track only count while you are typing.
- Tab and radio sounds now also play on `select`.

### 0.9.64 - 2026-12-07

**Improved**
- The page tabs of the plugin window (Scene / Music / Features) are now native game tabs: same `tabh1` / `tabh2` sprites as the Settings tabs, seamlessly side by side, 30 high, left-aligned text (light when inactive, black when active). Every theme styles them like all other tabs; the custom `mxtab-off` sprite is gone.

### 0.9.63 - 2026-12-07

**Improved**
- Chained themes start noticeably faster. A build step now generates `themes/manifest.json` (theme chain plus the folder of each dialog template) and `themes/<theme>/theme.flat.css` (the CSS of the whole chain in one file), so the page no longer loads `@import`, `theme.json` and dialog templates link by link. In the editor, `original-mxbui` and `dark` load in roughly half the time; in the game the difference is about one frame.
- The editor loads the variable lists of the whole chain in parallel.
- Custom themes in their own folder need no changes and fall back to the old loading path. If you edit a bundled theme directly, run `python tools/theme_index.py` so the flat file is regenerated.

### 0.9.62 - 2026-12-07

**Improved**
- Password fields now show asterisks in the UI font instead of dots. The real text is stored separately and returned by `inp.value` everywhere; typing, deleting, pasting and replacing a selection behave like a normal field. Copy and cut stay blocked, and there is still no `type=password`, so no browser password manager is involved.

### 0.9.61 - 2026-12-07

**Fixed**
- The browser (for example in the editor) no longer offers to save or update passwords: password fields are text fields with masking, and every input field has `autocomplete=off`, `autocapitalize=off` and password-manager opt-outs.

### 0.9.60 - 2026-12-07

**Fixed**
- Password masks and typographic characters in input fields showed squares. The game's vector font only has empty boxes for characters such as quotation marks, dashes, bullet and euro. Input fields and labels now fall back to Arial for everything the font cannot draw (`unicodeRange` U+0020-007E and U+00A1-00FF stay in the game font), so apostrophes, em dashes, accents and other scripts such as Cyrillic display correctly.

### 0.9.59 - 2026-12-07

**New**
- Modal chassis for the plugin window and widgets. Dialogs marked `chassis: true` (the plugin window `idd_mxbui_window`, Now playing) get the surface, rounding, border and shadow of the modals, so one set of variables styles them all. The window padding uses `--modal-pad` unless `--mxw-pad` is set.

**Improved**
- The popup variables `--pop-*` are now called `--modal-*`. Old names keep working through per-dialog aliases, editor projects are renamed on load, and docs and the editor are updated.
- Plugins and custom mods only supply content through the settings API and inherit the styles; per-dialog variants are not planned.

### 0.9.58 - 2026-12-07

**New**
- Modal Designer, runtime part: centered dialog boxes up to 640 x 620 (Server Info, Setup save / export / notes / copy, Replay save, Trainer add and more) are now recognized as modals and may contain spinners, sliders, checkboxes, radios and lists. The button bar is detected, and rows are grouped by their top edge.
- Modal Designer, editor part: a new "Modals" area with 17 pages (13 recorded game modals plus 4 examples), a "Modals (chassis)" entry in Global styles and a new scope "Only in modals (all of them)". Precedence: theme < global < modals < area < pages < menu < element.

### 0.9.57 - 2026-12-07

**Fixed**
- Dragging the replay timeline now really seeks: the HTML replay page sends the same start, drag and release messages as the native slider, so the time display and bike follow the mouse.

**Improved**
- Editor: the green frame in test mode is gone (the Design / Test switch and status line show the mode).
- Editor: the preview margin now has the color of the frame in both Design and Test mode, and the stage geometry is identical in both modes.
- Editor: the canvas has a 15 px margin around the preview so selection frames and handles of elements at the image edge stay visible instead of being cut off. Zoom and fit take the margin into account.

### 0.9.56 - 2026-12-07

**Improved**
- One plugin window for menu and riding. The old side menu (`idd_mxbui_side`) and floating window (`idd_mxbui_float`) are merged into `idd_mxbui_window` with the same functions: dock to the right edge or undock, move by the title, resize at the corner, pages as tabs. Menu and riding remember their own state (docked in menus, floating on track).
- The window is built from code and styled by the theme panel plus the modal variables (`--pop-back`, `--pop-round`, `--pop-border`, `--pop-shadow`); in the editor it is a single view-only page "Plugin window".
- Arrow fields look like the original again: arrows on the left, value next to them.

### 0.9.55 - 2026-12-07

**Fixed**
- Text in buttons of `original-mxbui` and `dark` is vertically centered like the game, after a wrong shift from 0.9.53 was removed. Side-menu buttons are right-aligned like all game buttons and tabs left-aligned like the game tabs.
- Line wrapping in the plugin window measures the real text width in the game font (`MXBFont.width`) instead of estimating characters, and re-wraps after fonts load, so notes, labels and checkbox texts are no longer cut off.

**New**
- Editor: "Popups (all small dialogs)" in Global styles with `--pop-*` for size, spacing, background, rounding, border, shadow, title and text color, button bar and buttons, plus an area "Global" with example popups (Message, Question, Three buttons, Form).
- Editor: new area "MXB-UI" collecting Menus, Plugins, Plugin window, Scene button, Plugin side menu and Now playing.
- Editor: fourth scope "Only this area" in Global styles (all pages of the current area).
- Editor: "Edit global styles for this type" opens the Global styles tab at the right element kind and highlights the values that affect the selected element (blue = style applies, orange = element has its own value); new scope "Applies to these pages (overrides global)" with page sets. Precedence: theme < global < these pages < only this menu < element.
- Editor: new element kinds "Menu texts / icon buttons" and "Boxes and bars" so every element has a global-style button; elements without a style show a hint.

**Fixed**
- Editor: "States" in the element tab applies only to the selected element, and menu/area/page styles never override a value set on the element itself.

### 0.9.54 - 2026-12-07

**New**
- The plugin window and side menu read their layout from the theme: `--mxw-row`, `--mxw-label`, `--mxw-tab`, `--mxw-pad`, `--mxw-width` (template pixels). Editor: Global styles > "Plugin window / side menu (layout)" re-lays out the page live. Without the variables the result is pixel-identical to before.
- Editor: new tab "Global styles" with colors and surfaces per state and part, border, rounding, font, text size, alignment, text offset and height for each element kind (buttons, tabs, dropdowns, spinners, checkboxes, radios, sliders, inputs, lists, texts/headings, panels), for all menus or only the current one. The inspector shows "Style: inherits ..." with an "Edit global style" button. Styles are stored in the project and exported in `theme.css`.
- Editor: image picker next to every surface, showing your own images and all game graphics with a filter (`game:img/ui/...`, exported as `/img/ui/...`).
- Editor: every dialog is editable. Dialogs that only exist underneath another one (Replay Controls and Classification, the Settings frame, garage, testing pit, server browser, multi pit, race info/setup, best laps, track image and more; 12 in total) get their own page.
- Editor: new pages "Scene button (MXB-UI)", "Plugin side menu (MXB-UI)", "Now playing (MXB-UI)" and "Viewer". The Scene button is also editable as context on the main menu, bike selection and Viewer. Test mode can navigate Main menu -> Viewer and open and close the side menu.

### 0.9.53 - 2026-12-07

**Improved**
- Plugin settings window (F8 / Scene): pages as tabs (up to 4 pages without groups, otherwise a dropdown), label left and control right even in the narrow window with wrapping labels, buttons full width with centered text, and the hint "Changes are saved automatically."
- Now playing: gear at the top right, title and artist, a timeline across the text column with elapsed and total time, larger centered buttons, and a "pause" icon on the play button. The widget is 152 high.
- `original-mxbui` and `dark`: round tabs (`--round-mxtab-off`, light inactive `--sprite-mxtab-off`, dark: `--dk-field`).

**New**
- Editor: in test mode the Local / World tab pair in the server browser now leads back as well (the other tab returns to the page of origin).
- Editor: selecting a row in the server list now enables Info / Join / Spectate, and the Server info dialog (`idd_serverinfo4`) is available as page Multiplayer > Server info (real server name replaced by a placeholder).
- Editor: page selection is now a dropdown for the area (main menu, Settings, Garage ...) with tabs for its pages under it, readable names ("Graphics" instead of `idd_graphic_options`), game order and Arrow / Page up / Page down in the tabs.
- Editor: real 16:9 backgrounds for the main menu (`menu-bg.jpg`) and bike selection (`bikes-bg.jpg`), recorded in the game as pure 3D scene at 1920 x 1080.

**Fixed**
- Editor: preview images are cache-busted with the build version (`?v=`), so old backgrounds no longer linger in the browser.

### 0.9.52 - 2026-12-07

**Improved**
- Existing installations without a theme choice get `original-mxbui` once: if neither `settings.ini` nor `htmlui.ini` names a theme, the plugin starts with `original-mxbui` and saves it as your choice in `<save game>\mxb-ui\settings.ini`. Anyone who later picks another theme, or already has one, is left untouched.

### 0.9.51 - 2026-12-07

**Improved**
- New installations start with `original-mxbui` (shipped `htmlui.ini` has `theme=original-mxbui`) so everyone sees the full potential without changing settings. Existing installations keep their value.

### 0.9.50 - 2026-12-07

**Improved**
- New theme chain: `original` -> `original-html` (1:1 in pure CSS) -> `original-mxbui` (CSS plus all improvements and widgets) -> `dark` (colors on top). `original-improved` was renamed `original-mxbui` and `original-html` now builds directly on `original` (generator `tools/make_original_html.py`). The old name stays as an invisible alias and a stored player setting is rewritten at startup. The vertical Settings templates now live in `original-mxbui/dialogs`.
- Verified by rendering 10 recorded pages before and after: `original-mxbui` equals the old `original-html` and `dark` equals the old `dark` pixel for pixel.

**New**
- Editor: "Copy style" / "Paste style" (right click, Ctrl+Alt+C / Ctrl+Alt+V) transfers sprites, colors, font, alignment, extra style and the own states of an element to all selected elements of the same kind, while position, size, content and function stay.
- Editor: state colors (background, border, radius per state) have the scope "All menus" / "Only this menu" / "Only this element".

**Fixed**
- Editor: the context menu closes on a click into the preview.

### 0.9.49 - 2026-12-07

**Fixed**
- Handlebars no longer disappear with the rider in the idle fly-around. "Disappear / appear" now parks the whole rig outside any menu camera immediately, without animation and without a mask.
- The Scene button stays visible (shown pressed) while the side menu is open, and a second click closes it.

### 0.9.48 - 2026-12-07

**Improved**
- "Scene" in the main menu is a text button in the bottom row, right-aligned directly to the left of the Viewer ring, using the same font and hover as the other bottom-bar buttons.

### 0.9.47 - 2026-12-07

**New**
- A "Scene" button in the 3D menus opens the side menu on MXB-UI > Scene. It is built like the buttons of the respective menu (main menu, text button in the bike selection's bottom bar, bottom right in the Viewer) and only shows in that menu. `original` and `original-html` keep the original style; `original-mxbui` and `dark` show the full potential.

**Improved**
- All features (camera, sun/background, rider, depth of field, music) are on by default until the player turns them off. Depth of field starts as "depth of field only".
- Settings are reorganized into three pages: "Scene" (camera, bike-selection views, smart camera, sun and background, rider, depth of field), "Music" and "Features" (switches, "Everything is on").
- The side menu takes the theme's panel instead of a fixed beige.

### 0.9.46 - 2026-12-07

**Improved**
- "Now playing" has no black title bar any more: the content starts at the top of the panel and the source is a small gray line above the title. The panel is lower (138 instead of 154).
- The F8 window title "Plugin settings" is a plain dark title in the panel and still the handle for moving.

### 0.9.45 - 2026-12-07

**New**
- Own icon `settings-gear` (56 x 32, three states `--sprite-settings-gear1/2/3`) for the Settings button, replaceable by every theme (color, gradient or image). `original-html` draws it as a mask in the state colors.

**Improved**
- "Now playing" is back in the settings look (black bar, `dialog440x470` panel, replay icons); the Settings button is an icon button at the far right next to Prev / Play / Next.

### 0.9.44 - 2026-12-07

**Improved**
- "Now playing" was briefly restyled after the game popups: title as dark text in the panel and replay icons plus "SETTINGS" on a dark strip at the bottom, without a "No preview" text for songs without cover. (Reverted to the settings look in 0.9.45.)

### 0.9.43 - 2026-12-07

**New**
- "Now playing" gets cover art, a timeline and replay buttons. Buttons are the game's replay sprites (`rwend`, `play` with play/pause symbol, `ffend`, three states), the timeline is the game's replay slider (click or drag to seek) with a "0:20 / 1:30" time. Covers come from Spotify, YouTube thumbnails, embedded mp3 images (ID3v2 APIC) or `cover.jpg` / `folder.jpg` / `front.jpg` / `album.jpg` in the music folder.

### 0.9.42 - 2026-12-07

**New**
- "Now playing" is its own dialog `idd_mxbui_nowplaying` at the bottom right, made of the game's building blocks, so it matches every theme and is editable in the editor (template `dialogs/idd_mxbui_nowplaying.html`). It appears for about 7 seconds on every new song and stays as long as the mouse is on it. Prev / Pause-Play / Next / Settings buttons; "Settings" opens F8 directly on MXB-UI > Music (`MXBPlugins.openFor`).

### 0.9.41 - 2026-12-07

**New**
- YouTube via Edge: whatever YouTube refuses to play embedded (for example official music videos) continues automatically on youtube.com in a hidden Microsoft Edge, including playlists, with ads muted and skipped and the cookie question rejected. Optional YouTube sign-in (Premium means no ads).
- Spotify as in the old UI: your own Spotify app (client ID), sign-in in the browser (PKCE), DPAPI-encrypted refresh token, background player "MX Bikes" or the Spotify app, playlists and links, random start, "Spotify is playing elsewhere - take over?", pause on the track and fade out on exit with the previous playback resumed afterwards. Client ID and token from the old UI configuration are taken over once.

**Improved**
- The Edge DevTools port is chosen freely instead of being fixed, links are never logged, and newer Edge versions that open `--app=about:blank` as `edge://newtab/` are recognized.
- Security: the small local Spotify server only answers with a random key (the old UI handed the token to every local caller).
- Start playlist/start song are supported, and F8 opens MXB-UI even when only music is enabled.

### 0.9.40 - 2026-12-07

**New**
- Music module, stage 1: page "Music" in F8 with Now playing, Play/Pause, Next, Previous, volume, source "My music (folder)" or "YouTube", playlists from `Documents\PiBoSo\MX Bikes\music` (files = "All tracks", every subfolder = a playlist; mp3/ogg/wav/flac/m4a), open folder / rescan, YouTube link and history (max. 8, names automatic), shuffle, repeat, autostart at the first main menu, pause on the track (fade back in in the menu), a "Now playing" notice, and fades as in the old UI.
- Security: the YouTube player runs in an iframe with its own origin and the plugin only accepts messages from its own page, so YouTube scripts cannot reach the plugin. Music files are served from the music folder only, and link inputs are never logged.

**Fixed**
- The undocked F8 window redrew itself hundreds of times per second.

### 0.9.39 - 2026-12-06

**Fixed**
- Camera and sun keys (Ctrl+Shift + arrows / + - / Page up-down / R / mouse wheel, Ctrl+Alt + arrows / + -) stopped working after a click into the menu; the page now passes them on and navigation ignores Ctrl+Shift/Ctrl+Alt.
- In the Viewer, Esc went back and also opened "Exit?"; only the space bar hides the interface now.

**Improved**
- Additive steps for camera, sun, strength and depth of field: click = 1 degree / 0.01, right-click or Shift+click = 10 degrees / 0.10, and the initial value can always be reached again. "Game's sun" is now called "Default".
- The Viewer shows a hint line with all camera keys and controller buttons (only with the camera module and while the interface is visible).
- Rider: "Hide the rider in the main menu" with "Disappear / appear" (default) or "Walk out / in (experimental)".
- F8 in menus docks between the header and footer bars (title and Done stay visible) or undocks as a window (title = move, corner = size), and the window captures the mouse so the camera does not rotate behind it.
- Controller: camera control also in the Viewer, L3 + right stick up/down moves the camera up and down, and the left stick no longer navigates menus (D-pad only).

### 0.9.38 - 2026-12-06

**New**
- F8 in the menus opens a side menu on the right edge (full height, slides in, opaque) while the menu stays visible and usable. While riding, the movable window remains.
- Bike selection with a controller: right stick rotates the camera, R3 + up/down zooms, R3 + left/right pans sideways; in the smart camera the stick orbits the part. XInput and DirectInput are both supported.

**Improved**
- Camera views follow `profile.ini`: `home_camera*` for main menu and Viewer, `home_camera2*` for bike selection, each with mode and free-cam values. When you leave the Viewer, the main menu takes over its view and that is what the profile keeps.

**Fixed**
- Without the camera module nothing is learned or saved any more.
- Profile > Modify: the camera move to the back is disabled for now (the handlebar disappeared).

### 0.9.37 - 2026-12-06

**Fixed**
- Rotating the camera with the mouse in the bike selection outside the HTML elements works again: the dialog and background image stay active for input and only the controls are switched off.
- In the Viewer the space bar ("hide / show interface") reaches the game.
- Rider Font no longer moves the camera, and the camera returns to its own view when a bike-selection dropdown closes.

### 0.9.36 - 2026-12-06

**Improved**
- Without an own sun, the "Sun and background" page shows the values of the game sun with the suffix "(default)" instead of just "game".
- Smart camera focus moves re-checked: Rider Font moves behind the rider, Helmet gives a close-up with slow circling.

### 0.9.35 - 2026-12-06

**New**
- Module "Depth of field" (only depth of field from the old graphics module, no AO or bloom): close-ups in 3D menus only, adjustable strength, off with ReShade/ENB.

**Improved**
- Narrow areas (floating window) are single-column: the label on its own line(s), the control below at full width, long texts and switches wrap, buttons full width with centered text.
- The glide to the default view no longer interferes with running smart camera, showcase or intro moves.

**Fixed**
- An empty sun in `scene.json` counted as an own sun at 60 / 0 degrees and silently changed the game sun; it now stays the game sun.

### 0.9.34 - 2026-12-06

**Fixed**
- Camera profile values are read from `profile.ini` as in the old UI (memory only as a fallback, plausible values only). Previously the bike selection could glide to an empty distance (camera inside the fender) and the smart camera reported "not possible".

### 0.9.33 - 2026-12-06

**Fixed**
- "Bike far away": in the bike selection without an own view the camera stayed on the main menu's view after switching sets; it now glides to the game's default view.
- Intro, showcase or custom camera values could end up in your profile because the game saves the menu camera on exit. Profile values are now written back before exit (Exit "Yes", closing the window, Alt+F4), when the module is switched off and on core stop.

**New**
- Default views for a fresh profile (main menu 2.75 m / -30 / 10 / -0.2, bike selection 3.3 m / -40 / 5) are set once after the update and via the button "Standard views (all menus)".
- Themes copied into the folder while the game is running appear when the Menus page is opened; modules can be switched in the game and core updates need no restart.

### 0.9.32 - 2026-12-06

**New**
- Optional modules, part 2: the 3D menu functions of the old UI as a module - an own view per 3D menu with transitions (also between the two camera sets without a jump), smart camera in the bike selection (approaches parts, orbits helmet and goggles, returns after idle), showcase in the main menu (menu fades out, rider walks out, camera orbits with close-ups, any input ends it), start intro with curtain, back camera when editing the profile, sun, menu background, rider out/in/hide and the old keyboard shortcuts.
- Settings on the plugin page "MXB-UI" (Modules / Camera / Sun and background / Rider).

**Improved**
- Camera and sun are found by signature instead of value search; the chest protector and neck brace move along with the rider (they used to float in the air); the curtain also covers the game view (no menu flash); the camera model has built-in start values and is saved while learning.
- Hooks use MinHook 1.3.3 (official source, license included) and are only active when a module is on.

### 0.9.31 - 2026-12-06

**New**
- Optional modules, part 1: MXB-UI registers itself as the plugin "MXB-UI" (pages Modules / Camera / Sun, shown like any plugin in Settings > Plugins and the F8 window). Camera: own view per 3D menu (main menu, bike selection, Viewer) with smooth transitions. Sun: elevation 30-89 degrees, direction and brightness, in 3D menus only. Off by default, settings in `mxb-ui\scene.ini`; F8 in 3D menus opens the window directly on MXB-UI.

### 0.9.30 - 2026-12-06

**New**
- Original menu sounds. The game's own UI sound samples are played by the game itself (the plugin finds the UI sound table and the page reports `sound <file>`): button hover and click, tab, checkbox, radio, dropdown and slider, with hover also on controller focus. Themes can switch this off with `--ui-sounds: off`.

### 0.9.29 - 2026-12-06

**Fixed**
- Left/right on dropdowns is reliable: a bike change makes the game hang for about a second, so key releases used to arrive late and trigger up to 9 extra steps. The plugin now reports held keys every ~80 ms and repeats only as long as that arrives. The arrow button briefly shows "pressed" when changed via pad or keyboard (`.sub-btn.pressed`).

### 0.9.28 - 2026-12-06

**Improved**
- In single-column menus (for example Bike Selection) left/right change the value directly, with no green edit mode.
- Typographic characters that the game fonts only have as boxes (right single quote, curly quotes, en/em dash, ellipsis, euro, non-breaking space) are drawn as `'`, `"`, `-`, `...` ("22' O'Neal").

### 0.9.27 - 2026-12-06

**Improved**
- Dropdowns without a neighbor left/right in their row open directly with A. Multi-column pages keep the selection step (green ring).

### 0.9.26 - 2026-12-06

**Fixed**
- Input fields, the search field of an open dropdown and the chat history use the vector version of the field's game font (`main.otf` / `chat.otf`) instead of Arial, so the font no longer jumps while searching. Only a theme's own `--ui-font` overrides this.

### 0.9.25 - 2026-12-06

**New**
- One table standard for all tables (`web/table.js`, `MXBTable.style`): own tables (Plugins page, theme list) follow the game tables - dark gray text, red selection, black mouse-over. A theme sets the standard with `--list-*` on `.w-list` and can override individual tables.

**Improved**
- The bold font on selected rows is off by default (`--list-sel-bold: 1` switches it back on).

### 0.9.24 - 2026-12-06

**New**
- One popup style for all popups. All small dialogs (19 game popups such as Exit, error, delete/overwrite/save, keep resolution, press key, leave race/testing, plus MXB-UI's own like the update question) are filled from a configuration into the theme's popup template (`themes/<theme>/popup.html` with `--pop-*`): title, text lines, form rows (label plus input or dropdown, for example login, server password, profile) and buttons. 25 game popups are covered; popups grow with their content (up to 800 wide, then wrap) and own calls can set `width`, `minWidth`, `maxWidth`, `minHeight`.

### 0.9.23 - 2026-12-06

**New**
- Popup module `web/popup.js` (`MXBPopup.build`): builds popups from the same parts as the game's own (`dialog600x200`, centered title, dark button bar with `b_button`), so they look native in every theme. The update question uses it; `.mx-popup` is the theme hook.

**Fixed**
- Group headings (PROFILE / MORE) are `skip` rows now, so keyboard and gamepad no longer get stuck at them.

### 0.9.22 - 2026-12-06

**Fixed**
- Tables scroll along with the selection, so the selected row is always visible (applies to all tables, including the Plugins page list in edit mode).

### 0.9.21 - 2026-12-06

**New**
- Edit mode for all values: arrow fields and dropdowns with arrows behave like sliders (A = edit mode, left/right change, A/B/up/down end it; a second A opens a dropdown's list). Dropdowns with only a down arrow open directly with A.
- The right stick scrolls plugin rows, tables and open dropdown lists (XInput and DirectInput; PlayStation Z/Rz).
- Auto-check interval adjustable: 30 min (default) / 1 min / Off (`update_interval` in `settings.ini`).

**Fixed**
- Within the settings area left/right now stay in the area instead of jumping to "Profil" at the top right.

### 0.9.20 - 2026-12-06

**Improved**
- The Plugins page scrollbar is a real list scrollbar (own element type 13 with the exact structure and classes of the list scrollbar), so theme rules apply equally.

**Fixed**
- Navigation: down from "Profil" now goes into the settings area first; right from "Zurucksetzen Allgemein" no longer jumps diagonally.
- The button no longer flickers while scrolling or changing pages (own page elements are recognized by name, not position).

### 0.9.19 - 2026-12-06

**Improved**
- Settings remembers your own pages: leaving Settings on "Menus" and re-entering opens "Menus" again, and switching from "Menus" straight to "Input" no longer flashes Graphics first.

### 0.9.18 - 2026-12-06

**Fixed**
- Controller: L1/R1 tab switching moves the frame along with the focus; the Plugins page no longer jumps when opened (templates are preloaded); plugin settings have a real scrollbar (click pages, drag the thumb, mouse wheel) and up/down scroll along; B on the Plugins page steps back through tab and Settings correctly.

### 0.9.17 - 2026-12-06

**Fixed**
- Update check reliability: the game could show "Up to date" for a newer release because the web server cache kept serving an old `update.json`. Caching is disabled in the download folder and the plugin requests `update.json` / `.sig` with a changing `?t=`.
- The update pop-up is secured: no input for the first second, focus on "Later", modal for navigation, and the first press in a newly appeared window only shows focus, so a key press meant for the menu can never install an update.

**Improved**
- In-menu update check every 10 instead of 30 minutes.

### 0.9.16 - 2026-12-06

**Improved**
- On the Input pages a short tap (< 0.35 s) of LB/RB switches the tab, while holding only tests the button, so clutch and rear brake testing no longer collides with tab switching.
- The first focus is the open tab, and it stays there after A on a tab.

### 0.9.15 - 2026-12-06

**Improved**
- Controller navigation prefers elements in the same column (up/down) or row (left/right); a column change needs left/right.
- The update question appears for every version found (as long as you did not choose "Later" / "Skip") and only in the main menu, with an additional check when returning from a track or server (last check > 10 min). Esc without a question no longer counts as "Later".
- The input display on Settings > Input updates at 60 Hz while drawn (previously choppy at 20 Hz).
- The controller test mode (View/Select) is removed: on the Input pages the left stick, triggers and LB/RB only operate the input display, D-pad and buttons navigate.

### 0.9.14 - 2026-12-06

**New**
- The Xbox/Guide button cancels the "Assign key" dialog (read through `XInputGetStateEx`, the game does not see it), with a theme-independent hint banner (`--pad-banner-back` / `--pad-banner-text`) if a controller has been used.

**Improved**
- The tabs "Menus" / "Plugins" are real entries of the game dialog `idd_options` (same renderer, layer, dimming and focus). Templates get placeholders right after the last game tab; third-party themes without them continue the tab row.
- Menus page navigation: the direction only counts if the near edge lies beyond the middle of the current element; tables have edit mode like sliders.
- The automatic update check while playing only runs in the menus, never on track, in pits or on a server.

**Fixed**
- Controller test mode did not switch off cleanly (a second input source joined after 2 seconds).

### 0.9.13 - 2026-12-06

**Improved**
- The update area is complete: "Install" button and note no longer stuck into the theme column, status in color (green / orange / red; game colors are ABGR, the error red used to be blue) with the time of the last check, a one-line note, and "Check now" / "Auto check" / "Install x now". It checks every 30 minutes while playing (not while driving) and when you open the Menus page (last check > 5 min).
- Dropdown search with the on-screen keyboard: B only closes the keyboard, the filter stays, the pad scrolls the filtered list and A selects. The pad also operates a list opened with the mouse.
- After a mouse click the pad continues from there.

**Fixed**
- Dropdowns without arrow buttons no longer change value with left/right.
- The mouse cursor was drawn under dropdown lists.

### 0.9.12 - 2026-12-06

**Fixed**
- Re-binding Lean with a controller: A triggered on press, so the binding dialog accepted "XInput A / Button 1" immediately. The plugin now passes page actions of Enter/space/pad A to the game only after release (applies to all themes and also the keyboard).
- The tabs "Menus" / "Plugins" lay above the dimming of the binding dialog (they now use the layer of the settings dialog).

**New**
- Sliders are selected first with A (green border = edit mode, `.nav-edit`, `--nav-edit-ring` / `--nav-edit-glow`), then left/right (LT/RT = steps of 10) change the value, so left/right no longer get stuck on sliders and Misc is fully reachable.

### 0.9.11 - 2026-12-06

**Improved**
- Seamless start and page changes: states are numbered and the page reports "painted"; until then the WebView renders invisibly and the game keeps its menu. With MXB-UI active you never see the classic menu, at most a line "MXB-UI loading..." in the game font after 300 ms. The page renders during the splash screen and the controller search moved there. Start takes 47-78 ms until the menu appears, with at most one frame without a menu; page changes show no empty frame.

**Fixed**
- Hardening after a full code review: WebView2 crash recovery, freeze failure handling (retry every frame), a compatibility hint after a core reload, inputs only to the visible layer, a data race in the update, lost position of centered texts, password field visible above `mx-text`, on-screen keyboard staying open after field loss, endless marquee loop, dropdown listener leak, language file reloaded on every message, and the structure check disabling HTML after a single outlier (now 3x, 1 s apart).

### 0.9.10 - 2026-12-05

**Fixed**
- Alt+Tab in a borderless window: after returning, the interface could be gone. On every activation of the game window the composition target is recreated and the layer reattached (logged as "Game window activated" / "Layer attached again ...").

### 0.9.9 - 2026-12-05

**New**
- In-game notice for Windows compatibility mode: the HTML interface cannot run in that case, so the plugin shows the game's own error box `idd_error` in original look ("MXB-UI: Windows compatibility mode is on" / "mxbikes.exe > Properties > Compatibility: turn it off") once per start in the main menu. Esc, Enter or a click on Close dismisses it, only on release so the same Esc does not land in the main menu.

### 0.9.8 - 2026-12-05

**Fixed**
- Windows compatibility mode (for example Win7 mode set by another plugin or launcher) prevented WebView2 from working. The log now names the cause and the remedy ("CAUSE: Windows compatibility mode ..."), the installer warns about it, and the User Guide has a new "Troubleshooting" section. `__COMPAT_LAYER` is no longer passed on to WebView2.

**Improved**
- Documentation: the analysis page is now "Game Analysis: Findings & Solutions" with a section "How we analysed the game", an overview table problem -> finding -> solution -> section and new sections on input devices, version badge, Steam overlay, plugin loading, WebView2, fonts and test setup. Pages are renamed and reordered: User Guide, For Developers: Plugin API, UI Editor, Themes & Attribute Reference, Game Analysis, Technical Reference.

### 0.9.7 - 2026-12-05

**Improved**
- The plugin developer documentation was verified by building a real C++ plugin from the page alone (two pages, switch, selection, slider, text field, button, own INI, event log); 15 ambiguities were resolved: a complete C++ skeleton (compiled verbatim, all 5 exports), event encoding, slider values, start page, no `close` at game end, folder and file names, buffer sizes.
- The Developer Guide and the User Guide plus Themes reference were checked point by point against the code and corrected; the editor guide was written from the editor code.

**Fixed**
- Update question and floating window shared a dialog ID (now separate).
- The loader re-checks a freshly installed update before loading (signature, core hash); `Deploy.ps1 -Check` also compares the core; the shipped `htmlui.ini` always contains the current keys (previously `update_url` was missing). Loader version 3.

### 0.9.6 - 2026-12-04

**Fixed**
- Switching plugins in the floating window did not send a `preview` event, so the old HUD stayed visible.
- The plugin version resource was never read (wrong format placeholder); Register, `MXBUI_PLUGIN_INFO` and the version resource all appear in the version badge now.

**Improved**
- Plugin documentation after an independent review (28 findings): new section "Adding it to an existing plugin (step by step)", "What players see with a controller", "Details and limits", notes on `extern "C"`, mandatory exports, threads and self-update. The example plugin now includes `link`, so it covers all building blocks, and the header compiles warning-free in C and C++.
- Documentation site restructured: the AI-oriented brief was removed and a new "UI Editor" page (12 sections including keyboard shortcuts) was added; the editor help now names the correct folder `mxb-ui_data` and theme selection under Settings > Menus.

### 0.9.3 - 2026-12-04

**New**
- Plugin versions in the version badge: the loader (version 2) assembles the list from three sources, once per plugin - `Register()`, the new macro `MXBUI_PLUGIN_INFO("Name", "1.0", "Author")` (export `MXBUI_PluginInfoData`) and the Windows version resource (ProductName / ProductVersion) of the `.dlo`. Plugins do not need to report their version twice.
- The MXBMRP3 demo integration is updated with the new header and tested in the game.

### 0.9.2 - 2026-12-04

**New**
- Version badge (Ctrl+V): on HTML pages it shows the game version, the registered plugins and MXB-UI, for example `beta21g - MXBMRP3 1.36.1.1 - MXB-UI 0.9.x`. While riding the game's own badge remains.

**Fixed**
- Steam overlay (Shift+Tab): the overlay appeared underneath the menu. The plugin now asks Steam's overlay renderer every frame and hides its layer while the overlay is open.

### 0.9.1 - 2026-12-04

**New**
- On-screen keyboard for the controller (`web/osk.js`): A on a text field opens it, QWERTY (English) or QWERTZ (German with ae oe ue ss) plus a symbol page. A types, B cancels, X deletes, Y space, LB/RB move the cursor, LT is Shift, RT symbols, View switches layout, Start confirms. Settings > Menus > Controller: on/off and layout Auto / English / Deutsch.
- PlayStation and other controllers in the menu: DualShock 4, DualSense (cross = A, circle = B ...) and generic DirectInput pads are read non-exclusively and translated to the same actions as Xbox pads.

**Improved**
- Dropdowns opened with the controller start without a search field (the D-pad scrolls); search with Y or "up" above the first entry, with the hint "Y: search".

### 0.9.0 - 2026-12-04

**New**
- Self-update with reload in the running game. The plugin is split into a small loader (`plugins\mxb_htmlui.dlo`) and a core (`mxb-ui_data\mxbui_core.dll`). The loader keeps the registrations of other plugins (MXBMRP3 stays registered during a reload) and swaps the core at the start of a frame.
- Update flow: a background check at startup (can be disabled), a question in the main menu ("Install and reload" / "Later" / "Skip this version") and Settings > Menus > Updates (installed version, status, "Check for updates", "Check at start: On/Off", install button). Never while riding. Updates land in `%LOCALAPPDATA%\MXBikesHtmlUI\versions\<x.y.z>\` and game graphics and custom themes are taken over from the installation.
- Security: `update.json` plus `update.json.sig` (ECDSA P-256) with the public key inside the plugin, ZIP verified via SHA-256 and the core file checked against the signed hash before every load. Without a valid signature nothing happens.
- Developer reload: a newly deployed core can be loaded without restarting the game; the package build produces the update ZIP and signature; the installer merges `htmlui.ini`.

**Improved**
- Download packages are no longer served from a CDN cache (`no-cache`), so players always get the current build.
- A request to the download host that offers client certificates is repeated without one (previously error 12044).

### 2026-12-04 - pre-release builds (before 0.9.0)

**New**
- Plugin settings: "Plugins" page, interface for other plugins. The page (`idd_mxbui_plugins`) has a plugin dropdown, a page list with groups and rows built from game building blocks (checkbox, arrows, dropdown, slider, input, color, key binding, buttons, hints), profiles, footer actions, status and scrolling. The C header `src\mxbui_plugin_api.h` (header only) offers Register / Publish (JSON) / callback or poll / Unregister; `MXBUI_Load` loads MXB-UI itself if needed. Example plugin `examples\settings-plugin` shows all types.
- Floating plugin settings window while riding: `plugins_key` (`htmlui.ini`, default F8) or the button "Plugin settings" below the pause menu opens a window with plugin and page dropdowns, movable by its title (position remembered) and slightly translucent. While riding, the game receives all input except over the window. New event `preview` (on/page); the MXBMRP3 bridge uses it to hide its own menu.
- "Menus" settings page as its own dialog `idd_mxbui_options` (tab right of the game tabs): theme table with Apply (double-click or Enter = apply), "Reload interface" and "Classic interface"; every theme can override the template. The plugin accepts `theme\t<name>` and `reload` and sends the list of installed themes.
- Theme preview: below the table a 16:9 `preview.png` plus name, description, author, version and "Made for" from `theme.json` (`author`, `version`, `game`). Built-in themes have preview images; the editor can set theme info and image and writes `theme.json` and `preview.png` on export.
- Vertical settings tabs in `original-html` and `dark` (like the pit box), generated by `tools\vertical_settings.js`. Our tabs "Menus" and "Plugins" attach themselves.
- Folder layout like MXBMRP3: shipped files in `plugins\mxb-ui_data\` (the old `htmlui\` folder still works as a fallback) and the player's choice in `Documents\PiBoSo\MX Bikes\mxb-ui\settings.ini`. The header exposes `MXBUI_DataDir` / `MXBUI_UserDir`.
- Demo integration for MXBMRP3: a bridge reads every tab (texts and click areas per row, real option names) and triggers actions through the same click areas, with a patch for the author, an integration description and a tested demo build.
- Keyboard and gamepad navigation ("couch mode") in `web\nav.js`: spatial focus across all controls of the top dialog level (OK = press/open/select, Back = close list or Esc, left/right = value, LT/RT = 10 steps, Page Up/Down or LB/RB = tab, Start = Done/Start/Continue). The start focus is remembered per page and tab, the focus ring is `.nav-focus` (`--nav-ring`), and the mouse hides it. While `idd_wait_control` (key binding) or `idd_calibration` is visible, no keys or gamepad messages are intercepted.
- Typeable slider values: `.w-slider { --slider-input: value; }` makes the value text clickable; type only the number (unit and prefix fixed), Enter applies, Esc cancels, arrow up/down = one step; `--value-font` sets the font; `value-text` / `value-input="off"` attributes control mapping. The number-to-step conversion is learned in the game. Active in `original-mxbui` (then called `original-improved`) and `dark`.
- Texts are no longer clipped: the game's italic fonts extend beyond their character cell, so the label now gets an overhang margin and is shifted by exactly that amount. Right-aligned texts no longer shift up to 2 px depending on resolution.
- Fonts as vector fonts (`img\fonts\<name>.otf`, redrawn from the atlases by `tools\fnt2otf.py` with identical advance widths), sharp at any size. Themes can use TTF/OTF/WOFF(2) via `@font-face` and `--font-main`, `--font-chat`, `--font-data`.
- Performance: every 10 s the plugin can log its own time per frame (`perf=1`). State is only sent after input or page change, otherwise at most 20/s when visible; while riding, HTML only serves the pause menu, chat input and chat lines, and after 3 s the WebView is frozen (`TrySuspend`) and woken on the next display. Measured: main menu 128 -> 54 us per frame, Testing menu 330 -> 80 us, pit box 38 us, riding 29 us.
- Dropdowns build only visible rows (5,000 entries: opening in 33 ms instead of hanging), search directly in the value field (typing filters, Esc restores, Enter selects), and Esc closes an open dropdown first.
- Controller on Settings: tab column and page content are separated (up/down stay in the content, left from the left edge goes into the tabs), so key bindings on Settings > Input and the "Plugins" tab are reachable. B steps back from content to tab.
- Own elements with game actions: custom content inside a placeholder replaces the label while keeping action and state (`<mx-button item="id_settings"><svg/></mx-button>`); any element with `mx-item` + `mx-act` (+ `mx-value`) triggers game actions, `data-mx-state` shows ready/off/missing, and `mx-text` shows live values (never password fields). The plugin only accepts messages from its own page origin.
- Download package (`mxb-htmlui-<date>.zip`): plugin, themes, installer `Install.cmd` / `Install-HtmlUi.ps1` (detects standalone and Steam, keeps `htmlui.ini`), `Uninstall.cmd` and README. Converted original graphics and fonts are shipped (160 sprites plus fonts) with a note that they are PiBoSo's property.
- Theme `dark`: a pure recoloring of `original-html` with a small palette (`--dk-panel`, `--dk-field`, `--dk-control`, `--dk-heading`, `--dk-text`), an accent only for hover, pressed and active tab, and uniform rounding (areas `--dk-radius` 8, controls `--dk-radius-sm` 5; header bar, screen-wide dimming, heading bars, input fields and lists stay square). The runtime switch `--game-colors: dark` converts colors fixed by the game: light areas become `--scheme-back`, gray and black texts `--scheme-text`, signal colors keep their hue but get lighter.
- Theme `original-html`: all sprites that only set a background or change on hover/click (arrows, checkbox and radio boxes, +/-, refresh, session start, replay buttons, home button, chat player list) are pure CSS with SVG masks and state colors `--state-1..3`, `--state-r1..3`, `--state-icon`. Sort arrows use `--sort-arrow: triangle` and `--sort-color`. Visually identical to `original`.
- Editor: a full layout editor. Real original graphics and fonts (160 sprites, fonts main/chat/data, language texts), a Resources tab (replace, remove, reset sprites and fonts, add your own, export `img\`, `fonts\` and `theme.css`), multi-selection (Ctrl+click, rectangle, Alt+click for the element below), smart snap with guides, grid (1/5/10/20), 8 handles (Shift = aspect ratio), align and distribute, multi-edit, copy/paste/duplicate and arrow-key nudging. Element states via CSS (background and border color plus corner radius per state, for all elements with a sprite or only one element) with "Back to textures". Layer order (Bring to front / Send backward / Ctrl+] / Ctrl+[, drag in the element list, "Layer n / m" in the inspector), per-element lock (Ctrl+L, "Unlock all on this page"), named projects in the browser (IndexedDB, Ctrl+S) and a complete project file `<name>.mxbui-project.json` (also accepts exported theme ZIPs).
- Editor: History tab with named steps (click to jump, undone steps grey and redoable) that survives reloading (last 100 steps); undo/redo first switches to the affected page. Zoom (Ctrl+mouse wheel at the pointer, -/+/Fit, Ctrl+0/1/+/-), panning (Space+drag or middle mouse), transform handles toggle (T, Ctrl+T in fullscreen), mouse pointers that show the action, and a Design / Test switch (Ctrl+E): test mode operates the interface like in the game from a navigation map of 47 recorded transitions, with keyboard and gamepad (Back / Done / Cancel / OK / Close / No and Esc go back; Esc on the main menu opens "Exit MX Bikes?").
- Editor: context dialogs. Only the dialog the page is named after is editable; all other visible dialogs are dimmed, locked and collapsed in the element list ("context - click to edit"); the "edit" link releases a context dialog for the current page only. Shift+click selects ranges. Page list shows edited pages (dot, red/bold), shared dialogs (circle) and custom plugin pages (italic, "(custom)"). "Based on" switches a theme directly without own changes, otherwise asks "Start a new theme based on ...?" after saving the current one. Extra recordings via `extra-areas.json` (key-binding dialog and more) bring the editor to 40 pages and 49 transitions.
- Editor zoom without stutter: the preview renders at a fixed 1600 x 900 and is only scaled with CSS, selection frames and handles keep their screen size (`--eds`), and after 250 ms of rest the render resolution is raised so text and lists stay sharp.
- Mouse camera interaction: "mixed mode" - while the pointer is over HTML only HTML reacts, over a free area the game's own camera input works.
- When the game runs as a server without a menu UI, the plugin stays passive.

**Improved**
- Settings pages and elements: arrow buttons of spin/slider/dropdown take their width from the unrounded element height (`--hpx`) so lists no longer shift at odd scalings. Mouse cursor over input fields is the text cursor in the preview.
- Documentation: user manual, developer manual, theme reference and analysis fully in English, published as a documentation site at server.dmkrtz.de/mxb-ui/ (HTML with table of contents, each page also as Markdown, everything as ZIP). A new "For Plugin Developers" page covers how it works, three ways to integrate, a quick start in C, all building blocks and events, profiles and actions, the floating window and `preview`, folders, performance rules, testing, a case study and a checklist, with eight rendered images.
- Every comment, log message, script output and INI text of the plugin is in English.

**Fixed**
- Start: the page ran under `mxbui.local`, where WebView2 waits about 2 s for name resolution. It now uses `mxbui.example` (old INIs are converted): the page is ready after 64 ms instead of 2036 ms.
- F8 only opens on the track and the window closes when leaving; the input display is no longer drawn twice; the installer now adds new keys and pages to an existing `htmlui.ini` while player values stay.
- Handles regained their air after a theme rebuild reset `background-clip: content-box`; the keyboard no longer clicks the first operable element on Enter without a prior arrow/Tab selection.
- A crash when the game unloaded a registered plugin: modules with a callback now stay loaded until the game ends.

### 2026-12-03 - first public builds (before 0.9.0)

**New**
- The first release of the plugin: a complete replacement of all menus in the original look. Analysis of the game's 12 item types, events and engine API; the plugin redirects the two UI calls (input and drawing), pauses native drawing and input in HTML mode, keeps dialog logic running and sends clicks through the engine's own event function. WebView2 (Visual Hosting, DirectComposition) draws transparent over the OpenGL image. F9 toggles between HTML and classic UI, and unsupported pages stay native automatically.
- Runs without fixed addresses: the plugin locates every needed place in the game by pattern search at runtime and verifies the item layout on real data. If a pattern is missing the plugin stays passive. Works with the standalone and the Steam version (their API command numbers differ and are detected).
- Display in the original look: position-accurate from the game rectangles, colors, sprites and alignment from the `.mnu` files, and the original font "Enter Sansman" as a glyph atlas. Lists are canvases in the original look with the original scrollbar, only visible rows drawn, column headers and sorting.
- Multilingual: the plugin reads the text table loaded by the game and sends it on every language change; own texts live in `web\lang\<language>.json` (`data-str` / `MXB.t()`).
- Theme system: appearance moved completely to CSS (`base.css` for technology plus `themes\original.css`), the whole interface as HTML templates (`themes\<name>\dialogs\*.html`, 132 dialogs and 1706 elements as readable `<mx-TYPE item=... style=--x/--y/--w/--h>` placeholders in pixels of 1600 x 900), `theme=` in `htmlui.ini`, a `themes\README.md` guide, example themes `example-dark` (about 30 lines) and `modern` (own main menu) and the theme chain via `theme.json` `{"extends": ...}`.
- `mnu2html` translator: all display-relevant `.mnu` keys become HTML attributes (font, size, text offset, alignment, colors as `#rrggbb(aa)`, sprites with states, checkbox position/size, handle width, dropdown rows/height/width, columns, header row, sort arrows, scrollbar, search and input field colors) plus element variants such as `arrows` (left/split/right/none), `opener`, `box`, `scrollbar` and `align`. `ui.ui` is translated to `ui.html` with tooltips and hints, and an attribute reference table documents everything.
- The whole game UI in HTML: box, garage with all tabs and notes (multi-line text), settings from the box, riding HUD, replay viewer, best laps, bike selection, track info, multiplayer (Local) with chat, pit box, Event Info / Results / Track Info and race settings. Key displays on Input 2/3, the input display (steering, throttle, brake, clutch, rider position) and the force-feedback display are drawn in HTML from read-along data.
- Original logo, mouse pointer, tooltip (1 s delay, game placement) and hint box with arrow per corner.
- Theme `original-improved` (later `original-mxbui`) as an add-on to the pixel-faithful `original`: step slider with fields and dividers, proportional scrollbar handles with hover, shadow below dropdowns and a wider name column in the server browser; behavior switches via CSS variables (`--slider-steps: fields`, `--scroll-knob: proportional`).
- Plugin test and developer tooling: mode switch HTML/classic in the same game state, a pixel comparison tool with 1 px tolerance and a dialog coverage report (65 of 132 dialogs verified live, 78 including multiplayer).
- German language file `deutsch.str` for MX Bikes (705 entries, "du" form, real umlauts, MX terminology such as compression and rebound damping, preload, sag, fork height, holeshot), built and checked against the game's `english.str` with an installer and a way back.

**Improved**
- Corner radii measured from the original TGAs (buttons r = 5.75 px, slider track and handle 3.75 px, dialog areas 10 px) and drawn as true circular arcs; simple areas and boxes are CSS, only real graphics are PNG. Slider handle with air all around, step sliders with equal fields, and bigger proportional scroll handles for lists.
- Lists: cells and headers are shortened with an ellipsis and scroll back and forth as marquee text on hover.

**Fixed**
- Game colors: the game stores them as `0xAABBGGRR`, but MXB-UI read `0xAARRGGBB`, so red and blue were swapped (list selection now red, bars brown, key displays red). Bar classes are `.throttle`, `.brake`, `.rearbrake`, `.clutch`.
- Slider `sprite1` / `sprite2` were swapped, spin `text-pos` counted from the wrong edge, locked controls are drawn at half brightness, all element edges are rounded to whole pixels like the engine.
- Leaving an input field no longer submits the text like Enter, Enter in multi-line fields sends (as in the original chat), Esc reports "cancelled", and the chat history shows colored rows.
- Input contents and passwords are no longer logged, and `state.json` is only written in test or developer mode.
