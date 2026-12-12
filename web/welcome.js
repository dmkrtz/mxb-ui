/*
 * MXB-UI - welcome dialog of a new installation. Shown once in the main menu (after the game's splash and
 * after a possible update question) when the plugin has just written its htmlui.ini - a new installation.
 * Layout (two columns, in the game's style):
 *   title + thank you
 *   left  "What you get": five features, each an icon (web/welcome/*.svg), a name and one line
 *   right "Your choices": preview of the theme with three views (main menu / settings / bike selection - the theme's
 *         preview-1..3.jpg, made by tools/Make-ThemePreviews.ps1), theme (applied at once: the page reloads into it and the
 *         dialog comes back), menu background (locked with an own one installed: misc\bg)
 *   bottom: "Let's ride" (Start / Options on the controller, Enter) - closes it for good; B / Esc do nothing here
 * Built from the game's elements (texts, headings, dropdowns, buttons, pictures) with the modal chassis (chassis: true), so
 * every theme styles it like its own dialogs; the positions are fixed (template pixels 1600 x 900).
 * Plugin -> page: {type:"welcome", show, customBg, bg, channel, version, online (0 off, 1 anonymous, 2 public)}
 * Page -> plugin: "welcome\tdone" | "welcome\tbg\t<index>" | "welcome\tonline\t<0|1|2>" | "theme\t<name>" | "update\tchannel\t<stable|preview>"
 */
