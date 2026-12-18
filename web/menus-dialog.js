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
  // own texts that are put together here: each part in the interface language (i18n.js; the whole line is no key)
  function tr(t) { return typeof window !== "undefined" && window.MXB && window.MXB.tr ? window.MXB.tr(t) : t; }
  // same values as the game's own elements on the settings pages (measured from the recorded states)
  var CW = 770;   // column width of the current build (set in build())
  function heading(name, text, x, y, w) { return base({ type: T.TEXT, name: name, text: text, color: 0xFFF0F0F0, back: 0xFF000000, px: 0.00625, py: 0, rect: R(x, y, w || CW, 20) }); }
  function text(name, txt, x, y, w, color) { return base({ type: T.TEXT, name: name, text: txt, color: color || 0xFF000000, back: 0, px: 0.00125, py: 0, rect: R(x, y, w, 20) }); }
  function button(name, txt, x, y, w) {
    return base({ type: T.BUTTON, name: name, text: txt, on: 0, s1: "button1.tga", s2: "button2.tga", s3: "button3.tga",
      c1: 0xFFF0F0F0, c2: 0xFFF0F0F0, c3: 0xFFF0F0F0, px: 0.00625, py: 0.00556, align: 1, rect: R(x, y, w, 30) });
  }
  function themeList(o, x, y, w) {
    var names = o.themes, h = 230;
    w = w || CW; var head = 30, sbw = 20;   // 10 rows, scrolls when there are more
    var cw = function (k) { return Math.round((w - 30) * k) / 1600; };
    var row = function (t, i) {
      if (t === "----") return { i: i, d: 0, c: [{ k: 0xFF8C8C8C, v: 0, t: "----" }, { k: 0xFF8C8C8C, v: 0, t: "" }, { k: 0xFF8C8C8C, v: 0, t: "" }] };   // separator (menus.js order)
      var k = t === o.current ? 0xFF000000 : 0xFF505050;
      return { i: i, d: 0, c: [{ k: k, v: 0, t: t }, { k: k, v: 0, t: (o.desc || {})[t] || "" }, { k: 0xFF2D8C2D, v: 0, t: t === o.current ? tr("active") : "" }] };
    };
    return base(Object.assign(root.MXBTable.style(), { type: T.LIST, name: "mx_theme_list", selectable: 1, count: names.length, scroll: 0, visRows: 10, rowH: 0.02222,
      sortbar: 1, sortbarH: head / 900, sortCol: -1, sortDesc: 0, sortFlag: 0,
      fit: 0, sbw: sbw / 1600,
      sb: { rect: R(x + w - sbw, y + head, sbw, h - head), inactive: 0, knob: 0.02222, pos: 0, s1: "scroll_box.tga", s2: "scroll.tga" },
      sel: o.sel, rows: names.map(row),
      cols: [{ w: cw(0.284), type: 0, label: "Name" }, { w: cw(0.595), type: 0, label: "Description" }, { w: cw(0.121), type: 0, label: "Status" }],
      fs: 0.02, px: 0.00125, py: 0.00111, rect: R(x, y, w, h) }));   // colours: the standard table look (table.js)
  }
  // the selected theme: preview (16:9, from its preview.png), its name and details (theme.json), Apply / Open theme folder under them
  function themeInfo(o, x0, y, w0) {
    var t = o.themes[o.sel] || o.current, i = o.info || {}, pw = Math.min(300, Math.round(w0 * 0.45)), ph = Math.round(pw * 9 / 16), x = x0 + pw + 20, w = w0 - pw - 20;
    var line = function (name, label, value, k) {
      return [text(name + "_label", label, x, y + 45 + k * 28, 130), text(name, value || "-", x + 130, y + 45 + k * 28, w - 130, 0xFF505050)];
    };
    var bw = Math.floor((w0 - 20) / 2);
    return [
      base({ type: T.BITMAP, name: "mx_theme_preview", url: i.preview || "", rect: R(x0, y, pw, ph) }),   // url: an image, not a sprite
      base({ type: T.TEXT, name: "mx_theme_title", text: t, color: 0xFF000000, back: 0, px: 0.00125, py: 0, rect: R(x, y, w, 30), fs: 0.03 }),
      Object.assign(text("mx_theme_desc", i.description || "", x0, y + ph + 8, w0, 0xFF505050), { hidden: 1 })
    ].concat(line("mx_theme_author", "Author", i.author, 0), line("mx_theme_version", "Version", i.version, 1), line("mx_theme_game", "Made for", i.game, 2), [
      // theme options (themeopts.js): only for the active theme, when its theme.json declares options (the item always exists: a theme places it)
      Object.assign(button("mx_customize", "Customize ...", x, y + ph - 30, w), { align: 2, disabled: o.customize ? 0 : 1, hidden: o.customize ? 0 : 1 }),
      Object.assign(button("mx_apply", "Apply", x0, y + 200, bw), { align: 2 }),   // (bottom edge = the theme list's: y + 230)
      // your own themes: copy a theme's folder there - the list follows by itself (while this page is open)
      Object.assign(button("mx_theme_folder", "Open theme folder", x0 + bw + 20, y + 200, w0 - bw - 20), { align: 2 })
    ]);
  }
  // a row: label left, dropdown right (like the game's own settings rows)
  function pull(name, entries, sel, x, y, w, o) {
    return base(Object.assign({ type: T.PULL, name: name, open: 0, noSel: 0, search: 0, sel: sel, visRows: Math.min(12, entries.length), color: 0xFF3C3C3C, back: 0xFFDCDCDC,
      pullBack: 0xC8000000, pullC1: 0xFFFFFFFF, pullC2: 0xFF28C8F0, box: [(x + 20) / 1600, (x + w) / 1600, y / 900, (y + 20) / 900],
      arrowRect: [x / 1600, (x + 20) / 1600, y / 900, (y + 20) / 900], fs: 0.02, px: 0.00313, py: 0.00111,
      text: entries[sel] || "", entries: entries, rect: R(x, y, w, 20) }, o || {}));
  }
  function row(name, label, entries, sel, x, y, w, o) {
    var lw = Math.round(w * 0.46);
    return [text(name + "_label", label, x, y, lw - 10), pull(name, entries, sel, x + lw, y, w - lw, o)];
  }
  // updates: installed version, state of the last check, check / install, check at start on/off
  function updStatus(u) {
    var v = u.version || "?";
    switch (u.state) {
      case "checking": return "Checking for updates ...";
      case "none": return "Up to date";
      case "available": return "Update available: " + v;
      case "downloading": return "Downloading " + v + " ... " + (u.progress || 0) + " %";
      case "installing": return "Installing " + v + " ...";
      case "ready": return "Version " + v + " installed - reloading ...";
      case "installer": return "Version " + v + " needs the full installer once - the in-game update cannot replace the loader. Download it from the MXB-UI page.";
      case "error": return u.silent ? "Could not check for updates" : "Update failed: " + (u.error || "unknown error");
      default: return "Not checked yet.";
    }
  }
  // Every item always exists (hidden when not needed): a theme's template places all of them - an item that only
  // appears sometimes would otherwise fall back to the default position (seen: "Install" over the theme column).
  var UPD_COLOR = { none: 0xFF2D8C2D, available: 0xFF0064C8, ready: 0xFF2D8C2D, error: 0xFF1010B0, installer: 0xFF0064C8 };   // ABGR like the game: green, orange, red
  // the update's notes: one point per line ("\n" or " | " between them) - the prompt shows them as a list, the Menus page in one line
  function noteList(n) { return String(n || "").split(/\n| \| /).map(function (l) { return l.replace(/\s+/g, " ").trim(); }).filter(Boolean); }
  // the lines a text takes in a box about n characters wide (a long line wraps into several)
  function wrappedLines(t, n) { return String(t || "").split("\n").reduce(function (a, l) { return a + Math.max(1, Math.ceil(l.length / n)); }, 0); }
  function shortNotes(n, max) { max = max || 66; n = noteList(n).join("; "); return n.length > max ? n.slice(0, max - 3).replace(/\s+\S*$/, "") + " ..." : n; }   // one line, no clipped words
  function updates(u, X, y, W) {
    u = u || {};
    var busy = /^(checking|downloading|installing|ready)$/.test(u.state || ""), x = X + 10;
    var offs = offers(u), avail = offs.length > 0 && !busy;
    var plugOnly = avail && u.state !== "available";   // (only plugins have an update)
    var color = u.state === "error" && u.silent ? 0xFF505050 : (UPD_COLOR[u.state] || 0xFF505050);
    var bw = 200, cw = 190, mw = 220, pw = 170, gap = 20, rx = X + W - bw, px = rx - gap - pw, cx = px - gap - cw, mx = cx - gap - mw, sx = x + 230, sw = mx - gap - sx;
    var modes = ["Off", "1 min", "30 min"], mode = u.mode === "off" ? 0 : u.interval === 1 ? 1 : 2;
    return [
      heading("mx_upd_head", "Updates", X, y, W),
      Object.assign(text("mx_upd_installed", "MXB-UI " + (u.current || "?"), x, y + 38, 210), { fs: 0.02667 }),
      Object.assign(text("mx_upd_status", plugOnly ? tr("Update available:") + " " + offs.map(function (x) { return x.name + " " + x.version; }).join(", ") : updStatus(u), sx, y + 34, sw, plugOnly ? UPD_COLOR.available : color), { fs: 0.02444 }),
      Object.assign(text("mx_upd_checked", u.checked ? tr("Checked ") + u.checked : "", sx, y + 58, sw, 0xFF505050), { fs: 0.01778 }),
      // (the notes are not shown here any more: one cut line on top of "Checked ..." was unreadable - the update window shows them in full)
      Object.assign(text("mx_upd_notes", "", sx, y + 58, sw, 0xFF505050), { hidden: 1 }),
      // auto check | channel | check now - on the right; with an update: install it (over the check-now button)
      pull("mx_upd_mode", modes.map(function (m) { return "Auto check: " + m; }), mode, mx, y + 40, mw),
      // Stable = only tested and confirmed releases (default), Preview = every release (update.h Channel)
      pull("mx_upd_channel", ["Channel: Stable", "Channel: Preview"], u.channel === "preview" ? 1 : 0, cx, y + 40, cw, { disabled: busy ? 1 : 0 }),
      // each plugin's own channel (a window): only with plugins that update through MXB-UI
      Object.assign(button("mx_upd_plugins", "Plugin Updates", px, y + 35, pw), { align: 2, disabled: busy ? 1 : 0 }),
      Object.assign(button("mx_upd_check", "Check now", rx, y + 35, bw), { align: 2, disabled: busy ? 1 : 0, hidden: avail ? 1 : 0 }),
      // several: the update window (a tick per update, what is new) - one: installed directly
      Object.assign(button("mx_upd_install", offs.length > 1 ? tr("Choose updates") : tr("Install") + " " + (offs[0] ? offs[0].version : ""), rx, y + 35, bw), { align: 2, hidden: avail ? 0 : 1 })
    ];
  }
  // Interface: the language of MXB-UI's own texts (i18n.js), where its sounds play, reload / classic interface
  function iface(o, X, y, W) {
    var l = o.lang || { choice: "auto", list: [["en", "English"]], ui: "en" }, x = X + 10, w = W - 20;
    var uiName = (l.list.filter(function (e) { return e[0] === l.ui; })[0] || ["en", "English"])[1];
    var langs = ["Auto - " + uiName].concat(l.list.map(function (e) { return e[1]; }));
    var lsel = 0; l.list.forEach(function (e, i) { if (e[0] === l.choice) lsel = i + 1; });
    var bw = Math.floor((w - 20) / 2), dy = o.ratio ? (o.ratio.scales ? 70 : 35) : 0;   // (rows shown: Display ratio, UI scale)
    return [heading("mx_ui_head", "Interface", X, y, W)]
      .concat(row("mx_lang", "MXB-UI language", langs, lsel, x, y + 40, w, { noTranslate: 1, tooltip: "Auto: the language of the game (Profile > Language)" }))
      // MXB-UI's own menu sounds: played by the game (default) or by the page (fallback) - web/sound.js
      .concat(row("mx_snd_route", "Menu sounds", ["Through the game", "Through the browser"], o.soundRoute === "page" ? 1 : 0, x, y + 75, w,
                  { tooltip: o.soundRoute === "page" ? "Fallback: the interface plays them - may use another audio output" : "Like the game's own sounds - same audio output" }))
      // Display ratio (themes with the fluid layout only): the shape of the pages - ratio.js
      .concat(o.ratio ? row("mx_ratio", "Display ratio", o.ratio.list, o.ratio.sel, x, y + 110, w, { tooltip: "Auto: the pages use the whole window. Game: the game's Screen ratio (Graphics). Or a fixed shape" }) : [])
      // UI scale (same themes): sizes of the menu pages - ratio.js. Above 100 % only as far as the window has room (16:9: 100 %)
      .concat(o.ratio && o.ratio.scales ? row("mx_uiscale", "UI scale", o.ratio.scales, o.ratio.scaleSel, x, y + 145, w, { noTranslate: 1, tooltip: o.ratio.scaleNote || "Size of the menu pages" }) : [])
      .concat([
        Object.assign(button("mx_reload", "Reload interface", x, y + 115 + dy, bw), { align: 2 }),
        Object.assign(button("mx_classic", "Classic interface", x + bw + 20, y + 115 + dy, w - bw - 20), { align: 2 }),
        // the key that switches between MXB-UI and the classic interface (any F-key, or Ctrl + key) - click, then press the new key
        text("mx_togglekey_label", o.toggleNote || "Switch interface key", x, y + 160 + dy, Math.round(w * 0.46) - 10, o.toggleNote ? 0xFF1E1EC8 : 0xFF000000),   // (a refused key: the reason, in red, instead of the label)
        Object.assign(button("mx_togglekey", (o.toggleKey || "F9"), x + Math.round(w * 0.46), y + 155 + dy, w - Math.round(w * 0.46)), { align: 2,
          tooltip: o.toggleNote || tr("Click, then press a key: an F-key, or Ctrl + key. Esc cancels") })
      ]).concat(uiKeyRow(o, X, y + 195 + dy, W));   // (the hide key right below it)
  }
  // Hide interface: the key that hides / shows everything MXB-UI draws (the interface switch, plugin API 3) - click, then press the keys.
  // Under the switch key in the Interface block
  function uiKeyRow(o, X, y, W) {
    var x = X + 10, w = W - 20, lw = Math.round(w * 0.46);
    return [
      text("mx_uikey_label", o.uiNote || "Hide interface key", x, y + 5, lw - 10, o.uiNote ? 0xFF1E1EC8 : 0xFF000000),   // (a refused key: the reason, in red, instead of the label)
      Object.assign(button("mx_uikey", (o.uiKey || "Ctrl+Shift+I"), x + lw, y, w - lw), { align: 2,
        tooltip: o.uiNote || tr("Hides the whole interface for clean pictures and drone flights. Click, then press a key: an F-key, or Ctrl + key (Alt / Shift too). Esc cancels") })
    ];
  }
  // Controller: on-screen keyboard (osk.js) on/off and its layout, the button icons (padicons.js)
  function controller(k, X, y, W) {
    k = k || {};
    var x = X + 10, w = W - 20;
    var wd = function (n) { var P = typeof window !== "undefined" && window.MXBPad; return P ? P.word(n) : n.toUpperCase(); };   // button names of the chosen icon set
    var eff = k.eff === "de" ? "Deutsch" : "English";
    var lays = ["auto", "en", "de"], layNames = ["Auto - " + eff, "English (QWERTY)", "Deutsch (QWERTZ)"];
    var icons = ["auto", "xbox", "ps", "ps4"], iconNames = ["Auto", "Xbox", "PlayStation 5", "PlayStation 4"];
    return [heading("mx_pad_head", "Controller", X, y, W)]
      .concat(row("mx_osk_on", "On-screen keyboard", ["On", "Off"], k.on === false ? 1 : 0, x, y + 40, w))
      .concat(row("mx_osk_layout", "Keyboard layout", layNames, Math.max(0, lays.indexOf(k.layout || "auto")), x, y + 75, w, { noTranslate: 1 }))
      .concat(row("mx_pad_icons", "Button icons", iconNames, Math.max(0, icons.indexOf(k.iconMode || "auto")), x, y + 110, w))
      .concat([
        Object.assign(text("mx_osk_note", wd("a") + "  " + tr("Open keyboard") + "     " + wd("y") + "  " + tr("Search") + "     " + wd("view") + "  " + tr("Layout"), x, y + 155, w, 0xFF505050), { align: 2,
          tooltip: tr("Settings > Input: stick, triggers and ") + wd("lb") + "/" + wd("rb") + tr(" only test the controls. ") + tr((/^ps/.test(k.icons || "") ? "PS" : "Xbox") + " button: cancel \"assign a control\"") })
      ]);
  }
  // credits: third-party content that the whole plugin uses (credit the authors properly) - in a window of their own
  // ("Credits & licenses"), with where the licence texts are
  var CREDITS = [
    "Controller icons: \"Input Prompts\" by Kenney - www.kenney.nl (CC0)",
    "PS button: SVG Repo - www.svgrepo.com (MIT)",
    "Web engine: Microsoft Edge WebView2 (WebView2Loader.dll, Microsoft, BSD 3-Clause)",
    "Hooks: MinHook by Tsuda Kageyu (BSD 2-Clause)",
    "Reading the game's ui.pkz: libdeflate by Eric Biggers (MIT)",
    "Online player view: track map after MXBMRP3 by thomas4f - github.com/thomas4f/mxbmrp3 (MIT)",
    "Built with MinGW-w64: libgcc / libstdc++ (GCC Runtime Library Exception), winpthreads (MIT)",
    "MX Bikes and its graphics, fonts and texts: PiBoSo - made from your own game files",
    "The licence texts: plugins\\mxb_htmlui_data\\licenses"
  ];
  var CREDITS_POPUP = "idd_mxbui_credits", CREDITS_HANDLE = 0x7f00a005;
  function creditsPopup() {
    return root.MXBPopup.build({ name: CREDITS_POPUP, handle: CREDITS_HANDLE, title: "Credits & licenses",
      lines: ["MXB-UI by dmkrtz. Third-party parts:"],
      memo: { name: "mx_cred_text", text: CREDITS.map(function (l) { return "- " + tr(l); }).join("\n"), rows: CREDITS.length + 2 },
      buttons: [{ name: "mx_cred_close", text: "Close" }] });
  }
  // the question at start: a box over the menu, like the game's message boxes
  // Settings > Interface > Updates > "Plugin Updates": the channel of each plugin that updates through MXB-UI (u.plugins from update.h:
  // channel = the one used, set = the player's own choice or "" = like the global channel above, hasPreview = the plugin offers Preview)
  var PLUGUP_POPUP = "idd_mxbui_plugupdates", PLUGUP_HANDLE = 0x7f00a030, PLUGUP_MAX = 4;   // (popup.js shows at most 4 dropdowns)
  function plugList(u) { return ((u || {}).plugins || []).slice(0, PLUGUP_MAX); }
  function pluginUpdatesPopup(u) {
    var g = (u && u.channel === "preview") ? "Preview" : "Stable", list = plugList(u);
    var busy = /^(checking|downloading|installing|ready)$/.test((u || {}).state || "");
    return root.MXBPopup.build({ name: PLUGUP_POPUP, handle: PLUGUP_HANDLE, title: "Plugin Updates", width: 760,
      lines: list.length ? [tr("Which channel each plugin gets its updates from:"), tr("Standard = the channel set under Updates") + " (" + tr(g) + ")."]
                         : [tr("No plugin that updates through MXB-UI was found."), tr("Plugins offer this with MXBUI_UpdateInfo.")],
      selects: list.map(function (p, i) {
        var pv = p.hasPreview !== false;   // (no Preview of its own: Stable for both)
        return { name: "mx_pu_" + i, label: p.name + " " + (p.current || ""), noTranslate: 1,
                 entries: pv ? [tr("Standard") + " (" + tr(g) + ")", tr("Stable"), tr("Preview")] : [tr("Stable only")],
                 sel: pv ? (p.set === "stable" ? 1 : p.set === "preview" ? 2 : 0) : 0, disabled: !pv || busy };
      }),
      buttons: [{ name: "mx_pu_close", text: "Close" }] });
  }
  var PROMPT = "idd_mxbui_update", PROMPT_HANDLE = 0x7f00a004;   // own handle (0x7f00a003 = floating window)
  // everything on offer: MXB-UI itself and the plugins that use MXB-UI's update interface (update.h "other plugins' updates")
  function offers(u) {
    var o = [];
    if (u.state === "available" && u.version) o.push({ id: "mxb-ui", name: "MXB-UI", version: u.version, current: u.current, notes: u.notes });
    (u.plugins || []).forEach(function (p) { if (p.version) o.push({ id: p.id, name: p.name, version: p.version, current: p.current, notes: p.notes, restart: !!p.restart, unsigned: p.signed === false, host: p.host || "" }); });
    return o;
  }
  // the question: one window for all updates, a tick per plugin (sel: id -> false when the player unticked it)
  function prompt(u, sel) {   // a popup like the game's (popup.js): same look as "Exit?" / errors in every theme
    var o = offers(u), one = o.length === 1, ui = o.some(function (x) { return x.id === "mxb-ui"; });
    var notes = [], fixed = [];
    // (each line in the interface language where it is a known text - e.g. the plugins' "<name> - see its changelog")
    // the line "Fixed issues: #12, #15" of the notes is not a bullet: it is the list of reported problems this update solves (shown below)
    o.forEach(function (x) {
      var l = noteList(x.notes).filter(function (n) { var m = /^Fixed issues:\s*(.*)$/i.exec(n); if (m) (m[1].match(/#\d+/g) || []).forEach(function (k) { if (fixed.indexOf(k) < 0) fixed.push(k); }); return !m; });
      if (l.length) notes.push((one ? "" : x.name + " " + x.version + ":\n") + l.map(function (n) { return "- " + tr(n); }).join("\n"));
    });
    var lines = one ? [tr(o[0].name) + " " + o[0].version + " " + tr("is available") + " (" + tr("installed:") + " " + (o[0].current || "?") + ")"]
                    : [tr("Choose what to update:")];
    if (fixed.length) {   // which reported problems it fixes - the player's own reports are marked
      var own = root.MXBMyReports && root.MXBMyReports.numbers ? root.MXBMyReports.numbers() : [];
      lines.push(tr("Fixed issues:") + " " + fixed.map(function (k) { return own.indexOf(+k.slice(1)) >= 0 ? k + " (" + tr("your report") + ")" : k; }).join(", "));
    }
    var us = o.filter(function (x) { return x.unsigned; });   // (updates without a signature: the source is the only thing that vouches for them)
    if (us.length) lines.push(tr("Not signed:") + " " + us.map(function (x) { return x.name + " (" + tr("source:") + " " + x.host + ")"; }).join(", "));
    var rs = o.filter(function (x) { return x.restart; });
    lines.push(rs.length ? tr("The game must be restarted for:") + " " + rs.map(function (x) { return x.name; }).join(", ")
                         : ui ? tr("MXB-UI is installed and reloaded without restarting the game") : tr("A plugin the game has loaded is used from the next game start"));
    // several: each one can be left out - what is not ticked stays on offer (Settings > Interface > Updates, the next check)
    if (!one) lines.push(tr("Updates you untick stay on offer for later."));
    var ticked = o.filter(function (x) { return sel ? !!sel(x.id) : true; }).length;
    var all = tr("What's new:") + "\n" + notes.join("\n\n");
    return root.MXBPopup.build({ name: PROMPT, handle: PROMPT_HANDLE, title: one ? "Update available" : "Updates available",
      lines: lines,
      checks: one ? null : { cols: 1, items: o.map(function (x) { return { name: "mx_upd_ck_" + x.id, text: x.name + " " + x.version + "  (" + tr("installed:") + " " + (x.current || "?") + ")" + (x.restart ? "  - " + tr("restart needed") : "") + (x.unsigned ? "  - " + tr("not signed") : ""), checked: sel ? !!sel(x.id) : true }; }) },
      // the changelog: a box of its own with one point per line, so it reads as what is new
      // the window grows with what is new (at least 4 lines, at most 16 - then the box scrolls), never smaller than 300 px;
      // long points wrap in the box: counted as the lines they take (about 85 characters per line)
      memo: notes.length ? { name: "mx_upd_pnotes", text: all, rows: Math.max(4, Math.min(16, wrappedLines(all, 85) + 1)) } : null,
      minHeight: 300,
      // "Install selected (2)": how many are ticked - nothing ticked: nothing to install (the button is off)
      buttons: [{ name: "mx_upd_pinstall", text: one ? "Install now" : tr("Install selected") + " (" + ticked + ")", disabled: !one && !ticked },
                { name: "mx_upd_plater", text: "Later" }, { name: "mx_upd_pskip", text: one ? "Skip version" : "Skip these versions" }] });
  }
  function build(o) {
    o = Object.assign({ themes: ["original"], current: "original", desc: {}, info: null, sel: 0 }, o || {});
    var A = o.area || AREA;
    CW = Math.max(300, Math.floor((A.w - 20) / 2));
    var L = A.x, W = A.w, y = A.y, bot = A.y + A.h;
    // Theme (full width): the list left, preview + details + Apply right
    var lw = Math.round(W * 0.55), ix = L + lw + 20, iw = W - lw - 20;
    // Interface | Controller (two columns), Updates (full width), Credits & licenses | Report a problem (the last row)
    var bq = Math.floor((W - 30) / 4);   // the last row: four buttons of equal width
    var midY = y + 280, updY = midY + (o.ratio ? 270 : 235) + 40, botY = bot - 38, half = Math.floor((W - 20) / 2);
    return {
      h: HANDLE, name: NAME, visible: 1, modal: 0, blocked: 0, own: true,
      items: [
        base({ type: T.BITMAP, name: "ID_BITMAP", sprite: "dialog1580x700t.tga", rect: [0.00625, 0.99375, 0.13333, 0.91111] }),   // like the settings pages
        base({ type: T.BITMAP, name: "mx_menus_area", rect: R(A.x, A.y, A.w, A.h) }),   // where the page goes (template: position)
        heading("mx_theme_head", "Theme", L, y, W),
        themeList(o, L, y + 30, lw)
      ].concat(themeInfo(o, ix, y + 30, iw), iface(o, L, midY, half), controller(o.osk, L + half + 20, midY, W - half - 20), updates(o.update, L, updY, W), [
        Object.assign(button("mx_credits", "Credits & licenses", L, botY, bq), { align: 2 }),
        Object.assign(button("mx_welcome", "Welcome dialog", L + (bq + 10), botY, bq), { align: 2, tooltip: "Shows the welcome dialog again in the main menu" }),
        Object.assign(button("mx_myreports", "My Reports", L + 2 * (bq + 10), botY, bq), { align: 2, tooltip: "The replies to your reports (also the bell in the main menu)" }),
        Object.assign(button("mx_report", "Report a problem", L + 3 * (bq + 10), botY, bq), { align: 2 })   // (also Alt+Shift+F everywhere - report.js)
      ])
    };
  }
  root.MXBMenusDialog = { NAME: NAME, HANDLE: HANDLE, AREA: AREA, build: build, prompt: prompt, offers: offers, PROMPT: PROMPT, plugUp: pluginUpdatesPopup, plugList: plugList, PLUGUP: PLUGUP_POPUP, credits: creditsPopup, CREDITS: CREDITS_POPUP };
  if (typeof module !== "undefined") module.exports = root.MXBMenusDialog;   // node: editor build (tools/own_dialogs.js)
})(typeof window !== "undefined" ? window : globalThis);
