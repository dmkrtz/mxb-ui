/* MXB-UI - after a crash in which MXB-UI or MXB TrackTalk took part (src/crash.h): the question whether to send an anonymous crash
 * report (setting "Crash reports: Ask after a crash", Features page). A popup in the game's look (popup.js), in the main menu.
 *   plugin -> {"type":"crash","ask":true,"at":"mxbui_core.dll+0x1234","readable":"what is sent","hint":{"title","issue","installed"}}
 *   page -> "crash\tsend" | "crash\talways" | "crash\tno" | "crash\tok" (a hint only, nothing to send) | "crash\tdownload" (opens the Runtime Fixes releases)
 */
(function (root) {
  "use strict";
  var NAME = "idd_mxbui_crash", HANDLE = 0x7f00a00b;
  var cur = null, rerender = function () {};
  function send(s) { try { root.chrome.webview.postMessage(s); } catch (e) {} }
  // A crash that MXB Runtime Fixes fixes (src/crash.h kKnown): m.hint = { title, issue, installed } - the fixes are missing or that fix is switched off
  function hintLines(h) {
    if (!h) return [];
    if (h.installed) return ["This pattern is known: " + h.title + " (MXB-UI issue " + h.issue + ").",
                             "mxb-runtime-fixes is installed, but that fix is switched off (Settings > Plugins > MXB Runtime Fixes)."];
    return ["This pattern is known, mxb-runtime-fixes could fix it (Download here).",
            "Crash: " + h.title + " (MXB-UI issue " + h.issue + ")."];
  }
  function dialogs(st) {
    if (!cur || !root.MXBPopup || !st || !/^home\/main_menu$/i.test(st.page || "")) return [];
    var h = cur.hint, ask = cur.ask !== false, dl = h && !h.installed;
    var lines = ask ? ["MXB-UI or MXB TrackTalk took part in it (" + (cur.at || "?") + ")."] : ["The crash was at " + (cur.at || "?") + "."];
    lines = lines.concat(hintLines(h));
    if (ask) lines.push("Send an anonymous crash report? It becomes a public issue on GitHub.");
    var buttons = ask ? [{ name: "mx_crash_send", text: "Send" }, { name: "mx_crash_always", text: "Always send" }, { name: "mx_crash_no", text: "Don't send" }] : [{ name: "mx_crash_ok", text: "OK" }];
    if (dl) { if (ask) buttons.splice(1, 1); buttons.unshift({ name: "mx_crash_download", text: "Download here" }); }   // (a dialog has 3 buttons at most: with the download, "Always send" is left out)
    var o = { name: NAME, handle: HANDLE, title: "MX Bikes crashed last time", lines: lines, buttons: buttons };
    if (ask) o.memo = { name: "mx_crash_what", text: "What is sent (anonymized):\n" + String(cur.readable || ""), rows: h ? 8 : 10 };
    var d = root.MXBPopup.build(o);
    d.onAct = function (name) {
      if (name === "mx_crash_download") { send("crash\tdownload"); return true; }   // (the dialog stays: the question is still open)
      var a = { mx_crash_send: "send", mx_crash_always: "always", mx_crash_no: "no", mx_crash_ok: "ok" }[name];
      if (a) { send("crash\t" + a); cur = null; rerender(); }
      return true;
    };
    return [d];
  }
  function msg(m) { if (m.type !== "crash") return false; cur = m; rerender(); return true; }
  root.MXBCrash = { NAME: NAME, dialogs: dialogs, msg: msg, init: function (r) { rerender = r || rerender; } };
})(window);
