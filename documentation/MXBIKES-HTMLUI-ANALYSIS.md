# MXB-UI – Game Analysis: Findings & Solutions

How we examined MX Bikes, what we found out, what does what in the game, and how MXB-UI solves each
problem. The first part is the method and an overview; sections 1-11 describe the game's UI system, sections 12-18
the findings since then (input, version badge, Steam, plugin loading, rendering, test environment).
Analysed game: MX Bikes beta21g (Standalone and Steam). As of 05.12.2026, MXB-UI 0.9.7.
**This is the analysis as it was written (findings and method, state of 0.9.7).** What MXB-UI does today is described in the Developer Guide (`MXBIKES-HTMLUI-DEVELOPER.md`), the reasons for unusual behaviour in `MXBIKES-HTMLUI-FACTS-NOTES.md`; where they differ, those two are current. Section numbers are referenced from them and stay as they are.

## How we analysed the game

1. **Static analysis of the Standalone EXE** with Ghidra (headless, scripted queries - below). The Steam EXE cannot
   be read on disk: its code section is encrypted by SteamStub (`.bind` section) and only decrypted in memory.
2. **Starting points:** strings (menu file names, item names like `ID_PROFILES`, page names like `home/main_menu`),
   imports (`DINPUT8`, `steam_api64`, `opengl32`) and the game's data files (`ui.pkz`: `.mnu` menus, `.fnt` fonts,
   `.str` texts). From the strings to the code that uses them (cross references), from there to the data structures.
3. **Offline check:** every address and structure offset was checked against the real EXE without running it
   (`test\offline_check.exe`).
4. **Live check in the running game:** the plugin logs what its signature scan finds, a self-test calls the engine
   API once and compares the result, and test hooks record whole frames of engine commands (`spy.req`), call single
   commands (`api.req`) or read memory of the running game (`test\memfind.exe`: where is a text, which code refers to
   an address, the Ctrl+V switch). The Steam addresses were found this way, at runtime.
5. **Tests with real input:** a test screen (virtual monitor, console session) with real key presses and virtual
   Xbox / DualShock 4 controllers (ViGEmBus), screen captures of the real frame (Technical Reference, section 10).
6. **Rule:** a finding counts as confirmed only when the running game behaves as predicted; otherwise it is marked
   as derived from the code ("[analysis]" in the Technical Reference).

Tools of the static part: Ghidra 12.1.4 (headless), project `Tools\mxb-ui\analysis\ghidra-proj`,
query script `Tools\mxb-ui\analysis\scripts\Q.java` + `q.ps1` (commands `str: dec: xref: callers: dis: range: qw: flist: bytes:`),
raw output `Tools\mxb-ui\analysis\out\s*.txt`. Code searches in the running game: `test\memfind.exe`; disassembly of
single spots with Python + capstone.

## Problems and solutions (overview)

| Problem | What we found | Solution in MXB-UI | Details |
|---|---|---|---|
| Show HTML instead of the game's menus without changing the game | The frame calls UI input and UI drawing through two `CALL`s; dialogs and items are plain structures in memory | Redirect the two calls (trampoline), read dialogs/items every frame, draw them as HTML; the game keeps its logic | 3, 6, 7 |
| Clicks must behave exactly like the original | A click ends in one "post event" function; every item type has its own event/command | The plugin triggers the same events/commands as a real click | 4, 9 |
| Different game versions (Standalone, Steam, updates) | Addresses differ, Steam's code is encrypted on disk, command numbers shift (+2) | No fixed addresses: signature scan in the running game, command shift read from the code, self-test | 8, 9 |
| The 3D bike in the main menu and the key indicators are drawn by the UI itself | Image items with a 3D surface / callback drawing (msg 0x13) | Those stay with the game; 2D drawings are recorded and redrawn in HTML | 8, 11 |
| Gamepad navigation, also PlayStation | The game reads all devices only through DirectInput; it has no XInput at all | Menu navigation reads XInput and DirectInput (non-exclusive) itself; the game's own input is untouched | 12 |
| Version badge (Ctrl+V) with plugins and MXB-UI | The engine draws the version from an image made once; a per-frame switch decides | The switch is held at 0 on HTML pages, the badge is drawn in HTML; riding: original | 13 |
| Steam overlay was hidden under the HTML layer | Steam draws into the game's frame; our layer lies above it | The overlay renderer is asked every frame; while open the layer is hidden | 14 |
| Other plugins' settings in the game's menus | Plugins are DLLs in the same process, loaded in any order | A C interface in the loader (`mxbui_plugin_api.h`), events on the game thread | 15 |
| Slow start of the HTML (2-3 s) | WebView2 waited ~2 s for a name lookup of the `.local` host | Host `mxbui.example` (64 ms instead of 2036 ms) | 16 |
| Blurry text | The game's fonts are bitmap atlases | Converted to vector fonts with the same metrics | 17 |
| HTML interface does not start for some players | Windows compatibility mode "Windows 7" for mxbikes.exe (set e.g. by the Holeshot launcher) - WebView2 refuses its display layer inside such a process | Not passed on to WebView2's own processes; the log names the cause and the fix, the installer warns | 19 |
| Interface gone after Alt+Tab in borderless mode, still visible in the Alt+Tab preview | Likely: Windows shows the game's frame directly (independent flip) and leaves out the composition the layer lives in | Composition target created anew on every activation | 20 |
| Empty menu for a moment when a page appears; classic menu could flash at game start | The layer was shown in the same frame as the game stopped drawing its menu - the page then needed several frames to draw | The game's menu stays until the page reports "drawn" (`painted`), loading line in the game's font | 21 |
| No test possible on a server without screen | Without a monitor OpenGL falls back to software 1.1; keys only reach the active session | Virtual monitor + console session for tests | 18 |

