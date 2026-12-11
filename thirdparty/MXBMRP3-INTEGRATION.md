# MXBMRP3 settings in the game's Settings (MX Bikes HTML-UI) – proof of concept

A demo of how MXBMRP3 could put its settings into the game's own Settings: MX Bikes HTML-UI adds a page **Plugins**
there. A dropdown chooses the plugin, its pages are listed on the left and its settings on the right. Everything is
drawn with the game's controls in the active theme and works with mouse, keyboard and gamepad. Not a fork for release:
it is MXBMRP3 unchanged plus the patch below, made only to show the idea.

* Patch: `mxbmrp3-mxbui-settings.patch` (base: thomas4f/mxbmrp3 `67b6eb2`, 7 files, about +500 lines, no line of the
  existing logic changed). `mxbmrp3-local-mingw-build.patch` only concerns our test build (MinGW instead of MSVC).
* Interface: `vendor/mxbui/mxbui_plugin_api.h` – plain C, header only, no link dependency. Without HTML-UI
  `MXBUI_Load()` returns NULL and nothing changes.

## How it works

| File | What it does |
|---|---|
| `core/mxbui_bridge.{h,cpp}` | `start()` after `HudManager::initialize()`, `stop()` in `handleShutdown()`: register, set the event callback, publish |
| `hud/settings_hud_render.cpp` | 2 lines: `renderActiveTab` notes where the tab's own click regions and strings begin and end |
| `hud/settings_hud.h` | the declarations below |
| `hud/settings_mxbui.cpp` | `mxbuiCapture` / `mxbuiDescribe` / `mxbuiHandle` |

**No setting is described by hand.** `mxbuiCapture(tab)` rebuilds the tab off-screen with `rebuildRenderData()`,
exactly as the menu would draw it. It then reads back the tab's strings and click regions, grouped into lines:

* `<` value `>` with two regions: a **toggle** if the value is On/Off and both arrows do the same; a **choice** if the
  region carries a `CycleControl` with `nameOf`, using the real option names; otherwise a **stepper** (< >).
* A dropdown region: a **choice**, with its names taken from the cycle descriptor.
* Any other region becomes a **button**. Strings without a region become **headings** (strong font) or **notes**.
* Tab list (with the Global/Profile groups and tooltips), profiles (`ProfileManager`) and "Reset <tab>" come from the
  existing registry.

**The player's actions** come back as events (`set`, `step`, `press`, `page`, `profile`, `action`).
`mxbuiHandle` re-captures the tab and dispatches a copy of the matching click region through `dispatchRegion()`:
the same path as a mouse click in MXBMRP3's own menu. Every rule, side effect, profile override and auto-save
therefore behaves identically. Tested in the game: "Visible" on the Rumble tab, clicked in the Plugins page, was
saved by MXBMRP3 itself as `[RumbleHud:Practice] visible=1`.

Events arrive through a callback on the game thread, once per HTML-UI frame. This also happens in the menus, where
the game calls no plugin callbacks.

**Floating window (live editing while riding).** HTML-UI can show the same settings as a small window over the
running game (key F8 or "Plugin settings" in the pause menu), so a HUD can be tuned while watching it. The bridge
handles the `preview` event: while the window is open, MXBMRP3's own menu steps aside and comes back afterwards if it
was open. Tested in the game: the window over the cockpit view, "Auto-save" toggled twice through it, MXBMRP3's own
menu not shown meanwhile.

Note for the native integration: `SettingsHud` declares its own `m_bVisible`, while the drawing reads
`BaseHud::m_bVisible`, which stays `true`. A hidden menu is invisible only because its quads are empty. The capture
therefore drops the quads and strings it built while the menu was hidden. Otherwise they would be drawn over the game.
## Version badge (Ctrl+V)

HTML-UI extends the game's version badge (Ctrl+V, bottom right) to `<game version> - <plugins> - MXB-UI x.y.z`,
e.g. `beta21g - MXBMRP3 1.36.1.1 - MXB-UI 0.9.3`. A plugin gets there in one of three ways - whichever it already
has, nothing is declared twice:

1. **Register()** for the settings (this demo): the name and version passed there (`"MXBMRP3"`,
   `PluginConstants::PLUGIN_VERSION`). HTML-UI notes which module registered, so the plugin is listed once.
2. **One line without settings:** `MXBUI_PLUGIN_INFO("My Plugin", "1.2.0", "Me");` (mxbui_plugin_api.h) exports
   `MXBUI_PluginInfoData`, which HTML-UI looks for in every loaded `.dlo`.
3. **Automatically:** the Windows version resource of the `.dlo` (ProductName + ProductVersion) - MXBMRP3's own
   `mxbmrp3.rc` would already provide it in the official MSVC build, even without this integration.

Plugins without any of these are left out of the badge.

## What a native integration would do better

The generic capture shows that it works. A built-in version would describe the settings directly, through
`SettingsLayoutContext`. Each `add*Control` already knows its label, value, options, range and tooltip; it could
emit a description item next to its quads, with no reading back from the screen. Not covered by the capture yet:

* **Text inputs** (rider names, stream chat channel): shown as a button.
* **Hotkey capture**: MXBMRP3 waits for the key through its own input; the API has a `key` item type for this.
* **Table rows** (Widgets/Decks columns): cells become separate items labelled by the row.
* **Sliders:** only their arrows are shown. Icon/colour grids in dropdowns show names only.

The API also supports `number` items with min/max/step and slider, `color` with palette, `key`, `text` and `link`.
A native integration could use them directly.

## Files and folders

HTML-UI follows MXBMRP3's layout: shipped files in `plugins\<name>_data\`, the player's settings in
`<save path>\<name>\`. The header has `MXBUI_DataDir` / `MXBUI_UserDir` for this. MXBMRP3 keeps
`mxbmrp3_data` and `Documents\PiBoSo\MX Bikes\mxbmrp3\mxbmrp3_settings.ini` unchanged.

Full API reference: MX Bikes HTML-UI documentation, page "For Developers: Plugin API" (https://dmkrtz.github.io/mxb-ui/plugins.html).
