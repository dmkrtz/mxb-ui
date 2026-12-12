/* On-screen keyboard for the gamepad ("couch mode"), laid out like the console keyboards (Xbox / PlayStation):
 * a letter grid (QWERTY English or QWERTZ German with ä ö ü ß), a symbol page, Shift, cursor, space, delete, Done.
 *
 * MXBOsk.open({ input, title, onClose })  edits an <input>/<textarea> live (its own "input" events fire as with typing),
 *                                         Done = Enter on the field (commit), Cancel = Esc on the field (old text back)
 * MXBOsk.isOpen()   MXBOsk.input(name)    gamepad/keys while open (nav.js routes them here)
 * MXBOsk.enabled()  MXBOsk.layout()       settings (Settings > Interface): on/off, layout auto/en/de - kept in localStorage
 *
 * Gamepad: D-pad/stick move, A type, B cancel, X delete, Y space, LB/RB cursor, LT Shift, RT symbols,
 *          View/Share switch layout, Start Done. Mouse clicks and the real keyboard work as well.
 */
(function () {
  "use strict";
  var LAYOUTS = {
    en: { name: "EN", rows: ["1234567890-=", "qwertyuiop[]", "asdfghjkl;'", "zxcvbnm,./?"] },
    de: { name: "DE", rows: ["1234567890ß-", "qwertzuiopü+", "asdfghjklöä#", "yxcvbnm,.-?"] }
  };
  var SYMBOLS = ["!@#$%^&*()_+", "~`{}|\\:\"<>", "€§°²³´/=*'", "¿¡;,.?!-_"];
  var SPECIAL = [   // bottom row: [id, label, width in keys]
    ["shift", "Shift", 1.5], ["sym", "&123", 1.5], ["space", "Space", 4], ["left", "<", 1], ["right", ">", 1],
    ["del", "Del", 1.5], ["lang", "EN", 1.5], ["done", "Done", 2]
  ];
  var st = null;   // open state: { input, value, caret, shift, sym, layout, row, col, onClose, el }

  function pref(k, def) { try { return localStorage.getItem("mxbui.osk." + k) || def; } catch (e) { return def; } }
  function setPref(k, v) { try { localStorage.setItem("mxbui.osk." + k, v); } catch (e) {} }
  function enabled() { return pref("on", "on") !== "off"; }
  function layoutPref() { return pref("layout", "auto"); }   // auto | en | de
  function autoLayout() { var l = window.MXB && window.MXB.lang ? window.MXB.lang() : "english"; return /^(deutsch|german)/i.test(l) ? "de" : "en"; }
  function effLayout() { var p = layoutPref(); return LAYOUTS[p] ? p : autoLayout(); }

  function rows() {
    var src = st.sym ? SYMBOLS : LAYOUTS[st.layout].rows;
    var r = src.map(function (line) {
      return Array.from(line).map(function (ch) { var c = st.shift && !st.sym ? ch.toUpperCase() : ch; return { id: "char", ch: c, label: c, w: 1 }; });
    });
    r.push(SPECIAL.map(function (s) {
      var label = s[0] === "lang" ? LAYOUTS[st.layout].name : s[0] === "sym" ? (st.sym ? "abc" : "&123") : s[1];
      return { id: s[0], label: label, w: s[2] };
    }));
    return r;
  }

  function apply() {   // value -> field, like typing (the field's own "input" handler reports it)
    var inp = st.input;
    inp.value = st.value;
    try { inp.setSelectionRange(st.caret, st.caret); } catch (e) {}
    inp.dispatchEvent(new Event("input", { bubbles: true }));
  }
  function insert(ch) {
    var max = st.input.maxLength > 0 ? st.input.maxLength : 1e6;
    if (st.value.length >= max) return;
    st.value = st.value.slice(0, st.caret) + ch + st.value.slice(st.caret); st.caret += ch.length;
    if (st.shift === 1) st.shift = 0;   // one capital letter, then lower case again (double Shift = caps lock)
    apply();
  }
  function press(k) {
    switch (k.id) {
      case "char": insert(k.ch); break;
      case "space": insert(" "); break;
      case "del": if (st.caret > 0) { st.value = st.value.slice(0, st.caret - 1) + st.value.slice(st.caret); st.caret--; apply(); } break;
      case "left": st.caret = Math.max(0, st.caret - 1); break;
      case "right": st.caret = Math.min(st.value.length, st.caret + 1); break;
      case "shift": st.shift = st.shift === 0 ? 1 : st.shift === 1 ? 2 : 0; break;
      case "sym": st.sym = !st.sym; break;
      case "lang": st.layout = st.layout === "en" ? "de" : "en"; if (layoutPref() !== "auto") setPref("layout", st.layout); break;
      case "done": close(true); return;
    }
    render();
  }
  function key(r, c) { var rs = rows(); r = Math.max(0, Math.min(rs.length - 1, r)); return rs[r][Math.max(0, Math.min(rs[r].length - 1, c))]; }

  // moving between rows of different length: keep the horizontal position (keys have widths)
  function colAt(rowKeys, x) { var acc = 0; for (var i = 0; i < rowKeys.length; i++) { acc += rowKeys[i].w; if (x < acc) return i; } return rowKeys.length - 1; }
  function xOf(rowKeys, c) { var acc = 0; for (var i = 0; i < c; i++) acc += rowKeys[i].w; return acc + rowKeys[c].w / 2; }
  function move(dr, dc) {
    var rs = rows();
    if (dc) { var n = rs[st.row].length; st.col = (st.col + dc + n) % n; }
    if (dr) { var x = xOf(rs[st.row], st.col); st.row = (st.row + dr + rs.length) % rs.length; st.col = colAt(rs[st.row], x); }
    render();
  }

  function render() {
    var el = st.el;
    var rs = rows();
    st.row = Math.min(st.row, rs.length - 1); st.col = Math.min(st.col, rs[st.row].length - 1);
    var shown = st.password ? st.value.replace(/./g, "*") : st.value;
    el.querySelector(".osk-text").innerHTML = "";
    var t = el.querySelector(".osk-text");
    t.appendChild(document.createTextNode(shown.slice(0, st.caret)));
    var caret = document.createElement("span"); caret.className = "osk-caret"; t.appendChild(caret);
    t.appendChild(document.createTextNode(shown.slice(st.caret)));
    var grid = el.querySelector(".osk-keys"); grid.innerHTML = "";
    rs.forEach(function (row, r) {
      var line = document.createElement("div"); line.className = "osk-row";
      row.forEach(function (k, c) {
        var b = document.createElement("div");
        b.className = "osk-key osk-" + k.id + (r === st.row && c === st.col ? " osk-focus" : "") +
          ((k.id === "shift" && st.shift) ? " osk-on" + (st.shift === 2 ? " osk-lock" : "") : "") + ((k.id === "sym" && st.sym) ? " osk-on" : "");
        b.style.flexGrow = k.w; b.textContent = k.label;
        b.addEventListener("mousedown", function (e) { e.preventDefault(); e.stopPropagation(); st.row = r; st.col = c; press(k); });
        line.appendChild(b);
      });
      grid.appendChild(line);
    });
  }

  function open(o) {
    if (!o || !o.input) return false;
    close(false, true);
    var inp = o.input;
    st = { input: inp, value: inp.value || "", caret: (inp.value || "").length, shift: 0, sym: false, layout: effLayout(),
           row: 1, col: 0, onClose: o.onClose, password: inp.type === "password", keepOnBack: !!o.keepOnBack };
    var el = st.el = document.createElement("div");
    el.id = "osk";
    el.innerHTML = '<div class="osk-title"></div><div class="osk-text"></div><div class="osk-keys"></div>' +
      '<div class="osk-help">' + [["a", "type"], ["b", "cancel"], ["x", "delete"], ["y", "space"], ["lb", ""], ["rb", "cursor"], ["lt", "Shift"], ["rt", "symbols"], ["view", "layout"], ["menu", "done"]]
        .map(function (h) { var P = window.MXBPad; return '<span class="pad-hint">' + (P ? P.icon(h[0]) : h[0].toUpperCase()) + (h[1] ? "<span>" + h[1] + "</span>" : "") + "</span>"; }).join("") + "</div>";
    el.querySelector(".osk-title").textContent = o.title || "";
    el.addEventListener("mousedown", function (e) { e.stopPropagation(); });
    (document.getElementById("stage") || document.body).appendChild(el);
    document.body.classList.add("osk-open");
    render();
    return true;
  }
  function close(commit, silent) {
    if (!st) return;
    var s = st; st = null;
    if (!commit && s.keepOnBack) silent = true;   // e.g. dropdown search: B only closes the keyboard, the text stays
    s.el.remove(); document.body.classList.remove("osk-open");
    if (!silent) {   // the field reacts as if Enter / Esc had been pressed in it
      var ev = new KeyboardEvent("keydown", { key: commit ? "Enter" : "Escape", bubbles: true, cancelable: true });
      s.input.dispatchEvent(ev);
    }
    if (s.onClose) s.onClose(!!commit);
  }
  // nav.js: name = up down left right ok back x y tabprev tabnext bigleft bigright start view
  function input(name) {
    if (!st) return false;
    switch (name) {
      case "up": move(-1, 0); break;
      case "down": move(1, 0); break;
      case "left": move(0, -1); break;
      case "right": move(0, 1); break;
      case "ok": press(key(st.row, st.col)); break;
      case "back": close(false); break;
      case "x": press({ id: "del" }); break;
      case "y": press({ id: "space" }); break;
      case "tabprev": press({ id: "left" }); break;
      case "tabnext": press({ id: "right" }); break;
      case "bigleft": press({ id: "shift" }); break;
      case "bigright": press({ id: "sym" }); break;
      case "view": press({ id: "lang" }); break;
      case "start": close(true); break;
    }
    return true;
  }
  // real keyboard while the on-screen one is open: it types into the field as usual - keep the on-screen text in sync
  document.addEventListener("input", function (e) { if (st && e.target === st.input && e.isTrusted) { st.value = st.input.value; st.caret = st.input.selectionStart || st.value.length; render(); } }, true);

  window.MXBOsk = {
    open: open, close: function () { close(false); }, isOpen: function () { return !!st; }, input: input,
    fieldAlive: function () { return !!(st && st.input && st.input.isConnected && st.input.offsetParent); },
    drop: function () { close(false, true); },
    enabled: enabled, setEnabled: function (on) { setPref("on", on ? "on" : "off"); },
    layout: layoutPref, setLayout: function (l) { setPref("layout", LAYOUTS[l] ? l : "auto"); }, effectiveLayout: effLayout
  };
})();
