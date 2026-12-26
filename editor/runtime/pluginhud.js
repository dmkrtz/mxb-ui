/*
 * Live status cards of other plugins over the game (src/pluginhud.h; first user: MXB TrackTalk's "Proximity Chat").
 * The plugin describes its card; MXB-UI shows it as its own dialog idd_mxbui_pluginhud (pluginhud-dialog.js) - rendered like
 * the theme's modals and the music's "Now playing": chassis, game font, text colours, slider and buttons of the theme.
 * Messages from the plugin core:
 *   {"type":"pluginhud","id":"tracktalk","hud":"<json>"}   ""= card away
 *   {"type":"hudonly","on":true|false}                      the layer is shown only for the cards (riding): nothing else
 * Card JSON: {visible, title, icon:"mic", badge:{text,tone:"on|warn|off"}, slider:{label,value,min,max,unit},
 *             key:{key,text,active,icon}, rows:[{icon:"speaker",text}], hint}   (texts are drawn as text, never HTML)
 */
(function (root) {
  "use strict";
  var cards = {}, order = [], rerender = function () {};
  function msg(m) {
    if (m.type === "hudonly") { document.body.classList.toggle("mx-hudonly", !!m.on); rerender(); return true; }
    if (m.type === "voicecounts") {   // MXB TrackTalk riders per server (server browser): [[name, track, n], ...]
      var vc = {}; (m.list || []).forEach(function (e) { (vc[e[0]] = vc[e[0]] || []).push({ track: String(e[1] || ""), n: +e[2] || 0 }); });
      root.MXBVoiceCounts = { get: function (name, track) {
        var a = vc[name]; if (!a) return 0; if (a.length === 1) return a[0].n;
        var t = String(track || "").replace(/\s*\*$/, "").toLowerCase();   // (several servers with this name: by the track - " *" = content missing)
        for (var i = 0; i < a.length; i++) if (a[i].track.toLowerCase() === t) return a[i].n;
        return 0;
      } };
      rerender(); return true;
    }
    if (m.type !== "pluginhud") return false;
    var h = null; if (m.hud) { try { h = JSON.parse(m.hud); } catch (e) { h = null; } }
    var id = String(m.id || "");
    if (h) h.draw = m.draw !== false;   // (false: MXB-UI keeps the data - e.g. the TAB ring - but the plugin draws its card itself)
    if (h && h.kind === "voicelist") { voiceList(h.draw ? h : null); return true; }
    if (!h && id === "tracktalk-list") { voiceList(null); return true; }
    if (!h) { delete cards[id]; order = order.filter(function (x) { return x !== id; }); }
    else { cards[id] = h; if (order.indexOf(id) < 0) order.push(id); }
    rerender();
    return true;
  }
  // MXB TrackTalk's voice list in HTML (fixed style like the plugin's own drawing - the design, not the theme):
  // avatar (Steam picture of MXB-UI riders, else a helmet) with a green ring while speaking, name pill, status icon
  var vl = null;
  var SVG = {
    helmet: '<svg viewBox="0 0 24 24"><path fill="currentColor" d="M12 3C6.9 3 3 6.6 3 11.4c0 2 .7 3.8 1.9 5.2L6 18.2c.3.5.9.8 1.5.8H17c.8 0 1.4-.5 1.6-1.2l.6-2.2H21a1 1 0 0 0 1-1.2C21.2 8 17.2 3 12 3zm-1 6h8.2c.5 1 .9 2 1.1 3.1H11a1.5 1.5 0 0 1 0-3.1z"/></svg>',
    mic: '<svg viewBox="0 0 24 24"><rect x="8.5" y="2.5" width="7" height="12" rx="3.5" fill="currentColor"/><path d="M5 11.5a7 7 0 0 0 14 0M12 18.5v3M8.5 21.5h7" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"/></svg>',
    micoff: '<svg viewBox="0 0 24 24"><rect x="8.5" y="2.5" width="7" height="12" rx="3.5" fill="currentColor"/><path d="M5 11.5a7 7 0 0 0 14 0M12 18.5v3M8.5 21.5h7" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"/><path d="M3.5 3.5l17 17" stroke="#141414" stroke-width="5"/><path d="M3.5 3.5l17 17" stroke="currentColor" stroke-width="2" stroke-linecap="round"/></svg>',
    noconn: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><path d="M9 15l-1.5 1.5a3.2 3.2 0 0 1-4.5-4.5L6 9M15 9l1.5-1.5a3.2 3.2 0 0 1 4.5 4.5L18 15M4 4l16 16"/></svg>'
  };
  function voiceList(h) {
    if (!h || !h.visible || !h.rows || !h.rows.length) { if (vl) vl.hidden = true; return; }
    if (!vl) { vl = document.createElement("div"); vl.id = "mx-voicelist"; document.body.appendChild(vl); }
    vl.hidden = false;
    vl.className = "vl-c" + (h.corner | 0);
    vl.style.setProperty("--vl-scale", Math.max(0.5, Math.min(2, (h.size || 100) / 100)).toFixed(2));
    var html = "";
    h.rows.slice(0, 13).forEach(function (r) {
      var info = !r.self && root.MXBChat && root.MXBChat.rider(r.num), own = r.self && root.MXBChat && root.MXBChat.rider(r.num);
      var av = (info && info.avatar) || (own && own.avatar);
      var st = r.self ? (r.muted ? "micoff" : r.speaking ? "mic" : "micidle") : r.status === 2 ? "micoff" : r.status === 0 ? "noconn" : r.status === 3 ? "nolink" : "";
      var name = String(r.name || "").replace(/[&<>"]/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]; });
      html += '<div class="vl-row' + (r.self ? " vl-self" : "") + (r.muted ? " vl-muted" : "") + (r.speaking ? " vl-speak" : "") + (r.status === 0 && !r.self ? " vl-none" : "") + '">' +
        '<span class="vl-av">' + (av ? '<img alt="" src="' + av + '">' : SVG.helmet) + "</span>" +
        '<span class="vl-pill"><span class="vl-name">' + name + "</span>" + (st ? '<span class="vl-ico vl-' + st + '">' + SVG[st === "nolink" ? "noconn" : st === "micidle" ? "mic" : st] + "</span>" : "") + "</span></div>";
    });
    if (vl._html !== html) { vl.innerHTML = html; vl._html = html; }
  }
  // the dialogs for this render (app.js adds them to the own dialogs): only while riding, one per visible card
  function dialogs(st) {
    if (!root.MXBPluginHudDialog || !/^mtrack/i.test((st && st.page) || "")) return [];
    if (root.MXBPlayers && root.MXBPlayers.isOpen()) return [];   // (the TAB view is open: it has the voice range itself)
    var dark = getComputedStyle(document.documentElement).getPropertyValue("--game-colors").trim() === "dark";
    document.body.classList.toggle("ph-dark", dark);   // (own icons: light on dark themes)
    var out = [];
    order.forEach(function (id) {
      var c = cards[id]; if (!(c && c.visible && !c.kind && c.draw)) return;
      var d = root.MXBPluginHudDialog.build(c, out.length);
      // the card can be used (changing the range on the card did nothing): its slider sets the plugin's value
      // (slider.id, default "range" - MXB TrackTalk), in steps of 5; everything else stays a display
      d.onAct = function (name, action, value) {
        if (name === "phd_slider" && (action === "set" || action === "inc" || action === "dec") && c.slider && root.MXBPlugins && root.MXBPlugins.event) {
          var mn = +c.slider.min || 0, mx = +c.slider.max || 100, cur = +c.slider.value || mn;
          var v = action === "set" ? mn + (+value || 0) : cur + (action === "inc" ? 5 : -5);
          v = Math.max(mn, Math.min(mx, Math.round(v / 5) * 5));
          if (v !== cur) { c.slider.value = v; root.MXBPlugins.event(id, { type: "set", id: c.slider.id || "range", value: v }); rerender(); }
        }
        return true;
      };
      out.push(d);
    });
    return out.slice(0, 1);   // one card at a time for now (the first plugin's)
  }
  // MXB TrackTalk's range around your dot on the TAB map (players.js): {num, range} of the first card that gives one
  function ring() { for (var i = 0; i < order.length; i++) { var c = cards[order[i]]; if (c && c.map && c.map.num > 0 && c.map.range > 0) return c.map; } return null; }
  // after each render (app.js): the push-to-talk key of the card as its icon (keyboard key in the text colour / Xbox / PS button)
  // after each render: the card's rectangle (device pixels) to the plugin - while riding the mouse belongs to the card only there
  // (MXBMRP3 draws its own pointer into the game picture, under this layer: over the card MXB-UI's pointer is shown instead)
  var lastHrect = "";
  function reportRect() {
    var pn = document.querySelector('#generic .g-dlg[data-name="idd_mxbui_pluginhud" i] .g-item[data-item="ID_BITMAP" i]');
    var m = "0\t0\t0\t0";
    if (pn && pn.offsetParent) { var b = pn.getBoundingClientRect(), k = root.devicePixelRatio || 1; m = [b.left, b.top, b.width, b.height].map(function (v) { return Math.round(v * k); }).join("\t"); }
    if (m !== lastHrect) { lastHrect = m; try { root.chrome.webview.postMessage("hrect\t" + m); } catch (e) {} }
  }
  function decorate() {
    reportRect();
    var dl = document.querySelector('#generic .g-dlg[data-name="idd_mxbui_pluginhud" i]'); if (!dl || !root.MXBPad || !root.MXBPad.putIcon) return;
    var b = dl.querySelector('.g-item[data-item="phd_key" i]'); if (!b) return;
    var c = null; order.forEach(function (id) { if (!c && cards[id] && cards[id].visible && !cards[id].kind) c = cards[id]; });
    var k = c && c.key, html = k && root.MXBPlugins && root.MXBPlugins.keyIcon ? root.MXBPlugins.keyIcon({ vk: +k.vk || 0, pad: k.pad || "", text: k.key || "" }) : "";
    root.MXBPad.putIcon(b, html, "");
  }
  root.MXBPluginHud = { msg: msg, dialogs: dialogs, ring: ring, decorate: decorate, init: function (r) { rerender = r || rerender; } };
})(window);
