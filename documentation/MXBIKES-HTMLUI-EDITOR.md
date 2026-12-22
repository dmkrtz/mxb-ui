# MXB-UI - UI Editor user guide

The UI Editor is a browser tool for making themes for MXB-UI without writing code. You edit the menus on
pages recorded from the real game, see the result exactly as the plugin draws it, and export a theme ZIP that you
install in the game.

- Online: **https://dmkrtz.github.io/mxb-ui/editor/**
- Source: `Tools\mxb-ui\editor\` (`index.html`, `editor.js`, `editor.css`, `pkz.js`, `zip.js`), preview bridge
  `Tools\mxb-ui\web\editor-bridge.js`, publishing script `Tools\mxb-ui\tools\Build-Editor.ps1`
- Background reading: [Themes & Attribute Reference](../Tools/mxb-ui/web/themes/README.md) (`web/themes/README.md`)

---

## 1. What it is and what you need

| You need | Notes |
|---|---|
| A current desktop browser | Your work is stored in the browser (IndexedDB). Reading a `ui.pkz` needs `DecompressionStream`, which current Chrome, Edge and Firefox have. |
| Nothing else | The original game graphics, fonts and texts are published with the editor, so the preview looks like the game straight away. |
| Optional: your own `ui.pkz` | **Use my ui.pkz** (top bar) loads the graphics, fonts and English texts of *your* game version for the preview. The file is read in your browser only and is never uploaded. It is not saved: load it again after a reload. |

**How the preview works.** The preview panel is the real plugin runtime (the same HTML/CSS/JS the game uses), loaded
with the recorded game state of the page you pick. The editor hands your templates and CSS to it live. The preview
always renders the template size 1600 x 900; all positions and sizes in the editor are in these template pixels
(`--u`, see the reference).

**Recorded pages.** `Build-Editor.ps1` publishes states recorded in the real game (scrubbed: no input contents, names,
GUIDs or chat). Behind the home menu pages a photo of the main menu scene is shown; in the game the real 3D scene is
there.

---

## 2. Screen layout

```
+-------------------------------------------------------------------------------------------+
| Top bar: theme name, base theme, Design/Test, Fullscreen, Undo, Redo, ui.pkz,            |
|          Import theme, Export theme (.zip), Projects, Help                                |
+----------------+------------------------------------------------+-------------------------+
| Pages          | Toolbar: Add / Align & distribute / Transform, | Tabs:                   |
|                |          zoom / Smart snap, Grid, Outlines     |  Element | Theme CSS |  |
|----------------|------------------------------------------------|  Resources | HTML |     |
| Elements       | Preview (the real runtime)                     |  History                |
| (layer list)   |                                                |                         |
+----------------+------------------------------------------------+-------------------------+
```

### Top bar

| Control | Purpose |
|---|---|
| **Theme name** | Name of the theme folder. On export it is turned into lowercase letters, digits, `-` and `_` (everything else becomes `-`). |
| **Based on** | Base theme: `original` (game textures, 1:1), `original-html` (1:1 in CSS, no textures), `mxbui-original` (MXB-UI: the original look as an adaptive layout + all improvements and widgets), `mxbui-dark` (mxbui-original in dark). Projects on the old names (`original-improved`, `original-mxbui`, `dark-mxbui`) open on the new ones. See 5.1. |
| **Design / Test** | Edit the layout, or use the UI like in the game (Ctrl+E). See 8.1. |
| **Fullscreen** | Browser fullscreen for the whole editor; there Ctrl+T also reaches the editor. |
| **Undo / Redo** | Ctrl+Z / Ctrl+Y. The full list is in the History tab. |
| **Use my ui.pkz** | Optional, see section 1. |
| **Import theme** | Open a theme ZIP to keep editing it (see 9.4). |
| **Export theme (.zip)** | Download the finished theme (see 9.5). |
| **Projects** | Named saves in the browser and the project file (see 9). |
| **Help** | Short built-in guide and a link to the reference. |

### Left column

- **Pages** - the recorded game pages (section 3).
- **Elements** - every element of the dialogs on the current page, front layer on top (section 4.2).

### Center

- **Toolbar** - add elements, align/distribute, transform handles, zoom, snapping and display options.
- **Preview** - the page as the game would show it.
- Below the preview: a one-line reminder of the mouse and keyboard controls.
- A status line at the right end of the toolbar reports what just happened (e.g. "3 rows aligned left").

### Right column (tabs)

| Tab | Purpose |
|---|---|
| **Element** | Inspector for the selection: position, layer, attributes, states, own content (section 4.4). |
| **Global styles** | One look per kind of element (buttons, dropdowns, check boxes ...) for all menus or one menu (section 4.9). |
| **Theme CSS** | Theme info (`theme.json`, `preview.png`), theme variables, extra CSS (section 5). |
| **Resources** | Game fonts, your own files, sprites (section 6). |
| **HTML** | The dialog file of the selected element as it will be exported; editable (section 4.8). |
| **History** | Every step by name; click to jump (section 8.2). |

The editor remembers the last page, the open tab and the transform-handle setting in the browser.

---

## 3. Pages and dialogs

### 3.1 Choosing a page

Choose the **area** in the dropdown (Main menu, Settings, Garage, Replay viewer ...; the number of pages in brackets),
then the **page** in the tabs below it. Tabs show readable names ("Graphics", "Controls"); the dialog's own name is in
the tooltip. Arrow keys or Page Up / Page Down in the tabs go to the next / previous page, also into the next area.

Every dialog has a page where it is editable. Dialogs that the game only shows under another one - frames like the
settings tab bar (`idd_options`), the garage or pit frame, the replay controls (`idd_replay`) and classification - get
their own page, listed first in their area (e.g. "Frame (tab bar)", "Controls").

Markers in the list:

| Marker | Meaning |
|---|---|
| `●` | The page's own dialog was edited. |
| `○` | Only a dialog the page shares with other pages was edited (e.g. the settings frame or tabs) - that change also shows on those pages. |
| italic | An own page of MXB-UI, not a recorded game dialog (section 10): Menus, Plugins, Scene button, plugin window, Now playing. |

### 3.2 Dialogs on a page

A game page often shows several dialogs on top of each other. Example: `idd_chatswitch` only adds the Chat button
over the pit page. In the **Elements** list each dialog has a heading; `(changed)` after the name means its template
differs from the base theme.

- Only the dialog the page is **named after** is editable.
- The others are **context dialogs**: shown dimmed in the preview for orientation, collapsed in the element list,
  locked.
- Click **edit** next to a context dialog heading to open it for editing **on this page only**. Its heading then
  shows **lock**, which locks it again. Changing the page also locks it again.
- The menu frame `idd_home` is never shown in the element list and cannot be selected.

Each dialog is one template file. A change to a dialog appears on every page that shows that dialog.

### 3.3 What is listed

The element list only shows game elements that exist in the current recorded state (hidden items of this state are
left out). Elements you added yourself are always listed.

---

## 4. Working with elements (Design mode)

### 4.1 Selecting in the preview

| Action | Result |
|---|---|
| Click | Select the element (the smallest one under the mouse; same size: the front one). |
| Ctrl+click | Add to / remove from the selection. |
| Drag on empty space, or drag starting on an unselected element | Selection rectangle (selects everything it touches). |
| Ctrl+drag | Selection rectangle added to the current selection. |
| Alt+click | Repeated Alt+click on the same spot cycles through the elements stacked there. |
| Click on empty space | Clear the selection. |
| Esc | Clear the selection. |
| Ctrl+A | Select all unlocked elements on the page (except full-screen panels wider than 1500 px). |
| Right click | Select the element under the mouse (a multi-selection is kept if it contains it) and open the context menu. |

Texts and images are selected by their position, so they can be picked even though they are click-through in the
game. Locked elements cannot be selected in the preview.

The selection is drawn in red (orange for multiple elements) with a label showing name, position and size.

### 4.2 Selecting in the element list

| Action | Result |
|---|---|
| Click | Select the entry. |
| Ctrl+click | Add / remove. |
| Shift+click | Select the range from the last clicked entry. |
| Ctrl+Shift+click | Add that range to the selection. |
| Right click | Context menu (on a locked entry: only Unlock / Unlock all on this page). |
| Drag an entry | Change the stacking order (4.6). |
| Lock icon | Lock / unlock (4.7). |

The filter box above the list filters by label; the number next to "Elements" counts the listed entries. Modified
entries are highlighted. Labels show the game item name (e.g. `id_settings`), or for own elements the first class
and the target (`.my-action -> id_testing`), followed by the element type.

### 4.3 Moving and resizing

Only **already selected** elements are moved: select first, then drag one of them (dragging an unselected element
draws a selection rectangle instead).

| While dragging | Effect |
|---|---|
| (nothing) | Snaps to edges and centers of other elements and of the screen (Smart snap), otherwise to the grid. |
| Shift (move) | Lock to the horizontal or vertical axis. |
| Shift (resize) | Keep the aspect ratio. |
| Alt | No snapping at all (neither smart nor grid). |

- **Resize** with the eight handles around a single selected element. Handles are only shown for one element and
  can be switched off with **Transform** / Shift+T (useful for small elements). Minimum size is 4 x 4.
- **Arrow keys** nudge the selection by 1 px, **Shift+arrow** by 10 px.
- **Inspector X / Y / W / H** set exact values.
- Snap guides are drawn in light blue. Locked elements still act as snap targets; full-screen panels do not.

Toolbar options:

| Option | Effect |
|---|---|
| **Smart snap** | Snap to edges/centers of other elements and the screen (on by default). |
| **Grid** 1 / 5 / 10 / 20 | Grid step used when no smart snap applies (default 5). |
| **Show grid** | Draw the grid over the preview. |
| **Outlines** | Dashed outline around every element (on by default). |

### 4.3a Layout themes (mxbui-original, mxbui-dark)

The themes **mxbui-original** and **mxbui-dark** build every page with Flexbox / Grid: an element has no coordinates, its
container (the screen's title bar, body and bottom bar, panels, rows and columns) places it - so the page adapts to every window
shape and texts can make their fields wider. The editor works with that instead of X / Y:

- **Element list:** a tree - `screen` > `head` / `body` / `foot` > panels, rows, columns (marked *layout*) > the game's elements.
  Containers can be selected like elements.
- **Preview:** a click selects the innermost element under the mouse (Alt+click: the one below, e.g. its row). **Dragging**
  moves the element **between its neighbours** in its row or column - a light blue line shows where it lands. Elements laid
  over their group (backgrounds, the logo) and several at once are not moved.
- **Handles:** only right, bottom and the corner - they set the element's **width / height** in template pixels.
- **Inspector > Layout:** width / height (template px), *Fill the free room* (the element takes the room left in its row),
  margin (top right bottom left), alignment in its row / column; for a container also direction, gap, spread (main axis),
  alignment (cross axis), padding and wrap. Empty = as the theme has it.
- **Align / distribute**, arrow-key nudging and X / Y / W / H do not apply to layout elements (they are aligned by their
  container - select the container and set its alignment).
- **Window** (toolbar): 16:9 (the template), 21:9, 32:9, 16:10, 4:3, 5:4 - shows how the layout adapts, like the player's
  window or the *Display ratio* setting in the game. Only for layout themes; the classic themes are always 16:9.
- **Global styles > Typeface & adaptive layout:** the game's typeface (real / traced, as text or as the game's font picture),
  *texts that fit* (on / off) and the layout's spacing (gap, margins, panel surface and corner radius).

#### Layout per dialog: automatic or free

Every dialog of a layout theme has its own **layout mode** - the line under the dialog's name in the element list:

- **automatic** (default): the theme's containers place the elements, as described above.
- **make free**: the dialog is *baked* - every element gets the place it has right now (X / Y / W / H in template pixels) and
  from then on is positioned absolutely, like in the classic themes. Drag, nudge, align, distribute and type X / Y / W / H
  as you do there. Use it to build a theme from scratch or to place a single dialog exactly. Other dialogs are not touched.
- **back to automatic**: drops the dialog's free placement (asks first, because your changes to this dialog are dropped).

Free dialogs are saved with the theme and shown in the game exactly as in the preview.

### 4.4 The inspector (Element tab)

For one selected element:

| Part | Content |
|---|---|
| Title / subtitle | Element label; "Game element (button, tab, slider ...) in `<dialog>`" or "Own element in `<dialog>`". |
| **X Y W H** | Position and size in template pixels (stored as `--x --y --w --h`). |
| **Layer** | Position in the stacking order (`3 / 12`, higher = in front) and buttons Back, down, up, Front. |
| Own-element fields | Only for elements you added: `mx-item (target)`, `mx-act (action)`, `mx-value`, `mx-text (shows)`, `src (image URL)` for images, `class`, `style (extra)` (section 7). |
| Attribute fields | Every other attribute of the element (the game's `.mnu` settings as HTML attributes). Changed values are highlighted, **x** removes an attribute. Color attributes have a color picker (the alpha part of `#rrggbbaa` is kept). |
| Choice fields | `arrows`, `opener`, `box`, `scrollbar`, `align`, `value-input` offer their allowed values; "(game value)" removes the attribute. Game elements always offer `arrows` and `align`, even if not set. |
| Slider extras | Sliders offer `value-input` (on/off) and `value-text (shows the value)` - only effective in themes with `--slider-input: value` (see reference, "Behavior switches"). |
| **States** | CSS colors instead of textures (4.5). |
| **Own content** | Replaces the element's label; HTML allowed (e.g. an `<svg>` icon or `<img src=...>`). For game elements the game action stays the same. |
| **Add attribute** | Name + value. Names must start with a letter. |
| **Reset to original** | Restore this element from the base theme (not available for elements you added). |
| **Hide element** / **Delete element** | Game elements are hidden (`display: none`) because they exist in the game; own elements are deleted. |

