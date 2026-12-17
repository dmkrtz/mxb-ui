/*
 * "My Reports": the replies to the reports the player sent from this PC, and the public list of all reports - the way back from the
 * developers to the player. The bell in the main menu's settings bar (music.js) opens it; the report window ("Report a problem",
 * report.js) has a way here too.
 * Built as every other own modal (popup.js: title, text, two radio choices "My reports | All reports", a read-only list with its own scroll
 * bar, a check box, buttons) - so it takes the look of every theme and every aspect ratio from the theme's popup (no look of its own).
 * It lives inside the report window's state (report.js: view "mine"), so the input handling of that window (mouse, keys, pad, Esc)
 * applies without extra work.
 * Data: the plugin (src/report.h, htmlui.cpp "reports") asks the report service in the background:
 *   plugin -> {"type":"reports","cfg":{on, has, seen}}                  settings (on: look for replies; has: a report was sent with the mailbox key;
 *                                                                       seen: the highest comment id the player has read)
 *   plugin -> {"type":"reports","kind":"mine"|"public","ok":bool,"data":{ok,reports:[{number,title,state,created,fixed_in,replies:[{id,by,at,text}]}]}}
 *   page   -> "reports\tmine" | "reports\tpublic" | "reports\tseen\t<id>" | "reports\tenable\t0|1"
 * Unread = replies of the player's own reports with an id above "seen" (GitHub comment ids only grow). Opening the window marks all as read.
 */