## The analysed files

Target EXE of the static analysis: `C:\Program Files\MX Bikes\mxbikes.exe`, 3 879 936 bytes,
SHA256 `71EB7081B2155740B530504FA244DA60749489761D3EB68310A3A36B0E1C6153`, PE timestamp 27.11.2026 19:46:50,
CheckSum `0x3BF5BB`, x64, ASLR on (all addresses below = Ghidra addresses, base 0x140000000; in the plugin as RVA).
The Steam version (4 114 504 bytes) is a **different** file – the addresses do not apply there.

All addresses have additionally been **verified offline against the real EXE** (`Tools\mxb-ui\test\offline_check.exe`,
only loads the image, executes nothing): call targets, function entry points, data accesses, all 35 page names.

## 1. The UI is data-driven

`ui.pkz` is a regular ZIP. `ui/ui.ui` lists the menu files (`addmenu main.mnu` …) and sets `ratio 16:9`.
Each `.mnu` describes dialogs with items:
`item_button, item_tab, item_spin, item_slider, item_checkbox, item_radio, item_editbox, item_list, item_pull, item_text, item_bitmap, item_darkbox`.
Coordinates are normalized (0..1) to a 16:9 surface. Texts via `textid` from `english.str` (line pairs id/text).
Main menu = dialog `main_menu` in `main.mnu` (buttons `id_testing, ID_MULTIPLAYER, id_viewreplays, ID_BESTLAPS, id_profiles, ID_BIKE, id_settings, id_exit, ID_HOME, ID_ERROR`),
plus `exit_confirm`, `idd_login`, `idd_error` …

## 2. Central engine API

`DAT_1405669f8` = function pointer to `FUN_140121700` (set in `FUN_140134310`), a large `switch` over command numbers.
UI commands 0x100–0x150, among others:

| Command | Function | Meaning |
|---|---|---|
| 0x102 | FUN_140207060 | Create dialog (name -> handle), registers the shared callback `FUN_140120f10` |
| 0x103 | FUN_140207630 | Destroy dialog (msg 2) |
| 0x104 | FUN_140207110 | Show dialog (flags: 1 exclusive -> dialogs underneath blocked, 2 covering) |
| 0x105 | FUN_140207350 | Hide dialog |
| 0x108 | FUN_1402076a0 | Find item by name -> item handle |
| 0x109/0x10a | FUN_140206400/430 | Show/hide item (`item+0x3C`) |
| 0x10b | FUN_140206730 | Enable/disable item (`item+0x40 = !param`) |
| 0x110/0x112 | FUN_140206460/570 | Set text (button, spin, edit, text) |
| 0x131/0x132 | FUN_140206f10/f40 | Set/remove "guide" pointer arrow on item (`DAT_14057aeb0`) |

In addition 0x25/0x28 read/write INI, 0x3ad load plugins (`FUN_14012b2f0`, folder `plugins`, data version 8).

## 3. Data structures

* Menu files: `MenuFile* [50]` at `0x14057aab0`; per file `Dialog* [50]` from `+0x108`.
* Handles: dialog = `(file+1)<<20 | (dialog+1)<<12`, item = dialog handle `| (item+1)`. `FUN_1401f9e90(handle)` -> `Dialog*`.
* **Dialog**: `+0x008 name`, `+0x040 Item* [100]`, `+0x360 in_dispatch`, `+0x364 event count`, `+0x368 Events[5]` (16 B each: Item*, msg, value),
  `+0x3B8 callback`, `+0x3C0 input blocked` (underneath an exclusive dialog), `+0x3C4 created`.
* **Item**: `+0x00 handle`, `+0x04 name[52]`, `+0x38 type`, `+0x3C hidden`, `+0x40 disabled`, `+0x44 hover`, `+0x48 tooltip`, `+0x68 guide`, `+0x88 type data`.
  Types: 1 button, 2 tab, 3 spin, 4 slider, 5 checkbox, 6 radio, 7 editbox, 8 list, 9 pull, 10 text, 11 bitmap, 12 darkbox (from parser `FUN_140203c20`).
  Button data (0x27C B): rectangle `+0xE4` (4 float, order **x1, x2, y1, y2** – confirmed in the real game), sprites `+0x24/+0x64/+0xA4`, runtime text `+0x1D8`, textid `+0x23C`, colors `+0x270..`.
  Text data (0x10C B): rectangle `+0x00` (x1, x2, y1, y2), runtime text `+0x6C`, textid `+0xD0`.
