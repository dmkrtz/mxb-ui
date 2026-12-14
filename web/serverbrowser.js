/* MXB-UI - a smarter server browser (World list). Added on top of the game's list and the favourites (favorites.js); the game knows
 * nothing of it: the filters work on the rows before they are drawn, selecting / joining still use the game's own row numbers.
 *   - tab "History": the servers you joined, newest first - when you were there, still online (select it, Join / double click) or not
 *   - a filter bar (themes with --sb-toolbar: on, e.g. mxbui-original): class, track, session, ping, full servers, password servers,
 *     spam names, rude names, own words to hide, an order and a grouping - all kept for the next time
 *   - group headings with a count (click: fold / unfold)
 * Rows: {i: game row, c: [cells {t: text, v: number}], ...}; cells: 0 name, 1 dedicated, 2 password, 3 riders "3/24", 4 track ("... *" =
 * content missing), 5 class(es), 6 length, 7 H, 8 W, 9 session (v: 0 waiting, -1 / 1 practice, 2 / 4 qualify, 5 warm-up, 6 / 7 race),
 * 10 ping.   MXBServers.inject(st) (app.js, after favorites.inject), MXBServers.click(dlg, item) (app.js, every click).
 */
(function (root) {
  "use strict";
  var CFG = "mxbui.sb.cfg", HIST = "mxbui.sb.hist", MAXHIST = 80;
  var T = { CHECKBOX: 5, EDIT: 7, PULL: 9, TEXT: 10 };
  var cfg = { cls: "", track: "", sess: 0, ping: 0, full: 0, pass: 0, spam: 0, rude: 0, words: "", order: 0, group: 0 };
  var hist = [], histMode = false, collapsed = {}, worldAsked = 0, facets = { cls: [], track: [] };
  try { Object.assign(cfg, JSON.parse(localStorage.getItem(CFG) || "{}")); } catch (e) {}
  try { var h0 = JSON.parse(localStorage.getItem(HIST) || "[]"); if (Array.isArray(h0)) hist = h0.filter(function (x) { return x && typeof x.n === "string"; }); } catch (e) {}
  function saveCfg() { try { localStorage.setItem(CFG, JSON.stringify(cfg)); } catch (e) {} }
  function saveHist() { try { localStorage.setItem(HIST, JSON.stringify(hist)); } catch (e) {} }
  function tr(s) { return root.MXB && root.MXB.tr ? root.MXB.tr(s) : s; }
  function post(m) { try { root.chrome.webview.postMessage(m); } catch (e) {} }
  function redraw() { if (root.MXBGeneric && root.MXBGeneric.onChange) root.MXBGeneric.onChange(); }
  function vis(st, name) { return (st.dialogs || []).filter(function (d) { return d.visible && d.name && d.name.toLowerCase() === name; })[0]; }
  function item(d, name) { return d && (d.items || []).filter(function (it) { return (it.name || "").toLowerCase() === name; })[0]; }
  function toolbarOn() { try { return getComputedStyle(document.documentElement).getPropertyValue("--sb-toolbar").trim() === "on"; } catch (e) { return false; } }

  // ------------------------------------------------------------------ what a row says
  function cell(r, i) { return (r.c && r.c[i]) || { t: "", v: 0 }; }
  function nameOf(r) { return r.favName !== undefined ? r.favName : String(cell(r, 0).t || ""); }
  function trackOf(r) { return String(cell(r, 4).t || "").replace(/\s*\*$/, "").trim(); }
  function classOf(r) { return String(cell(r, 5).t || "").split("/")[0].trim(); }
  function pingOf(r) { var v = +cell(r, 10).v; return isNaN(v) ? +(String(cell(r, 10).t).match(/\d+/) || [0])[0] : v; }
  function ridersOf(r) { var m = /^(\d+)\s*\/\s*(\d+)/.exec(String(cell(r, 3).t || "")); return m ? { n: +m[1], max: +m[2] } : { n: +cell(r, 3).v || 0, max: 0 }; }
  function hasPass(r) { return String(cell(r, 2).t || "").indexOf("+") >= 0; }
  function sessOf(r) { var v = +cell(r, 9).v; return v === 0 ? 1 : (v === -1 || v === 1) ? 2 : (v === 2 || v === 4) ? 3 : v === 5 ? 4 : (v === 6 || v === 7) ? 5 : 1; }   // 1 waiting, 2 practice, 3 qualify, 4 warm-up, 5 race
  var SESS = ["", "Waiting", "Practice", "Qualifying", "Warm-up", "Race"];

  // ------------------------------------------------------------------ rude names and spam (names are written leet-style and with symbols between the letters)
  function squash(s) {
    return String(s).toLowerCase().replace(/[0@]/g, "o").replace(/[1!|]/g, "i").replace(/[3]/g, "e").replace(/[4]/g, "a").replace(/[5$]/g, "s").replace(/7/g, "t").replace(/[^a-z0-9Ѐ-ӿ]+/g, "");
  }
  // strong words: found anywhere in the squashed name; weak words (they sit inside harmless ones) only as a whole word of the name
  var RUDE_STRONG = ["fuck", "fuk", "shit", "cunt", "nigg", "faggot", "fagot", "bitch", "whore", "slut", "retard", "kike", "chink", "porn", "nazi", "hitler", "rape", "cumshot", "blowjob", "wichser", "scheiss", "scheis", "arschloch", "fotze", "hurensohn", "schwuchtel", "neger", "spast", "mongo", "puta", "mierda", "pendejo", "putain", "salope", "enculer", "blyat", "pidor", "pidar", "suka", "nutte", "kanake", "hure"];
  var RUDE_WORD = ["dick", "cock", "pussy", "ass", "arse", "sex", "anal", "tits", "tit", "boobs", "cum", "gay", "homo", "fag", "nig", "kys", "cp", "penis", "vagina", "dildo", "milf", "nsfw", "18"];
  function rude(name) {
    var s = squash(name);
    for (var i = 0; i < RUDE_STRONG.length; i++) if (s.indexOf(RUDE_STRONG[i]) >= 0) return true;
    var words = String(name).toLowerCase().replace(/[0@]/g, "o").replace(/[1!]/g, "i").replace(/3/g, "e").replace(/4/g, "a").replace(/\$/g, "s").split(/[^a-z0-9Ѐ-ӿ]+/);
    return words.some(function (w) { return RUDE_WORD.indexOf(w) >= 0 && w !== "gay" && w !== "homo" ? true : false; });
  }
  var PROMO = /(free\s*(robux|vbucks|skins|money|cheats?|hack)|giveaway|sub\s*4\s*sub|follow\s*(me|for)|click\s*(here|link)|view\s*bot|viewbot|\bhack(s|ed|er)?\b|\bcheats?\b|onlyfans|\bnudes?\b|dm\s*me|add\s*me|join\s*my|my\s*server|best\s*server\s*ever)/i;
  function spam(name) {
    var n = String(name);
    if (/(.)\1{4,}/.test(n)) return true;                                   // "aaaaaa", "!!!!!!"
    if (/[^\w\s|\-#()\[\].,:'&+\/%*]{4,}/.test(n.replace(/[À-ɏ]/g, "a"))) return true;   // runs of symbols / emoji
    var emo = (n.match(/[←-⯿\ud83c-\ud83e][\udc00-\udfff]?/g) || []).length;
    if (emo >= 4) return true;
    if (PROMO.test(n)) return true;
    var letters = n.replace(/[^A-Za-z]/g, "");
    if (letters.length >= 18 && letters === letters.toUpperCase() && /\s/.test(n) && /!{2,}/.test(n)) return true;   // SHOUTED!! ads
    return false;
  }
  function customWords() { return String(cfg.words || "").split(/[,;\n]+/).map(function (w) { return w.trim().toLowerCase(); }).filter(Boolean); }

  // ------------------------------------------------------------------ filtering, order, groups
  function keep(r) {
    var name = nameOf(r), rd = ridersOf(r);
    if (cfg.cls && classOf(r) !== cfg.cls) return false;
    if (cfg.track && trackOf(r) !== cfg.track) return false;
    if (cfg.sess && sessOf(r) !== cfg.sess) return false;
    if (cfg.ping && pingOf(r) > cfg.ping) return false;
    if (cfg.full && rd.max > 0 && rd.n >= rd.max) return false;
    if (cfg.pass && hasPass(r)) return false;
    if (cfg.rude && rude(name)) return false;
    if (cfg.spam && spam(name)) return false;
    var cw = customWords();
    if (cw.length) { var low = name.toLowerCase(); if (cw.some(function (w) { return low.indexOf(w) >= 0; })) return false; }
    return true;
  }
  function ordered(rows) {
    var by = cfg.order;
    if (!by) return rows;
    var idx = rows.map(function (r, i) { return { r: r, i: i }; });
    var cmp = by === 1 ? function (a, b) { return ridersOf(b.r).n - ridersOf(a.r).n; }
            : by === 2 ? function (a, b) { return pingOf(a.r) - pingOf(b.r); }
            : by === 3 ? function (a, b) { return (sessOf(a.r) === 1) - (sessOf(b.r) === 1) || ridersOf(b.r).n - ridersOf(a.r).n; }
            : by === 4 ? function (a, b) { return nameOf(a.r).toLowerCase() < nameOf(b.r).toLowerCase() ? -1 : nameOf(a.r).toLowerCase() > nameOf(b.r).toLowerCase() ? 1 : 0; }
            : function (a, b) { return (ridersOf(b.r).n > 0) - (ridersOf(a.r).n > 0) || pingOf(a.r) - pingOf(b.r); };   // 5: best choice - riders there, then the lowest ping
    idx.sort(function (a, b) { return cmp(a, b) || a.i - b.i; });
    return idx.map(function (o) { return o.r; });
  }
  // the provider of a server: a word that several names start with ("2FastRacing ...") or the last part of "... | CBRSERVERS.COM"
  function providerKeys(rows) {
    var cnt = {}, disp = {};
    var cands = function (name) {
      var out = [], str = String(name).trim(), f0 = ((/^[^|\[(\-:#]+/.exec(str) || [""])[0].trim().split(/\s+/)[0] || ""),
          first = f0.toLowerCase().replace(/[^a-z0-9.]/g, ""),
          parts = str.split("|"), lastRaw = parts.length > 2 ? parts[parts.length - 1].trim() : "", last = lastRaw.toLowerCase();
      if (last && /[a-z]{3}/.test(last)) { out.push(last); if (!disp[last]) disp[last] = lastRaw; }
      if (first.length >= 4 && !/^\d+$/.test(first)) { out.push(first); if (!disp[first]) disp[first] = f0; }
      return out;
    };
    rows.forEach(function (r) { cands(nameOf(r)).forEach(function (k) { cnt[k] = (cnt[k] || 0) + 1; }); });
    // (the heading shows the name as the servers write it: "CBRSERVERS.COM", "2FastRacing")
    return function (r) { var c = cands(nameOf(r)).filter(function (k) { return cnt[k] >= 3; }).sort(function (x, y) { return cnt[y] - cnt[x]; }); return c[0] ? disp[c[0]] : ""; };
  }
  function grouped(rows, headColor) {
    if (!cfg.group) return rows;
    var keyOf = cfg.group === 1 ? function (r) { return classOf(r) || "-"; }
              : cfg.group === 2 ? function (r) { return trackOf(r) || "-"; }
              : cfg.group === 3 ? function (r) { return SESS[sessOf(r)]; }
              : (function () { var f = providerKeys(rows); return function (r) { return f(r) || ""; }; })();
    var groups = [], map = {};
    rows.forEach(function (r) { var k = keyOf(r); if (!map[k]) { map[k] = { k: k, rows: [] }; groups.push(map[k]); } map[k].rows.push(r); });
    if (cfg.group === 4) groups.sort(function (a, b) { return (a.k === "") - (b.k === "") || b.rows.length - a.rows.length; });   // (the biggest providers first, "others" last)
    else if (cfg.group === 3) groups.sort(function (a, b) { return SESS.indexOf(a.k) - SESS.indexOf(b.k); });
    else groups.sort(function (a, b) { return b.rows.length - a.rows.length || (a.k < b.k ? -1 : 1); });
    var out = [];
    groups.forEach(function (g) {
      var key = cfg.group + ":" + g.k, open = !collapsed[key];
      var label = (cfg.group === 3 ? tr(g.k) : g.k === "" ? tr("Others") : g.k) + "  (" + g.rows.length + ")";
      out.push({ i: -1, d: -1, skip: 1, hdr: 1, open: open, key: key, c: [{ k: headColor, v: 0, t: label }] });
      if (open) Array.prototype.push.apply(out, g.rows);
    });
    return out;
  }

  // ------------------------------------------------------------------ history
  function ago(at) {   // ("5 min", "3 h" ... - written as the templates "{0} min": the language packs have them)
    var s = Math.max(0, (Date.now() - at) / 1000);
    if (s < 90) return tr("now");
    if (s < 3600) return tr(Math.round(s / 60) + " min");
    if (s < 86400) return tr(Math.round(s / 3600) + " h");
    if (s < 86400 * 14) return tr(Math.round(s / 86400) + " d");
    return tr(Math.round(s / 604800) + " w");
  }
  function remember(st, join) {
    var w = vis(st, "idd_multi_world") || vis(st, "idd_multi_lan"), list = item(w, "id_sessionlist");
    if (!list || !list.rows || !(list.sel >= 0)) return;
    var r = list.rows.filter(function (x) { return x.i === list.sel && !x.hdr; })[0]; if (!r || !r.c) return;
    var n = nameOf(r); if (!n) return;
    var e = hist.filter(function (x) { return x.n === n; })[0];
    if (!e) { e = { n: n, k: 0 }; hist.push(e); }
    e.t = trackOf(r); e.c = classOf(r); e.at = Date.now(); e.j = join; e.k = (e.k || 0) + 1; e.w = w === vis(st, "idd_multi_lan") ? "lan" : "world";
    hist.sort(function (a, b) { return b.at - a.at; });
    if (hist.length > MAXHIST) hist.length = MAXHIST;
    saveHist();
    post("log	server browser: history - " + hist.length + " server(s), the last: " + n + " (" + join + ")");
  }
  function historyRows(base, headTime) {
    var rows = [];
    hist.slice().sort(function (a, b) { return b.at - a.at; }).forEach(function (h) {
      var live = base.filter(function (r) { return nameOf(r) === h.n; });
      var r = live.filter(function (x) { return trackOf(x) === h.t; })[0] || live[0];
      if (r) {   // online: the game's row (selectable), the "Length" cell shows when you were there
        var c = (r.c || []).slice(); c[6] = Object.assign({}, c[6], { t: ago(h.at), v: 0 });
        rows.push(Object.assign({}, r, { c: c, hist: 1 }));
      } else {   // not in the list now: shown, not selectable
        var g = 0xFF8C8C8C, cells = [h.n, "", "", "", h.t || "", h.c || "", ago(h.at), "", "", tr("offline"), "", ""].map(function (t) { return { k: g, v: 0, t: t }; });
        rows.push({ i: -1, d: -1, skip: 1, off: 1, c: cells });
      }
    });
    return rows;
  }

  // ------------------------------------------------------------------ the filter bar: our items in the game's World dialog (the theme's template has their places)
  var DROP = { color: 0xFF3C3C3C, back: 0xFFDCDCDC, pullBack: 0xC8000000, pullC1: 0xFFFFFFFF, pullC2: 0xFF28C8F0, fs: 0.02, px: 0.00313, py: 0.00111, align: 0, font: "main.fnt", hidden: 0, disabled: 0, own: 1 };
  function pullItem(name, entries, sel, search) {
    return Object.assign({ type: T.PULL, name: name, open: 0, noSel: 0, search: search ? 1 : 0, eback: 0xFFDCDCDC, ec1: 0xFF3C3C3C, sel: sel, visRows: Math.min(14, entries.length),
      text: entries[sel] || "", entries: entries, rect: [0, 0.1, 0.2, 0.222], box: [0.0125, 0.1, 0.2, 0.222], arrowRect: [0, 0.0125, 0.2, 0.222] }, DROP);
  }
  // the size of our items = the placeholders' in the theme's template (the boxes and arrows of an item are sized relative to its rectangle)
  // the size of our items = the placeholders' in the theme's template (the boxes and arrows of an item are sized relative to its rectangle)
  var SIZE = { mx_sb_filter: 200 };
  function put(dlg, it) {
    if (SIZE[it.name]) it.rect = [0.05, 0.05 + SIZE[it.name] / 1600, 0.2, 0.2 + 30 / 900];
    dlg.items.push(it); return it;
  }
  function distinct(rows, fn, limit) {
    var cnt = {}; rows.forEach(function (r) { var k = fn(r); if (k) cnt[k] = (cnt[k] || 0) + 1; });
    return Object.keys(cnt).sort(function (a, b) { return cnt[b] - cnt[a] || (a < b ? -1 : 1); }).slice(0, limit || 200);
  }
  var PINGS = [0, 50, 80, 120, 180, 250];
  var ORDERS = ["Game order", "Most riders", "Lowest ping", "Running first", "Name A-Z", "Best choice"];
  var GROUPS = ["No groups", "By class", "By track", "By session", "By provider"];
  var EMPTY = { cls: "", track: "", sess: 0, ping: 0, full: 0, pass: 0, spam: 0, rude: 0, words: "", order: 0, group: 0 };
  // how many of the filters are on (the number on the button)
  function activeCount() { return ["cls", "track", "sess", "ping", "full", "pass", "spam", "rude", "order", "group"].filter(function (k) { return cfg[k]; }).length + (customWords().length ? 1 : 0); }
  var fopen = false, counts = { shown: 0, base: 0 };   // the filter window (a popup, like "Report a problem")
  // the bar in the server browser: the two filters used most (class, track) next to "Host World", and a button "Filter ..." (the rest is in its window)
  function toolbar(world, all, shown, base) {
    var btn = item(world, "id_refreshlist");
    if (!btn) return;
    counts = { shown: shown, base: base };
    facets.cls = distinct(all, classOf, 60); facets.track = distinct(all, trackOf, 300);
    if (cfg.cls && facets.cls.indexOf(cfg.cls) < 0) facets.cls.push(cfg.cls);
    if (cfg.track && facets.track.indexOf(cfg.track) < 0) facets.track.push(cfg.track);
    var ce = [tr("All classes")].concat(facets.cls), te = [tr("All tracks")].concat(facets.track);
    put(world, pullItem("mx_sb_class", ce, Math.max(0, ce.indexOf(cfg.cls)), false));
    put(world, pullItem("mx_sb_track", te, Math.max(0, te.indexOf(cfg.track)), true));
    var n = activeCount();
    put(world, Object.assign({}, btn, { name: "mx_sb_filter", text: n ? tr("Filter ({0}) ...").replace("{0}", n) : tr("Filter ..."), textid: "", hidden: 0, disabled: 0, own: 1, on: n ? 1 : 0 }));   // (on = the button shows its active look while a filter is set)
    world.onAct = function (name, action, value) {
      var nm = String(name || "").toLowerCase();
      if (nm.indexOf("mx_sb_") !== 0) return false;
      var pick = action === "pick" || action === "select";
      if (nm === "mx_sb_class" && pick) cfg.cls = +value > 0 ? ce[+value] : "";
      else if (nm === "mx_sb_track" && pick) cfg.track = +value > 0 ? te[+value] : "";
      else if ((nm === "mx_sb_class" || nm === "mx_sb_track") && action === "step") {   // (arrow buttons: next / previous)
        var cls = nm === "mx_sb_class", cur = cls ? Math.max(0, ce.indexOf(cfg.cls)) : Math.max(0, te.indexOf(cfg.track));
        var nv = Math.max(0, Math.min((cls ? ce : te).length - 1, cur + (+value > 0 ? 1 : -1)));
        if (cls) cfg.cls = nv > 0 ? ce[nv] : ""; else cfg.track = nv > 0 ? te[nv] : "";
      }
      else if (nm === "mx_sb_filter" && (action === "click" || action === "press" || action === undefined)) { fopen = true; redraw(); return true; }
      else return true;
      saveCfg(); redraw(); return true;
    };
  }

  // ------------------------------------------------------------------ the filter window (a popup in the theme's look, popup.js)
  var PNAME = "idd_mxbui_sbfilter", PHANDLE = 0x7f00a020;
  function dialogs() {
    if (!fopen || !root.MXBPopup) return [];
    var se = [tr("Any session")].concat(SESS.slice(1).map(tr)), pe = PINGS.map(function (p) { return p ? "< " + p + " ms" : tr("Any ping"); });
    var d = root.MXBPopup.build({
      name: PNAME, handle: PHANDLE, title: tr("Server filter"), width: 760,
      text: [tr("{0} of {1} servers shown").replace("{0}", counts.shown).replace("{1}", counts.base)],
      selects: [
        { name: "mx_sbf_sess", label: tr("Session"), entries: se, sel: cfg.sess, heading: tr("Show") },
        { name: "mx_sbf_ping", label: tr("Ping"), entries: pe, sel: Math.max(0, PINGS.indexOf(cfg.ping)) },
        { name: "mx_sbf_order", label: tr("Order"), entries: ORDERS.map(tr), sel: cfg.order, heading: tr("Order and grouping") },
        { name: "mx_sbf_group", label: tr("Grouping"), entries: GROUPS.map(tr), sel: cfg.group }
      ],
      checks: { heading: tr("Hide"), cols: 4, items: [
        { name: "mx_sbf_full", text: tr("full"), checked: !!cfg.full }, { name: "mx_sbf_pass", text: tr("password"), checked: !!cfg.pass },
        { name: "mx_sbf_spam", text: tr("spam"), checked: !!cfg.spam }, { name: "mx_sbf_rude", text: tr("rude names"), checked: !!cfg.rude } ] },
      inputs: [{ name: "mx_sbf_words", heading: tr("Own words to hide (comma or new line)"), value: cfg.words || "", maxlen: 2000, rows: 5, newlines: true }],
      buttons: [{ name: "mx_sbf_reset", text: tr("Reset") }, { name: "id_cancel", text: tr("Done") }]
    });
    d.items.forEach(function (it) { if (it.name === "mx_sbf_reset") it.disabled = activeCount() ? 0 : 1; });
    d.onAct = function (name, action, value) {
      var n = String(name || "").toLowerCase();
      var flag = function (k) { cfg[k] = action === "set" ? (+value === 1 ? 1 : 0) : (cfg[k] ? 0 : 1); };
      if (n === "mx_sbf_sess" && (action === "pick" || action === "select")) cfg.sess = +value | 0;
      else if (n === "mx_sbf_ping" && (action === "pick" || action === "select")) cfg.ping = PINGS[+value | 0] || 0;
      else if (n === "mx_sbf_order" && (action === "pick" || action === "select")) cfg.order = +value | 0;
      else if (n === "mx_sbf_group" && (action === "pick" || action === "select")) cfg.group = +value | 0;
      else if (n === "mx_sbf_full") flag("full");
      else if (n === "mx_sbf_pass") flag("pass");
      else if (n === "mx_sbf_spam") flag("spam");
      else if (n === "mx_sbf_rude") flag("rude");
      else if (n === "mx_sbf_words") {   // typing: kept and saved at once, the window is redrawn only when the field is left (the field keeps its focus while typing)
        if (action !== "input" && action !== "blur" && action !== "commit") return true;
        cfg.words = String(value == null ? "" : value).slice(0, 2000); saveCfg();
        if (action !== "input") redraw();
        return true;
      }
      else if (n === "mx_sbf_reset" && (action === "click" || action === "select")) { cfg = Object.assign({}, EMPTY); collapsed = {}; }
      else if ((n === "id_cancel" || n === "id_ok") && (action === "click" || action === "select")) { fopen = false; }
      else return true;
      saveCfg(); redraw(); return true;
    };
    return [d];
  }

  // ------------------------------------------------------------------ the state, before it is drawn
  var GROUPHEAD = 0xFF282828;
  function inject(st) {
    var sb = vis(st, "idd_server_browser");
    if (!sb) { histMode = false; worldAsked = 0; fopen = false; return; }
    var world = vis(st, "idd_multi_world"), lan = vis(st, "idd_multi_lan");
    var tw = item(sb, "id_world"), tl = item(sb, "id_local"), tf = item(sb, "mx_fav_tab");
    // the tab "History" after Favorites
    if (tw && tf && !item(sb, "mx_hist_tab")) {
      var w = tf.rect[1] - tf.rect[0];
      sb.items.push(Object.assign({}, tf, { name: "mx_hist_tab", text: tr("History"), textid: "", hidden: 0, disabled: 0, own: 1, active: 0, rect: [tf.rect[1], tf.rect[1] + w, tf.rect[2], tf.rect[3]] }));
    }
    var th = item(sb, "mx_hist_tab");
    if (th) {
      th.active = histMode ? 1 : 0;
      if (histMode) { if (tf) tf.active = 0; if (tw) tw.active = 0; if (tl) tl.active = 0; }
      var prev = sb.onAct;
      sb.onAct = function (name, action, value) {
        var n = String(name || "").toLowerCase();
        if (n === "mx_hist_tab") {
          if (!histMode) {
            histMode = true;
            if (root.MXBFavorites && root.MXBFavorites.setMode) root.MXBFavorites.setMode(false);
            if (!world) post("act\t" + sb.h + "\tID_WORLD\tselect\t");
            redraw();
          }
          return true;
        }
        if (histMode && (n === "id_world" || n === "id_local" || n === "mx_fav_tab")) { histMode = false; redraw(); }   // (the game's World tab is already the active one under the history: no new state comes - draw the list again ourselves)
        return prev ? prev(name, action, value) : false;
      };
      if (histMode && lan && !world && tw && worldAsked < 1) { worldAsked++; post("act\t" + sb.h + "\tID_WORLD\tselect\t"); }
    }
    if (!world) return;
    var list = item(world, "id_sessionlist");
    if (!list || !list.rows || !list.cols) return;
    var bar = toolbarOn();
    var base = list.rows, all = base;
    var rows;
    if (histMode) {
      rows = historyRows(base);
      list.cols = list.cols.map(function (c, i) { return i === 6 ? Object.assign({}, c, { label: tr("Last visit"), _hist: 1 }) : c; });
      list.noSort = 1; list.noKeepSort = 1; list.sortFlag = 0;
    } else {
      // (the same list object can come again after the history was shown: its changes are taken back - the header said "Last visit" for good)
      if (list.cols.some(function (c) { return c._hist; })) { list.cols = list.cols.map(function (c) { if (!c._hist) return c; var o = Object.assign({}, c); delete o.label; delete o._hist; return o; }); delete list.noSort; delete list.noKeepSort; }
      rows = base.filter(keep);
      rows = ordered(rows);
      if (cfg.group && !cfg.order && root.MXBSortedRows) {   // grouping: the column order the game reports is applied INSIDE the groups (the table widget would otherwise sort the group headings in with the servers)
        rows = root.MXBSortedRows({ sortbar: list.sortbar, sortFlag: list.sortFlag, sortCol: list.sortCol, sortDesc: list.sortDesc, rows: rows }).rows;
        list.presorted = 1;
      } else list.presorted = 0;
      if (cfg.order) { list.noKeepSort = 1; list.sortFlag = 0; list.sortCol = -1; }
      rows = grouped(rows, GROUPHEAD);
    }
    list.onHeader = function (row) { if (row && row.key) { collapsed[row.key] = !collapsed[row.key]; redraw(); } };
    list.onSort = function () { if (histMode) return true; if (cfg.order) { cfg.order = 0; saveCfg(); } return false; };   // (a click on a column: the game's order again)
    var real = rows.filter(function (r) { return !r.hdr && !r.off; }).length;
    list.rows = rows; list.count = rows.length;
    if (histMode && root.MXBFavorites && root.MXBFavorites.setNote) root.MXBFavorites.setNote(hist.length ? "" : tr("No servers yet - the ones you join show up here."));
    if (bar) {
      var items = world.items.filter(function (it) { return !/^mx_sb_/i.test(it.name || ""); });
      world.items = items;   // (rebuilt)
      if (!histMode) toolbar(world, all, real, all.length);
      else fopen = false;
    }
  }
  function click(dlg, name) {
    if (!/^(id_join|id_spectate)$/i.test(name || "") || !dlg || !/^idd_server_browser$/i.test(dlg.name || "")) return;
    var st = root.MXB_STATE ? root.MXB_STATE() : null; if (!st) return;
    remember(st, String(name).toLowerCase() === "id_spectate" ? "id_spectate" : "id_join");
  }
  root.MXBServers = { inject: inject, click: click, dialogs: dialogs, isOpen: function () { return fopen; }, setHistory: function (a) { hist = Array.isArray(a) ? a : []; saveHist(); redraw(); }, config: function () { return cfg; }, history: function () { return hist.slice(); }, rude: rude, spam: spam,
                      mode: function () { return histMode ? "history" : "world"; } };
})(window);
