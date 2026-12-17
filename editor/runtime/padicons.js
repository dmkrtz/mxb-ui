/* Controller button icons for hints on our own pages (quick chat, on-screen keyboard, ...): Xbox or PlayStation (Kenney "Input Prompts", CC0)
 * (Settings > Interface > Controller > Button icons; kept in localStorage like the on-screen keyboard settings).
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
    if (t === "←→") return key("←") + key("→");   // left / right: the same (the TAB view's voice range)
    if (KEYIMG[t]) return '<img class="pad-ic pad-img pad-keyimg pad-mono" alt="' + t + '" src="pad/key/' + KEYIMG[t] + '.svg">';
    return '<kbd class="pad-ic pad-key">' + String(t).replace(/[&<>"]/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]; }) + "</kbd>"; }
  // ---- the game's binding texts (Options > Input, plugin key items) as icons: "XInput R Trigger", "DS4 Cross", "S W", "LCtrl", ", ."
  // names: controllers\xinput.cfg / dualshock4.cfg of the game; keyboard: the game's key names. Unknown -> "" (the text stays)
  var XI = { "a": "a", "b": "b", "x": "x", "y": "y", "l bumper": "lb", "r bumper": "rb", "l trigger": "lt", "r trigger": "rt", "start": "menu", "back": "view",
    "l stick button": "stick_l_press", "r stick button": "stick_r_press" };
  var DS = { "cross": "a", "circle": "b", "square": "x", "triangle": "y", "l1": "lb", "r1": "rb", "l2": "lt", "r2": "rt", "share": "view", "options": "menu",
    "l3": "stick_l_press", "r3": "stick_r_press" };
  // raw names of a controller without a profile: xinput.cfg (axis / slider / button numbers), dualshock4.cfg (x / y / z / rz / rx / ry)
  var GX = { axis1: "l stick x", axis2: "l stick y", axis3: "r stick x", axis4: "r stick y", slider1: "l trigger", slider2: "r trigger",
    button1: "start", button2: "back", button3: "l stick button", button4: "r stick button", button5: "l bumper", button6: "r bumper",
    button7: "a", button8: "b", button9: "x", button10: "y" };
  var GD = { x: "l stick x", y: "l stick y", z: "r stick x", rz: "r stick y", rx: "l2", ry: "r2", button1: "square", button2: "cross",
    button3: "circle", button4: "triangle", button5: "l1", button6: "r1", button7: "l2", button8: "r2", button9: "share", button10: "options",
    button11: "l3", button12: "r3" };
  var POV = { n: "up", e: "right", s: "down", w: "left", up: "up", right: "right", down: "down", left: "left" };
  var KB = { lctrl: "ctrl", rctrl: "ctrl", ctrl: "ctrl", lshift: "shift", rshift: "shift", shift: "shift", lalt: "alt", ralt: "alt", alt: "alt", space: "space",
    enter: "enter", escape: "esc", esc: "esc", tab: "tab", up: "up", down: "down", left: "left", right: "right", home: "home", end: "end", ins: "insert",
    del: "delete", caps: "capslock", backspace: "backspace", pgup: "pgup", pgdn: "pgdn", ",": "comma", ".": "period", "-": "minus", "+": "plus", "=": "equals",
    ";": "semicolon", "'": "apostrophe", "/": "slash_forward", "\\": "slash_back", "[": "bracket_open", "]": "bracket_close", "`": "tilde", "*": "asterisk" };
  // a key of a binding in the colour of the binding's text: the Kenney key (one white path, the letter cut out) as a
  // mask over var(--text) - grey like the game's binding text, the theme's hover colour, light on dark themes
  function keyImg(n) { return '<span class="pad-ic pk-key" style="--k:url(pad/key/' + n + '.svg)"></span>'; }
  // a controller input of a binding the same way (the controller icons kept their colours on hover - they take the
  // binding's text colour now, like the keys; the Kenney icons are one shape with the label cut out, so they work as a mask)
  // a D-pad direction: the whole pad faint, the pressed arm in the text colour (the Kenney direction icons are the pad plus a red
  // arm - as a one-colour mask the whole pad looked pressed); pad/<kind>/arm_<dir>.svg = only that arm
  var ARM = { up: 1, down: 1, left: 1, right: 1 };
  function padImg(n, dir) {
    if (ARM[n]) return '<span class="pk-dirw"><span class="pk-key pk-pad pk-faint" style="--k:url(pad/' + dir + '/dpad.svg)"></span>' +
      '<span class="pk-key pk-pad" style="--k:url(pad/' + dir + '/arm_' + n + '.svg)"></span></span>';
    return '<span class="pad-ic pk-key pk-pad" style="--k:url(pad/' + dir + '/' + n + '.svg)"></span>';
  }
  // a stick axis with the game's direction mark: the stick pushed each way, in the binding's order ("XInput L Stick X ><"
  // showed nothing, and "<>" / "><" must be visible) - X: < = left, > = right; Y: < = down (back), > = up (front)
  //   "<>" full axis, "><" the full axis reversed, "<" / ">" one half
  function stickAxis(s, axis, mark, dir) {
    var d = axis === "x" ? { "<": "left", ">": "right" } : { "<": "down", ">": "up" };
    if (!mark) return padImg("stick_" + s + (axis === "x" ? "_h" : "_v"), dir);
    return mark.split("").map(function (c) { return padImg("stick_" + s + "_" + d[c], dir); }).join("");
  }
  function binding(text) {
    var t = String(text || "").trim(); if (!t) return "";
    var m = /^(XInput|DS4|Dualshock 4)(?: \d)? (.+)$/i.exec(t);
    if (m) {   // a controller: "<pad> <input> [<> | < | >]"
      var ps = !/^xinput/i.test(m[1]), rest = m[2].trim().toLowerCase(), dir = "";
      var d = /\s*(<>|><|<|>)$/.exec(rest); if (d) { dir = d[1]; rest = rest.slice(0, d.index).trim(); }
      var pd = ps ? "ps" : "xbox";
      var st = /^([lr]) stick ([xy])$/.exec(rest);
      if (st) return stickAxis(st[1], st[2], dir, pd);
      // the D-pad: one direction ("D-Pad Left"), an axis of two in the binding's order ("D-Pad Down-Up": first asked, then the
      // other - like the sticks) or none (the whole pad); directions as words or compass letters, also with "/", spaces or a mark
      var pv = /^(?:d-?pad|pov\d*)(?:\s+(.+))?$/.exec(rest);
      if (pv) {
        var ds = (pv[1] || "").split(/[-\/\s]+/).filter(Boolean).map(function (w) { return POV[w]; });
        if (ds.length && ds.every(Boolean)) return ds.map(function (n) { return padImg(n, pd); }).join("");
        return padImg("dpad", pd);
      }
      var b = ps ? (DS[rest] || XI[rest]) : (XI[rest] || DS[rest]);
      return b ? padImg(b, ps && (b === "view" || b === "menu") ? "ps4" : pd) : "";   // (DualShock 4: its own Share / Options)
    }
    // a controller the game has no profile for ("--------"): raw DirectInput names "C<n> Axis1 <>", "C0 Slider2", "C0 Button6"
    // (or "C0 X" / "C0 Rz" like a DualShock 4) - mapped like the game's xinput.cfg / dualshock4.cfg, drawn for the pad in use
    var g = /^C\d+ (.+)$/i.exec(t);
    if (g) {
      var r = g[1].trim(), gm = /\s*(<>|><|<|>)$/.exec(r), mk = "";
      if (gm) { mk = gm[1]; r = r.slice(0, gm.index).trim(); }
      var gps = /^ps/.test(get()), pre = gps ? "DS4 " : "XInput ";
      // the hat / POV: "C0 POV1 N", "C0 POV1 S-N" (two directions in the binding's order, like "D-Pad Down-Up")
      var gpv = /^(?:pov|hat)\s*\d*\s*(.*)$/i.exec(r);
      if (gpv) return binding(pre + "D-Pad" + (gpv[1].trim() ? " " + gpv[1].trim().toLowerCase() : ""));
      r = r.toLowerCase().replace(/\s+/g, "");
      var nm = (GD[r] && (!GX[r] || gps)) ? GD[r] : GX[r];
      return nm ? binding(pre + nm + (mk ? " " + mk : "")) : "";
    }
    // the keyboard: one or more keys ("S W", "L O", ", .")
    var out = "", ok = true;
    t.replace(/\b(ctrl|shift|alt)\+(?=\S)/gi, "$1 ").split(/\s+/).forEach(function (k) {   // ("Ctrl+M": the modifier and the key)
      var l = k.toLowerCase(), n = "";
      if (/^[a-z0-9]$/.test(l)) n = l; else if (/^f([1-9]|1[0-2])$/.test(l)) n = l; else if (KB[l]) n = KB[l];
      if (n) out += keyImg(n); else ok = false;
    });
    return ok ? out : "";
  }
  // after each render (app.js): the binding buttons of the game's Options > Input pages show the icons (the text stays as the tooltip)
  var decorated = [];   // (elements with an icon from the last pass - a page that went away must not keep them: MXB-UI keeps its dialog elements)
  function decorateInputs(dialogs) {
    var now = [];
    (dialogs || []).forEach(function (dlg) {
      if (!/^idd_input\d?_options$/i.test(dlg.name || "")) return;
      var root = document.querySelector('#generic .g-dlg[data-name="' + dlg.name + '" i]'); if (!root) return;
      // the bindings start where the furthest dropdown of their column starts ("Rider Lean Tracking" on Input) - one line for icons,
      // texts and the dropdowns (themes with --binding-align: left use --bind-indent, theme.css)
      var pulls = (dlg.items || []).filter(function (p) { return p.type === 9 && !p.hidden && p.rect; });
      (dlg.items || []).forEach(function (it) {
        if (it.type !== 1 || !it.text || it.hidden) return;
        var el = root.querySelector('.g-item[data-item="' + it.name + '" i]'); if (!el) return;
        if (it.align === 2 && it.rect) {
          var r = it.rect, w = r[1] - r[0], x = r[0];
          pulls.forEach(function (p) { if (p.rect[0] > x && p.rect[0] < r[0] + w * 0.5) x = p.rect[0]; });
          var ind = String(Math.round((x - r[0]) * 1600));   // (template px: the theme multiplies with --u)
          if (el.style.getPropertyValue("--bind-indent") !== ind) el.style.setProperty("--bind-indent", ind);
        }
        var h = binding(it.text); put(el, h, it.text); if (h) now.push(el);
      });
    });
    decorated.forEach(function (el) { if (now.indexOf(el) < 0) put(el, "", ""); });
    // (MXB-UI keeps a page's dialog element when another page shows: icons there go too, found by the DOM, not only by the last pass)
    Array.prototype.forEach.call(document.querySelectorAll("#generic .g-dlg .pk-ic"), function (s) { var it = s.parentNode, d = s.closest(".g-dlg"); if (it && d && /^idd_input\d?_options$/i.test(d.dataset.name || "") && now.indexOf(it) < 0) put(it, "", ""); });
    decorated = now;
  }
  function put(el, html, tip) {   // (also plugins.js: key items)
    var s = el.querySelector(":scope > .pk-ic");
    if (!html) { if (s) s.remove(); el.classList.remove("pk-has"); return; }
    if (!s) { s = document.createElement("span"); s.className = "pk-ic"; el.appendChild(s); }
    if (s._h !== html) { s.innerHTML = html; s._h = html; }
    el.classList.add("pk-has");   // (no title: the browser's own tooltip box appeared at the mouse - MXB-UI has its own tooltips)
  }
  // the prompt of an action for the device in use: pad -> its button, otherwise the key
  var KEYS = { back: "Esc", ok: "Enter", select: "\u2191\u2193", tabprev: "PgUp", tabnext: "PgDn", close: "Esc", menu: "Enter" };
  var PADS = { back: "b", ok: "a", select: "dpad", tabprev: "lb", tabnext: "rb", close: "b", menu: "menu" };
  function hint(action) { return lastIn === "pad" ? icon(PADS[action] || action) : key(KEYS[action] || action); }
  // the icons: "Input Prompts" by Kenney (www.kenney.nl, CC0 - pad/LICENSE-kenney-input-prompts.txt): pad/xbox|ps/<name>.svg
  // white (one-colour) icons: on light surfaces they get a dark tone or an outline (CSS .pad-mono) - the face buttons are coloured
  var MONO = { guide: 1, dpad: 1, up: 1, down: 1, left: 1, right: 1, lb: 1, rb: 1, lt: 1, rt: 1, view: 1, menu: 1 };
  var NAMES = { guide: 1, a: 1, b: 1, x: 1, y: 1, lb: 1, rb: 1, lt: 1, rt: 1, view: 1, menu: 1, dpad: 1, up: 1, down: 1, left: 1, right: 1 };
  // sticks (Kenney 1.5A, pad/xbox|ps/stick_<l|r>[_h|_v|_left|_right|_up|_down|_press].svg) - the game's Options > Input bindings
  ["l", "r"].forEach(function (s) { ["", "_h", "_v", "_left", "_right", "_up", "_down", "_press"].forEach(function (v) { NAMES["stick_" + s + v] = 1; MONO["stick_" + s + v] = 1; }); });
  function icon(name, force) {   // force: "xbox" | "ps" - a binding that names its pad (the game's "XInput ..." / "DS4 ...")
    name = name || "dpad";
    if (!NAMES[name]) return '<span class="pad-ic">' + name + "</span>";
    var kind = force || get(), dir = kind === "ps4" ? (name === "view" || name === "menu" ? "ps4" : "ps") : kind;   // (guide: pad/xbox / pad/ps)   // (PS4: only Share / Options differ)
    return '<img class="pad-ic pad-img pad-' + name + (MONO[name] ? " pad-mono" : "") + '" alt="" src="pad/' + dir + "/" + name + '.svg">';
  }
  // Controller prompts on the menus while the gamepad is used (nav.js): B on the page's back / cancel button (B = back), Start on its main
  // button (Start = the page's main action, nav.js start()), LB / RB beside the tab bar. CSS hooks: .pad-prompt(.pp-btn .pp-tab-l .pp-tab-r)
  var INFO = ["id_serverinfo"];   // (X / Square: the selected server's info)
  var BACK = ["id_back", "id_cancel", "id_no", "id_close"], MAIN = ["id_done", "id_start", "id_continue", "id_ok", "id_yes", "id_totrack", "id_join"];
  // A dialog on top (a modal of the game or our own - .pop-mode): only ITS buttons count, by their meaning - positive (Yes / OK / Join ...)
  // = A (Cross), negative (No / Cancel / Close / Back) = B (Circle). Before, the page's Back under the modal got the B and Yes got Start
  // (Missing Bikes "Close", Delete Replay "No", Keep Resolution "Yes").
  // (Yes = A, No / Cancel / Close = B; OK / Join / Continue stay on Start like on the pages)
  var POS = ["id_yes"], OKS = ["id_ok", "id_join", "id_continue", "id_start", "id_done", "id_save"], NEG = ["id_no", "id_cancel", "id_close", "id_back", "mx_sq_back"];
  var EXITQ = /^(exit_confirm|idd_raceexit)$/i;
  function modal() {
    var tops = Array.prototype.filter.call(document.querySelectorAll("#generic .g-dlg.pop-mode, #generic .g-dlg.mx-popdlg, #generic .g-dlg.own-modal"), function (d) { return d.offsetParent || getComputedStyle(d).position === "fixed"; });
    var d = tops[tops.length - 1];
    // the exit questions ("Exit MX Bikes?", "Exit from Race?") always count as one, also when the theme draws them in the game's
    // layout: A = Yes, B = No - Start must not answer them (it showed on Yes there)
    if (!d) d = Array.prototype.filter.call(document.querySelectorAll("#generic .g-dlg"), function (e) { return EXITQ.test(e.dataset.name || "") && e.offsetParent; }).pop();
    if (!d) return null;
    // "Press a key / button" (assign a control): the game takes EVERY input as the new binding - only Esc and Select + Options (held together)
    // cancel it (the plugin clicks Cancel for that). Its Cancel shows those, never B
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
      // the button's label: since 1.0.69 the game font is drawn as a picture (a mask, no text in the HTML) - so its .lbl element itself,
      // else (vector font / own content) the first element with text (the prompt stood at the button's left edge, over "Yes")
      var lb = b.querySelector(".lbl"); if (lb && !s.contains(lb) && lb.getBoundingClientRect().width > 1) txt = lb;
      if (!txt) Array.prototype.forEach.call(b.querySelectorAll("*"), function (n) { if (!txt && n !== s && !s.contains(n) && !n.childElementCount && /\S/.test(n.textContent)) txt = n; });
      if (txt) s.style.color = getComputedStyle(txt).color;   // (the "+" of a combination takes the label's colour)
      var tr = txt ? txt.getBoundingClientRect() : null, gap = br.height * 0.15, w = s.getBoundingClientRect().width;
      if (tr && tr.left - br.left < br.right - tr.right) s.style.left = (tr.right - br.left + gap) + "px";   // text on the left: after it
      else if (tr) s.style.left = Math.max(0, tr.left - br.left - gap - w) + "px";                        // text on the right / centre: before it
    };
    var md = modal();
    if (md && md.wait) { if (md.neg) { var sw = put(md.neg, kbd ? key("Esc") : icon("view") + '<span class="pp-plus"></span>' + icon("menu"), "pp-btn pp-combo")   /* Select + Options held together */; if (sw) onButtonPlace(md.neg, sw); } return; }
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
      var info = find(INFO); if (info) onButton(info, "x");   // server browser: X / Square = Info, Y / Triangle = the name filter (nav.js)
      var nf = Array.prototype.filter.call(document.querySelectorAll('#generic .g-dlg .g-item.w-edit[data-item="ID_FILTER" i]'), usable)[0]; if (nf) { var sy = put(nf, icon("y"), "pp-btn"); if (sy) { var nr = nf.getBoundingClientRect(), ny = sy.getBoundingClientRect().width; sy.style.left = Math.max(0, nr.width - ny - nr.height * 0.2) + "px"; } }   // (an input field: the prompt at its right end - the typed text starts on the left and was covered)
    }
    // the MXB-Mods widget's Trending / Popular / Newest: LB / RB (PgUp / PgDn) switch them - the prompts inside the first and the last tab
    // (beside the last one they sat hidden behind "Browse mxb-mods.com"); the page's own tabs as below
    var isMods = function (t) { var d = t.closest(".g-dlg"); return !!(d && /^idd_mxbui_mods/i.test(d.dataset.name || "")); };
    var all = Array.prototype.filter.call(document.querySelectorAll("#generic .g-item.w-tab"), usable);
    var modTabs = all.filter(isMods), tabs = all.filter(function (t) { return !isMods(t); });
    if (modTabs.length > 1 && !tabs.length) {
      modTabs.sort(function (a, b) { return a.getBoundingClientRect().left - b.getBoundingClientRect().left; });
      var mPrev = kbd ? key("PgUp") : icon("lb"), mNext = kbd ? key("PgDn") : icon("rb");
      var sp = put(modTabs[0], mPrev, "pp-btn"); if (sp) onButtonPlace(modTabs[0], sp);
      var sn = put(modTabs[modTabs.length - 1], mNext, "pp-btn"); if (sn) onButtonPlace(modTabs[modTabs.length - 1], sn);
    }
    if (tabs.length > 1) {
      var r0 = tabs.map(function (t) { return t.getBoundingClientRect(); });
      var lefts = r0.map(function (r) { return r.left; }), tops = r0.map(function (r) { return r.top; });
      var vertical = Math.max.apply(null, lefts) - Math.min.apply(null, lefts) < 8 && Math.max.apply(null, tops) - Math.min.apply(null, tops) > 8;
      var prev = kbd ? key("PgUp") : icon("lb"), next = kbd ? key("PgDn") : icon("rb");
      var inside = function (t, html) { var s = put(t, html, "pp-btn"); if (s) onButtonPlace(t, s); };   // inside a tab, beside its text
      if (vertical) {   // a tab column (Settings, multiplayer pit ...): LB / PgUp in the first tab, RB / PgDn in the last one - not above / below
        tabs.sort(function (a, b) { return a.getBoundingClientRect().top - b.getBoundingClientRect().top; });   // (other items sit there)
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
  root.MXBPad = { binding: binding, decorateInputs: decorateInputs, putIcon: put, keyMask: keyImg, icon: icon, word: word, get: get, set: set, mode: mode, detected: detected, input: input, lastInput: function () { return lastIn; },
    key: key, hint: hint, prompts: prompts, preview: preview, modal: modal };
})(typeof window !== "undefined" ? window : globalThis);
