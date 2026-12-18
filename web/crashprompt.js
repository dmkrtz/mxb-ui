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
  var open = false;   // "View report details" opened
  function dialogs(st) {
    if (!root.MXBPopup || !st || !/^home\/main_menu$/i.test(st.page || "")) return [];
    if (guide) return [guideDialog()];
    if (!cur) return [];
    var h = cur.hint, ask = cur.ask !== false, get = h && !h.installed, off = h && h.installed;
    var bl = [{ title: "MX Bikes crashed during your last session" }];
    if (get) {
      bl.push({ sub: "A fix is available for this known crash." });
      bl.push({ button: { name: "mx_crash_get", text: "Download MXB Runtime Fixes" }, caption: "Opens github.com/dmkrtz/mxb-runtime-fixes/releases in your browser" });
    } else if (off) {
      bl.push({ sub: "A fix for this known crash is installed, but switched off." });
      bl.push({ small: "Enable it under Settings > Plugins > MXB Runtime Fixes." });
    } else bl.push({ sub: cur.ours === false ? "MXB-UI was not involved, but you can send the report so we can look into a fix." : "MXB-UI or MXB TrackTalk took part in the crash (" + (cur.at || "?") + ")." });
    if (ask) {
      bl.push({ sep: true });
      bl.push({ head: "Send an anonymous crash report?" });
      bl.push({ text: "Your report will be public on GitHub." });
      bl.push({ fold: { name: "mx_crash_fold", text: open ? "Hide report details" : "View report details", open: open },
                memo: { name: "mx_crash_what", text: "What is sent (anonymized):\n" + String(cur.readable || ""), rows: 8 } });
      bl.push({ bar: [{ name: "mx_crash_send", text: "Send report" }, { name: "mx_crash_no", text: "Continue without sending" }] });
    } else { bl.push({ sep: true }); bl.push({ bar: [{ name: "mx_crash_ok", text: "Continue" }] }); }
    var d = root.MXBPopup.blocks({ name: NAME, handle: HANDLE, blocks: bl });
    d.onAct = function (name) {
      if (name === "mx_crash_fold") { open = !open; rerender(); return true; }
      var a = { mx_crash_send: "send", mx_crash_no: "no", mx_crash_ok: "ok", mx_crash_get: "get" }[name];
      if (a) { send("crash\t" + a); cur = null; if (a === "get") guide = true; rerender(); }
      return true;
    };
    return [d];
  }
  function msg(m) { if (m.type !== "crash") return false; cur = m; rerender(); return true; }
  root.MXBCrash = { NAME: NAME, dialogs: dialogs, msg: msg, init: function (r) { rerender = r || rerender; } };
})(window);
