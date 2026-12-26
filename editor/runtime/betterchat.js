/* MXB-UI module "Better chat" (src/betterchat.h): chat lines with the rider's Steam avatar and name; a click on the name opens the
 * Steam profile in the Steam overlay. Everything is set on the page "Chat" of the plugin window (src/modules/modhost.cpp, live preview).
 *   {"type":"chatRiders","on":true,"cfg":{...},"list":[{"sid":"7656...","num":42,"name":"<game name>","bike":"...","persona":"<Steam name>"}]}
 *   {"type":"chatAvatar","sid":"7656...","w":64,"h":64,"rgba":"<base64>"}
 * cfg: names (0 "Name #42", 1 "Name #42 (Steam name)", 2 "Name (Steam name)", 3 "#42 Name", 4 "Name", 5 "Steam name"), avatars,
 *   ridercolors (0 like the game, 1 own colour on the name, 2 own colour on the whole line), syscolor + sysColor/badColor/goodColor,
 *   gap (px), size (%), back (% background of the top feed), radius (px), width (px of the top feed), wrap (0 cut, 1 wrap)
 * Lines: the chat history (F5, widgets.js log lines) and the chat lines of the riding HUD (idd_multi_hud ID_CHAT1..3, replaced by
 * an own feed). A line "<name>: <text>" whose name is a rider of this session gets avatar + name; other lines come from the server.
 * CSS hooks: .bc-msg .bc-av .bc-name .bc-game .bc-num .bc-steam .bc-text .bc-sys .bc-bad .bc-good #bc-hud .bc-hline .bc-gear .bc-preview
 */
