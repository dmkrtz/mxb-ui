/* MXB-UI music (optional module "Music", page side): between the plugin and the player iframe (web/player/, on its own
 * origin https://mxbplayer.example - YouTube's scripts run there, never in this page), and the "Now playing" note:
 * the own dialog idd_mxbui_nowplaying (nowplaying-dialog.js, bottom right, styled by the theme) with Prev / Play-Pause /
 * Next and "Settings" (opens the F8 menu on MXB-UI's page "Music").
 *   from the plugin: {"type":"music","lib":[{name,tracks}]}  the music folder
 *                    {"type":"music","cmd":...}              play / start / toggle / next / ... (to the player)
 *                    {"type":"music","np":{title,artist,playing,src}}   a new song of Spotify / YouTube in Edge
 *   to the plugin:   "music\t{json}"                          the player's state; {"cmd":"toggle"|"next"|"prev"} buttons
 */
(function (root) {
  "use strict";
  var PLAYER = "https://mxbplayer.example";
  var frame = null, ready = false, pending = [], lib = [], popup = true, lastKey = "";
  var np = null, npUntil = 0, npTimer = 0, npMode = 0, rerender = function () {};   // (npMode: 0 small note bottom left, 1 box top right, 2 box bottom right)
  // the MXB-UI settings bar of the main menu (top right, nowplaying-dialog.js bar): the gear and the music (the song with its buttons
  // and the volume while one is loaded, else a note button); vol: the player's volume (0..100, from the plugin), muted: the volume
  // before the speaker button muted it
  var vol = null, musicOn = false, muted = null, inMenu = false;
  // ---- the small "Now playing" note bottom left (the old UI's toast; default): fades in at a new song for a few seconds, never in the
  // way (no mouse). And "Spotify plays on another device" at the game start: take it over / leave it (buttons, 30 s)
  function tr(t) { return root.MXB && root.MXB.tr ? root.MXB.tr(t) : t; }
  var NOTE_ICON = '<svg viewBox="0 0 24 24"><path d="M9 18V5l12-2v13"/><circle cx="6" cy="18" r="3"/><circle cx="18" cy="16" r="3"/></svg>';
  function noteEl(id, cls) {
    var d = document.getElementById(id);
    if (!d) {
      d = document.createElement("div"); d.id = id; d.className = "mx-np-note " + (cls || "");
      d.innerHTML = '<i class="np-art">' + NOTE_ICON + '</i><div class="np-text"><small></small><b></b><span></span><div class="np-btns"></div></div>';
      document.body.appendChild(d);
    }
    return d;
  }
  function fillNote(d, head, title, sub, art) {
    d.querySelector("small").textContent = head; d.querySelector("b").textContent = title || ""; d.querySelector("span").textContent = sub || "";
    var a = d.querySelector(".np-art"); a.style.backgroundImage = art ? 'url("' + String(art).replace(/"/g, "%22") + '")' : ""; a.classList.toggle("img", !!art);
  }
  var toastTimer = 0, toastId = "";
  function showToast(s) {
    var d = noteEl("mx-np-toast", "");
    toastId = s.id || "";
    fillNote(d, tr("Now playing"), s.title, s.artist, coverOf(s));
    d.classList.remove("show"); void d.offsetWidth; d.classList.add("show");   // (restarts the fade when a song follows quickly)
    clearTimeout(toastTimer); toastTimer = setTimeout(function () { d.classList.remove("show"); }, 5500);
  }
  var askTimer = 0;
  function showAsk(text) {
    var d = noteEl("mx-np-ask", "np-ask"), i = String(text).indexOf(" - ");
    fillNote(d, tr("Spotify plays on another device"), i > 0 ? text.slice(0, i) : text, i > 0 ? text.slice(i + 3) : "", "");
    var b = d.querySelector(".np-btns"); b.innerHTML = "";
    [["takeover", "Take it over"], ["leave", "Leave it"]].forEach(function (x) {
      var k = document.createElement("button"); k.textContent = tr(x[1]);
      k.addEventListener("click", function () { d.classList.remove("show"); send("music\t" + JSON.stringify({ cmd: x[0] })); });
      b.appendChild(k);
    });
    // (at the game start the black curtain may still be over the menu: shown once it is gone)
    var cur = document.getElementById("mx-curtain");
    if (cur && cur.style.opacity === "1") { setTimeout(function () { showAsk(text); }, 600); return; }
    d.classList.add("show");
    clearTimeout(askTimer); askTimer = setTimeout(function () { d.classList.remove("show"); }, 30000);
  }
  function send(s) { if (root.chrome && root.chrome.webview) root.chrome.webview.postMessage(s); }
  function player() {
    if (frame) return frame;
    frame = document.createElement("iframe");
    frame.id = "mx-player";
    frame.setAttribute("allow", "autoplay; encrypted-media");
    frame.style.cssText = "position:fixed;left:-10000px;top:0;width:340px;height:340px;border:0;opacity:0;pointer-events:none";
    frame.src = PLAYER + "/player/index.html";
    document.body.appendChild(frame);
    return frame;
  }
  function toPlayer(c) {
    player();
    if (!ready) { pending.push(c); return; }
    frame.contentWindow.postMessage(c, PLAYER);
  }
  // ---- "Now playing": a new song shows it for a while (longer while the mouse is on it); while shown, its time runs on
  var SHOW_MS = /[?&]selftest/.test(location.search) ? 30000 : 7000;   // (self-test: its steps take ~9 s each)
  function hovered() { return !!document.querySelector('.g-dlg[data-name="idd_mxbui_nowplaying" i]:hover'); }
  function schedule() {
    clearTimeout(npTimer);
    npTimer = setTimeout(function tick() {
      if (!np || !np.shown) return;
      if (Date.now() < npUntil || hovered()) { if (np.playing) rerender(); npTimer = setTimeout(tick, 1000); return; }
      np.shown = false; rerender();
    }, 1000);
  }
  function now() {   // the song's time now (between the reports counted on)
    if (!np) return 0;
    return Math.min(np.d || 0, (np.t || 0) + (np.playing && np.at ? (Date.now() - np.at) / 1000 : 0));
  }
  var covers = {};   // own files: track -> cover (from the plugin: the file's own picture or the folder's cover.jpg)
  function coverOf(s) {
    if (s.cover) return s.cover;
    if (s.src === "youtube" && s.id) return "https://i.ytimg.com/vi/" + encodeURIComponent(s.id) + "/mqdefault.jpg";
    if (s.src === "local" && s.id) {
      if (covers[s.id] === undefined) { covers[s.id] = ""; send("music\t" + JSON.stringify({ cmd: "cover", id: s.id })); }
      return covers[s.id];
    }
    return np && np.id === s.id ? np.cover : "";
  }
  function onState(s) {
    if (!s.title) return;
    var key = (s.src || "") + "|" + s.title;
    var isNew = popup && s.playing && key !== lastKey && !document.body.classList.contains("mx-showcase");
    if (s.playing) lastKey = key;
    var was = np && np.shown;
    np = { title: s.title, artist: s.artist || "", playing: s.playing !== false, source: s.src || "", id: s.id || "", cover: coverOf(s),
           t: s.t != null ? +s.t : now(), d: s.d != null ? +s.d : (np ? np.d : 0), at: Date.now(), shown: was || isNew };
    if (isNew && npMode === 0) { np.shown = false; showToast(s); }   // (the small note bottom left - the box stays away)
    else if (isNew) { npUntil = Date.now() + SHOW_MS; schedule(); }
    if (np.shown || inMenu) rerender();   // (the settings bar of the main menu shows the song)
  }
  function onPos(p) {   // Spotify / Edge: the time (every few seconds)
    if (!np) return;
    np.t = +p.t || 0; np.d = +p.d || np.d; np.at = Date.now(); if (p.playing != null) np.playing = !!p.playing;
  }
  function onAct(name, action, value) {
    // the settings bar: the gear opens / closes MXB-UI's side menu (scene, music, chat ...), the note starts the music
    if (name === "mxb_gear") {
      if (root.MXBPlugins && root.MXBPlugins.isFloating()) root.MXBPlugins.closeFloat(); else if (root.MXBPlugins && root.MXBPlugins.openFor) root.MXBPlugins.openFor("mxb-ui", "scene");
      return true;
    }
    if (name === "mxb_music") { send("music\t" + JSON.stringify({ cmd: "toggle" })); return true; }
    if (name === "mxb_mute") { setVol(+vol > 0 ? 0 : (muted || 10), +vol > 0 ? vol : null); return true; }
    if ((name === "mxn_vol" || name === "mxb_vol") && action === "set") { setVol(+value || 0, null); return true; }   // (the volume slider)
    if (name === "mxb_prev" || name === "mxb_next" || name === "mxb_toggle") name = "mxn_" + name.slice(4);
    if (name === "mxn_prev" || name === "mxn_next" || name === "mxn_toggle") {
      send("music\t" + JSON.stringify({ cmd: name.slice(4) }));
      if (name === "mxn_toggle" && np) { np.t = now(); np.at = Date.now(); np.playing = !np.playing; rerender(); }
      npUntil = Math.max(npUntil, Date.now() + 4000); schedule();
      return true;
    }
    if (name === "mxn_seek" && action === "set" && np && np.d > 0) {   // the timeline: jump
      var sec = Math.round(+value / 1000 * np.d);
      np.t = sec; np.at = Date.now();
      send("music\t" + JSON.stringify({ cmd: "seek", v: sec }));
      npUntil = Math.max(npUntil, Date.now() + 4000); schedule();
      return true;
    }
    if (name === "mxn_settings") {
      if (np) np.shown = false;
      if (root.MXBPlugins && root.MXBPlugins.openFor) root.MXBPlugins.openFor("mxb-ui", "music");
      rerender();
      return true;
    }
    return true;
  }
  // the volume (whole percent): the plugin keeps it and tells the player; keep: the volume before muting (null = not muted)
  function setVol(v, keep) {
    vol = Math.max(0, Math.min(100, Math.round(+v || 0))); muted = keep;
    send("music\t" + JSON.stringify({ cmd: "vol", v: vol }));
    rerender();
  }
  // the main menu on the screen, nothing in front of it (no question, no pop-up, not the idle showcase)
  function mainMenu(st) {
    if (!st || !root.document || root.document.body.classList.contains("mx-showcase")) return false;
    var ds = (st.dialogs || []).filter(function (d) { return d.visible; });
    return ds.some(function (d) { return /^main_menu$/i.test(d.name || ""); }) && !ds.some(function (d) { return d.modal; });
  }
  // the dialogs for this render (app.js adds them to the own dialogs): the settings bar in the main menu, else the "Now playing" box
  function dialogs(st) {
    var D = root.MXBNowPlayingDialog; if (!D) return [];
    inMenu = mainMenu(st);
    var side = !!(root.MXBPlugins && root.MXBPlugins.isFloating());
    if (inMenu) {
      var b = D.bar({ music: musicOn, song: np, vol: vol, sideOpen: side }); b.onAct = onAct;
      return [b];
    }
    if (!np || !np.shown || npMode === 0 || (side && !(root.MXBPlugins.isSide && root.MXBPlugins.isSide()))) return [];
    var d = D.build(Object.assign({}, np, { t: now(), pos: npMode === 2 ? 1 : 0 })); d.onAct = onAct;
    return [d];
  }
  var lastSent = "";
  window.addEventListener("message", function (e) {
    if (e.origin !== PLAYER || !e.data || !e.data.mxbPlayer) return;
    var s = e.data.mxbPlayer;
    if (s.ready) { ready = true; pending.splice(0).forEach(toPlayer); return; }
    var n = Object.assign({}, s); delete n.t; delete n.d;   // (the time stays here: the plugin needs no report every second)
    var j = JSON.stringify(n); if (j !== lastSent || s.edge) { lastSent = j; send("music\t" + j); }
    if (!s.edge) onState(s);
  });
  function listOf(name) { for (var i = 0; i < lib.length; i++) if (lib[i].name === name) return lib[i]; return lib[0] || null; }
  function msg(m) {
    if (m.vol != null) { vol = +m.vol; if (inMenu) rerender(); }
    // (music on: the player frame at once - after a page reload (theme change) it plays on what played before, see player.js)
    if (m.on != null && !m.cmd) { musicOn = !!m.on; if (musicOn) player(); rerender(); }
    if (m.volume != null) vol = +m.volume;   // (play commands carry the volume)
    if (m.cmd === "volume" && m.v != null) vol = +m.v;
    if (m.lib) { lib = m.lib; return true; }
    if (!m.cmd && (m.vol != null || m.on != null)) return true;   // ({"cmd":"track","on":...} is a command for the player - riding)
    if (m.np) { onState(m.np); return true; }   // (Spotify / YouTube in Edge: the plugin reports a new song)
    if (m.pos) { onPos(m.pos); return true; }     // (Spotify / YouTube in Edge: the time)
    if (m.cover !== undefined && m.for) {
      covers[m.for] = m.cover; if (np && np.id === m.for) { np.cover = m.cover; if (np.shown) rerender(); }
      var tn = document.getElementById("mx-np-toast");   // (the note is showing this song: its picture arrived now)
      if (tn && toastId === m.for && m.cover) { var ta = tn.querySelector(".np-art"); ta.style.backgroundImage = 'url("' + String(m.cover).replace(/"/g, "%22") + '")'; ta.classList.add("img"); }
      return true;
    }
    if (m.ask) { showAsk(m.ask); return true; }   // (Spotify plays on another device at the game start: take it over?)
    if (!m.cmd) return true;
    if (m.popup != null && (m.cmd === "play" || m.cmd === "start")) popup = !!m.popup;
    if (m.cmd === "npmode") { npMode = +m.v === 1 ? 1 : +m.v === 2 ? 2 : 0; if (npMode === 0 && np) np.shown = false; rerender(); return true; }
    if (m.cmd === "popup") { popup = !!m.on; if (!popup && np) { np.shown = false; rerender(); } return true; }
    if (m.cmd === "stop" && np && np.source !== "spotify") { np = null; rerender(); }   // (stopped: the bar shows the note button again)
    if (m.cmd === "stop" && !frame) return true;
    var c = Object.assign({}, m); delete c.type;
    if ((c.cmd === "play" || c.cmd === "start" || c.cmd === "toggle") && c.src !== "youtube") c.list = listOf(c.local);
    toPlayer(c);
    return true;
  }
  root.MXBMusic = { msg: msg, dialogs: dialogs, bottom: function () { return npMode === 2; }, init: function (r) { rerender = r || rerender; } };
})(typeof window !== "undefined" ? window : globalThis);
