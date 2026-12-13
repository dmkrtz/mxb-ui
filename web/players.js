/* MXB-UI online player view (TAB): every rider of the multiplayer session with avatar, name, bike, best / last lap, position and
 * penalty, a track map with every rider's position (right) and private messages. Tab (keyboard) or View / Back (gamepad) opens and
 * closes it on a multiplayer track (src/htmlui.cpp PlayerView); settings on the page "Players" (cfg.pv*, via better chat's chatRiders).
 * Data: src/racedata.h (the game's plugin interface, loader 4+) - sent only while the view is open:
 *   {"type":"players","open":true|false}
 *   {"type":"players","data":true,"track":"..","session":n,"sessionState":n,"sessionLaps":n,"list":[{num,pos,best,last,laps,penalty,state,pit,name,bike}]}
 *   {"type":"players","line":[x,y,...],"sf":m,"len":m}      the track's centerline (meters), start / finish along it, its length
 *   {"type":"players","pos":[[num, trackPos 0..1 (S/F relative), crashed], ...]}   about 10 per second
 * Nothing is drawn while it is closed: the map is built once per track and only the dots move (attributes, no re-layout).
 * The map follows MXBMRP3's track map (Thomas, github.com/thomas4f/mxbmrp3): centerline from the segments, positions S/F-relative.
 * Keys: Up / Down choose a rider (he is highlighted on the map), Enter / @ opens the game's chat with "@#<number> " in front, Esc / Tab close.
 * Pad: D-pad up / down, A message (on-screen keyboard), B close.
 * CSS hooks: #mx-players .pv-head .pv-title .pv-sub .pv-body .pv-list .pv-row(.sel .me) .pv-av .pv-map .pv-track .pv-dot(.sel .crash)
 *   .pv-dm .pv-dm-to .pv-dm-input .pv-foot; theme variables --pv-back, --pv-text, --pv-head-back, --pv-sel, --pv-sel-text, --pv-line
 */
