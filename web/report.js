/*
 * "Report a problem": Alt+Shift+F everywhere, or the button on the settings page "Menus".
 * Built as the theme's popups (popup.js, the same modal logic and look as the game's message boxes and every own popup):
 *   "Report a problem"  where the player is (detected by the plugin), the kinds of problem as check boxes (one or more - the
 *                       game's check box, so the theme's / player's check box settings apply), What happened: input field,
 *                       Show what is sent / Send / Cancel (Esc / B = Cancel)
 *   "What is sent"      on top of it: the anonymized report as it leaves the PC (read-only box with its own scroll bar), Close
 * The plugin builds and sends the report (src/report.h); this page only shows the dialogs.
 * Plugin messages: {type:"report", open:true|false, where} | {type:"report", preview:"..."} | {type:"report", sent:bool, id, error}
 * To the plugin: "report\topen" | "report\tclose" | "report\tpreview\t<categories>\t<shot 0/1>\t<text>" | "report\tsend\t<categories>\t<shot 0/1>\t<text>"
 * (shot: the option "Send a screenshot of the game" - the plugin took the picture just before this window opened, {shot:true})
 * (categories: comma-separated, e.g. "input,menu").
 */
(function (root) {
  "use strict";
  var NAME = "idd_mxbui_report", HANDLE = 0x7f00a010, PNAME = "idd_mxbui_report_sent", PHANDLE = 0x7f00a011;   // own handles (0x7F00A0xx)
  var CATS = [
    ["display", "Display / graphics"], ["input", "Controls / gamepad"], ["sound", "Sound"],
    ["chat", "Chat"], ["players", "Player list / map"], ["menu", "Menus / settings"],
    ["crash", "Crash / freeze"], ["performance", "Slow / stutters"], ["other", "Something else"]
  ];
  var open = false, where = "", chosen = {}, text = "", busy = false, sent = false, status = "", preview = null, canShot = false, withShot = false;

  function post(m) { if (root.chrome && root.chrome.webview) root.chrome.webview.postMessage(m); else console.log("-> game:", m); }
  // Alt+Shift+F while the page has the keyboard (a text field): the plugin sees the key only while the game has it
  if (typeof document !== "undefined") document.addEventListener("keydown", function (e) {   // (node: editor build - no page)
    if (e.altKey && e.shiftKey && !e.ctrlKey && (e.key === "F" || e.key === "f" || e.keyCode === 70)) { e.preventDefault(); post("report\t" + (open ? "close" : "open")); }
  }, true);
  function redraw() { if (root.MXBGeneric && root.MXBGeneric.onChange) root.MXBGeneric.onChange(); }
  function clean(t) { return String(t || "").replace(/[\t\r]+/g, " ").replace(/\n{3,}/g, "\n\n").slice(0, 4000); }   // (line breaks stay)
  function cats() { return CATS.filter(function (c) { return chosen[c[0]]; }).map(function (c) { return c[0]; }).join(","); }
  function setItem(d, name, props) { d.items.forEach(function (it) { if (it.name === name) Object.assign(it, props); }); }

  // the dialogs for this render (app.js adds them to the page's own dialogs)
  function dialogs() {
    if (!open) return [];
    var d = root.MXBPopup.build({
      name: NAME, handle: HANDLE, title: "Report a problem", width: 760,
      text: ["Where: " + (where || "?"),
             status || "Names, Steam IDs, IP addresses and your Windows user are removed before sending. Reports are listed publicly without names - write nothing private."],
      checks: { heading: "What kind of problem? (one or more)", cols: 3, items: CATS.map(function (c) { return { name: "mx_rep_c_" + c[0], text: c[1], checked: !!chosen[c[0]] }; }) },
      inputs: [{ name: "mx_rep_text", heading: "What happened? (optional)", value: text, maxlen: 4000, rows: 4, newlines: true }],   // (Enter = new line)
      // the game as it was before this window opened (names on it stay - so off unless the player ticks it)
      options: [{ name: "mx_rep_shot", text: canShot ? "Send a screenshot of the game (as it was before this window - names on it stay visible)" : "Screenshot of the game: not available here",
                  checked: canShot && withShot, disabled: !canShot }],
      buttons: [{ name: "mx_rep_show", text: "Show what is sent" }, { name: "id_ok", text: sent ? "Sent" : "Send" }, { name: "id_cancel", text: sent ? "Close" : "Cancel" }]   // (sent: nothing to cancel any more)
    });
    var none = !cats();
    setItem(d, "mx_rep_show", { disabled: none || busy ? 1 : 0 });
    setItem(d, "id_ok", { disabled: none || busy || sent ? 1 : 0 });
    d.onAct = onAct;
    if (preview === null) return [d];
    d.blocked = 1;   // (the box on top has the input)
    var p = root.MXBPopup.build({
      name: PNAME, handle: PHANDLE, title: "What is sent", width: 1000,
      text: ["Exactly this leaves your PC - already anonymized."],
      memo: { name: "mx_rep_memo", text: preview, rows: 18 },
      buttons: [{ name: "id_close", text: "Close" }]
    });
    p.onAct = onAct;
    return [d, p];
  }
  function onAct(name, action, value) {
    var n = String(name || "").toLowerCase();
    if (n.indexOf("mx_rep_c_") === 0) {   // a check box: "set" with the new state (or a click: toggled)
      var k = n.slice(9);
      chosen[k] = action === "set" ? +value === 1 : !chosen[k];
      sent = false; status = ""; redraw(); return true;
    }
    if (n === "mx_rep_shot") { if (canShot) withShot = action === "set" ? +value === 1 : !withShot; sent = false; status = ""; redraw(); return true; }
    if (n === "mx_rep_text") { if (action !== "cancel") text = String(value == null ? "" : value).slice(0, 4000); return true; }   // (kept as typed; cleaned when sent)   // (typing: no redraw - the field keeps its focus)
    if (action !== "click" && action !== "select") return true;
    if (n === "mx_rep_show" && cats() && !busy) { busy = true; status = "Preparing ..."; redraw(); post("report\tpreview\t" + cats() + "\t" + (canShot && withShot ? 1 : 0) + "\t" + clean(text)); }
    else if (n === "id_ok" && cats() && !busy && !sent) { busy = true; status = "Sending ..."; redraw(); post("report\tsend\t" + cats() + "\t" + (canShot && withShot ? 1 : 0) + "\t" + clean(text)); }
    else if (n === "id_cancel") post("report\tclose");
    else if (n === "id_close") { preview = null; redraw(); }
    return true;
  }

  function msg(m) {
    if (m.open === true) { open = true; where = m.where || ""; chosen = {}; text = ""; busy = false; sent = false; status = ""; preview = null; canShot = !!m.shot; withShot = false; redraw(); return; }
    if (m.open === false) { open = false; preview = null; redraw(); return; }
    if (m.shot === true && m.open === undefined) { if (open) { canShot = true; redraw(); } return; }   // (the picture was finished after the window opened)
    if (m.preview !== undefined) { busy = false; status = ""; preview = String(m.preview); redraw(); return; }
    if (m.sent !== undefined) {
      busy = false; sent = !!m.sent;
      status = m.sent ? "Thank you - the report was sent" + (m.id ? " (" + m.id + ")" : "") + (m.noshot ? " - without the screenshot (the service took none)" : "") + "."
                      : "Could not send the report: " + (m.error || "unknown error") + ".";
      redraw();
    }
  }

  root.MXBReport = { msg: msg, dialogs: dialogs, isOpen: function () { return open; } };
  if (typeof module !== "undefined") module.exports = root.MXBReport;   // node: editor build (tools/own_dialogs.js - sample pages)
})(typeof window !== "undefined" ? window : globalThis);