Field changes are applied when you leave the field or press Enter. The meaning of every attribute (arrows, opener,
box, scrollbar, grow, align, sprites, colors ...) is described in the
[Themes & Attribute Reference](../Tools/mxb-ui/web/themes/README.md) (sections "Variants" and "Attribute reference").

**Multi-selection:** the inspector shows "N elements". X / Y / W / H show a value only if all elements share it
("mixed" otherwise); typing a value sets it for all. Attributes that all selected elements have are listed and change
all of them. Own content and Reset are not available; the delete button reads "Delete / hide N".

### 4.5 States (CSS instead of textures)

For elements that use state sprites (buttons, tabs, check boxes, arrows, sliders, scrollbars ...), the inspector shows
**States (CSS instead of textures)**. Per sprite group:

| Setting | Effect |
|---|---|
| State rows | Normal / Mouse over / Pressed (buttons), Off / On (check boxes, radio buttons), Normal / Active (tabs); other groups: State 1, 2 ... |
| **Background** | Any CSS background (color picker or typed value) instead of the texture. Empty = texture (or the base theme's color). |
| **Frame** | A frame color for that state. Empty = none. |
| **Corner radius** | A plain number means template pixels (written as `calc(N * var(--u))`); any other CSS value is used as is. |
| **only this element** | (Surface of game elements) Off: the colors apply to **every element using these sprites**, written as `--sprite-<name>`, `--frame-<name>`, `--round-<name>`. On: only this element is changed. |
| **Back to textures** / **Remove element states** | Remove your colors for this group. |

For elements of a **kind** (buttons, tabs, check boxes ...) this section is **for this element only** ("States of this
element"); the look of all of them is set in **Global styles** (button in the note). Projects that already set
sprite-wide values keep the old "All menus / Only this menu" choice for those groups.

Base theme `original-html` already uses no state textures. Background: reference section "States in CSS instead of
textures".

Every background field has a **picture button** next to it: it opens the picture picker - your images (Resources tab)
first, then all graphics of the game, with a filter. **None (transparent)** draws nothing, **Like the theme** removes
your value.

### 4.6 Layer order (stacking)

Elements later in a dialog file are drawn in front. The element list shows the front layer **on top**.

- Inspector buttons **Back**, down, up, **Front**.
- Context menu: Bring to front, Bring forward, Send backward, Send to back.
- Keys: Ctrl+] forward, Ctrl+[ backward, Ctrl+Shift+] front, Ctrl+Shift+[ back.
- Drag entries in the element list (only within the same dialog). Dragging a selected entry moves all selected
  entries of that dialog.

Forward/backward only step over elements that exist on the current page, so each step has a visible effect.

### 4.7 Lock

A locked element cannot be selected or moved in the preview (it still acts as a snap target).

- Lock: lock icon in the element list, context menu **Lock**, or Ctrl+L.
- Unlock: click the lock icon, or right click a locked list entry -> **Unlock**; **Unlock all on this page** in the
  context menu.
- Locked by default: the menu frame placeholder (`idd_home / ID_PLACEHOLDER`) and any element named `id_background`
  in every dialog (until you unlock it).
- Locks are saved with the project.

### 4.8 Context menu, copy/paste, HTML tab

Context menu (right click in the preview or the list): layer commands, **Copy**, **Paste**, **Duplicate**, **Lock**,
**Unlock all on this page**, **Reset to original**, **Delete / hide**. With one element selected it shows its layer
position.

- **Copy / Paste / Duplicate** (Ctrl+C / Ctrl+V / Ctrl+D) work for **own elements only** - game elements exist once.
  Pasted copies are offset by 20 px and go into the dialog of the selected element (otherwise the last dialog of the
  page). The clipboard is internal to the editor and lost on reload.
- **HTML tab**: shows the full dialog file of the selected element. You can edit it and press **Apply HTML**; the
  selection is kept by element position. `theme:` references (6.3) stay as they are here and are converted on export.

### 4.9 Global element styles (Global styles tab)

Set the look of a **kind** of element once; every element of that kind follows. Kinds: Buttons (boxed text buttons),
Tabs, Dropdowns, Spinners (arrow fields), Check boxes, Radio buttons, Sliders, Input fields, Lists / tables, Texts and
headings, Panels (dialog surfaces), Menu texts / icon buttons (the big main menu texts, bottom bar texts, icon buttons) and Boxes and bars. Images and monitors have no global style (the Element tab says so). Kinds with settings are marked `●` in the selection.

| Setting | Effect |
|---|---|
| **Applies globally / Only in modals / Applies to these pages / Only this area / Only this menu** | Where it applies. *Globally*: every menu of the theme. *These pages*: a **set** of pages you tick in a list (grouped by area, with a tick per area); the set overrides the global style on those pages. **New set** / **Delete set** manage several groups per kind. *Only this area*: all pages of the area of the current page (e.g. all pages in "Garage"). *Only this menu*: the dialog of the current page. Empty fields show the value of the wider scope in grey. |
| Colors and surfaces | Per part and state, e.g. text normal / mouse over / pressed, surface, frame; dropdown field, opener, list; spinner arrows; check box off / on; slider track and knob. A color or (surfaces) a picture from the picker. Empty = like the game / the theme. |
| **Corner radius** | Template pixels (a plain number) or any CSS value. |
| **Font**, **Text size**, **Text alignment**, **Text offset (down)** | The label: your fonts (Resources) or common fonts; size in template pixels; left / centre / right; the offset moves the text down (negative: up), e.g. to centre it vertically. |
| **Height** | New height in template pixels, centred on the element's place. |
| **Reset** | Removes the kind's settings (in the chosen scope). |

Order of precedence: theme < **globally** < **only in modals** (modal dialogs only) < **only this area** < **these pages** < **only this menu** < the element itself. An element keeps its own values:
attributes changed in the inspector (colors, sprites) and "Only this element" states. The Element tab shows which kind
an element inherits ("Style: inherits Dropdowns (all menus)") with the button **Edit global styles for this type**. It opens
the Global styles tab at the right kind and scope and **marks the values that affect the selected element**: blue =
this style's value applies to it, orange = the element has its own value (shown below the row), which wins - **Use global**
removes that value again.

The settings are written into the exported `theme.css` (section "global element styles").

**Modals (Modal Designer).** A modal is a dialog box on top of a page - exit question, error, password, profile, server
info, save / export / notes ... - and the runtime lays **all of them out the same way**: one box (the *chassis*) with a
title, message lines, form rows (label + field: input, dropdown, spinner, slider, check box, radio), lists, and a button
bar. Which game dialogs count: one dialog box with buttons and texts/fields inside, 400..640 x 140..320 anywhere, or up
to 640 x 620 in the middle of the screen; page panels (wider, or at the side like the bike selection) stay pages. In the
editor these are the pages of the area **Modals** (17: the 13 recorded game modals - exit, profile, server info,
save setup, save replay, export, notes ... - and four examples: Message, Question, Three buttons, Form). Opening one switches
to Global styles > **Modals (chassis)**.

Design it once, in two places - then no modal page has to be edited one by one:

| Where | What |
|---|---|
| Global styles > **Modals (chassis)** | The box and its measures: width / height / margins / gaps, background, radius, border, shadow, title and text color, button bar, button size and text alignment (theme variables `--modal-*`, themes README "Popups"). |
| Global styles > a kind > scope **Only in modals (all of them)** | The look of the elements inside every modal: buttons (also the bar buttons OK / Cancel), dropdowns, spinners, check boxes, sliders, inputs, lists, texts. Everything not set there follows the global element styles. |

Order of precedence for an element in a modal: theme < globally < **only in modals** < only this area < these pages < only
this menu < the element itself. The runtime builds each modal when the game opens it, from the game's own items (rows read
from the positions: a text alone = a message line, text + field = a form row) - so own modals (plugin, update question)
and future ones use the same chassis. The **plugin window** (F8 / Scene button, menus and riding) and the **widgets** (Now playing) use the same chassis: their panel takes the surface (--modal-back, --modal-round, --modal-border, --modal-shadow) and the inner margin (--modal-pad, unless --mxw-pad is set) from Global styles > Modals (chassis). Own dialogs get it with `chassis: true` in their dialog data. Plugins that use the Settings API (MXBMRP3 ...) only deliver the content - the look is always ours. The variables were called `--pop-*` before 0.9.59; the old names and old projects keep working.

Test: a style for all modals changes the button bar of Server info, Profile and
Save setup at once and leaves the pages untouched.

**Widgets of MXB-UI:** the pages of MXB-UI's own parts are in the area **MXB-UI**: Menus, Plugins, Plugin window
Scene button, Plugin window (view only), Now playing. Colors, fonts and shapes come from the kinds (buttons, tabs ...),
the window measures from the entry "Plugin window / side menu (layout)".

**Plugin window / side menu (layout)** (last entry of the kind selection): the measures of the settings window of
MXB-UI and other plugins (F8, Scene button) in template pixels - row height, label column (% of the width), tab
height, inner margin, width when docked. Theme variables `--mxw-row`, `--mxw-label`, `--mxw-tab`, `--mxw-pad`,
`--mxw-width`; the window is laid out from them in the game and in the preview (page MXB-UI > Plugin window).

---

## 5. Theme CSS tab

### 5.1 Base theme

**Based on** chooses the theme you build on. Your theme only stores the differences; the export `@import`s the base
theme's CSS and declares it in `theme.json` (`extends`).

Changing the base when you already have changes **starts a new theme** after a confirmation; the current one is saved
under Projects first. Without changes it simply switches.

Bases: **original** (the game's textures, 1:1), **original-html** (1:1 in CSS), **mxbui-original** (MXB-UI's theme: the
original look as an adaptive Flexbox / Grid layout with every improvement and widget - see 4.3a), **mxbui-dark** (the same
in dark). Projects made on the older bases `original-mxbui` / `dark-mxbui` (until 1.0.88) open on `mxbui-original` /
`mxbui-dark`; exported themes built on the old names keep working in the game.

### 5.2 Theme info

Shown in the game under **Settings > Menus**:

| Field | Exported as |
|---|---|
| Description, Author, Version, Made for game version | `theme.json` (`description`, `author`, `version`, `game`) - only filled fields |
| Preview picture (**Choose picture...**, **Remove**) | `preview.png`. Any picture is scaled and cut to 16:9 from the middle, 640 x 360. Tip: a screenshot of the main menu with your theme. |

### 5.2a Theme options

Below the theme info: options the **player** can change in the game under **Settings > Menus > Customize ...** (colours,
numbers, choices, own pictures). Each option sets one CSS variable of your theme (`--tl-accent` and so on); the engine
checks every value before it writes it. **Add option** creates a card:

| Field | Meaning |
|---|---|
| type | `color`, `number`, `choice` or `image` |
| id | `a-z 0-9 _ -`, up to 40; a theme based on another one overrides an option of the same id |
| Label, Group | the texts in the Customize dialog (English; options with the same group stand together) |
| Variable | the CSS variable the option sets (`--...`; the field suggests the variables of the base theme) |
| Default | the theme's own value (colours as `#RGB`, `#RRGGBB` or `#RRGGBBAA`) |
| min, max, step, unit | for numbers; unit `u` is the theme unit (`calc(n * var(--u))`) |
| choices | for choice options: one `value = Label` per line |

A card with a red border is not valid yet and is **not exported**. **Try** shows a value in the preview exactly as the
game would apply it (a value the game would refuse is marked red); tried values are not saved in the theme.
Options of the base theme are listed below your own, so you can try them too. `original` and `original-html` have none.
Options are exported to `theme.json` (`options`), saved in the project and read again on import. Details:
`web/themes/README.md`, section "Theme options".

### 5.3 Variables

All CSS variables (`--name`) of the base theme chain, with their current values. Filter box on top; up to 300 are
listed at once. Hex colors get a color picker. Changed variables are highlighted; **x** (or setting the default value
again) removes your override. Changes apply to every page. Meanings: reference section "Look (`theme.css`)" and
"Behavior switches".

The engine's theme switches (`--text-fit`, `--content-fit`, `--unplaced`, `--anchor`, `--modal-widgets`, `--slider-steps`,
`--slider-input`, `--scroll-knob`, `--game-colors`, see `web/themes/README.md`) are always listed here as drop-down lists,
also when the base theme does not set them.

