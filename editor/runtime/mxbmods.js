/* MXB-UI - the MXB-Mods widget of the main menu (like the
 * old UI: Trending (7 days) / Popular / Newest, 8 mods each - 5 shown at 16:9, up to 8 in a wider window - a click opens the mod's page).
 * It is the own dialog idd_mxbui_mods (mods-dialog.js), built from the game's elements, so every theme draws it in its own look
 * Shown in the main menu with nothing in front of it (no question /
 * pop-up, no idle showcase, side menu closed); narrower (3 mods) while "Now playing" sits bottom right. Module "MXB-Mods"
 * (Features page, on by default) switches it off; a build without the API key shows nothing.
 * Data: the plugin asks https://mxb-mods.com (src/mxbmods.h, the key stays in the plugin, cached 5 min):
 *   page -> "mxbmods\t<trending|popular|newest|categories>", "mxbmods\topen\t<url>"
 *   plugin -> {"type":"mxbmods","on":bool,"key":bool} | {"type":"mxbmods","feed":"...","status":n,"data":{...}}
 * Texts from the site go into text items (never HTML); images only as https URLs.
 */
(function (root) {
  "use strict";
  var HOME = "https://mxb-mods.com/";
  var on = true, haveKey = true, style = "menu", feed = "trending", data = {}, status = {}, cats = null, asked = {}, shownBefore = false, links = [];
  var rerender = function () {};
  function send(s) { try { root.chrome.webview.postMessage(s); } catch (e) {} }
  function ask(f) { var now = Date.now(); if (asked[f] && now - asked[f] < 60000) return; asked[f] = now; send("mxbmods\t" + f); }
  function clean(t) { var d = document.createElement("textarea"); d.innerHTML = String(t || ""); return d.value; }   // (&#8211; -> characters; RCDATA: nothing runs)
  function count(n) { n = +n || 0; return n >= 1e6 ? (n / 1e6).toFixed(1) + "M" : n >= 1e3 ? (n / 1e3).toFixed(1) + "k" : String(n); }
  function catName(ids) {
    if (!cats || !ids || !ids.length) return "";
    var by = {}; cats.forEach(function (c) { by[c.id] = c; });
    var list = ids.map(function (i) { return by[i]; }).filter(Boolean), pick = list.filter(function (c) { return c.parent; })[0] || list[0];
    return pick ? clean(pick.name) : "";
  }
  function safeUrl(u) { u = String(u || ""); return /^https:\/\/[^\s"'<>\\]+$/.test(u) ? u : ""; }
  function cards(n) {
    var d = data[feed], items = d && Array.isArray(d.items) ? d.items.slice(0, n) : null;
    links = [];
    if (!items) return null;
    return items.map(function (it, i) {
      links[i] = safeUrl(it.link);
      var r = it.rating && it.rating.count ? (+it.rating.average || 0).toFixed(1) : "-";
      var v = feed === "trending" ? (it.views_in_range != null ? it.views_in_range : it.views) : it.views;
      return { thumb: safeUrl(it.thumbnail || it.image), cat: (catName(it.categories) || (it.game_versions && it.game_versions[0]) || "").toUpperCase(),
               name: (i + 1) + ".  " + clean(it.title), meta: "Rating " + r + "   -   " + count(v) + " views",
               tip: it.author && it.author.name ? "by " + clean(it.author.name) : "" };
    });
  }
  // The room of the page area in template px (the 16:9 stage = 1600 wide): ext = how far it reaches past the stage on each side (fluid
  // themes in a wider window; base.css --mx-lr), panel = the main menu panel's right edge from the page's left edge (340 --u, which grows
  // with the UI scale). 16:9 or a classic theme: { ext: 0, panel: 340 } - the widget as before.
  var MAXCARDS = 8, CARD_W = 228;   // (5 cards of about 228 px at 16:9; more cards when there is room for them at that width)
  function themeCards() {
    var el = root.document.body || root.document.documentElement, v = parseInt(getComputedStyle(el).getPropertyValue("--mods-cards"), 10);   // (body: sees what :root and body set)
    return v >= 1 ? Math.min(MAXCARDS, v) : 0;
  }
  function room() {
    var de = root.document.documentElement, body = root.document.body;
    if (!body || !body.classList.contains("mx-fluid")) return { ext: 0, panel: 340 };
    var iw = root.innerWidth || 1600, ih = root.innerHeight || 900, r = root.MXBRatio && root.MXBRatio.effective ? root.MXBRatio.effective() : 0;
    var pw = r > 0 ? Math.min(iw, ih * r) : iw, u = Math.min(pw, ih * 16 / 9) / 1600;
    var sc = parseFloat(getComputedStyle(de).getPropertyValue("--ui-scale")) || 1;
    return { ext: u > 0 ? Math.max(0, Math.floor((pw / u - 1600) / 2)) : 0, panel: Math.round(340 * sc) };
  }
  // the in-game browser (modsweb.js, login + downloads); without it the Steam overlay / default browser (mxbmods.h)
  function openPage(url) { if (root.MXBModsWeb) root.MXBModsWeb.open(url); else send("mxbmods\topen\t" + url); }
  function onAct(name) {
    var m = /^mxm_tab_(\w+)$/.exec(name);
    if (m) { feed = m[1]; ask(feed); rerender(); return true; }
    m = /^mxm_card(\d)$/.exec(name);
    if (m) { if (links[+m[1]]) openPage(links[+m[1]]); return true; }
    if (name === "mxm_browse") { openPage(HOME); return true; }
    return true;
  }
  // after each state (app.js, own dialogs): the widget in the main menu with nothing in front of it
  function dialogs(st) {
    if (!on || !haveKey || !st || !root.MXBModsDialog || !root.document) return [];
    if (!/^home\/main_menu$/i.test(st.page || "")) { shownBefore = false; return []; }
    var ds = (st.dialogs || []).filter(function (d) { return d.visible; });
    if (!ds.some(function (d) { return /^main_menu$/i.test(d.name || ""); }) || (ds.some(function (d) { return d.modal; }) && !(root.MXBThemeEnv && root.MXBThemeEnv.keepWidgets()))) return [];
    if (ds.some(function (d) { return d.name === root.MXBModsDialog.NAME; })) return [];   // (UI editor: its own copy)
    if (root.document.body.classList.contains("mx-showcase")) return [];
    // (MXB-UI's side menu or window open: the widget stays as it is - the window lies over it, app.js draws it on top)
    if (root.MXBWelcome && root.MXBWelcome.dialogs && root.MXBWelcome.dialogs(st).length) return [];
    if (root.MXBNotice && root.MXBNotice.dialogs(st).length) return [];   // (a notice of the plugin in front: "Restart MX Bikes")
    if (!shownBefore) { shownBefore = true; ask("categories"); ask(feed); }
    // "Now playing" bottom right (a setting - default top right): the widget makes room for it
    var np = root.MXBMusic && root.MXBMusic.dialogs && root.MXBMusic.bottom && root.MXBMusic.bottom() && root.MXBMusic.dialogs().length > 0;
    // a wider page area (fluid theme, 21:9 / 32:9): the widget fills it from the menu's panel to the right edge and shows more cards (up to 8)
    var g = room(), right = (np ? 1164 : style === "window" ? 1572 : 1600) + g.ext;
    var x0 = style === "window" ? 372 - g.ext + (g.panel - 340) : g.panel - g.ext;
    var tc = np ? 0 : themeCards();   // a theme sets the number itself: --mods-cards: 8 (1 to 8) on the page root; without it the width decides
    var n = np ? 3 : tc || Math.max(5, Math.min(MAXCARDS, Math.floor((right - x0 - 60 + 16) / (CARD_W + 16)))), c = cards(n);
    var note = c ? "" : status[feed] && status[feed] !== 200 ? "MXB-Mods is not available right now" : "Loading ...";
    var d = root.MXBModsDialog.build({ style: style, feed: feed, items: c || [], note: note, cards: n, right: right, left: x0 });
    d.onAct = onAct;
    return [d];
  }
  function msg(m) {
    if (m.type !== "mxbmods") return false;
    if (m.on !== undefined) { on = !!m.on; haveKey = m.key !== false; if (m.style) style = m.style === "window" ? "window" : "menu"; }
    if (m.feed) {
      status[m.feed] = m.status;
      if (m.feed === "categories") { var c = m.data && (Array.isArray(m.data) ? m.data : m.data.items); if (Array.isArray(c)) cats = c; }
      else if (m.data && Array.isArray(m.data.items)) data[m.feed] = m.data;
    }
    rerender();
    return true;
  }
  root.MXBMods = { dialogs: dialogs, msg: msg, init: function (r) { rerender = r || rerender; } };
})(window);
