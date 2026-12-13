/* MXB-UI - the MXB-Mods widget of the main menu (like the
 * old UI: Trending (7 days) / Popular / Newest, 5 mods each, a click opens the mod's page).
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
    if (!ds.some(function (d) { return /^main_menu$/i.test(d.name || ""); }) || ds.some(function (d) { return d.modal; })) return [];
    if (ds.some(function (d) { return d.name === root.MXBModsDialog.NAME; })) return [];   // (UI editor: its own copy)
    if (root.document.body.classList.contains("mx-showcase")) return [];
    // (MXB-UI's side menu open - the gear: the widget stays and makes room for it, 3 cards; only the undocked window, which the
    // player moves anywhere, still hides it)
    var floating = !!(root.MXBPlugins && root.MXBPlugins.isFloating && root.MXBPlugins.isFloating());
    var side = floating && !!(root.MXBPlugins.isSide && root.MXBPlugins.isSide());
    if (floating && !side) return [];
    if (root.MXBWelcome && root.MXBWelcome.dialogs && root.MXBWelcome.dialogs(st).length) return [];
    if (root.MXBNotice && root.MXBNotice.dialogs(st).length) return [];   // (a notice of the plugin in front: "Restart MX Bikes")
    if (!shownBefore) { shownBefore = true; ask("categories"); ask(feed); }
    // "Now playing" bottom right (a setting - default top right): the widget makes room for it
    var np = root.MXBMusic && root.MXBMusic.dialogs && root.MXBMusic.bottom && root.MXBMusic.bottom() && root.MXBMusic.dialogs().length > 0;
    var n = np || side ? 3 : 5, c = cards(n);
    var note = c ? "" : status[feed] && status[feed] !== 200 ? "MXB-Mods is not available right now" : "Loading ...";
    var d = root.MXBModsDialog.build({ style: style, feed: feed, items: c || [], note: note, cards: n, right: np || side ? 1164 : style === "window" ? 1572 : 1600 });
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
