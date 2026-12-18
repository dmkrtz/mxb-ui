/* MXB-UI - popup module: one call for every own popup (like SweetAlert):
 *   MXBPopup.build({
 *     name, handle,                                   // dialog name / handle (own handles 0x7F00A0xx)
 *     title: "Update available",
 *     text: "One line or several" | ["line 1", "line 2"],   // long lines wrap, the box grows
 *     checks: { heading, cols, items: [{ name, text, checked }] },   // check boxes in rows of "cols" (optional; action "set", 0 / 1) - the game's
 *                                                           // check box, so the theme's / player's check box settings apply
 *     selects: [{ name, label, entries, sel, heading, disabled }],   // form rows: label + dropdown list (optional; action "pick", index);
 *                                                           // heading: a section line above it
 *     image: { name, url, w, h },                           // a picture (e.g. a theme's preview.png) below the form rows (template px)
 *     inputs: [{ name, label, value, password, maxlen, rows, heading, newlines }],   // newlines: Enter = line break (rows > 1)   // form rows: label + input field (optional); rows > 1: a
 *                                                           // multi-line field; no label: the full width; heading: a line above it
 *   "heading" starts a section: a left-aligned line with more space above it (theme: --modal-section-gap)
 *     options: [{ name, text, checked, disabled, heading }],          // check boxes below the input fields, one per row (optional; e.g. "Send a screenshot");
 *                                                           // heading: a section line above it
 *     tabs: { heading, items: [{ name, text, checked }] },   // a row of radio buttons right under the text lines - the choices of a view ("Mine | All"),
 *                                                           // like the check boxes in the theme's look (optional; action "select")
 *     (an input with late: true comes after the options - e.g. a field that belongs to the check box above it)
 *     memo: { name, text, rows },                           // a read-only text box with its own scroll bar (optional; e.g. a log)
 *     buttons: [{ name, text, disabled }],                  // 1 = centred, 2-3 = button bar (left / centre / right)
 *     width, minWidth, maxWidth, minHeight                  // own size for this call (template pixels; optional)
 *   }) -> dialog (data only, no DOM)
 * Without own sizes the theme's standard applies (--modal-min-w / --modal-min-h / --modal-max-w, themes/README.md "Popups").
 * The renderer (widgets.js renderPopup) lays it out with the theme's one popup look - the same as the game's popups
 * (exit, errors, password, "press a key" ...), which are read into the same configuration. The items below use the
 * game's parts and positions (box 600 x 200 at 500,350, title, lines every 25 px, buttons at the bottom), so they also
 * make sense without the renderer. Actions arrive like for game dialogs (button click, input "change"/"enter").
 */