### 5.4 Extra CSS

Free CSS added to the end of your `theme.css`, applied when you leave the field. `theme:img/...` and
`theme:fonts/...` references work here too (6.3).

---

## 6. Resources tab

Everything here goes into the export.

### 6.1 Game fonts

The three game fonts `main`, `chat` and `data` (tooltip / guide box). **Replace** with a TTF, OTF, WOFF or WOFF2 file;
**Reset** returns to the original bitmap font. Exported as `@font-face` plus `--font-<name>`.

### 6.2 Sprites (game graphics)

A grid of all game sprites with thumbnails (from your `ui.pkz` if loaded, otherwise the published originals).

| Control | Effect |
|---|---|
| Filter box | Filter by sprite name. |
| **this page** (on by default) | Only sprites used on the current page. |
| **Replace** | Pick an image; it is stretched to the sprite's box (`--sprite-<name>: url(...) center / 100% 100% no-repeat`). |
| **Remove** | The sprite becomes `transparent`. |
| **Reset** | Back to the game graphic. |

Up to 400 sprites are listed at once - use the filter to find others.

### 6.3 Your files

**Add files** (images or TTF/OTF/WOFF/WOFF2, several at once). Names are converted to lowercase; fonts go to
`fonts/`, everything else to `img/`. Each file shows its reference and buttons:

| Button | Effect |
|---|---|
| **Copy** | Copy the reference, e.g. `theme:img/logo.png`, to the clipboard. |
| **Use** | (images) Put it into the selected element: sets `src` of an Image element, otherwise inserts an `<img>` as own content. |
| **Delete** | Remove the file (and any sprite or font replacement using it). |

Use `theme:img/name.png` in HTML and `url("theme:fonts/name.woff2")` in CSS. The export turns these into
`/themes/<name>/img/...` paths (see reference "Resources: images and fonts of your theme").

---

## 7. Own elements: action buttons, live values, text, images, boxes

The **Add** buttons in the toolbar insert a new element at 700, 400 (220 x 50; image 220 x 120) into the dialog of the
selected element (otherwise the last dialog of the page). Select an element of the target dialog first.

| Button | Creates | Next step |
|---|---|---|
| **Action button** | `<div class="my-action" mx-item="" mx-act="click">Action</div>` (red) | Set `mx-item (target)` and `mx-act (action)`. |
| **Live value** | `<div class="my-value" mx-text="">` | Set `mx-text (shows)` to a game item. |
| **Text** | `<div class="my-text">Text</div>` | Edit the text in Own content. |
| **Image** | `<img class="my-image" src="">` | Resources -> Your files -> **Use**, or type `src`. |
| **Box** | Semi-transparent dark box with rounded corners | Style via `style (extra)` or Extra CSS. |