(function (root) {
  "use strict";
  var pauseMode = false;   // shown with the pause menu of a multiplayer track (no keys / pad of its own - the menu keeps them)
  var pauseMode = false;   // shown with the pause menu of a multiplayer track (no keys / pad of its own - the menu keeps them)
  var el = null, loader = 4, open = false, list = [], track = "", sel = 0, line = null, sf = 0, len = 0, cum = null, dots = {}, last = {}, typing = false, prev = 0, armed = false, sent = 0;
  var PAD = { up: 0x1, down: 0x2, left: 0x4, right: 0x8, a: 0x1000, b: 0x2000, x: 0x4000 };   // (XInput: left / right = the voice range)
  var SAMPLE = null;   // editor / preview sample (app.js applySample)

  function esc(s) { return String(s === undefined ? "" : s).replace(/[&<>"]/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]; }); }
  function post(m) { if (root.chrome && root.chrome.webview) root.chrome.webview.postMessage(m); }
  function cfg() { return (root.MXBChat && root.MXBChat.cfg()) || {}; }
  function ic(n) { return root.MXBPad ? root.MXBPad.icon(n) : "<b>" + n.toUpperCase() + "</b>"; }
  function time(ms) {
    if (!(ms > 0)) return "-";
    var m = Math.floor(ms / 60000), s = (ms % 60000) / 1000;
    return m + ":" + (s < 10 ? "0" : "") + s.toFixed(3);
  }
  function penalty(ms) { return ms > 0 ? "+" + (ms / 1000).toFixed(ms % 1000 ? 1 : 0) + " s" : ""; }
  function sorted() {   // by position (riders without one at the end, by number)
    return list.slice().sort(function (a, b) { return (a.pos || 999) - (b.pos || 999) || a.num - b.num; });
  }
  function color(r, i) { var c = root.MXBChat && root.MXBChat.color(r.num); return c || "hsl(" + Math.round((i * 137.508 + 200) % 360) + ", 80%, 60%)"; }
  function avatar(r) {
    var info = root.MXBChat && root.MXBChat.rider(r.num);
    if (info && info.avatar) return '<img class="pv-av" alt="" src="' + info.avatar + '">';
    return '<span class="pv-av pv-av-none">' + esc((r.name || "?").charAt(0).toUpperCase()) + "</span>";
  }

  // ---- track map: the centerline as one path, the riders as dots placed along it (cumulative length of the polyline)
  function buildLine(pts) {
    line = pts && pts.length >= 4 ? pts : null; cum = null;
    if (!line) return;
    cum = [0];
    for (var i = 2; i < line.length; i += 2) cum.push(cum[cum.length - 1] + Math.hypot(line[i] - line[i - 2], line[i + 1] - line[i - 1]));
  }
  function at(tpos) {   // trackPos (0..1 from start / finish) -> map point
    var total = cum[cum.length - 1], L = len > 0 ? len : total;
    var m = ((tpos * L + sf) % L + L) % L * (total / L);
    var lo = 0, hi = cum.length - 1;
    while (hi - lo > 1) { var mid = (lo + hi) >> 1; if (cum[mid] <= m) lo = mid; else hi = mid; }
    var f = cum[hi] > cum[lo] ? (m - cum[lo]) / (cum[hi] - cum[lo]) : 0;
    return [line[lo * 2] + (line[hi * 2] - line[lo * 2]) * f, -(line[lo * 2 + 1] + (line[hi * 2 + 1] - line[lo * 2 + 1]) * f)];
  }
  function mapHtml() {
    if (!line || cfg().pvmap === 0) return '<div class="pv-nomap">' + (cfg().pvmap === 0 ? "" : "No track data yet") + "</div>";
    var x0 = Infinity, x1 = -Infinity, y0 = Infinity, y1 = -Infinity, d = "";
    for (var i = 0; i < line.length; i += 2) {
      var x = line[i], y = -line[i + 1];
      x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y);
      d += (i ? "L" : "M") + x.toFixed(1) + " " + y.toFixed(1);
    }
    var pad = Math.max(x1 - x0, y1 - y0) * 0.06, w = x1 - x0 + 2 * pad, h = y1 - y0 + 2 * pad, k = Math.max(w, h) / 100;   // k: 1 % of the map in meters
    var s = at(0);
    return '<svg class="pv-track" viewBox="' + [x0 - pad, y0 - pad, w, h].map(function (v) { return v.toFixed(1); }).join(" ") + '" preserveAspectRatio="xMidYMid meet" style="--k:' + k.toFixed(3) + '">' +
      '<path class="pv-track-edge" d="' + d + 'Z" style="stroke-width:' + (k * 2.6).toFixed(2) + '"/><path class="pv-track-line" d="' + d + 'Z" style="stroke-width:' + (k * 1.3).toFixed(2) + '"/>' +
      '<circle class="pv-sf" cx="' + s[0].toFixed(1) + '" cy="' + s[1].toFixed(1) + '" r="' + (k * 1.4).toFixed(2) + '"/><g class="pv-dots"></g></svg>';
  }
  function placeDots() {
    var g = el && el.querySelector(".pv-dots");
    if (!g || !cum) return;
    var svg = g.ownerSVGElement, k = parseFloat(svg.style.getPropertyValue("--k")) || 1, rows = sorted(), selNum = rows[sel] ? rows[sel].num : -1;
    rows.forEach(function (r, i) {
      var p = last[r.num];
      var c = dots[r.num];
      if (!p) { if (c) c.style.display = "none"; return; }
      if (!c || c.ownerSVGElement !== svg) {
        c = document.createElementNS("http://www.w3.org/2000/svg", "g"); c.setAttribute("class", "pv-dot");
        c.innerHTML = '<circle class="pv-dot-ring"/><circle class="pv-dot-fill"/><text class="pv-dot-num"></text>';
        g.appendChild(c); dots[r.num] = c;
      }
      var q = p.length > 3 && p[2] !== undefined && p[3] !== undefined ? [p[2], -p[3]] : at(p[0]), isSel = r.num === selNum;   // world x / z like MXBMRP3, else along the line
      c.style.display = "";
      var isMe = r.num === myNum();
      c.setAttribute("class", "pv-dot" + (isSel ? " sel" : "") + (isMe ? " me" : "") + (p[1] ? " crash" : ""));
      c.setAttribute("transform", "translate(" + q[0].toFixed(1) + " " + q[1].toFixed(1) + ")");
      var f = c.children[1], ring = c.children[0], t = c.children[2];
      // dots relative to the map (k = 1 % of it): small, the chosen one and you a little larger; you are labelled "YOU"
      f.setAttribute("r", (k * (isSel || isMe ? 1.5 : 1.1)).toFixed(2)); f.style.fill = color(r, i);
      ring.setAttribute("r", (k * (isSel || isMe ? 2.3 : 1.6)).toFixed(2));
      t.textContent = isMe ? "YOU" : isSel ? String(r.num) : ""; t.setAttribute("y", (-k * 3.4).toFixed(2)); t.style.fontSize = (k * 3.2).toFixed(2) + "px";
    });
    var top = dots[selNum]; if (top && top.parentNode) top.parentNode.appendChild(top);   // the chosen one on top
    // MXB TrackTalk: your voice range around your dot (meters = map units)
    var vr = window.MXBPluginHud && window.MXBPluginHud.ring(), me = vr && last[vr.num], rc = g.querySelector(".pv-voice-range");
    if (me && cfg().pvvoice !== 0 && vr.num === myNum()) {
      var mq = me.length > 3 && me[2] !== undefined && me[3] !== undefined ? [me[2], -me[3]] : at(me[0]);
      if (!rc) { rc = document.createElementNS("http://www.w3.org/2000/svg", "circle"); rc.setAttribute("class", "pv-voice-range"); g.insertBefore(rc, g.firstChild); }
      rc.setAttribute("cx", mq[0].toFixed(1)); rc.setAttribute("cy", mq[1].toFixed(1)); rc.setAttribute("r", String(vr.range));
      rc.style.strokeWidth = (k * 0.8).toFixed(2); rc.style.display = "";
    } else if (rc) rc.style.display = "none";
  }

  // ---- the view
  // the theme's table font (the game's main.fnt as vector font, or the theme's replacement). While the game font is still loading the
  // view stays invisible (at most 1.5 s), so it does not appear in Arial first and then change its look.
  function applyFont() {
    var tf = root.MXB && root.MXB.tableFont && root.MXB.tableFont();
    if (!tf || !el) return;
    el.style.setProperty("--pv-font", tf.family); el.style.setProperty("--pv-weight", tf.weight);
    if (tf.waiting && !el._fontWait && !el._fontShown) {
      el._fontWait = true; el.style.visibility = "hidden";
      setTimeout(function () { if (el._fontWait) { el._fontWait = false; el._fontShown = true; el.style.visibility = ""; } }, 1500);
    } else if (!tf.waiting) { el._fontWait = false; el._fontShown = true; el.style.visibility = ""; }
  }
  if (root.MXBFont && root.MXBFont.onReady) root.MXBFont.onReady(function () { if (open) applyFont(); });
  // your own race number: from the core (Online Services, {"type":"players","me":n}), else from MXB TrackTalk's card
  var meNum = -1;
  // MXB TrackTalk: the "Mic" column - riders in the voice room get a button that mutes them for you (the plugin keeps it per rider name,
  // the same as volume 0 on its "Riders" page); riders without TrackTalk show "-"
  function voiceOn() { var vr = root.MXBPluginHud && root.MXBPluginHud.ring(); return !!(vr && vr.voice); }
  function micCell(r, i) {
    var vr = root.MXBPluginHud && root.MXBPluginHud.ring();
    if (!vr || !vr.voice) return "";
    if (r.num === myNum() || vr.voice.indexOf(r.num) < 0) return '<span class="pv-mic"><i class="pv-mic-none">-</i></span>';
    var m = (vr.muted || []).indexOf(r.num) >= 0;
    return '<span class="pv-mic"><a class="pv-micb' + (m ? " off" : "") + '" data-i="' + i + '" title="' + (m ? "Unmute" : "Mute") + '"></a></span>';
  }
  function muteToggle(i) {
    var vr = root.MXBPluginHud && root.MXBPluginHud.ring(), who = sorted()[i];
    if (!vr || !vr.voice || !who || who.num === myNum() || vr.voice.indexOf(who.num) < 0 || !root.MXBPlugins || !root.MXBPlugins.event) return;
    vr.muted = vr.muted || [];
    var k = vr.muted.indexOf(who.num), mute = k < 0;
    if (mute) vr.muted.push(who.num); else vr.muted.splice(k, 1);
    root.MXBPlugins.event("tracktalk", { type: "set", id: "rv_" + who.num, value: mute ? 0 : 100 });
    rowsOnly();
  }
  function myNum() { if (meNum > 0) return meNum; var vr = window.MXBPluginHud && window.MXBPluginHud.ring(); return vr ? vr.num : -1; }
  function rowsHtml(rows) {
    return (rows.length ? rows.map(function (r, i) {
        var info = root.MXBChat && root.MXBChat.rider(r.num);
        return '<div class="pv-row' + (i === sel ? " sel" : "") + (r.num === myNum() ? " me" : "") + '" data-i="' + i + '"><span class="pv-pos">' + (r.pos || "-") + "</span>" +
          '<span class="pv-rider">' + avatar(r) + '<i class="pv-col" style="--c:' + color(r, i) + '"></i><span class="pv-name"><b>' + esc(r.name) + '</b> <span class="pv-num">#' + r.num + "</span>" +
          (info && info.persona && info.persona !== r.name ? '<small class="pv-steam">' + esc(info.persona) + "</small>" : "") + "</span></span>" +
          '<span class="pv-bike">' + esc(r.bike) + '</span><span class="pv-t">' + time(r.best) + '</span><span class="pv-t">' + time(r.last) + "</span>" +
          '<span class="pv-pen' + (r.penalty > 0 ? " on" : "") + '">' + (penalty(r.penalty) || "-") + "</span>" + micCell(r, i) + '<span class="pv-dmc"><a class="pv-dmb" data-i="' + i + '" title="Private message">@</a></span></div>';
      }).join("") : '<div class="pv-empty">' + (loader < 4 ? "The player view needs the full installer once (new loader) - download it from the MXB-UI page" : "No riders yet") + "</div>");
  }
  // with the pause menu: right below it (its real bottom - MXB-UI adds "Plugin settings" there), the body as high as the screen allows
  function placeBelowPause() {
    var st = document.getElementById("stage"), pd = document.querySelector('#generic .g-dlg[data-name="test_panel" i]');
    if (!st || !pd) return;
    var u = st.getBoundingClientRect().height / 900, bottom = 0;
    Array.prototype.forEach.call(pd.querySelectorAll(".g-item"), function (it) { var r = it.getBoundingClientRect(); if (r.height && r.bottom > bottom) bottom = r.bottom; });
    var top = Math.max(200, (bottom - st.getBoundingClientRect().top) / u + 14);
    el.style.setProperty("--pv-top", top.toFixed(0));
    el.style.setProperty("--pv-body-h", Math.max(160, Math.min(520, (900 - top - 24) / 0.9 - 70)).toFixed(0));
  }
  function render() {
    if (!el) { el = document.createElement("div"); el.id = "mx-players"; (document.getElementById("stage") || document.body).appendChild(el); }
    var shown = open || pauseMode;
    el.hidden = !shown;
    document.body.classList.toggle("pv-open", open);
    el.classList.toggle("pv-pause", pauseMode && !open);   // (with the pause menu: below it, smaller, no key hints)
    if (pauseMode && !open) placeBelowPause(); else { el.style.removeProperty("--pv-top"); el.style.removeProperty("--pv-body-h"); }
    if (!shown) { dots = {}; el.innerHTML = ""; return; }
    var c = cfg(), rows = sorted();
    if (sel >= rows.length) sel = Math.max(0, rows.length - 1);
    el.style.setProperty("--pv-scale", ((c.pvsize || 100) / 100).toFixed(2));
    el.classList.toggle("no-av", c.pvavatars === 0);
    el.classList.toggle("no-map", c.pvmap === 0);
    el.classList.toggle("pv-dark", getComputedStyle(document.documentElement).getPropertyValue("--game-colors").trim() === "dark");
    var head = '<div class="pv-head"><span class="pv-title">Online players</span><span class="pv-sub">' + esc(track) + "</span>" +
      '<span class="pv-count">' + rows.length + (rows.length === 1 ? " rider" : " riders") + "</span></div>";
    var table = '<div class="w-list pv-list"><div class="pv-row pv-th"><span class="pv-pos">Pos</span><span class="pv-rider">Rider</span><span class="pv-bike">Bike</span>' +
      '<span class="pv-t">Best lap</span><span class="pv-t">Last lap</span><span class="pv-pen">Penalty</span>' + (voiceOn() ? '<span class="pv-mic">Mic</span>' : "") + '<span class="pv-dmc">DM</span></div><div class="pv-rows">' + rowsHtml(rows) + "</div></div>";
    var vr = root.MXBPluginHud && root.MXBPluginHud.ring();
    var voice = vr ? '<div class="pv-voice"><span class="pv-voice-l">Voice range</span><button class="pv-vr" data-d="-5">\u2212</button><b class="pv-vr-v">' + vr.range +
      ' m</b><button class="pv-vr" data-d="5">+</button></div>' : "";   // (MXB TrackTalk: the ring on the map shows it live)
    var map = '<div class="w-list pv-map"><div class="pv-map-title">Track map</div>' + mapHtml() + voice + "</div>";
    var who = rows[sel];
    var dm = '<div class="pv-dm"><span class="pv-dm-to">' + (who ? "To " + esc(who.name) + " #" + who.num : "Private message") + "</span>" +
      '<span class="pv-dm-how">' + (who ? "Enter / @ opens the chat with <b>" + esc(prefix(who)) + "</b> in front - type and send as usual" : "") + "</span>" +
      '<input class="pv-dm-input" maxlength="90" placeholder="Private message">' + "</div>";
    var hint = function (i, t) { return '<span class="pad-hint">' + i + "<span>" + t + "</span></span>"; };
    var P = root.MXBPad, pad = P ? P.lastInput() === "pad" : padUsed;
    var k = function (t) { return P ? P.key(t) : "<kbd>" + t + "</kbd>"; };
    var foot = '<div class="pv-foot">' + (pad ? hint(ic("dpad"), "Select rider") + hint(ic("a"), "Private message") + (vr ? hint(ic("dpad"), "\u2190\u2192 Voice range") : "") + (voiceOn() ? hint(ic("x"), "Mute") : "") + hint(ic("b"), "Close")
      : hint(k("\u2191\u2193"), "Select rider") + hint(k("Enter"), "Private message") + (vr ? hint(k("\u2190\u2192"), "Voice range") : "") + (voiceOn() ? hint(k("M"), "Mute") : "") + hint(k("Esc"), "Close")) +
      '<span class="pv-tab">' + (pad ? padOpenHint(hint) : hint(k("Tab"), "Show / hide") + hint(k("Esc"), "Hold: show")) + "</span></div>";
    el.innerHTML = head + '<div class="pv-body">' + table + map + "</div>" + dm + foot;
    // the theme's tables: colours (--list-*) and font of the game's lists
    el.querySelectorAll(".w-list").forEach(function (l) { if (root.MXB && root.MXB.listColors) root.MXB.listColors(l); });
    applyFont();
    dots = {};
    placeDots();
    var r = el.querySelector(".pv-row.sel"); if (r && r.scrollIntoView) r.scrollIntoView({ block: "nearest" });
  }
  function rowsOnly() {   // a new list: only the rows, the count and the "To" label - the message field keeps its focus and text
    var box = el && el.querySelector(".pv-rows");
    if (!box) { render(); return; }
    var rows = sorted(); if (sel >= rows.length) sel = Math.max(0, rows.length - 1);
    var html = rowsHtml(rows);
    if (box._html !== html) { box._html = html; box.innerHTML = html; }
    var n = el.querySelector(".pv-count"); if (n) n.textContent = rows.length + (rows.length === 1 ? " rider" : " riders");
    var sub = el.querySelector(".pv-sub"); if (sub) sub.textContent = track;
    dmLabel(rows[sel]);
    placeDots();
  }
  function move(d) {
    var n = list.length; if (!n) return;
    sel = (sel + d + n) % n;
    var who = sorted()[sel];
    el.querySelectorAll(".pv-row.sel").forEach(function (x) { x.classList.remove("sel"); });
    var row = el.querySelector('.pv-row[data-i="' + sel + '"]'); if (row) { row.classList.add("sel"); if (row.scrollIntoView) row.scrollIntoView({ block: "nearest" }); }
    dmLabel(who);
    placeDots();
  }
  // the gamepad button that opens / closes the view (page "Players": pvpad 0 hold Menu, 1 Xbox / PS button, 2 View, 3 off)
  function padOpenHint(hint) {
    var m = cfg().pvpad | 0, P = root.MXBPad;
    if (m === 3) return "";
    if (m === 1) return hint(P && P.get() === "xbox" ? ic("guide") : '<span class="pad-ic">PS</span>', "Show / hide");
    if (m === 2) return hint(ic("view"), "Show / hide");
    return hint(ic("menu"), "Hold: show / hide");
  }
  function prefix(who) { return "@#" + who.num; }   // the game's private message: "@#7 Hello" (by race number - safer than the name)
  function dmLabel(who) {
    var to = el && el.querySelector(".pv-dm-to"), how = el && el.querySelector(".pv-dm-how");
    if (to) to.textContent = who ? "To " + who.name + " #" + who.num : "Private message";
    if (how) how.innerHTML = who ? "Enter / @ opens the chat with <b>" + esc(prefix(who)) + "</b> in front - type and send as usual" : "";
  }
  // keyboard / mouse: the game's own chat line, opened with "@#<number> " in front (the plugin closes the view, opens the chat and fills
  // it in) - an own text field cannot work while riding: the game reads the keyboard itself (T opens its chat, keys steer the bike).
  // Gamepad: the on-screen keyboard, the message goes out through the chat line.
  function startTyping() {
    var who = sorted()[sel];
    if (!who) return;
    if (padUsed && root.MXBOsk) {
      var inp = el && el.querySelector(".pv-dm-input");
      if (!inp) return;
      typing = true; inp.value = ""; el.querySelector(".pv-dm").classList.add("osk");
      root.MXBOsk.open({ input: inp, title: "To " + who.name + " #" + who.num, onClose: function () { if (inp.value) send(inp.value); else stopTyping(); } });
      return;
    }
    if (SAMPLE) {   // editor / preview: no game chat - say what happens in the game
      var how = el && el.querySelector(".pv-dm-how");
      if (how) { how.innerHTML = "In the game the chat opens now with <b>" + esc(prefix(who)) + " </b> already typed in (editor preview)"; how.classList.add("pv-flash"); setTimeout(function () { how.classList.remove("pv-flash"); dmLabel(sorted()[sel]); }, 2500); }
      return;
    }
    post("players\tdm\t" + prefix(who) + " ");
    open = false; render();
  }
  function stopTyping() { typing = false; var d = el && el.querySelector(".pv-dm"); if (d) d.classList.remove("osk"); }
  function send(text) {
    text = String(text || "").trim();
    var who = sorted()[sel];
    if (!text || !who) return;
    post("players\tsend\t" + prefix(who) + " " + text);
    sent = Date.now(); stopTyping();
    var dm = el && el.querySelector(".pv-dm"), ok = document.createElement("span"); ok.className = "pv-sent"; ok.innerHTML = "Sent &#10003;";
    if (dm) { var o = dm.querySelector(".pv-sent"); if (o) o.remove(); dm.appendChild(ok); setTimeout(function () { ok.remove(); }, 1500); }
  }
  function close() { SAMPLE = null; if (root.MXBOsk && root.MXBOsk.isOpen()) root.MXBOsk.drop(); if (typing) stopTyping(); open = false; render(); post("players\tclose"); }

  var padUsed = false;
  // MXB TrackTalk's voice range, changed here (5 m steps, 5..50): the plugin saves it, the ring follows at once
  function voiceStep(d) {
    var vr = root.MXBPluginHud && root.MXBPluginHud.ring(); if (!vr || !root.MXBPlugins || !root.MXBPlugins.event) return;
    var v = Math.max(vr.min || 5, Math.min(vr.max || 50, vr.range + d)); if (v === vr.range) return;
    vr.range = v; root.MXBPlugins.event("tracktalk", { type: "set", id: "range", value: v });
    var b = el && el.querySelector(".pv-vr-v"); if (b) b.textContent = v + " m";
    placeDots();
  }
  function key(vk) {   // keys from the plugin while the view is open (app.js onKey)
    if (!open) return false;
    if (root.MXBPad && vk !== 27) root.MXBPad.input("kbd");   // (Esc only closes: no key prompts for it)
    if (typing) return true;
    if (vk === 38) move(-1); else if (vk === 40) move(1);
    else if (vk === 37) voiceStep(-5); else if (vk === 39) voiceStep(5);
    else if (vk === 13 || vk === 32) { padUsed = false; startTyping(); }
    else if (vk === 77) muteToggle(sel);
    else if (vk === 27 || vk === 8) close();
    return true;
  }
  function pad(bits) {   // gamepad bits (nav.js hands them over while the view is open)
    if (!armed) { if (!bits) armed = true; prev = bits; return; }
    var p = bits & ~prev; prev = bits;
    if (!p) return;
    padUsed = true;
    if (p & PAD.up) move(-1); else if (p & PAD.down) move(1);
    else if (PAD.left && (p & PAD.left)) voiceStep(-5); else if (PAD.right && (p & PAD.right)) voiceStep(5);
    else if (p & PAD.a) startTyping();
    else if (p & PAD.x) muteToggle(sel);
    else if (p & PAD.b) close();
  }

  // the device changed (keyboard <-> pad, Xbox <-> PlayStation): only the hint line is drawn again
  function refoot() {
    if (!open || !el) return;
    render();
  }
  if (typeof document !== "undefined") { document.addEventListener("mxb-input", refoot); document.addEventListener("mxb-padkind", refoot); }
  if (typeof document !== "undefined") document.addEventListener("click", function (e) {
    if (!open || !e.target.closest) return;
    var vb = e.target.closest(".pv-vr"); if (vb) { voiceStep(+vb.dataset.d); return; }
    var mb = e.target.closest(".pv-micb"); if (mb) { sel = +mb.dataset.i; move(0); muteToggle(sel); return; }
    var b = e.target.closest(".pv-dmb"), row = e.target.closest(".pv-row[data-i]");
    if (row) { sel = +row.dataset.i; move(0); }
    if (b) { padUsed = false; startTyping(); }
  });

  // holding Esc / Menu-Options: "Opening player view..." with a circle that fills until the view opens (bottom centre; like the game's
  // reset circle). The plugin says when it starts (elapsed so far) and when it ends - the fill runs on its own in between.
  var holdEl = null;
  function holdUI(on, total, elapsed, label) {
    if (!holdEl) {
      holdEl = document.createElement("div"); holdEl.id = "mx-pvhold"; holdEl.hidden = true;
      holdEl.innerHTML = '<span class="pvh-ring"><span class="pvh-fill"></span></span><span class="pvh-text">Opening player view ...</span>';
      document.body.appendChild(holdEl);
    }
    var f = holdEl.querySelector(".pvh-fill");
    holdEl.querySelector(".pvh-text").textContent = label || "Opening player view ...";   // (the quick chat uses the same pill)
    clearTimeout(holdUI.timer);
    // while the key is held the pause menu (and the player list below it) stays hidden - it appears when the key is released early
    document.body.classList.toggle("pv-holding", !!on);
    if (!on) { holdEl.hidden = true; f.style.transition = "none"; return; }
    var t = Math.max(1, total || 1500), e = Math.min(t, elapsed || 0);
    if (e < 200) { holdUI.timer = setTimeout(function () { holdUI(true, t, 200, label); }, 200 - e); return; }   // (a tap shows no countdown)
    f.style.transition = "none"; f.style.setProperty("--p", (e / t).toFixed(3));
    holdEl.hidden = false;
    void f.offsetWidth;   // (start value drawn, then the fill runs to the end in the remaining time)
    f.style.transition = "--p " + (t - e) + "ms linear"; f.style.setProperty("--p", "1");
  }
  function msg(m) {
    if (m.type !== "players") return false;
    if (m.me !== undefined) { meNum = +m.me || -1; return true; }
    if (m.hold !== undefined) { holdUI(!!m.hold, m.total, m.elapsed, m.label); return true; }
    if (m.pause !== undefined) { pauseMode = !!m.pause && !SAMPLE; if (m.loader !== undefined) loader = m.loader; render(); }
    if (m.open !== undefined) {
      open = !!m.open && !SAMPLE; if (m.loader !== undefined) loader = m.loader;
      if (open) { armed = false; prev = 0; typing = false; }
      if (!open) { typing = false; }
      render();
      if (!open) return true;
    }
    if (m.line) { buildLine(m.line); sf = m.sf || 0; len = m.len || 0; if (open || pauseMode) render(); }
    if (m.list) {
      var selNum = sorted()[sel] ? sorted()[sel].num : null;
      list = m.list; track = m.track || "";
      var i = sorted().findIndex(function (r) { return r.num === selNum; }); if (i >= 0) sel = i;
      if (open || pauseMode) rowsOnly();
    }
    if (m.pos) { last = {}; m.pos.forEach(function (p) { last[p[0]] = [p[1], p[2], p[3], p[4]]; }); if (open || pauseMode) placeDots(); }   // (x / z: world position)
    return true;
  }

  // editor / preview: a sample session (tools/editor_states.py "players")
  function sample(s) {
    SAMPLE = s || null;
    if (!s) { if (open) { open = false; render(); } return; }
    list = s.list || []; track = s.track || ""; buildLine(s.line); sf = s.sf || 0; len = s.len || 0;
    last = {}; (s.pos || []).forEach(function (p) { last[p[0]] = [p[1], p[2]]; });
    sel = s.sel || 0; open = true; render();
  }

  root.MXBPlayers = { msg: msg, key: key, pad: pad, sample: sample, close: function () { if (open) close(); }, isOpen: function () { return open; }, typing: function () { return typing; } };
})(typeof window !== "undefined" ? window : globalThis);
