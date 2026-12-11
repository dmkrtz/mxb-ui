/* Controller button icons for hints on our own pages (quick chat, on-screen keyboard, ...): Xbox or PlayStation (Kenney "Input Prompts", CC0)
 * (Settings > Menus > Controller > Button icons; kept in localStorage like the on-screen keyboard settings).
 *   MXBPad.icon("a")   HTML of a button icon: a b x y lb rb lt rt view menu dpad up down left right
 *   MXBPad.word("a")   its name as plain text ("A" / "Cross") - for texts drawn in the game's font
 *   MXBPad.set("auto" | "xbox" | "ps"), MXBPad.mode() (the setting), MXBPad.get() (the icons in use: "xbox" | "ps")
 *   Auto (default): the kind of the pad used last, reported by the plugin ({"type":"padkind","kind":"ps"}: a Sony pad, also behind
 *   Steam Input / DS4Windows) - MXBPad.detected(kind)
 *   MXBPad.input("pad" | "kbd" | "mouse") / MXBPad.lastInput(): what the player used last - hints show the matching prompts
 *   MXBPad.key("Esc") HTML of a keyboard key cap; MXBPad.hint("back") the prompt for an action on the device in use
 * CSS hooks: .pad-ic .pad-xbox / .pad-ps .pad-<name>
 */