All own elements carry the attribute `mx-free` and can be moved, resized, layered, copied and deleted.

**Action buttons.** The `mx-item` field suggests the game items of the current page. The `mx-act` choices depend on
the target type:

| Target type | Actions |
|---|---|
| button | `click` |
| tab | `select` |
| spin | `inc`, `dec` |
| slider, checkbox | `set` (with `mx-value`) |
| radio | `select` |
| input | `commit`, `input` |
| list | `select`, `dbl`, `sort` |
| dropdown | `pick`, `step` |

If the target is not on the page, a general list is offered. `mx-value` is the value for `set`, `pick` etc.

**Live values** show the current text/value of a game element (label, selected entry, slider step, checkbox 1/0).

How these attributes behave in the game (`data-mx-state` ready/off/missing, password fields, examples): reference
section "Custom elements and actions".

---

## 8. Modes, history, view

### 8.1 Design and Test mode

| Mode | Behaviour |
|---|---|
| **Design** | Clicks select and move elements (sections 4-7). |
| **Test** (Ctrl+E, green frame) | The preview works like the game. Add and align tools are disabled; the selection is cleared. |

In Test mode:

- Buttons and tabs **navigate along recorded clicks** to the matching page; the status line shows where you went.
- Check boxes, radio buttons, tabs, sliders, dropdowns, lists and input fields **change locally** (simulation).
- **Esc** goes back to the page you came from, otherwise to the parent page (menu pages -> main menu; pit, garage and
  replay pages -> pit event info). Esc on the main menu opens the "Exit MX Bikes?" page.
