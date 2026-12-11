/* MXB-UI - a notice from the plugin as a popup in the game's look (popup.js, like "Exit?"): e.g. "Restart MX Bikes" after an
 * update brought a game plugin (MXB TrackTalk) - the game loads plugins only at its start.
 *   plugin -> {"type":"notice","id":"restart","title":"...","lines":["...", ...]}   page -> "notice\tok\t<id>"
 * Shown in the main menu until OK (the plugin sends it only there, once per game session).
 */
(function (root) {
  "use strict";
  var NAME = "idd_mxbui_notice", HANDLE = 0x7f00a009;
  var cur = null, rerender = function () {};
  function send(s) { try { root.chrome.webview.postMessage(s); } catch (e) {} }
  function dialogs(st) {
    if (!cur || !root.MXBPopup || !st || !/^home\/main_menu$/i.test(st.page || "")) return [];
    var d = root.MXBPopup.build({ name: NAME, handle: HANDLE, title: cur.title || "MXB-UI", lines: (cur.lines || []).slice(0, 4),
                                  buttons: [{ name: "mx_notice_ok", text: "OK" }] });
    d.onAct = function (name) { if (name === "mx_notice_ok") { send("notice\tok\t" + (cur.id || "")); cur = null; rerender(); } return true; };
    return [d];
  }
  function msg(m) { if (m.type !== "notice") return false; cur = m; rerender(); return true; }
  root.MXBNotice = { NAME: NAME, dialogs: dialogs, msg: msg, init: function (r) { rerender = r || rerender; } };
})(window);
