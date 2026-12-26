# MXB-UI - Privacy & Safety

*What MXB-UI, MXB TrackTalk and MXB Runtime Fixes do on your PC, why they do it, and how to switch each thing off.*

MXB-UI changes how a game is shown, and a plugin like this runs inside the game, so you should be able to see exactly what it does. This page
lists the connections, the files, the changes to the game and the switches - written from the source code (each statement can be
checked there: <https://github.com/dmkrtz/mxb-ui>). Where something is not obvious, it says why it is done that way. Where we
are not perfect, it says so (section 13).

## 1. The short version

| Question | Answer |
|---|---|
| Does it go online? | Yes: update checks (GitHub), the MXB-Mods widget (mxb-mods.com), and - only after **you** agree in the first-start window - Online Services (servers.mxb-mods.com). Reports, TrackTalk, Spotify and YouTube only when you use them. Section 3. |
| Does it send data about me? | Only with Online Services on (rider name and number, the event's rider list you see anyway, and - if you choose "Public" - your Steam ID) and with TrackTalk on (see section 3). Never your PC, never positions, never chat. |
| Does it need an account? | No. |
| Does it change the game? | It changes the game's program **in memory only** (never a game file) to draw the menus and read their state. The main spots are found by byte patterns that must match exactly once; if one of them is not as expected, MXB-UI stays passive and the game runs normally. Other places are found by function name, import slot or fixed offset - section 6 says which. |
| Does it change what happens online (physics, lap times, what the game sends)? | No by default. Network functions are only *watched* (destination address counted, packet passed on unchanged). One exception when you switch it on: the module **Heading dead zone** (off by default) changes the value of the heading axis you bound before the game reads it - locally, but it also counts online, as the game then sends your changed input like any other. Section 6. |
| Does it install updates by itself? | No. It checks, then **asks**; an update is installed only after you click Install. Every update is signed; a wrong signature or hash means nothing is installed. Section 9. |
| Does it need administrator rights? | The plugins never do. The optional installer (`MXB-UI-Setup.exe`) and the uninstaller start **without** administrator rights; only when the game's `plugins` folder cannot be written by you (a game in a protected folder) they start themselves again through Windows' administrator prompt (UAC). No service, driver, scheduled task or autostart. The installer writes **one** entry for Windows' "Installed apps", for the current user (`HKCU`; the uninstaller removes it); the plugins write no registry entry. |
| Can I remove it completely? | Yes: the uninstaller of the setup you used - `Uninstall MXB-UI.exe` (`Uninstall MXB TrackTalk.exe` / `Uninstall MXB Runtime Fixes.exe` for a plugin installed with its own setup) in the game's plugins folder, or Windows' Installed apps - you choose what goes, settings included. Section 5. |
| Is the source public? | Yes, under a source-available licence (read, analyse and verify; no redistribution). Section 10. |

## 2. What the three plugins are for

- **MXB-UI** (`mxb_htmlui.dlo`) replaces the game's menus with a web page (HTML/CSS/JS) drawn with Microsoft's WebView2 (the Edge engine
  Windows already has). Why: themes, a browser editor, controller navigation, plugin settings, a better server browser and chat.
- **MXB TrackTalk** (`mxb_tracktalk.dlo`) is proximity voice chat. **Off until you switch it on** (first-start window or its settings).
- **MXB Runtime Fixes** (`mxb_fixes.dlo`) makes loading faster (a cache for INI files, a faster checksum, libdeflate, an archive cache, mip
  levels on all CPU cores, no 3-second splash) and closes three known crashes. It never connects to the internet (on a multiplayer server it stays active but changes nothing that matters there). Without MXB-UI its own F7 menu takes the keys it needs while it is open.

## 3. Connections - when, what, and the switch

All connections use HTTPS (TrackTalk's voice: WebRTC) with the system proxy. Nothing is sent before the first-start window is closed,
except the update check (which carries no data of yours).

| What | Host | When | What is sent | Switch |
|---|---|---|---|---|
| **Update check** | `github.com/dmkrtz/mxb-ui/releases/download/updates/` (signed JSON); for MXB TrackTalk and MXB Runtime Fixes, when loaded, their own `github.com/dmkrtz/mxb-tracktalk/releases/download/updates/` and `github.com/dmkrtz/mxb-runtime-fixes/releases/download/updates/` (versions before 1.0.26 / 1.0.9: MXB-UI's address) | At the start (once more a few seconds later when a plugin finished loading late, at most three times a session), every 30 min in the menus (1 min if you choose it), when you come back to the main menu from a track, and when you open Settings > Interface. It also asks the address any other loaded plugin names for its updates. | Only the request itself (your IP, the program name and version). The address carries the uptime in ms as a cache-buster. | Settings > Interface > Updates: Off. Or `update_url=off` in `htmlui.ini`. |
| **MXB-Mods widget** (main menu) | `mxb-mods.com` | When the main menu is shown and the first-start window is closed (cached 5 min). The mod pictures come from whatever address the site names. | Nothing about you (a shared public API key, the version). The site sees your IP. | Features > MXB-Mods: Off |
| **MXB-Mods browser** | `mxb-mods.com`, file hosts (Google Drive, MEGA, Dropbox, GitHub ...) | Only after you click a mod or "Browse". Everything else opens in your normal browser. Sign-ins (Discord, Google, Steam) open in your normal browser; a file host's sign-in page (for example GitHub, Dropbox, MEGA: any address with "login", "signin", "oauth", "account" ... in it) opens in your normal browser too - no password is typed into the game's window; only the download pages of the file hosts open inside it. | What a browser sends. Downloads go to `Documents\PiBoSo\MX Bikes\downloads`. | Features > MXB-Mods: Off |
| **Online Services** (live server list, live lap times, Steam avatars of MXB-UI riders) | `servers.mxb-mods.com` | **Only while you are on a multiplayer server**, and only after you agreed in the first-start window (a checkbox you must tick, or choose Off). About once a minute, every 15 s while lap times change. When you leave a server, a "left" message. In the menus Online Services send nothing (the server-list module in the next row does). | A random install id, the plugin version, your game rider name and number, the server (address, name, track, session), the event's rider list as every player sees it (names, numbers, bikes, positions, laps, lap times, gaps). **Public** additionally: your Steam ID (the game GUID) - others see your name and avatar. **Anonymous**: no Steam ID. The service hands the Steam IDs of the **Public** riders on a server to anyone who asks for that server (so Better Chat can show their avatars) - that is what "Public" means; its code is not in this repository. Never positions on the track, chat or anything about your PC. | Settings > Plugins > MXB-UI > Online: switch off; "Show me as" Public / Anonymous; "Delete my data now" removes it all at the service and switches off (it sends your Steam ID for that, also in Anonymous mode). |
| **Server list sharing** | `servers.mxb-mods.com` | After the same agreement; the whole list at most every 2 minutes after the server browser filled; the entry of the server you are on, when its rider count rose, at most every 30 s; the TrackTalk counts every minute while the server browser is open | The server list the game itself received (server names, addresses, track, players) - no data about you. Also the count of TrackTalk riders per server is fetched. | Settings > Plugins > MXB-UI > Online: "Share the server list" - or the main switch Features > "Online Services" (off: neither part sends anything) |
| **Report a problem** | `reports.mxb-mods.com` (becomes a public GitHub issue) | Only when you click **Send**. "Show what is sent" first. | Category, your text, versions, Windows version, current page, the last 2000 log lines, optionally a screenshot (off by default). Before sending, your Windows user name, PC name, profile name, rider names, Steam IDs, GUIDs and IP addresses are replaced by placeholders (the screenshot is not anonymised - it says so). **Optionally a private contact** - your name and GUID (tick box) and a Discord name (field): it is **not** put into the public issue, the service keeps it apart for the maintainers only (one year); "Show what is sent" lists it as "Private contact". Also a random **mailbox key** made on your PC (only its hash is kept) so the game can show you the replies. | Don't click Send. Leave the contact empty. Switch the mailbox off: bell > My Reports > "Look for replies in the background". |
| **My Reports** (the bell) | `reports.mxb-mods.com` | At the start, then every 30 minutes while a report of yours is open; the public list when you open the window | Your mailbox key (the service finds your reports by its hash). The service answers with the number, title, status and the replies of your reports / the public reports. No IP address is stored. | bell > My Reports > untick "Look for replies in the background" (or never send a report: no key exists then) |
| **Crash reports** | same | After a crash in which MXB-UI or TrackTalk took part: the next start **asks** and shows exactly what would be sent | Exception code, up to 32 stack frames (file names + offsets), versions, loaded plugin names, the previous log (anonymised as above). | Features > Crash reports: Ask / Automatically / Off |
| **Music: YouTube** | `youtube.com` (player, title lookup `oembed`), `i.ytimg.com` (thumbnail) | Only when you play a YouTube link. A video that cannot be embedded is handed to a **hidden Edge/Chrome window** (off-screen, InPrivate, closed with the game) that MXB-UI steers through its local debugging port; MXB-UI injects a small script and chooses "reject all" on Google's consent page for it. | What YouTube's player does. No sign-in anywhere. Known ad and tracking addresses are blocked. | Features > Music: Off |
| **Music: Spotify** | `accounts.spotify.com`, `api.spotify.com`, `sdk.scdn.co` | Only after you entered **your own** Spotify client id and signed in (in your normal browser) | Spotify's own protocol (your Spotify account, playback). The login token is stored encrypted with Windows (DPAPI). | Features > Music: Off, or "Sign out". |
| **TrackTalk** | `servers.mxb-mods.com` (room), `voice.mxb-mods.com` (signalling), `stun.cloudflare.com` (STUN, only with "Direct connections" on), **the relay** (Cloudflare Realtime TURN, mxb-mods.com's own TURN offered as a second route; TrackTalk 1.0.28 and newer), **the other riders in your room** (only with "Direct connections" on in 1.0.28 and newer, off by default; TrackTalk 1.0.27 and older always connected directly, a relay only as a fallback) | Only if you switched TrackTalk on, on a multiplayer server | The room request: a random install id, plugin version, your Steam ID (GUID), rider name, race number, server name/address, track. Signalling: a signed room token, WebRTC offers and a status line on every change, at most once a second (version, rider name, mic on/off, **whether you are transmitting right now**, mode, range, noise filter, number of links, round trip, loss, relay count, whether direct connections are allowed, and the amounts that went through your relay since the last status - bytes and link seconds, only added to monthly and daily totals) - the service's operator sees it with your Steam ID. Relay (1.0.28+, the default): your IP address and your voice, encrypted end to end - the relay cannot hear it, and the other riders see only its address. Peers: **your public IP address** only on a direct link (in 1.0.28+ only with "Direct connections" on - that is how a direct voice link works; always in 1.0.27 and older) and your voice. **No positions** are sent - they are used locally to decide who you hear. | TrackTalk > off (its settings; `enabled=0`). |
| **Steam** | none by the plugin | - | Names and avatars come from the Steam client on your PC (`steam_api64.dll`), which does its own downloads. | Chat page: "Steam avatars" / "Steam names" |

Other plugins can offer their own update address to MXB-UI's update window; it is contacted only if that plugin is loaded, and installed only
after you tick it (section 9).

## 4. Does anything listen for connections?

- **MXB-UI**: only if you set up **Spotify** (a client id): a helper on `127.0.0.1:8765` - your PC only (not the network), every address except the
  sign-in callback needs a random key made at each start. Without a Spotify client id the socket is not opened at all. It closes when you remove the client id.
  With `devtools=1` in `htmlui.ini` (off, development only) the browser's debugging port 9333 on 127.0.0.1.
  Also on 127.0.0.1 only, and only while it runs: the **debugging port of the hidden Edge/Chrome** that plays a YouTube video that cannot be embedded (section 3). Any program on your PC (not the network, not a website) can reach that port. The hidden Edge of the Spotify web player has no debugging port; it fetches its page from the 8765 helper with the random key.
- **TrackTalk**: no listening socket. Its browser engine (WebView2) is started with the game even while TrackTalk is switched off - no microphone, no connection - and is only used once you switch TrackTalk on. WebRTC uses ordinary outgoing/ephemeral UDP. **TrackTalk 1.0.27 and older:** other riders in your room can reach your public IP over it - that is how
  peer-to-peer voice works (and why TrackTalk is off until you switch it on). **TrackTalk 1.0.28 and newer (Stable since MXB-UI 1.1.3):** voice goes through a relay by default, so they cannot; only with
  "Direct connections" switched on can they reach your IP again. No website in a browser can reach the plugin.
- **MXB Runtime Fixes**: nothing.

## 5. Files, and removing everything

| Where | What |
|---|---|
| `<game>\plugins\` | `mxb_htmlui.dlo`, `mxb_htmlui_data\` (core, web files, WebView2Loader.dll), `mxb_tracktalk.dlo` + `mxb_tracktalk_data\`, `mxb_fixes.dlo`, `mxb_fixes\` (config, logs, licences) - the last two pairs only if you installed those plugins. Installed updates replace these files in place (the old file is kept as `.old` while the game runs). **No game file is changed.** |
| `Documents\PiBoSo\MX Bikes\mxb-ui\` | `settings.ini` (your choices, and the signing key a plugin named first: `update_key_<id>`), `htmlui.ini`, `store\ui-settings.js` (favourites, server history and filters, language, keyboard ... - a backup you can copy), `modules\config.ini` (module switches, your install id, Spotify client id and encrypted token, chat settings), scene settings, camera backdrop pictures `backdrop_*.rgba` (raw pixels of the game's menu background, read from the game's picture for the scene module), browser profiles for the YouTube / Spotify helper |
| `Documents\PiBoSo\MX Bikes\tracktalk\` | `settings.ini`, `rider_volume.txt` (other riders' **names** with the volume you set) |
| `Documents\PiBoSo\MX Bikes\music\`, `downloads\` | **Your** music; downloads from the MXB-Mods browser |
| `%LOCALAPPDATA%\MXBikesHtmlUI\` | log (`htmlui.log`, previous session), crash note, WebView2 browser profiles, installed updates (`versions\`), a copy of the web files when the game folder is read-only, the game's graphics made from **your** `ui.pkz` (`web\<version>\img`, or in the plugin folder), marker files `tracktalk.installed` / `fixes.installed` (written by a setup or by MXB-UI: that plugin was present or left out - so an update does not bring back what you declined) |
| `%LOCALAPPDATA%\MXBTrackTalk\` | `tracktalk.log` (moved aside above 1 MB), browser profile, a private copy of the voice core |
| the game's `plugins\mxb_fixes\` (in a protected game folder: `%LOCALAPPDATA%\MXBRuntimeFixes\`) | `mxb_fixes.ini`, `mxb_fixes.log`, `loads.log` (track and bike per load), `stalls.log` (only with the stall profiler on; can contain your Windows user name in file paths) |

**Install:** two ways. The **ZIP** is the `plugins` folder with MXB-UI only: copy it into the game folder (next to `mxbikes.exe`). MXB TrackTalk and MXB Runtime
Fixes have downloads of their own (ZIP and setup, their setups offer MXB-UI as an option - the same script, `package\MXB-UI.nsi` with PRODUCT). A **Preview** release on GitHub (pre-release, only while a newer version than Stable is being tested) has only the plugin ZIP `mxb-htmlui-preview-<version>.zip`; setup, SDK and checksums belong to the Stable release. The **installer** (`MXB-UI-Setup.exe`,
Stable releases; it carries the plugin versions that were Stable at that release - 1.2.30: MXB TrackTalk 1.0.31, MXB Runtime Fixes 1.0.14) is a wizard: it finds the game (Steam or the standalone folder) or asks for it, lets you choose the parts (MXB-UI; MXB TrackTalk and MXB Runtime Fixes
are separate plugins - not ticked for a new installation, ticked when they are already installed so an update keeps them current), copies them into `<game>\plugins\` (overwriting an older install file by file - **your own themes in `mxb_htmlui_data\web\themes` stay**), puts **`Uninstall MXB-UI.exe`** next to them and adds one entry to Windows' "Installed apps".
A setup copies the files of every part you tick over an installed copy (file by file, with no comparison of versions: an older setup puts its older files back - run the newest one). The installer and the uninstaller run **as the normal user**. They test whether they can write into the game's `plugins` folder; only if not, they say so and start themselves again through Windows' administrator prompt (UAC) with the choices you made - a game in a folder you can write to never shows that prompt. (Tested: the install as a normal user into a writable folder; the path through the administrator prompt is not tested by a machine - it needs a person to confirm it.) Silent:
`MXB-UI-Setup.exe /S [/TRACKTALK] [/FIXES] [/NOTRACKTALK] [/NOFIXES] [/D=<game folder>]` (`/TRACKTALK`, `/FIXES` add them to a new installation). The installer is not code-signed, so Windows' SmartScreen may warn ("unknown publisher").

**Remove it all:** run the uninstaller of the setup you used - `Uninstall MXB-UI.exe`, or `Uninstall MXB TrackTalk.exe` / `Uninstall MXB Runtime Fixes.exe` for a plugin installed with its own setup (game's plugins folder, or Windows' Installed apps). It asks which parts go - MXB-UI, MXB TrackTalk, MXB Runtime Fixes - and, as
a separate choice (ticked by default), **your settings and data** (`Documents\PiBoSo\MX Bikes\mxb-ui`, and `\tracktalk` when TrackTalk goes too). It removes the caches in
`%LOCALAPPDATA%` of the parts that go (the folder `MXBikesHtmlUI` with the marker files goes with MXB-UI) and that part's Installed-apps entry. **Your own themes** (folders in `web\themes` that MXB-UI does not ship) are not deleted: they are moved to `Documents\PiBoSo\MX Bikes\MXB-UI themes (kept)`. (If the administrator prompt was needed and confirmed with ANOTHER account's password, the installer / uninstaller works in that account's profile: your caches, settings and the Installed-apps entry stay in your own profile.) Your `music` and `downloads` folders are never touched; it removes only the files and folders named in this section (a folder under the game's `plugins` only if
the file that proves it is ours is inside; the folders in `%LOCALAPPDATA%` and `Documents` named here are removed as a whole). By hand: delete the files in the first row and the `%LOCALAPPDATA%` folders `MXBikesHtmlUI`, `MXBTrackTalk` and (only if the game folder was protected) `MXBRuntimeFixes`. The plugins install no service, driver or scheduled task.

## 6. What it changes in the game - and why

The game is changed **in memory only**, while it runs. Why at all: the game has no plugin interface for its menus. To replace them, MXB-UI has to
see the menu data the game builds and to press the game's own buttons exactly as a mouse click would. How the game was analysed and why each part
works the way it does: [Game Analysis](analysis.html).

**How a spot is found and checked.** The main spots - the menu's input and draw call sites, the functions that open dialogs and send events - are found by a **byte pattern** in the
game's program that must match **exactly once**; the call sites must be exactly where the pattern expects, and the bytes are compared again before patching. If anything differs
(a game update), MXB-UI **stays passive** and the game runs with its classic menus. Not everything is equally strict (as counted in our own pre-release check: **33 places** that change something in the game - **14** verified by comparing bytes or pointers before the change; **7** at fixed offsets in the game's menu structures (dialog stack, item fields, the menu camera, the sun, the rider rig, the version badge), protected by plausibility checks only;
**10** hooks - families of functions, e.g. about 42 OpenGL functions and 22 GL extension functions - found by their **exported name** without a byte comparison; **2** not checked at all: the game window's message handler, which is replaced by ours (restored at exit), and the crash filter, which is installed before the passive-mode check).
Hooks also touch **other software in the game process**: the Steam overlay's DirectInput functions (to draw next to it), and the import of the controller plugin `xinput64.dli` (both restored at exit).

| What | Why | Online relevance |
|---|---|---|
| Two call sites (menu input, menu draw) redirected to a stub; 5 bytes compared before patching, restored at exit | To read the menu state and draw/handle the page | Menus only; passes straight through when the layer is off (e.g. riding) |
| `SwapBuffers` and a set of OpenGL functions hooked (MinHook) | To draw the page into the game's picture (so it works in every display mode) and to build the 3D menu scenes (sun, camera) | Local picture only. Scene changes are menu-only. |
| The game's input: DirectInput `GetDeviceState/GetDeviceData`, `GetAsyncKeyState/GetKeyState` for Esc, `PeekMessageA` import, `XInputGetState` of the controller plugin | While one of MXB-UI's windows is open (report, welcome, quick chat, player view) the game must not also see the keys; Esc held opens the player view | Input only (with the module Heading dead zone switched on it also edits the value of the axis you bound - see above); **it can hide keys from the game while an MXB-UI window is open** (and the key `I` of the hide-interface chord while its modifiers are held, and the chat key on a server where chat is switched off). It is the only place MXB-UI touches another plugin (the game's `xinput64.dli`), and it restores it at exit. |
| `sendto` / `recvfrom` of the game's network library | To learn the server address (for Online Services and the room of TrackTalk) and to read the server list the game receives. The destination address / the received list is **read; the packet is passed on unchanged**. The game's own master-server key is read from the game's memory to read the server list. | Observation only - nothing is added, removed or changed in the traffic |
| The rider rig function (menu rider walks, helmet etc.) | The 3D menu scene | Menu only (cleared when an event starts) |
| A few plain writes: the menu clock, dialog visibility flags, the menu camera floats and sun (restored before the game saves your profile), a UI sound sample in memory | Menu drawing and scene | Menus only |
| A crash handler (`SetUnhandledExceptionFilter`) | To know when MXB-UI or TrackTalk crashed (the note is local, a report only after you agree) | It only records; it chains to the next handler. It puts itself first again every 5 s. |
| **MXB Runtime Fixes**: 14 modules, each found by pattern, run **next to** the game's own function for the first calls and compared byte for byte (any difference switches the module off for good); the crash fixes are written all-or-nothing at start; the splash fix checks its bytes first; the menu animation fix finds its one number through the code that reads it (every step must match exactly once, else it stays off), writes it only while the value and the model data look plausible, and puts the old value back | Faster loading, three crashes, a 3-second splash, the menu animation length | **No fix touches network code, lap times or timing.** The two fixes inside the physics (`crash_ground_nan`, `crash_fence_nan`) are **off** and labelled "possible gameplay change". With the INI cache or the stall profiler on, Windows' `CreateFile` is hooked for the whole game (it passes every call on). |
| **MXB TrackTalk**: one pointer swap of the game's `sendto` import | The server address for the voice room. **Only while TrackTalk is on** (since 1.0.23). | Observation only (as above) |

What MXB-UI reads outside the game's plugin interface: the menu data (dialogs, items, strings), the game's `global.ini`, the profile's `profile.ini`
and `controls.txt` (nickname, race number, chat key), and your own `ui.pkz` (for the graphics). Your Steam ID comes from the Steam client's
`steam_api64.dll` that the game itself loaded. MXB-UI also reads the version information of other plugins' `.dlo` files (for the version badge and the update window), and TrackTalk's status values through its interface, which include riders' names. For a plugin that registered a settings page, MXB-UI reads that plugin's own language file (`lang\<language>.json` in the plugin's data folder, at most 512 KB, taken as text for its page) and tells the plugin the interface language (a code like `de`; it stays on your PC). No other program's files are read.

## 7. Keyboard, mouse and controller

No global keyboard hook, no `RegisterHotKey`, no keylogging. MXB-UI **reacts** to keys only while the **game window is in front** (F9 switch, F8 plugin window, Ctrl+Shift+I hide interface, Shift / Alt for such combinations, the replay keys it passes on,
Esc, the report shortcut Alt+Shift+F, menu navigation) - but a few of them (F9, F8, Esc, Return, Space, Backspace, the replay keys, Ctrl, Shift, Alt and the key of the hide-interface chord) are *read* every frame without looking at the focus first - and while Settings > Interface waits for a key you chose to set (after your click), every key (also when another program is in front); only the first one is used and kept, the rest is thrown away. MXB-UI draws its own mouse pointer in the menus. TrackTalk reads its keys (push to talk, card key I, mute Ctrl+M) only while the game is in front (since 1.0.24; before, I and M were read first and discarded when another program was in front) - push to talk can be allowed in the background with "talk while the game is in the background".
MXB-UI presses a key for the game in one case: the game's own chat key (and Enter), when you open or close the chat through MXB-UI (its chat and quick chat).

What MXB-UI holds back or decides about your own key presses (locally - nothing the game sends is changed):
- **Menus only:** an action of the page started by Enter / Space / Esc / Backspace / pad A / B reaches the game when the key is **released**, so the question it opens ("Discard changes?", "assign a control") is not answered by the same, still held key.
- **On the track, with the plugin window (F8) open:** Esc closes that window, the chat key (T) closes it and opens the chat. An Esc that the page saw at the same time as the game is dropped while the press that opened the pause menu is held.
- **After an update of MXB-UI you installed**, the reloaded interface is dimmed ("Applying the new MXB-UI update ... Reloading") and takes no click or key for about 2.5 s.
- While one of MXB-UI's own windows is open (report, first start, quick chat, player view), the game does not get the keyboard / pad - otherwise typing in the window would also steer the bike or click the game's menu behind it. While riding, **Windows' mouse pointer** is hidden over the game window when MXB-UI shows no pointer of its own.

**Retry (joining a server that hangs on "Syncing... / Waiting", e.g. after the game crashed while you were on it):** after 2 s a Retry button appears. It presses the game's Cancel, picks the same server in the server browser and presses Join again - and, for a password-protected server, types the **password you entered for that server** into the password dialog. That password is kept **only in memory, only for this button and only for that server**: it is never written to a file, never logged, never sent anywhere but to the game's own password field, and it is gone when you join another server or close the game.

## 8. Crashes

If the game crashes with MXB-UI or TrackTalk involved, a small note (exception code, up to 32 `module+offset` entries, versions, plugin names) is
kept in `%LOCALAPPDATA%\MXBikesHtmlUI\crash-pending.txt`. At the next start MXB-UI **asks** whether to send it (and shows exactly what goes) - or, if you chose
Off, deletes it. Crashes in which neither took part are only logged.

## 9. Updates: who can install what, and how it is checked

- The update JSON (version, file, SHA-256, size, core hash) is **signed** (ECDSA P-256 / SHA-256, checked with Windows' own crypto): MXB-UI's with the key in
  `src/update_pubkey.h`; MXB TrackTalk's and MXB Runtime Fixes' with their own keys, whose public halves are compiled into those plugins. A wrong signature, a wrong hash or a file larger than 64 MB = nothing is installed.
- Download and install happen **only after you click Install** in the update window. MXB-UI, MXB TrackTalk and MXB Runtime Fixes (the same author's) are ticked beforehand when several updates are offered (a single offer has just its Install button); **an update of a third-party plugin is never ticked beforehand** (it comes from that plugin's own address and key). After an update, the new core is
  loaded in the menus - never while you ride - and "Restart MX Bikes" is offered when a plugin file changed (except files a plugin lists as `hotFiles`: it takes those over itself while the game runs).
- An update installs the core and web files in `%LOCALAPPDATA%\MXBikesHtmlUI\versions\<version>\` (your game folder is not touched) and copies MXB-UI's own loader (`mxb_htmlui.dlo`), when the update brings a newer one, into the game's `plugins\` right after the install and again at every start
  without a second click. MXB TrackTalk and MXB Runtime Fixes are updated from their own signed packages into `plugins\`, only when ticked (when only one update is on offer there is no tick box: you click Install now). At every start the loader checks the signature and the core hash again. TrackTalk and Runtime Fixes are offered in the update window only where they are installed; one you deleted yourself is not installed again.
- "Restart now" in the restart notice starts a hidden Windows PowerShell with a fixed command (no input of yours in it) that waits for the game to end and starts it again; the core runs from a private copy
  `%LOCALAPPDATA%\MXBikesHtmlUI\run\` so a new core can replace the old one while the game runs.
- TrackTalk's own loader replaces its voice core when a new file appears in its data folder (the hot swap); the check of the signature happens in MXB-UI's
  update step, not in that loader. Whoever can write into your game's `plugins\` folder could replace the plugin anyway.
- **Other plugins** that support MXB-UI's update window name their own update address and key; MXB-UI replaces only the files they list, only after you
  tick them (or click Install now when it is the only update on offer). Before it downloads a plugin's update it tests whether the game's `plugins` folder can be written: an empty file `.mxbui-write-test` is
  created there and deleted at once (a write-protected folder is then said before the download, not after it).
- The first-start window lets you choose the channel: **Stable** (tested releases) or **Preview** (newest first). Since 1.1.3 **Settings > Interface > Updates > Plugin Updates** sets the channel for each plugin separately (MXB TrackTalk, MXB Runtime Fixes); a plugin without a Preview stays on Stable.

## 10. The release: source, build, checks

- Source: <https://github.com/dmkrtz/mxb-ui> (with `voice\` = MXB TrackTalk and `fixes\` = MXB Runtime Fixes as submodules at pinned commits). Licence: **source-available**
  (read, analyse, build to verify, publish audit results; no redistribution of modified copies) - **not** an open-source licence.
- Build: MinGW-w64 g++ (winlibs GCC 16.2.0, pinned with a SHA-256 in `.github/workflows/build.yml`); the build flags keep the output free of timestamps and machine paths.
  **The program files of a release - the three plugins, the three setups and the example plugin in the SDK download - are built by a GitHub Actions workflow from the public tag** (`.github/workflows/build.yml`, started by the author for each release: pinned compiler with checksum, actions pinned by commit). It builds the plugins, the three setups and MXB-UI's ZIP, lists their SHA-256
  sums (`SHA256SUMS.txt`, kept as a workflow artifact) and, for a tag, attaches GitHub's **build provenance** (which workflow built which file from which commit; check with `gh attestation verify <file> --repo dmkrtz/mxb-ui`); a pre-release `ci-<tag>` carries only the preview ZIP. The signed update packages and the download are assembled on the author's PC from the same sources; their program files are the same bytes (checked below).
  **The build is reproducible, and we checked it twice:** for the code of `v1.0.100` (the CI run was on a later commit that changed only documentation and the workflow) the program files built (a) by GitHub's runner and (b) on the author's PC from a fresh clone in another folder are **identical byte for byte** -
  first 12 digits of their SHA-256:

  | File | GitHub = author's PC |
  |---|---|
  | `mxb_htmlui.dlo` (loader) | `65088ad53308` |
  | `mxbui_core.dll` (core; also the `core_sha256` in the signed `update.json`) | `f43bdbb8ae67` |
  | `mxb_tracktalk.dlo` | `d05d255ce02c` |
  | `tracktalk_core.dll` | `95b5b5e46625` |
  | `mxb_fixes.dlo` | `bbef3afa03a3` |
  | `WebView2Loader.dll` (Microsoft's, copied from the SDK) | `37996d81f0f3` |

  (The installer is not byte-identical from build to build - NSIS writes times into it - but its MXB-UI files are the ZIP's files; it also carries MXB TrackTalk and MXB Runtime Fixes as options.) To repeat it: `git clone https://github.com/dmkrtz/mxb-ui`, `git checkout <tag>`, `git submodule update --init`,
  put that compiler's `bin` in `MXBUI_GXX`, run `.\build.ps1` and compare `dist\plugins\...` with the files of the release (the update ZIP names the core's hash).
- Code signing: the plugin files are **not Authenticode-signed** (WebView2Loader.dll is, by Microsoft). What protects the update path is the update signature above.
  The download page lists the SHA-256 of the ZIP.

## 11. Third-party parts and the game's content

Everything bundled, with its licence, is in each repository's `THIRD-PARTY-NOTICES.md` and each plugin's own `licenses` folder (`mxb_htmlui_data\licenses`, `mxb_tracktalk_data\licenses`, `mxb_fixes\licenses`): MinHook, the WebView2 SDK / loader, libdeflate, the
MinGW-w64 runtime, Kenney Input Prompts (CC0), an SVG Repo icon, the *Enter Sansman* font (freeware, its licence included), MXBMRP3's licence (the track map follows its approach); with TrackTalk the Inter font and Font Awesome
icons; with Runtime Fixes zlib and mxbfix's licence. The YouTube iframe API and Spotify's web player are loaded from their servers at the moment you use them.

**PiBoSo's content:** the download contains **no game graphics, fonts or texts**. MXB-UI makes the pictures it needs from the `ui.pkz` of **your own** installation at the first start
(into your own data folder); they are never uploaded. The theme preview pictures and the editor's backgrounds on the website show the game (a logo, a bike, a rider);
they are PiBoSo's property and shown only to identify the game - MXB-UI is an unofficial fan project.

## 12. Defaults at a glance

On a new installation: modules on (scene, camera, music player (no source), chat, MXB-Mods widget); Online Services and server-list sharing **wait for your choice** in the first-start
window ("Public" is preselected - see below - but "Let's ride" stays locked until you tick the agreement or choose Off); TrackTalk **off**; update checks on (asking);
crash reports "ask". An installation from an older version that never answered the first-start window gets it, too - Online Services wait for it (since 1.0.98).

**Why "Public" is the default.** Online Services is a core function, not an extra: Better Chat and the player view show the **Steam avatar and name** of every rider who uses MXB-UI - and
that only works when riders let others see who they are. "Public" sends your Steam ID (the game GUID) so others can show your name and avatar, and so you see theirs. It is still your decision: nothing is
sent before you tick the agreement, "Anonymous" (no Steam ID, no avatar) and "Off" are one click away in the same window, and "Delete my data now" removes everything at the service.

## 13. What is not perfect (we say it ourselves)

- **Online Services keep your name in the rider list in "Anonymous" mode** - the event's rider list that every player sees contains it. Anonymous only leaves out your Steam ID and avatar.
  What the service keeps and for how long is described on servers.mxb-mods.com; its code is not part of this repository.
- **MXB-UI can hide keys from the game** while one of its windows is open (section 6), the `I` of the Ctrl+Shift+I chord while Ctrl and Shift are held, and the chat key on a server with chat switched off. It does so on purpose and gives them back.
- **On VirusTotal a few heuristic / machine-learning engines flag some files**: of 73 engines, two flag `mxbui_core.dll` (Skyhigh "BehavesLike.Win64.Dropper", Microsoft "Wacatac.B!ml"), one `mxb_fixes.dlo` (Microsoft, the same verdict) and one each of the three setups (APEX); the loader, MXB TrackTalk and the ZIPs have no detection (1.1.0, the files published on 2026-12-15; the 1.2.4 files, looked up on 2026-12-17: the core one (Skyhigh), each of the three setups one (APEX), `mxb_fixes.dlo`, the loader, MXB TrackTalk, the ZIPs and the SDK none; the 1.2.0 files, looked up on 2026-12-17: the core two (Skyhigh, Microsoft), `mxb_fixes.dlo` one (Microsoft), each of the three setups one (APEX), the loader, MXB TrackTalk, the ZIPs, the SDK and the update packages none; the 1.1.3 files, looked up on 2026-12-16: the core and `mxb_fixes.dlo` one each (Microsoft's machine-learning verdict), each of the three setups one (APEX), the loader, MXB TrackTalk, the ZIPs, the SDK and the update packages none; the 1.1.2 core had none, the other program files did not change; of the 1.1.2 setups MXB Runtime Fixes' has two, APEX and Microsoft for the `mxb_fixes.dlo` inside). No engine names a known malware, and the Microsoft Defender installed on the build PC scans the files without a finding - but such verdicts change from scan to scan, and a security program on your PC could hold a file back (then the menus stay the game's own; nothing is damaged).
  The reason is a decision of ours: MXB-UI does **not ship PiBoSo's menu graphics, fonts and texts** - it makes them on your PC from your own `ui.pkz` and writes them next to the plugin (`mxb_htmlui_data\web\img`; in `%LOCALAPPDATA%\MXBikesHtmlUI` if the game folder is write-protected) (anyone can open those files in their own game; we just do not redistribute them).
  Writing files, plus the hooks into the game (section 6), is what such a heuristic reacts to. The source is public and the build reproducible (section 10).
- **TrackTalk stays in the room while you are not riding** (pits, replay, spectating) but muted: your microphone track is switched off and what you would hear is played at volume 0. The connection stays: the status line (about every 10 s) and the other riders' audio still arrive and are discarded. The microphone device (and
  Windows' microphone indicator) stays on while you are in a server room with TrackTalk on. TrackTalk's **public IP** is visible to the relay's operator (Cloudflare or mxb-mods.com) and, only with "Direct connections" on, to the STUN server (stun.cloudflare.com) and, on a direct link, to the riders in your room (always with TrackTalk 1.0.27 and older; with 1.0.28 and newer only if you allow direct connections - by default the voice goes through a relay and the riders see only the relay's address).
- TrackTalk's log names your microphone; `rider_volume.txt` holds rider names. Other logs on your PC (MXB-UI's `htmlui.log`) can contain names and paths; the report function anonymises before sending, the logs on your PC are not anonymised.
- The theme previews and the editor's website show PiBoSo's game graphics (section 11).
- The plugin files and the installer are not code-signed (the author does not buy a certificate); the proof of where they come from is the CI build with provenance and the byte-identical rebuild (section 10), and the update path is signed with the author's key.
- The WebView2 runtime is a Microsoft component with its own update and telemetry behaviour, which MXB-UI does not control (it asks Edge for its strict tracking prevention).

## 14. Check it yourself

- `%LOCALAPPDATA%\MXBikesHtmlUI\htmlui.log` says what the plugin does (hooks installed, connections, updates, "store:" lines). `tracktalk.log` and `mxb_fixes.log` do the same.
- A network monitor (Resource Monitor, Wireshark) shows the connections of section 3 - and nothing else.
- Rebuild the plugin from the tagged source with the compiler named in the README and compare.
- The source of every statement here is named in the code comments; questions and findings: <https://github.com/dmkrtz/mxb-ui/issues>.
