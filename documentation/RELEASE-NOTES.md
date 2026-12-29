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

### Installation and updates

Close MX Bikes before installing. The setup includes MXB-UI and offers TrackTalk and Runtime Fixes as optional components. For a manual installation, extract the plugins folder from mxb-htmlui-latest.zip into the game directory. The ZIP contains MXB-UI only. On first start, game graphics are read from your own ui.pkz.

Existing users can use Settings > Interface > Updates. Restart MX Bikes to activate the new loader and Runtime Fixes. The installers have no Authenticode certificate. The in-game updater checks a separately signed manifest for each plugin.

### Verification

VirusTotal results on 29 December 2026. Each filename links to the report for the exact SHA-256. Counts can change as engines update.

| File | Malicious | Suspicious | Undetected | Engine verdicts |
|---|---:|---:|---:|---|
| [MXB-Runtime-Fixes-Setup.exe](https://www.virustotal.com/gui/file/b27c766a2e38d5b08281dc309a5c6b2aefb87a359cab71ac6e226da77412c724) | 1 | 0 | 69 | APEX:Malicious |
| [MXB-UI-Setup.exe](https://www.virustotal.com/gui/file/5eb0c5838790aa552224d88ad899cf307a9fca2ae01d408133116caf300e462e) | 1 | 0 | 68 | APEX:Malicious |
| [mxb-htmlui-latest.zip](https://www.virustotal.com/gui/file/34a92ebd713ebfb9b71eba4a03ad8b2812c1d50be86aaa110e36ecd937561dd0) | 0 | 0 | 64 | None |
| [mxb-ui-sdk.zip](https://www.virustotal.com/gui/file/63b7d8fb550adfa1d8f66c5f6dfb7f5c4b970511cfb611500585483f6a1673c2) | 0 | 0 | 68 | None |
| [mxb-runtime-fixes-1.0.16.zip](https://www.virustotal.com/gui/file/67f26631d9f9ed8ee66c88d21728151d039d58ac04c49fc82c47c76753b87892) | 0 | 0 | 68 | None |
| [mxb-ui-update-1.2.31.zip](https://www.virustotal.com/gui/file/5123730973e00f53649623660dfef908d2900a1d7fcf4f73ecfb5c3f42ade5e7) | 0 | 0 | 68 | None |
| [fixes-update-1.0.16.zip](https://www.virustotal.com/gui/file/1533d4f06358f16dafc9f611bd4cc91651c8d365c1af8f11811145def61c7c71) | 0 | 0 | 68 | None |
| [mxbui_core.dll](https://www.virustotal.com/gui/file/fbf249d5174014383e078e5279f6260c3edd544079199a3b504c566539667150) | 1 | 0 | 69 | Skyhigh:BehavesLike.Win64.Dropper.th |
| [mxb_htmlui.dlo](https://www.virustotal.com/gui/file/5eb8e4cd60e1017606459a6b04ca5464cc4db005848eaf906f0377d3bdec53ce) | 0 | 0 | 69 | None |
| [mxb_fixes.dlo](https://www.virustotal.com/gui/file/4e4f6f219e616b240eaad04dbe5383bda642df599956ea6dc62e1b9d56e7cdbd) | 1 | 0 | 69 | Microsoft:Trojan:Win32/Wacatac.C!ml |

Microsoft Defender on the build PC reported no threats in the downloaded Actions artifacts or the packaged releases. The detections above remain unconfirmed. Verify the SHA-256 against the matching release and review the current reports before installing. If your antivirus blocks a file, keep it quarantined while you investigate.

### Checksums, source, licence
SHA-256 sums are in `SHA256SUMS.txt`. Source: <https://github.com/dmkrtz/mxb-ui> (source-available licence: read, analyse, build to verify; no redistribution). Documentation, editor and changelog: <https://dmkrtz.github.io/mxb-ui/>.