- Back / Done / Cancel / OK / Close / No buttons without a recorded click behave like Esc.
- On the input settings pages a binding button opens the game's "press a key" dialog; Cancel or Esc closes it.
- Actions without a recording are reported in the status line ("would happen in the game").
- Choosing a page from the list starts a new test run (the back history is cleared).
- Test changes are not part of your theme.

All other keys go to the preview; only Ctrl+E and zoom (Ctrl++ / Ctrl+- / Ctrl+0) stay with the editor.

### 8.2 History, undo, redo

- Every change is a named step (e.g. "Move / resize 2 element(s)", "Theme variable --panel-back").
- **History** tab: click a step to go back to it; grey steps were undone and can be redone. The page a step was made on
  is shown next to it, and undo/redo switches to that page so you see the change.
- **Clear history** forgets the steps; your work stays.
- The last **100 steps** are kept in the browser, also after a reload. Opening another project starts a fresh history.

### 8.3 Zoom and pan

The preview shows a **15 px margin** around the 1600 x 900 picture (the dark frame), so selection outlines and handles of elements at the picture's edge stay visible. With a layout theme the **Window** option makes the picture wider or narrower (900 high, e.g. 2100 x 900 for 21:9).

| Control | Effect |
|---|---|
| Ctrl+wheel | Zoom at the mouse position. |
| `−` / `+` buttons, Ctrl+- / Ctrl++ (also Ctrl+=) | Zoom out / in. |
| **Fit**, Ctrl+0 | Fit the preview to the panel (the smallest zoom). |
| Percentage button, Ctrl+1 | 100 % = one template pixel per screen pixel. |
| Space+drag, middle mouse button | Pan the zoomed preview. |