* **Dialog stack** (visible dialogs): count `0x14057ac48` (max 20), entries from `0x14057ac4c`, 0x14 B each `{handle, visible, exclusive, modal, param}`.
* Game window HWND: `0x140e4aff8`. Window class ANSI (`RegisterClassExA`).

## 4. Events (callbacks)

Signature: `int cb(int dialog, int msg, int value, const char* itemName)`; return 1 = handled.
Confirmed: 1 created, 2 destroyed, 3 shown, 4 covered, 5 per frame, 6 Esc, 7 Enter, 8 other key, **9 button click**, 0x14 guide.
10–18 come from checkbox/radio/edit/value/spin/tab/pull/list (producers known, e.g. `FUN_1401fb0d0` -> 10, `FUN_1401fde60` -> 18 with list index; exact meaning per value still open).

**`FUN_1401f9ed0(handle, msg, value, item)` = "post event"**: outside of dispatch it calls the callback immediately with `item+4` (name),
during dispatch it enqueues the event. A real button click ends in `FUN_1401fb050`: `post_event(*item, 9, 0, item)`. This is exactly what the plugin calls.

Main menu callback `FUN_1400a9f70`: msg 9 + `ID_TESTING` -> `navigate("home/testing_setup")`, `ID_MULTIPLAYER` -> `home/multisetup`,
`ID_PROFILES` -> `home/profiles`, `ID_VIEWREPLAYS` -> `home/view_replay`, `ID_BESTLAPS` -> `home/best_laps`, `ID_SETTINGS` -> `home/settings`,
`ID_BIKE` -> `home/bike_choose`, `ID_HOME` -> `home/viewer`, `ID_EXIT`/msg 6 -> show dialog `exit_confirm` exclusively.
`exit_confirm` (`FUN_1400aa520`): `ID_YES`/msg 7 -> quit game, `ID_NO`/msg 6 -> close.

## 5. Page navigation

`FUN_1400ecb60(path, flags)`: path such as `home/main_menu`, split at `/` (`FUN_1400ec940`), with a history stack for "Back".
Page table from `0x1403953f0`, entries 0x28 B `{name, enter(), mid(), leave(), flags}`, ID = index+1:
1 splash, 2 login, 3 home, 4 viewer, 5 pit, 6 background, 7 chat, 8 main_menu, 9 settings, 10 multisetup, 11 world_connection,
12 multi_world, 13 hostsetup, 14 time_trial, 15 profiles, 16 view_replay, 17 best_laps, 18 multi_pit, 19 testing_setup, 20 setup,
21 setup_test, 22 replay, 23 connection, 24 data_mismatch, 25 mtrack, 26 mtrackm, 27 multi_racesetup, 28 bike_choose, 29 bike_info,
30 gate_choose, 31 password, 32 photo, 33 testingday_pit, 34 straightrhythm_pit, 35 errorpage.
Current path: context count `0x1404cf754`, context `0x140e55620 + (n-1)*0x254`: `+4` depth, `+8` page IDs.

## 6. Frame sequence (`FUN_1401361f0`)

```
FUN_14028ddd0  input (DirectInput, mouse+keyboard NOT exclusive: SetCooperativeLevel 6; wheel/gamepad exclusive 5)
FUN_140243bd0
CALL FUN_1402006e0(dt)   @1401362bc   <- UI input: mouse/keys -> items -> events -> callbacks
FUN_1402441f0, FUN_140027970(dt,0,1)  game update
FUN_14028a460, FUN_140120a80          3D scene
CALL FUN_140200a90()     @1401362e7   <- draw UI: msg 5 to all dialogs, dialogs, mouse pointer, tooltips/guide
... SwapBuffers
```
`FUN_1402006e0` contains nothing but UI (mouse for the UI `FUN_140200110`, tooltip timer `FUN_140200200`).
The UI draws its own mouse pointer from DirectInput deltas; the Windows pointer is hidden.

## 7. Plugin principle derived from this

* Switching = redirect the two 5-byte CALLs above to custom functions (trampoline within range). Classic: call the original.
  HTML: pause native input and drawing, keep dispatching msg 5 (dialog logic keeps running).
* Mirroring = read dialog stack/items/page directly; actions = `post_event(..., 9, ...)` or callback msg 6/7, like the original.
* Originally only with an exactly matching EXE; since 03.12.2026 found by signature in any version (section 8) –
  if something does not match, the plugin stays passive and the game shows its own UI.

## 8. Version independence (signature scan, since 03.12.2026)

The plugin no longer contains **any hard-coded addresses**. `src\sigs.h` scans the `.text` section of the running game at runtime:

