# Why some things are the way they are

*Short explanations for behaviours of MXB-UI, MXB TrackTalk and MXB Runtime Fixes that can look unusual from the outside - what happens, why, and why it is not a security risk. The details and the evidence are in the public source and on [Privacy & Safety](safety.html).*

## Keys MXB-UI holds back or decides about (MXB-UI)
MXB-UI changes nothing the game sends and nothing about physics, timing or lap data - with one exception you must switch on yourself: the module **Heading dead zone** (off by default) changes the value of the heading axis you bound before the game reads it (dead zone, linearity, smoothing), also online. Otherwise it changes **which of the player's own key presses reach the game, locally** - so that its own windows and the game's menus work as expected:
1. On a server that has the **chat switched off** (the game's own "Chat Disabled" text, recognised in every game language), the game does not get the chat key and a chat line that opens anyway is closed; MXB-UI shows "Chat is disabled on this server" instead. Without this the player types a message that silently never arrives.
2. While riding on a multiplayer track MXB-UI watches how long **Esc** - or the pad's Menu / Options (or View, if chosen) - is held (1.5 s closes the pause menu the press opened and opens its player view; the held key stays away from the game until it is released); a short press reaches the game at once. A hold, so the short press keeps its meaning in the game (the pause menu); on the pad Menu / Options is the default because the Xbox / PS button may be taken by Steam's overlay or the Xbox Game Bar, which a plugin cannot stop.
3. While one of MXB-UI's own windows is open (report, first start, quick chat, player view) the game does not get keyboard / pad input - otherwise typing in the window would also steer the bike.
4. With the **plugin window (F8)** open on the track, **Esc** closes that window (the next Esc opens the pause menu) and the **chat key (T)** closes it and opens the chat. An Esc that MXB-UI's page saw at the same time as the game is dropped while the press that opened the pause menu is held - otherwise the page closed that menu again at once.
5. **In the menus only**: an action started by Enter / Space / Esc / Backspace / pad A / B reaches the game when the key is **released**, so the question it opens ("Discard changes?", "assign a control") is not answered by the same, still held key.
6. While riding, **Windows' mouse pointer** is hidden over the game window when MXB-UI shows no pointer of its own.
7. **Retry** when joining hangs on "Syncing... / Waiting" (after 2 s, e.g. after the game crashed while on that server): MXB-UI presses the game's Cancel, picks the same server in the server browser and presses Join - and types the password the player entered for that server again. That password is kept **only in memory, only for this button and only for that server**; it is never written to a file, logged or sent anywhere but into the game's own password field.
8. While **Ctrl and Shift are held**, the key **I** (the hide-interface chord) is held back from the game; and while the game waits for a control to be assigned ("assign a control"), the pad's Select / Start are held back and passed on as one short pulse when released.
9. **After an update of MXB-UI the player installed**, the reloaded interface is dimmed ("Applying the new MXB-UI update ... Reloading") and takes no click or key for about 2.5 s - so no press lands on a menu that is just being replaced.

Also: the "Continue" click on the pause menu (to open the player view), swallowed Tab messages, the characters typed right after the chat key, and pad D-pad buttons while an MXB-UI window is open. The network functions are only watched (the destination address is counted, every packet passes unchanged).

## The game's own graphics (MXB-UI)
The plugin ships **none of PiBoSo's files**. Its menus need the game's graphics, fonts and texts, so it makes them at the first start **from the player's own `ui.pkz`** and keeps them in `%LOCALAPPDATA%\MXBikesHtmlUI` (`src/gameassets.h`). Anyone can open those files in their own game; we simply do not redistribute them - taking them from the player's own installation is the right way to use another author's content.
The **UI editor on the website** shows the game's stock menu graphics (logo, buttons, fonts, the menu backdrop) so that a theme can be edited the way it will look - converted from the author's copy, used to identify and edit a theme, no creators' models, paints or mods.

## Microsoft's WebView2 loader (MXB-UI, TrackTalk)
Every file of the plugins is built from the public source, reproducibly. The one prebuilt file is **`WebView2Loader.dll`, Microsoft's loader for the Edge WebView2 runtime** that Windows provides (NuGet package 1.0.4370.26, Authenticode-signed by Microsoft, licence in `licenses\`). MXB-UI and TrackTalk cannot work without it - it is how a program talks to that runtime.

## "Public" is preselected for Online Services (MXB-UI)
Online Services is a core function: Better Chat and the player view show the Steam name and avatar of riders who use MXB-UI, which needs their Steam IDs. In the first-start window "Public" is preselected, but **nothing is sent until the player ticks the agreement or chooses Anonymous / Off**, and "Delete my data now" removes everything at the service. The service (servers.mxb-mods.com) is not part of these repositories; what it keeps is described there.

## How the game is changed (MXB-UI, Runtime Fixes, TrackTalk)
Runtime Fixes: every spot is a byte pattern that must match **exactly once**; the replaced routines run next to the game's own and are compared; the crash fixes that patch bytes are written all-or-nothing (the two crash guards are hooks and switch at once); one of the two physics fixes (the rider-position fix, `crash_ground_nan`) is on by default since Runtime Fixes 1.0.13, the other (`crash_fence_nan`) is off; the menu animation length (the one value written as data) needs three exact matches and a plausible value; a module whose hooks cannot all be switched on stays off. TrackTalk swaps one import slot only after checking that it holds ws2_32's real `sendto`.
MXB-UI: of 33 places that change something, 14 are verified by comparing bytes or pointers first, 7 use fixed offsets in the game's menu structures with plausibility checks, 10 hook families are found by their exported name, 2 are not checked (the window's message handler, the crash filter). If the game is not the expected build, MXB-UI stays passive and the game runs normally.

## Build and signing
The program files of a release are built by a **GitHub Actions** workflow from the public tag (pinned compiler with checksum, pinned actions), with GitHub's build provenance attached; a rebuild on another machine gives the program files **byte for byte** (hashes in Privacy & Safety). The plugin files and the installer are **not Authenticode-signed** - no certificate is bought; the update path of MXB-UI, MXB TrackTalk and MXB Runtime Fixes is signed with the author's own keys (a third-party plugin without a key is trusted by its pinned https address and SHA-256 and shown as "Not signed").

## Antivirus results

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

*Corrections and questions: <https://github.com/dmkrtz/mxb-ui/issues>.*