Zoom ranges from Fit up to 8 x Fit. After zooming the preview is redrawn sharp for the new size.

### 8.4 Fullscreen

**Fullscreen** puts the whole editor into browser fullscreen and, where the browser supports it, captures Ctrl+T,
Ctrl+W and Ctrl+N. There Ctrl+T toggles the transform handles. Hold Esc to leave fullscreen (browser behaviour).

---

## 9. Projects, import and export

### 9.1 Autosave

Your current work is saved automatically in the browser shortly after every change and restored when you open the
editor again.

### 9.2 Named projects (Projects dialog)

| Button | Effect |
|---|---|
| **Save in browser** (Ctrl+S) | Saves the current work under its theme name (same name overwrites). |
| **Download project file** | Downloads `<name>.mxbui-project.json`: a complete backup (pages, layout, CSS, variables, states, locks, theme info, your images and fonts). |
| **Open project file** | Opens a project file - or a theme ZIP exported by this editor. |
| **New project** | Starts a new theme on the current base theme; the current one is saved under Projects first (after a confirmation). |
| Table: **Open** / **Download** / **Delete** | Per saved project. |

Projects are stored per browser and are lost when the site data is cleared. **Download the project file** to keep
your work safe or to move it to another computer.

### 9.3 What is saved

Theme name, base theme, variables, extra CSS, every edited dialog, resources (files, sprite and font replacements),
per-element states, locks, theme info and theme options (with the values you tried). Not saved: the loaded `ui.pkz`, opened context dialogs, the clipboard and
Test-mode changes.

### 9.4 Import theme

**Import theme** (top bar) opens a ZIP:

- A ZIP **exported by the editor** contains `editor-project.json` and is opened completely, as it was.
- **Any other theme folder** is imported as far as possible: `dialogs/*.html`, `theme.css` (without its first
  `@import` line, into Extra CSS), files in `img/` and `fonts/`, and the base theme from `theme.json` (`extends`). The
  theme name comes from the top folder. The theme info fields, the theme options (`theme.json`) and `preview.png` are
  read too; sprite or font replacements stay plain CSS in Extra CSS.

### 9.5 Export theme (.zip)

**Export theme (.zip)** downloads `<name>.zip` with one folder `<name>/`:

| File | Content |
|---|---|
| `theme.css` | `@import` of the base theme, font/sprite replacements, changed variables, per-element states, extra CSS |
| `theme.json` | `extends` (if the base is not `original`), the theme info and the theme options - only if there is something to write |
| `preview.png` | The preview picture, if set |
| `dialogs/<dialog>.html` | Only the dialogs you changed |
| `img/...`, `fonts/...` | Your files |
| `editor-project.json` | The project, so the theme can be imported and edited again |
| `README.txt` | Install note |

### 9.6 Installing in the game

