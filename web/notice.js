/* MXB-UI - a notice from the plugin as a popup in the game's look (popup.js, like "Exit?"): e.g. "Restart MX Bikes" after an
 * update brought a game plugin (MXB TrackTalk) - the game loads plugins only at its start.
 *   plugin -> {"type":"notice","id":"restart","title":"...","lines":["...", ...],"restart":true}   page -> "notice\tok\t<id>"
 *   (restart: the buttons "Restart now" -> "notice\trestart\t<id>" - the game closes and starts again - and "Later")
 * Shown in the menus (home pages) until answered (the plugin sends it only there, once per game session).
 */
(function (root) {
  "use strict";
  var NAME = "idd_mxbui_notice", HANDLE = 0x7f00a009;
  var cur = null, rerender = function () {}, shownAt = 0;
  // after an update the page is still reloading when this notice comes: no press in the first 2.5 s (a click on "Restart now" or on the
  // menu underneath then reached a half-loaded page - 2026-12-14). Presses in that time are swallowed, not passed on.
  var LOCK_MS = 2500;
  function send(s) { try { root.chrome.webview.postMessage(s); } catch (e) {} }
  function dialogs(st) {
    if (!cur || !root.MXBPopup || !st || !/^home\//i.test(st.page || "")) return [];
    var btns = cur.restart ? [{ name: "mx_notice_restart", text: "Restart now" }, { name: "mx_notice_ok", text: "Later" }] : [{ name: "mx_notice_ok", text: "OK" }];
    var d = root.MXBPopup.build({ name: NAME, handle: HANDLE, title: cur.title || "MXB-UI", lines: (cur.lines || []).slice(0, 4), buttons: btns });
    d.onAct = function (name, action) {
      if (Date.now() - shownAt < LOCK_MS) return true;   // (locked: see LOCK_MS)
      if (action && action !== "click") return true;
      if (name === "mx_notice_ok") { send("notice\tok\t" + (cur.id || "")); cur = null; rerender(); }
      else if (name === "mx_notice_restart") { send("notice\trestart\t" + (cur.id || "")); cur = null; rerender(); }
      return true;
    };
    return [d];
  }
  function msg(m) {
    if (m.type !== "notice") return false;
    cur = m; shownAt = Date.now();
    if (root.MXBHoldInput) root.MXBHoldInput(LOCK_MS);   // (the whole page: also the menu under the notice - app.js)
    rerender(); setTimeout(rerender, LOCK_MS + 50); return true;
  }
  root.MXBNotice = { NAME: NAME, dialogs: dialogs, msg: msg, init: function (r) { rerender = r || rerender; } };
})(window);