(function (root) {
  "use strict";
  var NAME = "idd_mxbui_report_inbox", HANDLE = 0x7f00a014;
  var cfg = { on: true, has: false, seen: 0 };
  var mine = null, pub = null;          // the last answers (null: not asked / no answer yet); {ok:false}: the service did not answer
  var asking = { mine: false, pub: false }, askTimer = 0;
  var shown = false, tab = "mine", seenAtOpen = 0, rerender = function () {};

  function tr(t) { return root.MXB && root.MXB.tr ? root.MXB.tr(t) : t; }
  function post(m) { if (root.chrome && root.chrome.webview) root.chrome.webview.postMessage(m); else if (typeof console !== "undefined" && root.MXB_DEBUG) console.log("-> game:", m); }
  function redraw() { if (root.MXBGeneric && root.MXBGeneric.onChange) root.MXBGeneric.onChange(); else rerender(); }

  function reportsOf(a) { return a && a.ok && a.data && a.data.reports ? a.data.reports : null; }
  function maxReplyId(list) { var m = 0; (list || []).forEach(function (r) { (r.replies || []).forEach(function (c) { if (+c.id > m) m = +c.id; }); }); return m; }
  // replies the player has not read yet (the number on the bell)
  function unread() {
    var n = 0; if (!cfg.on) return 0;
    (reportsOf(mine) || []).forEach(function (r) { (r.replies || []).forEach(function (c) { if (+c.id > cfg.seen) n++; }); });
    return n;
  }
  // everything is read once the window is open: the plugin keeps the number (settings.ini report_seen)
  function markSeen() {
    var m = maxReplyId(reportsOf(mine));
    if (m > cfg.seen) { cfg.seen = m; post("reports\tseen\t" + m); redraw(); }
  }
  function request(force) {
    if (!cfg.on && !force) { asking.pub = true; post("reports\tpublic"); }
    else { asking.mine = true; asking.pub = true; post("reports\tmine"); post("reports\tpublic"); }
    clearTimeout(askTimer);
    askTimer = setTimeout(function () {   // (no answer in time - e.g. no connection: the list says so)
      if (asking.mine && !mine) mine = { ok: false }; if (asking.pub && !pub) pub = { ok: false };
      asking.mine = asking.pub = false; redraw();
    }, 20000);
    redraw();
  }
  function setShown(on) {
    if (on === shown) return;
    shown = on;
    if (on) { seenAtOpen = cfg.seen; request(); if (reportsOf(mine)) markSeen(); }
  }

  // ---- the list as text (the read-only box of the popup)
  function day(iso) { return String(iso || "").slice(0, 10); }
  function oneLine(t, max) { t = String(t || "").replace(/\s+/g, " ").trim(); return t.length > max ? t.slice(0, max - 3).replace(/\s+\S*$/, "") + " ..." : t; }
  function entry(r, own) {
    var l = ["#" + r.number + "   " + (r.state === "closed" ? tr("Closed") : tr("Open")) + "   " + oneLine(r.title, 110)];
    if (r.fixed_in) l.push("    " + tr("Fixed in") + " " + r.fixed_in);
    var rs = r.replies || [];
    if (!rs.length && own) l.push("    " + tr("No reply yet"));
    rs.forEach(function (c) {
      var isNew = own && +c.id > seenAtOpen;
      l.push("    " + (isNew ? tr("NEW") + "  " : "") + String(c.by || "").replace(/\[bot\]$/, "") + " (" + day(c.at) + "): " + oneLine(c.text, 400));
    });
    return l.join("\n");
  }
  function listText() {
    if (tab === "mine" && !cfg.on) return tr("Looking for replies is switched off. Tick the box below to read the answers to your reports.");
    var a = tab === "mine" ? mine : pub, list = reportsOf(a);
    if (!list) {
      if (a && a.ok === false) return tr("The report service did not answer (no connection, or it does not offer this yet). Try again later.");
      return tr("Loading ...");
    }
    if (!list.length) return tab === "mine"
      ? (cfg.on ? tr("You have not sent a report from this PC yet. Press Alt+Shift+F anywhere to report a problem.") : tr("Looking for replies is switched off. Tick the box below to read the answers to your reports."))
      : tr("No reports found.");
    return list.map(function (r) { return entry(r, tab === "mine"); }).join("\n\n");
  }
  function lines() {
    var l = tab === "mine" ? tr("The answers of the developers to the reports you sent from this PC.") : tr("All reports of players - public, without names.");
    if (!cfg.on && tab === "mine") l = tr("Looking for replies is switched off.");
    return [l];
  }

  // api: { close(), newReport() } - the window's own actions (report.js)
  function dialogs(api) {
    var n = unread(), nm = reportsOf(mine) ? reportsOf(mine).length : 0, na = reportsOf(pub) ? reportsOf(pub).length : 0;
    var text = listText();
    var d = root.MXBPopup.build({
      name: NAME, handle: HANDLE, title: "My Reports", width: 800, text: lines(),
      tabs: { items: [{ name: "mx_mr_tab_mine", text: tr("My reports") + (nm ? " (" + nm + ")" : ""), checked: tab === "mine" },
                      { name: "mx_mr_tab_all", text: tr("All reports") + (na ? " (" + na + ")" : ""), checked: tab === "all" }] },
      memo: { name: "mx_mr_list", text: text, rows: Math.max(6, Math.min(14, text.split("\n").reduce(function (a, l) { return a + Math.max(1, Math.ceil(l.length / 90)); }, 0) + 1)) },   // (the list grows with its content, then it scrolls)
      options: [{ name: "mx_mr_on", text: "Look for replies in the background", checked: !!cfg.on }],
      buttons: [{ name: "mx_mr_new", text: "Report a problem" }, { name: "mx_mr_refresh", text: "Refresh", disabled: asking.mine || asking.pub }, { name: "mx_mr_close", text: "Close" }]
    });
    d.onAct = function (name, action, value) {
      var k = String(name || "").toLowerCase();
      if (k === "mx_mr_tab_mine" || k === "mx_mr_tab_all") { if (action === "select" || action === "click" || action === "set") { tab = k === "mx_mr_tab_mine" ? "mine" : "all"; redraw(); } return true; }
      if (k === "mx_mr_on") { cfg.on = action === "set" ? +value === 1 : !cfg.on; post("reports\tenable\t" + (cfg.on ? 1 : 0)); if (cfg.on) request(true); redraw(); return true; }
      if (action !== "click" && action !== "select") return true;
      if (k === "mx_mr_close") api.close(); else if (k === "mx_mr_new") api.newReport(); else if (k === "mx_mr_refresh") request(true);
      return true;
    };
    return [d];
  }

  function msg(m) {
    if (m.cfg) { cfg.on = m.cfg.on !== false; cfg.has = !!m.cfg.has; cfg.seen = +m.cfg.seen || 0; if (shown && reportsOf(mine)) markSeen(); redraw(); return true; }
    if (m.kind === "mine" || m.kind === "public") {
      var a = { ok: !!m.ok, data: m.data };
      if (m.kind === "mine") { mine = a; asking.mine = false; } else { pub = a; asking.pub = false; }
      if (!asking.mine && !asking.pub) clearTimeout(askTimer);
      if (shown && m.kind === "mine" && a.ok) markSeen();
      redraw(); return true;
    }
    return false;
  }
  // the bell: a request now and then is the plugin's job (at the start, every 30 minutes) - here only what it shows
  function openInbox() { post("report\topen\tmine"); }   // the bell: only this view of the report window (the plugin takes no screenshot)
  function numbers() { return (reportsOf(mine) || []).map(function (r) { return +r.number; }); }   // the numbers of the player's own reports
  root.MXBMyReports = { open: openInbox, numbers: numbers, NAME: NAME, HANDLE: HANDLE, msg: msg, dialogs: dialogs, unread: unread, setShown: setShown,
    init: function (r) { rerender = r || rerender; },
    _state: function () { return { cfg: cfg, mine: mine, pub: pub, tab: tab }; } };
  if (typeof module !== "undefined") module.exports = root.MXBMyReports;   // node: editor build (tools/own_dialogs.js)
})(typeof window !== "undefined" ? window : globalThis);
