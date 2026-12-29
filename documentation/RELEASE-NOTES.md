## MXB-UI {VERSION} - Stable

MXB-UI replaces the complete MX Bikes menu interface with a web page in the original look - themes, a browser editor, controller navigation and
many features the game lacks. Its setup offers **MXB TrackTalk** (proximity voice chat, off until you switch it on) and **MXB Runtime Fixes** (faster
loading, crash fixes) as options - plugins of their own with their own downloads; the ZIP holds MXB-UI only. Standalone and Steam version.

> **Dirtworks RTX / Graphics Overhaul RTX (a replacement `opengl32.dll` beside the game):** it is advisable **not to run MXB-UI together with them**. It works, but with limits: the scene module (the menu sun and background colour) is switched off for the run so the main menu is not lit wrongly (`[modules] replacement_ok=1` in `config.ini` keeps it on - and also the device scan that crashed while a track loads - at your own risk), MXB-UI sets the game's viewport and scissor box back itself, and the picture can still differ from the original look. If something looks wrong, switch the replacement OpenGL off first before you send a report.

Fixed issues: none

### What is new in 1.2.31

- **Recovery at startup.** MXB-UI retries an unresponsive WebView. After two recorded early UI faults on the same version, the next start uses the original theme and window composition for that session.
- **Menus and graphics.** The renderer checks OpenGL functions and incomplete textures and falls back to window composition after repeated capture failures. Invalid slider values, damaged list entries and callbacks from an old page are ignored.
- **Updates and exit.** Loader 10 stops forwarding messages before the old core closes its log. Restart the game to load it. Steam restarts use the Steam client. If the restart helper cannot start, the game stays open.
- **Plugin conflicts.** When both plugins are present, the update restart can offer to disable the verified xAmped MXBFix 0.1.8 by renaming its file. The choice is reversible and also disables its reports and trainer repair.
- **Optional memory alerts.** With Runtime Fixes 1.0.16, open Settings > Plugins > MXB Runtime Fixes > Stability. Alerts use the active theme and language and wait until you are in a menu or the pits. Turning them off leaves the crash guards active.
- **Crash reports.** Reports distinguish the faulting module from other modules on the stack and include the loader version, WebView rebuild count and last UI event category without the input value.

### Test coverage

The release candidates completed six hours on a dedicated server with one Steam client, 50 reloads of the same track and two controlled server shutdowns on AMD Radeon 760M. Multi-rider races and NVIDIA driver crashes still need verification.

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

### Verification

Check the matching SHA-256 in SHA256SUMS.txt before installing. VirusTotal verdicts can change over time.

### Checksums, source, licence
SHA-256 sums are in `SHA256SUMS.txt`. Source: <https://github.com/dmkrtz/mxb-ui> (source-available licence: read, analyse, build to verify; no redistribution). Documentation, editor and changelog: <https://dmkrtz.github.io/mxb-ui/>.
