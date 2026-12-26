# MXB-UI – For Developers: Plugin API

Put your plugin's settings into the game's own Settings: with MXB-UI installed, players find them under
**Settings > Plugins**, and while riding they can open them as a **floating window** over the running game and tune a
HUD live. Everything is drawn with the game's controls in the theme the player uses, and it works with mouse, keyboard
and gamepad. You add one header file and describe your settings as JSON; MXB-UI draws them and tells you what the
player did.

Naming: the product is **MXB-UI**; in the game it calls itself **MXB-UI** (version badge, update page).
Interface version 3 (`MXBUI_API_VERSION`; version 1 since MXB-UI 0.9.0, version 2 adds `ShowWindow`, version 3 (MXB-UI 1.1.11) the
**interface switch**: hide / show everything MXB-UI draws); `MXBUI_PLUGIN_INFO` and the version badge since 0.9.3.

![Settings > Plugins with a plugin's settings](img/plugins-all-controls.png)

*Settings > Plugins (theme mxbui-original): plugin dropdown, the plugin's pages on the left, its settings on the right,
profiles at the top, the plugin's own buttons and status at the bottom. Every control type the interface knows is on
this page.*

## What you get

* **No UI code.** You describe your settings; MXB-UI draws them in the game's look, in every theme, also themes
  made later by players (dark theme below).
* **The game's controls.** Check boxes, arrows, dropdowns, sliders, input fields, key bindings and buttons, with
  tooltips. Navigation by mouse, keyboard and gamepad comes for free.
* **Live editing while riding.** The floating window shows your pages and settings over the game (profiles, footer
  buttons and status stay on the Plugins page); every change reaches your plugin at once, so the player sees your HUD
  change.
* **Optional for everyone.** Without MXB-UI your plugin behaves exactly as before - there is no link dependency.
* **You stay the owner.** Your plugin keeps its values, its file, its defaults, presets and rules. MXB-UI never
  stores or guesses your settings.

![The same page in the dark theme](img/plugins-all-controls-dark.png)

## How it works

```
your plugin (.dlo)                    mxb_htmlui.dlo                       the page (HTML)
------------------                    --------------                       ---------------
MXBUI_Load() ---------------------->  MXBUI_GetApi()
Register("myplugin", ...) --------->  plugin list ------------------------> dropdown "Plugin"
Publish(json) --------------------->  description ------------------------> pages + rows
OnEvent(h, json)  <----------------   events  <---------------------------- the player clicks
   apply, save, Publish(json) ----->  new description ------------------->  updated rows
```

* Your plugin and MXB-UI are both loaded into the game process. `MXBUI_Load()` finds MXB-UI (and loads it from
  `plugins\` if the game has not yet - plugins load in any order).
* Events come by **callback on the game thread**, once per frame, **also in the menus** - the game calls plugins only
  while riding, so this is the way to react on the Settings page.
* After applying an event you call `Publish()` with your new state; the page updates in the next frame.

## Three ways to use it

1. **Additionally (recommended).** Keep your own settings menu and also offer the settings here. Players without
   MXB-UI notice nothing; with it they can use either - both change the same values. Publish after changes made in
   your own menu, so the page stays current.
2. **Preferred.** If `MXBUI_Load()` succeeds, hide or shorten your own menu (e.g. a hint "Settings > Plugins");
   without MXB-UI your menu is there as before.
3. **Exclusively.** Ship no menu of your own and require MXB-UI for changes. Say so in your readme; without
   MXB-UI your plugin runs with its saved or default settings.

## Quick start (C)

Get the header: `mxbui_plugin_api.h` in the SDK download [mxb-ui-sdk.zip](download/mxb-ui-sdk.zip) (plain C, header
only). The complete example `mxbui_example.c` there (and its build, `mxbui_example.dlo`) shows every control type, three pages, profiles, footer
buttons, a status line and its own INI file.

```c
#include "mxbui_plugin_api.h"

static const MXBUI_Api* ui;
static int h;

static void OnEvent(int handle, const char* ev, void* user) {
    /* ev, e.g. {"type":"set","id":"scale","value":1.25} - apply it to your settings, save if you like */
    ApplyEvent(ev);
    ui->Publish(handle, DescribeSettings());       /* the new state */
}

__declspec(dllexport) int Startup(char* savePath) {
    LoadSettings(savePath);
    if ((ui = MXBUI_Load()) != NULL && (h = ui->Register("myplugin", "My Plugin", "1.0", "Me")) > 0) {
        ui->SetCallback(h, OnEvent, NULL);
        ui->Publish(h, DescribeSettings());
    }
    return 0;                                      /* not -1: -1 tells the game to unload your plugin */
}

__declspec(dllexport) void Shutdown(void) {
    if (ui) ui->Unregister(h);
}
```

`ApplyEvent`, `DescribeSettings` and `LoadSettings` stand for your own code. Your existing plugin already has the
game's exports; a new plugin needs the complete skeleton below.

### Minimal complete plugin (C++)

Everything the game and MXB-UI need for a plugin that only has settings (tested: built with MSVC-style C++ from this
page alone, it appears under Settings > Plugins and receives and saves its settings):

```cpp
#include <string>
#include "mxbui_plugin_api.h"

static const MXBUI_Api* g_ui = nullptr;
static int g_h = 0;
static char g_dir[MAX_PATH];                      // <save path>\myplugin\  - your settings live here

static std::string Describe() { /* build your JSON (see "The description") */ return "{\"pages\":[]}"; }
static void OnEvent(int h, const char* ev, void*) {
    try { /* apply ev (see "Events"), save if you like */ } catch (...) {}   // never let an exception leave
    g_ui->Publish(h, Describe().c_str());                                    // always publish the new state
}

extern "C" {
// MX Bikes plugin interface - the game checks these three
__declspec(dllexport) char* GetModID() { static char id[] = "mxbikes"; return id; }
__declspec(dllexport) int GetModDataVersion() { return 8; }
__declspec(dllexport) int GetInterfaceVersion() { return 9; }
// savePath: the player's save folder (e.g. Documents\PiBoSo\MX Bikes\), with or without a trailing backslash
__declspec(dllexport) int Startup(char* savePath) {
    MXBUI_UserDir(savePath, "myplugin", g_dir, sizeof g_dir);       // creates the folder; load your settings from it
    if ((g_ui = MXBUI_Load()) != nullptr && (g_h = g_ui->Register("myplugin", "My Plugin", "1.0.0", "Me")) > 0) {
        g_ui->SetCallback(g_h, OnEvent, nullptr);
        g_ui->Publish(g_h, Describe().c_str());
    }
    return 0;                                     // decide this before Register: -1 would make the game unload you
}
__declspec(dllexport) void Shutdown() {
    if (g_ui && g_h > 0) g_ui->Unregister(g_h);  // there is no "close" event when the game exits - save here too
}
}
```

* All other plugin functions of the game (`RunInit`, `RunTelemetry`, `Draw` ...) are optional - export only what you use.
* `GetModID` returns `char*` in the game's interface (hence the static array). 8 and 9 are the data and interface
  versions of the current MX Bikes (beta21).
* In C++ every export needs `extern "C"`, otherwise the names are mangled and the game does not find them.
* The callback must be a plain function (a free function, a static member or a lambda without captures); no C++
  exception may leave it - it runs inside MXB-UI's frame.
* The name for `MXBUI_UserDir` / `MXBUI_DataDir` is your folder name - use your id (MXBMRP3 uses `mxbmrp3`). The
  file name inside is your choice (`settings.ini`, `<name>_settings.ini` ...). The buffers must hold `MAX_PATH`
  characters (the helpers return NULL for less than 16).
* Build it as a 64-bit DLL and name it `<something>.dlo`; with MinGW link statically
  (`-static -static-libgcc -static-libstdc++`) so it needs no extra DLLs.

A minimal description - one page with a check box and a dropdown:

```json
{
  "pages": [ { "id": "general", "label": "General" } ],
  "page": "general",
  "items": [
    { "type": "heading", "label": "Display" },
    { "type": "toggle", "id": "show", "label": "Show widget", "value": true },
    { "type": "choice", "id": "mode", "label": "Mode", "value": 1, "options": ["Off", "Compact", "Full"] }
  ]
}
```

The example plugin's page as players see it (theme original):

![The example plugin](img/plugins-example.png)

## Functions

| Function | Purpose |
|---|---|
| `MXBUI_Load()` | finds MXB-UI in the game process (loads it from `plugins\` if needed); NULL = not installed / older than `MXBUI_API_MIN_VERSION` (2). It asks for the version of your header: use only what `api->version` allows (`>= 3`, `>= 4`, `>= 5`) |
| `Register(id, name, version, author)` | id `[a-z0-9_-]{1,32}`, unique; returns a handle > 0, or 0 for an invalid id. Name, version and author (UTF-8, cut to 64/32/64 bytes; empty name = id) appear in the dropdown and the version badge. The same id again returns the same handle and updates name/version/author |
| `Publish(h, json)` | your current description; replaces the previous one. Must be smaller than 2 MiB (a larger one is ignored, the previous stays). Unchanged JSON costs nothing |
| `SetCallback(h, fn, user)` | events by callback on the game thread (max. 64 per frame); you may call `Publish` inside |
| `Poll(h, buf, size)` | alternative to the callback (e.g. from your own thread): next event, 0 = none, -n = buffer too small (n bytes needed including the terminating 0; the event stays) |
| `IsShown(h)` | 1 while the page or the floating window shows your plugin - build expensive descriptions only then |
| `Unregister(h)` | in `Shutdown` |
| `ShowWindow(h, page)` | API 2 - check `api->version >= 2` first (an older MXB-UI has a shorter table): asks MXB-UI to open its plugin window on your plugin at that page id (`""` = your first page), e.g. a first-start setup page. It opens in the main menu once nothing else is in front (the welcome dialog, an update question); a second request before that replaces the first. Returns 1 if taken. Use it rarely - first start or a setting that must be chosen, never to advertise (MXB TrackTalk asks once, on a new installation) |
| `GetUiHidden()` | API 3 - check `api->version >= 3` first: 1 while MXB-UI's interface is hidden (the player's key Ctrl+Shift+I, or a plugin). Cheap, any thread - ask every frame if you like - see "The interface switch" |
| `SetUiHidden(h, hidden)` | API 3: hides (1) / shows (0) the whole interface; `h` = your handle (named in the event) or 0; returns the state afterwards. Nothing (and no event) when it is already so |
| `ToggleUiHidden(h)` | API 3: toggles it like the player's key; returns the new state |
| `AddUiListener(fn, user)` / `RemoveUiListener(fn, user)` | API 3: `fn(hidden, by, user)` is called on the game thread whenever the interface is hidden / shown - no `Register` needed; up to 16 listeners; returns 1 if taken |
| `OpenWindow(h, page)` | API 4 - check `api->version >= 4` first: opens MXB-UI's plugin window **now** on your plugin at that page id (`""` = your first page) - also while riding, in the replay and with the interface hidden, where `ShowWindow` opens nothing. Returns 1 if taken, 0 if refused (see "Plugin window from your plugin") |
| `CloseWindow(h)` | API 4: closes the window if it shows your plugin; 1 = asked, 0 = nothing done |
| `GetWindowState(h, &state)` | API 4: is the window open, docked or floating, whose page it shows, and since loader 9 (MXB-UI 1.2.30) its rectangle `x`, `y`, `w`, `h` in pixels of the game picture (`w` = 0: not known) - draw an own preview beside the window, MXB-UI draws above your overlay (`MXBUI_WindowState`, set `size` first). Cheap, any thread |
| `GetInputCapture()` | API 4: `MXBUI_CAPTURE_KEYS` / `MXBUI_CAPTURE_PAD` bits - MXB-UI has the keyboard / the controller for its own interface right now (chat line, plugin window, quick chat ...); ignore your own keys / pad meanwhile. Cheap, any thread - ask every frame |
| `GetSettingsKey(name, size)` | API 4: the key that opens the plugin window as the player set it (default F8): returns its Windows key code (0 = none) and writes its name into `name` - for hints instead of a fixed "F8" |
| `SetMenuButton(h, id, tooltip, iconPath, on)` | API 5 - check `api->version >= 5` first (loader 8): a button of your plugin in the bar at the top right of the main menu, next to the music, reports and gear tiles. `id` `[a-z0-9_-]{1,32}`, `tooltip` up to 96 bytes (`NULL` removes the button), `iconPath` = line-art SVG path data in a 32 x 32 box (drawn as a 2.2 stroke with round ends, no fill, in the bar's colour, like MXB-UI's own icons - draw shapes as outlines inside 4..28; commands `MmLlHhVvCcSsQqTtAaZz`, up to 1024 bytes, `NULL` = a dot), `on` = shown pressed (a switch). Up to 4 per plugin. A press arrives as the event `{"type":"button","id":"<id>"}`; the button changes nothing by itself. Main menu only, HTML layer on - keep your own way to the function as well. Returns 1 / 0 |
| `SetSceneFocus(h, on, x, y, z, radius, height)` | API 5: the menu camera swings in on something in the 3D menu scene (`x` `y` `z` = its middle, world metres; the bike stands at the origin), circles it slowly (dragging, the wheel or the right stick turn and zoom by hand) and everything nearer and farther is blurred (depth of field), like the smart camera on the helmet. `radius` = how far it reaches to the sides, `height` = up and down from the middle (metres; 0 = like the radius): the camera takes the distance at which all of it fits with a margin, in the middle of the free part of the picture - beside the menu and beside the plugin window while that is open (`OpenWindow`). Call it every frame if something changes, the camera follows softly. `on` = 0, `Unregister` or leaving the screen glides the camera back. Needs the camera module for the camera move. One plugin at a time. Returns 1 / 0 |
| `MXBUI_PLUGIN_INFO(name, version, author)` | macro: name/version for the version badge without `Register()` - see "Version badge" |
| `MXBUI_DataDir(name, ...)` | `<folder of your .dlo>\<name>_data\` - see "Files and folders" |
| `MXBUI_UserDir(savePath, name, ...)` | `<save path>\<name>\` (created) - see "Files and folders" |
| `MXBUI_UPDATE_INFO(json)` | macro: exports `MXBUI_UpdateInfo` so MXB-UI's update window checks and installs your plugin's signed updates (your own ECDSA P-256 key; only the files you list); optional export `MXBUI_UpdateApplied(version)`; optional `hotFiles`; the first key is pinned per id. Step by step: "Updates through MXB-UI" below. Format in `mxbui_plugin_api.h`, details in the Technical Reference, section 15. Give a `preview` address to offer a Preview channel: the player picks Stable or Preview for all plugins (Settings > Interface > Updates) or for yours alone (Plugin Updates, MXB-UI 1.1.3); without one your plugin shows "Stable only" |

All functions may be called from any thread (they lock internally); your callback always runs on the game thread.
MXB-UI can replace its own core while the game runs (updates); your handle, callback and last description stay
valid - the page asks for nothing new, you do not notice it. A module that set a callback stays loaded until the
game exits (protection against being unloaded with a callback registered).

## Updates through MXB-UI (step by step)

Your plugin can be updated from MXB-UI's update window (one window for MXB-UI and every plugin; the player ticks what to install).
You need no MXB-UI release for it: the plugin describes its own update source.
Short version for authors: [PLUGIN-UPDATES-FOR-AUTHORS.md](https://github.com/dmkrtz/mxb-ui/blob/main/documentation/PLUGIN-UPDATES-FOR-AUTHORS.md).

### The easy way: no GitHub, no key, no code

You publish on your own website, a site builder page, a file host - anywhere that serves a file at a **fixed https address** - and
MXB-UI's update window still offers your update. No signing key is needed; nothing has to be built into your plugin.

1. **Open the update tool** (<https://dmkrtz.github.io/mxb-ui/update-tool.html>; everything runs in your browser, nothing is uploaded).
   Enter your plugin's id, name and the files your update may replace (`myplugin.dlo`, `myplugin_data`, and the `.update` file itself),
   and where the description will lie. Pick your update ZIP: the tool calculates its SHA-256 and size and writes
   * `myplugin.update` - the small text file that goes **next to `myplugin.dlo`** in the game's `plugins` folder (ship it with your
     plugin; no code in the plugin is needed - MXB-UI reads it), and
   * the **description** of this version (`myplugin-update.json`): version, file, SHA-256, size, notes.
2. **Upload two files**: the ZIP and the description. The description must stay at the same address for every release (you replace its
   content); the ZIP's address goes into the description's `"file"` - a bare name (next to the description) or a whole `https://` address
   (the ZIP may lie somewhere else, e.g. a direct-download link). A host that gives every upload a new address is fine for the ZIP, not for
   the description.
3. **Every release**: build the ZIP (with the new `myplugin.update`, whose `version` is the new one), run the tool again, upload both.

MXB-UI then offers it like any other update. What the player sees: **"Not signed: My Plugin (source: example.com)"** in the question
and a "not signed" mark next to the plugin. Because nothing signs it, the player's trust rests on the web address:
MXB-UI remembers the host it saw **first** for your plugin id and refuses a different one later ("update source changed - update
blocked"), the SHA-256 in the description must match the ZIP, and only the names in `files` are ever written (never `mxb_htmlui*`, never
the files of MXB TrackTalk, MXB Runtime Fixes or MXB FPV Drone). Keep the host (Stable and Preview on the same one) and keep your account on it safe:
whoever can change the files there can send your players a new version.

**Restart or not.** Replacing a plugin file that the game has loaded (your `.dlo`) is done by moving the old one aside; the new one is
used from the next game start and MXB-UI tells the player. Say `"restart":true` in the description if this version needs the restart
anyway. A plugin **with code** can take over its new files while the game runs: list them in `hotFiles` and export
`MXBUI_UpdateApplied(version)` (0 = taken over, 1 = restart needed) - see step 4 below. A `.update` file alone cannot do that.

### Signed updates (recommended when you can)

A signature proves that the update comes from the holder of your key, wherever it is hosted - so a hacked web space cannot send harm.
Add `"key"` (128 hex digits) to the `.update` file (or to `MXBUI_UPDATE_INFO`) and let the update tool sign the description: it puts the
signature into the description itself as the last member `"sig"` - no `.sig` file to upload. The tool makes a key pair for you in the browser
(save the private key file; you need it for every release, and you cannot recover it). The first key MXB-UI sees for your id is
pinned. The classic way with `tools\Sign-PluginUpdate.ps1` and a separate `.sig` file stays supported.

What exactly is signed: the description as written, **without** the last member. The last member must be `,"sig":"<base64 of the 64-byte
r|s ECDSA P-256 / SHA-256 signature>"` right before the closing brace; the signed bytes are the text up to (not including) that comma,
followed by `}`. (Details: Technical Reference, section 15.)

### With code (`MXBUI_UpdateInfo`), step by step

1. **Key pair (once).** `tools\Sign-PluginUpdate.ps1 -NewKey myplugin-signing.key` creates an ECDSA P-256 key pair: the private
   key lies in the file (keep it secret, not in a repository), the script prints the 128 hex digits of the public key.
2. **Export.** Add to your plugin (C/C++, `mxbui_plugin_api.h`):
   ```c
   MXBUI_UPDATE_INFO("{\"id\":\"myplugin\",\"name\":\"My Plugin\",\"version\":\"1.2.0\","
                     "\"stable\":\"https://github.com/me/myplugin/releases/download/updates/myplugin-update.json\","
                     "\"key\":\"<128 hex digits>\","
                     "\"files\":[\"myplugin.dlo\",\"myplugin_data\"],\"hotFiles\":[\"myplugin_data/core.dll\"]}");
   ```
   `id` `[a-z0-9_-]{1,32}` (the id of `Register`), `version` the running x.y.z (keep it equal to your build), `stable` (and optional
   `preview`, a second channel the player can choose) https addresses of your `update.json`, `key` for a signed plugin (leave it out and the plugin is unsigned: see above), `files` the names in
   the plugins folder the ZIP may write (a name, or a folder with everything in it; max. 16), `hotFiles` optional (see below).
3. **Release.** ZIP with the entries of `files` at its top level (`myplugin.dlo`, `myplugin_data\...`), then
   `tools\Sign-PluginUpdate.ps1 -Zip myplugin-1.2.1.zip -Version 1.2.1 -Key myplugin-signing.key -Notes "Fixed X`nNew Y" -Name myplugin-update`
   writes `myplugin-update.json` (+ `.sig`). Upload ZIP, json and sig together (a GitHub release is fine); the ZIP is loaded
   from the folder of the json. MXB-UI checks the signature, the SHA-256 and the size, and writes only names from `files`.
4. **Restart or not.** A loaded `.dlo` is moved aside and the new one is used from the next game start (the player is told);
   `"restart":true` in the json also asks for it. Files in `hotFiles` that your plugin reloads itself: a replaced `.dlo` listed there
   asks for no restart; do the reload in the optional export `int MXBUI_UpdateApplied(const char* version)` (0 = taken over,
   1 = restart needed). Files in folders are always replaced in place (a loaded one is moved aside); `hotFiles` only decides
   whether a loaded `.dlo` needs the restart.
5. **Key pinning.** MXB-UI keeps the first `key` it sees for your id (settings.ini `update_key_<id>`; an unsigned plugin: `update_host_<id>`, the host). A different key (or host) later is
   refused ("signing key changed - update blocked"), so keep your private key. A deliberate change: the player deletes that line.

## Adding it to an existing plugin (step by step)

Typical case: a C++ plugin (MSVC) with its own settings menu and settings file - like MXBMRP3. Nothing of the
existing menu has to change.

1. **Header.** Copy `mxbui_plugin_api.h` into your project (e.g. `vendor/mxbui/`). It needs only `windows.h`; no
   library to link. It compiles as C and C++ without warnings.
2. **A small bridge file** (`mxbui_bridge.cpp`) with three functions:
   * `start()` - at the end of your `Startup()`, after your settings are loaded: `MXBUI_Load()`, `Register()`,
     `SetCallback()`, `Publish()`. If `MXBUI_Load()` returns NULL, do nothing - your plugin runs as before.
   * `stop()` - first thing in `Shutdown()`: `Unregister()`.
   * `onEvent(h, json, user)` - the callback (game thread): parse the small JSON (a few string searches are enough,
     see `mxbui_example.c`), apply it **through the same functions your own menu calls** (so every rule, side effect
     and save stays the same), then `Publish()` the new state.
3. **Describe your settings.** Build the JSON from your settings data: one `page` per tab of your menu, one item per
   control (`toggle` for on/off, `choice` with `options` for lists, `number` with `min`/`max`/`step` for values,
   `key` for hotkeys, `text` for names, `color` for colours, `button` for actions). Use the same `id` your settings
   file uses, so mapping events back is a lookup. Big plugins send only the shown page (`page` + `items`, `page`
   event) and check `IsShown()` before building.
4. **Keep it current.** Call `Publish()` after every change from elsewhere too (your own menu, hotkeys, profile
   switch). An unchanged JSON is ignored, so publishing generously is cheap.
5. **Profiles / presets** (optional): `profiles` with your list and the active index; the `profile` event switches.
   `actions` for "Reset page", "Copy to profile" and the like.
6. **Floating window** (HUD plugins): on `preview` `on:true` show the HUD of that page even if switched off and
   hide your own menu; on `on:false` restore both.
7. **Version badge:** nothing to do - the name and version from `Register()` are used.
8. **Test:** with MXB-UI (Settings > Plugins, F8 while riding) and once without `mxb_htmlui.dlo` in `plugins\`.

C++ notes: the header's functions are `static inline`; the function pointers in `MXBUI_Api` are plain C calls.
Strings are UTF-8. The JSON you publish is copied immediately - a temporary `std::string` is fine. Do not call
`Register()` before your own settings are loaded (the first `Publish()` should already show real values).

Two complete examples: `mxbui_example.c` in the SDK download (`mxb-ui-sdk.zip`) (every control type, profiles, own INI file)
and the MXBMRP3 case study below (an existing large plugin, connected without describing settings by hand).

## What players see with a controller

Your settings need no extra work for gamepad players: they move with the D-pad, change values with left/right,
A presses / opens dropdowns, **A on a `text` field opens an on-screen keyboard** (QWERTY/QWERTZ), LB/RB switch pages
of the game's Settings, B goes back. Xbox and PlayStation pads both work. Keep labels short - they are read from a
couch.

## The description

```json
{
  "pages":    [ { "id": "general", "label": "General", "group": "Basics", "items": [ ... ] } ],
  "page":     "general",
  "items":    [ ... ],
  "profiles": { "label": "Profile", "list": ["Practice", "Race"], "active": 0 },
  "actions":  [ { "id": "reset_page", "label": "Reset page" }, { "id": "copy", "label": "Copy to other profile" } ],
  "status":   "Saved to settings.ini"
}
```

* `pages` - your pages, listed on the left; `group` puts a heading above a set of pages (like "GLOBAL" / "PROFILE").
  A page with `"menu": 1` is about the menus only: it is left out of the plugin window on the track (since 1.0.101; a plugin whose
  pages are all marked so, or whose description has `"menu": 1`, is not listed there at all).
  A page may carry its `items` directly (small plugins), or ...
* `page` + `items` - ... you send only the items of the page that is shown (big plugins): you get a `page` event
  when the player opens another page and publish its items then.
* `profiles` - optional preset/profile chooser at the top (e.g. per session type); you get a `profile` event.
* `actions` - optional buttons at the bottom (at most 5, each 200-420 units wide as its label needs; what does not fit
  is left out); you get an `action` event.
* `status` - optional line at the bottom right, e.g. where and when you saved.

## Translations

MXB-UI speaks **eight languages**: English, Deutsch (`de`), Español (`es`), Suomi (`fi`), Français (`fr`), Italiano (`it`),
Português (`pt`) and Русский (`ru`). The player picks one in Settings > Interface > Language; "Auto" follows the game's language.
**Every plugin translates its own texts** - MXB-UI only knows its own and a few common words ("General", "On", "Off",
"Reset page" ...). You write English in your description; **the English text is the key** of its translation. English needs no
file: a text without a translation is shown as you wrote it, so a plugin works in every language from the first day.

### How your plugin takes over the player's language

MXB-UI tells every plugin the language it is showing - you do not have to read the game's or Windows' language yourself:

1. When the page is built (and again after it was reloaded, or when the player switches the language) MXB-UI sends the event
   `{"type":"lang","code":"de"}` to your plugin (callback or `Poll()`). `code` is the two-letter code from the list above; it is
   not sent for English. Use it if your own code needs to know the language (e.g. text you draw yourself in a game overlay).
2. MXB-UI looks for your translation of that language - in your files (way 1: MXB-UI reads them for you) or in your next
   description (way 2: you answer the event). English players cost nothing, no event is sent.
3. Everything you publish is then shown translated: you keep publishing English; MXB-UI replaces the texts when it draws them.

Two ways to bring your translations - use one:

1. **Language files** (no code): put `lang\<code>.json` into your data folder. MXB-UI reads the file of its interface language by
   itself when the event above is due. It looks next to the module that registered: `<folder>\lang\`,
   `plugins\<module name>_data\lang\` and `plugins\<module name>\lang\`. UTF-8, at most 512 KB, a flat JSON object.
2. **In your description**: answer the event by adding `lang` to your next description, once:

```json
{
  "pages": [ { "id": "general", "label": "General", "items": [ { "type": "toggle", "id": "ghost", "label": "Show ghost rider" } ] } ],
  "lang": { "de": { "Show ghost rider": "Geisterfahrer zeigen", "Saved to {0}": "Gespeichert in {0}" } }
}
```

   Use this when your plugin is a single file (build the translations into it - MXB Runtime Fixes does) or does not run from its
   data folder (MXB TrackTalk reads its `lang\<code>.json` itself and sends it this way).

### The `lang/<code>.json` format

One file per language, named with the language code: `de.json`, `es.json`, `fi.json`, `fr.json`, `it.json`, `pt.json`, `ru.json`.
A flat object, **the English text is the key** (exactly as it appears in your description, same spaces and punctuation), the value
the translation:

```json
{
  "Show ghost rider": "Geisterfahrer zeigen",
  "Saved to {0}": "Gespeichert in {0}",
  "Volume:": "Lautstärke:"
}
```

* `{0}`, `{1}` are placeholders for values your plugin puts into a text. Keep every placeholder of the key in the translation
  (the order may change). The key `"Saved to {0}"` also matches `"Saved to settings.ini"`, and the parts in braces are
  translated themselves when they are known texts. Use placeholders instead of one key per value.
* Short texts, like all game menus: a translation should be about as long as the English text.
* Names (your plugin's name, key names like `F8`, file names, versions) stay as they are.
* Use the words riders of that language know from the game's menus ("Settings" = the game's settings, "lap", "rider", "track").
  MXB-UI's own packs (`web/lang/<code>.json`) are a good reference for common words: a text MXB-UI knows itself keeps MXB-UI's
  translation, so one word reads the same on every page.
* Start from your English texts: copy them as keys with an empty or English value, translate, and test by switching the
  language in Settings > Interface. Untranslated keys simply stay English.
* The same format is used by MXB-UI, MXB TrackTalk and MXB Runtime Fixes. How MXB-UI's own packs are made and checked
  (`node tools/i18n.js check`, quality rules for translators): [TRANSLATING.md](https://github.com/dmkrtz/mxb-ui/blob/main/tools/i18n/TRANSLATING.md).
  Plugin authors can reuse its rules and, for a quick completeness check of their own files, compare the key lists of
  `de.json` ... `ru.json` with the English texts of their description.

### Rules

* Languages: `de`, `fr`, `es`, `it`, `pt`, `ru`, `fi` (the ones MXB-UI has; another code is ignored, English needs none). A language
  or a text you leave out stays English. When MXB-UI gets a new language, the same files named with the new code work without a
  change to your plugin.
* Everything a player reads is looked up: labels, headings, notes, tooltips, the options of a choice, button texts, page and group
  names, `status`. Not looked up: what the player typed (text fields) and list cells.
* A label with a colon at its end (`"Volume:"`) finds the key without it.
* `"[page] Talking"` translates a page name apart from the same word elsewhere ("Talking" as a status).
* A text MXB-UI knows itself keeps MXB-UI's translation (one word reads the same on every page); yours fill in the rest.
* Since MXB-UI 1.1.0; older versions ignore the files, the event and the field.

## Controls

All items have `type`, most an `id` (stable, unique in your plugin) and a `label`. Optional on every item:
`tooltip` (shown after one second), `enabled: false` (greyed out, no events), `modified: true` (marked with `*` -
the value differs from your default). Unknown types are left out, so newer plugins work with older MXB-UI.

| Type | Fields | Shown as | Event |
|---|---|---|---|
| `heading` | `label` | section heading | - |
| `note` | `text` | grey text, wrapped | - |
| `toggle` | `value` (bool) | check box | `set`, value true/false |
| `choice` | `value` (index), `options`, `style:"arrows"` | arrows (2 options or style arrows), else a dropdown | `set`, value = index |
| `number` | `value`, `min`, `max`, `step`, `text`, `slider` | slider + value text (`slider:true`), else arrows | slider: `set` (value = `min + n * step`, a JSON number - one event per new position while dragged); arrows: `step` ±1 |
| `stepper` | `text` | arrows around your text - you decide the steps | `step`, dir 1 / -1 |
| `text` | `value`, `maxlen` | input field (Enter or leaving it sends) | `set`, value = text |
| `color` | `value` ("#rrggbb"), `palette` | swatch + hex field, or a dropdown of the palette | `set`, value = "#rrggbb" |
| `key` | `text`, optional `vk`, `pad` | button; click, then the player presses a key or a controller button (Esc cancels). `vk` (Windows key code) / `pad` (`a b x y lb rb up down left right view menu`) show the key / Xbox / PlayStation icon instead of `text` | `bind`, `key` + `vk`; a controller button: `"key":"Pad A","vk":0,"pad":"a","padbit":4096` (XInput bit; a plugin that only takes keys ignores events with `padbit`) |
| `meter` | `value` (0..100), `mark`, `on`, `text` | a live level as a bar, display only; `mark` = a threshold line, `on` = fill in green (e.g. "would send"); publish it again as often as it changes (30 times a second is fine) | - |
| `button` | `label`, `confirm`, `inline` | button, as wide as its text; with `confirm` (a text, e.g. "reset everything") a second click is needed; empty = none. `inline: true`: in the same row as the button before it (while it fits), e.g. Previous / Play / Next | `press` |
| `link` | `text` | button with the address - open it yourself | `press` |

## Events

One JSON object per event, compact (`JSON.stringify`: no spaces, keys in the order shown below, numbers as JSON numbers,
`true`/`false`, strings JSON-escaped - `\"`, `\\`, control characters as `\uXXXX`, other characters as UTF-8).
Look values up by key (`"id":` can also appear inside a text value, so search for the field that follows the
`"type"` you expect, or use a small JSON parser):

```json
{"type":"open","page":"general"}              your plugin was chosen / the page or window opened
{"type":"close"}                              the page or window was left, or another plugin chosen - a good moment to save
{"type":"page","page":"radar"}                another page of yours was opened
{"type":"set","id":"mode","value":2}          toggle, choice, number (slider), text, color
{"type":"step","id":"freeze","dir":1}         stepper, number without slider
{"type":"press","id":"reset"}                 button, link
{"type":"bind","id":"key","key":"F5","vk":116}  key binding
{"type":"bind","id":"key","key":"Pad A","vk":0,"pad":"a","padbit":4096}  controller button (XInput bit)
{"type":"ui","hidden":true,"by":"key"}        API 3: the interface was hidden / shown (sent to EVERY registered plugin)
{"type":"window","on":true,"side":false,"plugin":"myplugin","page":"radar"}   API 4: MXB-UI's plugin window opened / closed / shows another page (sent to EVERY registered plugin)
{"type":"menubar","on":true,"menu":true}   API 5: sent to a plugin with a menu button when the main menu's bar appears / disappears (a pop-up in front, another menu) - and once when the button is set. "menu": the main menu is the current screen, also under a pop-up
{"type":"button","id":"focus"}   API 5: the player pressed your button in the main menu's top bar (SetMenuButton)
{"type":"profile","index":1}                  profile chooser
{"type":"action","id":"reset_page","page":"general"}  footer button
{"type":"preview","on":true,"page":"radar"}   floating window shows this page (below)
```

On `open` MXB-UI sends your last description again by itself; you only need to publish if you send pages lazily
(`page` + `items` for the page named in `open`/`page`). `open.page` is `""` when you have no pages yet. Order:
opening the floating window sends `open`, then `preview on`; closing sends `preview off`, then `close`; switching to
another plugin sends `preview off` + `close` to the old one and `open` + `preview on` to the new one.

## The interface switch (hide MXB-UI)

Some plugins need the game alone: a drone or free camera, a photo mode, a replay editor. MXB-UI has one global switch for that.
**Hidden** is a "clean interface": no menu of MXB-UI **and none of the game's own** (main menu, pit box, pause menu, replay bar, the
riding HUD with its map and messages), no chat, no notices, no floating window - only the picture of the game itself. What other
plugins draw into the HUD stays (their own drawing, and the status cards they ask MXB-UI to draw, e.g. MXB TrackTalk's). On the track and
in the replay every key still reaches the game (the replay keys work; Esc still opens the - invisible - pause menu); in the other
menus keys and clicks are ignored until the interface is shown again.

* **The player's key.** **Ctrl+Shift+I** (I for interface) hides and shows it, wherever the player is: menus, track, replay.
  It is the player's to change: *Settings > Interface > Hide interface key* (any F-key, or Ctrl + a key, also with Alt / Shift;
  it is refused when it is F10, one of MXB-UI's other keys, or the binding of another plugin on the Plugins page). Stored in the
  player's `settings.ini` as `ui_key`; the installation's default is `ui_key=` in `htmlui.ini`. The game binds **I** to the instant replay and
  reads it whatever modifiers are held, so while the chord's modifiers (Ctrl+Shift) are held MXB-UI keeps the chord's key away from the game
  (a chord without modifiers, e.g. a plain F-key, is not held back).
* **Your plugin.** `api->GetUiHidden()` tells the state, `api->SetUiHidden(h, 1)` / `(h, 0)` / `api->ToggleUiHidden(h)` set it.
  The state is **not saved**: every game start begins with the interface shown. Whoever hides it should show it again -
  the player's key always works as well, so nobody is locked out.
* **Notification.** Every change - by the key or by a plugin - reaches you in one of three ways, as you like:
  `AddUiListener(fn, user)` - a callback `fn(hidden, by, user)` on the game thread, **without `Register`** (the right way for a plugin
  without settings: it gets no entry in the Plugins page); the event `{"type":"ui","hidden":true,"by":"key"}` that every
  **registered** plugin gets through its callback or `Poll` (ignore event types you do not know); or `GetUiHidden()` once per frame.
  `by` is `"key"` (the player), the id of the plugin that asked, or `""`.

```c
static const MXBUI_Api* ui;
static void OnUi(int hidden, const char* by, void* user) { HudVisible(!hidden); }   // follow the interface (game thread)
int Startup(char* savePath) {
    if ((ui = MXBUI_Load()) != NULL && ui->version >= 3) ui->AddUiListener(OnUi, NULL);   // no Register, no settings page
    return 0;
}
void Shutdown(void) { if (ui && ui->version >= 3) ui->RemoveUiListener(OnUi, NULL); }
void StartFlight(void) { if (ui && ui->version >= 3) ui->SetUiHidden(0, 1); }   // the drone view: the game alone (0 = no handle)
void EndFlight(void)   { if (ui && ui->version >= 3) ui->SetUiHidden(0, 0); }
```

Rules: check `api->version >= 3` (an older MXB-UI has a shorter table; `MXBUI_Load()` still returns it for version 2 and up).
The status cards of plugins that draw through MXB-UI (`MXBUI_PluginHud`, e.g. MXB TrackTalk) stay, like every plugin's own HUD
(MXBMRP3, your own drawing): follow the event or `GetUiHidden()` if your HUD should hide with the interface (a drone view usually does). MXB-UI's
floating plugin window (F8) still opens while the interface is hidden. The switch needs the loader of MXB-UI 1.1.11 (it is part of
the update; it is used from the next game start after the update).

## Plugin window (live editing while riding, also in the menus)

HUD plugins draw only on the track, so there the settings open as a small window over the running game: key `F8`
(players can change it: `plugins_key` in `htmlui.ini`) or "Plugin settings" under the pause menu. It shows a plugin
dropdown, your pages (tabs, or a dropdown for many pages) and your rows (no profile chooser, footer buttons or status). The
window is the same in the menus and while riding: it docks to the right edge or floats (Dock / Undock; moved by its title,
resized at its corner). While riding the rest of the interface is hidden. The game keeps running and gets all input except where the
mouse is over the window. Every change reaches your plugin at once - your HUD updates while the player watches.

![Pause menu with the button "Plugin settings"](img/pause-menu-button.png)

![The floating window](img/floating-window.png)

![The floating window in the game, over the cockpit view](img/floating-window-ingame.png)

*In the game (test machine, small window): MXBMRP3's settings over the track.*

The event `preview` (`on`, `page`) tells you which page the window shows. Use it to show the HUD that page configures
even if the player has switched it off, and to hide your own settings menu while the window is open - then hide or
restore again with `"on":false`.

## Plugin window from your plugin, input capture, settings key (API 4)

Needs MXB-UI 1.2.20 or newer - check `api->version >= 4` before you call any of these (an older MXB-UI has a shorter table; `MXBUI_Load()`
returns it for version 2 and up). They are for plugins that have their own menu or controls on the track - a drone, a camera, a HUD with a quick menu.

**Open your settings from your own menu.** `api->OpenWindow(h, "page")` opens the plugin window on your plugin at once, riding or not:
`ShowWindow` (API 2) waits for the main menu and does nothing on the track. Use it for an entry the player chose ("Advanced settings" in your quick
menu), never unasked. It returns 1 when the request was taken - the window follows within a frame or two (watch the event `window` or `GetWindowState`) - and
0 when refused: an unknown handle, a page id that is not `[A-Za-z0-9_-]{1,64}`, or MXB-UI's HTML layer is off (the player's F9 mode switch) or not ready yet.
If the window is already open on another plugin or page it switches to yours (`preview off` + `close` for the old plugin, `open` + `preview on` for you,
the same events as when the player chooses). It works on the track and in the replay while the interface is hidden (`SetUiHidden`) - the window is the player's own and stays visible. In the menus it opens the docked side window; with the interface hidden nothing is shown there, so nothing opens (the call still returns 1).
`api->CloseWindow(h)` closes it again - only while it shows **your** plugin; the player closes it as always (key, Esc, Close button).

**Know when it is open.** Every change reaches every registered plugin as the event

```json
{"type":"window","on":true,"side":false,"plugin":"myplugin","page":"radar"}
```

`on` = the window is open, `side` = docked (menus) instead of free over the picture, `plugin` / `page` = whose page it shows (`""` when it is closed, or when it shows
MXB-UI's own pages; MXB-UI waits up to 0.4 s for the answer, so an opening normally brings one complete event, a change of plugin or page one more). Without `Register` ask `GetWindowState(h, &s)` once per frame (`s.size = sizeof s` first;
`s.open`, `s.side`, `s.mine` = it shows the plugin of `h`, `s.plugin`, `s.page`). The event `preview` of API 1 stays what it was: *your* page is shown in the window.

**Hand the input over.** On the track MXB-UI takes keyboard and controller for its own interface in several moments: a chat line is being typed,
the plugin window is open (also while a key is being bound), the quick chat menu or the player view is open, a report is being written. A plugin
with its own keys, pad buttons or menu must stand back meanwhile. `api->GetInputCapture()` returns the bits `MXBUI_CAPTURE_KEYS` and
`MXBUI_CAPTURE_PAD`, 0 = free. It is valid on the track and in the replay (in the menus MXB-UI always has the input and the game does not call plugins).
Ask every frame; do not open a menu of yours while a bit is set, and ignore your keys while it is. (`MXBUI_KeysBusy`, the keyboard-only
export of older versions, stays as it was.)

**Name the key.** `api->GetSettingsKey(name, size)` returns the Windows key code of the key that opens the plugin window - the player's `plugins_key` in
`htmlui.ini`, default `F8` - and writes its name (`"F8"`, `"G"`; `""` when none) into `name`. `0` = no key (`plugins_key=off`): the pause menu entry
"Plugin settings" remains. Use it for hints ("Press F8 for more settings") instead of a fixed key.

```c
static const MXBUI_Api* ui; static int uiH;
static int WindowOpen(void) {                               // e.g. to dim your own HUD while the settings are open
    MXBUI_WindowState s; s.size = sizeof s;
    return ui && ui->version >= 4 && ui->GetWindowState(uiH, &s) && s.open;
}
static void MenuFrame(void) {                               // every frame while your own quick menu is open
    if (ui && ui->version >= 4 && ui->GetInputCapture()) { CloseMyMenu(); return; }   // the player is typing / using MXB-UI's window
    if (AdvancedSettingsChosen()) {
        if (ui && ui->version >= 4) ui->OpenWindow(uiH, "advanced");
        else if (ui) ShowHint("Pause menu > Plugin settings");                       // API 3: no way to open it on the track
        else ShowHint("Advanced settings need MXB-UI");
    }
}
static void ShowKeyHint(void) {                             // "Press F8 for more settings"
    char key[16] = "";
    if (ui && ui->version >= 4 && ui->GetSettingsKey(key, sizeof key) && *key) ShowHintF("Press %s for more settings", key);
}
```

## Details and limits

What the page does exactly - useful when something behaves unexpectedly:

* **Always publish after an event.** Toggles send the opposite of the value you published last, arrows of a `choice`
  the next/previous index (wrapping). Without a new `Publish()` a second click sends the same value again.
* **Invalid JSON** is not shown; the page then shows `Invalid description: <error>` as your status line.
* **`page` and `items`:** small plugins put `items` into each page and leave `page` out. The first time, the page
  named in `page` is shown (else your first page); after that the player's choice stays - `page` does not switch it.
  Top-level `items` with a `page` other than the shown one are not displayed; without `page` they belong to every page. Page `label` defaults to `id`;
  `group` headings are shown in capitals whenever the group changes from the previous page (keep a group's pages
  together); clicking a heading opens its first page.
* **Events queue** per plugin, at most 256 (more are dropped) - also for a plugin that neither sets a callback nor polls.
* **`toggle`** sends `true`/`false`. **`choice`** with more than 2 options is a dropdown (no search), 1-2 options or
  `style:"arrows"` are arrows; an out-of-range `value` is shown clamped.
* **`number`:** a slider needs `slider:true`, `max > min` and `step > 0`, else arrows. The slider has at most 1000
  positions (`min + position * step`, so keep `(max - min) / step` <= 1000). With arrows only `step` +1/-1 events come -
  clamp to your range yourself. `text` defaults to the value.
* **`text`:** `maxlen` defaults to 99; `set` comes on Enter and when the field is left (also if unchanged).
* **`color`:** `value` must be `#rrggbb` (else `#000000` is shown). The hex field sends lowercase; a `palette` pick
  sends your palette string as written (palette matching is case-sensitive).
* **`key`:** a keyboard key (no gamepad buttons, no combinations); `key` is a name like `F5`, `Num5`, `Ctrl`, `Space`,
  `A`; `vk` the key code (the Windows virtual key for normal keys). Esc cancels without an event.
* **`button`** with `confirm` (a text): the first click shows "Click again: <confirm>" for 4 s. **`link`**: the button
  shows `text` (or `label`); open the address yourself.
* All texts are shown as text, never as HTML. Tooltips appear after one second.

## Version badge (Ctrl+V)

The game shows its version bottom right when the player presses Ctrl+V. In the HTML menus MXB-UI extends it to
`<game version> - <plugins> - MXB-UI x.y.z`. Your plugin appears there in one of three ways - use what you already
have, nothing is declared twice:

| You have | What appears | Code |
|---|---|---|
| settings via `Register()` | the name and version you pass there; MXB-UI notes your module, so you are listed once | nothing extra |
| no settings | name and version from one line | `MXBUI_PLUGIN_INFO("My Plugin", "1.2.0", "Me");` at file level |
| neither | the Windows version resource of your `.dlo` (ProductName + ProductVersion), if it has one | your `.rc` file |

If ProductVersion is empty, FileVersion is used. Only `.dlo` files directly in `plugins\` count. Plugins without any of
these are left out. While riding the game's own badge (game version only) stays.

![Version badge with MXBMRP3, Settings > Plugins](img/version-badge-mxbmrp3.png)

## Files and folders

Use the layout MXBMRP3 uses, so all plugins look alike:

| Where | What | Helper |
|---|---|---|
| `<game>\plugins\<name>_data\` | what your installation brings: textures, fonts, defaults | `MXBUI_DataDir(name, ...)` |
| `<save path>\<name>\` (`Documents\PiBoSo\MX Bikes\<name>\`) | what the player changes: settings, profiles, logs | `MXBUI_UserDir(savePath, name, ...)` |

The save path is what the game passes to your `Startup()`. It belongs to the Windows user, is writable without admin
rights (the game folder under `C:\Program Files` is not) and survives a reinstall or Steam's file check. MXB-UI itself
keeps `plugins\mxb_htmlui_data\` and `Documents\PiBoSo\MX Bikes\mxb-ui\settings.ini`.

What MXBMRP3 (a plugin with several hundred settings) taught us about storing settings:

* one INI file, one section per area; profiles as override sections that only contain what differs from the base;
* defaults captured once at start - "reset" replays them through the same code that loads the file;
* every value parsed defensively (players edit the file by hand), unknown keys ignored;
* save on `close` / on change (auto-save), not every frame.

## Rules for performance

MXB-UI must not cost the game anything (measured: about 0.03 ms per frame while riding, the HTML layer is frozen
there). Help keep it that way:

* Publish only when something changed - an unchanged JSON is ignored, but building it costs your time.
* Big plugins: send only the items of the shown page (`page` + `items`), and use `IsShown()` to skip building the
  description while nobody looks.
* Do no file I/O in the event callback per event if the player drags a slider - save on `close` or with a short delay.
* Never block in the callback: it runs in the game's frame.

## Testing your integration

* **Without the game:** open the UI editor's runtime with `?plugins-demo` for a demo plugin, or
  `?plugins-file=<url of your JSON>` to see your own description in all themes (read only).
* **In the game:** with `devtools=1` in `htmlui.ini`, MXB-UI writes your last description to
  `%LOCALAPPDATA%\MXBikesHtmlUI\plugin-<id>.json`, and `perf=1` logs what the interface costs per frame.
* **Your plugin must load without MXB-UI:** test once with `mxb_htmlui.dlo` removed.
* `MXBUI_Load()` loads MXB-UI by the relative path `plugins\mxb_htmlui.dlo` if it is not loaded yet - the game's
  working directory is its folder, so this works in the game; in your own test host set the working directory.

## Case study: MXBMRP3

MXBMRP3 by thomas4f is the largest MX Bikes HUD plugin: 33 pages of settings, profiles per session type, its own
in-game menu. As a proof of concept we connected it to this interface **without describing a single setting by hand**:

![MXBMRP3 on the Plugins page](img/plugins-mxbmrp3.png)

![MXBMRP3 on the Plugins page, dark theme](img/plugins-mxbmrp3-dark.png)

How (about 500 added lines, no line of MXBMRP3's logic changed):

* MXBMRP3 draws its menu with one layout helper. A page is rebuilt off-screen exactly as the menu would draw it;
  its texts and click regions are grouped into lines and read back: `<` value `>` with two regions becomes a check
  box (On/Off), a dropdown with the real option names (cycle with names), or arrows; other regions become buttons;
  texts become headings and notes.
* The player's actions dispatch the very same click regions as a mouse click in MXBMRP3's own menu, so every rule,
  side effect, profile override and auto-save behaves identically. Tested in the game: a check box clicked on the
  Plugins page was saved by MXBMRP3 itself, as a profile override.
* Its page list, groups, profiles and "Reset <page>" come from MXBMRP3's tab registry.

A native integration would describe the settings directly where its layout helper creates a control - it already
knows label, value, options, range and tooltip - and could use `number` with min/max/step, `color` with its palette,
`key` for hotkeys and `text` for names.

## Checklist

- [ ] `Startup()` returns 0 or more (never -1 after registering).
- [ ] Your plugin works with and without MXB-UI.
- [ ] Ids stay stable between versions; labels may change (translations).
- [ ] Texts are English in the description; your own translations travel in `lang` (see "Translations").
- [ ] Publish after every change, also after changes from your own menu or hotkeys.
- [ ] Settings in `<save path>\<name>\`, shipped files in `plugins\<name>_data\`.
- [ ] Nothing slow in the callback; big plugins send only the shown page.
- [ ] `preview` handled if your plugin draws a HUD.
- [ ] Events applied through the same code as your own menu (identical rules and saving).
- [ ] Name and version in `Register()` (or `MXBUI_PLUGIN_INFO` / a version resource) - for the version badge.

Everything a plugin needs is on this page and in `mxbui_plugin_api.h`. Background (how the page and the game talk,
performance measurements, updates): Technical Reference (`MXBIKES-HTMLUI-DEVELOPER.md`), sections 13-15, on
https://dmkrtz.github.io/mxb-ui/.
