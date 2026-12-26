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
    if (name === "mxn_vol" && action === "set") { setVol(+value || 0, null); return true; }   // (the box's volume slider)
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
    return ds.some(function (d) { return /^main_menu$/i.test(d.name || ""); }) && (!ds.some(function (d) { return d.modal; }) || (root.MXBThemeEnv && root.MXBThemeEnv.keepWidgets()));
  }
  // ---- the MXB-UI settings bar of the main menu: real HTML (flex) in the look of the theme - its modal surface (--m-back, --m-round,
  // --m-shadow, --m-border, --m-text-color) and the game's table font; base.css #mx-bar. Fits its content: a long title is cut with "...",
  // nothing overlaps. Controller: the buttons are in the keyboard / pad navigation (nav.js), the volume like a slider (A, then left/right).
  // one icon set: line art on a 32 x 32 grid (live area 4..28), drawn as a 2.2 stroke with round ends and joins - base.css "#mx-bar svg".
  // Plugin buttons (SetMenuButton) are drawn the same way, so their path data is a line, not a filled shape.
  var ICON = {
    prev: '<svg viewBox="0 0 32 32"><path d="M9 8v16 M23.5 8.5v15L12 16z"/></svg>',
    next: '<svg viewBox="0 0 32 32"><path d="M23 8v16 M8.5 8.5v15L20 16z"/></svg>',
    play: '<svg viewBox="0 0 32 32"><path d="M11 7.5v17L25 16z"/></svg>',
    pause: '<svg viewBox="0 0 32 32"><path d="M11 8v16 M21 8v16"/></svg>',
    vol: '<svg viewBox="0 0 32 32"><path d="M5.5 13h4l6.5-5.5v17L9.5 19h-4z M20.5 12a5.5 5.5 0 0 1 0 8 M24 8.5a10.5 10.5 0 0 1 0 15"/></svg>',
    mute: '<svg viewBox="0 0 32 32"><path d="M5.5 13h4l6.5-5.5v17L9.5 19h-4z M20.5 11.5l8 9 M28.5 11.5l-8 9"/></svg>',
    note: '<svg viewBox="0 0 32 32"><path d="M12 22V8.5l12-3V19 M12 22a3 3 0 1 1-6 0a3 3 0 0 1 6 0z M24 19a3 3 0 1 1-6 0a3 3 0 0 1 6 0z"/></svg>',
    bell: '<svg viewBox="0 0 32 32"><path d="M7.5 22.5L10 19v-5a6 6 0 0 1 12 0v5l2.5 3.5z M13.2 26a3 3 0 0 0 5.6 0"/></svg>',
    gear: '<svg viewBox="0 0 32 32"><path d="M13.6 7.7 L13.8 4.7 L18.2 4.7 L18.4 7.7 L20.2 8.5 L22.4 6.5 L25.5 9.6 L23.5 11.8 L24.3 13.6 L27.3 13.8 L27.3 18.2 L24.3 18.4 L23.5 20.2 L25.5 22.4 L22.4 25.5 L20.2 23.5 L18.4 24.3 L18.2 27.3 L13.8 27.3 L13.6 24.3 L11.8 23.5 L9.6 25.5 L6.5 22.4 L8.5 20.2 L7.7 18.4 L4.7 18.2 L4.7 13.8 L7.7 13.6 L8.5 11.8 L6.5 9.6 L9.6 6.5 L11.8 8.5z M16 12.2a3.8 3.8 0 1 0 0 7.6a3.8 3.8 0 1 0 0-7.6z"/></svg>'
  };

  var bar = null;
  // other plugins' buttons (plugin API 5, SetMenuButton): the list from the loader {"type":"barbtns"}; drawn in front of the gear, a press goes back to the plugin
  var plugBtns = [];
  function barPlugBtns(b) {
    var key = JSON.stringify(plugBtns);
    if (b._pb === key) return;
    b._pb = key;
    var old = Array.prototype.slice.call(b.querySelectorAll(".mb-plug")), gear = b.querySelector(".mb-gear");
    // the same buttons: changed in place - the controller / keyboard focus stays on the button that was just pressed (a new element lost it)
    var same = old.length === plugBtns.length && plugBtns.every(function (p, i) { return old[i].getAttribute("data-ph") === String(p.h) && old[i].getAttribute("data-pid") === p.id; });
    if (!same) old.forEach(function (n) { n.remove(); });
    plugBtns.forEach(function (p, i) {
      var t = same ? old[i] : document.createElement("button");
      if (!same) { t.className = "mb-tile mb-plug"; t.setAttribute("mx-act", ""); t.setAttribute("data-ph", p.h); t.setAttribute("data-pid", p.id); b.insertBefore(t, gear); }
      t.classList.toggle("on", !!p.on);
      t.title = p.tip || "";
      if (t._icon !== p.icon) { t._icon = p.icon; t.innerHTML = '<svg viewBox="0 0 32 32">' + (p.icon ? '<path d="' + String(p.icon).replace(/"/g, "") + '"/>' : '<path d="' + "M16 11a5 5 0 1 0 0 10a5 5 0 1 0 0-10z" + '"/>') + '</svg>'; }
    });
  }
  // the plugins with a button learn whether the main menu's bar is there (event {"type":"menubar","on":bool}, API 5) - e.g. to end what the button started
  // on: the bar is there and nothing lies in front of it (some themes keep it visible under a question - there it counts as covered);
  // menu: the main menu is the screen at all, also under a question and in the idle showcase
  var barSent = {}, barState = '"on":false,"menu":false';
  function barTell(st) {
    if (st) {
      var ds = (st.dialogs || []).filter(function (d) { return d.visible; }), main = ds.filter(function (d) { return /^main_menu$/i.test(d.name || ""); })[0];
      barState = '"on":' + !!(inMenu && main && !main.blocked && !ds.some(function (d) { return d.modal; })) + ',"menu":' + !!main;
    }
    var seen = {};
    plugBtns.forEach(function (p) {
      seen[p.h] = 1;
      if (barSent[p.h] !== barState) { barSent[p.h] = barState; send("plugin\t" + p.h + '\t{"type":"menubar",' + barState + "}"); }
    });
    Object.keys(barSent).forEach(function (h) { if (!seen[h]) delete barSent[h]; });
  }
  // the free part of the main menu's picture (for the camera of plugin API 5, SetSceneFocus): the whole screen minus what lies over it. Four things count,
  // each as ONE rectangle: the open plugin window, the MXB-Mods strip, the menu's column and the bar. (Not every single item: an empty field or a row of the
  // window somewhere in the middle cut the picture in half.) Each one cuts one side off; of all the ways to do that, the one that leaves the most room.
  var areaSent = "", areaTimer = 0;
  function union(els, ok) {
    var u = null;
    Array.prototype.forEach.call(els, function (e) {
      var r = e.getBoundingClientRect();
      if (r.width < 4 || r.height < 4 || getComputedStyle(e).visibility === "hidden" || (ok && !ok(r))) return;
      u = u ? { l: Math.min(u.l, r.left), t: Math.min(u.t, r.top), r: Math.max(u.r, r.right), b: Math.max(u.b, r.bottom) } : { l: r.left, t: r.top, r: r.right, b: r.bottom };
    });
    return u;
  }
  function freeArea() {
    var W = window.innerWidth, H = window.innerHeight, best = null, room = 0;
    if (!W || !H) return null;
    var dlg = function (n) { return document.querySelectorAll('#generic .g-dlg[data-name="' + n + '" i] .g-item'); };
    var win = root.MXBPlugins && root.MXBPlugins.windowRect && root.MXBPlugins.windowRect();
    var list = [win, union(dlg("idd_mxbui_mods")), union(dlg("main_menu"), function (r) { return r.right < W * .5; }), bar && !bar.hidden && union(bar.children)].filter(Boolean);
    (function cut(i, a) {
      if (a.r - a.l < W * .15 || a.b - a.t < H * .15) return;
      while (i < list.length && (Math.min(list[i].r, a.r) - Math.max(list[i].l, a.l) < W * .004 || Math.min(list[i].b, a.b) - Math.max(list[i].t, a.t) < H * .004)) i++;   // (beside it already)
      if (i === list.length) {
        var w = a.r - a.l, h = a.b - a.t, s = Math.min(w, h * 1.6) * Math.sqrt(w * h);   // (room for something about as wide as a drone, then the larger one)
        if (s > room) { room = s; best = a; }
        return;
      }
      var o = list[i++];
      cut(i, { l: o.r, t: a.t, r: a.r, b: a.b }); cut(i, { l: a.l, t: a.t, r: o.l, b: a.b });
      cut(i, { l: a.l, t: o.b, r: a.r, b: a.b }); cut(i, { l: a.l, t: a.t, r: a.r, b: o.t });
    })(0, { l: 0, t: 0, r: W, b: H });
    if (!best) return null;   // (a window over nearly everything: the last free part stays)
    return [best.l / W, best.t / H, best.r / W, best.b / H].map(function (v) { return Math.round(Math.max(0, Math.min(1, v)) * 1000); });
  }
  function areaTell() {   // a moment after the drawing: the docked window has slid in
    if (areaTimer || !inMenu) return;
    areaTimer = setTimeout(function () {
      areaTimer = 0;
      var a = inMenu && freeArea(), m = a ? a.join("\t") : "";
      if (m && m !== areaSent) { areaSent = m; send("farea\t" + m); }
    }, 330);
  }
  window.addEventListener("resize", areaTell);
  function barAct(a) {
    if (a === "gear") { if (root.MXBPlugins && root.MXBPlugins.isFloating()) root.MXBPlugins.closeFloat(); else if (root.MXBPlugins && root.MXBPlugins.openFor) root.MXBPlugins.openFor("mxb-ui", "scene"); return; }
    if (a === "bell") { if (root.MXBMyReports) root.MXBMyReports.open(); return; }   // "My Reports": the replies to the player's reports (myreports.js)
    if (a === "note") { send("music\t" + JSON.stringify({ cmd: "toggle" })); return; }
    if (a === "mute") { setVol(+vol > 0 ? 0 : (muted || 10), +vol > 0 ? vol : null); return; }
    onAct("mxn_" + a, "press");
  }
  function barMake() {
    if (bar && bar.isConnected) return bar;
    var stage = document.getElementById("stage") || document.body;
    bar = document.createElement("div"); bar.id = "mx-bar";
    bar.innerHTML = '<div class="mb-music"><i class="mb-cover"></i><div class="mb-text"><small></small><b></b><span></span></div>' +
      '<div class="mb-ctrl"><button class="mb-btn" mx-act data-a="prev">' + ICON.prev + '</button><button class="mb-btn" mx-act data-a="toggle"></button>' +
      '<button class="mb-btn" mx-act data-a="next">' + ICON.next + '</button></div>' +
      '<div class="mb-vol" mx-act mx-step><input type="range" min="0" max="100" step="1" tabindex="-1"></div>' +
      '<button class="mb-btn mb-mute" mx-act data-a="mute"></button></div>' +
      '<button class="mb-tile mb-note" mx-act data-a="note">' + ICON.note + '</button>' +
      '<button class="mb-tile mb-bell" mx-act data-a="bell">' + ICON.bell + '<b class="mb-badge"></b></button>' +
      '<button class="mb-tile mb-gear" mx-act data-a="gear">' + ICON.gear + '</button>';
    bar.addEventListener("click", function (e) {
      var pb = e.target.closest && e.target.closest(".mb-plug");
      if (pb) { send("plugin\t" + pb.getAttribute("data-ph") + "\t" + JSON.stringify({ type: "button", id: pb.getAttribute("data-pid") })); return; }   // (API 5: to the plugin)
      var b = e.target.closest && e.target.closest("[data-a]"); if (b) barAct(b.getAttribute("data-a"));
    });
    var range = bar.querySelector(".mb-vol input");
    range.addEventListener("input", function () { bar.querySelector(".mb-vol").style.setProperty("--p", range.value + "%"); });
    range.addEventListener("change", function () { setVol(+range.value, null); });
    var vw = bar.querySelector(".mb-vol");
    vw._step = function (d) { setVol((+vol || 0) + (Math.abs(d) >= 10 ? d : d * 5), null); };   // (pad: 5 % per step, 10 with LT / RT)
    stage.appendChild(bar);
    return bar;
  }
  function barUpdate(show) {
    if (show && root.MXBModsWeb && root.MXBModsWeb.isOpen()) show = false;   // (the MXB-Mods browser has its own toolbar there - the bar lay over it)
    if (!show) { if (bar) bar.hidden = true; return; }
    var b = barMake(); b.hidden = false;
    var F = root.MXB && root.MXB.tableFont ? root.MXB.tableFont() : null;
    if (F) { b.style.fontFamily = F.family; b.style.fontWeight = F.weight; }
    var song = musicOn && np && np.title ? np : null;
    b.classList.toggle("has-song", !!song); b.classList.toggle("music-off", !musicOn);
    barPlugBtns(b);
    b.querySelector(".mb-gear").classList.toggle("on", !!(root.MXBPlugins && root.MXBPlugins.isFloating()));
    b.querySelector(".mb-gear").title = tr("MXB-UI: scene, music, chat ... (F8)");
    b.querySelector(".mb-note").title = tr("Play music");
    var bell = b.querySelector(".mb-bell"), newN = root.MXBMyReports ? root.MXBMyReports.unread() : 0;   // the bell: replies to my reports (unread number)
    bell.classList.toggle("has-new", newN > 0); bell.querySelector(".mb-badge").textContent = newN > 9 ? "9+" : newN ? String(newN) : "";
    bell.title = tr("My Reports") + (newN ? " (" + newN + " " + tr("new") + ")" : "");
    if (song) {
      var c = b.querySelector(".mb-cover"), art = song.cover || "";
      if (c._art !== art) { c._art = art; c.style.backgroundImage = art ? 'url("' + String(art).replace(/"/g, "%22") + '")' : ""; c.classList.toggle("img", !!art); }
      b.querySelector(".mb-text small").textContent = tr("Now Playing");
      b.querySelector(".mb-text b").textContent = song.title; b.querySelector(".mb-text b").title = song.title;
      b.querySelector(".mb-text span").textContent = song.artist || "";
      var t = b.querySelector('[data-a="toggle"]'), playing = song.playing !== false;
      if (t._p !== playing) { t._p = playing; t.innerHTML = playing ? ICON.pause : ICON.play; }
      t.title = tr(playing ? "Pause" : "Play");
      b.querySelector('[data-a="prev"]').title = tr("Previous song"); b.querySelector('[data-a="next"]').title = tr("Next song");
      var v = Math.max(0, Math.min(100, Math.round(+vol || 0))), r = b.querySelector(".mb-vol input");
      if (document.activeElement !== r) r.value = v;
      b.querySelector(".mb-vol").style.setProperty("--p", v + "%"); b.querySelector(".mb-vol").title = tr("Volume") + ": " + v + " %";
      var m = b.querySelector(".mb-mute"), mu = v === 0;
      if (m._m !== mu) { m._m = mu; m.innerHTML = mu ? ICON.mute : ICON.vol; }
      m.title = tr(mu ? "Sound on" : "Mute");
    }
  }
  // the dialogs for this render (app.js adds them to the own dialogs): the "Now playing" box; the settings bar is HTML (barUpdate)
  function dialogs(st) {
    var D = root.MXBNowPlayingDialog;
    inMenu = mainMenu(st);
    barUpdate(inMenu);
    barTell(st);
    areaTell();
    if (!D || inMenu) return [];
    var side = !!(root.MXBPlugins && root.MXBPlugins.isFloating());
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
  function plugButtons(list) { plugBtns = Array.isArray(list) ? list.slice(0, 16) : []; barTell(); if (inMenu) rerender(); }
  root.MXBMusic = { msg: msg, plugButtons: plugButtons, dialogs: dialogs, bottom: function () { return npMode === 2; }, init: function (r) { rerender = r || rerender; } };
})(typeof window !== "undefined" ? window : globalThis);
