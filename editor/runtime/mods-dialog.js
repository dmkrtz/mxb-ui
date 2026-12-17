/* MXB-UI - own dialog "idd_mxbui_mods": the MXB-Mods widget of the main menu. it should look like the main menu
 * itself and attach to it at the bottom - so it is built like main_menu: the same semi-transparent black box as the menu's panel
 * on the left (ID_DARKBOX 0x7F000000, flush with it and the screen's bottom / right edge: together an "L"), light game text like
 * the menu buttons, text buttons with the game's hover / pressed sprites (b_button2 / b_button3, like the "Scene" button) for the
 * feeds and "Browse"; the cards: the mod's picture, its category in the game's red, its name light, details light grey. Drawn by
 * the generic renderer like every dialog, so each theme styles it like its main menu (dark themes convert the colours).
 * Second look "window" (page MXB-Mods > Look): the theme's dialog surface (chassis), the game's horizontal
 * tabs and popup button, dark text on the light surface - the look of 0.11.4; it fits every theme, also own main menus.
 * Behaviour (when it shows, the data, clicks): mxbmods.js.
 *   MXBModsDialog.build({ style: "menu" | "window", feed, items: [{ thumb, cat, name, meta, tip }], note, cards, right }) -> dialog
 * Items: ID_DARKBOX (the panel), mxm_title, mxm_kicker, mxm_tab_trending / _popular / _newest, mxm_browse,
 *        per card i: mxm_back<i> (darkbox), mxm_thumb<i> (image), mxm_cat<i>, mxm_name<i>, mxm_meta<i>, mxm_card<i> (the button)
 */