(function (root) {
  "use strict";
  var T = { BUTTON: 1, CHECKBOX: 5, RADIO: 6, EDIT: 7, PULL: 9, TEXT: 10, BITMAP: 11, DARKBOX: 12 };
  var R = function (x, y, w, h) { return [x / 1600, (x + w) / 1600, y / 900, (y + h) / 900]; };
  var FONT = { fs: 0.02222, font: "main.fnt" };
  function base(o) { return Object.assign({ hidden: 0, disabled: 0 }, FONT, o); }
  function clean(t, max) { t = String(t === undefined || t === null ? "" : t).replace(/\s+/g, " ").trim(); return t.length > max ? t.slice(0, max - 3).replace(/\s+\S*$/, "") + " ..." : t; }
  function build(o) {
    var text = o.text !== undefined ? o.text : o.lines;   // "lines" = older name
    var lines = (Array.isArray(text) ? text : [text]).map(function (l) { return clean(l, 400); }).filter(Boolean).slice(0, 8);
    var inputs = (o.inputs || []).slice(0, 4), btns = (o.buttons || []).slice(0, 3), selects = (o.selects || []).slice(0, 4);
    var after = (Array.isArray(o.after) ? o.after : o.after ? [o.after] : []).map(function (l) { return clean(l, 400); }).filter(Boolean).slice(0, 4);   // text lines UNDER the memo
    var memoRows = o.memo ? Math.max(4, Math.min(24, o.memo.rows || 12)) : 0, memoH = memoRows * 20;
    var checks = o.checks && o.checks.items ? o.checks.items.slice(0, 24) : [], cols = Math.max(1, Math.min(4, (o.checks && o.checks.cols) || 3));
    var checkRows = Math.ceil(checks.length / cols);
    var options = (o.options || []).slice(0, 4);
    var tabs = o.tabs && o.tabs.items ? o.tabs.items.slice(0, 4) : [];
    var heads = (o.checks && o.checks.heading ? 1 : 0) + inputs.filter(function (f) { return f.heading; }).length + selects.filter(function (f) { return f.heading; }).length +
                options.filter(function (f) { return f.heading; }).length + (tabs.length && o.tabs.heading ? 1 : 0);
    var imgH = o.image && o.image.url ? (o.image.h || 180) + 10 : 0;
    var inputExtra = inputs.reduce(function (a, f) { return a + (Math.max(1, Math.min(8, f.rows || 1)) - 1) * 20; }, 0);
    var heading = function (name, t) {   // a section heading: left-aligned, starts a section
      items.push(base({ type: T.TEXT, name: name, text: clean(t, 120), color: 0xFF000000, back: 0, align: 0, px: 0, py: 0, section: 1, rect: R(X + 10, y, W - 20, 20) }));
      y += 25;
    };
    var X = 500, W = 600, H = Math.max(200, 40 + (lines.length + after.length + inputs.length + selects.length + checkRows + heads + options.length + (tabs.length ? 1 : 0)) * 25 + inputExtra + (memoRows ? memoH + 10 : 0) + imgH + 60), Y = Math.round(450 - H / 2);
    var items = [
      base({ type: T.DARKBOX, name: "mx_pop_dim", color: 0x7F000000, rect: R(0, 0, 1600, 900) }),
      base({ type: T.BITMAP, name: "mx_pop_box", sprite: "dialog600x200.tga", rect: R(X, Y, W, H) })
    ];
    if (o.title) items.push(base({ type: T.TEXT, name: "mx_pop_title", text: clean(o.title, 120), color: 0xFF000000, back: 0, align: 2, px: 0, py: 0, rect: R(X + 10, Y + 10, W - 20, 20) }));
    var y = Y + 40;
    lines.forEach(function (l, i) {
      items.push(base({ type: T.TEXT, name: "mx_pop_line" + (i + 1), text: l, color: 0xFF282828, back: 0, align: 2, px: 0, py: 0, rect: R(X + 10, y, W - 20, 20) }));
      y += 25;
    });
    if (tabs.length) {   // the choices of a view: radio buttons in one row (the game's check box sprites; the row is laid out like the check rows)
      if (o.tabs.heading) heading("mx_pop_tabs_head", o.tabs.heading);
      var tw = Math.floor((W - 20) / tabs.length);
      tabs.forEach(function (c, i) {
        items.push(base({ type: T.RADIO, name: c.name || "mx_pop_tab" + i, checked: c.checked ? 1 : 0, text: clean(c.text, 60),
          s1: "check1.tga", s2: "check2.tga", spx: 0, spy: 0, ssx: 0.0125, ssy: 0.02222, color: 0xFF3C3C3C, align: 0, px: 0.01562, py: 0,
          disabled: c.disabled ? 1 : 0, rect: R(X + 10 + i * tw, y, tw - 10, 20) }));
      });
      y += 25;
    }
    if (checks.length && o.checks.heading) heading("mx_pop_checks_head", o.checks.heading);
    checks.forEach(function (c, i) {   // the game's check box (like "Preload" in Settings > Input 2): box left, text right
      var cw = Math.floor((W - 20) / cols), cx = X + 10 + (i % cols) * cw, cy = y + Math.floor(i / cols) * 25;
      items.push(base({ type: T.CHECKBOX, name: c.name || "mx_pop_check" + i, checked: c.checked ? 1 : 0, text: clean(c.text, 90),
        s1: "check1.tga", s2: "check2.tga", spx: 0, spy: 0, ssx: 0.0125, ssy: 0.02222, color: 0xFF3C3C3C, align: 0, px: 0.01562, py: 0,
        disabled: c.disabled ? 1 : 0, rect: R(cx, cy, cw - 10, 20) }));
    });
    y += checkRows * 25;
    selects.forEach(function (f, i) {   // label left, dropdown right (like the game's settings rows)
      var nm = f.name || "mx_pop_select" + i, x = X + (f.label ? 210 : 10), w = f.label ? W - 220 : W - 20, en = (f.entries || []).map(function (e) { return clean(e, 80); });
      var sel = Math.max(-1, Math.min(en.length - 1, f.sel === undefined ? 0 : +f.sel));
      if (f.heading) heading(nm + "_head", f.heading);
      if (f.label) items.push(base({ type: T.TEXT, name: nm + "_label", text: clean(f.label, 60), color: 0xFF282828, back: 0, align: 0, px: 0, py: 0, rect: R(X + 10, y, 190, 20) }));
      items.push(base({ type: T.PULL, name: nm, open: 0, noSel: 0, search: 0, sel: sel, visRows: Math.min(10, en.length), color: 0xFF3C3C3C, back: 0xFFDCDCDC,
        pullBack: 0xC8000000, pullC1: 0xFFFFFFFF, pullC2: 0xFF28C8F0, box: [(x + 20) / 1600, (x + w) / 1600, y / 900, (y + 20) / 900],
        arrowRect: [x / 1600, (x + 20) / 1600, y / 900, (y + 20) / 900], fs: 0.02, px: 0.00313, py: 0.00111,
        text: sel >= 0 ? en[sel] : String(f.placeholder || ""), entries: en, disabled: f.disabled ? 1 : 0, rect: R(x, y, w, 20) }));
      y += 25;
    });
    var addInput = function (f, i) {   // like the game's password / profile rows: label left, field right
      var nm = f.name || "mx_pop_input" + i, rows = Math.max(1, Math.min(8, f.rows || 1)), fh = rows > 1 ? rows * 20 + 4 : 22;
      if (f.heading) heading(nm + "_head", f.heading);
      if (f.label) items.push(base({ type: T.TEXT, name: nm + "_label", text: clean(f.label, 60), color: 0xFF282828, back: 0, align: 0, px: 0, py: 0, rect: R(X + 10, y, 190, 20) }));
      items.push(base({ type: T.EDIT, name: nm, text: String(f.value || ""), password: f.password ? 1 : 0,
        maxlen: (f.maxlen || 64) + 2, multiline: rows > 1 ? 1 : 0, newlines: rows > 1 && f.newlines ? 1 : 0, c1: 0xFF000000, c2: 0xFF000000, back: 0xFFFFFFFF, align: 0, px: 0.003, py: 0,
        rect: R(X + (f.label ? 210 : 10), y, f.label ? W - 220 : W - 20, fh) }));
      y += fh + 3;
    };
    inputs.forEach(function (f, i) { if (!f.late) addInput(f, i); });
    options.forEach(function (c, i) {   // the game's check box, the full width
      if (c.heading) heading((c.name || "mx_pop_option" + i) + "_head", c.heading);
      items.push(base({ type: T.CHECKBOX, name: c.name || "mx_pop_option" + i, checked: c.checked ? 1 : 0, text: clean(c.text, 120),
        s1: "check1.tga", s2: "check2.tga", spx: 0, spy: 0, ssx: 0.0125, ssy: 0.02222, color: 0xFF3C3C3C, align: 0, px: 0.01562, py: 0,
        disabled: c.disabled ? 1 : 0, rect: R(X + 10, y + 2, W - 20, 20) }));
      y += 25;
    });
    inputs.forEach(function (f, i) { if (f.late) addInput(f, i); });
    if (imgH) {   // a picture (an own image file, not a game sprite - widgets.js bitmap "url")
      var iw = Math.min(W - 20, o.image.w || 320), ih = o.image.h || 180;
      items.push(base({ type: T.BITMAP, name: o.image.name || "mx_pop_image", url: o.image.url, rect: R(X + Math.round((W - iw) / 2), y + 5, iw, ih) }));
      y += imgH;
    }
    if (o.memo) {   // a read-only text box (its own scroll bar), the full width - like the game's lists in the larger message boxes
      var mt = String(o.memo.text || "").split("\n");
      items.push(base({ type: T.EDIT, name: o.memo.name || "mx_pop_memo", text: mt.join("\n"), readonly: 1, multiline: 1, scrollTop: 1,
        lineText: mt.map(function (l) { return [null, l]; }), maxlen: 0, focused: 0, c1: 0xFF282828, c2: 0xFF282828, back: 0xFFF0F0F0,
        px: 0.00313, py: 0, fs: 0.018, rect: R(X + 10, y + 5, W - 20, memoH) }));
      y += memoH + 10;
    }
    after.forEach(function (l, i) {
      items.push(base({ type: T.TEXT, name: "mx_pop_after" + (i + 1), text: l, color: 0xFF282828, back: 0, align: 2, px: 0, py: 0, rect: R(X + 10, y, W - 20, 20) }));
      y += 25;
    });
    if (btns.length === 1) {   // like "Close" in idd_error
      items.push(base({ type: T.BUTTON, name: btns[0].name, text: btns[0].text, on: 0, s1: "button1.tga", s2: "button2.tga", s3: "button3.tga",
        c1: 0xFFF0F0F0, c2: 0xFFF0F0F0, c3: 0xFFF0F0F0, px: 0.00625, py: 0.00556, align: 2, disabled: btns[0].disabled ? 1 : 0, rect: R(X + 200, Y + H - 40, 200, 30) }));
    } else if (btns.length) {   // like "Yes" / "No" in exit_confirm: dark bar, buttons left / centre / right
      items.push(base({ type: T.DARKBOX, name: "mx_pop_bar", color: 0x7F000000, rect: R(X + 10, Y + H - 40, W - 20, 30) }));
      var bw = btns.length === 2 ? 160 : Math.floor((W - 20) / btns.length);
      btns.forEach(function (b, i) {
        var last = i === btns.length - 1, x = i === 0 ? X + 10 : last ? X + W - 10 - bw : X + 10 + i * bw;
        items.push(base({ type: T.BUTTON, name: b.name, text: b.text, on: 0, s2: "b_button2.tga", s3: "b_button3.tga",
          c1: 0xFFF0F0F0, c2: 0xFFF0F0F0, c3: 0xFFF0F0F0, px: 0.00625, py: 0.00556, align: i === 0 ? 0 : last ? 1 : 2, disabled: b.disabled ? 1 : 0, rect: R(x, Y + H - 40, bw, 30) }));
      });
    }
    var opts = {};
    ["width", "minWidth", "maxWidth", "minHeight"].forEach(function (k) { if (o[k]) opts[k] = o[k]; });
    return { h: o.handle, name: o.name, visible: 1, modal: 1, blocked: 0, own: true, popup: true, popOpts: opts, items: items };
  }
  // A stack of blocks for the popup layout of the theme (widgets.js renderPopup lays the items out - width, spacing, colours, button
  // style all come from the theme; the positions here only keep the order). o = { name, handle, blocks: [ ... ] }:
  //   { title } { sub } { head } { text } { small }   - text lines (title / sub centred, head / text left, small = a caption)
  //   { button: {name, text}, caption }               - one button over the full width (inline: not in the button bar), a caption under it
  //   { sep: true }                                   - a separator line
  //   { fold: {name, text, open}, memo: {name, text, rows} }   - a button that opens / closes a read-only text box (the page keeps "open")
  //   { bar: [{name, text}, ...] }                    - the button bar at the bottom
  function blocks(o) {
    var W = 600, X = 500, bl = o.blocks || [], rowsOf = function (b) { return Math.max(4, Math.min(24, (b.memo && b.memo.rows) || 8)); };
    var hOf = function (b) {
      if (b.title) return 35; if (b.sub) return 30; if (b.head) return 30; if (b.text) return 28; if (b.small) return 22;
      if (b.button) return 50 + (b.caption ? 24 : 0); if (b.sep) return 18;
      if (b.fold) return 36 + (b.fold.open && b.memo ? rowsOf(b) * 20 + 14 : 0);
      if (b.bar) return 50; return 0;
    };
    var H = 20; bl.forEach(function (b) { H += hOf(b); });
    var Y = Math.round(450 - H / 2), y = Y + 10, n = 0;
    var items = [
      base({ type: T.DARKBOX, name: "mx_pop_dim", color: 0x7F000000, rect: R(0, 0, 1600, 900) }),
      base({ type: T.BITMAP, name: "mx_pop_box", sprite: "dialog600x200.tga", rect: R(X, Y, W, H) })
    ];
    var text = function (s, align, color, h, extra) {
      items.push(base(Object.assign({ type: T.TEXT, name: "mx_pop_t" + (++n), text: clean(s, 200), color: color, back: 0, align: align, px: 0, py: 0, rect: R(X + 10, y, W - 20, h) }, extra || {})));
    };
    bl.forEach(function (b) {
      if (b.title) text(b.title, 2, 0xFF000000, 25);
      else if (b.sub) text(b.sub, 2, 0xFF282828, 22);
      else if (b.head) text(b.head, 0, 0xFF000000, 22, { section: 1 });
      else if (b.text) text(b.text, 0, 0xFF282828, 22);
      else if (b.small) text(b.small, 2, 0xFF282828, 18, { fs: 0.0167 });
      else if (b.button) {
        items.push(base({ type: T.BUTTON, name: b.button.name, text: b.button.text, inline: 1, on: 0, s1: "button1.tga", s2: "button2.tga", s3: "button3.tga",
          c1: 0xFFF0F0F0, c2: 0xFFF0F0F0, c3: 0xFFF0F0F0, px: 0.00625, py: 0.00556, align: 2, disabled: b.button.disabled ? 1 : 0, rect: R(X + 10, y + 4, W - 20, 40) }));
        if (b.caption) { y += 50; text(b.caption, 2, 0xFF282828, 18, { fs: 0.0167 }); y -= 50; }
      }
      else if (b.sep) text("", 2, 0xFF282828, 8, { sep: 1 });
      else if (b.fold) {
        items.push(base({ type: T.BUTTON, name: b.fold.name, text: b.fold.text, inline: 1, on: 0, s1: "button1.tga", s2: "button2.tga", s3: "button3.tga",
          c1: 0xFFF0F0F0, c2: 0xFFF0F0F0, c3: 0xFFF0F0F0, px: 0.00625, py: 0.00556, align: 2, rect: R(X + 10, y + 3, W - 20, 30) }));
        if (b.fold.open && b.memo) {
          var mt = String(b.memo.text || "").split("\n");
          items.push(base({ type: T.EDIT, name: b.memo.name || "mx_pop_memo", text: mt.join("\n"), readonly: 1, multiline: 1, scrollTop: 1,
            lineText: mt.map(function (l) { return [null, l]; }), maxlen: 0, focused: 0, c1: 0xFF282828, c2: 0xFF282828, back: 0xFFF0F0F0,
            px: 0.00313, py: 0, fs: 0.018, rect: R(X + 10, y + 40, W - 20, rowsOf(b) * 20 + 4) }));
        }
      }
      else if (b.bar) {
        var btns = b.bar.slice(0, 3);
        items.push(base({ type: T.DARKBOX, name: "mx_pop_bar", color: 0x7F000000, rect: R(X + 10, y + 8, W - 20, 30) }));
        var bw = btns.length === 1 ? 200 : Math.floor((W - 20) / btns.length);
        btns.forEach(function (c, i) {
          var last = i === btns.length - 1, one = btns.length === 1, bx = one ? X + Math.round((W - bw) / 2) : i === 0 ? X + 10 : last ? X + W - 10 - bw : X + 10 + i * bw;
          items.push(base({ type: T.BUTTON, name: c.name, text: c.text, on: 0, s2: "b_button2.tga", s3: "b_button3.tga",
            c1: 0xFFF0F0F0, c2: 0xFFF0F0F0, c3: 0xFFF0F0F0, px: 0.00625, py: 0.00556, align: one ? 2 : i === 0 ? 0 : last ? 1 : 2, disabled: c.disabled ? 1 : 0, rect: R(bx, y + 8, bw, 30) }));
        });
      }
      y += hOf(b);
    });
    return { h: o.handle, name: o.name, visible: 1, modal: 1, blocked: 0, own: true, popup: true, popOpts: {}, items: items };
  }
  root.MXBPopup = { build: build, blocks: blocks };
  if (typeof module !== "undefined") module.exports = root.MXBPopup;
})(typeof window !== "undefined" ? window : globalThis);