(function (root) {
  "use strict";
  var KEY = "mxbui.pad.icons";
  var XB = { a: "A", b: "B", x: "X", y: "Y", lb: "LB", rb: "RB", lt: "LT", rt: "RT", view: "View", menu: "Menu" };
  var PS = { a: "✕", b: "○", x: "□", y: "△", lb: "L1", rb: "R1", lt: "L2", rt: "R2", view: "Create", menu: "Options" };
  var PS4 = { view: "Share" };   // DualShock 4: Share / Options (own icons pad/ps4/); everything else like the PS5
  var PSWORD = { a: "Cross", b: "Circle", x: "Square", y: "Triangle" };
  var detectedKind = "xbox", lastIn = "mouse";
  // kinds: "xbox", "ps" (PS5 DualSense), "ps4" (DualShock 4)
  function valid(v) { return v === "ps" || v === "ps4" || v === "xbox"; }
  function mode() { try { var v = localStorage.getItem(KEY); return valid(v) ? v : "auto"; } catch (e) { return "auto"; } }
  function get() { var m = mode(); return m === "auto" ? detectedKind : m; }
  function set(v) { try { localStorage.setItem(KEY, valid(v) ? v : "auto"); } catch (e) {} document.documentElement.dataset.padIcons = get(); }
  function detected(k) {
    k = valid(k) ? k : "xbox";
    if (k === detectedKind) return;
    detectedKind = k; document.documentElement.dataset.padIcons = get();
    if (mode() === "auto") document.dispatchEvent(new CustomEvent("mxb-padkind"));   // (hints redraw with the new icons)
  }
  function input(k) {
    if (k === lastIn) return;
    lastIn = k; document.documentElement.dataset.input = k;
    document.dispatchEvent(new CustomEvent("mxb-input"));
  }
  // a keyboard key cap (CSS .pad-key, theme variables --key-back / --key-text / --key-border)
  // Kenney "Input Prompts" keyboard keys (CC0, pad/key/<name>.svg) where there is one, otherwise a drawn key cap
  var KEYIMG = { "Esc": "esc", "Enter": "enter", "Tab": "tab", "PgUp": "pgup", "PgDn": "pgdn", "X": "x", "↑": "up", "↓": "down", "←": "left", "→": "right" };
  function key(t) {
    if (t === "↑↓") return key("↑") + key("↓");   // up / down: two single keys (not the arrow cluster)
    if (KEYIMG[t]) return '<img class="pad-ic pad-img pad-keyimg pad-mono" alt="' + t + '" src="pad/key/' + KEYIMG[t] + '.svg">';
    return '<kbd class="pad-ic pad-key">' + String(t).replace(/[&<>"]/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]; }) + "</kbd>"; }
  // the prompt of an action for the device in use: pad -> its button, otherwise the key
  var KEYS = { back: "Esc", ok: "Enter", select: "\u2191\u2193", tabprev: "PgUp", tabnext: "PgDn", close: "Esc", menu: "Enter" };
  var PADS = { back: "b", ok: "a", select: "dpad", tabprev: "lb", tabnext: "rb", close: "b", menu: "menu" };
  function hint(action) { return lastIn === "pad" ? icon(PADS[action] || action) : key(KEYS[action] || action); }
  // the icons: "Input Prompts" by Kenney (www.kenney.nl, CC0 - pad/LICENSE-kenney-input-prompts.txt): pad/xbox|ps/<name>.svg
  // white (one-colour) icons: on light surfaces they get a dark tone or an outline (CSS .pad-mono) - the face buttons are coloured
  var MONO = { guide: 1, dpad: 1, up: 1, down: 1, left: 1, right: 1, lb: 1, rb: 1, lt: 1, rt: 1, view: 1, menu: 1 };
  var NAMES = { guide: 1, a: 1, b: 1, x: 1, y: 1, lb: 1, rb: 1, lt: 1, rt: 1, view: 1, menu: 1, dpad: 1, up: 1, down: 1, left: 1, right: 1 };
  function icon(name) {
    name = name || "dpad";
    if (!NAMES[name]) return '<span class="pad-ic">' + name + "</span>";
    var kind = get(), dir = kind === "ps4" ? (name === "view" || name === "menu" ? "ps4" : "ps") : kind;   // (guide: pad/xbox / pad/ps)   // (PS4: only Share / Options differ)
    return '<img class="pad-ic pad-img pad-' + name + (MONO[name] ? " pad-mono" : "") + '" alt="" src="pad/' + dir + "/" + name + '.svg">';
  }
  // Controller prompts on the menus while the gamepad is used (nav.js): B on the page's back / cancel button (B = back), Start on its main
  // button (Start = the page's main action, nav.js start()), LB / RB beside the tab bar. CSS hooks: .pad-prompt(.pp-btn .pp-tab-l .pp-tab-r)
  var INFO = ["id_serverinfo"];   // (Y / Triangle: the selected server's info - owner 2026-12-08)
  var BACK = ["id_back", "id_cancel", "id_no", "id_close"], MAIN = ["id_done", "id_start", "id_continue", "id_ok", "id_yes", "id_totrack", "id_join"];
  // A dialog on top (a modal of the game or our own - .pop-mode): only ITS buttons count, by their meaning - positive (Yes / OK / Join ...)
  // = A (Cross), negative (No / Cancel / Close / Back) = B (Circle). Before, the page's Back under the modal got the B and Yes got Start
  // (owner 2026-12-08: Missing Bikes "Close", Delete Replay "No", Keep Resolution "Yes").
  // (owner 2026-12-08: Yes = A, No / Cancel / Close = B; OK / Join / Continue stay on Start like on the pages)
  var POS = ["id_yes"], OKS = ["id_ok", "id_join", "id_continue", "id_start", "id_done", "id_save"], NEG = ["id_no", "id_cancel", "id_close", "id_back"];
  function modal() {
    var tops = Array.prototype.filter.call(document.querySelectorAll("#generic .g-dlg.pop-mode, #generic .g-dlg.own-modal"), function (d) { return d.offsetParent || getComputedStyle(d).position === "fixed"; });
    var d = tops[tops.length - 1]; if (!d) return null;
    // "Press a key / button" (assign a control): the game takes EVERY input as the new binding - only Esc and the Xbox / PS button
    // cancel it (the plugin clicks Cancel for the guide button). Its Cancel shows those, never B (owner 2026-12-08)
    var wait = /^idd_wait_control$/i.test(d.dataset.name || "");
    var bs = Array.prototype.filter.call(d.querySelectorAll(".g-item.w-button"), function (e) { return e.offsetParent && !e.disabled && !e.classList.contains("disabled"); });
    var pick = function (names) { for (var i = 0; i < names.length; i++) { var b = bs.filter(function (e) { return (e.dataset.item || "").toLowerCase() === names[i]; })[0]; if (b) return b; } return null; };
    return wait ? { dlg: d, wait: true, pos: null, ok: null, neg: pick(NEG) } : { dlg: d, pos: pick(POS), ok: pick(OKS), neg: pick(NEG) };
  }
  // on: "pad" (controller buttons), "kbd" (keys: Esc on back / cancel, PgUp / PgDn at the tabs) or false
  // UI editor: show the prompts of a device although nobody navigates ("mouse" = none) - MXBPad.preview("xbox" | "ps" | "ps4" | "kbd" | "mouse" | null)
  var forced = null;
  function preview(dev) {
    forced = dev || null;
    if (dev && dev !== "mouse" && dev !== "kbd") { detectedKind = dev; document.documentElement.dataset.padIcons = get(); }
    input(dev === "kbd" ? "kbd" : dev && dev !== "mouse" ? "pad" : "mouse");
    document.dispatchEvent(new CustomEvent("mxb-padkind"));
    prompts(false);
  }
  function prompts(on) {
    if (forced) on = forced === "mouse" ? false : forced === "kbd" ? "kbd" : "pad";
    Array.prototype.forEach.call(document.querySelectorAll(".pad-prompt"), function (e) { e.remove(); });
    document.body.classList.toggle("pad-prompts", !!on);
    if (!on) return;
    var kbd = on === "kbd";
    var usable = function (e) { return e.offsetParent && !e.disabled && !e.classList.contains("disabled") && getComputedStyle(e).visibility !== "hidden"; };
    var buttons = Array.prototype.filter.call(document.querySelectorAll("#generic .g-dlg .g-item.w-button"), usable);
    var find = function (names) { for (var i = 0; i < names.length; i++) { var b = buttons.filter(function (e) { return (e.dataset.item || "").toLowerCase() === names[i]; }); if (b.length) return b[b.length - 1]; } return null; };
    var put = function (host, html, cls) { if (!host) return null; var s = document.createElement("span"); s.className = "pad-prompt " + cls; s.innerHTML = html; host.appendChild(s); return s; };
    // on a button: right beside its text, on the side towards the button's middle (left-aligned "Back" -> after it, right-aligned -> before it)
    var onButton = function (b, name) { var s = put(b, icon(name), "pp-btn"); if (s) onButtonPlace(b, s); };
    var onButtonPlace = function (b, s) {
      var br = b.getBoundingClientRect(), txt = null;
      Array.prototype.forEach.call(b.querySelectorAll("*"), function (n) { if (!txt && n !== s && !s.contains(n) && !n.childElementCount && /\S/.test(n.textContent)) txt = n; });
      var tr = txt ? txt.getBoundingClientRect() : null, gap = br.height * 0.15, w = s.getBoundingClientRect().width;
      if (tr && tr.left - br.left < br.right - tr.right) s.style.left = (tr.right - br.left + gap) + "px";   // text on the left: after it
      else if (tr) s.style.left = Math.max(0, tr.left - br.left - gap - w) + "px";                        // text on the right / centre: before it
    };
    var md = modal();
    if (md && md.wait) { if (md.neg) { var sw = put(md.neg, kbd ? key("Esc") : icon("guide"), "pp-btn"); if (sw) onButtonPlace(md.neg, sw); } return; }
    if (md) {   // a dialog on top: its own positive / negative buttons (keyboard: Enter / Esc)
      if (md.pos) { var sp = put(md.pos, kbd ? key("Enter") : icon("a"), "pp-btn"); if (sp) onButtonPlace(md.pos, sp); }
      else if (md.ok && !kbd) { var so = put(md.ok, icon("menu"), "pp-btn"); if (so) onButtonPlace(md.ok, so); }
      if (md.neg && md.neg !== md.pos) { var sn = put(md.neg, kbd ? key("Esc") : icon("b"), "pp-btn"); if (sn) onButtonPlace(md.neg, sn); }
      return;
    }
    var back = find(BACK), main = find(MAIN);
    if (kbd) { var kb = put(back, key("Esc"), "pp-btn"); if (kb) { onButtonPlace(back, kb); } }
    else {
      onButton(back, "b");
      if (main && main !== back) onButton(main, "menu");
      var info = find(INFO); if (info) onButton(info, "y");   // server browser: Y / Triangle = Info (nav.js)
    }
    var tabs = Array.prototype.filter.call(document.querySelectorAll("#generic .g-item.w-tab"), usable);
    if (tabs.length > 1) {
      var r0 = tabs.map(function (t) { return t.getBoundingClientRect(); });
      var lefts = r0.map(function (r) { return r.left; }), tops = r0.map(function (r) { return r.top; });
      var vertical = Math.max.apply(null, lefts) - Math.min.apply(null, lefts) < 8 && Math.max.apply(null, tops) - Math.min.apply(null, tops) > 8;
      var prev = kbd ? key("PgUp") : icon("lb"), next = kbd ? key("PgDn") : icon("rb");
      var inside = function (t, html) { var s = put(t, html, "pp-btn"); if (s) onButtonPlace(t, s); };   // inside a tab, beside its text
      if (vertical) {   // a tab column (Settings, multiplayer pit ...): LB / PgUp in the first tab, RB / PgDn in the last one - not above / below
        tabs.sort(function (a, b) { return a.getBoundingClientRect().top - b.getBoundingClientRect().top; });   // (other items sit there, owner 2026-12-08)
        inside(tabs[0], prev); inside(tabs[tabs.length - 1], next);
      } else {          // a tab row: LB / RB together beside the last tab (the first one often starts at the screen edge)
        tabs.sort(function (a, b) { var ra = a.getBoundingClientRect(), rb = b.getBoundingClientRect(); return (ra.left - rb.left) || (ra.top - rb.top); });
        var stageR = (document.getElementById("stage") || document.body).getBoundingClientRect().right;
        var last = tabs[tabs.length - 1], lr = last.getBoundingClientRect();
        if (stageR - lr.right > lr.height * 2.6) put(last, prev + next, "pp-tab-r");
        else {   // the row fills the width (no room beside it): LB inside the first tab, RB inside the last - beside their texts, like on buttons
          inside(tabs[0], prev); inside(last, next);
        }
      }
    }
  }
  function word(name) { var k = get(); return k === "ps4" ? (PSWORD[name] || PS4[name] || PS[name] || name) : k === "ps" ? (PSWORD[name] || PS[name] || name) : (XB[name] || name); }
  document.documentElement.dataset.padIcons = get();
  root.MXBPad = { icon: icon, word: word, get: get, set: set, mode: mode, detected: detected, input: input, lastInput: function () { return lastIn; },
    key: key, hint: hint, prompts: prompts, preview: preview, modal: modal };
})(typeof window !== "undefined" ? window : globalThis);