1. Unpack the ZIP into `<MX Bikes>\plugins\mxb_htmlui_data\web\themes\` so that you get
   `...\themes\<name>\theme.css`.
2. In the game choose the theme under **Settings > Menus**; a new theme folder is listed within a few seconds, no game
   restart needed from Preview 1.2.22 (Stable 1.2.4 needs a restart; or set `theme=<name>` in `<MX Bikes>\plugins\mxb_htmlui_data\htmlui.ini`).
3. After changing files of a theme that is already loaded: **Reload interface** on the same page.

To change it later: open the editor, **Import theme** (or Projects -> Open project file) with the ZIP.

---

## 10. The plugin's own pages

Besides the recorded game dialogs the page list contains the plugin's own dialogs, marked *(custom)*:

| Page | Dialog | What it is |
|---|---|---|
| `Settings - idd_mxbui_options` | `idd_mxbui_options` | The **Menus** page in the game's Settings (themes, Interface, Updates, Controller, Credits). Generated: move / resize the panel and the area `mx_menus_area`, the page is laid out inside it. |
| `Settings - idd_mxbui_plugins` | `idd_mxbui_plugins` | The **Plugins** page: settings of other plugins, shown with sample data. The rows are laid out inside the element `mx_items_area` - move/resize it to place them. |
| `MXB-UI - idd_mxbui_window` | `idd_mxbui_window` | The plugin settings window (menus and riding; F8, Scene button, pause menu), **view only**: it is built from code and filled by the plugins, shown with sample data; it follows the standard dialog / popup look and the layout entry of Global styles. |

They are edited like any game dialog. The two settings pages use the recorded settings frame as context; in Test mode
the plugin's tabs on the settings pages lead to these pages. Details: reference section "Own dialogs of the plugin".

---

## 11. Keyboard and mouse shortcuts

Ctrl means Cmd on macOS. Shortcuts are ignored while typing in a field, except Ctrl+E.

### Keyboard

| Keys | Action | Mode |
|---|---|---|
| Ctrl+E | Switch Design / Test | both |
| Ctrl+Z | Undo | Design |
| Ctrl+Y | Redo | Design |
| Ctrl+S | Save project in the browser | Design |
| Ctrl+A | Select all (unlocked) elements | Design |
| Esc | Clear selection, close context menu (Test mode: Esc goes back, see 8.1) | Design |
| Ctrl+C | Copy (own elements) | Design, with selection |
| Ctrl+V | Paste | Design |
| Ctrl+D | Duplicate (own elements) | Design, with selection |
| Delete | Delete own / hide game elements | Design, with selection |
| Ctrl+L | Lock selection | Design, with selection |
| Ctrl+] | Bring forward | Design, with selection |
| Ctrl+[ | Send backward | Design, with selection |
| Ctrl+Shift+] | Bring to front | Design, with selection |
| Ctrl+Shift+[ | Send to back | Design, with selection |
| Arrow keys | Nudge 1 px | Design, with selection |
| Shift+arrow keys | Nudge 10 px | Design, with selection |
| Shift+T | Transform handles on/off | Design |
| Ctrl+T | Transform handles on/off (only in the editor's Fullscreen) | Design |
| Ctrl++ or Ctrl+= | Zoom in | both |
| Ctrl+- | Zoom out | both |
| Ctrl+0 | Fit | both |
| Ctrl+1 | 100 % (1:1) | Design |

The layer keys use the physical `[` and `]` key positions (US layout); on other layouts use the keys in the same place.

### Mouse (Design mode)

| Input | Action |
|---|---|
| Click | Select |
| Ctrl+click | Add / remove from selection |
| Alt+click | Next element stacked below at that spot |
| Drag on empty space / on an unselected element | Selection rectangle |
| Ctrl+drag | Add a selection rectangle |
| Drag a selected element | Move the selection |
| Drag a handle | Resize (single element) |
| Shift while dragging | Lock axis (move) / keep aspect ratio (resize) |
| Alt while dragging | No snapping |
| Right click | Select + context menu |
| Ctrl+wheel | Zoom |
| Space+drag, middle mouse button | Pan |
| Element list: Shift+click / Ctrl+Shift+click | Select range / add range |
| Element list: drag | Change layer order |

---

## 12. Limits and tips

- **Your work lives in this browser.** Clearing site data deletes autosave and named projects. Download the project
  file regularly; it is also the way to move work to another computer or browser.
- **Big images and fonts** are stored inside the project and the history. If the browser cannot store the history
  any more, the status line says so - your work itself is still saved.
- **Game elements cannot be deleted or copied**, only hidden, moved and restyled; they exist once in the game.
- **One dialog, many pages:** editing a shared dialog (settings frame, tabs, pit page under a context dialog)
  changes every page that shows it - watch the `○` marker in the page list.
- **Test mode is a simulation** of recorded clicks; anything not recorded only shows a status message. Check the final
  theme in the game.
- **The preview uses recorded states.** Elements the game shows only in other situations are not listed on that page;
  unknown or new game elements without a placeholder appear in the game at their original position (see reference).
- **Changing the base theme** with existing changes starts a new theme (the old one is saved under Projects).
- **Export contains only changed dialogs**; everything else comes from the base theme, which must be installed too
  in the same `themes\` folder (the export `@import`s `../<base>/theme.css`).
- **`ui.pkz` is not stored** - load it again after a reload if you want your own game version's graphics.
- **Small elements:** switch off the transform handles (Shift+T) and use Alt+click to reach elements under others.
- **Exact layout:** use the inspector values, Grid 1, or Alt while dragging; Align/Distribute in the toolbar:
  - One element: align to the screen.
  - Several: left / center / right move rows as a block (elements side by side stay together); top / middle /
    bottom move columns as a block.
  - Distribute horizontally / vertically: equal gaps between 3 or more columns / rows; the outer ones stay.
  - **W=** / **H=**: same width / height as the last selected element.
- `<script>` inside dialog files is not executed (reference, "Custom elements and actions").
