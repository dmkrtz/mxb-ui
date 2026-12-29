# Features

*Everything MXB-UI brings (state: 1.2.31, Stable), in one tour - with MXB TrackTalk and MXB Runtime Fixes, two plugins of their own that work with it (own downloads; MXB-UI's setup offers them as options). Pictures: the theme mxbui-original at 1920 x 1080 (the server list shows sample data).*

> **Dirtworks RTX / Graphics Overhaul RTX (a replacement `opengl32.dll` beside the game):** it is advisable **not to run MXB-UI together with them**. It works, but with limits: the scene module (the menu sun and background colour) is switched off for the run so the main menu is not lit wrongly (`[modules] replacement_ok=1` in `config.ini` keeps it on - and also the device scan that crashed while a track loads - at your own risk), MXB-UI sets the game's viewport and scissor box back itself, and the picture can still differ from the original look. If something looks wrong, switch the replacement OpenGL off first before you send a report.

MXB-UI replaces the complete menu interface of MX Bikes - every page, every popup, the pit box, the riding HUD's chat and the replay - with a web page drawn into the game's own picture. It looks like the game, works with mouse, keyboard and controller, and adds what the game lacks. **F9** switches to the game's own menus and back at any time.

![The main menu with the settings bar and the MXB-Mods widget](img/features/main-menu.jpg)

## Stability and recovery

The UI can recover from a stalled menu start or a failed graphics capture. With Runtime Fixes 1.0.16, open **Settings > Plugins > MXB Runtime Fixes > Stability** to view private memory and active guards. The optional alerts wait until the menu or pits. [How to use them](user.html#memory-alerts)

## Works everywhere

- **Every display mode**: windowed, borderless and exclusive full screen - MXB-UI draws into the game's own picture like the Steam overlay, so it also shows in screenshots and recordings.
- **Replacement OpenGL** (an `opengl32.dll` beside the game, for example Dirtworks RTX): the picture no longer shrinks in menus over the track, MXB-UI leaves the menu sun and background colour alone and switches the scene module off while such a file is loaded, and the crash while a track loads is fixed (not with `replacement_ok=1`).
- **Standalone and Steam** version of the game (build beta21g). On a game build it does not know, MXB-UI stays passive and the game runs normally.
- **Every window shape**: the themes mxbui-original and mxbui-dark look like the original at 16:9 and use the extra room on 21:9, 32:9, 16:10, 4:3 or 5:4 - panels, lists and columns grow, controls keep their size. **Display ratio** (Settings > Interface) can pin a shape: Auto, like the game, or 4:3 to 32:9.
- **Your language**: MXB-UI's own texts in English, German, French, Spanish, Italian, Brazilian Portuguese, Russian and Finnish - "Auto" follows the game's language. The game's texts always come live from the game.
- **The game's real typeface** (Enter Sansman, included with its licence), drawn sharp at every size; a text that is too long widens its field where there is room and only then gets a slightly smaller font.
- **Menu sounds**: the game's own UI sounds, or MXB-UI's softer ones (mxbui themes), always through the game's sound output and its UI volume.

## Looks and themes

![mxbui-dark](img/features/theme-dark.jpg)

- Four themes: **mxbui-original** (the default: the original look as an adaptive layout), **mxbui-dark** (own dark look), **original** and **original-html** (exactly like the game).
- **Settings > Interface**: the theme list with a preview, Apply / double click, **Open theme folder** (the list follows the folder while the page is open), Reload interface, Classic interface.
- **Build your own**: a theme is a folder with CSS and HTML templates ([Themes & Attributes](themes.html)), or made visually in the browser with the **[UI Editor](editor/)** - move elements, change fonts, colours and sprites, test, export.
- The game's graphics are **not** in the download: MXB-UI makes the ones it needs from your own `ui.pkz` at the first start.
- **Theme options** (Settings > Menus > Customize ...): a theme can offer a few choices - colours, a corner radius, a list of choices, the pictures of its tiles (your own files from `store\theme-images\<theme>\`) - applied at once, saved per theme, with "Reset all". The two original themes offer none.
- **Themes reload while the game runs**: a theme you copy in, install or change is picked up without a restart.
- **Top-right bar**: one line-art icon set for the tiles, the media buttons and the buttons of other plugins.

![Settings > Interface](img/features/interface.jpg)

## Controller and keyboard

The whole interface works without a mouse - on the couch with a gamepad, too.

- **Xbox / XInput pads, DualShock 4, DualSense** and generic DirectInput pads; button prompts in the controller's own symbols (Auto, Xbox or PlayStation).
- D-pad / arrows move a focus ring, A / Enter press, B / Esc go back, LB / RB switch tabs, Start is the page's main action. Sliders, arrow fields and dropdowns change only after A (green ring), so passing over them changes nothing.
- **On-screen keyboard** for every text field (QWERTY / QWERTZ, symbols), **Y** searches an open dropdown list.
- **Heading dead zone** (module, off by default): Settings > Input > Advanced gets a "Heading" entry with dead zone, linearity and smoothing for the heading axis (a stick that moves a little when you lean back and forth).
- **Settings > Input** shows stick, trigger, bumper and button icons also for pads the game has no profile for.
- In the menus an action by A, B, Esc or Backspace happens on release - a question opened by a press is never answered by the same press.
- A **scroll watchdog** stops a menu that would scroll on endlessly when the game loses the release of a held pad direction or the right stick.

## Server browser

![The server browser with Favorites and History](img/features/server-browser.jpg)

- **Favorites**: a star in front of every server name and a Favorites tab.
- **History**: the last 80 servers you joined - online ones show players and ping and join with a double click, offline ones show "Last visit".
- **Filters**: class and track next to "Host World", and the **Filter ...** window - hide full / password / spam / rude names (with your own word list), session, ping, order (most riders, lowest ping, best choice ...) and grouping by provider. The button shows how many filters are active; everything is remembered.
- **Live riders and TrackTalk**: with Online Services, who rides where and a green microphone with the number of TrackTalk riders on a server.
- **Retry when joining hangs**: 2 s after "Syncing... / Waiting" a **Retry** button reconnects to the same server - also with a password, which it types again from memory (never stored) - and a "Reconnecting ..." window covers the steps.
- **Password fields** show * with an eye to show / hide, and **Enter joins** at once (OK in the password dialog, Join in the server browser).
- **With the controller**: the list has the focus, **Y** searches by name with the on-screen keyboard, **X** opens the server's info, the right stick scrolls the list.

## Chat

![The chat window (F5)](img/features/chat-window.jpg)

**Better chat** (Settings > Plugins > MXB-UI > Chat, with a live preview):

- Chat lines in your look: font, size and style per part, a modern feed with background, shape (square, rounded, pill), width and position, or classic lines like the game. Every theme keeps its own chat look; copy it from one theme to another.
- **Riders**: Steam avatars and names (yours, and those of MXB-UI riders with Online Services - a click opens the Steam profile), "Name #42" and five other ways to show them, an own colour per rider.
- **Server messages** coloured: normal, kick / ban / eject / disqualification, session and race starts.
- **The chat window (F5)** with its own "Say:" line - T writes in the window itself; move and resize it.
- **Polls** like the game, as a **Card**, a **Compact** line or a **Banner** - and your vote is plain to see: the keys become two choices, the one you voted lights up green or red with "Your vote".
- **Private messages**: lines starting with `@` in their own colour, with the addressed rider as a tag.
- **Chat switched off on the server** (recognised in every game language): the chat key and quick chat say "Chat is disabled on this server." once, and the pit's chat field is greyed out - no typing into nothing.

**Quick chat** - chat from the couch: hold a D-pad direction on a multiplayer track and a small menu opens with four groups (Racing, Props, Reactions, Sorry), each with four messages you choose; X pages through the game's auto chat messages, Y types with the on-screen keyboard. Three designs; optionally also with the arrow keys. Held down while the bike rolls backwards (walking it back with the D-pad) it stays closed and shows no bar.

![Quick chat](img/features/quick-chat.jpg)

## Riding online

![The online player view (TAB)](img/features/players.jpg)

- **Online player view**: **Tab** (or holding Menu / Options on the pad) shows every rider of the session - avatar, name and number, bike, best and last lap, position, penalty - next to a **track map** with every rider's position. Up / down picks a rider (highlighted on the map); **Enter** writes him a private message (`@#<number>`). Also below the pause menu, if you like.
- **Mic column**: mute a MXB TrackTalk rider for you with the microphone button, M or the controller's X.
- **Plugin window (F8)** on the track: Music, Chat, Players and Online - and the settings of other plugins - over the game; change a HUD and see it live. Esc closes it, T closes it and opens the chat. Undock it as a floating window.
- **The mouse pointer** shows on the track only while you move the mouse.
- **Keys stay where they belong**: while you type in the chat or use an MXB-UI window, the game and TrackTalk do not react to your letters (no push-to-talk when you type a "p"); in the menus Esc / B act on release.

## Replay

- **Pick a rider** in the standings to watch him.
- **Full controller control**: LB / RB previous / next rider, X play / pause, Y camera, LT / RT rewind / fast forward, with a hint bar in your controller's symbols.

## Main menu and scene

![The side menu with the scene settings](img/features/side-menu.jpg)

- **Settings bar** (top right): the gear opens MXB-UI's side menu, next to it the music with cover, title, Previous / Play-Pause / Next, volume and mute.
- **Scene**: every 3D menu (main menu, bike selection, viewer) keeps its own camera view; the camera glides between them. **Smart camera** (only in the 3D menu scenes - main menu, bike selection, profiles - never on the track) in the bike selection swings to the part you change (helmet, goggles, boots, jersey back, bike, number plate, tyres ...). When idle, the main menu fades out and the camera circles the bike with close-ups; a **start intro** flies in at the game start.
- **Sun and background**: sun height, direction and strength, menu background colour; **rider** hidden (**Hide Rider** removes him from the first frame after a game start) or walking out of the picture; **depth of field** on close-ups.
- **Menu music**: your own music files, **YouTube** (private: no sign-in, ad and tracking addresses never loaded) or **Spotify** (your own free Spotify app, explained step by step). A start playlist, shuffle / repeat, a "Now playing" note; it plays on while you join a server and through a theme change.
- **MXB-Mods**: trending, popular and new mods from mxb-mods.com in the main menu, and the **MXB-Mods browser** inside the game - log in, download straight into `Documents\PiBoSo\MX Bikes\downloads`.

## Plugins in the game

![Settings > Plugins](img/features/plugins.jpg)

- **Settings > Plugins**: other plugins describe their settings as JSON and get a native settings page in the game's menus - drawn with the game's controls in your theme, with profiles, live values and key bindings. MXBMRP3 is supported. For authors: the [Plugin API](plugins.html) - since plugin API 4 (MXB-UI 1.2.20) a plugin can open and close its window, ask for the keyboard and pad while it is open and read where the window is (loader 9: its rectangle); API 5 (MXB-UI 1.2.24) adds an own button in the top-right bar and a camera / depth-of-field focus on a point of the 3D menu scene.
- **Plugin cards**: live status cards of other plugins (MXB TrackTalk's card) drawn in your theme while riding.
- **One update window for all plugins**: MXB-UI, MXB TrackTalk, MXB Runtime Fixes and any plugin with the update interface, each with a tick - Install selected, Later, Skip.
- **Clean interface** (Ctrl+Shift+I, the key can be changed under Settings > Interface): hides everything MXB-UI draws and, in the main menu, pit box, pause menu, replay and while riding, the game's own interface too - for clean pictures and drone flights. A plugin can hide and show it as well (plugin interface 3).
- **Signed updates for other authors' plugins**: a plugin names its own signing key; MXB-UI remembers the first key per plugin and blocks a different one. A plugin without a key is trusted by its pinned https address and the files' SHA-256 only: the update window shows "Not signed: <plugin> (source: <host>)", and it is installed only after your click. `tools\Sign-PluginUpdate.ps1` makes the key pair and the signed update description.
- **Version badge** (Ctrl+V): the game version, every plugin and MXB-UI at the bottom right.

## Install, update, help

![The welcome dialog](img/features/welcome.jpg)

- **Installer** (`MXB-UI-Setup.exe`, part of every Stable release): finds the game, installs MXB-UI and offers MXB TrackTalk / MXB Runtime Fixes as options - in the versions that were Stable at that release (the ZIP is MXB-UI only; the two plugins have their own downloads and setups, with MXB-UI as the option), no administrator rights unless the game folder is protected; **Uninstall MXB-UI.exe** asks which parts and whether your settings go. Or the plain ZIP.
- **Welcome dialog** at the first start: what you get, Online Services (Public / Anonymous / Off - nothing is sent before you choose), the update channel (Stable - tested releases, or Preview - every new version first), your theme, background and language.
- **Signed updates** inside the game, Stable or Preview channel: nothing is installed without a valid signature and your click (the updates of MXB-UI, MXB TrackTalk and MXB Runtime Fixes are signed by the author; a third-party plugin without its own key is shown as "Not signed" with its source); "Restart MX Bikes" when a plugin needs it. MXB-UI, MXB TrackTalk and MXB Runtime Fixes update in one window, each with its own signed channel. **Plugin Updates** (Settings > Interface > Updates, since 1.1.3) lets you choose the channel for each plugin: Standard, Stable or Preview.
- **Stable and Preview:** Stable releases carry the ZIP, the installer and the SDK; a Preview is a pre-release with the plugin ZIP only and reaches the players on the Preview channel through the game's update window.
- **Your settings in a file** (`Documents\PiBoSo\MX Bikes\mxb-ui\store`): favourites, history, filters, language, keyboard, ratio - a backup that survives a reinstall.
- **Report a problem** (Alt+Shift+F): tick what went wrong, write a line, see exactly what is sent (anonymised), optionally a screenshot. After a crash of the game, the next start asks whether to send an anonymous crash report and shows exactly what would go (a crash of the game alone is never sent automatically; "Off" sends nothing). A private **contact** (your name and GUID, a Discord name) can be left in the same window - it never appears in the public issue. The answers come back to you: the **bell** in the main menu shows new replies, **My Reports** lists your reports with their status, "Fixed in" and the developers' replies, plus all public reports. For that a random **mailbox key** made on your PC goes with each report (the service keeps only its hash); bell > My Reports > "Look for replies in the background" switches the mailbox off. **Release notes name the reports they fix** ("Fixed issues: #12, #15"): the update window lists them and marks yours.

![Report a problem](img/features/report.jpg)

## MXB TrackTalk - proximity voice chat

A plugin of its own with its own download (an option in MXB-UI's setup), **off until you switch it on**: on a multiplayer server you hear the riders near you - the closer, the louder, from their direction (3D sound).

- Push to talk (key or controller button), voice activation that keeps up with speech, always on, or listen only.
- Range 5 - 50 m, volume per rider, mute everyone; voice only while you ride (not in the pits, a replay or when spectating).
- Rider to rider and end-to-end encrypted (WebRTC) - nobody in between can hear your voice (the relay only forwards encrypted packets); a first-start setup window.
- **Private by default (1.0.28):** the voice goes **through a relay** (Cloudflare Realtime TURN, mxb-mods.com's own relay offered as a second route), so the other riders do not see your IP address; direct connections (peer to peer, a little less delay) are a setting. A **noise guard** holds back a microphone that stays loud for 20 s (and mutes such a rider for you), the settings show the **connection quality**, and a rider with a poor link shows the connection icon in the voice list.
- Works without MXB-UI too; with it, its settings, card and mute buttons are in your theme. Details: [MXB TrackTalk](tracktalk.html).

## MXB Runtime Fixes

A plugin of its own with its own download (an option in MXB-UI's setup; Settings > Plugins > MXB Runtime Fixes): **faster loading** - INI cache (opening Best Laps read files more than 50 000 times), fast checksum, libdeflate, faster archive reading, an archive RAM cache, mip levels on all CPU cores, no 3 s splash - **nine crash fixes** (among them the Join button, textures without pixels, an unknown tyre type and an animation phase; one rider-physics fix is on by default and labelled a possible gameplay change), and the right length of the rider's menu animation. Every fix finds its place by an exact byte pattern and steps aside if the game, another plugin or mxbfix already changed it. Details: [MXB Runtime Fixes on GitHub](https://github.com/dmkrtz/mxb-runtime-fixes).

## Privacy and safety

Nothing is sent before you decide, Online Services send only while you are on a multiplayer server, updates are signed (a third-party plugin without a key is marked "Not signed") and asked for, no game file is changed, no administrator rights, no service or autostart. Every connection, file and change to the game, with its switch: [Privacy & Safety](safety.html). What is untested and what to do: [Known issues](known.html).