(function (root) {
  "use strict";
  var NAME = "idd_mxbui_welcome", HANDLE = 0x7f00a012;
  var T = { BUTTON: 1, TAB: 2, PULL: 9, TEXT: 10, BITMAP: 11, DARKBOX: 12 };
  var R = function (x, y, w, h) { return [x / 1600, (x + w) / 1600, y / 900, (y + h) / 900]; };
  var BLACK = 0xFF000000, GRAY = 0xFF505050, LIGHT = 0xFFF0F0F0;
  var BG = ["Game default (grey)", "Black", "Graphite", "Night blue", "Warm dark"];
  var VIEWS = ["Main menu", "Settings", "Bike selection"];
  // Online Services (entries top to bottom: public, anonymous, off - the plugin's values 2, 1, 0)
  var ONLINE = ["Public - name and avatar shown", "Anonymous - no Steam ID sent", "Off - nothing is sent"];
  var ONLINE_NOTE = ["Off: no live rider list and no avatars in the server browser.",
                     "Live server browser and avatars - you are only counted.",
                     "For the live server browser, live values and riders' avatars."];
  var FEATURES = [
    // what the player gains (show the advantages, all of them) - one line each, at most ~64 characters
    ["menus", "Every menu, rebuilt", "Original look or themes, sharp text, Xbox / PS buttons"],
    ["players", "Live player view", "Tab: riders, lap times, positions and a live track map"],
    ["chat", "Better chat", "Themed chat feed, quick chat on the D-pad, clear notices"],
    ["scene", "Your menus, your scene", "Camera, sun, rider - and your music: files, YouTube, Spotify"],
    ["plugins", "All plugins in one window", "F8 - MXBMRP3 and other plugins, also while riding"],
    // Online Services: on (public) by default - what it is for, and the choice on the right (public / anonymous / off)
    ["online", "Online Services", "Live server browser with riders and live values, Steam avatars"]
  ];
  var st = null, themes = null, desc = {}, view = 0;
  var current = ((/[?&]theme=([\w-]+)/.exec(typeof location !== "undefined" ? location.search : "") || [0, "original"])[1]);   // (node: editor build)
  var send = function (m) { if (root.chrome && root.chrome.webview) root.chrome.webview.postMessage(m); else console.log("-> game:", m); };
  function redraw() { if (root.MXBGeneric && root.MXBGeneric.onChange) root.MXBGeneric.onChange(); }
  function base(o) { return Object.assign({ hidden: 0, disabled: 0, fs: 0.02222, font: "main.fnt" }, o); }
  function text(name, t, x, y, w, color, fs) { return base({ type: T.TEXT, name: name, text: t, color: color || BLACK, back: 0, px: 0, py: 0, fs: fs || 0.02222, rect: R(x, y, w, Math.round((fs || 0.02222) * 900) + 2) }); }
  function heading(name, t, x, y, w) { return base({ type: T.TEXT, name: name, text: t, color: LIGHT, back: BLACK, px: 0.00625, py: 0, rect: R(x, y, w, 20) }); }
  // a button like the game's (text right-aligned, like "Reload interface" on the Menus page)
  function button(name, t, x, y, w, h, on) {
    return base({ type: T.BUTTON, name: name, text: t, on: on ? 1 : 0, s1: "button1.tga", s2: "button2.tga", s3: "button3.tga",
      c1: LIGHT, c2: LIGHT, c3: LIGHT, px: 0.00625, py: 0.00556, align: 1, rect: R(x, y, w, h || 30) });
  }
  // a button of the modals' dark bar (like "Yes" / "No" in the game's exit question, popup.js): no own surface, text at its edge
  function barButton(name, t, x, y, w, align) {
    return base({ type: T.BUTTON, name: name, text: t, on: 0, s2: "b_button2.tga", s3: "b_button3.tga",
      c1: LIGHT, c2: LIGHT, c3: LIGHT, px: 0.00625, py: 0.00556, align: align, rect: R(x, y, w, 30) });
  }
  function pull(name, entries, sel, x, y, w, disabled) {
    return base({ type: T.PULL, name: name, open: 0, noSel: 0, search: 0, sel: sel, visRows: Math.min(10, entries.length), color: 0xFF3C3C3C, back: 0xFFDCDCDC,
      pullBack: 0xC8000000, pullC1: 0xFFFFFFFF, pullC2: 0xFF28C8F0, box: [(x + 20) / 1600, (x + w) / 1600, y / 900, (y + 20) / 900],
      arrowRect: [x / 1600, (x + 20) / 1600, y / 900, (y + 20) / 900], fs: 0.02, px: 0.00313, py: 0.00111,
      text: entries[sel] || "", entries: entries, disabled: disabled ? 1 : 0, rect: R(x, y, w, 20) });
  }
  // the installed themes and their one-line descriptions (theme.json), like the Menus page
  function loadThemes() {
    if (themes) return;
    themes = [current];
    var list = function (l) {
      themes = l.filter(function (t) { return !/^(dark|original-improved)$/.test(t); });   // (aliases of older names)
      themes.forEach(function (t) {
        fetch("themes/" + t + "/theme.json").then(function (r) { return r.json(); }).then(function (j) { desc[t] = j.description || ""; redraw(); }).catch(function () {});
      });
      redraw();
    };
    if (root.MXB_THEMES && root.MXB_THEMES.length) list(root.MXB_THEMES);
    else if (typeof fetch === "function") fetch("themes/index.json").then(function (r) { return r.json(); }).then(list).catch(function () {});
  }
  function msg(m) { st = m && m.show ? m : null; if (st) loadThemes(); redraw(); }
  // only in the main menu, nothing of the game on top of it (exit question ...)
  function inMainMenu(gs) { return !!gs && (gs.dialogs || []).some(function (d) { return d.visible && !d.blocked && /^main_menu$/i.test(d.name); }); }
  function build() {
    var P = { x: 180, y: 95, w: 1240, h: 710 }, L = P.x + 30, Rx = P.x + 640, CWl = 570, CWr = 570;
    var names = themes || [current], sel = Math.max(0, names.indexOf(current));
    var items = [
      base({ type: T.DARKBOX, name: "mx_wel_dim", color: 0x7F000000, rect: R(0, 0, 1600, 900) }),
      base({ type: T.BITMAP, name: "mx_wel_box", sprite: "dialog600x200.tga", rect: R(P.x, P.y, P.w, P.h) }),
      text("mx_wel_title", "Welcome to MXB-UI", L, P.y + 22, 900, BLACK, 0.045),
      text("mx_wel_sub", "Thank you for installing MXB-UI " + (st && st.version || "") + " - the MX Bikes interface, rebuilt. A few quick choices and you are on track.", L, P.y + 72, P.w - 60, GRAY, 0.022),
      heading("mx_wel_get", "What you get", L, P.y + 115, CWl),
      heading("mx_wel_choices", "Your choices", Rx, P.y + 115, CWr)
    ];
    FEATURES.forEach(function (f, i) {
      var y = P.y + 150 + i * 62;
      items.push(base({ type: T.BITMAP, name: "mx_wel_ico" + i, url: "welcome/" + f[0] + ".svg", rect: R(L, y, 40, 40) }));
      items.push(text("mx_wel_f" + i, f[1], L + 54, y + 1, CWl - 54, BLACK, 0.024));
      items.push(text("mx_wel_fs" + i, f[2], L + 54, y + 25, CWl - 54, GRAY, 0.018));
    });
    items.push(text("mx_wel_keys", "F9: the game's own menus  -  Alt+Shift+F: report a problem", L, P.y + 530, CWl, GRAY, 0.018));
    // right: the theme in three views - tabs like the game's (tabh1 / tabh2) right on top of the picture
    var pw = CWr, th = 28, tw = Math.floor(pw / 3), py = P.y + 145 + th, ph = Math.round(pw * 9 / 16);
    VIEWS.forEach(function (v, i) {
      items.push(base({ type: T.TAB, name: "mx_wel_view" + i, group: 0, active: i === view ? 1 : 0, text: v, s1: "tabh1.tga", s2: "tabh2.tga",
        c1: LIGHT, c2: BLACK, px: 0.00625, py: 0.00556, rect: R(Rx + i * tw, P.y + 145, i === 2 ? pw - 2 * tw : tw, th) }));
    });
    items.push(base({ type: T.BITMAP, name: "mx_wel_preview", url: "themes/" + current + "/preview-" + (view + 1) + ".jpg", rect: R(Rx, py, pw, ph) }));
    var fy = py + ph + 16;
    var lw = 190;   // (label column)
    items.push(text("mx_wel_theme_label", "Theme:", Rx, fy, lw));
    items.push(pull("mx_wel_theme", names.map(function (t) { return t + (desc[t] ? " - " + desc[t] : ""); }), sel, Rx + lw, fy, pw - lw));
    items.push(text("mx_wel_bg_label", "Menu background:", Rx, fy + 30, lw));
    items.push(st && st.customBg ? pull("mx_wel_bg", ["Your own (misc\\bg) - left as it is"], 0, Rx + lw, fy + 30, pw - lw, true)
                                 : pull("mx_wel_bg", BG, Math.max(0, Math.min(4, st ? st.bg || 0 : 0)), Rx + lw, fy + 30, pw - lw));
    items.push(text("mx_wel_upd_label", "Updates:", Rx, fy + 60, lw));
    items.push(pull("mx_wel_channel", ["Stable - tested releases (recommended)", "Preview - every new version first"], st && st.channel === "preview" ? 1 : 0, Rx + lw, fy + 60, pw - lw));
    items.push(text("mx_wel_online_label", "Online Services:", Rx, fy + 90, lw));
    var on = st ? Math.max(0, Math.min(2, st.online == null ? 2 : st.online)) : 2;
    items.push(pull("mx_wel_online", ONLINE, 2 - on, Rx + lw, fy + 90, pw - lw));
    items.push(text("mx_wel_online_note", ONLINE_NOTE[on], Rx, fy + 116, pw, GRAY, 0.016));
    // bottom: the modals' button bar (like the game's exit question) - "Let's ride" at its right end, like "No" / "Cancel"
    items.push(base({ type: T.DARKBOX, name: "mx_wel_bar", color: 0x7F000000, rect: R(P.x + 10, P.y + P.h - 40, P.w - 20, 30) }));
    // the main action (id_start): Start / Options / Menu on the controller, like "Start" in the bike selection - not B
    // (where to change it later - in the bar, so the dialog itself stays clear)
    items.push(text("mx_wel_later", "Change it later: Settings > Interface  -  Online Services: Settings > Plugins > MXB-UI > Online", P.x + 30, P.y + P.h - 35, P.w - 300, LIGHT, 0.018));
    items.push(barButton("id_start", "Let's ride", P.x + P.w - 10 - 200, P.y + P.h - 40, 200, 1));
    return { h: HANDLE, name: NAME, visible: 1, modal: 1, blocked: 0, own: true, chassis: true, items: items, onAct: onAct };
  }
  function dialogs(gs) {
    if (!st || !inMainMenu(gs)) return [];
    if (root.MXBMenus && root.MXBMenus.promptOpen && root.MXBMenus.promptOpen()) return [];   // the update question first
    return [build()];
  }
  function onAct(name, action, value) {
    var n = String(name || "").toLowerCase();
    if (/^mx_wel_view\d$/.test(n) && (action === "click" || action === "select")) { view = +n.slice(-1); redraw(); return true; }
    if (n === "mx_wel_theme" && action === "pick") {
      var t = (themes || [])[+value];
      if (t && t !== current) { current = t; if (root.MXBNav && root.MXBNav.rememberForReload) root.MXBNav.rememberForReload("mx_wel_theme"); send("theme\t" + t); }   // the plugin saves it and reloads the page into the theme - the dialog comes back
      return true;
    }
    if (n === "mx_wel_bg" && action === "pick") { if (st && !st.customBg) { st.bg = +value; send("welcome\tbg\t" + (+value)); redraw(); } return true; }
    if (n === "mx_wel_online" && action === "pick") { if (st) { st.online = 2 - Math.max(0, Math.min(2, +value)); send("welcome\tonline\t" + st.online); redraw(); } return true; }
    if (n === "mx_wel_channel" && action === "pick") { if (st) { st.channel = +value === 1 ? "preview" : "stable"; send("update\tchannel\t" + st.channel); redraw(); } return true; }
    if (n === "id_start" && (action === "click" || action === "select")) { st = null; send("welcome\tdone"); redraw(); return true; }
    return true;
  }
  root.MXBWelcome = { msg: msg, dialogs: dialogs, isOpen: function () { return !!st; }, NAME: NAME };
  if (typeof module !== "undefined") module.exports = root.MXBWelcome;   // node: editor build (tools/own_dialogs.js - sample page)
})(typeof window !== "undefined" ? window : globalThis);
