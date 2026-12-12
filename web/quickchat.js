/* MXB-UI quick chat (part of the module "Better chat"): chat from the couch with the gamepad, laid out like the quick chat of console
 * racing / ball games. On a multiplayer track, holding a D-pad direction (Settings > Plugins > Chat: direction + time, default down
 * 0.8 s; the plugin sees the hold: src/htmlui.cpp QuickChatTrigger) opens a small list on the left:
 *   QUICK CHAT + the four groups (up Racing, left Props, right Reactions, down Sorry), each with a D-pad mark;
 *   1st press = group, 2nd press = the message in that direction; X (Square) = the game's auto chat messages (4 per page, X / RB next
 *   page, LB back); B = back / close; Y (Triangle) = type with the on-screen keyboard.
 * Feedback: the pressed row lights up, a sent message turns green and the window fades out - nothing changes size (no jumping).
 * The 16 group messages are chosen on the page "Chat" (cfg.qcText); the auto chat texts come with {"type":"qchat","open":true,"auto":[..]}.
 * Messages go out through the game's chat line ("qchat\tsend\t<text>").
 * CSS hooks: #mx-qchat .qc-head (title bar) .qc-rows .qc-row(.hit .sent .empty) .qc-mark .qc-text .qc-foot .qc-type; .qc-ov (overview)
 */
