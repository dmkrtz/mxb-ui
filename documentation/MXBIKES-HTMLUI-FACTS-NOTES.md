# Notes for MXB Facts

*From the author of MXB-UI, MXB TrackTalk and MXB Runtime Fixes to the maintainer of [MXB Facts](https://thomas4f.github.io/mxb-facts/) (and to anyone reading a card of ours).*

Before the Stable release we ran the author's check (rubric v10, rules at commit `2b891a8`, the "For authors" skill) over all three plugins, with four independent reviewers reading the code. It found real mistakes - we fixed those
(see the [Changelog](changelog.html), 1.0.99 and 1.0.100) - and a few answers where we think the **rule's wording does not fit what the tool does**. We list those here openly, with the facts, so you can decide how to read them or whether a rule should change.
Nothing here asks for a better mark than the facts earn; it asks that the card says *what* happens. Evidence for everything is in the repositories and in [Privacy & Safety](safety.html).

## G3 - "Does it change the game while you're on online servers?" (MXB-UI)
**What MXB-UI does that touches online play - the main items (also: the "Continue" click on the pause menu, swallowed Tab messages, characters dropped after the chat key, pad D-pad buttons withheld while an MXB-UI window is open):**
1. On a server that has the **chat switched off** (the game's own "Chat Disabled" text, recognised in every game language), MXB-UI keeps the game from receiving the chat key and closes a chat line that opens anyway, and shows "Chat is disabled on this server" instead. Why: without it the player opens a line, types, presses Enter and the message silently never arrives.
2. While riding on a multiplayer track, MXB-UI watches how long **Esc** is held (1.5 s opens its player view); a short press reaches the game at once.
3. While one of MXB-UI's own windows is open (report, first-start, quick chat, player view) the **game does not receive keyboard / pad input** - otherwise typing in the window would also steer the bike.
4. With MXB-UI's **plugin window (F8)** open on the track: **Esc** closes that window (the next Esc opens the pause menu as always), and the **chat key (T)** closes it and opens the chat. An Esc that MXB-UI's page saw at the same time as the game is dropped while the press that opened the pause menu is held (otherwise the page closed that menu again at once).
5. **In the menus only** (not on the track): an action of MXB-UI's page triggered by Enter / Space / Esc / Backspace / pad A / pad B reaches the game when that key is **released** - a question the action opens ("Discard changes?", "assign a control") must not be answered by the same, still held key.
6. While riding, MXB-UI keeps **Windows' mouse pointer** hidden over the game window when it does not show its own (other plugins draw their pointer into the picture).
7. **Retry** when joining hangs on "Syncing... / Waiting" (after 2 s): MXB-UI presses the game's Cancel, picks the same server in the server browser and presses Join - and types the server password the player entered for that server again. The password is kept **only in memory** for this button, never written or logged, and only for the server it was typed for.

None of this changes physics, timing, lap data, or **anything the game sends**; the network functions are only watched (the destination address is counted, the packet is passed on unchanged). What changes is **which of the player's own key presses the game receives, locally.**
We would call that **input filtering for the tool's own windows (G5, a Note)** rather than "changes the game online (G3, a Concern of 40 points)". We keep these behaviours on purpose, say so on our Safety page, and leave the reading to you.

## C2 - "Does it save copies of other people's models or textures as files?" (MXB-UI)
The **player's** plugin ships no game content; it makes the menu graphics from the player's own `ui.pkz` on the player's PC, for the player's own use (a Note by the rule's wording). The **website's UI editor** has to look like the game to be of any use - so it shows
the game's own **menu** graphics (logo, buttons, fonts, the menu backdrop), converted from the author's copy. These are the game's stock UI files (PiBoSo's, shown to identify and to edit a *theme*), not creators' models, paints or mods; the author considers showing them necessary for the editor.
The rule's Note requires "ships or uploads none", so the card will probably read Concern. If you think the Note should also cover a *UI editor that shows the game's own menu sprites*, the wording would need that case; if not, the Concern stands and is explained here.

## T1 - "Is the full source public?" (all three plugins)
Every file we build is built from public source, and the build is [reproducible](safety.html) (below). The one prebuilt file is **`WebView2Loader.dll`, Microsoft's loader for the WebView2 runtime** (NuGet package 1.0.4370.26, Authenticode-signed by Microsoft, license in `licenses\`). MXB-UI and TrackTalk
**cannot work without it** - it is the interface to the Edge WebView2 runtime that Windows provides. We read the rule's "the runtime of the platform the tool runs on" as covering exactly this loader (earlier cards, e.g. Dirt Gear, did); a strict reading makes T1 a No for every WebView2 tool.

## D2 / D3 / D4 / D7 - "Public" is the default choice (MXB-UI)
Online Services is a **core function**: Better Chat and the player view show the Steam avatar and name of riders who use MXB-UI, which needs their Steam IDs to be shared. In the first-start window "Public" is preselected, but **nothing is sent until the player ticks an agreement or chooses Anonymous / Off**,
and "Delete my data now" removes everything at the service. So we answered these as "Yes, not by default" (a choice the player makes). The service itself (servers.mxb-mods.com) is not in the repository; its handling of the data can only be taken from our description.

## G2 - how we change the game (MXB-UI, Runtime Fixes, TrackTalk)
Runtime Fixes: every spot is a byte pattern that must match **exactly once**, the replaced routines run next to the game's own and are compared, crash fixes are written all-or-nothing, and the menu animation length (the one value written as data, not code) needs three exact matches and a plausible value. TrackTalk swaps one import slot only after checking it holds ws2_32's real `sendto`.
**MXB-UI** is the open item: of 33 places that change something, 14 are verified by comparing bytes or pointers first; 7 use fixed offsets in the game's menu structures with plausibility checks only; 10 hook families are found by export name; 2 are not checked. The honest answer for MXB-UI is currently **Yes**, not Partly.

## T3 / T4 / P5 - build and signing
The program files of a release are built by a **GitHub Actions** workflow from the public tag (started by the author per release) (pinned compiler with checksum, pinned actions) with GitHub's build provenance attached, and a fresh rebuild on another machine/folder gives the released program files **byte for byte** (hashes in Privacy & Safety). The plugin files and the installer are **not Authenticode-signed** (the author does not buy a certificate); the update path is signed with the author's own key.

## P1 - antivirus
The release files are scanned on VirusTotal (the author uploads them - they are public anyway) and the results are published with the release. For **1.0.115** (2026-12-14), 73 engines each:
loader `mxb_htmlui.dlo`, `mxb_tracktalk.dlo`, `tracktalk_core.dll`, `mxb_fixes.dlo` and the download ZIP: **0 detections**; `mxbui_core.dll`: **1** (Skyhigh, heuristic "BehavesLike.Win64.Dropper"); the installer `MXB-UI-Setup.exe`: **1** (APEX, machine-learning verdict).
Both are single heuristic verdicts, no known-malware signature; Microsoft Defender, Kaspersky, Bitdefender, ESET, Avast and the other major engines report nothing. We did not file false-positive reports; here is why the core looks like a "dropper" to a heuristic:
- **By decision it ships none of PiBoSo's files.** The menu graphics, fonts and texts of the game are made at the first start **from the player's own `ui.pkz`** and written to `%LOCALAPPDATA%\MXBikesHtmlUI` (`src/gameassets.h`). Anyone can open those files in their own game - but we do not redistribute them, so the plugin has to write them on the player's PC.
- It also writes a copy of its own web interface when the game folder is protected (`C:\Program Files`), and signed updates.
- It hooks the game process it is loaded into (section G2).
Writing files and hooking a process is exactly what such heuristics react to. Everything above is in the public source and on our Privacy & Safety page; if the rule should treat a single heuristic verdict with this explanation differently from a signature detection, that is your call. Links (by SHA-256): installer [a62db101...](https://www.virustotal.com/gui/file/a62db1013b337be03b3878fb298755c47feaf24fcb3e8e4c832e3c7a040c3e50), all files in the release's checksum list.

*Corrections and questions: <https://github.com/dmkrtz/mxb-ui/issues>.*