(function (root) {
  "use strict";
  var on = false, riders = [], avatars = {}, version = 0, cfgFromPlugin = false;
  var cfg = { names: 0, avatars: 1, ridercolors: 0, syscolor: 1, sysColor: "#ffd23f", badColor: "#ff5a4e", goodColor: "#5be37a", gap: 6, size: 100, back: 45, radius: 4, width: 760, wrap: 1, shape: 1, pos: 0, mx: 16, my: 16, design: 0, pad: 6, lh: 130, designNow: "modern" };
  function esc(s) { return String(s === undefined ? "" : s).replace(/[&<>"]/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]; }); }
  function post(m) { if (root.chrome && root.chrome.webview) root.chrome.webview.postMessage(m); }

  // own colour per rider: evenly spread hues (golden angle) by the rider's place in the session - never two riders with the same colour
  function riderColor(r, list) {
    var sorted = (list || riders).slice().sort(function (a, b) { return a.sid < b.sid ? -1 : a.sid > b.sid ? 1 : 0; });
    var i = Math.max(0, sorted.indexOf(r));
    return "hsl(" + Math.round((i * 137.508 + 200) % 360) + ", 80%, 66%)";
  }

  // the rider a chat line starts with ("<name>: ..."), the longest matching name wins
  // a rider's line: "<name>: text" - also with leading spaces and "> " in front, and the name alone ("> <name>:" with the
  // message on the next line: how some servers show your own messages - screenshots)
  function bare(text) { return String(text || "").replace(/^\s+/, "").replace(/^>\s*/, ""); }
  function riderOf(text, list) {
    var best = null; list = list || riders; text = bare(text);
    for (var i = 0; i < list.length; i++) {
      var n = list[i].name;
      if (n && text.length >= n.length + 1 && text.lastIndexOf(n + ":", 0) === 0 && (!best || n.length > best.name.length)) best = list[i];
    }
    return best;
  }
  function avatarHtml(r) {
    if (!cfg.avatars) return "";
    var av = avatars[r.sid];
    if (av) return '<img class="bc-av" alt="" src="' + av + '" data-sid="' + r.sid + '">';
    return '<span class="bc-av bc-av-none" data-sid="' + r.sid + '">' + esc((r.name || "?").charAt(0).toUpperCase()) + "</span>";
  }
  // HTML of one chat line; plain, escaped text when it is not "<rider>: ..." (server messages)
  function line(text, list) {
    text = String(text || "");
    var r = on && riderOf(text, list);
    if (!r) return esc(on ? text.replace(/^\s+/, "") : text);   // (the same indent for every line)
    var rest = bare(text).slice(r.name.length + 1).replace(/^ /, ""), to = "";
    var at = /^@(\S+) ?/.exec(rest);
    if (at) {   // private message: "@24 ..." / "@Kai ..." -> a tag with the addressed rider
      var key = at[1].replace(/^#/, "");   // "@#24" (race number) or "@Kai" / "@K" (name or its start, like the game)
      var t = (list || riders).filter(function (x) { return at[1].charAt(0) === "#" ? String(x.num) === key : x.name === key; })[0] ||
        (at[1].charAt(0) !== "#" ? (list || riders).filter(function (x) { return x.name && x.name.toLowerCase().indexOf(key.toLowerCase()) === 0; })[0] : null);
      to = '<span class="bc-to">' + esc(t ? t.name + (t.num ? " #" + t.num : "") : "@" + at[1]) + "</span>";
      rest = rest.slice(at[0].length);
    }
    var nm = '<span class="bc-game">' + esc(r.name) + "</span>", num = r.num ? '<span class="bc-num">#' + r.num + "</span>" : "";
    var steamName = r.persona ? '<span class="bc-steam">' + esc(r.persona) + "</span>" : "", steamPar = r.persona ? ' <span class="bc-steam">(' + esc(r.persona) + ")</span>" : "";
    var label = [nm + (num ? " " + num : ""), nm + (num ? " " + num : "") + steamPar, nm + steamPar, (num ? num + " " : "") + nm, nm, steamName || nm][cfg.names | 0] || nm;
    var col = cfg.ridercolors ? riderColor(r, list) : "";
    return '<span class="bc-msg"' + (col && cfg.ridercolors === 2 ? ' style="color:' + col + '"' : "") + ">" + avatarHtml(r) +
      '<span class="bc-body"><a class="bc-name" data-sid="' + r.sid + '" title="Steam profile"' + (col ? ' style="color:' + col + '"' : "") + ">" + label + "</a>" +
      '<span class="bc-sep">: </span>' + to + '<span class="bc-text">' + esc(rest) + "</span></span></span>";
  }

  // Lines that are not a rider's message come from the server: bad = kick / ban / eject / disqualification / penalty, good = a session
  // starts, otherwise a normal server message (colours on the page "Chat"; off: like the game)
  // private messages (player view, "@<number> text" / "@<name> text" like typed in the game's chat; lines in the game's own private
  // format "<from> > <to>: text"): shown in their own style (.bc-pm), with the addressed rider as a tag (.bc-to)
  function pmOf(text, list) {
    var r = on && riderOf(text, list);
    if (r) return /^ ?@\S/.test(bare(text).slice(r.name.length + 1));
    return /^[^:]{1,60} > [^:]{1,60}:/.test(text) || /^> [^:]{1,60}:/.test(text);
  }
  // MXB-UI's own notes in the chat (only on this PC, blue): MXB TrackTalk connecting / connected ({type:"chatnote", text})
  var notes = [];
  // (the note's text is shown in the game's language: the lines come from web\lang as "TrackTalk: connected" ...)
  function noteTr(t) { return root.MXB && root.MXB.tr ? String(root.MXB.tr(t)) : t; }
  function isNote(text) { return notes.some(function (n) { return n.t === text || noteTr(n.t) === text; }); }
  function kind(text, list) {
    text = String(text || "");
    if (isNote(text)) return "bc-note";
    if (pmOf(text, list)) return "bc-pm";
    if (!cfg.syscolor || !/[^ ]/.test(text) || (on && riderOf(text, list))) return "";
    if (/kick|bann|\bban\b|eject|disqualif|\bdsq\b|penalt/i.test(text)) return "bc-sys bc-bad";
    if (/start|begin|green flag/i.test(text)) return "bc-sys bc-good";
    return "bc-sys";
  }

  // Chat history: the game splits a long message into several lines ("<name>: " + the rest below, same colour) - put them back
  // together, the HTML wraps them itself
  // the game's own line when the server has the chat switched off: never part of a message; the plugin is told (the chat key then
  // shows a note instead of a chat line that cannot send - and Backspace right after it does not open the pause menu)
  // The game's own text (its key "chat_disabled", in the game's language - "Chat Disabled", "Chat deaktiviert" ...): the server's
  // answer in the chat ("! Chat deaktiviert", tested on our own server 2026-12-13) and a line of the pit's event info
  function isChatOff(text) {
    var s = String(text || "").replace(/^[\s!>]+/, "").trim().toLowerCase();
    if (!s) return false;
    var own = root.MXB && root.MXB.t ? String(root.MXB.t("chat_disabled", "Chat Disabled")).trim().toLowerCase() : "";
    return s === own || s === "chat disabled";
  }
  var chatOffAt = 0;
  function tellChatOff() {
    if (root.document) root.document.body.classList.add("mx-chatoff");   // (base.css: the pit's chat field greyed out, no clicks)
    const n = Date.now(); if (n - chatOffAt > 5000) { chatOffAt = n; post("chatoff"); }   // (the plugin forgets it in the main menu)
  }
  function chatOff(lineText) {
    if ((lineText || []).some(function (l) { return l && isChatOff(l[1]); })) tellChatOff();
  }
  // every state: a visible text of the game that says the chat is off (the pit's event info shows it before anyone types)
  function scan(st) {
    var hit = false;
    if (root.document && ((st && st.dialogs) || []).some(function (d) { return d.visible && /^main_menu$/i.test(d.name || ""); })) { root.document.body.classList.remove("mx-chatoff"); if (notes.length) { notes = []; version++; } }   // (the next server decides again; its notes start empty)
    // (texts and list cells - the pit's event info is a list: rows[].c[].t)
    var cellHit = function (it) { return !it.hidden && (it.rows || []).some(function (r) { return (r.c || []).some(function (c) { return c && isChatOff(c.t); }); }); };
    // (also the dialogs of the stack that are not shown right now - the event info while the pit shows its Chat tab; only on a
    // server's pages, so nothing left over from an earlier server counts)
    var onServer = /^(chat\/|pit\/|mtrack|gate_choose)/.test((st && st.page) || "");
    if (onServer) ((st && st.dialogs) || []).forEach(function (d) { if (!hit) (d.items || []).forEach(function (it) { if (!hit && !it.hidden && ((it.text && isChatOff(it.text)) || cellHit(it))) hit = true; }); });   // (hidden items never: the game keeps a hidden "Chat Disabled" in idd_race_info on every server and only shows it when the chat is off - reported 2026-12-13)
    if (hit) tellChatOff();
    if (/[?&]selftest/.test(root.location ? root.location.search : "") && st && /pit/.test(st.page || "") && !scan.logged) {   // (self-test: what the pit shows about the chat)
      scan.logged = true; var seen = [];
      ((st.dialogs) || []).forEach(function (d) { (d.items || []).forEach(function (it) {
        if (it.text && /chat/i.test(it.text)) seen.push(d.name + "/" + it.name + "=" + it.text);
        (it.rows || []).forEach(function (r) { (r.c || []).forEach(function (c) { if (c && /chat/i.test(c.t || "")) seen.push(d.name + "/" + it.name + "[cell]=" + c.t); }); });
      }); });
      post("log\tchat-off scan: " + (seen.join(" | ") || "no chat text") + " (game text: " + (root.MXB && root.MXB.t ? root.MXB.t("chat_disabled", "-") : "-") + ")");
    }
  }
  var lastLines = [];   // the game's chat lines of the last merge (a note is anchored to the newest of them)
  function merge(lineText) {
    lastLines = lineText || [];
    chatOff(lineText);
    if (!on) return lineText;
    var out = [], pos = [];   // pos[i]: where the game's line i ended up (lines joined to the line before map to it)
    (lineText || []).forEach(function (l, li) {
      pos[li] = out.length;
      if (!l || !String(l[1] || "").trim()) { pos[li] = out.length - 1; return; }   // (the game's empty lines: gaps between the own notes and the server's lines)
      var prev = out[out.length - 1];
      if (l && isChatOff(l[1])) { var cl = [l[0], l[1]]; cl.rider = false; out.push(cl); return; }   // (its own line)
      // (the name alone on its line: the message is the next line, whatever its colour - unless that is a server line "! ...")
      var nameOnly = prev && prev.rider && /:\s*$/.test(prev[1]) && l[1] && !/^\s*!/.test(l[1]);
      if (prev && prev.rider && (l[0] === prev[0] || nameOnly) && l[1] && !riderOf(l[1]) && !/^\s*!/.test(l[1])) {   // (never a server line)
        prev[1] = /:\s*$/.test(prev[1]) ? prev[1].replace(/\s*$/, " ") + l[1] : prev[1] + " " + l[1];
        pos[li] = out.length - 1;
        return;
      }
      var c = [l[0], l[1]]; c.rider = !!riderOf(l[1] || ""); out.push(c);
    });
    // the own notes in time order: after the game line that was the newest when the note came (a line of the game that comes later -
    // "! mox connected" - stands below it); its anchor gone from the list (scrolled out) or none at that time: on top
    var after = {};
    notes.forEach(function (n) {
      var at = -1;
      if (n.a !== null && n.a !== undefined) { var k = 0; for (var i = 0; i < (lineText || []).length; i++) { var l = lineText[i]; if (l && l[1] === n.a && ++k === n.nth) { at = pos[i]; break; } } }
      (after[at] = after[at] || []).push([null, noteTr(n.t)]);
    });
    var res = (after[-1] || []).slice();
    out.forEach(function (o, j) { res.push(o); if (after[j]) res.push.apply(res, after[j]); });
    return res;
  }

  // settings -> CSS variables / classes (base.css)
  function applyCfg() {
    var s = document.documentElement.style;
    s.setProperty("--bc-gap", (cfg.gap | 0) + "");
    s.setProperty("--bc-scale", ((cfg.size || 100) / 100) + "");
    s.setProperty("--bc-back-a", ((cfg.back | 0) / 100) + "");
    s.setProperty("--bc-radius", (cfg.radius | 0) + "");
    s.setProperty("--bc-width", (cfg.width || 760) + "");
    if (cfgFromPlugin) { s.setProperty("--bc-sys", cfg.sysColor || "#ffd23f"); s.setProperty("--bc-bad", cfg.badColor || "#ff5a4e"); s.setProperty("--bc-good", cfg.goodColor || "#5be37a"); }
    document.body.classList.toggle("bc-cut", !cfg.wrap);
    // text per part: names, messages, server messages, quick chat
    [["n", "name"], ["m", "msg"], ["s", "sys"]].forEach(function (p) {
      var w = cfg[p[0] + "weight"], it = cfg[p[0] + "ital"];   // (one size for all: "size"; a style per part)
      s.setProperty("--bc-" + p[1] + "-weight", w === 0 ? "400" : "700");
      s.setProperty("--bc-" + p[1] + "-style", it ? "italic" : "normal");
    });
    chatFont();
    s.setProperty("--bc-pad", (cfg.pad === undefined ? 6 : cfg.pad | 0) + ""); s.setProperty("--bc-lh", ((cfg.lh || 130) / 100) + "");
    s.setProperty("--bc-mx", (cfg.mx === undefined ? 16 : cfg.mx | 0) + ""); s.setProperty("--bc-my", (cfg.my === undefined ? 16 : cfg.my | 0) + "");
    ["bc-pos-tl", "bc-pos-tc", "bc-pos-tr", "bc-pos-bl", "bc-pos-br"].forEach(function (c, i) { document.body.classList.toggle(c, (cfg.pos | 0) === i); });
    document.body.classList.toggle("bc-full", !!cfg.full);
    if (!drag) setLog(cfg.logx > -9000 && cfg.logw > 0 ? clampRect(cfg.logx, cfg.logy, cfg.logw, cfg.logh) : null);
    ["bc-shape-square", "bc-shape-rounded", "bc-shape-pill"].forEach(function (c, i) { document.body.classList.toggle(c, (cfg.shape === undefined ? 1 : cfg.shape | 0) === i); });
    if (root.MXBPolls) root.MXBPolls.setDesign(on && cfgFromPlugin ? cfg.poll | 0 : 0);   // (polls.js: the poll in the chat's style - module on)
  }

  var GEAR = '<svg viewBox="0 0 24 24" aria-hidden="true"><path fill="currentColor" d="M19.4 13a7.5 7.5 0 0 0 0-2l2.1-1.6-2-3.5-2.5 1a7.4 7.4 0 0 0-1.7-1L15 3.2h-4l-.4 2.7a7.4 7.4 0 0 0-1.7 1l-2.5-1-2 3.5L6.6 11a7.5 7.5 0 0 0 0 2l-2.1 1.6 2 3.5 2.5-1c.5.4 1.1.7 1.7 1l.4 2.7h4l.4-2.7c.6-.3 1.2-.6 1.7-1l2.5 1 2-3.5zM13 15.5a3.5 3.5 0 1 1 0-7 3.5 3.5 0 0 1 0 7z" transform="translate(-1 0)"/></svg>';
  // a small gear in every chat window (F5 on the track, the chat of the pit): opens the page "Chat" of the plugin window;
  // the chat window of the track (idd_chat_history) also gets a bar to move it and a corner to resize it
  function gears() {
    document.querySelectorAll("#generic .g-dlg .w-edit.log.bc-chatlog").forEach(function (el) {
      var g = el.querySelector(":scope > .bc-gear"), movable = !!el.closest('.g-dlg[data-name="idd_chat_history" i]');
      if (!on) { el.querySelectorAll(":scope > .bc-gear, :scope > .bc-grip, :scope > .bc-resize").forEach(function (x) { x.remove(); }); return; }
      if (!g) { g = document.createElement("button"); g.className = "bc-gear"; g.title = "Chat settings"; g.innerHTML = GEAR; el.appendChild(g); }
      el.classList.toggle("bc-movable", movable);
      if (movable && !el.querySelector(":scope > .bc-grip")) {
        var gr = document.createElement("div"); gr.className = "bc-grip"; gr.title = "Move the chat window"; el.appendChild(gr);
        var rs = document.createElement("div"); rs.className = "bc-resize"; rs.title = "Resize the chat window"; el.appendChild(rs);
      }
    });
    clampLog();
  }

  // ---- moving / resizing the chat window (F5): stage units (1600 x 900), never outside the visible window - whatever its aspect
  // ratio (16:9, 4:3, 21:9: the 16:9 stage sits in it, the visible area can be larger than the stage on two sides)
  function stageBox() {
    var st = document.getElementById("stage"), r = st ? st.getBoundingClientRect() : { left: 0, top: 0, width: innerWidth, height: innerHeight };
    var u = r.width / 1600 || 1;
    return { u: u, minX: -r.left / u, minY: -r.top / u, maxX: (innerWidth - r.left) / u, maxY: (innerHeight - r.top) / u };
  }
  function clampRect(x, y, w, h) {
    var b = stageBox();
    w = Math.max(220, Math.min(w, b.maxX - b.minX)); h = Math.max(90, Math.min(h, b.maxY - b.minY));
    x = Math.max(b.minX, Math.min(x, b.maxX - w)); y = Math.max(b.minY, Math.min(y, b.maxY - h));
    return { x: Math.round(x), y: Math.round(y), w: Math.round(w), h: Math.round(h) };
  }
  var logRect = null;   // the chat window's rectangle while moved (null: where the game puts it)
  function setLog(r) {
    logRect = r;
    var s = document.documentElement.style;
    document.body.classList.toggle("bc-log-moved", !!r);
    if (!r) return;
    s.setProperty("--bc-logx", r.x + ""); s.setProperty("--bc-logy", r.y + ""); s.setProperty("--bc-logw", r.w + ""); s.setProperty("--bc-logh", r.h + "");
  }
  function clampLog() { if (logRect) { var c = clampRect(logRect.x, logRect.y, logRect.w, logRect.h); if (c.x !== logRect.x || c.y !== logRect.y || c.w !== logRect.w || c.h !== logRect.h) setLog(c); } }
  addEventListener("resize", clampLog);
  var drag = null;
  document.addEventListener("mousedown", function (e) {
    var t = e.target && e.target.closest && e.target.closest(".bc-grip, .bc-resize");
    if (!t || e.button !== 0) return;
    var item = t.parentElement, b = stageBox(), r = item.getBoundingClientRect(), st = document.getElementById("stage").getBoundingClientRect();
    drag = { resize: t.classList.contains("bc-resize"), mx: e.clientX, my: e.clientY, u: b.u,
      r: { x: (r.left - st.left) / b.u, y: (r.top - st.top) / b.u, w: r.width / b.u, h: r.height / b.u } };
    document.body.classList.add("bc-dragging");
    e.preventDefault(); e.stopPropagation();
  }, true);
  document.addEventListener("mousemove", function (e) {
    if (!drag) return;
    var dx = (e.clientX - drag.mx) / drag.u, dy = (e.clientY - drag.my) / drag.u, r = drag.r;
    setLog(drag.resize ? clampRect(r.x, r.y, r.w + dx, r.h + dy) : clampRect(r.x + dx, r.y + dy, r.w, r.h));
  }, true);
  document.addEventListener("mouseup", function () {
    if (!drag) return;
    drag = null; document.body.classList.remove("bc-dragging");
    if (logRect) post("chatlog\t" + [logRect.x, logRect.y, logRect.w, logRect.h].join(";"));   // remembered (per theme)
  }, true);

  // live preview on the page "Chat" (the box "bc_chat_preview" of the plugin window): sample messages with the current settings
  function preview() {
    var box = document.querySelector('.g-item[data-item="bc_chat_preview"]');
    if (!box) return;
    var pv = box.querySelector(":scope > .bc-preview");
    if (!pv) { pv = document.createElement("div"); pv.className = "bc-preview"; box.appendChild(pv); }
    var list = riders.length ? riders.slice(0, 2) : [];
    var samples = [{ sid: "s1", num: 24, name: "Kai", persona: "kai_mx" }, { sid: "s2", num: 77, name: "Mason", persona: "mason77" }];
    while (list.length < 2) list.push(samples[list.length]);
    var all = list.concat(riders.filter(function (r) { return list.indexOf(r) < 0; }));
    var msgs = [list[0].name + ": Good luck everyone!", "Race 1 starting", list[1].name + ": Nice pass!", "Rider99 has been kicked",
      list[0].name + ": gg - that was a close moto, see you at the gate for race 2", "Welcome to the server, have fun"];
    var key = version + "|" + design() + "|" + JSON.stringify(cfg) + "|" + all.map(function (r) { return r.sid; }).join();
    if (pv._key === key) return;
    pv._key = key;
    var wasOn = on; on = true;
    pv.innerHTML = '<div class="bc-feed">' + msgs.map(function (t) { return '<div class="bc-hline ' + kind(t, all) + '">' + line(t, all) + "</div>"; }).join("") + "</div>";
    on = wasOn;
  }

  // The chat lines at the top of the riding HUD (idd_multi_hud ID_CHAT1..3): the game cuts them at the screen edge - with the module
  // on they are shown as one modern feed instead (avatar, full names, wrapping lines); the game's lines stay hidden underneath.
  // the design: the player's choice, else what the theme says (:root { --bc-design: classic | modern; })
  // the theme's chat design -> the plugin (it picks the start values: classic / modern); the design in use comes back with the settings
  // and its own start values (:root { --bc-start-gap: 8; ... }, keys as on the page "Chat")
  var START_KEYS = ["names", "avatars", "ridercolors", "syscolor", "sys", "bad", "good", "gap", "size", "back", "wrap", "width", "radius", "shape", "pos", "mx", "my", "pad", "lh", "full"];
  var themeSent = "";
  // (the theme's values are read at most once a second, or when the theme changes: 21 reads of the computed style in every render cost
  // a style pass of the whole page - measured 2026-12-08 as the largest part of a settings render on a slowed CPU)
  // (read at the end of the frame, once the page is complete: the design in use comes from the settings anyway)
  var designAt = 0, designTheme = null, designQueued = false;
  function design() {
    var now = Date.now();
    if (!designQueued && !(themeSent && designTheme === (root.MXB_THEME || "") && now - designAt < 1000)) {
      designQueued = true;
      requestAnimationFrame(function () {
        designQueued = false; designAt = Date.now(); designTheme = root.MXB_THEME || "";
        var cs = getComputedStyle(document.documentElement);
        var spec = "name=" + (root.MXB_THEME || "") + ";design=" + (/classic/i.test(cs.getPropertyValue("--bc-design")) ? "classic" : "modern");
        START_KEYS.forEach(function (k) { var v = cs.getPropertyValue("--bc-start-" + k).trim(); if (/^-?\d+$/.test(v)) spec += ";" + k + "=" + v; });
        if (spec !== themeSent) { themeSent = spec; post("chattheme\t" + spec); }
      });
    }
    return cfg.designNow === "classic" ? "classic" : "modern";
  }
  // the game's chat font (chat.fnt, its vector version once loaded - or the theme's --font-chat) for the feed, the chat window and the
  // quick chat: asked for directly, and set again whenever a font finishes loading (no re-render needed - it is a CSS variable)
  var lastFamily = "";
  var FONTS = [null, "main", "Arial", "'Arial Black'", "'Segoe UI'", "Verdana", "Tahoma", "'Trebuchet MS'", "Impact", "Consolas"];   // page Chat > Font
  function chatFont() {
    var F = root.MXBFont, pick = FONTS[cfg.font | 0], fam;
    if (pick && pick !== "main") fam = pick + ", Arial, sans-serif";
    else {
      if (!F) return;
      var game = pick === "main" ? "main" : "chat";   // the game's own fonts (their vector versions once loaded)
      F.load(game);
      var v = F.vector(game), base = F.css(game + ".fnt").family;
      fam = v ? '"' + v + '", ' + base : base;
    }
    if (fam !== lastFamily) { lastFamily = fam; document.documentElement.style.setProperty("--bc-family", fam); }
  }
  if (root.MXBFont && root.MXBFont.onReady) root.MXBFont.onReady(chatFont);
  function decorate(st) {
    chatFont();
    if (root.MXBQuickChat && root.MXBQuickChat.preview) root.MXBQuickChat.preview(cfg);
    var dz = design();
    document.body.classList.toggle("bc-design-classic", dz === "classic");
    document.body.classList.toggle("bc-design-modern", dz !== "classic");
    gears(); preview();
    var d = ((st && st.dialogs) || []).filter(function (x) { return /^idd_multi_hud$/i.test(x.name) && x.visible; })[0];
    var host = d && document.querySelector('#generic .g-dlg[data-name="' + d.name + '"]');
    var feed = document.getElementById("bc-hud");
    // the game's chat input (ID_EDIT of the HUD; focused while the player types - the game types, we only show it): the last bubble
    var edit = d && (d.items || []).filter(function (it) { return /^ID_EDIT$/i.test(it.name); })[0];
    var typing = !!(edit && edit.focused && !edit.hidden), typed = typing ? String(edit.text || "") : "";
    // the chat window (F5) is open: the typed line goes into the window (WoW style: a "Say:" line at its bottom - T types there) and the
    // messages at the top stay away - the same lines would be on the screen twice and three times
    var logEl = document.querySelector('#generic .g-dlg[data-name="idd_chat_history" i] .w-edit.bc-chatlog');
    var logOpen = !!(on && host && logEl && logEl.offsetParent !== null);
    document.body.classList.toggle("bc-log-open", logOpen);
    sayLine(logOpen ? logEl : null, typing, typed);
    if (!on || !host) { if (feed) feed.hidden = true; if (host) host.classList.remove("bc-hud-on"); return; }
    host.classList.add("bc-hud-on");
    var items = (d.items || []).filter(function (it) { return /^ID_CHAT\d$/i.test(it.name); }).sort(function (a, b) { return a.name < b.name ? -1 : 1; });
    var lines = merge(items.filter(function (it) { return !it.hidden && /\S/.test(it.text || ""); }).map(function (it) { return [it.color, it.text]; }))
      .map(function (l) { return l[1]; })   // (the name alone on one line, the message on the next: one line - like the chat window)
      .filter(function (t) { var n = notes.filter(function (x) { return x.t === t || noteTr(x.t) === t; })[0]; return !n || Date.now() - n.at < 12000; });   // (own notes: 12 s on the track)
    if (!feed) { feed = document.createElement("div"); feed.id = "bc-hud"; feed.className = "bc-feed"; (document.getElementById("stage") || document.body).appendChild(feed); }
    feed.hidden = logOpen || (!lines.length && !typing);
    var key = version + "|" + lines.join("\n") + "|" + (typing ? "1" + typed : "0");
    if (feed._key === key) return;
    feed._key = key;
    feed.innerHTML = lines.map(function (t) { return '<div class="bc-hline ' + kind(t) + '">' + line(t) + "</div>"; }).join("") +
      (typing ? inputLine(typed) : "");
    // the game's chat font (chat.fnt) and colour, taken from its own (hidden) line
    var first = items.length && host.querySelector('.g-item[data-item="' + items[0].name + '"]');
    var src = first && Array.prototype.find.call(first.querySelectorAll("*"), function (n) { return !n.childElementCount && /\S/.test(n.textContent); });
    if (src) {
      var cs = getComputedStyle(src); ["fontWeight", "color", "letterSpacing"].forEach(function (k) { feed.style[k] = cs[k]; }); feed.style.setProperty("--bc-font", cs.fontSize);
    }
  }

  // the Say line of the chat window (F5): always there while the window is open - the typed text with a caret while the game types (T),
  // else a quiet hint. The game types (its ID_EDIT in the HUD has the focus); the window only shows it.
  function sayLine(logEl, typing, typed) {
    document.querySelectorAll(".bc-logsay").forEach(function (e) { if (e.parentNode !== logEl) e.remove(); });
    if (!logEl) return;
    var el = logEl.querySelector(":scope > .bc-logsay");
    if (!el) { el = document.createElement("div"); el.className = "bc-logsay"; logEl.appendChild(el); }
    logEl.classList.add("bc-has-say");
    {   // the size and the left edge of the chat lines above it (the chat window's lines have their own size)
      var ll = logEl.querySelector(":scope > .log-lines");
      if (ll) { var lcs = getComputedStyle(ll); el.style.setProperty("--say-fs", lcs.fontSize); el.style.paddingLeft = lcs.paddingLeft; }
    }
    var key = (typing ? "1" + typed : "0") + "|" + riders.length;
    if (el._key === key) return;
    el._key = key;
    el.classList.toggle("typing", typing);
    if (!typing) { el.innerHTML = '<span class="bc-say">' + esc(root.MXB && root.MXB.tr ? root.MXB.tr("Say:") : "Say:") + '</span><span class="bc-hint">' + esc(root.MXB && root.MXB.tr ? root.MXB.tr("press T to write") : "press T to write") + "</span>"; el.classList.remove("bc-whisper"); return; }
    var w = /^@#(\d+)\s?([\s\S]*)$/.exec(typed), label = "Say:", text = typed;
    if (w) {
      var r = riders.filter(function (x) { return String(x.num) === w[1]; })[0];
      label = "Whisper to #" + w[1] + (r && r.name ? " " + r.name : "") + ":"; text = w[2];
    }
    el.classList.toggle("bc-whisper", !!w);
    el.innerHTML = '<span class="bc-say">' + esc(label) + '</span><span class="bc-text">' + esc(text) + '</span><span class="bc-caret"></span>';
    var tx = el.querySelector(".bc-text"); if (tx) tx.scrollLeft = tx.scrollWidth;   // (a long line: its end - where the caret is - stays visible)
  }
  // the chat input as a bubble: "Say:" - or "Whisper to #283:" for a private message ("@#283 text", the game's syntax)
  function inputLine(typed) {
    var w = /^@#(\d+)\s?([\s\S]*)$/.exec(typed), label = "Say:", text = typed;
    if (w) {
      var r = riders.filter(function (x) { return String(x.num) === w[1]; })[0];
      label = "Whisper to #" + w[1] + (r && r.name ? " " + r.name : "") + ":"; text = w[2];
    }
    return '<div class="bc-hline bc-input' + (w ? " bc-whisper" : "") + '"><span class="bc-say">' + esc(label) + '</span><span class="bc-text">' + esc(text) + '</span><span class="bc-caret"></span></div>';
  }
  function msg(m) {
    if (m.type === "chatRiders") {
      on = !!m.on; riders = (m.list || []).filter(function (r) { return r && r.sid && r.name; });
      if (m.cfg && typeof m.cfg === "object") { Object.assign(cfg, m.cfg); cfgFromPlugin = !!m.cfg.sysColor; }
      applyCfg();
      version++;
      document.body.classList.toggle("bc-enabled", on);
      return true;
    }
    if (m.type === "chatoffflash") {   // the chat key / quick chat on a server with the chat off: a short note on the screen
      var f = document.getElementById("mx-chatoff-flash");
      if (!f) { f = document.createElement("div"); f.id = "mx-chatoff-flash"; (document.getElementById("stage") || document.body).appendChild(f); }
      f.textContent = root.MXB && root.MXB.tr ? root.MXB.tr("Chat is disabled on this server.") : "Chat is disabled on this server.";
      f.classList.remove("show"); void f.offsetWidth; f.classList.add("show");
      clearTimeout(f._t); f._t = setTimeout(function () { f.classList.remove("show"); }, 2200);
      return true;
    }
    if (m.type === "chatnote") {
      if (m.reset) notes = [];
      if (m.text) {
        // a status line replaces the previous one of the same plugin ("TrackTalk: connecting ..." -> "connected" -> "connection lost ..."):
        // the chat shows the current state, not the history
        var pre = /^[A-Za-z][\w -]{0,30}: /.exec(String(m.text));
        if (pre) notes = notes.filter(function (n) { return n.t.indexOf(pre[0]) !== 0; });
        var ll =lastLines.filter(function (l) { return l && l[1]; }), a = ll.length ? ll[ll.length - 1][1] : null;
        notes.push({ t: String(m.text), at: Date.now(), a: a, nth: a === null ? 0 : ll.filter(function (l) { return l[1] === a; }).length });
        if (notes.length > 8) notes.shift();
      }
      version++;
      if (root.MXBGeneric && root.MXBGeneric.onChange) root.MXBGeneric.onChange();
      return true;
    }
    if (m.type === "chatAvatar") {
      try {
        var w = m.w | 0, h = m.h | 0, raw = atob(m.rgba || ""), px = new Uint8ClampedArray(w * h * 4);
        for (var i = 0; i < px.length && i < raw.length; i++) px[i] = raw.charCodeAt(i);
        var cv = document.createElement("canvas"); cv.width = w; cv.height = h;
        cv.getContext("2d").putImageData(new ImageData(px, w, h), 0, 0);
        avatars[m.sid] = cv.toDataURL("image/png");
        version++;
        // lines already on screen: swap the placeholder now (the next render rebuilds them anyway)
        document.querySelectorAll('.bc-av[data-sid="' + m.sid + '"]').forEach(function (e) {
          if (e.tagName === "IMG") { e.src = avatars[m.sid]; return; }
          var img = document.createElement("img"); img.className = "bc-av"; img.alt = ""; img.src = avatars[m.sid]; img.dataset.sid = m.sid; e.replaceWith(img);
        });
      } catch (e) {}
      return true;
    }
    return false;
  }

  // a click on a name: the Steam profile in the overlay (the plugin only accepts riders of this session);
  // a click on the gear: the page "Chat" of the plugin window
  document.addEventListener("click", function (e) {
    var g = e.target && e.target.closest && e.target.closest(".bc-gear");
    if (e.target.closest && e.target.closest(".bc-grip, .bc-resize")) { e.preventDefault(); e.stopPropagation(); return; }
    if (g) { e.preventDefault(); e.stopPropagation(); if (root.MXBPlugins && root.MXBPlugins.openFor) root.MXBPlugins.openFor("mxb-ui", "chat"); return; }
    var a = e.target && e.target.closest && e.target.closest(".bc-name[data-sid]");
    if (!a || /^[sn]\d+$/.test(a.dataset.sid)) return;
    e.preventDefault(); e.stopPropagation();
    post("steamprofile\t" + a.dataset.sid);
  }, true);

  root.MXBChat = { msg: msg, line: function (t) { return line(t); }, merge: merge, scan: scan, kind: function (t) { return on ? kind(t) : ""; }, decorate: decorate,
    on: function () { return on; },
    // the player view (players.js): rider by race number -> {sid, persona, avatar (data URL or "")}; its own colour
    rider: function (num) { var r = riders.filter(function (x) { return x.num === num; })[0]; return r ? { sid: r.sid, persona: r.persona || "", avatar: avatars[r.sid] || "" } : null; },
    color: function (num) { var r = riders.filter(function (x) { return x.num === num; })[0]; return r ? riderColor(r) : ""; }, version: function () { return version; }, cfg: function () { return cfg; } };
})(typeof window !== "undefined" ? window : globalThis);
