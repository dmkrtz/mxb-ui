# Theme "mxbui-original" - layout guide (for everyone who builds dialogs of this theme)

Goal: the pages of MX Bikes built the modern way - **Flexbox / Grid instead of absolute coordinates** - with the look, the positions and the
feel **identical to the original** (the former theme `original-mxbui` at 16:9 - kept as the reference `ref-original-mxbui`, see below: same places, same sizes, same order, same grouping, same sprites / fonts / colours).
Nothing is redesigned. The modern construction only has to give two things: (1) at 16:9 the page is indistinguishable from the original, and
(2) at other window shapes (21:9, 5:4) it stays correct: elements keep their anchor (what hangs left / right / top / bottom in the original stays
there), panels / lists / free areas stretch into the extra space, single controls keep their size. **Do not move tabs, buttons, panels to "better"
places and do not regroup.** If you think the original has a problem, leave it as it is and mention it in your report.

Reference (done, read these first): `dialogs/idd_server_browser.html` (title bar + bottom bar) and `dialogs/idd_multi_world.html` (body: panel, filters, list).
Tokens and building blocks: `theme.css`. Original templates (the content of every dialog): `../original/dialogs/<name>.html` (and
`_dev/ref-themes/ref-original-mxbui/dialogs/` where the former theme overrode one - use that one when it exists; it is what the reference looks like).

## How a dialog file works
* One file per game dialog: `dialogs/<name>.html`. It is the template of that dialog; the game fills the placeholders `<mx-TYPE item="NAME">`.
* A page consists of several dialogs on top of each other (e.g. `idd_options` = tabs + Back/Done, `idd_graphic_options` = the content). Each dialog
  has its own file and is laid into the **same screen grid**, so they line up: every dialog wraps its content in `<div class="mxl-screen">`
  with up to three regions: `<header class="mxl-head">` (title bar, row 1), `<div class="mxl-body">` (row 2, takes all free space),
  `<footer class="mxl-foot">` (bottom bar, row 3). A dialog fills only the regions it owns and leaves the others empty (`<div class="mxl-body"></div>`).
  Which dialog owns head / foot / body: look at the original templates (the frame dialog has Back/Done/title/tabs, the content dialog the panel).
* **Every game item of the original template must have a placeholder in yours.** An item without placeholder is drawn at its old 16:9 position
  (a ghost on top of your layout). The preview tool lists them ("WITHOUT PLACEHOLDER"). A placeholder without a game item stays invisible - fine.
* Copy the **attributes** of each placeholder verbatim from the original (`font-size`, `align`, `sprite`, `columns`, `headers`, `box`, `color*`,
  `group`, `guide`, `tooltip`, `grow` ...). Only change position / size: remove `--x --y --w --h` and use the classes below (sizes in `--ww` / `--hh`) instead.
* Background sprites: a game bitmap or dark box that paints a panel / bar (`mx-bitmap sprite="dialog..."`, `mx-darkbox`) becomes the FIRST child of
  its group with `class="mxl-bg"` (fills the group).
* Own HTML (groups, headings, spacers, wrappers) is allowed; **no scripts**. Styles: only in your family's CSS file (see below) or inline.

