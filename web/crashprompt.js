/* MXB-UI - after a crash in which MXB-UI or MXB TrackTalk took part (src/crash.h): the question whether to send an anonymous crash
 * report (setting "Crash reports: Ask after a crash", Features page). A popup in the game's look (popup.js), in the main menu.
 *   plugin -> {"type":"crash","ask":true,"at":"mxbui_core.dll+0x1234","readable":"what is sent","hint":{"title","issue","installed"}}
 *   page -> "crash\tsend" | "crash\talways" | "crash\tno" | "crash\tok" (a hint only, nothing to send) | "crash\tget" (closes the question, opens the Runtime Fixes releases; a guide dialog follows)
 */
(function (root) {
  "use strict";
  var NAME = "idd_mxbui_crash", HANDLE = 0x7f00a00b;
  var cur = null, rerender = function () {};
  function send(s) { try { root.chrome.webview.postMessage(s); } catch (e) {} }
  // A crash that MXB Runtime Fixes fixes (src/crash.h kKnown): m.hint = { title, issue, installed } - the fixes are missing or that fix is switched off.
  // The hint sits UNDER the crash log; "Get here" closes the question, the plugin opens the releases page, and a short guide follows (guide).
  var guide = false;
  function hintText(h) {
    if (!h) return [];
    if (h.installed) return ["This error is known. The fix is in MXB Runtime Fixes but switched off:", "Settings > Plugins > MXB Runtime Fixes."];
    return ["This error is known and can be fixed with \"MXB Runtime Fixes\"."];
  }
  function guideDialog() {
    var d = root.MXBPopup.build({ name: NAME + "_guide", handle: HANDLE + 1, title: "Install MXB Runtime Fixes",
      lines: ["The download page is open in your browser.", "1. Download the latest release.", "2. Open the file and install it as the page explains.", "3. Close MX Bikes and start it again."],
      buttons: [{ name: "mx_crash_guide_ok", text: "OK" }] });
    d.onAct = function (name) { if (name === "mx_crash_guide_ok") { guide = false; rerender(); } return true; };
    return d;
  }
  function dialogs(st) {
    if (!root.MXBPopup || !st || !/^home\/main_menu$/i.test(st.page || "")) return [];
    if (guide) return [guideDialog()];
    if (!cur) return [];
    var h = cur.hint, ask = cur.ask !== false, get = h && !h.installed;
    var lines = ask ? ["MXB-UI or MXB TrackTalk took part in it (" + (cur.at || "?") + ").", "Send an anonymous crash report? It becomes a public issue on GitHub."]
                    : ["The game crashed last time (" + (cur.at || "?") + ")."];
    var buttons = ask ? [{ name: "mx_crash_send", text: "Send" }, { name: "mx_crash_always", text: "Always send" }, { name: "mx_crash_no", text: "Don't send" }] : [{ name: "mx_crash_ok", text: "OK" }];
    if (get) { if (ask) buttons.splice(1, 1); buttons.unshift({ name: "mx_crash_get", text: "Get here" }); }   // (a dialog has 3 buttons at most: with the download, "Always send" is left out)
    var o = { name: NAME, handle: HANDLE, title: "MX Bikes crashed last time", lines: lines, after: hintText(h), buttons: buttons };
    if (ask) o.memo = { name: "mx_crash_what", text: "What is sent (anonymized):\n" + String(cur.readable || ""), rows: 8 };
    var d = root.MXBPopup.build(o);
    d.onAct = function (name) {
      var a = { mx_crash_send: "send", mx_crash_always: "always", mx_crash_no: "no", mx_crash_ok: "ok", mx_crash_get: "get" }[name];
      if (a) { send("crash\t" + a); cur = null; if (a === "get") guide = true; rerender(); }
      return true;
    };
    return [d];
  }
  function msg(m) { if (m.type !== "crash") return false; cur = m; rerender(); return true; }
  root.MXBCrash = { NAME: NAME, dialogs: dialogs, msg: msg, init: function (r) { rerender = r || rerender; } };
})(window);
