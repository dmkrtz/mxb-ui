/* MXB-UI - page "Plugins" in the game's Settings: the settings of other plugins (mxbui_plugin_api.h).
 *
 * Other plugins register with our plugin and publish a JSON description of their settings; our plugin passes the
 * list ({type:"plugins"}) and the descriptions ({type:"plugin", h, json}) to this page. What the player does goes back
 * as events ("plugin\t<handle>\t<json>"); the plugin applies them and publishes its new state.
 * The page itself is the own dialog "idd_mxbui_plugins" (data: plugins-dialog.js), opened by menus.js (tab "Plugins").
 * Browser preview: ?plugins-demo adds a small demo plugin (to try the page without the game).
 */
(function () {
  "use strict";
  var D = window.MXBPluginsDialog, EDITOR = /[?&]editor(&|$)/.test(location.search);
  var plugins = [], descs = {}, cur = 0, page = "", scroll = 0, capture = null, confirm = null, sendFn = function () {}, rerender = function () {}, shown = false, lastBuilt = null;
  var hasWebview = !!(window.chrome && window.chrome.webview), stateMode = false;

  function plugin() { return plugins[cur] || null; }
  function desc() { var p = plugin(); return p ? descs[p.h] || null : null; }
  function send(ev) {
    var p = plugin(); if (!p) return;
    if (p.demo) { if (p.id === "demo") demo.event(ev); return; }   // a recorded file: read only
    if (/^@slot-/.test(page) && ev && /^(set|step|press|bind)$/.test(ev.type)) ev = Object.assign({}, ev, { slot: page.slice(6) });   // (API 6: a block of a game page, shown here as a page)
    sendFn("plugin\t" + p.h + "\t" + JSON.stringify(ev));
  }
  // ---- API 6 slots (slots.js): the blocks a plugin put into a game page (SetSlot) are also pages of its window "@slot-<slot>" (menu only) -
  // the "Extras" button of the game page opens the window there, and themes without room for the block show it only this way
  var slotPages = {};   // handle -> [{id, slot, label, menu, items}]
  function slotPagesOf(p) { return p && slotPages[p.h] ? slotPages[p.h] : []; }
  function setSlots(list) {
    var np = {};
    (Array.isArray(list) ? list : []).forEach(function (b) {
      var d; try { d = JSON.parse(b.json); } catch (e) { return; }
      if (!d || typeof d !== "object" || typeof b.slot !== "string" || !/^[a-z0-9_-]{1,32}$/.test(b.slot)) return;
      (np[b.h] = np[b.h] || []).push({ id: "@slot-" + b.slot, slot: b.slot, label: String(d.title || "Extras"), menu: 1, items: Array.isArray(d.items) ? d.items : [] });
    });
    slotPages = np;
    if (window.MXBSlots) window.MXBSlots.changed();
    if (shown) rerender();
  }
  // the page shown: from the description (its "page"), else the first page
  // (a page marked "menu": 1 is about the menus only - e.g. MXB-UI's "Scene", "MXB-Mods": not offered in the window on the track)
  function riding() { var st = window.MXB_STATE ? window.MXB_STATE() : null; return !!(st && /^mtrack/i.test(st.page || "")); }
  // a whole plugin that is about the menus / the game start only (description "menu": 1, or every page marked so; MXB Runtime Fixes): not in the
  // window on the track - it lists what is worth setting while riding
  function menuOnly(p) { var d = descs[p.h]; return p.id === "mxb-fixes" || !!(d && (d.menu || (Array.isArray(d.pages) && d.pages.length && d.pages.every(function (x) { return x.menu; })))); }
  function trackList() { if (!riding()) return plugins; var l = plugins.filter(function (p) { return !menuOnly(p); }); return l.length ? l : plugins; }
  // the description as shown: on the track without the menu-only pages (the page list of the window must not offer them)
  // (the same object as long as the description does not change: a new one each frame rebuilt the window between mouse down and up -
  // buttons and check boxes lost their clicks on the track)
  var shownCache = { src: null, slots: null, riding: false, out: null };
  function shownDesc() {
    // the pages as shown: while riding without the menu-only pages, and with the pages of the plugin's slot blocks (API 6) - otherwise the window
    // opened by "Extras" would name the wrong page (the first one of the plugin) in its page list
    var d = desc(); if (!d) return d;
    var sp = slotPagesOf(plugin()), rd = riding();
    if (!rd && !sp.length) return d;
    if (shownCache.src !== d || shownCache.slots !== sp || shownCache.riding !== rd) { shownCache.src = d; shownCache.slots = sp; shownCache.riding = rd; shownCache.out = Object.assign({}, d, { pages: pages() }); }
    return shownCache.out;
  }
  function pages() { var d = desc(), ps = (d && Array.isArray(d.pages) ? d.pages : []).concat(slotPagesOf(plugin())); return riding() ? ps.filter(function (x) { return !x.menu; }) : ps; }
  function currentItems() {
    if (/^@slot-/.test(page)) { var sg = pages().filter(function (x) { return x.id === page; })[0]; return sg ? sg.items : []; }
    var d = desc(); if (!d) return [];
    if (Array.isArray(d.items) && (!d.page || d.page === page)) return d.items;      // lazy plugins: items of the shown page
    var pg = pages().filter(function (x) { return x.id === page; })[0];
    return pg && Array.isArray(pg.items) ? pg.items : [];
  }
  function fixPage() {
    var ps = pages();
    if (!ps.some(function (x) { return x.id === page; })) { var d = desc(); page = d && d.page && ps.some(function (x) { return x.id === d.page; }) ? d.page : (ps[0] ? ps[0].id : ""); }
  }

  // ---- the area for the rows: from the theme's template (element "mx_items_area"), otherwise the default
  function area(name, def, dlgName) {
    var h = document.querySelector('.g-dlg.tpl[data-name="' + (dlgName || D.NAME) + '" i] [item="' + (name || "mx_items_area") + '" i]');
    if (!h || h.style.getPropertyValue("--x") === "") {
      // not on the page yet (first picture): the template text knows the place already - no jump after the first frame
      var tr = window.MXBGeneric.templateRect && window.MXBGeneric.templateRect(dlgName || D.NAME, name || "mx_items_area");
      return tr || def || D.AREA;
    }
    var g = function (n) { return parseFloat(h.style.getPropertyValue(n)) || 0; };
    return { x: g("--x"), y: g("--y"), w: g("--w"), h: g("--h") };
  }
  // the page area "mx_plugins_area" of the theme's template (null: an older template that places every element itself)
  // Laid out (a fluid theme stretches it to the window): its real place in stage units, the units the rows are placed in - the rows were
  // made for the template's width and ended far left of the panel's edge in a wide window (2.4:1, 2026-12-14). layoutArea(): see decorate().
  // The units: the rows are drawn in var(--u) (base.css: the stage's width / 1600 TIMES the UI scale), so the area is measured in
  // that same unit - measured against the stage's width it was too wide by the UI scale (110 / 125 %: the rows overlapped the page
  // list by up to 66 px in the game, 2026-12-14). A probe of 1600 --u in the dialog gives the unit where the rows are.
  function unitPx(h) {
    var p = document.createElement("div");
    p.style.cssText = "position:absolute;left:0;top:0;visibility:hidden;pointer-events:none;height:0;width:calc(1600 * var(--u))";
    (h.closest(".g-dlg") || document.body).appendChild(p);
    var w = p.getBoundingClientRect().width; p.remove();
    return w;
  }
  function laidOutArea(h) {
    var s = document.getElementById("stage"), q = h && h.getBoundingClientRect(), r = s && s.getBoundingClientRect();
    if (!q || !r || q.width < 50 || q.height < 50 || r.width < 50) return null;
    var u = unitPx(h), k = 1600 / (u > 50 ? u : r.width);
    return { x: Math.round((q.left - r.left) * k), y: Math.round((q.top - r.top) * k), w: Math.round(q.width * k), h: Math.round(q.height * k) };
  }
  function pageArea() {
    var h = document.querySelector('.g-dlg.tpl[data-name="' + D.NAME + '" i] [item="mx_plugins_area" i]');
    var m = h && h.classList.contains("bound") ? laidOutArea(h) : null;
    if (m) return m;
    if (h && h.style.getPropertyValue("--x") !== "") { var g = function (n) { return parseFloat(h.style.getPropertyValue(n)) || 0; }; return { x: g("--x"), y: g("--y"), w: g("--w"), h: g("--h") }; }
    var tr = window.MXBGeneric.templateRect && window.MXBGeneric.templateRect(D.NAME, "mx_plugins_area");
    if (tr) return tr;
    var legacy = window.MXBGeneric.templateRect && window.MXBGeneric.templateRect(D.NAME, "mx_items_area");
    return legacy ? null : D.PAGE;   // no template at all: the default page
  }
  var usedArea = null, usedFooter = null, usedPage = null;
  function dialog() {
    fixPage();
    usedPage = pageArea();
    usedArea = usedPage ? null : area();
    var d = D.build({ plugins: plugins, plugin: cur, desc: desc(), page: page, items: currentItems(), scroll: scroll, pageArea: usedPage, area: usedArea, footer: (usedFooter = usedPage ? null : area("mx_footer", D.FOOTER)), capture: capture, confirm: confirm });
    scroll = d.scroll; lastBuilt = d;
    d.onAct = onAct;
    return d;
  }

  // ---- the plugin window (idd_mxbui_window): one window for the menus and for riding - docked to the right edge, or
  // undocked as a window moved by its title and resized at its corner. Each context (menus / riding) keeps its own state:
  // menus start docked, riding starts floating; saved.
  var F = D.WINDOW, floating = false, side = false, lastRect = "";   // side = opened in the menus (not riding)
  var winCfg = { menu: { dock: true, x: 1110, y: 110, w: 470, h: 660 }, ride: { dock: false, x: 1110, y: 110, w: 470, h: 660 } };
  try {
    var sv = JSON.parse(localStorage.getItem("mxbui.window") || "null"), old = JSON.parse(localStorage.getItem("mxbui.side") || "null");
    if (old) Object.assign(winCfg.menu, old);   // (0.9.54 and older: the side menu's state)
    if (sv) { Object.assign(winCfg.menu, sv.menu || {}); Object.assign(winCfg.ride, sv.ride || {}); }
  } catch (e) { /* default */ }
  function cfg() { return side ? winCfg.menu : winCfg.ride; }
  function saveSide() { try { localStorage.setItem("mxbui.window", JSON.stringify(winCfg)); } catch (e) { /* private mode */ } }
  function clampSide() {
    var c = cfg();
    var V = D.viewTpl && D.viewTpl(), VW = V ? Math.round(V.w) : 1600, VH = V ? Math.round(V.h) : 900;   // (own-flow themes: the real screen in template px)
    c.w = Math.max(360, Math.min(VW, Math.round(c.w))); c.h = Math.max(300, Math.min(VH, Math.round(c.h)));
    c.x = Math.max(0, Math.min(VW - c.w, Math.round(c.x))); c.y = Math.max(0, Math.min(VH - c.h, Math.round(c.y)));
  }
  function sideWin() { var c = cfg(); if (c.dock) return null; clampSide(); return { x: c.x, y: c.y, w: c.w, h: c.h }; }
  function fname() { return F.NAME; }
  function floatDialog() {
    var vis = trackList();
    if (plugin() && vis.indexOf(plugin()) < 0) { send({ type: "close" }); cur = plugins.indexOf(vis[0]); page = ""; scroll = 0; fixPage(); send({ type: "open", page: page }); }
    fixPage();
    var d = F.build({ plugins: vis, plugin: Math.max(0, vis.indexOf(plugin())), desc: shownDesc(), page: page, items: currentItems(), scroll: scroll, capture: capture, confirm: confirm, win: sideWin() });
    scroll = d.scroll; lastBuilt = d;
    d.onAct = onAct;
    return d;
  }
  function floatRoot() { return document.querySelector('.g-dlg[data-name="' + fname() + '" i]'); }
  function stageScale() { var V = D.viewTpl && D.viewTpl(); if (V) return V.u; var s = document.getElementById("stage"); return s ? s.clientWidth / 1600 : 1; }
  // own-flow themes: the docked window follows the window shape (its rectangle comes from the real screen size)
  window.addEventListener("resize", function () { if ((floating || stateMode) && D.viewTpl && D.viewTpl()) rerender(); else if (shown && usedPage) setTimeout(rerender, 0); });   // (Settings > Plugins: the measured area changes with the window)
  function applyOffset() {   // docked: base.css slides it in
    var r = floatRoot(); if (!r) return;
    r.style.transform = ""; r.classList.toggle("mx-docked", !!cfg().dock);
  }
  var want = null;   // openFor(): the window opens on this plugin / page (e.g. "Settings" of the music's "Now playing")
  function setFloat(open, pluginId, asSide) {
    if (open && !floating) side = !!asSide;
    if (open && want && !floating) pluginId = want.p;
    if (open && pluginId && !floating) {   // opened for a certain plugin (e.g. MXB-UI's camera / sun in the 3D menus)
      var k = plugins.findIndex(function (p) { return p.id === pluginId; });
      if (k >= 0 && k !== cur) { cur = k; page = ""; scroll = 0; }
      if (k >= 0 && want && want.g) { page = want.g; scroll = 0; }
    }
    if (open) want = null;
    if (open === floating) return;
    floating = open;
    if (open) { shown = true; scroll = 0; fixPage(); send({ type: "open", page: page }); send({ type: "preview", on: true, page: page }); }
    else { if (capture) sendFn("kbd\t0"); capture = confirm = null; send({ type: "preview", on: false, page: page }); send({ type: "close" }); shown = false; }
    rerender();
  }
  function openFloat() { if (hasWebview) sendFn("float\t1"); else setFloat(true); }       // the plugin answers with {"type":"float"}
  function openFor(pluginId, pageId) {
    if (floating) {
      var k = plugins.findIndex(function (p) { return p.id === pluginId; });
      if (k >= 0) { cur = k; page = pageId || ""; scroll = 0; fixPage(); send({ type: "open", page: page }); rerender(); }
      return;
    }
    want = { p: pluginId, g: pageId }; openFloat();
  }
  // a plugin's own request for its window NOW (mxbui_plugin_api.h OpenWindow, API 4): riding, in the replay and in the menus - no waiting for the main
  // menu like ShowWindow. Closed: the core opens it (float 2: it refuses while the HTML layer is off). Open: it switches to the plugin / page, in the
  // same order of events as the player's choice (preview off, close for the old plugin; open, preview on for the new one).
  function apiOpen(id, pg) {
    id = String(id || ""); pg = String(pg || "");
    var k = plugins.findIndex(function (p) { return p.id === id && !p.demo; });
    if (k < 0 || (riding() && trackList().indexOf(plugins[k]) < 0)) return;   // (a menu-only plugin has no page in the window on the track)
    if (!floating) {
      want = { p: id, g: pg };
      setTimeout(function () { if (!floating) want = null; }, 1500);   // (the core refused: the next F8 must not open on this plugin)
      sendFn("float\t2");
      return;
    }
    if (k !== cur) {
      send({ type: "preview", on: false, page: page }); send({ type: "close" });
      cur = k; page = pg; scroll = 0; capture = confirm = null; fixPage(); send({ type: "open", page: page }); send({ type: "preview", on: true, page: page });
    } else if (pg && pg !== page) {
      page = pg; scroll = 0; capture = confirm = null; fixPage(); send({ type: "page", page: page }); send({ type: "preview", on: true, page: page });
    }
    rerender();
  }
  function apiClose() { if (floating) closeFloat(); }
  function closeFloat() { if (hasWebview) sendFn("float\t0"); else setFloat(false); }
  // a plugin's own request for its window (mxbui_plugin_api.h ShowWindow): waits for the main menu with nothing of ours in front
  var wanted = null;
  function wantWindow(id, pg) {
    id = String(id || ""); pg = String(pg || "");
    // Settings > Plugins is open (e.g. the plugin's own "Run the setup again"): its page is shown right there - the "open" also
    // ends the request in the plugin host, so the window does not come up again in the main menu
    if (shown && !floating) {
      var k = plugins.findIndex(function (p) { return p.id === id; });
      if (k >= 0) {
        if (k !== cur) { send({ type: "close" }); cur = k; }
        page = pg; scroll = 0; capture = confirm = null; fixPage(); send({ type: "open", page: page });
        if (wanted && wanted.id === id) wanted = null;   // (an earlier request for it is done, too)
        rerender();
        return;
      }
    }
    wanted = { id: id, page: pg }; rerender();
  }
  function tryWanted(st, busy) {
    if (!wanted || floating || busy) return;
    var mainMenu = !!st && (st.dialogs || []).some(function (d) { return d.visible && !d.blocked && /^main_menu$/i.test(d.name); });
    if (!mainMenu || !plugins.some(function (p) { return p.id === wanted.id; })) return;
    var w = wanted; wanted = null;
    setTimeout(function () { openFor(w.id, w.page); }, 0);   // (not inside the render that asked)
  }
  // undocked: title = move, corner = resize (the dialog is built again with the new rectangle)
  var sdrag = null;
  function hitItem(name, e) {
    var el = document.querySelector('.g-dlg[data-name="' + fname() + '" i] [data-item="' + name + '" i]'); if (!el) return false;
    var r = el.getBoundingClientRect(); return e.clientX >= r.left && e.clientX <= r.right && e.clientY >= r.top && e.clientY <= r.bottom;
  }
  document.addEventListener("mousedown", function (e) {
    if (!floating || cfg().dock || e.button !== 0) return;
    // (Dock / Close sit on the title bar: a press on them is theirs, never a move - the title's box reached under them and took the click)
    if (hitItem("mxf_close", e) || hitItem("mxf_dock", e)) return;
    var mode = hitItem("mxf_grip", e) ? "size" : hitItem("mxf_title", e) ? "move" : null; if (!mode) return;   // (by position: texts take no mouse events)
    sdrag = { mode: mode, x: e.clientX, y: e.clientY, c: Object.assign({}, cfg()) }; e.preventDefault(); e.stopPropagation();
  }, true);
  var sideRaf = 0;
  document.addEventListener("mousemove", function (e) {
    if (!sdrag) return;
    var dx = (e.clientX - sdrag.x) / stageScale(), dy = (e.clientY - sdrag.y) / stageScale(), c = cfg();
    if (sdrag.mode === "move") { c.x = sdrag.c.x + dx; c.y = sdrag.c.y + dy; } else { c.w = sdrag.c.w + dx; c.h = sdrag.c.h + dy; }
    if (!sideRaf) sideRaf = requestAnimationFrame(function () { sideRaf = 0; rerender(); });
  }, true);
  document.addEventListener("mouseup", function () { if (!sdrag) return; sdrag = null; clampSide(); saveSide(); rerender(); window.MXBPlugins.afterFloat(); }, true);

  // ---- what the player did -> event for the plugin (returns false: not handled, e.g. the UI editor's test mode)
  function onAct(name, action, value) {
    if (name === "mx_sb" && action === "scroll") {   // the rows' scrollbar
      var s = Math.max(0, Math.min(lastBuilt ? lastBuilt.maxScroll : 0, +value || 0));
      if (s !== scroll) { scroll = s; rerender(); }
      return true;
    }
    if (EDITOR) return false;
    var d = desc(), items = currentItems();
    if (name === "mx_plugin_pick") {
      if (action === "pick" || action === "step") {
        var list = floating ? trackList() : plugins;
        var n = action === "pick" ? D.pickPlugin(list, +value) : list.indexOf(plugin()) + (+value || 0);   // (the separator line: -1, nothing happens)
        n = n >= 0 && n < list.length ? plugins.indexOf(list[n]) : -1;
        if (n >= 0 && n < plugins.length && n !== cur) {
          // floating window: the old plugin's preview ends, the new one's starts (same order as opening/closing the window)
          if (floating) send({ type: "preview", on: false, page: page });
          send({ type: "close" }); cur = n; page = ""; scroll = 0; capture = confirm = null; fixPage(); send({ type: "open", page: page });
          if (floating) send({ type: "preview", on: true, page: page });
        }
        rerender();
      }
      return true;
    }
    if (name === "mxf_close") { closeFloat(); return true; }
    if (name === "mxf_dock") { cfg().dock = !cfg().dock; saveSide(); scroll = 0; rerender(); return true; }
    var tabm = /^mxf_tab_(\d+)$/.exec(name);   // page tabs of the window (few pages)
    if ((name === "mxf_page" && (action === "pick" || action === "step")) || (tabm && action === "select")) {
      var ps = pages(), k = tabm ? +tabm[1] : action === "pick" ? +value : ps.findIndex(function (x) { return x.id === page; }) + (+value || 0);
      if (ps[k] && ps[k].id !== page) { page = ps[k].id; scroll = 0; capture = confirm = null; send({ type: "page", page: page }); if (floating) send({ type: "preview", on: true, page: page }); }
      rerender(); return true;
    }
    if (name === "mx_pages" && action === "select") {
      var row = (lastBuilt && lastBuilt.items.filter(function (i) { return i.name === "mx_pages"; })[0] || { rows: [] }).rows[+value];
      var id = row && (row._page || (function () { var pg = pages(), k = pg.findIndex(function (x) { return x.group && x.group.toUpperCase() === row.c[0].t; }); return k >= 0 ? pg[k].id : ""; })());
      if (id && id !== page) { page = id; scroll = 0; capture = confirm = null; send({ type: "page", page: id }); }
      rerender(); return true;
    }
    if (name === "mx_profile_pick" && (action === "pick" || action === "step")) {
      var pr = d && d.profiles, i = action === "pick" ? +value : (+pr.active || 0) + (+value || 0);
      if (pr && i >= 0 && i < pr.list.length) send({ type: "profile", index: i });
      return true;
    }
    var am = /^mx_act_(\d+)$/.exec(name);
    if (am) { var a = d && d.actions && d.actions[+am[1]]; if (a) send({ type: "action", id: String(a.id), page: page }); return true; }
    var m = /^pi_(\d+)$/.exec(name); if (!m) return true;
    var it = items[+m[1]]; if (!it || it.enabled === false) return true;
    var id2 = String(it.id || ""), set = function (v) { send({ type: "set", id: id2, value: v }); };
    switch (it.type) {
      case "toggle": if (action === "set" || action === "select" || action === "click") set(!it.value); break;
      case "choice": {
        var n2 = (it.options || []).length; if (!n2) break;
        if (action === "pick") set(+value);
        else if (action === "inc" || action === "dec" || action === "step") { var dir = action === "dec" ? -1 : action === "inc" ? 1 : +value; set((((+it.value || 0) + dir) % n2 + n2) % n2); }
        break;
      }
      case "number":
        if (action === "set" && it.slider) set(Math.round((it.min + (+value) * it.step) * 1e6) / 1e6);
        else if (action === "inc" || action === "dec") send({ type: "step", id: id2, dir: action === "inc" ? 1 : -1, big: value === "big" });
        break;
      case "stepper": if (action === "inc" || action === "dec") send({ type: "step", id: id2, dir: action === "inc" ? 1 : -1, big: value === "big" }); break;
      case "text": if (action === "commit" || action === "blur") set(String(value)); break;
      case "color":
        if (action === "pick" && Array.isArray(it.palette)) set(String(it.palette[+value]));
        else if ((action === "commit" || action === "blur") && /^#?[0-9a-f]{6}$/i.test(String(value).trim())) set("#" + String(value).trim().replace("#", "").toLowerCase());
        break;
      case "key": if (action === "click") { capture = capture === id2 ? null : id2; capAt = Date.now(); sendFn(capture ? "kbd\t1" : "kbd\t0"); rerender(); } break;
      case "button":
        if (action !== "click") break;
        if (it.confirm && confirm !== id2) { confirm = id2; rerender(); setTimeout(function () { if (confirm === id2) { confirm = null; rerender(); } }, 4000); break; }
        confirm = null; send({ type: "press", id: id2 }); rerender(); break;
      case "link": if (action === "click") send({ type: "press", id: id2 }); break;
    }
    return true;
  }

  // key binding: the next key (Esc = cancel)
  var KEYNAMES = { 8: "Backspace", 9: "Tab", 13: "Enter", 16: "Shift", 17: "Ctrl", 18: "Alt", 19: "Pause", 20: "CapsLock", 32: "Space", 33: "PageUp", 34: "PageDown",
    35: "End", 36: "Home", 37: "Left", 38: "Up", 39: "Right", 40: "Down", 45: "Insert", 46: "Delete" };
  function keyName(e) {
    var vk = e.keyCode || 0;
    if (KEYNAMES[vk]) return KEYNAMES[vk];
    if (vk >= 112 && vk <= 135) return "F" + (vk - 111);
    if (vk >= 96 && vk <= 105) return "Num" + (vk - 96);
    return e.key && e.key.length === 1 ? e.key.toUpperCase() : (e.code || "Key" + vk);
  }
  // XInput buttons -> icon names (padicons.js) and the words for the plugin's text
  var PADBITS = [[0x1000, "a", "A"], [0x2000, "b", "B"], [0x4000, "x", "X"], [0x8000, "y", "Y"], [0x100, "lb", "LB"], [0x200, "rb", "RB"], [0x1, "up", "D-pad up"],
    [0x2, "down", "D-pad down"], [0x4, "left", "D-pad left"], [0x8, "right", "D-pad right"], [0x20, "view", "View"], [0x10, "menu", "Menu"]];
  var capAt = 0;   // (when the capture started: a pad press in the first 0.3 s is the one that clicked the field)
  // ---- key items like Options > Input: the binding's icon from the icon set (Kenney "Input Prompts": keyboard keys, Xbox / PS buttons)
  var VKICON = { 8: "backspace", 9: "tab", 13: "enter", 16: "shift", 17: "ctrl", 18: "alt", 19: "pause", 20: "capslock", 27: "esc", 32: "space", 33: "pgup", 34: "pgdn",
    35: "end", 36: "home", 37: "left", 38: "up", 39: "right", 40: "down", 45: "insert", 46: "delete", 91: "win", 92: "win", 106: "asterisk", 107: "numpad_plus",
    144: "numlock", 145: "scroll_lock", 186: "semicolon", 187: "plus", 188: "comma", 189: "minus", 190: "period", 191: "slash_forward", 192: "tilde",
    219: "bracket_open", 220: "slash_back", 221: "bracket_close", 222: "apostrophe", 160: "shift", 161: "shift", 162: "ctrl", 163: "ctrl", 164: "alt", 165: "alt" };
  var TXTICON = { esc: "esc", escape: "esc", enter: "enter", "return": "enter", tab: "tab", space: "space", backspace: "backspace", shift: "shift", ctrl: "ctrl",
    control: "ctrl", alt: "alt", "caps lock": "capslock", capslock: "capslock", "page up": "pgup", pageup: "pgup", "page down": "pgdn", pagedown: "pgdn",
    home: "home", end: "end", insert: "insert", "delete": "delete", del: "delete", up: "up", down: "down", left: "left", right: "right", pause: "pause" };
  function keyIcon(k) {
    if (k.pad && window.MXBPad) return window.MXBPad.icon(k.pad);
    var n = "";
    if (k.vk >= 65 && k.vk <= 90) n = String.fromCharCode(k.vk + 32); else if (k.vk >= 48 && k.vk <= 57) n = String(k.vk - 48);
    else if (k.vk >= 112 && k.vk <= 123) n = "f" + (k.vk - 111); else if (VKICON[k.vk]) n = VKICON[k.vk];
    if (!n) { var t = String(k.text || "").trim().toLowerCase().replace(/^(left|right) /, "");
      if (/^[a-z0-9]$/.test(t)) n = t; else if (/^f([1-9]|1[0-2])$/.test(t)) n = t; else if (TXTICON[t]) n = TXTICON[t]; }
    return n ? (window.MXBPad && window.MXBPad.keyMask ? window.MXBPad.keyMask(n) : "") : "";   // (in the text colour, like the game's bindings)
  }
  function decorate() {   // after each render (app.js): the icons into the key items' fields - the text stays as a fallback / tooltip
    if (!shown) return;
    var items = currentItems(), root = document.querySelector('.g-dlg[data-name="' + (floating ? fname() : D.NAME) + '" i]'); if (!root) return;
    items.forEach(function (it, k) {
      if (!it || it.type !== "key") return;
      var b = root.querySelector('.g-item[data-item="pi_' + k + '" i]'); if (!b) return;
      var html = capture === it.id ? "" : keyIcon({ vk: +it.vk || 0, pad: it.pad ? String(it.pad) : "", text: it.text });
      if (!html && capture !== it.id && window.MXBPad && window.MXBPad.binding) html = window.MXBPad.binding(it.text);   // (MXBMRP3 & co: by the text)
      if (window.MXBPad && window.MXBPad.putIcon) window.MXBPad.putIcon(b, html, it.text);
    });
  }
  function padCapture(bits) {   // true = the pad input was used here
    if (!capture || !shown) return false;
    if (Date.now() - capAt < 300) return true;
    for (var i = 0; i < PADBITS.length; i++) if (bits & PADBITS[i][0]) {
      var id = capture; capture = null; sendFn("kbd\t0");
      send({ type: "bind", id: id, key: "Pad " + PADBITS[i][2], vk: 0, pad: PADBITS[i][1], padbit: PADBITS[i][0] });
      rerender(); return true;
    }
    return true;
  }
  document.addEventListener("keydown", function (e) {
    if (!capture || !shown) return;
    e.preventDefault(); e.stopPropagation();
    if (e.keyCode === 16 || e.keyCode === 17 || e.keyCode === 18 || e.keyCode === 91 || e.keyCode === 92) return;   // (a modifier alone: wait for the key - Ctrl+M)
    var id = capture; capture = null; sendFn("kbd\t0");
    // with modifiers: "Ctrl+M" (mods 1 Ctrl, 2 Shift, 4 Alt) - plugins that take single keys only read vk
    var mods = (e.ctrlKey ? 1 : 0) | (e.shiftKey ? 2 : 0) | (e.altKey ? 4 : 0);
    var name = (e.ctrlKey ? "Ctrl+" : "") + (e.shiftKey ? "Shift+" : "") + (e.altKey ? "Alt+" : "") + keyName(e);
    if (e.keyCode !== 27) send({ type: "bind", id: id, key: name, vk: e.keyCode || 0, mods: mods });
    rerender();
  }, true);
  // keyboard / gamepad: up/down inside the rows scroll before the focus leaves them (nav.js asks)
  if (window.MXBNav && window.MXBNav.setScroller) window.MXBNav.setScroller({
    rect: function () {   // the rows' area on the screen
      var h = document.querySelector('.g-dlg[data-name="' + (floating ? fname() : D.NAME) + '" i] .g-item[data-item="' + (floating ? "mxf_area" : "mx_items_area") + '" i]');
      return h ? h.getBoundingClientRect() : null;
    },
    contains: function (el) { var d = el.closest && el.closest(".g-dlg"), n = (d && d.dataset.name || "").toLowerCase(); return (n === D.NAME || n === F.NAME) && /^pi_/i.test(el.dataset.item || ""); },
    scroll: function (dy) {
      if (!shown || !lastBuilt || !lastBuilt.maxScroll) return false;
      var s = Math.max(0, Math.min(lastBuilt.maxScroll, scroll + (dy > 0 ? 1 : -1)));
      if (s === scroll) return false;
      scroll = s; rerender(); return true;
    }
  });
  // mouse wheel over the rows: scroll
  var wheelAcc = {};
  document.addEventListener("wheel", function (e) {
    if (!shown || !lastBuilt || !lastBuilt.maxScroll) return;
    // an open dropdown takes the wheel itself (its list scrolls) - the rows behind it stay where they are
    if (window.MXBGeneric && window.MXBGeneric.openPull && window.MXBGeneric.openPull()) return;
    var h = floating ? document.querySelector('.g-dlg[data-name="' + fname() + '" i] .g-item[data-item="mxf_area" i]')
                     : document.querySelector('.g-dlg[data-name="' + D.NAME + '" i] .g-item[data-item="mx_items_area" i]'); if (!h) return;
    var r = h.getBoundingClientRect(); if (e.clientX < r.left || e.clientX > r.right || e.clientY < r.top || e.clientY > r.bottom) return;
    e.preventDefault();
    var n = window.MXBWheelRows ? window.MXBWheelRows(e, wheelAcc) : (e.deltaY > 0 ? 3 : -3); if (!n) return;   // (touchpad: small steps add up)
    var s = Math.max(0, Math.min(lastBuilt.maxScroll, scroll + n));
    if (s !== scroll) { scroll = s; rerender(); }
  }, { passive: false });

  // ---- data from our plugin
  // every plugin's own language file for the interface language (the loader reads lang\<code>.json from the plugin's data folder and
  // answers {type:"pluglang"}): asked once per plugin and language - when the list arrives and when the language changes
  var langAsked = {};
  function askLang() {
    var code = window.MXB && window.MXB.uiLang ? window.MXB.uiLang() : "en";
    if (!code || code === "en") return;
    plugins.forEach(function (p) {
      if (p.demo || !p.h || langAsked[p.h + "/" + code]) return;
      langAsked[p.h + "/" + code] = true;
      sendFn("plugin\t" + p.h + "\t" + JSON.stringify({ type: "lang", code: code }));
    });
  }
  function setLang(m) {
    if (!m || !m.texts || typeof m.texts !== "object" || !window.MXB || !window.MXB.addTexts) return;
    var maps = {}; maps[m.code] = m.texts;
    window.MXB.addTexts(m.id || String(m.h), maps);
  }
  if (window.MXB && window.MXB.onStrings) window.MXB.onStrings(function () { askLang(); });
  function setList(list) {
    var old = plugin();
    // order: MXB-UI, MXB TrackTalk - separator - MXBMRP3, then all others by name
    var rank = function (p) { var i = D.OFFICIAL.indexOf(p.id); return i >= 0 ? i : p.id === "mxbmrp3" ? 10 : 20; };
    plugins = (list || []).filter(function (p) { return p && p.h; }).sort(function (a, b) { return rank(a) - rank(b) || String(a.name).localeCompare(String(b.name)); })
      .concat(plugins.filter(function (p) { return p.demo; }));
    var k = old ? plugins.findIndex(function (p) { return p.h === old.h; }) : -1;
    cur = k >= 0 ? k : 0;
    askLang();
    if (shown && plugin() && (!old || plugin().h !== old.h)) send({ type: "open", page: page });
    rerender();
  }
  // A plugin may publish its description many times a second (MXB TrackTalk's live microphone level: ~30 /s). Each one rebuilt the
  // window, and in the game a click (down ... up) never got through - the window was "locked". So: at most one rebuild per frame, and
  // none while a mouse button is held over the page (the click completes first, the rebuild follows on release).
  var descPending = false, mouseHeld = false;
  if (window.document) {
    document.addEventListener("pointerdown", function () { mouseHeld = true; }, true);
    var release = function () { if (!mouseHeld) return; mouseHeld = false; if (descPending) setTimeout(flushDesc, 0); };
    document.addEventListener("pointerup", release, true); document.addEventListener("pointercancel", release, true);
    window.addEventListener("blur", release);
  }
  var descRaf = 0;
  function flushDesc() { descRaf = 0; if (!descPending) return; if (mouseHeld) return; descPending = false; lastFull = Date.now(); if (shown) { rerender(); livePatch(); } }
  // Live values: an update that changes only the values of "meter" items (a level bar) does not rebuild the window - the bar's fill is
  // set in place, every frame; the texts next to it follow with the next rebuild, at most 4 times a second.
  function liveSig(d) {
    if (!d) return "";
    try { return JSON.stringify(d, function (k, v) { return v && typeof v === "object" && v.type === "meter" ? Object.assign({}, v, { value: 0, on: 0, text: "" }) : v; }); } catch (e) { return String(Math.random()); }
  }
  var shownSig = {}, lastFull = 0;
  function livePatch() {
    var items = currentItems(), done = true;
    items.forEach(function (it, k) {
      if (!it || it.type !== "meter") return;
      document.querySelectorAll('#generic .g-item[data-item="pi_' + k + '_bar" i]').forEach(function (bar) {
        var dlg = bar.closest(".g-dlg"), fill = dlg && dlg.querySelector('.g-item[data-item="pi_' + k + '_fill" i]');
        if (!fill) { done = false; return; }
        var v = Math.max(0, Math.min(100, +it.value || 0));
        fill.style.width = (bar.offsetWidth * v / 100).toFixed(1) + "px";
        fill.style.backgroundColor = it.on ? "rgb(80, 180, 60)" : "rgb(240, 60, 40)";
        // the text beside the bar: only this one label is drawn again (the game's font), nothing else
        var val = dlg.querySelector('.g-item[data-item="pi_' + k + '_value" i]');
        var vit = val && (val._it || (lastBuilt && (lastBuilt.items || []).filter(function (x) { return x.name === "pi_" + k + "_value"; })[0]));   // (the text item as last built)
        if (val && vit && window.MXBGeneric && window.MXBGeneric.util && window.MXBGeneric.util.label) {
          var t = it.text !== undefined ? String(window.MXB && window.MXB.tr ? window.MXB.tr(String(it.text)) : it.text) : v + " %";
          if (val._liveText !== t) { val._liveText = t; var nit = Object.assign({}, vit, { text: t }); val._it = nit; window.MXBGeneric.util.label(val, nit, t); }
        } else if (val) done = false;
      });
    });
    return done;
  }
  function setDesc(h, json) {
    var old = descs[h];
    try { descs[h] = JSON.parse(json); } catch (e) { descs[h] = { status: "Invalid description: " + e.message }; }
    // the plugin's own translations ("lang": { "de": { "English": "Deutsch" } }): kept per plugin (i18n.js addTexts)
    if (descs[h] && descs[h].lang && window.MXB && window.MXB.addTexts) { var pl = plugins.filter(function (x) { return x.h === h; })[0]; window.MXB.addTexts(pl ? pl.id || String(h) : String(h), descs[h].lang); }
    if (!shown) return;
    var p = plugin(), sig = liveSig(descs[h]), same = !!old && shownSig[h] === sig;
    shownSig[h] = sig;
    if (same && p && p.h === h && livePatch()) return;   // only live values: bar and text in place - the window is not rebuilt at all
    descPending = true;
    if (!descRaf && !mouseHeld) descRaf = (window.requestAnimationFrame || setTimeout)(flushDesc);
  }

  // ---- browser preview: a demo plugin (?plugins-demo)
  var demo = {
    v: { title: true, mode: 1, scale: 1.0, freeze: 5, name: "Rider", accent: "#ff8800", key: "F5", profile: 0 },
    describe: function () {
      var v = this.v;
      return {
        pages: [{ id: "general", label: "General", group: "Basics" }, { id: "display", label: "Display", group: "Basics" }, { id: "keys", label: "Hotkeys", group: "Input" }],
        page: this.page || "general",
        items: this.page === "keys" ? [{ type: "heading", label: "Hotkeys" }, { type: "key", id: "key", label: "Show/hide", text: v.key, tooltip: "Click, then press a key" }]
          : this.page === "display" ? [{ type: "heading", label: "Display" }, { type: "number", id: "scale", label: "Scale", value: v.scale, min: 0.5, max: 3, step: 0.05, text: v.scale.toFixed(2) + "x", slider: true },
            { type: "color", id: "accent", label: "Accent", value: v.accent }, { type: "note", text: "A note can be long: it is wrapped into several lines so that plugins can explain what a setting does without a tooltip." }]
          : [{ type: "heading", label: "General" }, { type: "toggle", id: "title", label: "Show title", value: v.title, modified: !v.title },
            { type: "choice", id: "mode", label: "Mode", value: v.mode, options: ["Off", "Compact", "Full"] },
            { type: "stepper", id: "freeze", label: "Freeze", text: v.freeze ? v.freeze + " s" : "Off" },
            { type: "text", id: "name", label: "Name", value: v.name, maxlen: 20 },
            { type: "button", id: "reset", label: "Reset everything", confirm: "reset all settings" }],
        profiles: { label: "Profile", list: ["Practice", "Race"], active: v.profile },
        actions: [{ id: "reset_page", label: "Reset page" }],
        status: "Demo plugin (browser preview)"
      };
    },
    publish: function () { setDesc(-1, JSON.stringify(this.describe())); },
    event: function (ev) {
      var v = this.v;
      if (ev.type === "open" || ev.type === "page") this.page = ev.page || this.page;
      else if (ev.type === "set") v[ev.id] = ev.value;
      else if (ev.type === "step" && ev.id === "freeze") v.freeze = Math.max(0, Math.min(30, v.freeze + ev.dir));
      else if (ev.type === "bind") v.key = ev.key;
      else if (ev.type === "profile") v.profile = ev.index;
      else if (ev.type === "press" || ev.type === "action") { this.v = { title: true, mode: 1, scale: 1.0, freeze: 5, name: "Rider", accent: "#ff8800", key: "F5", profile: v.profile }; }
      if (window.console) console.log("demo plugin event", JSON.stringify(ev));
      var self = this; setTimeout(function () { self.publish(); }, 0);
    }
  };
  // browser preview: ?plugins-file=<url> shows a recorded description (e.g. plugin-<id>.json from a test run), read only
  var pf = /[?&]plugins-file=([^&]+)/.exec(location.search);
  if (!hasWebview && pf) {
    fetch(decodeURIComponent(pf[1])).then(function (r) { return r.json(); }).then(function (d) {
      var q = function (k, d) { var m = new RegExp("[?&]plugins-" + k + "=([^&]+)").exec(location.search); return m ? decodeURIComponent(m[1]) : d; };
      plugins.push({ h: -2, id: "file", name: q("name", "Plugin"), version: q("version", ""), author: q("author", ""), demo: true });
      descs[-2] = d; page = d.page || ""; rerender();
    }).catch(function () {});
  }  if (!hasWebview && /[?&]plugins-demo(&|$)/.test(location.search)) { plugins.push({ h: -1, id: "demo", name: "Demo plugin", version: "1.0", author: "MXB-UI", demo: true }); demo.publish(); }

  window.MXBPlugins = {
    lang: setLang,
    NAME: D.NAME,
    WINDOW_NAME: F.NAME,
    floatName: fname,
    isFloating: function () { return floating; },
    onSlotPage: function () { return !!floating && /^@slot-/.test(page); },   // the open window shows a slot block ("Extras"), not the plugin's own page
    setSlots: setSlots,
    slotBlocks: function () {   // the blocks of all plugins ({h, id, name, slot, title, items}) for the inline block of a game page (slots.js)
      var out = [];
      plugins.forEach(function (p) { slotPagesOf(p).forEach(function (b) { out.push({ h: p.h, id: p.id, name: p.name || p.id, slot: b.slot, title: b.label, items: b.items }); }); });
      return out;
    },
    openSlot: function (h, slot) { var p = plugins.filter(function (x) { return x.h === h; })[0]; if (p) openFor(p.id, "@slot-" + slot); },
    keyTexts: function () {   // the key bindings of all plugins ({plugin, text}) - Settings > Interface checks the interface key against them
      var out = [];
      plugins.forEach(function (p) {
        var d = descs[p.h]; if (!d) return;
        var arr = [].concat(Array.isArray(d.items) ? d.items : []);
        (Array.isArray(d.pages) ? d.pages : []).forEach(function (pg) { arr = arr.concat(Array.isArray(pg.items) ? pg.items : []); });
        arr.forEach(function (it) { if (it && it.type === "key" && it.text) out.push({ plugin: p.name || d.name || p.id || "", text: String(it.text) }); });
      });
      return out;
    },
    isSide: function () { return floating && side; },
    floatDialog: floatDialog,
    openFor: openFor,
    apiOpen: apiOpen, apiClose: apiClose,
    want: wantWindow,
    tryWanted: tryWanted,
    padCapture: padCapture,
    keyIcon: keyIcon,   // ({vk, pad, text}) -> HTML of the binding's icon (pluginhud.js: the TrackTalk card)
    decorate: decorate,
    // an event to a plugin by its id, without its page open (e.g. the TAB view's voice range for MXB TrackTalk)
    event: function (pluginId, ev) { for (var i = 0; i < plugins.length; i++) if (plugins[i].id === pluginId && !plugins[i].demo) { sendFn("plugin\t" + plugins[i].h + "\t" + JSON.stringify(ev)); return true; } return false; },
    float: setFloat,            // from the plugin ({"type":"float","open":...})
    openFloat: openFloat, closeFloat: closeFloat,
    // the open window's rectangle = everything it shows (the panel AND its title bar with Dock / Close: clicks there went to the game); null: none open
    windowRect: function () {
      var fr = floatRoot(), pnl = fr && fr.querySelector('.g-item[data-item="ID_BITMAP"]');
      if (!pnl) return null;
      var b0 = pnl.getBoundingClientRect(), L = b0.left, T = b0.top, R = b0.right, B = b0.bottom;
      Array.prototype.forEach.call(fr.querySelectorAll(".g-item"), function (e) { var r = e.getBoundingClientRect(); if (r.width < 1 || r.height < 1 || getComputedStyle(e).visibility === "hidden") return; L = Math.min(L, r.left); T = Math.min(T, r.top); R = Math.max(R, r.right); B = Math.max(B, r.bottom); });
      return { l: L, t: T, r: R, b: B };
    },
    afterFloat: function () {   // after rendering: docked / floating state, and the window's rectangle for the plugin's mouse routing
      applyOffset();
      var w = window.MXBPlugins.windowRect();
      if (w) {
        var k = window.devicePixelRatio || 1, m = [w.l, w.t, w.r - w.l, w.b - w.t].map(function (v) { return Math.round(v * k); }).join("\t");
        if (m !== lastRect) { lastRect = m; sendFn("frect\t" + m); } }
    },
    init: function (s, r) {
      sendFn = s || sendFn; rerender = r || rerender;
      if (window.MXBFont && window.MXBFont.onReady) window.MXBFont.onReady(function () { rerender(); });   // line breaks use the real font widths: again once the fonts are loaded
      window.MXBGeneric.prefetch([D.NAME, "idd_mxbui_options", "idd_options"]);   // own pages: layout known before they open
    },
    dialog: dialog,
    // UI editor page (a recorded state with sample data): lay its rows out inside the theme's area, like in the game
    relayoutState: function (dlg) {
      if (!dlg || !dlg.sample) return;
      if (dlg.name === F.NAME) { usedArea = area(); dlg.items = F.build(dlg.sample).items; stateMode = true; return; }   // (the plugin window: layout variables --mxw-*)
      usedPage = pageArea(); usedArea = usedPage ? null : area();
      usedFooter = usedPage ? null : area("mx_footer", D.FOOTER);
      dlg.items = D.build(Object.assign({}, dlg.sample, { pageArea: usedPage, area: usedArea, footer: usedFooter })).items;
      stateMode = true;
    },
    // after rendering: the template (theme) may have moved the area only now (first render) -> lay the rows out again
    afterRender: function () { if ((!shown && !stateMode) || !(usedArea || usedPage)) return;   // (2 px of slack: a measured area must not lay the page out again and again)
      var same = function (a, b) { return a && b ? Math.abs(a.x - b.x) <= 2 && Math.abs(a.y - b.y) <= 2 && Math.abs(a.w - b.w) <= 2 && Math.abs(a.h - b.h) <= 2 : a === b; };
      if (usedPage ? !same(pageArea(), usedPage) : (!same(area(), usedArea) || !same(area("mx_footer", D.FOOTER), usedFooter))) setTimeout(rerender, 0); },
    onOpen: function () {
      shown = true; scroll = 0;
      // a plugin asked for its window meanwhile (e.g. its setup): Settings > Plugins opens on that plugin and page
      if (wanted && !floating) { var k = plugins.findIndex(function (p) { return p.id === wanted.id; }); if (k >= 0) { cur = k; page = wanted.page; wanted = null; } }
      fixPage(); send({ type: "open", page: page });
    },
    onClose: function () { if (capture) sendFn("kbd\t0"); capture = confirm = null; shown = false; send({ type: "close" }); },
    list: setList,
    data: setDesc
  };
})();
