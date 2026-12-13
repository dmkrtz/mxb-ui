/* MXB-UI - own dialog "idd_mxbui_nowplaying": the "Now playing" note of the music module (bottom right).
 *
 * Built like the game's dialogs (items with type, rect, colors ...) and rendered by the generic renderer, so it looks
 * like the theme's own dialogs and themes arrange it with themes/<name>/dialogs/idd_mxbui_nowplaying.html (generated
 * by tools/own_dialogs.js - editable like the other dialogs). The controls are the game's replay controls (sprites
 * rwend / play / ffend, the timeline slider with r_box). Behaviour (when it shows, the buttons): music.js.
 *   MXBNowPlayingDialog.build({ title, artist, playing, source, t, d, cover }) -> dialog
 * Items: ID_BITMAP (panel), mxn_cover (image), mxn_title (source line), mxn_settings (icon settings-gear), mxn_track,
 *        mxn_artist, mxn_bar (darkbox behind the timeline), mxn_seek (timeline, 0..1000), mxn_time (elapsed), mxn_length,
 *        mxn_prev, mxn_toggle (icon play / pause - both the plugin's own "pause"), mxn_next, mxn_volbar + mxn_vol (volume 0..100)
 * And the MXB-UI settings bar of the main menu (own dialog idd_mxbui_bar, top right): the gear (MXB-UI's side menu: scene, music,
 * chat ...) and the music - while a song is loaded a strip with cover, "Now Playing", title, artist, Previous / Play-Pause / Next and
 * the volume, else a single button with a music note (starts the music). Items: mxb_gear, mxb_music | ID_BITMAP, mxb_cover,
 * mxb_head, mxb_title, mxb_artist, mxb_prev, mxb_toggle, mxb_next, mxb_volbar, mxb_vol, mxb_mute. Same surfaces and sprites as the
 * theme's own dialogs (themes replace the own icons --sprite-mx-gear / mx-music / mx-volume, see base.css).
 *   MXBNowPlayingDialog.bar({ music, song: {title, artist, playing, cover} | null, vol, sideOpen }) -> dialog
 */
