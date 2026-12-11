# MXB-UI – AI Brief

**Rundown, structure and everything your AI assistant needs to know to build (or harden) a plugin like this.**
Paste this page into your AI's context together with the Developer Guide. Everything below was verified against the
real game (MX Bikes Standalone beta21g and the Steam build) unless marked *[analysis]*.

---

## 1. Mission and non-negotiable principles

Goal: replace the complete in-game UI of MX Bikes (PiBoSo engine, OpenGL, x64) with an HTML/CSS/JS interface that
behaves exactly like the original, looks like the original by default, and can be fully re-themed.

1. **The game stays the source of truth.** HTML only displays the state the game has and reports user input back.
   Never keep UI state in HTML that contradicts the game; after every action wait for the next state.
2. **Trigger the same code path as the original input.** Use the engine API and post the same dialog events the native
   UI posts (e.g. button release = event 9). No synthetic mouse clicks, no screen coordinates.
3. **No hard-coded addresses or command numbers.** Find everything by byte signatures at runtime; derive version
   differences (Steam shifts UI command numbers by +2) from code anchors. If anything does not match: stay passive.
4. **Prefer native over wrong.** Unknown page, failed structure check, missing signature -> the game shows its own UI.
5. **Restore everything on shutdown** (patched call sites) and never log secrets (input fields may hold passwords/chat).

---

## 2. Architecture

```
mxbikes.exe ──loads──> plugins\mxb_htmlui.dlo   (x64 DLL, PiBoSo plugin interface)
  frame loop:  input -> [UI input]* -> game update -> 3D -> [UI draw]* -> swap      (* = the two hooked CALLs)
  dlo: reads dialogs/items from game memory -> JSON "state" -> WebView2 (transparent overlay, DirectComposition)
       receives "act\t<dialog>\t<item>\t<action>\t<value>" from JS -> engine API + post_event like the original
  web: https://mxbui.example/ = plugins\mxb_htmlui_data\web\  (index.html, app.js, widgets.js, uiglobal.js, fonts.js, themes\)
```

