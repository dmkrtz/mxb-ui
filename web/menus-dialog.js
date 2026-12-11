/* MXB-UI - own dialogs: "idd_mxbui_options", the plugin's settings page ("Menus" tab in the game's Settings).
 *
 * Own dialogs are described exactly like the game describes its dialogs (items with type, rect, colors, sprites ...)
 * and are rendered by the same generic renderer - so a theme styles and arranges them with a template
 * themes/<name>/dialogs/idd_mxbui_options.html like any game dialog, and the UI editor can edit them.
 * This file only builds the data (no DOM): MXBMenusDialog.build({ themes, current, desc, info, sel, area }) -> dialog.
 * The page is generated (every theme needs all of it - not editable element by element): a theme only
 * places the template element "mx_menus_area" (like "mx_items_area" on the Plugins page); the plugin lays the page out
 * inside it in two columns - left: Theme (list, preview, Apply) and Interface; right: Updates, Controller, Credits.
 * info = the selected theme's theme.json fields { description, author, version, game } + preview (URL of its preview.png or null).
 * Behaviour (what the items do) is in menus.js.
 */
(function (root) {
  "use strict";
  var T = { BUTTON: 1, TAB: 2, SPIN: 3, SLIDER: 4, CHECKBOX: 5, RADIO: 6, EDIT: 7, LIST: 8, PULL: 9, TEXT: 10, BITMAP: 11, DARKBOX: 12 };
  var NAME = "idd_mxbui_options", HANDLE = 0x7f00a001;   // dialog handle far away from the game's handles
  var R = function (x, y, w, h) { return [x / 1600, (x + w) / 1600, y / 900, (y + h) / 900]; };   // template pixels -> stage rect
  var FONT = { fs: 0.02222, font: "main.fnt", align: 0 };
  var AREA = { x: 20, y: 130, w: 1560, h: 680 };   // default: the game's settings area (two columns of 770, gap 20)
  function base(o) { return Object.assign({ hidden: 0, disabled: 0 }, FONT, o); }
  // same values as the game's own elements on the settings pages (measured from the recorded states)
  var CW = 770;   // column width of the current build (set in build())
  function heading(name, text, x, y) { return base({ type: T.TEXT, name: name, text: text, color: 0xFFF0F0F0, back: 0xFF000000, px: 0.00625, py: 0, rect: R(x, y, CW, 20) }); }
  function text(name, txt, x, y, w, color) { return base({ type: T.TEXT, name: name, text: txt, color: color || 0xFF000000, back: 0, px: 0.00125, py: 0, rect: R(x, y, w, 20) }); }
  function button(name, txt, x, y, w) {
    return base({ type: T.BUTTON, name: name, text: txt, on: 0, s1: "button1.tga", s2: "button2.tga", s3: "button3.tga",
      c1: 0xFFF0F0F0, c2: 0xFFF0F0F0, c3: 0xFFF0F0F0, px: 0.00625, py: 0.00556, align: 1, rect: R(x, y, w, 30) });
  }
  function themeList(o, x, y) {
    var names = o.themes, w = CW, h = 230, head = 30, sbw = 20;   // 10 rows, scrolls when there are more
    var cw = function (k) { return Math.round((w - 30) * k) / 1600; };
    var row = function (t, i) {
      if (t === "----") return { i: i, d: 0, c: [{ k: 0xFF8C8C8C, v: 0, t: "----" }, { k: 0xFF8C8C8C, v: 0, t: "" }, { k: 0xFF8C8C8C, v: 0, t: "" }] };   // separator (menus.js order)
      var k = t === o.current ? 0xFF000000 : 0xFF505050;
      return { i: i, d: 0, c: [{ k: k, v: 0, t: t }, { k: k, v: 0, t: (o.desc || {})[t] || "" }, { k: 0xFF2D8C2D, v: 0, t: t === o.current ? "active" : "" }] };
    };
    return base(Object.assign(root.MXBTable.style(), { type: T.LIST, name: "mx_theme_list", selectable: 1, count: names.length, scroll: 0, visRows: 10, rowH: 0.02222,
      sortbar: 1, sortbarH: head / 900, sortCol: -1, sortDesc: 0, sortFlag: 0,
      fit: 0, sbw: sbw / 1600,
      sb: { rect: R(x + w - sbw, y + head, sbw, h - head), inactive: 0, knob: 0.02222, pos: 0, s1: "scroll_box.tga", s2: "scroll.tga" },
      sel: o.sel, rows: names.map(row),
      cols: [{ w: cw(0.284), type: 0, label: "Name" }, { w: cw(0.595), type: 0, label: "Description" }, { w: cw(0.121), type: 0, label: "Status" }],
      fs: 0.02, px: 0.00125, py: 0.00111, rect: R(x, y, w, h) }));   // colours: the standard table look (table.js)
  }
  // the selected theme: preview (16:9, from its preview.png) and the details from its theme.json
  function themeInfo(o, x0, y) {
    var t = o.themes[o.sel] || o.current, i = o.info || {}, pw = Math.min(320, Math.round(CW * 0.42)), x = x0 + pw + 20, w = CW - pw - 20;
    var line = function (name, label, value, k) {
      return [text(name + "_label", label, x, y + 40 + k * 25, 120), text(name, value || "-", x + 120, y + 40 + k * 25, w - 120, 0xFF505050)];
    };
    return [
      base({ type: T.BITMAP, name: "mx_theme_preview", url: i.preview || "", rect: R(x0, y, pw, Math.round(pw * 9 / 16)) }),   // url: an image, not a sprite
      base({ type: T.TEXT, name: "mx_theme_title", text: t, color: 0xFF000000, back: 0, px: 0.00125, py: 0, rect: R(x, y, w, 30), fs: 0.03 }),
      text("mx_theme_desc", i.description || "", x, y + 30, w, 0xFF505050)
    ].concat(line("mx_theme_author", "Author:", i.author, 1), line("mx_theme_version", "Version:", i.version, 2), line("mx_theme_game", "Made for:", i.game, 3));
  }
  // updates: installed version, state of the last check, check / install, check at start on/off
  function updStatus(u) {
    var v = u.version || "?", at = u.checked ? " (checked " + u.checked + ")" : "";
    switch (u.state) {
      case "checking": return "Checking for updates ...";
      case "none": return "Up to date" + at;
      case "available": return "Update available: " + v;
      case "downloading": return "Downloading " + v + " ... " + (u.progress || 0) + " %";
      case "installing": return "Installing " + v + " ...";
      case "ready": return "Version " + v + " installed - reloading ...";
      case "installer": return "Version " + v + " needs the full installer once - the in-game update cannot replace the loader. Download it from the MXB-UI page.";
      case "error": return u.silent ? "Could not check for updates" + at : "Update failed: " + (u.error || "unknown error");
      default: return "Not checked yet.";
    }
  }
  // Every item always exists (hidden when not needed): a theme's template places all of them - an item that only
  // appears sometimes would otherwise fall back to the default position (seen: "Install" over the theme column).
  var UPD_COLOR = { none: 0xFF2D8C2D, available: 0xFF0064C8, ready: 0xFF2D8C2D, error: 0xFF1010B0, installer: 0xFF0064C8 };   // ABGR like the game: green, orange, red
  // the update's notes: one point per line ("\n" or " | " between them) - the prompt shows them as a list, the Menus page in one line
  function noteList(n) { return String(n || "").split(/\n| \| /).map(function (l) { return l.replace(/\s+/g, " ").trim(); }).filter(Boolean); }
  function shortNotes(n, max) { max = max || 66; n = noteList(n).join("; "); return n.length > max ? n.slice(0, max - 3).replace(/\s+\S*$/, "") + " ..." : n; }   // one line, no clipped words
  function updates(u, X, y) {
    u = u || {};
    var busy = /^(checking|downloading|installing|ready)$/.test(u.state || ""), x = X + 10, tw = CW - 10;
    var avail = u.state === "available", showNotes = !!u.notes && /^(available|downloading|installing|installer)$/.test(u.state || "");
    var color = u.state === "error" && u.silent ? 0xFF505050 : (UPD_COLOR[u.state] || 0xFF505050);
    var gap = 15, w1 = Math.round((tw - 2 * gap) * 0.25), w2 = Math.round((tw - 2 * gap) * 0.38), w3 = tw - 2 * gap - w1 - w2;
    return [
      heading("mx_upd_head", "Updates", X, y),
      text("mx_upd_installed", "MXB-UI " + (u.current || "?") + " installed", x, y + 30, tw),
      Object.assign(text("mx_upd_status", updStatus(u), x, y + 55, tw, color), { fs: 0.02444 }),
      Object.assign(text("mx_upd_notes", showNotes ? shortNotes(u.notes, Math.round(tw / 11.5)) : "", x, y + 80, tw, 0xFF505050), { hidden: showNotes ? 0 : 1 }),
      // row 1: check now | auto check | channel (widths share the column, so no text is clipped); row 2: install (only with an
      // update). "Report a problem" sits under the credits
      Object.assign(button("mx_upd_check", "Check now", x, y + 105, w1), { disabled: busy ? 1 : 0 }),
      button("mx_upd_mode", "Auto check: " + (u.mode === "off" ? "Off" : (u.interval === 1 ? "1 min" : "30 min")), x + w1 + gap, y + 105, w2),
      // Stable = only tested and confirmed releases (default), Preview = every release (update.h Channel)
      Object.assign(button("mx_upd_channel", "Channel: " + (u.channel === "preview" ? "Preview" : "Stable"), x + w1 + w2 + 2 * gap, y + 105, w3), { disabled: busy ? 1 : 0 }),
      Object.assign(button("mx_upd_install", "Install " + (u.version || "") + " now", x, y + 145, w1 + w2 + gap), { hidden: avail ? 0 : 1 })
    ];
  }
  // controller: on-screen keyboard (osk.js) on/off and its layout
  function controller(k, X, y) {
    k = k || {};
    var x = X + 10, tw = CW - 10, bw = Math.min(340, Math.floor((tw - 20) / 2));
    var w = function (n) { var P = typeof window !== "undefined" && window.MXBPad; return P ? P.word(n) : n.toUpperCase(); };   // button names of the chosen icon set
    var names = { auto: "Auto", en: "English (QWERTY)", de: "Deutsch (QWERTZ)" };
    var lay = names[k.layout] || "Auto";
    if (k.layout === "auto" || !names[k.layout]) lay += " - " + (k.eff === "de" ? "Deutsch" : "English");
    return [
      heading("mx_pad_head", "Controller", X, y),
      button("mx_osk_on", "On-screen keyboard: " + (k.on === false ? "Off" : "On"), x, y + 30, bw),
      button("mx_osk_layout", "Layout: " + lay, x + bw + 20, y + 30, Math.min(400, tw - bw - 20)),
      // the set's own buttons IN the button instead of its name (A / B or Cross / Circle, not "Xbox" / "PS"):
      // menus.js puts the two icons at its right end, the text keeps room for them (px)
      Object.assign(button("mx_pad_icons", "Button icons:" + (k.iconMode === "auto" ? " Auto" : k.iconMode === "ps4" ? " PS4" : ""), x, y + 70, bw), { px: 74 / 1600 }),
      text("mx_osk_note", w("a") + ": text field opens it - " + w("y") + ": search a list - " + w("view") + ": layout", x, y + 110, tw, 0xFF505050),
      text("mx_pad_test_note", "Settings > Input: stick, triggers and " + w("lb") + "/" + w("rb") + " only test the controls", x, y + 135, tw, 0xFF505050),
      text("mx_pad_guide_note", (/^ps/.test(k.icons || "") ? "PS" : "Xbox") + " button: cancel \"assign a control\" (Settings > Input)", x, y + 160, tw, 0xFF505050)
    ];
  }
  // credits: third-party content that the whole plugin uses (credit the authors properly)
  // one read-only box with a line per credit - wraps and scrolls (mouse wheel, right stick) when the column is short
  // (not one element per credit)
  var CREDITS = [
    "Controller icons: \"Input Prompts\" by Kenney - www.kenney.nl (CC0)",
    "PS button: SVG Repo - www.svgrepo.com (MIT)",
    "Web engine: Microsoft Edge WebView2 (WebView2Loader.dll, Microsoft)",
    "Hooks: MinHook by Tsuda Kageyu (BSD 2-Clause)",
    "Online player view: track map after MXBMRP3 by thomas4f - github.com/thomas4f/mxbmrp3 (MIT)"
  ];
  // under it "Report a problem"; the box takes the rest and scrolls when the credits do not fit
  function credits(X, y, h) {
    var bh = 35, boxH = Math.max(60, h - 30 - bh - 12), bw = Math.min(CW - 10, Math.max(260, Math.round((CW - 10) * 0.4)));
    return [
      heading("mx_credits_head", "Credits", X, y),
      base({ type: T.EDIT, name: "mx_credits", text: CREDITS.join("\n"), readonly: 1, multiline: 1, scrollTop: 1,
        lineText: CREDITS.map(function (l) { return [null, l]; }), maxlen: 0, focused: 0, c1: 0xFF505050, c2: 0xFF505050,
        px: 0.00125, py: 0, fs: 0.02, rect: R(X + 10, y + 30, CW - 10, boxH) }),
      button("mx_report", "Report a problem", X + CW - bw, y + 30 + boxH + 12, bw)   // (also Alt+Shift+F everywhere - report.js)
    ];
  }
  // the question at start: a box over the menu, like the game's message boxes
  var PROMPT = "idd_mxbui_update", PROMPT_HANDLE = 0x7f00a004;   // own handle (0x7f00a003 = floating window)
  function prompt(u) {   // a popup like the game's (popup.js): same look as "Exit?" / errors in every theme
    return root.MXBPopup.build({ name: PROMPT, handle: PROMPT_HANDLE, title: "Update available",
      lines: ["MXB-UI " + (u.version || "") + " is available (installed: " + (u.current || "?") + ")", "Installed and loaded without restarting the game"],
      // the changelog: a box of its own with one point per line, so it reads as what is new
      memo: noteList(u.notes).length ? { name: "mx_upd_pnotes", text: "What's new:\n" + noteList(u.notes).map(function (l) { return "- " + l; }).join("\n"), rows: Math.min(8, noteList(u.notes).length + 2) } : null,
      buttons: [{ name: "mx_upd_pinstall", text: "Install now" }, { name: "mx_upd_plater", text: "Later" }, { name: "mx_upd_pskip", text: "Skip version" }] });
  }
  function build(o) {
    o = Object.assign({ themes: ["original"], current: "original", desc: {}, info: null, sel: 0 }, o || {});
    var A = o.area || AREA;
    CW = Math.max(300, Math.floor((A.w - 20) / 2));
    var L = A.x, X = A.x + A.w - CW, y = A.y, bot = A.y + A.h;
    // left: Theme (heading, list, preview + details, Apply), Interface below it
    var infoY = y + 275, pvH = Math.round(Math.min(320, Math.round(CW * 0.42)) * 9 / 16), applyY = Math.max(infoY + pvH, infoY + 140) + 25, uiY = applyY + 50;
    var bw = Math.min(260, Math.floor((CW - 30) / 2));
    // right: Updates, Controller, Credits (the rest of the column)
    var padY = y + 195, credY = padY + 200;
    return {
      h: HANDLE, name: NAME, visible: 1, modal: 0, blocked: 0, own: true,
      items: [
        base({ type: T.BITMAP, name: "ID_BITMAP", sprite: "dialog1580x700t.tga", rect: [0.00625, 0.99375, 0.13333, 0.91111] }),   // like the settings pages
        base({ type: T.BITMAP, name: "mx_menus_area", rect: R(AREA.x, AREA.y, AREA.w, AREA.h) }),   // where the page goes (template: position)
        heading("mx_theme_head", "Theme", L, y),
        themeList(o, L, y + 30)
      ].concat(themeInfo(o, L, infoY), [
        button("mx_apply", "Apply", L, applyY, 200),
        // your own themes: copy a theme's folder there - the list follows by itself (while this page is open), Reload interface applies changes
        button("mx_theme_folder", "Open theme folder", L + 220, applyY, 230),
        text("mx_theme_note", "Double-click or Apply to use it", L + 470, applyY + 5, CW - 470, 0xFF505050),
        heading("mx_ui_head", "Interface", L, uiY),
        button("mx_reload", "Reload interface", L + 10, uiY + 30, bw),
        button("mx_classic", "Classic interface", L + 10 + bw + 20, uiY + 30, bw),
        text("mx_classic_note", "F9 switches between this and the original interface.", L + 10, uiY + 70, CW - 10, 0xFF505050),
        // MXB-UI's own menu sounds: played by the game (default) or by the page (fallback) - web/sound.js
        button("mx_snd_route", "Menu sounds: " + (o.soundRoute === "page" ? "through the browser" : "through the game"), L + 10, uiY + 95, Math.min(CW - 10, 2 * bw + 20)),
        text("mx_snd_note", o.soundRoute === "page" ? "Fallback: the interface plays them - may use another audio output" : "Like the game's own sounds - same audio output", L + 10, uiY + 130, CW - 10, 0xFF505050)
      ], updates(o.update, X, y), controller(o.osk, X, padY), credits(X, credY, bot - credY))
    };
  }
  root.MXBMenusDialog = { NAME: NAME, HANDLE: HANDLE, AREA: AREA, build: build, prompt: prompt, PROMPT: PROMPT };
  if (typeof module !== "undefined") module.exports = root.MXBMenusDialog;   // node: editor build (tools/own_dialogs.js)
})(typeof window !== "undefined" ? window : globalThis);