(function (root) {
  "use strict";
  var T = { BUTTON: 1, TAB: 2, TEXT: 10, BITMAP: 11, DARKBOX: 12 };
  var NAME = "idd_mxbui_mods", HANDLE = 0x7f00a007;
  var R = function (x, y, w, h) { return [x / 1600, (x + w) / 1600, y / 900, (y + h) / 900]; };
  var LIGHT = 0xFFF0F0F0, DIM = 0xFFB4B4B4, RED = 0xFF283CF0, PANEL = 0x7F000000, CARD = 0x59000000;   // (main_menu's panel colour)
  var MENU_W = 340;   // main_menu's panel: 0 .. 0.2125 of the width (template pixels)
  var FEEDS = [["trending", "Trending"], ["popular", "Popular"], ["newest", "Newest"]];
  function base(o) { return Object.assign({ hidden: 0, disabled: 0, fs: 0.02222, font: "main.fnt", align: 0, px: 0.00125, py: 0 }, o); }
  function text(name, txt, x, y, w, color, extra) { return base(Object.assign({ type: T.TEXT, name: name, text: txt, color: color, back: 0, rect: R(x, y, w, 20) }, extra)); }
  function textButton(name, label, x, y, w, on, extra) {   // like the menu's bottom-row buttons ("Scene"): light text, the game's hover / pressed sprites
    return base(Object.assign({ type: T.BUTTON, name: name, text: label, on: on ? 1 : 0, s1: "", s2: "b_button2.tga", s3: "b_button3.tga",
      c1: LIGHT, c2: LIGHT, c3: LIGHT, align: 1, px: 0.00625, py: 0.00556, rect: R(x, y, w, 32) }, extra));
  }
  // ---- look "window": the theme's dialog (chassis), game tabs, dark text (0.11.4)
  var BLACK = 0xFF000000, GRAY = 0xFF505050, BOX = 0xFFDCDCDC;
  function buildWindow(o) {
    var x0 = o.left != null ? o.left : 372, right = o.right || 1572, w = right - x0, n = o.cards || 5, pad = 22, gap = 14;
    var cw = Math.floor((w - 2 * pad - (n - 1) * gap) / n), th = Math.round(cw * 7 / 16);
    var h = 56 + th + 70 + pad, y0 = 862 - h, cy = y0 + 56;   // (as tall as the cards need, bottom just above the game's bottom bar)
    var items = [
      base({ type: T.BITMAP, name: "ID_BITMAP", sprite: "dialog440x470.tga", rect: R(x0, y0, w, h) }),
      text("mxm_title", "MXB-Mods", x0 + pad, y0 + 16, 145, BLACK, { fs: 0.02667, rect: R(x0 + pad, y0 + 16, 145, 26) }),   // (ends before the kicker at +150)
      text("mxm_kicker", "Community content", x0 + pad + 150, y0 + 23, 220, GRAY, { fs: 0.01556 })
    ];
    var tw = 112, bw = 250, tx = right - pad - bw - 10 - FEEDS.length * (tw + 4);
    FEEDS.forEach(function (f, i) {
      items.push(base({ type: T.TAB, name: "mxm_tab_" + f[0], group: 0, active: o.feed === f[0] ? 1 : 0, text: f[1], s1: "tabh1.tga", s2: "tabh2.tga",
        c1: LIGHT, c2: BLACK, px: 0.00625, py: 0.00556, rect: R(tx + i * (tw + 4), y0 + 16, tw, 28) }));
    });
    items.push(base({ type: T.BUTTON, name: "mxm_browse", text: "Browse mxb-mods.com", on: 0, s1: "button1.tga", s2: "button2.tga", s3: "button3.tga",
      c1: LIGHT, c2: LIGHT, c3: LIGHT, align: 2, px: 0.00625, py: 0.00556, rect: R(right - pad - bw, y0 + 16, bw, 28), tooltip: "The whole site in the game's browser" }));
    var list = o.items || [];
    for (var i = 0; i < n; i++) {
      var it = list[i], x = x0 + pad + i * (cw + gap);
      if (list.length && !it) continue;   // (the feed has fewer mods than slots: no empty cards - while it loads, the empty slots stay)
      items.push(base({ type: T.DARKBOX, name: "mxm_back" + i, color: BOX, rect: R(x, cy, cw, h - 56 - pad) }));
      items.push(base({ type: T.BITMAP, name: "mxm_thumb" + i, url: it ? it.thumb || "" : "", rect: R(x, cy, cw, th) }));
      if (it) {
        items.push(text("mxm_cat" + i, it.cat || "", x + 8, cy + th + 6, cw - 16, RED, { fs: 0.01556 }));
        items.push(text("mxm_name" + i, it.name || "", x + 8, cy + th + 24, cw - 16, BLACK, { fs: 0.02 }));
        items.push(text("mxm_meta" + i, it.meta || "", x + 8, cy + th + 46, cw - 16, GRAY, { fs: 0.01556 }));
        items.push(base({ type: T.BUTTON, name: "mxm_card" + i, text: "", on: 0, s1: "", s2: "", s3: "", c1: LIGHT, c2: LIGHT, c3: LIGHT,
          rect: R(x, cy, cw, h - 56 - pad), tooltip: it.tip || "" }));
      } else if (i === 0 && o.note) items.push(text("mxm_note", o.note, x + 8, cy + th + 24, w - 2 * pad - 16, GRAY));
    }
    return { h: HANDLE, name: NAME, visible: 1, modal: 0, blocked: 0, own: true, chassis: true, items: items };
  }
  // o.left / o.right: the edges in template px (a wider page area of a fluid theme: past the 16:9 stage - mxbmods.js room(); the right one
  // narrower while "Now playing" sits bottom right); o.cards: 5, up to 8 in a wide window (3 when narrow)
  function build(o) {
    o = o || {};
    if (o.style === "window") return buildWindow(o);
    var x0 = o.left != null ? o.left : MENU_W, right = o.right || 1600, w = right - x0, n = o.cards || 5, pad = 30, gap = 16;   // (as much room as the modals)
    var cw = Math.floor((w - 2 * pad - (n - 1) * gap) / n), th = Math.round(cw * 7 / 16);
    var padB = 16, h = 60 + th + 70 + padB, y0 = 900 - h, cy = y0 + 60;   // (down to the bottom - only a narrow edge there)   // (as tall as the cards need, flush with the bottom)
    var items = [
      base({ type: T.DARKBOX, name: "ID_DARKBOX", color: PANEL, rect: R(x0, y0, w, h) }),   // (like main_menu's panel - square, flush)
      text("mxm_title", "MXB-Mods", x0 + pad, y0 + 14, 180, LIGHT, { fs: 0.03333, rect: R(x0 + pad, y0 + 14, 180, 32) }),   // (ends before the kicker at +190)
    ];
    // the header in one row without overlaps, in every language and also narrow (while "Now playing" sits bottom right): the browse
    // button as wide as its text (German "mxb-mods.com durchsuchen" was cut at 250); not enough room - only "mxb-mods.com", narrower
    // tabs, and the kicker goes before anything overlaps (estimated widths: ~12.5 px per character of the game font at this size)
    var tr = root.MXB && root.MXB.tr ? root.MXB.tr : function (s) { return s; };
    var estW = function (s, px) { return Math.round(String(s).length * px); };
    var titleEnd = x0 + pad + 185, kick = tr("Community content"), kickEnd = x0 + pad + 190 + estW(kick, 9.5);
    var browse = tr("Browse mxb-mods.com"), bw = Math.max(250, estW(browse, 12.5) + 24), tw = 130;
    var tabsMin = 0; FEEDS.forEach(function (f) { tabsMin = Math.max(tabsMin, estW(tr(f[1]), 12.5) + 16); });
    var tabX = function () { return right - pad - bw - 16 - FEEDS.length * tw; };
    if (tabX() < titleEnd + 10) { browse = "mxb-mods.com"; bw = estW(browse, 12.5) + 24; }
    if (tabX() < titleEnd + 10) tw = Math.max(tabsMin, Math.floor((right - pad - bw - 16 - titleEnd - 10) / FEEDS.length));
    var tx = tabX();
    if (tx >= kickEnd + 10) items.push(Object.assign(text("mxm_kicker", kick, x0 + pad + 190, y0 + 24, Math.min(240, tx - 10 - (x0 + pad + 190)), DIM, { fs: 0.01778 }), { noTranslate: 1 }));
    FEEDS.forEach(function (f, i) { items.push(textButton("mxm_tab_" + f[0], f[1], tx + i * tw, y0 + 14, tw, o.feed === f[0], { align: 2 })); });
    items.push(Object.assign(textButton("mxm_browse", browse, right - pad - bw, y0 + 14, bw, false, { align: 1, tooltip: "The whole site in the game's browser" }), { noTranslate: 1 }));
    var list = o.items || [];
    for (var i = 0; i < n; i++) {
      var it = list[i], x = x0 + pad + i * (cw + gap), ch = h - 60 - padB;
      if (list.length && !it) continue;
      items.push(base({ type: T.DARKBOX, name: "mxm_back" + i, color: CARD, rect: R(x, cy, cw, ch) }));
      items.push(base({ type: T.BITMAP, name: "mxm_thumb" + i, url: it ? it.thumb || "" : "", rect: R(x, cy, cw, th) }));
      if (it) {
        items.push(text("mxm_cat" + i, it.cat || "", x + 8, cy + th + 6, cw - 16, RED, { fs: 0.01556 }));
        items.push(text("mxm_name" + i, it.name || "", x + 8, cy + th + 24, cw - 16, LIGHT, { fs: 0.02 }));
        items.push(text("mxm_meta" + i, it.meta || "", x + 8, cy + th + 46, cw - 16, DIM, { fs: 0.01556 }));
        items.push(base({ type: T.BUTTON, name: "mxm_card" + i, text: "", on: 0, s1: "", s2: "", s3: "", c1: LIGHT, c2: LIGHT, c3: LIGHT,
          rect: R(x, cy, cw, ch), tooltip: it.tip || "" }));
      } else if (i === 0 && o.note) items.push(text("mxm_note", o.note, x + 8, cy + th + 24, w - 2 * pad - 16, DIM));
    }
    return { h: HANDLE, name: NAME, visible: 1, modal: 0, blocked: 0, own: true, items: items };
  }
  root.MXBModsDialog = { NAME: NAME, HANDLE: HANDLE, build: build };
  if (typeof module !== "undefined") module.exports = root.MXBModsDialog;
})(typeof window !== "undefined" ? window : globalThis);