Since 0.9 the dlo is split: `mxb_htmlui.dlo` is a small loader (other plugins' registrations, update/reload), the work
is done by `plugins\mxb_htmlui_data\mxbui_core.dll` (or a signed update in `%LOCALAPPDATA%\MXBikesHtmlUI\versions\`).
For a first rebuild one DLL is fine; the split is described in the Developer Guide, section 15.

Plugin interface exports: `GetModID()` -> "mxbikes", `GetModDataVersion()` -> 8, `GetInterfaceVersion()` -> 9,
`int Startup(char* savePath)` (return 0 = load, -1 = don't), `void Shutdown()`. Telemetry callbacks are not needed.
Skip everything when the command line contains `-dedicated`.

---

## 3. Build plan (in this order)

1. **DLL skeleton** with the exports above, a log file in `%LOCALAPPDATA%`, an INI next to the plugin.
2. **Signature scanner** over `.text` of the running exe (wildcards `??`), each pattern must match exactly once.
   Resolve RIP-relative globals (`target = instr + len + disp32`). Collect notes; if a required one fails, stay passive.
3. **Hook**: find the unique `E8 rel32` calls to `ui_input` and `ui_draw` (must be in the same frame function, input
   before draw, < 0x100 bytes apart). Allocate a trampoline within ±2 GB, verify original bytes, patch the rel32,
   restore on `Shutdown`.
4. **WebView2** in visual-hosting mode (CompositionController + DirectComposition) over the game window, transparent
   default background, virtual host `mxbui.example` -> web folder, DevTools only on demand. Subclass the game window to
   forward mouse messages (`SendMouseInput`); forward Esc/Enter/arrows/Tab/Backspace to JS.
5. **Read state** every frame in the draw hook: dialog stack -> dialogs -> 100 item slots -> per-type data; build JSON,
   send only when changed (`PostWebMessageAsJson`).
6. **Execute commands** in the input hook (queue max ~32 per frame): validate like the original (dialog visible + not
   blocked, item exists + visible + enabled), then engine API + `post_event`.
7. **Draw hook in HTML mode**: send msg 5 (per-frame) to all visible dialogs, draw only items the game must draw itself
   (3D views, runtime textures), skip everything the HTML shows. Classic mode: call the original.
8. **HTML side**: render every dialog from a template (`<mx-TYPE item="NAME">` placeholders, 1600x900 units), one widget
   per item type, actions -> `postMessage`. Strings come from the game's loaded string table.
9. **Converter** (`.mnu` -> HTML templates) and a pixel-perfect "original" theme; verify with side-by-side captures.

---

## 4. Signatures (core)

Byte patterns from the reference implementation (`src\sigs.h`, both builds). `??` = wildcard.

| Name | Pattern | What you read from it |
|---|---|---|
| `ui_input` (FUN_1402006e0) | `41 54 41 55 41 56 48 83 EC 20 01 0D ?? ?? ?? ?? 44 8B E9 E8 ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 45 33 F6 4C 89 35 ?? ?? ?? ?? 4C 89 35 ?? ?? ?? ?? 48 85 C0 74 ?? 8B 08 E8 ?? ?? ?? ?? 44 39 B0 ?? ?? ?? ??` | ui_time = rel(+0x0A,2,6), guide item = rel(+0x18,3,7), dialog `blocked` offset = imm32 @+0x3F |
| `ui_draw` (FUN_140200a90) | `48 83 EC 38 8B 15 ?? ?? ?? ?? 48 89 5C 24 40 48 89 6C 24 48 48 89 74 24 50 33 ED 48 89 7C 24 30 4C 89 6C 24 20 48 8D 35 ?? ?? ?? ?? 8B FD 85 D2` | stack count = rel(+0x04,2,6), stack = rel(+0x25,3,7) |
| `dlg_from_handle` (FUN_1401f9e90) | `8B C1 C1 F9 0C C1 F8 14 44 0F B6 C1 0F B6 C0 85 C0 74 ?? 84 C9 74 ?? FF C8 4C 8D 0D ?? ?? ?? ?? 41 8D 48 FF 49 8B 04 C1 48 8B 84 C8 ?? ?? ?? ??` | menus = rel(+0x19,3,7), dialogs offset = imm32 @+0x2C |
| `post_event` (FUN_1401f9ed0) | `48 89 5C 24 08 57 48 83 EC 20 4D 8B D9 41 8B D8 8B F9 E8 ?? ?? ?? ?? 4C 8B D0 83 B8 ?? ?? ?? ?? 00 74` | in_dispatch = imm32 @+0x1C; callback offset = `48 8B 80 imm32 48 85 C0` within 0x90 bytes; its CALL must target dlg_from_handle |
| `page_ctx` | `8B 05 ?? ?? ?? ?? FF C8 48 63 D0 48 8D 05 ?? ?? ?? ?? 48 69 D2 ?? ?? ?? ?? 48 03 D0 83 7A 04 00` | page count, page context, context size |
| `page_names` | `4C 8D 3D ?? ?? ?? ?? 0F 1F 40 00 BA 2F 00 00 00 48 8B CD E8` | page name table (entries 0x28 bytes) |
| `api` (engine dispatcher) | `48 8B C4 89 48 08 48 89 50 10 4C 89 40 18 4C 89 48 20 53 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ?? ?? ?? ?? 0F 29 70 ?? 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 ?? ?? ?? ?? 81 F9` | `api(cmd, ...)` variadic |
| `draw_item` | `40 53 48 83 EC 20 83 79 3C 00 48 8B D9 74 0B B8 01 00 00 00 48 83 C4 20 5B C3 83 C8 FF 48 3B 1D ?? ?? ?? ?? B9 FF 00 00 FF 0F 44 C1 89 05` | draws one item (used for self-drawn items) |
| `pointer_flag`, `tooltip_flag` | see `src\sigs.h` | suppress the native pointer and tooltip in HTML mode |
| `key_callback` | see `src\sigs.h` | game keyboard callback |
| `lang_list`, `lang_idx`, `str_table` | see `src\sigs.h` | game string table (0x838-byte entries: used flag, id[0x32], text[0x800]) |
| `input_query`, `key_state`, `fill_rect`, `poly_draw`, `text_draw` | see `src\sigs.h` | engine command numbers for input values and 2D drawing |

**UI command shift:** UI command numbers differ per build (Steam = standalone + 2). Derive the delta from two anchors in
code (the `LEA` of the strings `"main_menu"` / `"ID_PROFILES"` followed by the API call) and verify at startup by a
read-only self-test (`0x108` "find item by name" must return the handle you compute yourself).

---

## 5. Data model (offsets: Standalone beta21g = Steam)

* **Handles:** dialog = `(file+1)<<20 | (dialog+1)<<12`; item = dialog handle `| (index+1)`.
* **Dialog stack:** count (max 20) + entries of 0x14 bytes `{handle, visible, exclusive, modal, param}`.
* **Dialog:** `+0x08 name`, `+0x40 Item*[100]`, in_dispatch, event queue, `callback` and `blocked` offsets from signatures.
* **Item:** `+0x00 handle`, `+0x04 name[52]`, `+0x38 type`, `+0x3C hidden`, `+0x40 disabled`, `+0x44 hover`,
  `+0x48 tooltip textid[32]`, `+0x68 guide textid[32]`, `+0x88 type data*`, `+0x90 self-drawn flag`.
* **Types:** 1 button, 2 tab, 3 spin, 4 slider, 5 checkbox, 6 radio, 7 editbox, 8 list, 9 pull (dropdown), 10 text,
  11 bitmap, 12 darkbox. Per-type field offsets: `src\items.h` (`Json`, `ListJson`, `PullJson`, `Act`).
* **Rects** are floats **x1, x2, y1, y2** (not x1,y1,x2,y2!), normalized 0..1 on a 16:9 stage.
* **Colors** are **0xAABBGGRR** (OpenGL byte order). The `.mnu` writes `color A B G R`. Not ARGB.
* **Text block** (fonts): `+0x00 font file[0x40]`, `+0x44 size` (fraction of stage height), `+0x48/+0x4C pos`, `+0x54 align` (0 left, 1 right, 2 center).
* **Validate every type once on real data** (rects in 0..1, counters sane, pointers readable via `VirtualQuery`);
  a failing type keeps its dialogs native.

## 6. Events and actions

Dialog callback: `int cb(int dialog, int msg, int value, const char* itemName)`, return 1 = handled.
Messages: 1 created, 2 destroyed, 3 shown, 4 hidden, 5 per frame, 6 Esc, 7 Enter, 9 button click, 10 tab, 0xB spin,
0xC slider, 0xD checkbox, 0xE radio, 0xF list (0 click, 1 double click), 0x10 sort header, 0x11 input field
(1 Enter, 2 Esc, 3 typing, 4 focus lost), 0x12 dropdown, 0x13 draw self, 0x14 guide.

| Action | Do exactly this (standalone numbers, add the build delta) |
|---|---|
| button click | `post_event(item, 9, 0)` |
| tab select | `api(0x10D, itemHandle, 1)` (sends 10/1 to old, 10/0 to new tab) |
| spin dec/inc | `post_event(item, 0xB, 0 / 1)` |
| slider set | `api(0x12D, itemHandle, step)` (sets and posts 0xC/0); not when readonly |
| checkbox set | `api(0x10D, itemHandle, v)` + `post_event(item, 0xD, v)` |
| radio select | `api(0x10D, itemHandle, 1)` + `post_event(item, 0xE, 0)` |
| input field | `api(0x110, itemHandle, text_cp1252)` + `post_event(item, 0x11, 1 Enter / 2 Esc / 3 typing / 4 blur)` – Enter always submits, also multi-line (chat); blur must NOT submit |
| list select / double | `api(0x122, itemHandle, rowIndex)` + `post_event(item, 0xF, 0)` (+ `0xF, 1`) |
| list sort | `post_event(item, 0x10, column)` – the game sorts itself |
| dropdown pick | `api(0x129, itemHandle, entryText)` + set selection + `post_event(item, 0x12, index)` |
| Esc / Enter | call the dialog callbacks from top to bottom with msg 6 / 7 until one returns 1 |

Strings from HTML are UTF-8; the game uses Windows-1252.

## 7. Rendering rules of the engine (measured, needed for pixel-perfect themes)

* Test only in a **16:9 window**. In non-16:9 windows the engine scales text by 3/4 – false findings.
* Every element edge is **rounded to whole pixels** independently (x1 and x2 rounded separately).
* Slider `.mnu` block: **sprite1 = knob** (`slider_box`, size = `size`), **sprite2 = track** (`slider`). No tick marks.
* Spin `text-pos` counts from the element's left edge (arrow squares already included in the value).
* Inner parts (arrows, opener, checkbox box) are squares of the element height laid out in sequence; `spin.type` 0 =
  both arrows left, otherwise split.
* Disabled: button = drawn at brightness 0.5; spin = only the text at ~1/3 opacity; slider = unchanged.
* List scrollbar: fixed small knob (`sb.knob`, 20x20), hidden completely when all rows fit (the game's `inactive`
  flag does NOT mean that).
* Dropdown list: starts under the value field (not under the ▼), uses the game font of the pull's text block, ▼ shows
  its active sprite while open, background semi-transparent (`pullbackcolor` alpha 200).
* 2D commands: fill `x1,y1,x2,y2,color` (doubles), frame (cmd 0xF0) 1 px inclusive of x2/y2, quad = 4 points {x,y,z},
  text = font, x, y, size, color, string, align. Self-drawn content can lie far outside the item rect – draw in stage
  coordinates.
* `ui.ui`: ratio 16:9; pointer sprite 36x36 units, tip at the mouse, shadow offset (0.003 W, 0.003/ratio H); tooltip
  (light yellow `#ffffe1`, black text/border, font `data`) appears after 1 s on the same item, 40.5 units below the
  pointer, flips above / shifts left at the screen edges; guide box (dark red `#3c0a0a`, white border/text) next to the
  item's center towards the screen center with a 32x18 corner arrow.
* Fonts are bitmap atlases from `.fnt` files (`main`, `chat`, `data`): glyph quad = full font size height.

## 8. Self-drawn items (key indicators, gear graph, input display, tire wear …)

Items with `+0x90` set are drawn by the game via msg 0x13. To mirror them, swap the game's **API pointer variable**
(found by scanning writable data for the dispatcher address) to a pass-through spy **only for the duration of one
`draw_item` call**, record fill/frame/quad/text commands and input reads, restore immediately. Only 2D commands or input
reads -> render in HTML; anything else (3D) -> keep native and cut a hole in the HTML.

## 9. Pitfalls we hit (save yourself the time)

* Steam exe is SteamStub-encrypted on disk: check signatures against a **runtime memory dump**, not the file.
* `rect` order x1,x2,y1,y2; colors ABGR; slider sprite1/sprite2 swapped vs. intuition; UI command numbers shift per build.
* A disconnected RDP session clamps the window size to the last client's resolution; WebView2 only repaints after input
  there; DirectInput gets no synthetic keys. PrintWindow cannot capture GL – read the back buffer (`glReadPixels`).
  WebView2 `CapturePreview` is the only truthful capture of the HTML layer (composites lose semi-transparency).
* Windows PowerShell 5.1: UTF-8 without BOM is read as ANSI; `StandardInput.WriteLine` sends a BOM.
* Don't swallow the game's mouse completely: when the pointer is not over an HTML element, forward it to the game
  (camera drag in the main menu).
* Never log input-field contents; `state.json` dumps only in developer mode.

## 10. Test method

1. Signature check offline against the standalone exe and a Steam memory dump.
2. Scripted live runs: start the game, click through pages via item centers reported by the HTML (self-test mode),
   capture HTML (WebView2 capture) and game frame (`glReadPixels`).
3. **Pixel comparison in the same game state:** capture HTML, switch the plugin to classic mode, capture the native
   frame, switch back; diff with ±1 px tolerance; zoom into differences; fix rules, not pixels.
4. Multiplayer only on your own LAN server.

## 11. Hardening checklist

Signatures not addresses · verify original bytes · restore on shutdown · validate every pointer and counter · accept
only a fixed command list from JS · check the message source (only `https://mxbui.example/`) · sandbox third-party
content (iframes without `allow-same-origin`) · never log secrets · fall back to native UI on any mismatch · re-run the
signature check and a comparison pass after every game update.

## 12. Reference implementation layout

```
src\htmlui.cpp   plugin entry, hooks, WebView2, state/command loop, self-drawn capture
src\items.h      per-type JSON + actions (all offsets)        src\sigs.h  signature scan
web\             index.html, app.js (bridge), widgets.js (templates/widgets), uiglobal.js (pointer/tooltip/guide),
                 fonts.js (bitmap fonts), i18n.js, base.css, themes\<name>\ (theme.css, ui.html, dialogs\*.html, theme.json)
tools\mnu2html.py   .mnu/ui.ui -> HTML templates (1:1)      tools\Build-Themes.ps1, fixes-<theme>.json
tools\Convert-MxbUiAssets.ps1 + tga2png.exe   game sprites/fonts -> PNG/JSON at install time (never redistribute them)
test\            Live-Explore.ps1, Run-FullPass.ps1, Compare-Shots.ps1, offline_check, memscan
```
