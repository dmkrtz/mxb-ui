/* MXB-UI - slots (plugin API 6, SetSlot): blocks of other plugins INSIDE a page of the game. First slot: "bikes" (bike selection).
 *
 * A plugin describes a block (title + items, like its settings page). It is shown in the theme's look:
 *   - in themes with the switch "--ext-inline: 1" (mxbui-original, mxbui-dark): as a box below the list of the bike selection;
 *   - in every other theme (original, original-html, third-party): as the button "Extras" in the bottom bar, which opens the plugin window on the block
 *     (plugins.js: the block is also the page "@slot-bikes" of the plugin). The game's own pages stay as they are while no plugin has a block.
 * The plugins learn what the player has chosen on the page ({"type":"slot","slot":"bikes","on":true,"ctx":{...}}) and get the player's actions as the
 * usual events with "slot" added. MXB-UI changes nothing in the game for them.
 *   MXBSlots.dialogs(st) -> [dialog]    own dialog "idd_mxbui_ext" (like scenebutton.js)
 */
(function (root) {
  "use strict";
  var NAME = "idd_mxbui_ext", HANDLE = 0x7f00a007, T = { BUTTON: 1, DARKBOX: 12 };
  var LIGHT = 0xFFF0F0F0, BLACK = 0xFF000000;
  var AREA = { x: 12, y: 682, w: 596, h: 180 }, ROW = 30;   // the box below the list of the bike selection (template pixels of the 1600 x 900 stage)
  var rerender = function () {}, sendFn = function () {};
  var scroll = 0, confirm = null, sentOn = {}, ctxSig = "";
  var SCREENS = /^idd_bikechoose2?$/i;
  // the fields of the bike selection -> keys of "ctx" (the texts the game shows in its dropdowns)
  var FIELDS = { id_curclass: "class", id_curbike: "bike", id_curtyres: "tyres", id_curpaint: "paint", id_curbikefont: "bikefont", id_currider: "rider",
    id_curridingstyle: "style", id_cursuitpaint: "gear", id_cursuitfont: "gearfont", id_curhelmet: "helmet", id_curhelmetpaint: "helmetpaint",
    id_curgogglespaint: "goggles", id_curhelmetcam: "helmetcam", id_curglovespaint: "gloves", id_curboots: "boots", id_curbootspaint: "bootspaint",
    id_curprotection: "protection", id_curprotectionpaint: "protectionpaint" };
  var flat = [];   // the rows as built: index -> { h, slot, item }

  function plugins() { return root.MXBPlugins && root.MXBPlugins.slotBlocks ? root.MXBPlugins.slotBlocks().filter(function (b) { return b.slot === "bikes"; }) : []; }
  function inline() {
    try { return !!root.document && root.getComputedStyle(root.document.documentElement).getPropertyValue("--ext-inline").trim() === "1"; } catch (e) { return false; }
  }
  function ctxOf(dlg) {
    var c = {};
    (dlg.items || []).forEach(function (it) {
      var k = FIELDS[String(it.name || "").toLowerCase()];
      if (!k || it.hidden) return;
      var t = it.entries && it.sel >= 0 ? it.entries[it.sel] : it.text;
      if (t !== undefined && t !== null && String(t) !== "") c[k] = String(t);
    });
    return c;
  }
  function tell(h, ev) { sendFn("plugin\t" + h + "\t" + JSON.stringify(ev)); }
  // the plugins with a block learn when the page is there and what is chosen on it (also when a plugin or its block appears while it is shown)
  function notify(active, ctx) {
    var blocks = plugins(), want = {}, c = JSON.stringify(ctx || {});
    if (active) blocks.forEach(function (b) { want[b.h] = c; });
    Object.keys(want).forEach(function (h) { if (sentOn[h] !== want[h]) { sentOn[h] = want[h]; tell(+h, { type: "slot", slot: "bikes", on: true, ctx: ctx }); } });
    Object.keys(sentOn).forEach(function (h) { if (!(h in want)) { delete sentOn[h]; tell(+h, { type: "slot", slot: "bikes", on: false }); } });
  }

  function buildBox(blocks) {
    var P = root.MXBPluginsDialog, items = [], list = [];
    flat = [];
    blocks.forEach(function (b, bi) {
      if (blocks.length > 1 || b.title) list.push({ type: "heading", label: (b.name || b.id) + (b.title ? " - " + b.title : "") }), flat.push(null);
      b.items.forEach(function (it) { list.push(it); flat.push({ h: b.h, slot: b.slot, item: it }); });
    });
    items.push(P.base({ type: T.DARKBOX, name: "mx_ext_bg", color: 0xB0000000, rect: P.R(AREA.x - 6, AREA.y - 4, AREA.w + 12, AREA.h + 8) }));
    var area = { x: AREA.x, y: AREA.y, w: AREA.w, h: AREA.h };
    var o = { items: list, confirm: confirm, capture: null, ink: LIGHT };   // (light text: the box is dark)
    var r = P.rows(o, area);
    if (r.height > area.h) { area = Object.assign({}, area, { w: area.w - 26 }); r = P.rows(o, area); }
    var maxScroll = Math.max(0, Math.ceil((r.height - area.h) / ROW));
    scroll = Math.max(0, Math.min(maxScroll, scroll));
    var top = scroll * ROW;
    r.list.forEach(function (e) {
      var y = e._row - top;
      if (y < 0 || y + 20 > area.h) return;
      var dy = area.y + y + 5;
      e.rect = [e.rect[0], e.rect[1], (e.rect[2] * 900 + dy) / 900, (e.rect[3] * 900 + dy) / 900];
      ["b1", "b2"].forEach(function (k) { if (e[k] && e[k].rect) e[k] = Object.assign({}, e[k], { rect: [e[k].rect[0], e[k].rect[1], (e[k].rect[2] * 900 + dy) / 900, (e[k].rect[3] * 900 + dy) / 900] }); });
      ["box", "arrowRect", "track"].forEach(function (k) { if (e[k]) e[k] = [e[k][0], e[k][1], (e[k][2] * 900 + dy) / 900, (e[k][3] * 900 + dy) / 900]; });
      delete e._row; delete e._h;
      items.push(e);
    });
    if (maxScroll > 0) items = items.concat(P.scrollbar(Object.assign({}, area, { w: area.w + 26 }), r.height, scroll, maxScroll));
    return items;
  }
  function buildButton(second) {
    var rect = second ? [0.25, 0.375, 0.96667, 1] : [0.13, 0.255, 0.96667, 1];
    return [{ type: T.BUTTON, hidden: 0, disabled: 0, name: "mxs_extras", text: "Extras", on: root.MXBPlugins && root.MXBPlugins.onSlotPage && root.MXBPlugins.onSlotPage() ? 1 : 0, s1: "", s2: "b_button2.tga", s3: "b_button3.tga",
      c1: LIGHT, c2: LIGHT, c3: LIGHT, fs: 0.02222, align: 0, px: 0.00625, py: 0.00556, font: "main.fnt", rect: rect, tooltip: "Settings of plugins for the bike selection" }];
  }

  function onAct(name, action, value) {
    if (name === "mx_sb" && action === "scroll") { scroll = Math.max(0, Math.round(+value || 0)); rerender(); return true; }
    if (name === "mxs_extras") {
      var b = plugins()[0];
      if (b && root.MXBPlugins) { if (root.MXBPlugins.isFloating()) root.MXBPlugins.closeFloat(); else root.MXBPlugins.openSlot(b.h, b.slot); }
      return true;
    }
    var m = /^pi_(\d+)/.exec(name); if (!m) return true;
    var f = flat[+m[1]]; if (!f || !f.item || f.item.enabled === false) return true;
    var it = f.item, id = String(it.id || ""), set = function (v) { tell(f.h, { type: "set", slot: f.slot, id: id, value: v }); };
    var step = function (dir, big) { tell(f.h, { type: "step", slot: f.slot, id: id, dir: dir, big: big }); };
    switch (it.type) {
      case "toggle": if (action === "set" || action === "select" || action === "click") set(!it.value); break;
      case "choice": {
        var n = (it.options || []).length; if (!n) break;
        if (action === "pick") set(+value);
        else if (action === "inc" || action === "dec" || action === "step") { var dir = action === "dec" ? -1 : action === "inc" ? 1 : +value; set((((+it.value || 0) + dir) % n + n) % n); }
        break;
      }
      case "number":
        if (action === "set" && it.slider) set(Math.round((it.min + (+value) * it.step) * 1e6) / 1e6);
        else if (action === "inc" || action === "dec") step(action === "inc" ? 1 : -1, value === "big");
        break;
      case "stepper": if (action === "inc" || action === "dec") step(action === "inc" ? 1 : -1, value === "big"); break;
      case "text": if (action === "commit" || action === "blur") set(String(value)); break;
      case "color":
        if (action === "pick" && Array.isArray(it.palette)) set(String(it.palette[+value]));
        else if ((action === "commit" || action === "blur") && /^#?[0-9a-f]{6}$/i.test(String(value).trim())) set("#" + String(value).trim().replace("#", "").toLowerCase());
        break;
      case "button":
        if (action !== "click") break;
        if (it.confirm && confirm !== id) { confirm = id; rerender(); setTimeout(function () { if (confirm === id) { confirm = null; rerender(); } }, 4000); break; }
        confirm = null; tell(f.h, { type: "press", slot: f.slot, id: id }); rerender(); break;
      case "link": if (action === "click") tell(f.h, { type: "press", slot: f.slot, id: id }); break;
    }
    return true;
  }

  // st: the game's state. Shown on the bike selection (not behind a question / pop-up, not in the idle showcase)
  function dialogs(st) {
    var out = [];
    var ds = st && root.document ? (st.dialogs || []).filter(function (d) { return d.visible; }) : [];
    var page = ds.filter(function (d) { return SCREENS.test(d.name || ""); })[0];
    var usable = page && !(root.document.body.classList.contains("mx-showcase")) && !(ds.some(function (d) { return d.modal; }) && !(root.MXBThemeEnv && root.MXBThemeEnv.keepWidgets()));
    if (!page) { notify(false); return out; }
    notify(true, ctxOf(page));
    if (!usable) return out;
    if (root.MXBPlugins && root.MXBPlugins.isFloating() && !root.MXBPlugins.isSide()) return out;
    var blocks = plugins();
    if (!blocks.length) return out;
    var d;
    if (inline()) {
      d = { h: HANDLE, name: NAME, visible: 1, modal: 0, blocked: 0, own: true, items: buildBox(blocks) };
    } else {
      var second = ds.some(function (x) { return (x.items || []).some(function (it) { return /^id_back$/i.test(it.name || "") && !it.hidden && it.rect && it.rect[0] < 0.125; }); });
      d = { h: HANDLE, name: NAME, visible: 1, modal: 0, blocked: 0, own: true, items: buildButton(second) };
    }
    d.onAct = onAct;
    return [d];
  }

  if (root.document) root.document.addEventListener("wheel", function (e) {
    var el = e.target && e.target.closest && e.target.closest('.g-dlg[data-name="' + NAME + '" i]');
    if (!el || !flat.length) return;
    var s = scroll + (e.deltaY > 0 ? 1 : -1); if (s < 0) s = 0;
    if (s !== scroll) { scroll = s; rerender(); }
  }, { passive: true });

  root.MXBSlots = { NAME: NAME, HANDLE: HANDLE, dialogs: dialogs, changed: function () { rerender(); },
    init: function (r, send) { rerender = r || rerender; sendFn = send || sendFn; } };
  if (typeof module !== "undefined") module.exports = root.MXBSlots;
})(typeof window !== "undefined" ? window : globalThis);
