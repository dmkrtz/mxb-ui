/* MXB-UI - own dialog "idd_mxbui_plugins": the settings of other plugins (page "Plugins" in the game's Settings).
 *
 * Built like the game's dialogs (items with type, rect, colors ...) and rendered by the generic renderer, so themes
 * arrange it with themes/<name>/dialogs/idd_mxbui_plugins.html. The fixed parts (plugin dropdown, page list, footer)
 * are template elements; the rows of the plugin's settings are laid out inside the template element "mx_items_area"
 * (its position comes from the template - a theme decides where the rows go).
 * This file only builds the data (no DOM): MXBPluginsDialog.build(o) -> dialog. Behaviour: plugins.js.
 *   o = { plugins: [{h, name, version, author}], plugin: index, desc: parsed description (mxbui_plugin_api.h),
 *         page: page id, items: items of that page, scroll: first row, area: {x, y, w, h} (template pixels),
 *         capture: id of a key item waiting for a key, confirm: id of a button waiting for the 2nd click }
 */
(function (root) {
  "use strict";
  var T = { BUTTON: 1, TAB: 2, SPIN: 3, SLIDER: 4, CHECKBOX: 5, RADIO: 6, EDIT: 7, LIST: 8, PULL: 9, TEXT: 10, BITMAP: 11, DARKBOX: 12 };
  var NAME = "idd_mxbui_plugins", HANDLE = 0x7f00a002;
  var AREA = { x: 240, y: 170, w: 1340, h: 600 }, FOOTER = { x: 20, y: 790, w: 1040, h: 30 }, ROW = 30, ROWD = ROW;
  // the whole page (template element "mx_plugins_area", laid out by the plugin like the Menus page - the theme
  // places only this area): plugin / profile pickers on top, pages left, the rows right, footer and status at the bottom
  var PAGE = { x: 20, y: 130, w: 1560, h: 690 };
  function pageLayout(pa) {
    var lw = Math.min(200, Math.round(pa.w * 0.128)), top = 40, foot = 30, gap = 20, half = Math.round(pa.w / 3);
    return {
      head: { x: pa.x, y: pa.y, w: pa.w },
      pages: { x: pa.x, y: pa.y + top, w: lw, h: pa.h - top - foot - gap },
      area: { x: pa.x + lw + gap, y: pa.y + top, w: pa.w - lw - gap, h: pa.h - top - foot - gap },
      footer: { x: pa.x, y: pa.y + pa.h - foot, w: pa.w - half - gap, h: foot },
      status: { x: pa.x + pa.w - half, y: pa.y + pa.h - foot + 5, w: half }
    };
  }
  // layout of the plugin window / side menu from theme variables (template px; the editor's "Global styles" sets them):
  //   --mxw-row row height (30), --mxw-label label column in % (42), --mxw-tab tab height (30), --mxw-pad inner margin (10),
  //   --mxw-width width of the docked side menu (440)
  function windowLayout() {
    var L = { row: 30, label: 42, tab: 30, pad: 10, width: 440 };
    try {
      if (root.getComputedStyle && root.document && root.document.documentElement) {
        var cs = root.getComputedStyle(root.document.documentElement);
        Object.keys(L).forEach(function (k) { var v = parseFloat(cs.getPropertyValue("--mxw-" + k)); if (v > 0) L[k] = v; });
        if (!(parseFloat(cs.getPropertyValue("--mxw-pad")) >= 0 && cs.getPropertyValue("--mxw-pad").trim() !== "")) {   // inner margin: the modals' (chassis) unless set for the window
          var mp = parseFloat(cs.getPropertyValue("--modal-pad")); if (isNaN(mp)) mp = parseFloat(cs.getPropertyValue("--pop-pad")); if (mp >= 0) L.pad = mp;
        }
      }
    } catch (e) { /* defaults */ }
    L.row = Math.max(20, Math.min(60, L.row)); L.label = Math.max(20, Math.min(70, L.label)); L.tab = Math.max(20, Math.min(50, L.tab));
    L.pad = Math.max(0, Math.min(40, L.pad)); L.width = Math.max(320, Math.min(900, L.width));
    return L;
  }
  // own-flow themes (theme switch --own-flow: 1, widgets.js flowLayout): the window lives in the real screen's template pixels (1 px = --u), so the docked
  // window hugs the right edge and fills the height at any window shape. {w, h} in template px, or null (every other theme: the 1600 x 900 stage as before)
  // The same numbers as base.css: the page area is the Display ratio's (Settings > Interface; ratio.js: narrower than the window on a
  // wider screen), --u = the 16:9 stage in it / 1600 x the UI scale. right = the page area's right edge in template px (the docked
  // window hugs it - it hung at the monitor's edge with a 16:9 ratio on a 21:9 screen, and was short with a 4:3 ratio, 2026-12-14).
  function viewTpl() {
    try {
      var de = root.document && root.document.documentElement;
      if (!de || root.getComputedStyle(de).getPropertyValue("--own-flow").trim() !== "1") return null;
      var iw = root.innerWidth, ih = root.innerHeight, r = root.MXBRatio && root.MXBRatio.effective ? root.MXBRatio.effective() : 0;
      var pw = r > 0 ? Math.min(iw, ih * r) : iw, sc = parseFloat(de.style.getPropertyValue("--ui-scale")) || 1;
      var u = Math.min(pw, ih * 16 / 9) / 1600 * sc;
      return u > 0 ? { w: iw / u, h: ih / u, u: u, right: (iw + pw) / 2 / u } : null;
    } catch (e) { return null; }
  }
  var R = function (x, y, w, h) { return [x / 1600, (x + w) / 1600, y / 900, (y + h) / 900]; };
  var FONT = { fs: 0.02222, font: "main.fnt", align: 0 };
  var BLACK = 0xFF000000, GRAY = 0xFF505050, LIGHT = 0xFFF0F0F0;
  function base(o) { return Object.assign({ hidden: 0, disabled: 0 }, FONT, o); }
  // the same values as the game's own elements on its settings pages (recorded states)
  function text(name, txt, x, y, w, color, extra) { return base(Object.assign({ type: T.TEXT, name: name, text: txt, color: color || BLACK, back: 0, px: 0.00125, py: 0, rect: R(x, y, w, 20) }, extra)); }
  function heading(name, txt, x, y, w) { return base({ type: T.TEXT, name: name, text: txt, color: LIGHT, back: BLACK, px: 0.00625, py: 0, rect: R(x, y, w, 20) }); }
  // a square icon button without a sprite: base.css draws the icon (data-icon) as a mask in the theme's colour
  function iconBtn(name, x, y, tip, icon) {
    return base({ type: T.BUTTON, name: name, text: "", on: 0, s1: "", s2: "", s3: "", c1: LIGHT, c2: LIGHT, c3: LIGHT, px: 0, py: 0, align: 2,
      rect: R(x, y, 28, 28), tooltip: tip, icon: icon });
  }
  function button(name, txt, x, y, w, extra) {
    return base(Object.assign({ type: T.BUTTON, name: name, text: txt, on: 0, s1: "button1.tga", s2: "button2.tga", s3: "button3.tga",
      c1: LIGHT, c2: LIGHT, c3: LIGHT, px: 0.00625, py: 0.00556, align: 1, rect: R(x, y, w, 30) }, extra));
  }
  function pull(name, entries, sel, x, y, w, extra) {
    return base(Object.assign({ type: T.PULL, name: name, open: 0, noSel: 0, search: 0, sel: sel, visRows: 10, color: 0xFF3C3C3C, back: 0xFFDCDCDC,
      pullBack: 0xC8000000, pullC1: 0xFFFFFFFF, pullC2: 0xFF28C8F0, box: [(x + 20) / 1600, (x + w) / 1600, y / 900, (y + 20) / 900],
      arrowRect: [x / 1600, (x + 20) / 1600, y / 900, (y + 20) / 900], fs: 0.02, px: 0.00313, py: 0.00111,
      text: entries[sel] !== undefined ? entries[sel] : "", entries: entries, rect: R(x, y, w, 20) }, extra));
  }
  function spin(name, txt, x, y, w, extra) {
    return base(Object.assign({ type: T.SPIN, name: name, text: txt,
      b1: { rect: R(x, y, 20, 20), hover: 0, down: 0, s1: "arrow_lf1.tga", s2: "arrow_lf2.tga", s3: "arrow_lf3.tga" },
      b2: { rect: R(x + 20, y, 20, 20), hover: 0, down: 0, s1: "arrow_rg1.tga", s2: "arrow_rg2.tga", s3: "arrow_rg3.tga" },
      layout: 0, btnSize: 0.0125, color: 0xFF282828, px: 0.02812, py: 0, rect: R(x, y, w, 20) }, extra));
  }
  function checkbox(name, txt, on, x, y, w, extra) {
    return base(Object.assign({ type: T.CHECKBOX, name: name, checked: on ? 1 : 0, text: txt, s1: "check1.tga", s2: "check2.tga",
      spx: 0, spy: 0, ssx: 0.0125, ssy: 0.02222, color: 0xFF3C3C3C, px: 0.01562, py: 0, rect: R(x, y, w, 20) }, extra));
  }
  function slider(name, value, count, x, y, w, extra) {
    return base(Object.assign({ type: T.SLIDER, name: name, value: value, count: count, min: 0, max: 1, readonly: 0, inactive: 0, vertical: 0, arrows: 1,
      knob: 0.0125, pos: count ? value / count : 0, s1: "slider_box.tga", s2: "slider.tga", track: [(x + 20) / 1600, (x + w - 20) / 1600, y / 900, (y + 20) / 900],
      b1: { rect: R(x, y, 20, 20), hover: 0, down: 0, s1: "slider_lf1.tga", s2: "slider_lf2.tga", s3: "slider_lf3.tga" },
      b2: { rect: R(x + w - 20, y, 20, 20), hover: 0, down: 0, s1: "slider_rg1.tga", s2: "slider_rg2.tga", s3: "slider_rg3.tga" },
      rect: R(x, y, w, 20) }, extra));
  }
  function edit(name, value, maxlen, x, y, w, extra) {
    return base(Object.assign({ type: T.EDIT, name: name, text: value, password: 0, focused: 0, readonly: 0, multiline: 0, maxlen: maxlen || 99,
      c1: 0xFF3C3C3C, c2: BLACK, back: 0xFFDCDCDC, fs: 0.02, px: 0.00313, py: 0.00111, rect: R(x, y, w, 20) }, extra));
  }
  function list(name, rows, sel, x, y, w, h) {
    return base(Object.assign(root.MXBTable.style(), { type: T.LIST, name: name, selectable: 1, count: rows.length, scroll: 0, visRows: Math.floor((h) / 20), rowH: 0.02222,
      sortbar: 0, sortbarH: 0, sortCol: -1, sortDesc: 0, sortFlag: 0,
      fit: 0, sbw: 20 / 1600,
      sb: { rect: R(x + w - 20, y, 20, h), inactive: 0, knob: 0.02222, pos: 0, s1: "scroll_box.tga", s2: "scroll.tga" },
      sel: sel, rows: rows, cols: [{ w: w / 1600, type: 0, label: "" }], fs: 0.02, px: 0.00125, py: 0.00111, rect: R(x, y, w, h) }));   // colours: the standard table look (table.js)
  }

  // ---- the rows of one page: a label column and a control column inside the area
  // text width in template px: the real width in the game font (MXBFont, once loaded), else an estimate
  function textW(t, fs) {
    var F = root.MXBFont;
    if (F && F.width) { try { var w = F.width("main.fnt", String(t), fs); if (w > 0) return w; } catch (e) { /* estimate */ } }
    return String(t).length * fs * 0.55;
  }
  // wrap to a width in template px; the first line may have its own (shorter) width. Long single words are not cut.
  function wrapPx(s, maxW, fs, firstW) {
    fs = fs || 20; var out = [], line = "";
    String(s || "").split(/\s+/).filter(Boolean).forEach(function (w) {
      var avail = out.length ? maxW : (firstW || maxW), t = line ? line + " " + w : w;
      if (line && textW(t, fs) > avail) { out.push(line); line = w; } else line = t;
    });
    if (line) out.push(line);
    return out.length ? out : [""];
  }
  function wrap(s, n) {   // (estimate by characters - kept for callers without a width)
    var out = [], line = "";
    String(s || "").split(/\s+/).forEach(function (w) { if ((line + " " + w).trim().length > n && line) { out.push(line); line = w; } else line = (line + " " + w).trim(); });
    if (line) out.push(line);
    return out.length ? out : [""];
  }
  // scrollbar of the rows (like the game's lists: track scroll.tga, knob scroll_box.tga): mouse (plugins.js) and wheel
  function scrollbar(area, height, scroll, maxScroll, rowH) {   // type 13: the same scrollbar as the lists (one style for all)
    var vis = Math.floor(area.h / (rowH || ROW));
    return [base({ type: 13, name: "mx_sb", count: maxScroll + vis, vis: vis, top: scroll,
      sb: { knob: 0.02222, s1: "scroll_box.tga", s2: "scroll.tga" }, rect: R(area.x + area.w - 20, area.y, 20, area.h) })];
  }
  // the plugin dropdown: our own plugins first (plugins.js sorts them), a separator line, then the others
  var OFFICIAL = ["mxb-ui", "tracktalk", "mxb-fixes"], SEP = "\u2014\u2014\u2014\u2014\u2014\u2014";
  function official(p) { return !!p && OFFICIAL.indexOf(p.id) >= 0; }
  function sepAt(plugins) { var n = plugins.filter(official).length; return n > 0 && n < plugins.length ? n : -1; }   // (index of the separator line, -1 = none)
  function pickNames(plugins) { var a = plugins.map(function (q) { return q.name; }), s = sepAt(plugins); if (s >= 0) a.splice(s, 0, SEP); return a; }
  function pickIndex(plugins, cur) { var s = sepAt(plugins); return s >= 0 && cur >= s ? cur + 1 : cur; }
  function pickPlugin(plugins, shown) { var s = sepAt(plugins); if (s < 0) return shown; if (shown === s) return -1; return shown > s ? shown - 1 : shown; }   // (the separator: -1)
  function rows(o, area) {
    var ROW = o.rowH || ROWD;   // (plugin window / side menu: theme variable --mxw-row)
    // o.ink: light text for a dark background (the slot box in the bike selection, slots.js); without it the dark text of the light window
    var INK = o.ink || BLACK, DIM = o.ink ? 0xFFB4B4B4 : GRAY, ITEXT = o.ink || 0xFF3C3C3C;
    // narrow area (the floating window): one column - each label on its own line(s), its control below in the full
    // width, long labels wrap instead of being cut
    // (mockup: label left, control right also in the window - only very narrow windows stack)
    var stacked = area.w < 360, narrow = area.w < 600;
    var labelW = stacked ? area.w - 20 : Math.min(440, Math.round(area.w * (o.labelPct || 42) / 100));
    var cx = stacked ? area.x + 10 : area.x + labelW + 10, cw = stacked ? area.w - 20 : Math.min(360, area.w - labelW - 20);
    var chars = Math.max(20, Math.floor((area.w - 20) / 11));   // characters per line of the game font (about 11 px)
    var labelChars = Math.max(10, Math.floor((labelW - 10) / 11));
    // steppers in the window: a light box with the arrows at its ends and the value centred (◀ value ▶)
    // controls as wide as their text needs (translated; ~12.5 px per character of the game font) - from the usual width up to the
    // area's right edge; what still does not fit runs back and forth in its field (widgets.js: a text wider than its field)
    var trT = function (t) { return root.MXB && root.MXB.tr ? root.MXB.tr(String(t)) : String(t); };
    var growW = function (texts, extra) {
      var need = 0; (texts || []).forEach(function (t) { need = Math.max(need, Math.round(trT(t).length * 12.5)); });
      return Math.max(cw, Math.min(need + (extra || 0), area.x + area.w - 30 - cx));
    };
    var stepper = function (n, txt, all) {
      var sw = stacked ? cw : growW(all || [txt], 70);   // (the arrows and the space before the text)
      if (!o.boxed) return [spin(n, txt, cx, 0, sw)];
      return [base({ type: T.DARKBOX, name: n + "_box", color: 0xFFDCDCDC, rect: R(cx, 0, sw, 20) }),
        spin(n, txt, cx, 0, sw, { layout: 1, align: 2, px: 0, b2: { rect: R(cx + sw - 20, 0, 20, 20), hover: 0, down: 0, s1: "arrow_rg1.tga", s2: "arrow_rg2.tga", s3: "arrow_rg3.tga" } })];
    };
    var SP = 8;   // the spacing unit of the page
    var out = [], y = 0, items = o.items || [], lastBtn = null;   // (lastBtn: the row of the button before - "inline" buttons follow it)
    items.forEach(function (it, k) {
      if (!it || typeof it !== "object") return;
      if (it.type !== "button") lastBtn = null;
      var n = "pi_" + k, off = it.enabled === false, tip = it.tooltip ? String(it.tooltip) : "";
      // (the label translated as a whole before it is broken into lines: "Microphone device" became "Mikrofon" + "device:")
      var lbl = (it.modified ? "* " : "")   /* the game font has no bullet */ + (root.MXB && root.MXB.tr ? root.MXB.tr(String(it.label || "")) : String(it.label || ""));
      var put = function (list, h) { list.forEach(function (e) { e._row = y; e._h = h || ROW; out.push(e); }); y += h || ROW; };
      var common = function (e) { if (off) e.disabled = 1; if (tip) e.tooltip = tip; e._item = k; return e; };
      var label = function () {
        if (!stacked) {   // long labels: the first lines as rows of their own, the last one next to the control
          var ll = wrapPx(lbl + (lbl ? ":" : ""), labelW - 6, 20);
          ll.slice(0, -1).forEach(function (l, i) { put([common(Object.assign(text(n + "_label" + (i + 1), l, area.x + 10, 0, labelW, off ? DIM : INK), { noTranslate: 1 }))], 22); });
          return common(Object.assign(text(n + "_label", ll[ll.length - 1], area.x + 10, 0, labelW, off ? DIM : INK), { noTranslate: 1 }));
        }
        // stacked: the label's lines as rows of their own (put now), the control follows in the next row
        wrapPx(lbl + (lbl ? ":" : ""), labelW - 6, 20).forEach(function (l, i) { put([common(Object.assign(text(n + "_label" + (i ? i : ""), l, area.x + 10, 0, labelW, off ? DIM : INK), { noTranslate: 1 }))], 24); });
        return null;
      };
      var row = function (list, h) { put(list.filter(Boolean), h); };
      switch (it.type) {
        // one rhythm for every page (SP): a heading has 2 SP above (not the first) and 1 SP below; notes, buttons and previews end
        // with 1 SP; value rows are ROW high. Before: headings sat on the text above them, buttons reached 5 px into the row above.
        case "heading": if (y > 0) y += 2 * SP; put([heading(n, String(it.label || ""), area.x, 0, area.w)], 20 + SP); break;
        // (translated as a whole first, then broken into lines - a line alone is no known text)
        case "note": wrapPx(root.MXB && root.MXB.tr ? root.MXB.tr(String(it.text || "")) : it.text, area.w - 24, 20).forEach(function (l, i) { put([Object.assign(text(n + "_" + i, l, area.x + 10, 0, area.w - 20, DIM), { noTranslate: 1 })], 22); }); y += SP; break;
        case "toggle": {
          // the check box text starts 25 px right of the box; further lines align with it
          var tw = (narrow ? area.w - 20 : labelW + cw), tl = wrapPx(lbl, tw - 36, 20);
          put([common(Object.assign(checkbox(n, tl[0], !!it.value, area.x + 10, 0, tw), { noTranslate: 1 }, o.ink ? { color: o.ink } : {}))], tl.length > 1 ? 24 : ROW);
          tl.slice(1).forEach(function (l, i) { put([common(Object.assign(text(n + "_more" + i, l, area.x + 40, 0, tw - 30, off ? DIM : ITEXT), { noTranslate: 1 }))], i === tl.length - 2 ? ROW : 24); });
          break;
        }
        case "choice": {
          var opts = (it.options || []).map(String), v = Math.max(0, Math.min(opts.length - 1, +it.value || 0));
          // (all options count for the width: the field keeps its size while the player steps through them)
          row([label()].concat((opts.length > 2 || it.style === "dropdown") && it.style !== "arrows" ? [common(pull(n, opts, v, cx, 0, stacked ? cw : growW(opts, 40)))] : stepper(n, opts[v] || "", opts).map(common)));
          break;
        }
        case "number": {
          var txt = it.text !== undefined ? String(it.text) : String(it.value);
          if (it.slider && it.max > it.min && it.step > 0) {
            var count = Math.min(1000, Math.round((it.max - it.min) / it.step)), idx = Math.round(((+it.value || 0) - it.min) / it.step);
            row([label(), common(slider(n, Math.max(0, Math.min(count, idx)), count, cx, 0, cw - 110)), common(text(n + "_value", txt, cx + cw - 100, 0, 100, DIM))]);
          } else row([label()].concat(stepper(n, txt).map(common)));
          break;
        }
        case "meter": {   // a live level (0..100) as a bar like the game's input displays; mark = a threshold line (e.g. voice activation)
          // (the text right of the bar: wider for a longer one - "TrackTalk ist aus" - the bar gives way)
          var mtx = it.text !== undefined ? String(root.MXB && root.MXB.tr ? root.MXB.tr(String(it.text)) : it.text) : "", tw = it.text !== undefined ? Math.round(cw / 2) : 100;   // (a fixed width: the live value changes in place, plugins.js livePatch)
          var mv = Math.max(0, Math.min(100, +it.value || 0)), bw = cw - tw - 10, fill = Math.round(bw * mv / 100);
          var parts = [base({ type: T.DARKBOX, name: n + "_bar", color: 0xFF6E6E6E, rect: R(cx, 6, bw, 10) })];
          parts.push(base({ type: T.DARKBOX, name: n + "_fill", color: it.on ? 0xFF3CB450 : 0xFF283CF0, raw: 1, rect: R(cx, 6, Math.max(fill, 0.001), 10) }));   // (always there, also at 0: plugins.js livePatch sets its width)   // (raw: the level colour is the content - dark themes must not convert it)   // (green while it would send)
          if (it.mark !== undefined && it.mark !== null) parts.push(base({ type: T.DARKBOX, name: n + "_mark", color: BLACK, rect: R(cx + Math.round(bw * Math.max(0, Math.min(100, +it.mark)) / 100) - 1, 2, 3, 18) }));
          parts.push(Object.assign(text(n + "_value", it.text !== undefined ? mtx : mv + " %", cx + cw - tw, 0, tw, GRAY), { noTranslate: 1 }));
          row([label()].concat(parts.map(common)));
          break;
        }
        case "stepper": row([label()].concat(stepper(n, String(it.text || "")).map(common))); break;
        case "text": row([label(), common(edit(n, String(it.value || ""), it.maxlen, cx, 0, cw))]); break;
        case "color": {
          var c = /^#[0-9a-f]{6}$/i.test(it.value || "") ? it.value : "#000000";
          var sw = parseInt(c.substr(1, 2), 16) | (parseInt(c.substr(3, 2), 16) << 8) | (parseInt(c.substr(5, 2), 16) << 16);
          var parts = [label()].filter(Boolean);
          if (Array.isArray(it.palette) && it.palette.length) {
            var pal = it.palette.map(String), pi = Math.max(0, pal.indexOf(c));
            parts.push(common(pull(n, pal, pi, cx + 30, 0, cw - 30)));
          } else parts.push(common(edit(n, c, 7, cx + 30, 0, 110)));
          parts.push(base({ type: T.DARKBOX, name: n + "_swatch", raw: 1, color: (0xFF000000 | sw) >>> 0, rect: R(cx, 0, 20, 20) }));
          row(parts);
          break;
        }
        case "key": {   // like the game's Options > Input: the action left (no colon), its binding as grey text centred in the right
          // column (left-aligned) - a button without a surface, the whole column clickable; plugins.js (decorate) shows the
          // key / pad icon instead of the text
          var cap = o.capture === it.id;
          var kl = common(Object.assign(text(n + "_label", lbl, area.x + 10, 0, labelW, off ? DIM : INK), { noTranslate: 1 }));
          var kb = common(button(n, cap ? "Press a key / button" : String(it.text || "-"), cx, 0, cw, { s1: "", s2: "", s3: "", c1: GRAY, c2: BLACK, c3: 0xFFB42D2D, px: 0.00313, py: 0, align: 0, rect: R(cx, 0, cw, 20) }));
          row([kl, kb]); break;
        }
        case "button": {
          var bt = o.confirm === it.id ? "Click again: " + String(it.confirm || "") : String(it.label || "");
          if (narrow) {   // full width; a text longer than that gets a smaller font instead of being cut ("...usblenden und Bike jetzt umkreisen")
            var nw = area.w - 20, nneed = Math.round(textW(trT(bt), 20)) + 30;
            put([common(button(n, bt, area.x + 10, 0, nw, nneed > nw ? { fs: Math.max(0.015, 0.02222 * nw / nneed), noTranslate: 1, text: trT(bt) } : null))], 30 + SP); lastBtn = null; break;
          }
          // as wide as its (translated) text needs - never cut; "inline": next to the button before in the same row while it fits
          var need = Math.round(textW(trT(bt), 20)) + 44, right = area.x + area.w - 30;
          if (it.inline && lastBtn && lastBtn.x + 10 + need <= right) {
            var ib = common(button(n, bt, lastBtn.x + 10, 0, need)); ib._row = lastBtn.row; ib._h = 30 + SP; out.push(ib);
            lastBtn.x += 10 + need; break;
          }
          var bw = Math.min(area.w - 20, Math.max(it.inline || (items[k + 1] && items[k + 1].inline) ? 0 : Math.max(cw, 300), need));
          lastBtn = { x: area.x + 10 + bw, row: y };
          put([common(button(n, bt, area.x + 10, 0, bw))], 30 + SP);
          break;
        }
        case "link": { var lt = String(it.text || it.label || ""); row([label(), common(button(n, lt, cx, 0, stacked ? cw : Math.max(cw, Math.min(Math.round(textW(trT(lt), 20)) + 44, area.x + area.w - 30 - cx))))], 30 + SP); break; }
        case "qcpreview": {   // quick chat: the overview of the four groups (quickchat.js draws into this box)
          var qh = Math.max(120, +it.height || 220);
          put([base({ type: T.DARKBOX, name: "bc_qc_preview", color: 0xFF202428, rect: R(area.x + 10, 0, area.w - 40, qh) })], qh + SP);
          break;
        }
        case "chatpreview": {   // better chat: the live preview (betterchat.js draws into this box)
          var ph = Math.max(80, +it.height || 200);
          put([base({ type: T.DARKBOX, name: "bc_chat_preview", color: 0xFF303438, rect: R(area.x + 10, 0, area.w - 40, ph) })], ph + SP);
          break;
        }
        default: break;   // unknown types (newer plugins): left out
      }
    });
    return { list: out, height: y };
  }

  function build(o) {
    o = Object.assign({ plugins: [], plugin: 0, desc: null, page: "", items: [], scroll: 0, area: AREA }, o || {});
    // o.pageArea: the theme's "mx_plugins_area" -> everything laid out inside it; without it (older themes that place every
    // element themselves): the fixed places, rows in o.area / footer in o.footer
    var L = o.pageArea ? pageLayout(o.pageArea) : null;
    var area = L ? L.area : (o.area || AREA), d = o.desc || {}, plugins = o.plugins || [], p = plugins[o.plugin];
    var hx = L ? L.head.x : 20, hy = L ? L.head.y : 130, hw = L ? L.head.w : 1560, lw = L ? L.pages.w : 200;
    // the version / author text ends before "Profile:" (a plugin with profiles) - in a narrower page area its box ran under that label
    var hasProf = !!(d.profiles && Array.isArray(d.profiles.list) && d.profiles.list.length), infoX = hx + 120 + Math.round(hw * 0.27);
    var infoW = Math.round(hw * 0.32);
    if (hasProf) infoW = Math.max(60, Math.min(infoW, hx + hw - Math.round(hw * 0.244) - 120 - 10 - infoX));
    var items = [
      base({ type: T.BITMAP, name: "ID_BITMAP", sprite: "dialog1580x700t.tga", rect: [0.00625, 0.99375, 0.13333, 0.91111] }),   // like the settings pages
      base({ type: T.BITMAP, name: "mx_plugins_area", rect: R(o.pageArea ? o.pageArea.x : PAGE.x, o.pageArea ? o.pageArea.y : PAGE.y, o.pageArea ? o.pageArea.w : PAGE.w, o.pageArea ? o.pageArea.h : PAGE.h) }),   // (template: position)
      text("mx_plugin_label", "Plugin:", hx, hy, 100),
      pull("mx_plugin_pick", plugins.length ? pickNames(plugins) : ["(none)"], plugins.length ? pickIndex(plugins, o.plugin) : 0, hx + 100, hy, Math.round(hw * 0.27), plugins.length ? {} : { disabled: 1 }),
      text("mx_plugin_info", p ? [p.version ? "Version " + p.version : "", p.author ? "by " + p.author : ""].filter(Boolean).join("  -  ") : "", hx + 120 + Math.round(hw * 0.27), hy, infoW, GRAY),
      base({ type: T.BITMAP, name: "mx_items_area", rect: R(L ? area.x : AREA.x, L ? area.y : AREA.y, L ? area.w : AREA.w, L ? area.h : AREA.h) })   // where the rows go
    ];
    if (d.profiles && Array.isArray(d.profiles.list) && d.profiles.list.length) {
      var pw = Math.round(hw * 0.244);
      items.push(text("mx_profile_label", String(d.profiles.label || "Profile") + ":", hx + hw - pw - 120, hy, 120));
      items.push(pull("mx_profile_pick", d.profiles.list.map(String), Math.max(0, +d.profiles.active || 0), hx + hw - pw, hy, pw));
    }
    // pages (left list) with optional group headings
    // (the names in the interface language: list cells are not translated when drawn - names, values - so here; "[page] <name>" in a
    // language pack translates a page name apart from the same word elsewhere, i18n.js trCtx)
    var trp = function (t) { return root.MXB && root.MXB.trCtx ? root.MXB.trCtx("page", t) : t; };
    var pages = Array.isArray(d.pages) ? d.pages : [], prow = [], selRow = -1, lastGroup = null;
    pages.forEach(function (pg, i) {
      if (pg.group && pg.group !== lastGroup) { prow.push({ i: prow.length, d: 0, c: [{ k: GRAY, v: 0, t: trp(String(pg.group)).toUpperCase() }], _group: true, skip: true }); lastGroup = pg.group; }   // heading row: skip = not chosen by the keyboard/pad
      if (pg.id === o.page) selRow = prow.length;
      prow.push({ i: prow.length, d: 0, c: [{ k: BLACK, v: 0, t: (pg.group ? "  " : "") + trp(String(pg.label || pg.id)) }], _page: pg.id });
    });
    if (p) items.push(list("mx_pages", prow, selRow, L ? L.pages.x : 20, L ? L.pages.y : 170, lw, L ? L.pages.h : 600));
    // rows of the current page, scrolled
    var r = rows(o, area);
    if (r.height > area.h) { area = Object.assign({}, area, { w: area.w - 26 }); r = rows(o, area); }   // room for the scrollbar
    var maxScroll = Math.max(0, Math.ceil((r.height - area.h) / ROW)), scroll = Math.max(0, Math.min(maxScroll, o.scroll || 0)), top = scroll * ROW;
    r.list.forEach(function (e) {
      // (a tall element - e.g. the chat preview - whose top is scrolled out: still shown, cut off at the area's top; before, it
      // vanished and left a hole)
      var y = e._row - top, hh = e._h || ROW, cut = 0;
      if (y < 0 && hh > ROW && y + hh > ROW) cut = -y; else if (y < 0 || y + 20 > area.h) return;
      if (cut) e.clipTop = cut;
      var dy = area.y + y + 5;   // rows: 20 px controls in 30 px rows
      { var eh = (e.rect[3] - e.rect[2]) * 900, over = (y + 5 + e.rect[2] * 900 + eh) - area.h; if (over > 0 && eh > ROW) e.clipBottom = over; }   // (and at the bottom)
      e.rect = [e.rect[0], e.rect[1], (e.rect[2] * 900 + dy) / 900, (e.rect[3] * 900 + dy) / 900];
      ["b1", "b2"].forEach(function (k) { if (e[k] && e[k].rect) e[k] = Object.assign({}, e[k], { rect: [e[k].rect[0], e[k].rect[1], (e[k].rect[2] * 900 + dy) / 900, (e[k].rect[3] * 900 + dy) / 900] }); });
      ["box", "arrowRect", "track"].forEach(function (k) { if (e[k]) e[k] = [e[k][0], e[k][1], (e[k][2] * 900 + dy) / 900, (e[k][3] * 900 + dy) / 900]; });
      delete e._row; delete e._h;
      items.push(e);
    });
    if (!p) items.push(text("mx_empty", "No plugin uses this page yet. Plugins that support MXB-UI show their settings here.", area.x + 10, area.y + 5, area.w - 20, GRAY));
    else if (!r.list.length) items.push(text("mx_empty", o.desc ? "Nothing to set on this page." : "Waiting for " + p.name + " ...", area.x + 10, area.y + 5, area.w - 20, GRAY));
    if (maxScroll > 0) items = items.concat(scrollbar(Object.assign({}, area, { w: area.w + 26 }), r.height, scroll, maxScroll));
    // footer: the plugin's actions and status
    // footer: the plugin's buttons inside "mx_footer" (template: position), each as wide as its label (~14 px per character)
    var fa = L ? L.footer : (o.footer || FOOTER), ax = fa.x;
    items.push(base({ type: T.BITMAP, name: "mx_footer", rect: L ? R(fa.x, fa.y, fa.w, fa.h) : R(FOOTER.x, FOOTER.y, FOOTER.w, FOOTER.h) }));
    (Array.isArray(d.actions) ? d.actions : []).slice(0, 5).forEach(function (a, i) {
      var lbl = String(a.label || a.id), w = Math.max(200, Math.min(420, lbl.length * 14 + 50));
      if (ax + w > fa.x + fa.w) return;
      items.push(button("mx_act_" + i, lbl, ax, fa.y, w)); ax += w + 10;
    });
    if (d.status) items.push(text("mx_status", String(d.status), L ? L.status.x : 1080, L ? L.status.y : 795, L ? L.status.w : 500, GRAY, { align: 1 }));
    return { h: HANDLE, name: NAME, visible: 1, modal: 0, blocked: 0, own: true, items: items, maxScroll: maxScroll, scroll: scroll };
  }
  // ---- the plugin window "idd_mxbui_window" (one window for menus and riding, not editable): the rows
  // of the selected plugin / page in a window that docks to the right edge (full height, slides in) or floats - moved by its
  // title, resized at its corner. Same logic in the menus and while riding (plugins.js keeps one dock state for each).
  // It is built from code and filled through the API / module logic, there is no theme template; its look is the standard
  // dialog / popup look (panel surface, --pop-* of the Popups style), its parts the standard elements (buttons, tabs ...).
  var FNAME = "idd_mxbui_window", FHANDLE = 0x7f00a004, SWIN = { x: 1600 - 440, y: 80, w: 440, h: 790 };   // docked: between the game's header and bottom bar
  function buildFloat(o) {
    o = Object.assign({ plugins: [], plugin: 0, desc: null, page: "", items: [], scroll: 0 }, o || {});
    var L = windowLayout(), RH = L.row; o.rowH = RH; o.labelPct = L.label;
    var V = viewTpl();   // (own-flow: the real screen; else null)
    var w = o.win || (V ? { x: Math.round(V.right) - L.width, y: SWIN.y, w: L.width, h: Math.round(V.h) - SWIN.y - 30 } : { x: 1600 - L.width, y: SWIN.y, w: L.width, h: SWIN.h }), undocked = !!o.win;   // o.win = the undocked rectangle
    var d = o.desc || {}, plugins = o.plugins || [], p = plugins[o.plugin];
    var pages = Array.isArray(d.pages) ? d.pages : [], pi = Math.max(0, pages.findIndex(function (x) { return x.id === o.page; }));
    // pages as tabs (mockup 2026-12-07: "Scene | Music"), the dropdown only for many pages or grouped pages
    var tabs = pages.length > 1 && pages.length <= 4 && !pages.some(function (x) { return x.group; });
    var areaTop = tabs ? 74 + L.tab + 8 : 100, bottom = 34;   // rows below the tabs, the footer note under the rows
    var area = { x: w.x + L.pad, y: w.y + areaTop, w: w.w - 2 * L.pad, h: w.h - areaTop - bottom };
    o.area = area;   // (elements as in the game: spinners with the arrows on the left, no box - the mockup's boxed steppers were dropped)
    var items = [
      base({ type: T.BITMAP, name: "ID_BITMAP", sprite: "dialog440x470.tga", rect: R(w.x, w.y, w.w, w.h) }),
      base(Object.assign({ type: T.TEXT, name: "mxf_title", text: "Plugin settings", color: BLACK, back: 0, px: 0.00625, py: 0, rect: R(w.x, w.y + 8, w.w, 24) }, undocked ? { tooltip: "Drag to move" } : {})),
      // Undock / Close: two icon buttons top right in the title row (base.css draws the icons in the theme's title colour); the plugin
      // dropdown takes the whole width below
      iconBtn("mxf_dock", w.x + w.w - 74, w.y + 6, undocked ? "Dock (back to the right edge)" : "Undock (a window you can move and resize)", undocked ? "dock" : "undock"),
      iconBtn("mxf_close", w.x + w.w - 38, w.y + 6, "Close", "close"),
      pull("mx_plugin_pick", plugins.length ? pickNames(plugins) : ["(none)"], plugins.length ? pickIndex(plugins, o.plugin) : 0, w.x + 10, w.y + 45, w.w - 20, plugins.length ? {} : { disabled: 1 }),
      base({ type: T.BITMAP, name: "mxf_area", rect: R(area.x, area.y, area.w, area.h) })
    ];
    if (undocked) items.push(base({ type: T.BITMAP, name: "mxf_grip", rect: R(w.x + w.w - 20, w.y + w.h - 20, 18, 18), tooltip: "Drag to resize" }));
    var trp = function (t) { return root.MXB && root.MXB.trCtx ? root.MXB.trCtx("page", String(t)) : t; };
    if (tabs) {   // pages as the game's own tabs (tabh1 / tabh2, like the tabs of the settings): side by side, no gaps, text left;
      // light text on the inactive tab, black on the active one - the theme styles them like every other tab
      var tw = (w.w - 2 * L.pad) / pages.length;
      pages.forEach(function (pg, i) {
        items.push(base({ type: T.TAB, name: "mxf_tab_" + i, group: 0, active: i === pi ? 1 : 0, text: trp(pg.label || pg.id), noTranslate: 1, s1: "tabh1.tga", s2: "tabh2.tga",
          c1: LIGHT, c2: BLACK, align: 0, px: 0.00625, py: (L.tab - 20) / 2 / 900, rect: R(w.x + L.pad + i * tw, w.y + 74, tw, L.tab) }));
      });
    } else {   // (page names translated here, with their context - "[page] Talking"; noTranslate: not once more as plain texts)
      items.push(pull("mxf_page", pages.length ? pages.map(function (x) { return (x.group ? trp(x.group) + ": " : "") + trp(x.label || x.id); }) : ["-"], pages.length ? pi : 0, w.x + 10, w.y + 72, w.w - 20, pages.length ? { visRows: 16, noTranslate: 1 } : { disabled: 1 }));
    }
    if (p && p.id === "mxb-ui") items.push(text("mxf_saved", "Changes are saved automatically.", w.x + 12, w.y + w.h - 28, w.w - 40, GRAY, { fs: 0.01778 }));
    var r = rows(o, area);
    if (r.height > area.h) { area = Object.assign({}, area, { w: area.w - 26 }); r = rows(o, area); }   // room for the scrollbar
    var maxScroll = Math.max(0, Math.ceil((r.height - area.h) / RH)), scroll = Math.max(0, Math.min(maxScroll, o.scroll || 0)), top = scroll * RH;
    r.list.forEach(function (e) {
      var y = e._row - top, hh = e._h || RH, cut = 0;   // (a tall element scrolled partly out: shown, cut off - see above)
      if (y < 0 && hh > RH && y + hh > RH) cut = -y - (RH - 20) / 2; else if (y < 0 || y + 20 > area.h) return;
      if (cut > 0) e.clipTop = cut;
      var dy = area.y + y + (RH - 20) / 2;
      { var eh2 = (e.rect[3] - e.rect[2]) * 900, over2 = (y + (RH - 20) / 2 + e.rect[2] * 900 + eh2) - area.h; if (over2 > 0 && eh2 > RH) e.clipBottom = over2; }   // (controls 20 high, centred in the row)
      e.rect = [e.rect[0], e.rect[1], (e.rect[2] * 900 + dy) / 900, (e.rect[3] * 900 + dy) / 900];
      ["b1", "b2"].forEach(function (k) { if (e[k] && e[k].rect) e[k] = Object.assign({}, e[k], { rect: [e[k].rect[0], e[k].rect[1], (e[k].rect[2] * 900 + dy) / 900, (e[k].rect[3] * 900 + dy) / 900] }); });
      ["box", "arrowRect", "track"].forEach(function (k) { if (e[k]) e[k] = [e[k][0], e[k][1], (e[k][2] * 900 + dy) / 900, (e[k][3] * 900 + dy) / 900]; });
      delete e._row; delete e._h;
      items.push(e);
    });
    if (!p) items.push(text("mx_empty", "No plugin uses this window yet.", area.x + 10, area.y + 5, area.w - 20, GRAY));
    if (maxScroll > 0) items = items.concat(scrollbar(Object.assign({}, area, { w: area.w + 26 }), r.height, scroll, maxScroll, RH));
    return { h: FHANDLE, name: FNAME, visible: 1, modal: 0, blocked: 0, own: true, chassis: true, items: items, maxScroll: maxScroll, scroll: scroll };
  }
  root.MXBPluginsDialog = { rows: rows, scrollbar: scrollbar, text: text, base: base, R: R, viewTpl: viewTpl, pickNames: pickNames, pickIndex: pickIndex, pickPlugin: pickPlugin, OFFICIAL: OFFICIAL, NAME: NAME, HANDLE: HANDLE, AREA: AREA, FOOTER: FOOTER, PAGE: PAGE, ROW: ROW, build: build,
    WINDOW: { NAME: FNAME, HANDLE: FHANDLE, DOCKED: SWIN, build: buildFloat } };
  if (typeof module !== "undefined") module.exports = root.MXBPluginsDialog;   // node: editor build (tools/own_dialogs.js)
})(typeof window !== "undefined" ? window : globalThis);