| Signature | yields |
|---|---|
| `ui_input` (prologue + `ADD [ui_time],ECX`, `MOV RAX,[guide]`, `CMP [RAX+blocked],R14D`) | function, UI time, guide item, offset "disabled" |
| `ui_draw` (`MOV EDX,[stack_cnt]` … `LEA RSI,[stack]`) | function, dialog stack |
| `dlg_from_handle` (`LEA R9,[menus]`, `MOV RAX,[RAX+RCX*8+imm]`) | function, menu array, offset of dialog list |
| `post_event` (`CALL dlg_from_handle`, `CMP [RAX+imm],0`, `MOV RAX,[RAX+imm]`) | function, offsets in_dispatch and callback (cross-check of the CALL target) |
| Call sites | exactly one `E8 rel32` to `ui_input` and to `ui_draw` respectively, both in the same function, input before drawing |
| optional `page_ctx`, `page_names` | page path (otherwise fallback: dialog name) |
| optional `pointer_flag` (`FUN_140200940`), `tooltip_flag` (`FUN_140200310`) | disable native mouse pointer/tooltip |

Each signature must match exactly **once**; if a mandatory signature is missing, the plugin stays passive (the log names the signature).
In addition, `LayoutPlausible()` checks the fixed item offsets against real data on the first main menu (type 1–12, flags 0/1, readable names, item belongs to the dialog, rectangle 0..1).

Results:
* Standalone beta21g: all 19 values = Ghidra manual analysis (`test\offline_check.exe`).
* **Steam version** (build 26980871, SHA256 `60703156…FA0D`, 4 114 504 B): file with **SteamStub** (`.bind`), `.text` encrypted in the file -> 0 matches offline, **all signatures unique at runtime**:
  `ui_input=0x200190 ui_draw=0x200540 dlg=0x1f9940 post=0x1f9980 call_in=0x135d6c call_draw=0x135d97 ui_time=0x57b038 guide=0x57b0f0 stack=0x57ae88/0x57ae8c menus=0x57acf0 page=0x4cf9a8/0xe55ca0/0x3954f0 pointer=0x57a81c tooltip=0x57b088`; structure offsets identical.

Further findings from the real game:
* The **3D bike in the main menu is drawn by the UI itself** (placeholder dialog `idd_home`, item `ID_PLACEHOLDER`). Therefore, in HTML mode the plugin hides only the replaced dialogs (those with a visible button/text) for the draw call, briefly resets the mouse pointer flag, tooltip flag and guide item, and lets the original draw.
* Native mouse pointer: drawn by `FUN_140200940`, only if `[0x14057a5dc] == 0`.
* Without a monitor the game only gets software OpenGL 1.1 ("GDI Generic") and exits; with an RDP session it runs on the AMD GPU.

### Main menu background `idd_home` (camera around bike/rider)
* `idd_home` (callback `FUN_1400eb590`) marks `ID_PLACEHOLDER` as a 3D view via command `0x106` (item `+0x90 = 1`); when drawing, the UI calls `msg 0x13` for it -> `FUN_1400e8520` renders bike/rider. Camera values `home_camera*`/`home_freecamera*` in the profile (`FUN_1400e78d0` load, `FUN_1400eaf70` save).
* **All of the game's mouse handling runs through the UI module** (DirectInput -> `FUN_14028ddd0` -> `FUN_14028e3a0` -> `FUN_140200110`); no other place reads the mouse. Consequence: if native UI input is paused, camera interaction is dead as well.
* The plugin therefore runs in **mixed mode**: the HTML page reports whether the pointer is over an HTML element (`hover\t1/0`). If it is over empty space (or the button was pressed there), native UI input runs with the replaced dialogs hidden; the key callback `[0x14057ae10]` (signature `key_callback`) is briefly zeroed during this so that Esc does not end up at `idd_home` (there -> `FUN_1400ece70`).
* Simulated window messages do not move the camera (DirectInput reads the device directly). Camera rotation can therefore only be tested with a real mouse.