(function (root) {
  "use strict";
  var GROUPS = [{ id: "up", title: "Racing" }, { id: "left", title: "Props" }, { id: "right", title: "Reactions" }, { id: "down", title: "Sorry" }];
  var DIRS = ["up", "left", "right", "down"];
  var DEF = ["Go ahead!", "Ready?", "Waiting at the gate", "One more moto?", "Nice pass!", "Nice save!", "Sick whip!", "Great moto!",
    "Holeshot!", "Send it!", "Close one!", "Big air!", "Sorry!", "My bad", "Didn't see you", "No worries"];
  var PAD = { up: 0x1, down: 0x2, left: 0x4, right: 0x8, lb: 0x100, rb: 0x200, b: 0x2000, x: 0x4000, y: 0x8000 };
  var IDLE = 6000, AUTO = 4;   // group index 4 = auto chat
  var el = null, open = false, group = -1, page = 0, auto = [], armed = false, prev = 0, typing = null, idleTimer = null, busy = false, swap = false;

  function esc(s) { return String(s === undefined ? "" : s).replace(/[&<>"]/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]; }); }
  function post(m) { if (root.chrome && root.chrome.webview) root.chrome.webview.postMessage(m); }
  function ic(n) { return root.MXBPad ? root.MXBPad.icon(n) : "<b>" + n.toUpperCase() + "</b>"; }   // Xbox / PlayStation (Settings > Interface)
  function texts() { var c = root.MXBChat && root.MXBChat.cfg(); return c && c.qcText && c.qcText.length === 16 ? c.qcText : DEF; }
  function autoPages() { return Math.max(1, Math.ceil(auto.length / 4)); }
  function msgsOf(g) {   // [up, left, right, down]
    if (g === AUTO) return [0, 1, 2, 3].map(function (i) { return auto[page * 4 + i] || ""; });
    return texts().slice(g * 4, g * 4 + 4);
  }
  function mark(dir) {   // a small D-pad with the direction lit (keyboard: the arrow key)
    var P = root.MXBPad;
    if (P && P.lastInput() === "kbd" && dir && dir !== "dpad") return '<span class="qc-mark qc-key ' + dir + '">' + P.key({ up: "\u2191", down: "\u2193", left: "\u2190", right: "\u2192" }[dir]) + "</span>";
    if (root.MXBPad) return '<span class="qc-mark ' + (dir || "") + '">' + root.MXBPad.icon(dir || "dpad") + "</span>";
    return '<span class="qc-mark">+</span>';
  }
  function title() {
    if (group === AUTO) return "Auto chat" + (autoPages() > 1 ? " " + (page + 1) + "/" + autoPages() : "");
    return group >= 0 ? GROUPS[group].title : "";
  }
  function render() {
    if (!el) { el = document.createElement("div"); el.id = "mx-qchat"; (document.getElementById("stage") || document.body).appendChild(el); }
    el.hidden = !open;
    // design (page "Chat": qcstyle): 0 adapt to the theme, 1 center cross (the messages where the D-pad points, a D-pad in the middle),
    // 2 floating (theme buttons on a veil as transparent as the chat lines)
    var cs = (root.MXBChat && root.MXBChat.cfg().qcstyle) | 0;
    el.classList.toggle("qc-style-cross", cs === 1); el.classList.toggle("qc-style-float", cs === 2);
    el.classList.toggle("qc-kbd", !!(root.MXBPad && root.MXBPad.lastInput() === "kbd"));
    if (!open) return;
    // the game's fonts still loading (first open, e.g. the editor over the internet): stay invisible until they are there, so the window
    // does not change its size once when the real font arrives (at most 1.5 s)
    var F = root.MXBFont;
    if (F && F.settled && !F.settled()) {
      if (!el._wait) {
        el._wait = true; el.style.visibility = "hidden";
        var show = function () { if (el._wait && (!F.settled || F.settled())) { el._wait = false; el.style.visibility = ""; } };
        F.onReady(show); setTimeout(function () { el._wait = false; el.style.visibility = ""; }, 1500);
      }
    }
    var rows = group < 0
      ? GROUPS.map(function (g) { return { dir: g.id, text: g.title }; })
      : msgsOf(group).map(function (t, i) { return { dir: DIRS[i], text: t || (group === AUTO && !auto.length && i === 0 ? "No auto chat set (Settings > Misc)" : "") }; });
    var hint = function (icons, t) { return '<span class="pad-hint">' + icons + "<span>" + t + "</span></span>"; };   // icon(s) + text on one line
    var P = root.MXBPad, kb = P && P.lastInput() === "kbd", k = function (t) { return P ? P.key(t) : "<kbd>" + t + "</kbd>"; };
    var foot = kb ? hint(k("X"), "Auto chat") + (group === AUTO && autoPages() > 1 ? hint(k("PgUp") + k("PgDn"), "Page") : "") + hint(k("Esc"), group >= 0 ? "Back" : "Close")
      : hint(ic("y"), "Type") + hint(ic("x"), "Auto chat") + (group === AUTO && autoPages() > 1 ? hint(ic("lb") + ic("rb"), "Page") : "") + hint(ic("b"), group >= 0 ? "Back" : "Close");
    el.innerHTML = '<div class="qc-head">' + (esc(title()) || "Quick chat") + "</div>" +
      '<div class="qc-rows' + (swap ? " swap" : "") + '">' + rows.map(function (r, i) {
        return '<div class="qc-row' + (r.text ? "" : " empty") + '" data-i="' + i + '">' + mark(r.dir) + '<span class="qc-text">' + esc(r.text || "-") + "</span></div>";
      }).join("") + '<div class="qc-center">' + mark("dpad") + "</div>" +   // (center cross: the D-pad in the middle; the pressed direction lights up)
      '</div><div class="qc-type-row"></div><div class="qc-foot">' + foot + "</div>";
    swap = false;
    if (typing) el.querySelector(".qc-type-row").appendChild(typing);
    if (root.MXB && root.MXB.listColors) { el.classList.add("w-list"); root.MXB.listColors(el); }   // (head and rows: the theme's --list-* mapping)
    var tf = root.MXB && root.MXB.tableFont && root.MXB.tableFont();
    if (tf) { el.style.setProperty("--qc-font", tf.family); el.style.setProperty("--qc-weight", tf.weight); }
    el.classList.toggle("qc-dark", getComputedStyle(document.documentElement).getPropertyValue("--game-colors").trim() === "dark");
  }
  function show(g, p) { group = g; page = p || 0; swap = true; render(); idle(); }
  function idle() { clearTimeout(idleTimer); if (group >= 0) idleTimer = setTimeout(function () { show(-1); }, IDLE); }
  function close() {
    clearTimeout(idleTimer);
    if (root.MXBOsk && root.MXBOsk.isOpen()) root.MXBOsk.drop();
    typing = null; group = -1; open = false; busy = false; render(); post("qchat\tclose");
  }
  // the pressed row lights up, then the action follows
  function flash(i, then) {
    var r = el && el.querySelector('.qc-row[data-i="' + i + '"]');
    if (r) r.classList.add("hit");
    var c = el && el.querySelector(".qc-center"); if (c) c.innerHTML = mark(DIRS[i]);
    busy = true;
    setTimeout(function () { busy = false; then(); }, 180);
  }
  function send(text, i) {
    text = String(text || "").trim();
    if (!text) return;
    post("qchat\tsend\t" + text);
    clearTimeout(idleTimer); typing = null;
    var r = i >= 0 && el && el.querySelector('.qc-row[data-i="' + i + '"]');
    // sent: the row turns green, then the window fades out - nothing in it changes its size or text
    if (r) { r.classList.remove("hit"); r.classList.add("sent"); }
    busy = true;
    setTimeout(function () { if (el) el.classList.add("qc-out"); }, 450);
    setTimeout(function () { busy = false; group = -1; open = false; if (el) el.classList.remove("qc-out"); render(); post("qchat\tclose"); }, 750);
  }
  function press(i) {   // i: 0 up, 1 left, 2 right, 3 down
    if (group < 0) { flash(i, function () { show(i); }); return; }
    var t = msgsOf(group)[i];
    if (t) flash(i, function () { send(t, i); });
  }
  function type() {   // Y: any message with the on-screen keyboard
    if (!root.MXBOsk) return;
    clearTimeout(idleTimer);
    typing = document.createElement("input"); typing.className = "qc-type"; typing.maxLength = 97; typing.placeholder = "Message";
    typing.addEventListener("keydown", function (e) {
      if (e.key === "Enter") { e.preventDefault(); send(typing && typing.value, -1); }
      else if (e.key === "Escape") { e.preventDefault(); typing = null; render(); }
    });
    render();
    root.MXBOsk.open({ input: typing, title: "Chat message", onClose: function () { if (typing && !typing.value) { typing = null; render(); } } });
  }
  // keyboard while the quick chat is open (app.js onKey): arrows = the D-pad, X = auto chat, PgUp / PgDn = its pages, Esc / Backspace = back / close
  function key(vk) {
    if (!open) return false;
    if (root.MXBPad && vk !== 27) root.MXBPad.input("kbd");   // (Esc only closes: no key prompts for it)
    if (typing) return true;
    if (busy) return true;
    if (vk === 38) press(0); else if (vk === 37) press(1); else if (vk === 39) press(2); else if (vk === 40) press(3);
    else if (vk === 88) { if (group === AUTO) show(AUTO, (page + 1) % autoPages()); else show(AUTO, 0); }
    else if (vk === 34) { if (group === AUTO) show(AUTO, (page + 1) % autoPages()); }
    else if (vk === 33) { if (group === AUTO) show(AUTO, (page + autoPages() - 1) % autoPages()); }
    else if (vk === 27 || vk === 8) { if (group >= 0) show(-1); else close(); }
    return true;
  }
  // gamepad bits from the plugin (nav.js hands them over while the quick chat is open)
  function pad(bits) {
    if (!armed) { if (!bits) armed = true; prev = bits; return; }   // the hold that opened it: wait for the release
    var pressed = bits & ~prev; prev = bits;
    if (busy || !pressed) return;
    if (pressed & PAD.up) press(0);
    else if (pressed & PAD.left) press(1);
    else if (pressed & PAD.right) press(2);
    else if (pressed & PAD.down) press(3);
    else if (pressed & (PAD.x | PAD.rb)) { if (group === AUTO) show(AUTO, (page + 1) % autoPages()); else if (pressed & PAD.x) show(AUTO, 0); }
    else if (pressed & PAD.lb) { if (group === AUTO) show(AUTO, (page + autoPages() - 1) % autoPages()); }
    else if (pressed & PAD.b) { if (group >= 0) show(-1); else close(); }
    else if (pressed & PAD.y) type();
  }

  // the overview on the page "Chat": four coloured fields, each with its group and its four messages
  function preview(cfg) {
    var box = document.querySelector('.g-item[data-item="bc_qc_preview"]');
    if (!box) return;
    var ov = box.querySelector(":scope > .qc-ov");
    if (!ov) { ov = document.createElement("div"); ov.className = "qc-ov"; box.appendChild(ov); }
    var t = cfg && cfg.qcText && cfg.qcText.length === 16 ? cfg.qcText : DEF, key = JSON.stringify(t) + (root.MXBPad ? root.MXBPad.get() : "");
    if (ov._key === key) return;
    ov._key = key;
    ov.innerHTML = GROUPS.map(function (g, gi) {
      return '<div class="qc-ov-f qc-ov-' + g.id + '"><div class="qc-ov-title">' + esc(g.title) + "</div>" +
        t.slice(gi * 4, gi * 4 + 4).map(function (m, i) { return '<div class="qc-ov-m">' + mark(DIRS[i]) + "<span>" + esc(m || "-") + "</span></div>"; }).join("") + "</div>";
    }).join("") + '<div class="qc-ov-pad">' + mark("dpad") + "</div>";   // (the D-pad in the middle of the cross)
  }

  function msg(m) {
    if (m.type !== "qchat") return false;
    if (m.auto) auto = m.auto.filter(function (t) { return t && /\S/.test(t); });
    if (m.open) { open = true; group = -1; page = 0; armed = false; prev = 0; typing = null; busy = false; }
    else open = false;
    render();
    return true;
  }

  if (typeof document !== "undefined") { document.addEventListener("mxb-input", function () { if (open) render(); }); document.addEventListener("mxb-padkind", function () { if (open) render(); }); }
  root.MXBQuickChat = { msg: msg, pad: pad, key: key, preview: preview, close: function () { if (open) close(); }, isOpen: function () { return open; }, typing: function () { return !!typing; } };
})(typeof window !== "undefined" ? window : globalThis);