(function (root) {
  "use strict";
  var T = { BUTTON: 1, SLIDER: 4, TEXT: 10, BITMAP: 11, DARKBOX: 12 };
  var NAME = "idd_mxbui_nowplaying", HANDLE = 0x7f00a005, BAR_NAME = "idd_mxbui_bar", BAR_HANDLE = 0x7f00a020;
  // top right (default: the MXB-Mods widget at the bottom keeps its full width) or bottom right, just above the game's bottom bar (870)
  var WIN = { x: 1176, y: 12, w: 414, h: 152 }, WIN_BOTTOM = { x: 1176, y: 710, w: 414, h: 152 };
  var R = function (x, y, w, h) { return [x / 1600, (x + w) / 1600, y / 900, (y + h) / 900]; };
  var FONT = { fs: 0.02222, font: "main.fnt", align: 0 };
  var BLACK = 0xFF000000, GRAY = 0xFF505050, LIGHT = 0xFFF0F0F0;
  function base(o) { return Object.assign({ hidden: 0, disabled: 0 }, FONT, o); }
  function text(name, txt, x, y, w, color, extra) { return base(Object.assign({ type: T.TEXT, name: name, text: txt, color: color, back: 0, px: 0.00125, py: 0, rect: R(x, y, w, 20) }, extra)); }
  // icon buttons: the replay page's sprites (56 x 32: normal / mouse over / pressed); "settings-gear" and "pause" are the plugin's own
  // (web/base.css, themes can restyle it)
  function iconButton(name, sprite, x, y, bw, bh, tip) {
    return base({ type: T.BUTTON, name: name, text: "", on: 0, s1: sprite + "1.tga", s2: sprite + "2.tga", s3: sprite + "3.tga",
      c1: LIGHT, c2: LIGHT, c3: LIGHT, px: 0, py: 0, align: 2, rect: R(x, y, bw, bh), tooltip: tip });
  }
  var SOURCE = { local: "My music", youtube: "YouTube", spotify: "Spotify" };
  function clock(s) { s = Math.max(0, Math.floor(+s || 0)); return Math.floor(s / 60) + ":" + ("0" + (s % 60)).slice(-2); }
  // layout ( mockup): cover left; source line + gear top right; title, artist; timeline over the text
  // column with the elapsed time left and the length right below it; the transport buttons centred under it
  function build(o) {
    o = o || {};
    var w = o.pos === 1 ? WIN_BOTTOM : WIN, c = 84, x = w.x + 12, y = w.y + 12, tx = x + c + 14, tw = w.x + w.w - 14 - tx, bw = 48, bh = 28;
    var d = +o.d || 0, t = Math.min(d, +o.t || 0), mid = tx + tw / 2, by = w.y + w.h - 12 - bh;
    var items = [
      base({ type: T.BITMAP, name: "ID_BITMAP", sprite: "dialog440x470.tga", rect: R(w.x, w.y, w.w, w.h) }),
      base({ type: T.BITMAP, name: "mxn_cover", url: o.cover || "", rect: R(x, y, c, c) }),
      text("mxn_title", "NOW PLAYING" + (SOURCE[o.source] ? "  -  " + SOURCE[o.source] : ""), tx, y - 2, tw - 50, GRAY, { fs: 0.01556 }),
      iconButton("mxn_settings", "settings-gear", w.x + w.w - 12 - 42, y - 4, 42, 24, "Music settings (F8 menu, page Music)"),
      text("mxn_track", String(o.title || "-"), tx, y + 18, tw, BLACK),
      text("mxn_artist", String(o.artist || ""), tx, y + 40, tw, GRAY),
      base({ type: T.DARKBOX, name: "mxn_bar", color: 0xFF6E6E6E, rect: R(tx, y + 70, tw, 6) }),
      base({ type: T.SLIDER, name: "mxn_seek", count: 1000, value: d > 0 ? Math.round(t / d * 1000) : 0, s1: "r_box.tga", knob: 0.0125,
             readonly: d > 0 ? 0 : 1, rect: R(tx, y + 67, tw, 12), tooltip: "Drag to jump in the song" }),
      text("mxn_time", d > 0 ? clock(t) : "", tx, y + 82, 80, GRAY, { fs: 0.01889 }),
      text("mxn_length", d > 0 ? clock(d) : "", tx + tw - 80, y + 82, 80, GRAY, { fs: 0.01889, align: 2 }),
      // the transport buttons at the left of the text column, the volume right of them
      iconButton("mxn_prev", "rwend", tx, by, bw, bh, "Previous song"),
      iconButton("mxn_toggle", o.playing === false ? "play" : "pause", tx + bw + 8, by, bw, bh, o.playing === false ? "Play" : "Pause"),
      iconButton("mxn_next", "ffend", tx + 2 * (bw + 8), by, bw, bh, "Next song"),
      base({ type: T.DARKBOX, name: "mxn_volbar", color: 0xFF6E6E6E, rect: R(tx + 3 * (bw + 8) + 14, by + bh / 2 - 3, tw - 3 * (bw + 8) - 14, 6) }),
      base({ type: T.SLIDER, name: "mxn_vol", count: 100, value: Math.max(0, Math.min(100, Math.round(+o.vol || 0))), s1: "r_box.tga", knob: 0.0125,
             rect: R(tx + 3 * (bw + 8) + 14, by + bh / 2 - 6, tw - 3 * (bw + 8) - 14, 12), tooltip: "Volume" + (o.vol != null ? ": " + Math.round(+o.vol) + " %" : "") })
    ];
    return { h: HANDLE, name: NAME, visible: 1, modal: 0, blocked: 0, own: true, chassis: true, items: items };   // chassis: the modals' surface
  }
  // ---- the settings bar of the main menu (top right; 1600 x 900 units): [music strip or note button] [gear]
  var BAR = { y: 9, h: 46, gear: 1546, note: 1494, x: 1088 };
  function square(name, sprite, x, tip, on) {
    return base({ type: T.BUTTON, name: name, text: "", on: on ? 1 : 0, s1: sprite + "1.tga", s2: sprite + "2.tga", s3: sprite + "3.tga",
      c1: LIGHT, c2: LIGHT, c3: LIGHT, px: 0, py: 0, align: 2, rect: R(x, BAR.y, BAR.h, BAR.h), tooltip: tip });
  }
  function bar(o) {
    o = o || {};
    var items = [square("mxb_gear", "mx-gear", BAR.gear, "MXB-UI: scene, music, chat ... (F8)", o.sideOpen)];
    var song = o.music && o.song && o.song.title ? o.song : null;
    if (o.music && !song) items.push(square("mxb_music", "mx-music", BAR.note, "Play music"));
    if (song) {
      var x0 = BAR.x, w = BAR.gear - 8 - x0, y = BAR.y, h = BAR.h, c = h - 8, tx = x0 + c + 12, tw = 168, bx = tx + tw + 8, bw = 30, bh = 24, by = y + (h - bh) / 2;
      var vx = bx + 3 * (bw + 4) + 10, vw = x0 + w - 34 - vx;
      items.push(base({ type: T.BITMAP, name: "ID_BITMAP", sprite: "dialog440x470.tga", rect: R(x0, y, w, h) }));
      items.push(base({ type: T.BITMAP, name: "mxb_cover", url: song.cover || "", rect: R(x0 + 4, y + 4, c, c) }));
      items.push(text("mxb_head", "Now Playing", tx, y + 2, tw, GRAY, { fs: 0.01222 }));
      items.push(text("mxb_title", String(song.title), tx, y + 14, tw, BLACK, { fs: 0.01667 }));
      items.push(text("mxb_artist", String(song.artist || ""), tx, y + 30, tw, GRAY, { fs: 0.01333 }));
      // (plain icons like the mockup - no boxes; themes colour them, see base.css / original-html)
      items.push(iconButton("mxb_prev", "mx-prev", bx, by, bw, bh, "Previous song"));
      items.push(iconButton("mxb_toggle", song.playing === false ? "mx-play" : "mx-pause", bx + bw + 4, by, bw, bh, song.playing === false ? "Play" : "Pause"));
      items.push(iconButton("mxb_next", "mx-next", bx + 2 * (bw + 4), by, bw, bh, "Next song"));
      items.push(base({ type: T.DARKBOX, name: "mxb_volbar", color: 0xFF8C8C8C, raw: 1, rect: R(vx, y + h / 2 - 2, vw, 4) }));
      items.push(base({ type: T.SLIDER, name: "mxb_vol", count: 100, value: Math.max(0, Math.min(100, Math.round(+o.vol || 0))), s1: "mx-knob.tga", knob: 0.00875,
        rect: R(vx, y + h / 2 - 6, vw, 12), tooltip: "Volume" + (o.vol != null ? ": " + Math.round(+o.vol) + " %" : "") }));
      items.push(base({ type: T.BUTTON, name: "mxb_mute", text: "", on: 0, s1: "mx-volume1.tga", s2: "mx-volume2.tga", s3: "mx-volume3.tga",
        c1: LIGHT, c2: LIGHT, c3: LIGHT, px: 0, py: 0, align: 2, rect: R(x0 + w - 30, y + (h - 26) / 2, 26, 26), tooltip: +o.vol > 0 ? "Mute" : "Sound on" }));
    }
    return { h: BAR_HANDLE, name: BAR_NAME, visible: 1, modal: 0, blocked: 0, own: true, chassis: true, items: items };
  }
  root.MXBNowPlayingDialog = { NAME: NAME, HANDLE: HANDLE, BAR_NAME: BAR_NAME, WIN: WIN, build: build, bar: bar };
  if (typeof module !== "undefined") module.exports = root.MXBNowPlayingDialog;   // node: editor build (tools/own_dialogs.js)
})(typeof window !== "undefined" ? window : globalThis);
