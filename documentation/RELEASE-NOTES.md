## MXB-UI {VERSION} - Stable

MXB-UI replaces the complete MX Bikes menu interface with a web page in the original look - themes, a browser editor, controller navigation and
many features the game lacks. Its setup offers **MXB TrackTalk** (proximity voice chat, off until you switch it on) and **MXB Runtime Fixes** (faster
loading, crash fixes) as options - plugins of their own with their own downloads; the ZIP holds MXB-UI only. Standalone and Steam version.

> **Dirtworks RTX / Graphics Overhaul RTX (a replacement `opengl32.dll` beside the game):** it is advisable **not to run MXB-UI together with them**. It works, but with limits: the scene module (the menu sun and background colour) is switched off for the run so the main menu is not lit wrongly (`[modules] replacement_ok=1` in `config.ini` keeps it on - and also the device scan that crashed while a track loads - at your own risk), MXB-UI sets the game's viewport and scissor box back itself, and the picture can still differ from the original look. If something looks wrong, switch the replacement OpenGL off first before you send a report.

Fixed issues: #21, #22, #23, #24, #25, #26, #29, #31, #34

### What is new in 1.2.30 (with the previews 1.2.5 to 1.2.29)
**New**
- **MXB TrackTalk 1.0.31 and MXB Runtime Fixes 1.0.15 come with this release** (the setup installs them as options). The loader goes to 9: MX Bikes has to be restarted once after the update.
- **Theme options** (colours, corner radius, choices, tile pictures) in Settings > Menus > Customize ...; themes changed while the game runs are picked up without a restart.
- **Reports work both ways**: a bell in the main menu and My Reports (your reports and the public list, with "Fixed in" and the developers' replies), an optional private contact that never goes into the public issue, release notes that name the reports they fix, and more diagnostics for a small or misplaced game picture (window and monitor sizes, DPI, replacement OpenGL, compatibility flags).
- **The crash window** has a new layout. A crash of the game alone can be reported too (always asked, never sent by itself), and when the crash is one MXB Runtime Fixes fixes, the window says so, opens the download page and shows a short install guide.
- **Updates for plugins without GitHub, key or code** through a `<plugin>.update` file; the new website page Plugin update tool makes it. Such updates are shown as "Not signed" and tied to the host they first came from.
- **Menu camera** is quick again (0.5 s between menus); the mouse wheel over the plugin window no longer zooms it; leaving the bike selection no longer keeps it on a part.
- **Top-right bar**: one line-art icon set for all tiles, media buttons and plugin buttons.
- **MXB-Mods browser**: sign-in pages of the file hosts open in your normal browser, so no password is typed into the game.
- All texts are translated in all 8 languages (crash report, Runtime Fixes, update guide, Heading, plugin updates, theme options).

**Changed**
- **Mouse pointer in borderless / fullscreen** is drawn into every game frame by the plugin (it was part of the page's picture and moved only 16 to 50 times a second). In a window with a title bar Windows' pointer is used as before.
- **The floating plugin window (F8) and HUD cards** keep clicks, slider drags and the wheel from also reaching the game's camera and replay controls.
- Ending the game no longer waits up to 15 s for a stuck update check (2 s at most).

**Fixed**
- **Crashes**: after changing the track in Testing (#34), the report's screenshot running out of memory (#24), and while a track loads with a replacement OpenGL (heap corruption in the DirectInput device scan).
- **Replacement OpenGL (Dirtworks RTX, Graphics Overhaul RTX)**: the picture no longer shrinks into the bottom-left corner in menus over the track (#21 to #26, #29, #31), the main menu is lit right, the menu sun and background colour are left alone.
- **Spotify** connects again (the sign-in link was cut off) and plays again after a pause; the volume slider works for a paused player.
- **Hide Rider** hides the rider from the first frame; opaque dropdown lists in the MXB-UI themes; right stick / held pad directions no longer scroll menus endlessly when the release message is lost; Heading is named after the game's own term in German, Italian, Portuguese and Finnish.

**For theme authors**
- **Design engine**: runtime values as CSS variables (`--win-w`, `--stage-ratio` ...), `data-shape`, `data-role`, `data-state` and `data-slot` to select in CSS, cascade layers, `--content-fit` (stretch, fit, fill, a number or a length, per theme, page or panel), `--anchor: block`, `--modal-widgets: keep`, `--unplaced: hide`, list tokens `--list-zebra` and `--list-line`, list text size and row height (`--list-font-scale`, `--list-row-scale`, header and sort triangle pixel-exact), theme options. See `web/themes/README.md`.
- **Tools**: `npm run theme:check` (the MXB-UI themes in three window shapes and two panel modes: clipped texts, items outside the window, bars without content), `theme-shots` (every state as a PNG, `--css` tries a switch), `theme-diff` (pixel comparison that keeps the original themes identical), the layout checks (ratios, overlaps, modals).
- **UI Editor**: theme options, the engine's switches as drop-downs, import of a plain theme with its options and preview picture.

**For plugin authors**
- **Plugin API 4**: open the plugin window (F8) yourself (also on the track and in the replay), learn when it opens or closes, ask whether MXB-UI has taken keyboard or controller (`GetInputCapture`), read the key that opens it (`GetSettingsKey`). **Plugin API 5**: your own buttons in the main menu's top bar and `SetSceneFocus`, which swings the menu camera in on a point of the 3D scene (as close as 0.2 m, circled slowly, turned and zoomed by hand, exact menu camera model, no limit on the orbit distance, everything nearer and farther blurred). `GetWindowState` also gives the window's rectangle (loader 9).
- Update through a `<plugin>.update` file, signed or unsigned, with the Plugin update tool; `documentation/PLUGIN-UPDATES-FOR-AUTHORS.md`. A plugin translates its own texts with `lang\<code>.json`.

**Server and tools**
- The **report service** has an admin dashboard (reports, filters, crash details, replies as a public GitHub comment, open / close, activity chart, event log; password protected) and the mailbox behind My Reports.
- `perf=1` also logs the page's real frame rate; the in-frame capture takes every picture on Windows 11; `ui_fps_limit` in `htmlui.ini` (default: Chromium's 60 fps limit stays).
- The full list is in the changelog.

### What was new in 1.2.4 (with the previews 1.2.1 to 1.2.3)
- **Faster rendering**: MXB-UI no longer makes the graphics driver wait in the render path (the bound texture, texture sizes, the overlay and the projection matrix are noted instead of asked), and the menu background colouring and the smart camera only work in the menu scenes - not on the track.
- **Themes**: the number of MXB-Mods cards in the main menu (`--mods-cards`) and the text size and row height of the game's lists (`--list-font-scale`, `--list-row-scale`) can be set by a theme; empty MXB-Mods cards are no longer drawn.

### What was new in 1.2.0 (with the previews 1.1.4 to 1.1.17)
- **Clean interface**: **Ctrl+Shift+I** hides everything MXB-UI draws and, in the main menu, pit box, pause menu, replay and while riding, the game's own interface too - for clean pictures and drone flights. F8 (the plugin window) still works. Other plugins can hide and show it too (plugin interface 3). The key can be changed under Settings > Interface, where the **Switch interface key** and the **Hide interface key** now stand one below the other and open the usual "Waiting for key ..." window.
- **Replay**: Space, Tab and F8 work in the replay on a server too; the standings show the bike's team picture and the rider's status (P in the pit, chequered flag), also in the MXB-UI themes.
- **Heading dead zone** (module, off by default): Settings > Input > Advanced gets a Heading entry with dead zone, linearity and smoothing. It changes the value of the axis you bound before the game reads it - also online.
- **Quick chat** stays closed, and shows no bar, while the bike rolls backwards (walking it back with the D-pad).
- **Updates**: "Install now" installs a single plugin update of any plugin; files an update left as `.old` (`mxb_*.dlo.old`, `mxb_*.dll.old` and `WebView2Loader.dll.old` in the plugins folder) are deleted at the start; a plugin that updates through MXB-UI is signed with its own key, which MXB-UI remembers per plugin and refuses when it changes (`tools\Sign-PluginUpdate.ps1`, PLUGINS.md).
- **MXB TrackTalk 1.0.29 comes with this release** (the setup installs it): only a log of the voice service's close code was added to 1.0.28. MXB Runtime Fixes 1.0.10 is unchanged.
- Chat notes of a plugin (TrackTalk: connecting / connected / lost / off) replace each other and follow the game's language; fewer calls on the game's render thread.

### What was new in 1.1.3 (with 1.1.2 and the preview 1.1.1)
- **Plugin Updates** (Settings > Interface > Updates > Plugin Updates): choose the update channel - Standard, Stable or Preview - for each plugin that updates through MXB-UI (MXB TrackTalk, MXB Runtime Fixes), e.g. MXB-UI on Stable and MXB TrackTalk on Preview. A plugin without a Preview of its own shows "Stable only".
- **MXB TrackTalk 1.0.28 came with this release** (the setup installed it; players on 1.1.2 get it through the update window): **private by default** - voice goes through a relay, so the other riders do not see your IP address (direct peer to peer connections are a setting); the General page shows how many connections use the relay and the **connection quality**; a rider whose connection is poor shows the connection icon in the voice list; a **noise guard** holds back a microphone that stays loud for 20 s. Details in the TrackTalk part below.
- **Much higher frame rate (1.1.2) while MXB-UI shows something** (menus, pit, pause menu, chat, player view): the interface no longer makes the game wait for the graphics card in every frame. Measured on an AMD Radeon 760M: pit 77 -> 170 fps. Riding with nothing of MXB-UI on the screen was not affected.
- **Player view (Tab)**: its track map moves 4 times a second instead of 10 - the open view now costs about 3 fps instead of about 10 (measured on servers with 11 and 21 riders).
- **Settings from the pause menu** (Esc > Settings while riding, in practice or offline) now use MXB-UI's themed Settings pages like the main menu - 1.1.0 left that page in the game's old look. An existing `htmlui.ini` gets the page added once.
- **Retry when joining hangs** no longer joins another server that has the same name.
- **SDK download**: the example plugin in `mxb-ui-sdk.zip` is now built by the release workflow from its source.
- MXB Runtime Fixes 1.0.10 is unchanged. Players on 1.1.0 or 1.1.2 get 1.1.3 through the game's update window.

### Install, update, remove
- **Install - two ways:**
  - **`MXB-UI-Setup.exe`** (the easy way): a wizard that finds your game (Steam or standalone) or asks for the folder, lets you choose MXB-UI / MXB TrackTalk / MXB Runtime Fixes
    (TrackTalk and Runtime Fixes are ticked only when already installed - a new installation chooses them) and installs them. The installer and the uninstaller run without administrator rights; Windows asks for them only when the game's `plugins` folder is protected. The plugins themselves never do. The installer is not code-signed,
    so Windows' SmartScreen may say "unknown publisher" (More info > Run anyway). Silent: `MXB-UI-Setup.exe /S [/TRACKTALK] [/FIXES] [/NOTRACKTALK] [/NOFIXES] [/D=<game folder>]`.
  - **`mxb-htmlui-latest.zip`** (MXB-UI only): close MX Bikes, unpack it and copy the `plugins` folder into the game folder (next to `mxbikes.exe`).
  - **MXB TrackTalk** and **MXB Runtime Fixes** have their own downloads (ZIP and setup, where MXB-UI is the option): [mxb-tracktalk](https://github.com/dmkrtz/mxb-tracktalk/releases/latest), [mxb-runtime-fixes](https://github.com/dmkrtz/mxb-runtime-fixes/releases/latest).
- **Update:** from 1.0.0 the game offers the update itself (Settings > Interface > Updates; signed, installed only after you click). If your 1.0.0 menus
  stay invisible (that version could not draw in full screen), install again from this download.
- **Remove:** **`Uninstall MXB-UI.exe`** (in the game's `plugins` folder, or Windows' Installed apps) - choose which parts go and whether your settings and data go with them (ticked by default).
  Your music and downloads folders are never touched. With the ZIP, delete the plugin files by hand (list in [Privacy & Safety](https://dmkrtz.github.io/mxb-ui/safety.html)).
- The game's own graphics are **not** in the download - MXB-UI makes the ones it needs from your own `ui.pkz` at the first start.

### What is new since 1.0.0 (1.1.0)
**It works in every display mode.** MXB-UI now draws into the game's own picture (like the Steam overlay): windowed, borderless and exclusive full screen,
also on monitors where the graphics driver shows the game directly. (1.0.0 laid a window over the game and was invisible there.) Tested on this PC in all three.

**Looks and layout**
- Two themes of our own, **mxbui-original** (the original look as an adaptive layout - 16:9 like the game, wider windows use the room, texts always fit their fields) and **mxbui-dark**; the game's own look stays as *original* and *original-html*.
- The game's real typeface (Enter Sansman, freeware, licence included), soft text edges like the game's, display ratio setting.
- Interface texts in English, German, French, Spanish, Italian, Brazilian Portuguese, Russian and Finnish.
- Your settings (favourites, server history and filters, language, keyboard, ratio ...) also live in a file in `Documents\PiBoSo\MX Bikes\mxb-ui\store` - a backup that survives a reinstall.

**Server browser:** a History tab (re-join your last servers), a **Filter** window (class, track, session, ping, order, grouping by provider, hide full / password / spam / rude names, own words), favourites, live riders and TrackTalk counts. **Retry** when joining hangs on "Syncing... / Waiting" (e.g. after a crash; it types the server password again from memory), **Enter** in a password field joins at once, and with the controller the list has the focus, **Y** searches by name and **X** shows the server info.

**Chat and riding:** Better Chat (own look, polls in three designs, quick chat, Steam avatars and names, a clear note when a server has the chat switched off, the chat log with its own "Say:" line), the mouse pointer hides on the track, a rider list with a TrackTalk mute button.

**Replay:** pick a rider in the standings, full controller control (rider, play / pause, camera, rewind / forward).

**Menus and extras:** the plugin window (F8) on the track with only what is worth setting while riding (Esc closes it, T opens the chat), a settings bar with Scene and Music, menu music (local files, YouTube, Spotify), the MXB-Mods widget and in-game browser, the report window (Alt+Shift+F), "Restart MX Bikes" after an update, plugin settings for other plugins (Settings > Plugins).

**MXB TrackTalk 1.0.28:** voice only while you ride (not in the pits, a replay or when spectating), range 5 - 50 m, a first-start setup window (also when an older settings file lacks its setup flag), rider to rider (WebRTC, end-to-end encrypted) **through a relay by default** (Cloudflare Realtime TURN, mxb-mods.com's own relay offered as a second route - the other riders do not see your IP address; "Direct connections (peer to peer)" is a setting: a little less delay, but the riders can then see each other's IP addresses in the connection data), connection counts and quality on the General page, a poor-connection icon in the voice list, a noise guard, updates through MXB-UI.
**MXB Runtime Fixes 1.0.10:** faster loading (INI cache, checksum, libdeflate, archive cache, mip levels on all cores, no 3 s splash), three crash fixes, menu animation length fix.

### Fixed since 1.0.0 (a selection - the full list is in the changelog)
- Menus invisible in borderless / exclusive full screen.
- A new installation in a protected game folder (`C:\Program Files`) showed no graphics - fixed in 1.1.0.
- Server browser freezing the PC while its list filled; text jagged or too bold; dropdown text running under the arrow; chat line sent twice; many controller and layout issues.

### Privacy and safety - what changed and why
Everything MXB-UI does on your PC - every connection, file, change to the game, update and switch - is explained in **[Privacy & Safety](https://dmkrtz.github.io/mxb-ui/safety.html)**.
In short:
- **Nothing is sent before you decide.** The first-start window asks about Online Services (live server list, lap times, and the Steam avatars and names Better Chat and the player view show - why "Public" is the default is explained in Privacy & Safety): you must tick the agreement or choose Off. Since 1.1.0 that also holds for an installation upgraded from an older version.
- **Online Services send only while you are on a multiplayer server** (not in the menus; the optional server-list sharing also posts from the menus). "Public" also sends your Steam ID; "Anonymous" does not (your rider name and number are in the event's rider list every player sees).
- **Updates are signed and asked for:** an update is installed only after you click Install; a wrong signature or hash means nothing is installed.
- **No game file is changed.** The game's program is patched in memory only: the main spots by byte patterns that must match exactly once (on any difference MXB-UI stays passive), others by function name, import slot or fixed offset (listed in Privacy & Safety). Network functions are only watched, never altered.
- The plugins need no administrator rights and install no service, driver, scheduled task or autostart (the installer writes one "Installed apps" entry for the current user, the uninstaller removes it). The helper for Spotify (127.0.0.1) exists only if you set up Spotify.
- TrackTalk is off until you switch it on; its voice goes through a relay by default, so the other riders do not see your public IP address (the relay's operator - Cloudflare or mxb-mods.com - does, as any server you connect to; the STUN server only if you switch on "Direct connections"); only if you switch on "Direct connections (peer to peer)" the riders in your room can see it.

### Known limitations (we say them ourselves)
- **Tested on three PCs** (NVIDIA desktop 21:9, Surface on ARM 3:2, a 1080p PC). **AMD / Intel graphics, Windows 10 and other game builds are untested** - what can happen and what to do (e.g. `in_frame_gpu=0` if the menus stay invisible): [Known issues](https://dmkrtz.github.io/mxb-ui/known.html).
- The files of an official release come from a **GitHub Actions build of the public tag** (with GitHub's build provenance), and a rebuild on another machine gives the program files **byte for byte** (hashes and steps in Privacy & Safety), so you can check it yourself. The plugin files and the installer are not Authenticode-signed (updates are signed with the author's key).
- MXB-UI can hide keys from the game while one of its windows is open (report, welcome, quick chat, player view), and in the menus an action by Enter / Esc / B happens when the key is released (all listed in Privacy & Safety).
- On VirusTotal one or two heuristic / machine-learning engines may flag the core or the installer (a "dropper"-like behaviour: MXB-UI writes the game graphics from your own `ui.pkz` instead of shipping PiBoSo's files) - a false positive; the results and the reason are in Privacy & Safety.
- TrackTalk stays in the room while you are not riding but is muted both ways; the microphone device (and Windows' indicator) stays on while you are in a server room.
- The theme preview pictures and the website's editor show the game (PiBoSo's property, shown only to identify it). MXB-UI is an unofficial fan project.
- The WebView2 runtime is a Microsoft component with its own update and telemetry behaviour.

### Checksums, source, licence
SHA-256 sums are in `SHA256SUMS.txt`. Source: <https://github.com/dmkrtz/mxb-ui> (source-available licence: read, analyse, build to verify; no redistribution). Documentation, editor and changelog: <https://dmkrtz.github.io/mxb-ui/>.
