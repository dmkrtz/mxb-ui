/* MXB-UI - after a crash in which MXB-UI or MXB TrackTalk took part (src/crash.h): the question whether to send an anonymous crash
 * report (setting "Crash reports: Ask after a crash", Features page). A popup in the game's look (popup.js), in the main menu.
 *   plugin -> {"type":"crash","at":"mxbui_core.dll+0x1234","readable":"what is sent"}   page -> "crash\tsend" | "crash\talways" | "crash\tno"
 */
(function (root) {
  "use strict";
  var NAME = "idd_mxbui_crash", HANDLE = 0x7f00a00b;
  var cur = null, rerender = function () {};
  function send(s) { try { root.chrome.webview.postMessage(s); } catch (e) {} }
  function dialogs(st) {
    if (!cur || !root.MXBPopup || !st || !/^home\/main_menu$/i.test(st.page || "")) return [];
    var d = root.MXBPopup.build({ name: NAME, handle: HANDLE, title: "MX Bikes crashed last time",
      lines: ["MXB-UI or MXB TrackTalk took part in it (" + (cur.at || "?") + ").",
              "Send an anonymous crash report? It becomes a public issue on GitHub."],
      memo: { name: "mx_crash_what", text: "What is sent (anonymized):\n" + String(cur.readable || ""), rows: 10 },
      buttons: [{ name: "mx_crash_send", text: "Send" }, { name: "mx_crash_always", text: "Always send" }, { name: "mx_crash_no", text: "Don't send" }] });
    d.onAct = function (name) {
      var a = { mx_crash_send: "send", mx_crash_always: "always", mx_crash_no: "no" }[name];
      if (a) { send("crash\t" + a); cur = null; rerender(); }
      return true;
    };
    return [d];
  }
  function msg(m) { if (m.type !== "crash") return false; cur = m; rerender(); return true; }
  root.MXBCrash = { NAME: NAME, dialogs: dialogs, msg: msg, init: function (r) { rerender = r || rerender; } };
})(window);