### Logo
`ui/logo_ui.tga` (512x128, 32 bit, RLE type 10, origin bottom left) from `ui.pkz`; converted with the other graphics into `plugins\mxb_htmlui_data\web\img\` (the package brings them converted; `Install-HtmlUi.ps1 -FromGame` / `Deploy.ps1` convert from the installation's own `ui.pkz`).

## 9. All item types (complete reference)

In-depth analysis per type: `Tools\mxb-ui\analysis\specs\list_pull.md` (list, dropdown) and `specs\slider_edit_misc.md`
(slider, editbox, spin, checkbox, radio, tab). Implementation: `src\items.h` (state + actions), `web\widgets.js` (rendering).

| Type | Data block (sub = item+0x88) | Event on interaction (msg / value) | Plugin action (same as the original) |
|---|---|---|---|
| 1 Button | rect +0xE4, sprites +0x24/64/A4, text +0x1D8, colors +0x270.. | 9 / 0 | post 9 |
| 2 Tab | group +0, rect +0x98, active +0x130, text +0x1CC | 10 / 1 to old tab, 10 / 0 to new tab | API 0x10D (produces both) |
| 3 Spin | rect +0, arrows +0x28/+0x1A4, text +0x380 (no value, the game sets the text) | 0xB / 0 left, 1 right | post 0xB |
| 4 Slider | model from +0: rect +4, count +0x20, value +0x2C, arrows +0x11C/+0x298, readonly +0x414 | 0xC / 0 arrow/API, 1 drag, 2 release | API 0x12D (sets + 0xC/0) |
| 5 Checkbox | checked +0xA0, rect +0xA4, text +0x1D0 | 0xD / new state | API 0x10D + post 0xD |
| 6 Radio | checked +0xA0, group +0x13C, text +0x1D8 | 0xE / 0 (only the new one) | API 0x10D (group) + post 0xE |
| 7 Editbox | text char* +0x158, maxlen +0x4C, password +0x20, focused +0x2C, readonly +0x34 | 0x11 / 1 Enter, 2 Esc, 3 ongoing, 4 focus lost | API 0x110 + post 0x11 (3 while typing, 1 on Enter) |
| 8 List | count +8, columns +0x20/+0x24, row buffers +0xF0/+0x100/+0x108, header textid pointer +0x1F0, sorting +0x358 | 0xF / 0 click, 1 double-click; 0x10 / column (sort header) | API 0x122 + post 0xF; post 0x10 |
| 9 Dropdown | entries +0x4C8/+0x4E0/+0x4F0, selection +0x4D0, search +0x20 (field +0x98), paging arrows +0x92C/+0x930 (buttons +0x948/+0xAC4) | 0x12 / entry index | set selection (API 0x129) + post 0x12 |
| 10 Text | rect +0, text +0x6C, color +0x104/+0x108 | – | – |
| 11 Image | texture +0, sprite +4, rect +0x44; 3D surface at item +0x90 | 0x13 = draw 3D | stays native if 3D or runtime texture |
| 12 Darkbox | rect +0, color +0x10 | – | – |

Text style (0xC0, identical everywhere): font name +0, fontsize +0x44 (fraction of height), pos +0x48/+0x4C, align +0x54 (0 left, 1 right, 2 center).

**API command numbers are NOT stable across builds:** Steam is shifted by **+2** relative to Standalone (0x102 -> 0x104 ...).
The plugin reads the shift from the code (LEA on "main_menu" -> create dialog; LEA on "ID_PROFILES" -> find item;
both must agree) and shows it in the log as `ui_cmd_delta`. Self-test at startup: API 0x108 must return the
item handle the plugin computed itself.

### Graphics and fonts
* `ui.pkz`: 161 TGAs. Flat color sprites (bars button*/main*/back*/done*/tab*, dialog surfaces dialog*) -> CSS with measured
  colors; real graphics (arrows, icons, logo, background) -> PNG (`tools\tga2png.exe`, GDI+).
* `.fnt` (loader FUN_140209640): "FNT", name, size, 256 glyphs {exists, left, width, right, x1, x2, y1, y2, a, b},
  kerning, atlas w/h/len, 8-byte header + Deflate (8-bit alpha). main.fnt = "Enter Sansman" (original glyphs via canvas mask),
  data.fnt = Arial Bold, chat.fnt = Arial Black (CSS).
* `english.str`: line pairs id/text (697 texts) -> `img\strings-english.json` for text IDs (e.g. list headers).
* Conversion: `tools\Convert-MxbUiAssets.ps1` (package build, `Install-HtmlUi.ps1 -FromGame`, `Deploy.ps1`); vector fonts section 17.

## 10. Open / next steps

* Done since 03.12.: msg 10-18 and the data layout of every item type (section 9), list contents, the pit box, chat,
  riding pages and the gate selection (enabled by default, `pages` in `htmlui.ini`).
* Done 06.12.: sounds of the menus (section 22). Open: Straight Rhythm and Testday pages
  not checked live.
* After every MX Bikes update: start the game once and read the log - the signature scan reports what it found or
  which signature is missing; offsets in `src\offsets.h`/`src\items.h` are checked by `LayoutPlausible()`; for the
  Standalone EXE additionally `q.ps1` + `offline_check`.

## 11. Self-drawn surfaces (key indicators `ID_*_STATE`)

* Settings > Input 2 (`FUN_1400d08b0`) and Input 3 (`FUN_1400d1360`): on msg 1 the callback marks every `ID_*_STATE` via API `0x106` (item `+0x90`); on msg `0x13` it calls `FUN_1400cd630(dlg, item, set, control, color)`.
* `FUN_1400cd630`: handle from table `set` (0: `DAT_140e55dc0` = input handles, 1: `e55e60`, 2: `e55fc0`), value via API `0x2e5` (key state, Steam `0x2e7`). Pressed (value >= `DAT_1403535c0`, for axis type 2 also <= `DAT_1403537dc`) -> API `0x107` (item rectangle) and `0xef` (fill surface, Steam `0xf1`) with fixed color `0xff0000ff` (blue). Otherwise nothing.
* API `0x107` = `FUN_140207cc0`: returns x1, x2 (/ image width `DAT_14057b01c`), y1, y2 (/ image height `DAT_14057b020`) - window scale, not the 16:9 stage. `0xef` arguments: x1, x2, y1, y2 (double), color ARGB.
* `draw_item` (`FUN_1401fff50`) draws, for image items, first the image (API `0xf4`/Steam `0xf6`), then sends msg `0x13` to the callback.
* Plugin: `DrawNativeItem` redirects the game's API pointer (a variable, found by searching for the pointer to the dispatcher; Steam RVA `0x566c48`) to `ApiSpy` only for the duration of a draw_item call. Everything is passed through; recorded are input reads, `0x107` (reference) and surfaces (relative to the element). If the callback reads input and afterwards only calls UI commands/surfaces -> 2D, the HTML redraws the `fills` (no cut-out). Otherwise (3D view `ID_PLACEHOLDER`) it stays native. Command numbers via signatures `key_state` / `fill_rect` (both versions verified).

## 12. Input devices

* **Imports:** the game uses `DINPUT8` (`DirectInput8Create`) and nothing else for input - no XInput, no Raw Input.
  Mouse and keyboard: non-exclusive (`SetCooperativeLevel` 6), wheels/gamepads: exclusive (5) (section 6).
* Consequence: Xbox pads reach the game as DirectInput devices; PlayStation pads (DualShock 4, DualSense) work in the
  game as well - bound in Settings > Input. Only for menus the game has no gamepad navigation at all.
* **Solution for the menus:** the plugin reads XInput itself and, for pads without XInput, DirectInput in the
  background, non-exclusive (`src\dipad.h`); XInput devices are recognised by `IG_` in their raw-input name and
  skipped there. Sony layout (VID `054C`): cross/circle/square/triangle = A/B/X/Y, L1/R1, L2/R2, Share = View,
  Options = Start. Tested with virtual Xbox 360 and DualShock 4 pads.
* **Keys for tests:** `SendInput` with scan codes reaches DirectInput - but only in the active session and with the game
  window in the foreground (section 18).

## 13. Version badge (Ctrl+V) and FPS (Ctrl+F)

* **Code** (Standalone `0x1400f1dc0` ff., found by searching for `mov edx,0x2F` = DIK_V next to `0x1D`/`0x9D` =
  left/right Ctrl): API `0x2CF` (key pressed this frame) for F (`0x21`) or V (`0x2F`), API `0x2D0` (key held) for Ctrl;
  then `xor` toggles a global flag - FPS: Standalone RVA `0xE55348`, version: `0xE5534C` (Steam `0xE559D8`).
* **Every frame** the game passes both flags to the engine: API `0x12` (FPS, mode 1) and `0x13` (version, mode 3).
* **The text:** "beta21g" exists exactly once in memory (`.rdata`, the string after `mxbikes.ico`), and no code reads it
  after the start - the engine renders the badge into an image once. Extending its text is therefore impossible.
* The engine draws these overlays at the end of the frame, after the UI - a frame captured inside the UI hook does not
  contain them (screen captures for tests: section 18).
* **Solution:** the plugin finds the switch by code pattern (`mov edx,0x2F` ... `mov edx,[flag]; xor edx,1;
  mov [flag],edx`) and the version by the `mxbikes.ico` neighbour. On HTML pages it holds the switch at 0 (the engine
  draws nothing) and keeps the player's Ctrl+V state itself; the page draws `<game version> - <plugins> - MXB-UI x.y.z`
  in the look of the bottom bar. On riding pages and in the classic UI the switch goes back - the original badge.
  Verified with real Ctrl+V: switch 1/0, all four states.

## 14. Steam

* **SteamStub:** the Steam EXE's code is encrypted on disk (`.bind` section, entropy 8.0) and decrypted at start -
  static analysis only with the Standalone EXE; the plugin finds everything at runtime (section 8).
* `steam_api64.dll` imports: `SteamAPI_Init`, `SteamAPI_RunCallbacks`, `SteamAPI_RegisterCallResult` ... (old SDK
  without manual dispatch).
* **Overlay (Shift+Tab):** `gameoverlayrenderer64.dll` is injected into the game and draws into the game's own frame -
  under the HTML layer, which is a separate DirectComposition layer above the frame. The callback
  `GameOverlayActivated_t` (id 331) did not arrive in the test; the renderer itself exports `SteamOverlayIsUsingMouse`
  / `SteamOverlayIsUsingKeyboard` (true while the overlay is open) and `BOverlayNeedsPresent`.
* **Solution:** the plugin asks the renderer every frame and hides the HTML layer while the overlay is open; verified
  with real Shift+Tab. Steam's corner notifications give no signal and stay under a shown HTML page.

## 15. Plugin loading (PiBoSo plugin interface)

* The game loads every `plugins\*.dlo` (API `0x3AD`, data version 8) in no fixed order and calls `GetModID()`
  ("mxbikes"), `GetModDataVersion()` (8), `GetInterfaceVersion()` (9), then `Startup(savePath)`; a return value of -1
  unloads the plugin again. `Shutdown()` at exit. All other plugin functions are optional.
* The game calls plugins only while riding - in the menus no plugin code runs. MXB-UI therefore calls other plugins'
  settings callbacks itself, on the game thread, once per frame.
* **Solution:** MXB-UI is a loader (`mxb_htmlui.dlo`) plus a replaceable core; the loader holds the settings interface
  for other plugins (`MXBUI_GetApi`, `mxbui_plugin_api.h`), so registrations survive updates in the running game. A
  plugin that registered a callback is kept loaded (protection against being unloaded with a callback).

## 16. WebView2 as the drawing layer

* WebView2 in visual-hosting mode on a DirectComposition layer above the game window: the game's OpenGL frame is not
  touched, transparent parts of the page show the game.
* **2-second start:** with the virtual host `mxbui.local` every page load waited about 2 s before the first file
  (name lookup of `.local` names); `mxbui.example` loads in 64 ms. Measured in the game log (`page timing`).
* While nothing is shown (riding), the WebView is frozen (`TrySuspend`) - about 0.03 ms per frame for the plugin.

## 17. Fonts

* `.fnt` format: section 9 "Graphics and fonts". The atlases are bitmaps (main: 80-pixel glyph cells, 224 glyphs);
  scaled they look blurry.
* **Solution:** `tools\fnt2otf.py` traces every glyph (potrace) into a vector font (`.otf`) with the original advance
  widths and line box; the page uses it as a normal font (sharp at every size), the atlas stays as fallback.
  Compared side by side with the bitmap rendering: identical positions.

## 18. Test environment findings

* **Without a monitor** OpenGL is only software 1.1 ("GDI Generic") and the game does not start; a virtual monitor
  (Virtual Display Driver) gives it the GPU again.
* **Real key presses** (DirectInput, Ctrl+V, Shift+Tab, Esc) only reach the active session: the disconnected desktop
  session is attached to the console for tests (`test\Console-Session.ps1`).
* On Windows 11 `cmd.exe` opens in Windows Terminal, which takes the foreground (keys then go there) - test commands
  run through `conhost --headless`.
* Screen captures of the real frame (incl. engine overlays): `wintool screen` (section 13).

## 19. Windows compatibility mode

* Reported by a player (thomas4f, 05.12.2026): with `mxbikes.exe` in "Windows 7" compatibility mode (set by another
  plugin; later confirmed: the Holeshot launcher) the HTML interface did not appear. Reproduced: `AppCompatFlags\Layers` = `~ WIN7RTM` -> WebView2's
  composition controller fails with `0x8007139f` (invalid state); the game keeps its own UI.
* Windows passes the mode to child processes through `__COMPAT_LAYER`; removing it from the plugin's environment
  before WebView2 starts is not enough - the version shim also acts inside the game process, where WebView2 checks
  for visual hosting. Faking Windows functions inside the game would be a hack, so it is not done.
* **Solution:** the plugin does not pass the mode on, logs `CAUSE: Windows compatibility mode ...` with the fix (turn it
  off in the file properties of `mxbikes.exe`), and the installer warns when the mode is set (HKCU and HKLM).
* **In the game:** the player sees it in the main menu, once per start, in the game's own error box `idd_error`
  (`main.mnu`: title `ID_TEXT`, line `ID_MESSAGE`, button `id_close`). The game shows its errors the same way
  (Standalone `FUN_1400aaaa0`): API `0x102` create with a `{handle, callback}` slot, `0x108` + `0x110` set the texts,
  `0x104` show exclusive. The game calls dialog callbacks through its own slot table (`FUN_1400f2510` searches it by
  handle), so a callback of the plugin is never called; the plugin watches the box itself: Esc, Enter or a click while
  the game marks "Close" as hovered (item `+0x44`) - acted on when the key is released, otherwise the same Esc also
  reaches the main menu behind it ("Exit?") - then API `0x105` hides it. Verified with real key presses.

## 20. Alt+Tab in borderless mode

* Reported by a player (thomas4f, 05.12.2026): borderless window, Alt+Tab away and back - the HTML interface was gone
  from the screen, but visible in the Alt+Tab preview. The preview is drawn by the desktop compositor (DWM), so the
  layer itself was still there; only the picture on screen came without it.
* Likely cause: for a window covering the whole screen Windows may show the game's frame directly ("fullscreen
  optimization" / independent flip) and skip composition - the layer, a DirectComposition visual on the game window,
  then does not appear. Not reproducible on the virtual test monitor (it has no direct flip): two Alt+Tab rounds in
  borderless 1920x1080 kept the interface.
* **Solution (attempt):** on `WM_ACTIVATEAPP` (game active again) the plugin creates the composition target for the
  game window anew two frames later and sets the layer as its root again, so Windows sees content on top of the game.
  Logged as `Game window activated` / `Layer attached again after activation: 0x00000000 (...)`. Verified on the test
  monitor: no harm, interface stays; whether it fixes the reported case needs a test on real hardware.

## 21. Start and page switches without gaps

* Requirement: with the HTML interface on, the classic menu must never pop up; at most a
  loading notice; no stutter, nothing shown too late.
* **How it was measured:** a recorder for what the screen really shows (`test\dupcap.exe`, DXGI Desktop
  Duplication - the composed picture including the HTML layer), every presented frame with its time, plus an
  automatic check of every frame (`test\frame-check.py`) and a per-frame time log of the plugin (`spike:` lines).
* **Found:** at game start and on every switch from the game's UI to the HTML the layer was put on the screen in the
  same frame in which the game stopped drawing its menu; the page then needed 60-140 ms (several frames) to draw the
  new state - visible as 2 frames with bike but no menu. A WebView that has not rendered for a while needs about
  100 ms for its first picture. The classic menu itself did not flash at start (the page was ready before the main
  menu), but it would have on a slow PC after 6 s, and after a theme switch or page reload it did.
* **Solution:** numbered states and a "painted" answer from the page (only when templates and fonts are complete);
  until then the WebView renders off screen and the game keeps its menu (or, while held, draws nothing of the menu);
  during the splash the page already renders off screen. Result at game start: 47-78 ms from main menu to layer, at
  most 1 frame without menu, never the classic menu; on a simulated slow PC (page 4 s late) the line
  `MXB-UI loading...` in the game's font instead of the classic menu; menu page switches (Settings, Exit) without
  empty frames.
* **Not the plugin:** single black or half-drawn game frames on the test machine appear just as often with the
  classic UI (7 in 15 s each) - the virtual test monitor; the "Race" button takes about 30 s on the test machine with
  the classic UI as well (the game's own work).
* **Also from the review:** page reload after a failed freeze left an empty page; a failed freeze was retried every
  frame; WebView2 crashes were not handled (now reload/rebuild); centred texts lost their position on the next
  unchanged update; the on-screen keyboard stayed open after its field was gone; a password field could be shown
  through `mx-text`; a list marquee kept animating after the list was gone; one odd structure check switched HTML off
  for the whole session (now 3 checks, 1 s apart); the compatibility-mode notice was lost after a core reload.

## 22. Menu sounds

The `.wav` samples in `ui.pkz` (`ui_button_over`, `ui_button_click`, `ui_checkbox`, `ui_button_radiobox`, `ui_tab`,
`ui_pullswitch`, `ui_slider`) are stored encrypted (no RIFF header, a different key stream per file) - they are not
decrypted or extracted. Instead the game plays them itself:

* The `.mnu` parser stores sample *names* (`sample1` = mouse over, `sample2` = click, `sample` for pull / slider).
* The UI keeps a table of loaded samples, 100 pointers (Standalone `DAT_14057a790`), entries of 0x4c bytes: name at
  +0, OpenAL buffer +0x40, source +0x44, references +0x48.
* `FUN_1401f9160(int* idx, const char* name)` finds the name (or loads `ui\<name>` from the pkz) -> index 1..100.
* `FUN_1401f9380(int idx)` stops the other UI samples, sets the UI volume and plays it (OpenAL `alSourcePlay` through
  the pointer at `0x140585748`). The button handler `FUN_1401f95e0` calls it with the indices at +0xf4 (over) / +0xf8
  (click) of its item data.
* Signatures `ui_snd_load` / `ui_snd_play` in `sigs.h` (unique in Standalone and Steam). The page sends
  `sound	<file name>` (`web/sound.js`), the plugin resolves the index once per name and plays it in the game frame.

## 23. Menu camera and sun (scene module)

* **Camera:** the profile reader stores `home_cameradistance` with `LEA R11,[global]` / `LEA R9,["home_cameradistance"]`
  (`FUN_1400e78d0`, save `FUN_1400eaf70`). In memory: `home_cameramode` (int), then 5 floats `distance, anglex,
  angley, shiftx, shifty` (Standalone 0x4caa14, set 2 `home_camera2*` 0x4caa40; Steam 0x4cac64 / 0x4cac90). `sigs.h`
  finds the global for each key string (all LEA pairs must agree). Set 0 = main menu and viewer, set 1 = bike selection.
* **Sun:** `FUN_14023fc10` averages the switched-on directional lights of a table of 100 entries (0x3c bytes: +0 on
  (float != 0), +4 type (0 = directional), +0x18 direction[3], +0x24 colour[3]; Standalone 0x5814c0..0x582c48); objects
  get a copy at +0x270 / +0x27c, `glLightfv(GL_LIGHT0, GL_POSITION/GL_DIFFUSE)` reads that copy. The sun = first
  directional entry (Steam: exe+0x581718). Writing direction/colour there moves light and shadows of the 3D menus.
  Signature `lights` (`LEA RDX,[table+0x18]` / `LEA R8,[end]` in `FUN_14023fc10`).
* Values from the old UI (handoff 0.6.294): height 30..89 degrees (the menu shadow map covers ~1 m), only the 5 orbit
  values may move - a changed projection breaks sun and shadows.

## 24. Camera model of the menu camera sets

The smart camera needs, per camera set, where the game's orbit puts the eye: `eye = C + (sx + a)*right + (sy + b)*up -
(dist + c)*forward`, view angle `-ax + axOff`, elevation `ay + ayOff` (handoff 01 section 5). It is learnt from still
views (glcap measures eye / direction from the modelview). Measured on a test PC (Steam, 2026-12-06, 8 views
each): set 0 `C = (-0.038, 0.876, 0.350)`, a = b = c = 0, axOff -90, ayOff 0. The old UI had learnt set 1 over
many sessions: `C = (0.001, 0.871, 0.350)`, a = -1.000 (1 m to the side), b, c ~ 0 - the same centre as set 0, so both
sets orbit the same point and set 1 is shifted by 1 m. These are the built-in starting values (the rig is the game's,
the same for every player); every player's sessions refine them. A fresh model from a single view put the camera into
the void on the first part focus.