## Placeholders in the flow
`class="mxl-i"` puts a placeholder into the Flexbox / Grid flow. Size in template pixels (1600 x 900) through the style variables:
`--ww:200` (width; NOT `--w` - the engine writes the game's rect into `--w` / `--h` of every placeholder without a fixed position, so a width in `--w` is overwritten by the game's) and `--hh:30` (height, default 32 = `--mx-ctl`). Additional classes: `mxl-grow` (takes the free width),
`mxl-tall` (fills the height of its row / bar - bars, lists, bitmaps), `mxl-auto` (width by content - only for items that have content size, NOT for texts).
**Items whose artwork hangs at the top** (texts, edit fields, check boxes, radio buttons) keep their original height: copy the `h` of the original
(`--hh:20`), then the row centres them against buttons and fields. Buttons / tabs may be taller or `mxl-tall`.
Lists: `class="mxl-i mxl-grow mxl-tall"`, keep `columns`; set `grow="N"` so that one column takes the free width (the original's `grow` or the Name column).

## Layout rules
* **Measure the original**: take the `--x --y --w --h` of the original template and build containers whose result lands on the same pixels at 16:9
  (the screen grid has the original's bars: head `--mx-head-h` = 80, bottom bar `--mx-bar-h` = 30, side margin `--mx-pad-x` = 10; gaps 10).
  Typical: a panel (the original's panel bitmap as `mxl-bg`) with a flex column inside: top row, the list / main area (`mxl-grow`), bottom row.
  Group exactly what sits on one line in the original into a `mxl-row`; use `justify-content` / spacers to keep left / centre / right placement.
* Tabs stay where the original has them (server browser: directly UNDER the panel, left; settings: vertical list at the left) -
  as a flex row / column in the body grid (`mxl-body mxl-has-tabs`: panel row + tab row), not in the bottom bar.
* Stretching at other shapes: the screen is as high as the original; extra width goes to the panel, the list, the free columns (e.g. `grow`) - every
  edge-anchored element keeps its edge. Forms (label | control): the original's columns stay; at 21:9 you may put the column groups of the original side
  by side with `repeat(auto-fit, minmax(...))` only if the original already has several columns - otherwise keep it as is.
* All sizes through `var(--u)` (1 template pixel scaled to the window) or the tokens. **No fixed pixel sizes** (`px`) except 1px lines.
* Text must never be cut or overlap at any window size from 1280x1024 to 3440x1440 (italic game fonts need room: do not use `overflow:hidden`
  on text boxes without `padding-inline: .25em; margin-inline: -.25em`).
* No recolouring, no extra effects, no new decoration: the style is the original's.
* **Texts fit their fields** (`--text-fit: on`, `web/textfit.js`, after every render): a text that is too long first makes its element wider -
  the last item of a flex row grows into the empty room (or the spacer after it); a label in front of its control widens its whole column (every
  `.mxl-i` with the same left edge and width in the rows of the same parent) so the controls move right together and the rows stay in line - only
  as far as every row has room. What is still too long gets a smaller font (down to 75 %). So: build forms as rows of `label | control` in one
  parent and leave the free room at the row's end - then longer translations just work. Check with real translations:
  `--translate <map.json>` (`{ "English": "other language" }`) and the audit's `clipped labels` (a text that runs out of its element).

## Native views (3D picture of the game)
Some pages show the game's 3D scene (bike in the garage / bike choice, the pit, the replay). The scene is drawn by the game behind the page; leave
that area free of opaque panels. If a page has a `native` item (`ID_PLACEHOLDER`, bitmap with `native`) or the layout depends on where the game
draws, keep that region as in the original and **report it** in your summary (do not guess).

## Check your work (always, for every dialog)
The reference `ref-original-mxbui` is the former theme original-mxbui (fixed coordinates, until 1.0.88) as a frozen copy in
`_dev/ref-themes/ref-original-mxbui` (not shipped, not in git; `mxbui-shot.js` serves it). Missing? Get it from git:
`git archive v1.0.88 web/themes/original-mxbui | tar -x -C _dev/ref-themes --strip-components=2` and rename the folder to `ref-original-mxbui`.

**The target at 1920x1080 is a pixel-identical page: `--compare ref-original-mxbui` must report about 0.00 % (below 0.3 % with the game's traced font; with the real typeface of this theme about 0.5 - 1.3 %, the letters differ slightly - compare the positions).** The tool renders the page
in your theme and in the original, writes a difference image (red = differs) and the share of differing pixels, plus the rows where most differences are.
Read the diff PNG, find what is off (position, size, gap, alignment), fix it, run again. At other window shapes (3440x1440, 1280x1024) the result
differs by design (the list / panel takes the extra space) - there you only check the audit and look at the picture.
```
node tools/mxbui-shot.js --list <part of the name>                       # recorded states of the page
node tools/mxbui-shot.js --theme mxbui-original --compare ref-original-mxbui --state <state> --size 1920x1080 --out _dev/shots/<family>
node tools/mxbui-shot.js --theme mxbui-original --state <state> --size 3440x1440,1280x1024 --out _dev/shots/<family>
node tools/mxbui-shot.js --theme mxbui-original --compare ref-original-mxbui --state <a,b,c...> --jobs 4    # many pages at once (all 134: ~80 s)
```
Open the PNGs and LOOK at them (Read tool). The audit under each size must show: `outside the window: 0`, `overlaps: 0` (or only intended ones),
`clipped labels: 0`, `WITHOUT PLACEHOLDER: 0`. Compare with the original (`--theme ref-original-mxbui`, 1920x1080): **the two images must look the same** - positions, sizes, spacing, grouping (toggle between them; differences of 1-2 px are fine). Then check the other sizes. Typical states per dialog:
the recording whose file name contains the dialog name (`...-idd-garage-general.json`); the page can show several dialogs - check the whole page.
The tool serves `web/` live: edit the file, run again. (First time: if `_dev/editor/states` is missing, tell the lead.)

## Files you may write
* `web/themes/mxbui-original/dialogs/<name>.html` for **your** dialogs (listed in your task), nothing else in `dialogs/`.
* `web/themes/mxbui-original/fam/<your-family>.css` (already imported by `theme.css`) for styles your dialogs need. Use selectors with a class of your own
  (`.mxl-<family>-...`) so that families never clash. Do NOT edit `theme.css`, `base.css`, any `.js`, other themes or other families' files.
  If you need a new shared building block, describe it in your summary instead.

## Lessons from the first families (read before you build forms / grids)
* A placeholder whose game item is missing (e.g. gear 6 on a 5-speed bike) is `display:none` and takes NO space. In a plain auto-flow grid or flex row
  that shifts everything after it. Give every cell of a form an explicit `grid-area: <row> / <col>` and the section grids fixed row tracks; give rows an
  inline `min-height` where the original has a fixed row height.
* Tabs and bar buttons must not carry `mxl-tall` inside a column or grid (they collapse to height 0): give them an explicit `--hh:30`.
* `theme.css` is loaded after the `fam/*.css` files, so single-class family rules lose on specificity: use doubled selectors (`.mxl-body.mxl-<family>-body`)
  or an element-qualified selector (`.tpl [item].mxl-i.mxl-<family>-x`).
* Items injected by scripts (the settings tabs "Interface" / "Plugins", the Favorites tab) take their size from the script's rect, not from your placeholder.
