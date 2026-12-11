/* MXB-UI - a notice from the plugin as a popup in the game's look (popup.js, like "Exit?"): e.g. "Restart MX Bikes" after an
 * update brought a game plugin (MXB TrackTalk) - the game loads plugins only at its start.
 *   plugin -> {"type":"notice","id":"restart","title":"...","lines":["...", ...],"restart":true}   page -> "notice\tok\t<id>"
 *   (restart: the buttons "Restart now" -> "notice\trestart\t<id>" - the game closes and starts again - and "Later")
 * Shown in the menus (home pages) until answered (the plugin sends it only there, once per game session).
 */
(function (root) {
  "use strict";
  var NAME = "idd_mxbui_notice", HANDLE = 0x7f00a009;
  var cur = null, rerender = function () {};
  function send(s) { try { root.chrome.webview.postMessage(s); } catch (e) {} }
  function dialogs(st) {
    if (!cur || !root.MXBPopup || !st || !/^home\//i.test(st.page || "")) return [];
    var btns = cur.restart ? [{ name: "mx_notice_restart", text: "Restart now" }, { name: "mx_notice_ok", text: "Later" }] : [{ name: "mx_notice_ok", text: "OK" }];
    var d = root.MXBPopup.build({ name: NAME, handle: HANDLE, title: cur.title || "MXB-UI", lines: (cur.lines || []).slice(0, 4), buttons: btns });
    d.onAct = function (name, action) {
      if (action && action !== "click") return true;
      if (name === "mx_notice_ok") { send("notice\tok\t" + (cur.id || "")); cur = null; rerender(); }
      else if (name === "mx_notice_restart") { send("notice\trestart\t" + (cur.id || "")); cur = null; rerender(); }
      return true;
    };
    return [d];
  }
  function msg(m) { if (m.type !== "notice") return false; cur = m; rerender(); return true; }
  root.MXBNotice = { NAME: NAME, dialogs: dialogs, msg: msg, init: function (r) { rerender = r || rerender; } };
})(window);
