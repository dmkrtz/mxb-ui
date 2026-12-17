/* MXB-UI music player (optional module "Music"), in an iframe on https://mxbplayer.example (see index.html).
 * Ported from the old UI (ui/music.js local player, ui/youtube.js): own files from the music folder
 * (https://mxbmusic.example/<path>) and YouTube links (IFrame API). Fades everywhere (never abrupt), shuffle / repeat.
 * Commands from the page:  {cmd:"play"|"start", src, list:{name,tracks:[{t,u}]}, youtube, shuffle, repeat, volume, fade}
 *                          {cmd:"toggle"|"pause"|"resume"|"next"|"prev"|"stop"}, {cmd:"volume",v}, {cmd:"shuffle",on},
 *                          {cmd:"repeat",v}, {cmd:"fade",ms}, {cmd:"track",on}
 * State to the page:       {playing, title, artist, src, error, ytname, ytlink}
 * The page reloads (theme change, "Reload", an update): this frame goes with it. Every second it notes what plays (its own
 * storage) and a new player that finds a note of a few seconds ago plays on there - same song, same time, no new start.
 */
(function () {
  "use strict";
  var PAGE = "https://mxbui.example";
  var audio = document.getElementById("audio");
  var src = "", volume = 10, shuffle = true, repeat = "all", error = "";
  var queue = [], qi = 0, order = [], fadeId = 0, trackPaused = false;
  function post() {
    var s = state();
    parent.postMessage({ mxbPlayer: s }, PAGE);
  }
  function state() {
    if (src === "youtube") return yt.state();
    var t = queue[order[qi]];
    return { playing: !!(t && !audio.paused && !audio.ended), title: t ? t.t : "", artist: "", src: "local", error: error, id: t ? t.u : "",
             t: Math.floor(audio.currentTime || 0), d: Math.floor(isFinite(audio.duration) ? audio.duration : 0) };
  }
  // ---- volume ramps (quadratic, never abrupt)
  function ramp(get, setv, to, ms, then) {
    var id = ++fadeId, from = get(), t0 = performance.now();
    (function step() {
      if (id !== fadeId) return;
      var k = Math.min(1, (performance.now() - t0) / ms), e = to > from ? k * k : 1 - (1 - k) * (1 - k);
      setv(from + (to - from) * e);
      if (k < 1) setTimeout(step, 50); else if (then) then();
    })();
  }
  var aget = function () { return audio.volume * 100; }, aset = function (v) { audio.volume = Math.max(0, Math.min(1, v / 100)); };

  // ---- own files
  function mix() {   // the play order (Fisher-Yates with shuffle)
    order = queue.map(function (_, i) { return i; });
    if (shuffle) for (var i = order.length - 1; i > 0; i--) { var j = Math.floor(Math.random() * (i + 1)); var x = order[i]; order[i] = order[j]; order[j] = x; }
  }
  function playIndex(i, fade) {
    if (!queue.length) { error = "no music files in this playlist"; post(); return; }
    qi = (i + order.length) % order.length;
    var t = queue[order[qi]];
    error = "";
    audio.src = "https://mxbmusic.example/" + t.u;
    ++fadeId; aset(fade ? 0 : volume);
    audio.play().then(function () { if (fade) ramp(aget, aset, volume, 3500); }).catch(function (e) { error = "cannot play " + t.t; post(); });
    post();
  }
  function localNext(auto) {
    if (!queue.length) return;
    if (auto && repeat === "one") return playIndex(qi, false);
    if (auto && repeat === "off" && qi === order.length - 1) { post(); return; }
    if (qi === order.length - 1 && shuffle && order.length > 2) { mix(); return playIndex(0, false); }
    playIndex(qi + 1, false);
  }
  audio.addEventListener("ended", function () { localNext(true); });
  audio.addEventListener("error", function () { if (src === "local" && queue.length > 1) setTimeout(function () { localNext(false); }, 300); });
  audio.addEventListener("play", post); audio.addEventListener("pause", post);

  // ---- YouTube (IFrame API; ported from the old ui/youtube.js)
  var yt = (function () {
    var ready = null, player = null, jump = null, single = false, listId = "", link = "", fadeOnPlay = false, lastError = "", named = "";
    // after a page reload: the song of before plays on alone (resumed); its playlist follows when it ends / on Next (afterList = its link)
    var afterList = "", softIn = false;
    function parse(u) {
      u = String(u || "").trim(); var list = "", v = "";
      try {
        var x = new URL(u); list = x.searchParams.get("list") || ""; v = x.searchParams.get("v") || "";
        if (/(^|\.)youtu\.be$/.test(x.hostname)) v = x.pathname.slice(1, 12);
        var m = x.pathname.match(/\/(?:shorts|embed|live|v)\/([\w-]{11})/); if (m) v = m[1];
      } catch (e) { if (/^[\w-]{11}$/.test(u)) v = u; else if (/^(PL|OL|RD|UU|FL|LL)[\w-]{10,}$/.test(u)) list = u; }
      return { list: list, v: v };
    }
    function load() {
      if (ready) return ready;
      ready = new Promise(function (res) {
        if (window.YT && window.YT.Player) return res();
        window.onYouTubeIframeAPIReady = res;
        var s = document.createElement("script"); s.src = "https://www.youtube.com/iframe_api"; document.head.appendChild(s);
      }).then(function () {
        return new Promise(function (res) {
          player = new YT.Player("yt-host", { width: 320, height: 320,   // (YouTube wants at least 200 x 200)
            playerVars: { autoplay: 1, controls: 0, disablekb: 1, fs: 0, playsinline: 1, rel: 0, iv_load_policy: 3, origin: location.origin },
            events: { onReady: function () { player.setVolume(0); res(); }, onStateChange: onState, onError: onError } });
        });
      });
      return ready;
    }
    var get = function () { return player && player.getVolume ? player.getVolume() : 0; }, setv = function (v) { if (player) player.setVolume(v); };
    function onState(e) {
      var S = YT.PlayerState;
      if (e.data === S.PLAYING) {
        lastError = "";
        if (jump) {   // first play of a list: to the start video / a random one (still silent)
          player.setShuffle(shuffle);
          var ids = player.getPlaylist() || []; if (!ids.length) return;
          var j = jump; jump = null;
          var i = j.id ? ids.indexOf(j.id) : Math.floor(Math.random() * ids.length);
          if (i > 0 && i !== player.getPlaylistIndex()) { player.playVideoAt(i); return; }
        }
        if (fadeOnPlay) { fadeOnPlay = false; ramp(get, setv, volume, 4000); }
        if (softIn) { softIn = false; ramp(get, setv, volume, 500); }   // (resumed: silent until it really plays at its place)
      }
      if (e.data === S.ENDED && afterList) { var al = afterList; afterList = ""; api.play(al, false); post(); return; }   // (the resumed song ended: on with its playlist)
      if (e.data === S.ENDED && (single ? repeat !== "off" : repeat === "one")) { player.seekTo(0); player.playVideo(); }
      post();
    }
    function onError(e) {
      // 101 / 150 / 153: not allowed outside YouTube, 5: not playable here -> the plugin plays it on youtube.com in a
      // hidden Edge, with its playlist (as in the old UI)
      if ([5, 101, 150, 153].indexOf(e.data) >= 0) {
        var d = player.getVideoData ? player.getVideoData() || {} : {};
        lastError = ""; player.stopVideo();
        parent.postMessage({ mxbPlayer: { edge: { v: d.video_id || parse(link).v, list: listId } } }, PAGE);
        return;
      }
      lastError = { 2: "bad link", 100: "video not found" }[e.data] || "error " + e.data;
      if (!single) setTimeout(function () { player.nextVideo(); }, 400);
      post();
    }
    var api = {
      play: function (l, fade, startId) {
        var p = parse(l); if (!p.list && !p.v) { lastError = "not a YouTube link"; post(); return; }
        link = l; named = ""; afterList = "";
        load().then(function () {
          ++fadeId; player.setVolume(0);
          fadeOnPlay = fade !== false;
          if (!fadeOnPlay) setTimeout(function () { if (!fadeOnPlay) player.setVolume(volume); }, 300);
          single = !p.list; listId = p.list;
          if (p.list) { jump = startId ? { id: startId } : shuffle ? { random: true } : p.v ? { id: p.v } : null; player.loadPlaylist({ list: p.list, listType: "playlist", index: 0 }); }
          else { jump = null; player.loadVideoById(p.v); }
        });
      },
      state: function () {
        if (!player || !player.getPlayerState) return { playing: false, title: "", artist: "", src: "youtube", error: lastError };
        var d = player.getVideoData ? player.getVideoData() || {} : {};
        var s = { playing: player.getPlayerState() === YT.PlayerState.PLAYING, title: d.title || "", artist: d.author || "", src: "youtube", error: lastError, id: d.video_id || "",
                  t: Math.floor(player.getCurrentTime ? player.getCurrentTime() || 0 : 0), d: Math.floor(player.getDuration ? player.getDuration() || 0 : 0) };
        if (single && d.title && named !== d.title) { named = d.title; s.ytname = d.title; s.ytlink = link; }   // (a name for the history)
        return s;
      },
      // (pause / play: at once at the set volume - only the start fades in)
      toggle: function () { if (!player) return; if (this.state().playing) player.pauseVideo(); else { ++fadeId; fadeOnPlay = false; player.setVolume(volume); player.playVideo(); } },
      pause: function () { if (player) player.pauseVideo(); },
      resume: function () { if (!player) return; fadeOnPlay = true; player.setVolume(0); player.playVideo(); },
      next: function () { if (!player) return; if (afterList) { var al = afterList; afterList = ""; api.play(al, false); return; } player.nextVideo(); },
      prev: function () { if (!player) return; if (player.getCurrentTime() > 3) player.seekTo(0); else player.previousVideo(); },
      volume: function (v) { ++fadeId; fadeOnPlay = false; if (player) player.setVolume(v); },
      shuffle: function (on) { if (player && player.setShuffle) player.setShuffle(on); },
      repeat: function (m) { if (player && player.setLoop) player.setLoop(m !== "off"); },
      fadeOut: function (ms) { if (player && this.state().playing) ramp(get, setv, 0, ms, function () { player.pauseVideo(); }); },
      stop: function () { if (player) player.stopVideo(); },
      seek: function (sec) { if (player && player.seekTo) player.seekTo(sec, true); },
      // what plays, for the next player after a page reload / playing on from such a note
      note: function () { var d = player && player.getVideoData ? player.getVideoData() || {} : {}; return { link: link, list: listId, id: d.video_id || "", single: single }; },
      // the song of before, at its time - loaded alone (a playlist loaded again started with another song and, shuffled or long,
      // did not find the old one: "played another song after a theme change", reported 2026-12-13)
      resumeAt: function (n, t) {
        var p = parse(n.link), id = n.id || p.v; if (!id) return;
        link = n.link; named = n.single ? "" : "-";   // (no history entry for a song out of a playlist)
        load().then(function () {
          ++fadeId; fadeOnPlay = false; softIn = true; player.setVolume(0);
          listId = p.list; single = !p.list; jump = null; afterList = p.list ? n.link : "";
          player.loadVideoById({ videoId: id, startSeconds: Math.max(0, +t || 0) });
        });
      }
    };
    return api;
  })();

  function playing() { return state().playing; }
  function stopOther(next) { if (next !== "local") { audio.pause(); } if (next !== "youtube") yt.stop(); }
  window.addEventListener("message", function (e) {
    if (e.origin !== PAGE || !e.data || typeof e.data !== "object") return;
    var c = e.data;
    if (c.volume != null) volume = +c.volume;
    var starts = c.cmd === "play" || c.cmd === "start" || (c.cmd === "toggle" && !src);
    if (c.shuffle != null && starts) shuffle = !!c.shuffle;
    if (c.repeat && starts) repeat = c.repeat;
    switch (c.cmd) {
      case "toggle":
        if (!src) { c.cmd = "play"; /* nothing loaded yet: start the source */ }
        else { if (src === "youtube") yt.toggle();
               else if (audio.paused) { ++fadeId; aset(volume); audio.play().catch(function () {}); }   // (at once - only the start fades in)
               else audio.pause();
               break; }
        /* falls through */
      case "play": case "start":
        trackPaused = false;
        stopOther(c.src); src = c.src === "youtube" ? "youtube" : "local";
        if (src === "youtube") yt.play(c.youtube, c.fade, c.startId);
        else {
          queue = (c.list && c.list.tracks) || []; mix();
          if (c.startId) { var si = queue.findIndex(function (t) { return t.u === c.startId; }); if (si >= 0) { order.splice(order.indexOf(si), 1); order.unshift(si); } }   // (the start song first)
          playIndex(0, c.fade !== false);
        }
        break;
      case "pause": if (src === "youtube") yt.pause(); else audio.pause(); break;
      case "next": if (src === "youtube") yt.next(); else localNext(false); break;
      case "prev": if (src === "youtube") yt.prev(); else if (audio.currentTime > 3) audio.currentTime = 0; else playIndex(qi - 1, false); break;
      // (the plugin sends the new volume as "v" - it was read only as "volume": the setting never reached the player)
      case "volume": if (c.v != null) volume = Math.max(0, Math.min(100, +c.v || 0)); if (src === "youtube") yt.volume(volume); else { ++fadeId; aset(volume); } break;
      case "shuffle": shuffle = !!c.on; if (src === "youtube") yt.shuffle(shuffle); else if (queue.length) { var cur = order[qi]; mix(); var k = order.indexOf(cur); order.splice(k, 1); order.unshift(cur); qi = 0; } break;
      case "repeat": repeat = c.v || "all"; if (src === "youtube") yt.repeat(repeat); break;
      case "fade": if (src === "youtube") yt.fadeOut(c.ms || 1400); else if (!audio.paused) ramp(aget, aset, 0, c.ms || 1400, function () { audio.pause(); }); break;
      case "stop": ++fadeId; audio.pause(); yt.stop(); break;
      case "seek": if (src === "youtube") yt.seek(+c.v || 0); else if (audio.src) audio.currentTime = +c.v || 0; break;
      case "track":   // riding: pause; back in the menus: fade in again (only what was playing)
        if (c.on) { trackPaused = playing(); if (trackPaused) { if (src === "youtube") yt.fadeOut(600); else ramp(aget, aset, 0, 600, function () { audio.pause(); }); } }
        else if (trackPaused) { trackPaused = false; if (src === "youtube") yt.resume(); else { aset(0); audio.play().then(function () { ramp(aget, aset, volume, 3500); }).catch(function () {}); } }
        break;
    }
    setTimeout(post, 300);
  });
  setInterval(function () { var s = JSON.stringify(state()); if (s !== window.__last) { window.__last = s; post(); } save(); }, 1000);

  // ---- playing on after a page reload
  var KEY = "mxb-player-note";
  function save() {
    var st = state(), n = { at: Date.now(), playing: !!st.playing && !trackPaused, src: src, volume: volume, shuffle: shuffle, repeat: repeat, t: st.t || 0 };
    if (src === "youtube") n.yt = yt.note();
    else if (src === "local") { n.queue = queue; n.order = order; n.qi = qi; }
    try { localStorage.setItem(KEY, JSON.stringify(n)); } catch (e) {}
  }
  function resume() {
    var n = null; try { n = JSON.parse(localStorage.getItem(KEY) || "null"); } catch (e) {}
    if (!n || !n.playing || Date.now() - n.at > 8000) return;   // (only what played a moment ago: not after a game restart)
    volume = n.volume; shuffle = n.shuffle; repeat = n.repeat; src = n.src;
    if (src === "youtube" && n.yt && n.yt.link) yt.resumeAt(n.yt, n.t);
    else if (src === "local" && n.queue && n.queue.length) {
      queue = n.queue; order = n.order; qi = n.qi || 0;
      var t = queue[order[qi]]; if (!t) return;
      audio.src = "https://mxbmusic.example/" + t.u;
      audio.addEventListener("loadedmetadata", function seekOnce() { audio.removeEventListener("loadedmetadata", seekOnce); audio.currentTime = n.t || 0; }, { once: true });
      ++fadeId; aset(volume); audio.play().catch(function () {});
    }
    post();
  }
  resume();
  parent.postMessage({ mxbPlayer: { ready: true } }, PAGE);
})();
