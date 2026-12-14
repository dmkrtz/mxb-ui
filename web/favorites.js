/* MXB-UI - favourite servers in the server browser (issue #12).
 *   - the World list gets a star in front of each server name: outlined = not a favourite, gold = a favourite; a click on it switches
 *   - a third tab "Favorites" next to Local / World: the game's World list, only the favourite servers
 *   - no favourites yet: a note how it works; favourites set, none in the list: "Your favorite servers seem to be offline"
 *   - the favourites (by server name) and the last tab (World / Favorites) are kept in localStorage, like other MXB-UI settings
 * The game knows nothing of this: the star and the tab are put into the state before it is drawn (inject); sorting, selecting and
 * joining still go to the game with the game's own column / row numbers.
 */
(function (root) {
  "use strict";
  var KEY = "mxbui.favorites", TAB = "mxbui.sb.tab";
  var GOLD = 0xFF1AC2FF, DIM = 0xFF9A9A9A;   // (the game's colour order: 0xAABBGGRR - gold)
  function load() { try { var a = JSON.parse(localStorage.getItem(KEY) || "[]"); return Array.isArray(a) ? a.filter(function (x) { return typeof x === "string"; }) : []; } catch (e) { return []; } }
  function save(a) { try { localStorage.setItem(KEY, JSON.stringify(a)); } catch (e) {} }
  var favs = load();
  var favMode = (function () { try { return localStorage.getItem(TAB) === "fav"; } catch (e) { return false; } })();
  function setMode(on) { favMode = !!on; try { localStorage.setItem(TAB, on ? "fav" : "world"); } catch (e) {} }
  function isFav(name) { return favs.indexOf(name) >= 0; }
  function toggle(name) {
    if (!name) return;
    var i = favs.indexOf(name);
    if (i >= 0) favs.splice(i, 1); else favs.push(name);
    save(favs);
  }
  function post(m) { try { root.chrome.webview.postMessage(m); } catch (e) {} }
  function redraw() { if (root.MXBGeneric && root.MXBGeneric.onChange) root.MXBGeneric.onChange(); }
  function find(st, name) { return (st.dialogs || []).filter(function (d) { return d.visible && d.name && d.name.toLowerCase() === name; })[0]; }
  function item(d, name) { return d && (d.items || []).filter(function (it) { return (it.name || "").toLowerCase() === name; })[0]; }

  var note = "";          // the note over the list (Favorites tab), "" = none
  var worldAsked = 0;     // Favorites remembered: the World tab was asked for (once per visit)

  function inject(st) {
    note = "";
    var sb = find(st, "idd_server_browser");
    if (!sb) { worldAsked = 0; return; }
    var world = find(st, "idd_multi_world"), lan = find(st, "idd_multi_lan");
    // the tab "Favorites" after World (like the game's tabs; a theme template may place it as "mx_fav_tab")
    var tw = item(sb, "id_world"), tl = item(sb, "id_local");
    if (tw && !item(sb, "mx_fav_tab")) {
      var w = tw.rect[1] - tw.rect[0];
      sb.items.push(Object.assign({}, tw, { name: "mx_fav_tab", text: "Favorites", textid: "", hidden: 0, disabled: 0, own: 1,
        rect: [tw.rect[1], tw.rect[1] + w, tw.rect[2], tw.rect[3]] }));
    }
    var tf = item(sb, "mx_fav_tab");
    if (tw && tw._origActive === undefined) tw._origActive = tw.active;   // (the state may be drawn again: from the game's values)
    if (tl && tl._origActive === undefined) tl._origActive = tl.active;
    if (tf) tf.active = favMode && (world || lan) ? 1 : 0;
    if (tw) tw.active = favMode ? 0 : tw._origActive;
    if (tl) tl.active = favMode ? 0 : tl._origActive;
    sb.onAct = function (name, action) {
      var n = String(name || "").toLowerCase();
      if (n === "mx_fav_tab") {
        if (!favMode) { setMode(true); if (!world) post("act\t" + sb.h + "\tID_WORLD\tselect\t"); redraw(); }
        return true;
      }
      if ((n === "id_world" || n === "id_local") && (action === "select" || action === "click")) { if (favMode) { setMode(false); redraw(); } }
      return false;   // (the game's own tabs: the game switches)
    };
    // Favorites remembered, the browser opened on Local: the World list is needed - asked for once per visit
    if (favMode && lan && !world && tw && worldAsked < 1) { worldAsked++; post("act\t" + sb.h + "\tID_WORLD\tselect\t"); }
    if (!world) return;
    var list = item(world, "id_sessionlist");
    if (!list || !list.cols || !list.rows) return;
    // (always from the game's own values: the same state may be drawn again after a star was clicked)
    if (!list._orig) list._orig = { rows: list.rows, count: list.count };
    var o = list._orig, all = o.rows.length;
    // the star in front of the server name (the columns stay the game's: a theme's column widths, sorting, the game's numbers)
    list.rows = o.rows.map(function (r) {
      var c0 = r.c && r.c[0], name = c0 ? c0.t : "", f = isFav(name);
      return Object.assign({}, r, { favName: name, c: [Object.assign({}, c0, { pre: { t: f ? "★" : "☆", k: f ? GOLD : DIM } })].concat((r.c || []).slice(1)) });
    });
    list.count = o.count;
    if (favMode) {
      list.rows = list.rows.filter(function (r) { return isFav(r.favName); });
      list.count = list.rows.length;
      if (!favs.length) note = "No favorites yet - click the star in front of a server in the World list to add it.";
      else if (!list.rows.length && all > 0) note = "Your favorite servers seem to be offline.";
    }
    // a click on the star (widgets.js asks before it selects the row; row = the row as drawn - the page may sort it)
    list.onPreClick = function (row) { if (row) { toggle(row.favName); redraw(); } return true; };
  }
  // after the render: the note over the list (in the list's own text colour - every theme)
  function decorate() {
    var el = document.querySelector('#generic .g-dlg[data-name="idd_multi_world" i] .g-item[data-item="ID_SESSIONLIST" i]');
    var n = el && el.querySelector(".mx-fav-note");
    if (!note) { if (n) n.remove(); return; }
    if (!el) return;
    if (!n) { n = document.createElement("div"); n.className = "mx-fav-note"; el.appendChild(n); }
    if (n.textContent !== note) n.textContent = note;
  }
  root.MXBFavorites = { inject: inject, decorate: decorate, list: function () { return favs.slice(); }, setMode: function (on) { setMode(on); }, mode: function () { return favMode; },
                        setNote: function (t) { note = t || ""; } };
})(window);
