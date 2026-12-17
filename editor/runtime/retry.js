/* MXB-UI - "Retry" when joining a server hangs on "Syncing..." (connection_dialog). A rider who left with Alt+F4 is still on the
 * server until he joins again - the server only then lets go of him, and the join that did it hangs on "Syncing..." for good.
 * Retry does what the player did by hand: Cancel, the same server in the server browser's list again, Join (or Spectate).
 *   MXBRetry.click(dlg, item, st)   app.js: every click (remembers the server when Join / Spectate is pressed)
 *   MXBRetry.render(st)             app.js: after each render (the button, the steps of a retry)
 *   MXBRetry.dialogs(st)            app.js: our button over the connection window
 */
(function (root) {
  "use strict";
  var send = function () {}, rerender = function () {};
  var NAME = "idd_mxbui_retry", HANDLE = 0x7f00a00d, WAIT_MS = 2000, STEP_MS = 25000;
  var server = null;      // {name, sig, ping, item: "id_join" | "ID_SPECTATE"} - the last server joined from the list
  var syncSince = 0;      // since when "Syncing..." / "Waiting..." shows
  var run = null, shownLogged = false;         // a retry in progress: {step, at, refreshed}
  // While a retry runs, the connection window stays on the screen as "Reconnecting ..." (a copy of the game's window, drawn by the theme
  // like the real one) - the server browser and the password dialog it goes through stay hidden behind it. Cancel there stops the retry.
  var cover = null, coverUntil = 0, HANDLE2 = 0x7f00a00e;
  function setCovered(on) { if (root.document && root.document.body) root.document.body.classList.toggle("mx-retrying", !!on); }
  function endCover() { cover = null; coverUntil = 0; setCovered(false); }
  var pw = null;          // the password typed for this server (password dialog or the browser's field) - only in memory, never written or logged
  function vis(st, name) { return (st.dialogs || []).filter(function (d) { return d.visible && (d.name || "").toLowerCase() === name; })[0]; }
  function item(d, name) { return d && (d.items || []).filter(function (i) { return (i.name || "").toLowerCase() === name; })[0]; }
  function txt(c) { return c ? String(c.t || "").trim() : ""; }
  function rowOf(list) { return list && list.rows && list.sel >= 0 ? list.rows.filter(function (r) { return r.i === list.sel; })[0] || list.rows[list.sel] : null; }
  function lastState() { return root.MXB_STATE ? root.MXB_STATE() : null; }
  // A server is found again by more than its name: several servers can carry the same name ("unnamedSession" - 1.1.1 joined another one
  // of that name). Remembered: the columns that do not change while it runs - track, class, length, the most riders, D / P / W - and the
  // ping as the tie-breaker. Columns by their header (the order of the game's list), else the game's order.
  var SIG = ["track_server", "category_server", "length_server", "d_server", "p_server", "w_server"], FALLBACK = { name_server: 0, d_server: 1, p_server: 2,
    competitors: 3, track_server: 4, category_server: 5, length_server: 6, w_server: 8, ping_server: 10 };
  function col(list, head) {
    var cs = list && list.cols || [];
    for (var k = 0; k < cs.length; k++) if (String(cs[k].head || "").toLowerCase() === head) return k;
    return head in FALLBACK ? FALLBACK[head] : -1;
  }
  function cell(list, r, head) { var k = col(list, head); return k >= 0 && r.c && r.c[k] ? txt(r.c[k]) : ""; }
  function maxRiders(list, r) { var m = /\/\s*(\d+)/.exec(cell(list, r, "competitors")); return m ? m[1] : ""; }
  function sigOf(list, r) { return SIG.map(function (h) { return cell(list, r, h); }).concat([maxRiders(list, r)]); }
  function pingOf(list, r) { var v = parseInt(cell(list, r, "ping_server"), 10); return isNaN(v) ? -1 : v; }
  // the row of the remembered server: same name, then the most equal columns, then the nearest ping
  function findRow(list) {
    var best = null, bestScore = -1, bestPing = 1e9;
    list.rows.forEach(function (r) {
      if (!r.c || cell(list, r, "name_server") !== server.name) return;
      var sg = sigOf(list, r), score = 0;
      for (var k = 0; k < sg.length; k++) if (server.sig && sg[k] === server.sig[k]) score++;
      var pg = pingOf(list, r), dp = server.ping >= 0 && pg >= 0 ? Math.abs(pg - server.ping) : 1e8;
      if (score > bestScore || (score === bestScore && dp < bestPing)) { best = r; bestScore = score; bestPing = dp; }
    });
    return best;
  }
  function click(st, item0) {   // (remembered: the selected row of the list when Join / Spectate is pressed in the server browser)
    if (!/^(id_join|id_spectate)$/i.test(item0)) return;
    var w = vis(st, "idd_multi_world") || vis(st, "idd_multi_lan"), list = item(w, "id_sessionlist"), r = rowOf(list);
    if (!r || !r.c) return;
    if (!server || server.name !== cell(list, r, "name_server") || String(server.sig) !== String(sigOf(list, r))) pw = null;
    server = { name: cell(list, r, "name_server"), sig: sigOf(list, r), ping: pingOf(list, r), item: item0.toLowerCase() === "id_spectate" ? "ID_SPECTATE" : "id_join", tab: w.name };
    send("log\tretry: remembered the server to join (" + server.item + ")");
    send("joined\t" + server.name);   // (Online Services: the server's address by its name in the list - the event's own name differs)
  }
  // Only the hang: "Syncing..." with "Waiting" below it (the game's languages). While it loads (Bike Graphics, tyres, track ...) the
  // line below changes and Retry stays away - the 2 s count from the moment "Waiting" shows.
  var WAITING = /wait|warte|attente|attesa|espera|aguard|ожида|odot/i;
  function syncing(st) {
    var c = vis(st, "connection_dialog") || vis(st, "idd_worldconnection"), m = item(c, "id_message"), info = item(c, "id_info");
    if (!c || !m) return null;
    var msg = String(m.text || ""), sub = info && !info.hidden ? String(info.text || "") : "";
    return WAITING.test(sub) || WAITING.test(msg) ? c : null;
  }
  function render(st) {
    if (!st) return;
    var c = syncing(st);
    if (c) { if (!syncSince) syncSince = Date.now(); } else if (!run) { syncSince = 0; shownLogged = false; }
    // the cover goes once the game's own connection window is back (or after a few seconds - e.g. straight into the pit)
    if (cover && !run && (vis(st, "connection_dialog") || vis(st, "idd_worldconnection") || Date.now() > coverUntil)) { endCover(); rerender(); }
    if (!run) return;
    if (Date.now() - run.at > STEP_MS) { send("log\tretry: gave up at step " + run.step + " (the server was not found in the list)"); run = null; endCover(); rerender(); return; }
    if (run.step === 1) {   // back in the server browser: the same server in the list
      var w = vis(st, (server.tab || "idd_multi_world").toLowerCase()) || vis(st, "idd_multi_world"), list = item(w, "id_sessionlist");
      if (!list || !list.rows || !list.rows.length) {
        if (w && !run.refreshed && Date.now() - run.at > 2500) { run.refreshed = true; send("click\t" + w.h + "\tid_refreshlist"); }
        return;
      }
      var hit = findRow(list);
      if (!hit) {
        if (!run.refreshed && Date.now() - run.at > 2500) { run.refreshed = true; send("click\t" + w.h + "\tid_refreshlist"); }
        return;
      }
      if (list.sel !== hit.i) { if (!run.selAt || Date.now() - run.selAt > 600) { run.selAt = Date.now(); send("act\t" + w.h + "\tid_sessionlist\tselect\t" + hit.i); } return; }
      var b = vis(st, "idd_server_browser");
      if (b && item(b, server.item.toLowerCase())) { send("click\t" + b.h + "\t" + server.item); send("log\tretry: joining again"); run = { step: 2, at: Date.now() }; syncSince = 0; rerender(); }
      return;
    }
    if (run.step === 2) {   // the server asks for its password again: the one typed before, then OK
      var pd = vis(st, "idd_password");
      if (pd && pw !== null) {
        // (typed once - the state may hide the field's text - then OK a moment later)
        if (!run.pwAt) { run.pwAt = Date.now(); send("act\t" + pd.h + "\tID_PASSWORD\tinput\t" + pw); setTimeout(rerender, 450); return; }
        if (Date.now() - run.pwAt < 400) return;
        send("click\t" + pd.h + "\tID_OK"); send("log\tretry: password entered again"); run = null; coverUntil = Date.now() + 6000; rerender(); return;
      }
      if (vis(st, "connection_dialog") || Date.now() - run.at > 4000) { run = null; coverUntil = Date.now() + 6000; rerender(); }   // (no password asked: done)
    }
  }
  function coverDialog() {
    var d = JSON.parse(JSON.stringify(cover));
    d.h = HANDLE2; d.own = true; d.visible = 1; d.blocked = 0;
    d.onAct = function (name) {
      if (!/^id_cancel$/i.test(name)) return true;
      send("log\tretry: stopped by the player"); run = null; endCover(); rerender(); return true;
    };
    return d;
  }
  function dialogs(st) {
    if (cover && (run || Date.now() <= coverUntil) && !(st && !run && (vis(st, "connection_dialog") || vis(st, "idd_worldconnection")))) { setCovered(true); return [coverDialog()]; }
    var c = st && syncing(st);
    if (c && !syncSince) syncSince = Date.now();   // (dialogs() runs before render(): the wait starts here, not at 0)
    if (!c || !server || run || Date.now() - syncSince < WAIT_MS) { if (c && server && !run) setTimeout(rerender, WAIT_MS); return []; }
    var cancel = item(c, "id_cancel"); if (!cancel || !cancel.rect) return [];
    // left of Cancel, a little narrower (it stays inside the window's card), the label centred
    var r = cancel.rect, w = (r[1] - r[0]) * 0.8, gap = 0.00625;
    var it = Object.assign({}, cancel, { name: "mx_retry", text: "Retry", textid: "", disabled: 0, hidden: 0, align: 2, px: 0, rect: [r[0] - w - gap, r[0] - gap, r[2], r[3]] });
    var d = { h: HANDLE, name: NAME, visible: 1, modal: 0, blocked: 0, own: true, items: [it] };
    if (!shownLogged) { shownLogged = true; send("log	retry: button shown (" + server.name + ")"); }
    d.onAct = function (name) {
      if (name !== "mx_retry") return true;
      var cc = syncing(lastState() || st) || c;
      run = { step: 1, at: Date.now(), refreshed: false };
      cover = JSON.parse(JSON.stringify(cc)); cover.items = cover.items.filter(function (i) { return !/^mx_/i.test(i.name || ""); });
      var tr = root.MXB && root.MXB.tr ? root.MXB.tr : function (x) { return x; };
      cover.items.forEach(function (i) {
        var n = (i.name || "").toLowerCase();
        if (n === "id_message") { i.text = tr("Reconnecting ..."); i.textid = ""; }
        else if (n === "id_info") { i.text = server.name; i.textid = ""; }
      });
      setCovered(true);
      send("log\tretry: Cancel, then the same server again");
      send("click\t" + cc.h + "\tid_cancel");
      rerender(); return true;
    };
    return [d];
  }
  root.MXBRetry = { init: function (s, r) { send = s || send; rerender = r || rerender; }, click: function (d, i) { var st = lastState(); if (st && d && /^idd_server_browser$/i.test(d.name || "")) click(st, i); },
                    render: render, dialogs: dialogs, password: function (v) { pw = v; } };
})(window);
