# Why some things are the way they are

*Short explanations for behaviours of MXB-UI, MXB TrackTalk and MXB Runtime Fixes that can look unusual from the outside - what happens, why, and why it is not a security risk. The details and the evidence are in the public source and on [Privacy & Safety](safety.html).*

## Keys MXB-UI holds back or decides about (MXB-UI)
MXB-UI changes nothing the game sends and nothing about physics, timing or lap data. What it changes is **which of the player's own key presses reach the game, locally** - so that its own windows and the game's menus work as expected:
1. On a server that has the **chat switched off** (the game's own "Chat Disabled" text, recognised in every game language), the game does not get the chat key and a chat line that opens anyway is closed; MXB-UI shows "Chat is disabled on this server" instead. Without this the player types a message that silently never arrives.
2. While riding on a multiplayer track MXB-UI watches how long **Esc** is held (1.5 s opens its player view); a short press reaches the game at once.
3. While one of MXB-UI's own windows is open (report, first start, quick chat, player view) the game does not get keyboard / pad input - otherwise typing in the window would also steer the bike.
4. With the **plugin window (F8)** open on the track, **Esc** closes that window (the next Esc opens the pause menu) and the **chat key (T)** closes it and opens the chat. An Esc that MXB-UI's page saw at the same time as the game is dropped while the press that opened the pause menu is held - otherwise the page closed that menu again at once.
5. **In the menus only**: an action started by Enter / Space / Esc / Backspace / pad A / B reaches the game when the key is **released**, so the question it opens ("Discard changes?", "assign a control") is not answered by the same, still held key.
6. While riding, **Windows' mouse pointer** is hidden over the game window when MXB-UI shows no pointer of its own.
7. **Retry** when joining hangs on "Syncing... / Waiting" (after 2 s, e.g. after the game crashed while on that server): MXB-UI presses the game's Cancel, picks the same server in the server browser and presses Join - and types the password the player entered for that server again. That password is kept **only in memory, only for this button and only for that server**; it is never written to a file, logged or sent anywhere but into the game's own password field.

Also: the "Continue" click on the pause menu (to open the player view), swallowed Tab messages, the characters typed right after the chat key, and pad D-pad buttons while an MXB-UI window is open. The network functions are only watched (the destination address is counted, every packet passes unchanged).

## The game's own graphics (MXB-UI)
The plugin ships **none of PiBoSo's files**. Its menus need the game's graphics, fonts and texts, so it makes them at the first start **from the player's own `ui.pkz`** and keeps them in `%LOCALAPPDATA%\MXBikesHtmlUI` (`src/gameassets.h`). Anyone can open those files in their own game; we simply do not redistribute them - taking them from the player's own installation is the right way to use another author's content.
The **UI editor on the website** shows the game's stock menu graphics (logo, buttons, fonts, the menu backdrop) so that a theme can be edited the way it will look - converted from the author's copy, used to identify and edit a theme, no creators' models, paints or mods.

## Microsoft's WebView2 loader (MXB-UI, TrackTalk)
Every file of the plugins is built from the public source, reproducibly. The one prebuilt file is **`WebView2Loader.dll`, Microsoft's loader for the Edge WebView2 runtime** that Windows provides (NuGet package 1.0.4370.26, Authenticode-signed by Microsoft, licence in `licenses\`). MXB-UI and TrackTalk cannot work without it - it is how a program talks to that runtime.

## "Public" is preselected for Online Services (MXB-UI)
Online Services is a core function: Better Chat and the player view show the Steam name and avatar of riders who use MXB-UI, which needs their Steam IDs. In the first-start window "Public" is preselected, but **nothing is sent until the player ticks the agreement or chooses Anonymous / Off**, and "Delete my data now" removes everything at the service. The service (servers.mxb-mods.com) is not part of these repositories; what it keeps is described there.

## How the game is changed (MXB-UI, Runtime Fixes, TrackTalk)
Runtime Fixes: every spot is a byte pattern that must match **exactly once**; the replaced routines run next to the game's own and are compared; crash fixes are written all-or-nothing; the menu animation length (the one value written as data) needs three exact matches and a plausible value; a module whose hooks cannot all be switched on stays off. TrackTalk swaps one import slot only after checking that it holds ws2_32's real `sendto`.
MXB-UI: of 33 places that change something, 14 are verified by comparing bytes or pointers first, 7 use fixed offsets in the game's menu structures with plausibility checks, 10 hook families are found by their exported name, 2 are not checked (the window's message handler, the crash filter). If the game is not the expected build, MXB-UI stays passive and the game runs normally.

## Build and signing
The program files of a release are built by a **GitHub Actions** workflow from the public tag (pinned compiler with checksum, pinned actions), with GitHub's build provenance attached; a rebuild on another machine gives the program files **byte for byte** (hashes in Privacy & Safety). The plugin files and the installer are **not Authenticode-signed** - no certificate is bought; the update path is signed with the author's own key.

## Antivirus results
The release files are scanned on VirusTotal and the results are published. For **1.1.0** (2026-12-14), 73 engines each: the loader `mxb_htmlui.dlo`, `mxb_tracktalk.dlo`, `tracktalk_core.dll`, `mxb_fixes.dlo` and the download ZIP: **0 detections**; `mxbui_core.dll`: **2** (Skyhigh, heuristic "BehavesLike.Win64.Dropper", and Microsoft, "Trojan:Win32/Wacatac.B!ml" - "!ml" is a verdict of its cloud machine learning, not a signature); the installer: **1** (APEX, machine-learning verdict). Kaspersky, Bitdefender, ESET, Avast and the other major engines report nothing, and Microsoft Defender on a PC with the signatures of the same day found nothing in either file. The earlier 1.1.0 build had no Microsoft verdict - such machine-learning verdicts change from build to build.
These are **false positives**: heuristic and machine-learning verdicts, no known-malware signature. The core writes files - the game graphics made from the player's `ui.pkz` (above), a copy of its own interface when the game folder is protected, signed updates - and it hooks the game process it is loaded into; together that is what such a heuristic reacts to. The code that does it is public and the build reproducible. Links: installer [1a99967e...](https://www.virustotal.com/gui/file/1a99967e20d6d21ded74eee5fddfa3a1451d1f50390af566f02d90b2bb24869f), core [bab05a9a...](https://www.virustotal.com/gui/file/bab05a9aee7842bc80dadb158683d2a40276c1435e67b615346f4c9b6f5437f7).

*Corrections and questions: <https://github.com/dmkrtz/mxb-ui/issues>.*
