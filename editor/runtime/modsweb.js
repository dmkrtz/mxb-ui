/* MXB-UI - the MXB-Mods browser in the game (the old UI's mxb-mods browser, with login and downloads).
 * The plugin shows https://mxb-mods.com in a window of its own inside the game (src/modsweb.h); this page draws only its toolbar
 * and the downloads, as the own dialog idd_mxbui_browser built from the game's elements (the theme draws it like every dialog),
 * and leaves the browser's area empty. While it is open the page shows nothing else.
 *   Toolbar: Back (closes it, also Esc), < >, Reload, Home, the page's title + address, "Open in browser".
 *   Downloads (a strip under the browser while there are any): name, progress, Cancel / Show in folder / x.
 * Opened by the MXB-Mods widget (mxbmods.js: a mod, "Browse mxb-mods.com").
 *   page -> "modsweb\topen\t<url>", "modsweb\trect\tx\ty\tw\th\tvw\tvh\tdpr" (CSS px), "modsweb\tcmd\t<...>", "modsweb\tdl\t<cancel|reveal|dismiss>\t<id>"
 *   plugin -> {"type":"modsweb",open,url,title,loading,back,forward}, {"type":"modsdl",id,name,state,received,total}
 */
(function (root) {
  "use strict";
  var T = { BUTTON: 1, TEXT: 10, BITMAP: 11, DARKBOX: 12 };
  var NAME = "idd_mxbui_browser", HANDLE = 0x7f00a008;
  var R = function (x, y, w, h) { return [x / 1600, (x + w) / 1600, y / 900, (y + h) / 900]; };
  var BLACK = 0xFF000000, GRAY = 0xFF505050, LIGHT = 0xFFF0F0F0, BAR = 0xFF6E6E6E, FILL = 0xFF283CF0;
  var st = { open: false, url: "", title: "", loading: false, back: false, forward: false }, dls = {}, order = [], rerender = function () {}, lastRect = "";
  function send(s) { try { root.chrome.webview.postMessage(s); } catch (e) {} }
  function base(o) { return Object.assign({ hidden: 0, disabled: 0, fs: 0.02222, font: "main.fnt", align: 0, px: 0.00125, py: 0 }, o); }
  function text(name, txt, x, y, w, color, extra) { return base(Object.assign({ type: T.TEXT, name: name, text: txt, color: color, back: 0, rect: R(x, y, w, 20) }, extra)); }
  function button(name, label, x, y, w, extra) {
    return base(Object.assign({ type: T.BUTTON, name: name, text: label, on: 0, s1: "button1.tga", s2: "button2.tga", s3: "button3.tga", c1: LIGHT, c2: LIGHT, c3: LIGHT,
      align: 2, px: 0.00625, py: 0.00556, rect: R(x, y, w, 28) }, extra));
  }
  function size(n) { n = +n || 0; return n >= 1048576 ? (n / 1048576).toFixed(1) + " MB" : n >= 1024 ? Math.round(n / 1024) + " KB" : n + " B"; }
  function addr(u) { return String(u || "").replace(/^https:\/\//, ""); }
  function build() {
    var x0 = 16, w = 1568, y0 = 10, items = [];
    items.push(base({ type: T.BITMAP, name: "ID_BITMAP", sprite: "dialog440x470.tga", rect: R(x0, y0, w, 48) }));
    items.push(button("mxw_close", "Back", x0 + 10, y0 + 10, 90, { tooltip: "Close the browser (Esc)" }));
    items.push(button("mxw_back", "<", x0 + 108, y0 + 10, 40, { disabled: st.back ? 0 : 1, tooltip: "Back" }));
    items.push(button("mxw_fwd", ">", x0 + 152, y0 + 10, 40, { disabled: st.forward ? 0 : 1, tooltip: "Forward" }));
    items.push(button("mxw_reload", "Reload", x0 + 200, y0 + 10, 96));
    items.push(button("mxw_home", "Home", x0 + 304, y0 + 10, 84));
    items.push(text("mxw_title", (st.loading ? "Loading ...  " : "") + (st.title || "MXB-Mods"), x0 + 404, y0 + 6, w - 404 - 330, BLACK, { fs: 0.02 }));
    items.push(text("mxw_addr", addr(st.url), x0 + 404, y0 + 26, w - 404 - 330, GRAY, { fs: 0.01556 }));
    items.push(button("mxw_ext", "Open in browser", x0 + w - 10 - 110 - 8 - 190, y0 + 10, 190, { tooltip: "Open this page in your default browser" }));
    items.push(button("mxw_x", "Close", x0 + w - 10 - 110, y0 + 10, 110, { tooltip: "Close the browser (Esc)" }));   // ("Close" top right)
    // the browser's area: an empty, transparent text item (only for its position); the downloads strip under it while there are any
    var shown = order.filter(function (id) { return dls[id]; }).slice(-3), strip = shown.length ? 64 : 0;
    var ay = y0 + 54, ah = 890 - ay - strip;
    items.push(base({ type: T.TEXT, name: "mxw_area", text: "", color: 0, back: 0, rect: R(x0, ay, w, ah) }));
    if (shown.length) {
      var sy = ay + ah + 6, cw = Math.floor((w - 8 * (shown.length - 1)) / 3);
      items.push(base({ type: T.BITMAP, name: "mxw_dlbg", sprite: "dialog440x470.tga", rect: R(x0, sy, w, 54) }));
      shown.forEach(function (id, i) {
        var d = dls[id], x = x0 + 10 + i * (cw + 8), p = d.total > 0 ? Math.min(1, d.received / d.total) : 0;
        var line = d.state === "done" ? "Done - " + size(d.received) : d.state === "canceled" ? "Canceled" : d.state === "failed" ? "Download failed" :
                   size(d.received) + (d.total > 0 ? " of " + size(d.total) : "");
        items.push(text("mxw_dln" + i, d.name, x, sy + 6, cw - 150, BLACK, { fs: 0.01778 }));
        items.push(text("mxw_dls" + i, line, x, sy + 28, cw - 150, GRAY, { fs: 0.01556 }));
        if (d.state === "progress") {
          items.push(base({ type: T.DARKBOX, name: "mxw_dlb" + i, color: BAR, rect: R(x, sy + 46, cw - 150, 4) }));
          items.push(base({ type: T.DARKBOX, name: "mxw_dlp" + i, color: FILL, rect: R(x, sy + 46, Math.max(1, Math.round((cw - 150) * p)), 4) }));
          items.push(button("mxw_dlc" + i, "Cancel", x + cw - 140, sy + 13, 100));
        } else {
          if (d.state === "done") items.push(button("mxw_dlr" + i, "Show", x + cw - 140, sy + 13, 100, { tooltip: "Show in the folder (Documents\\PiBoSo\\MX Bikes\\downloads)" }));
          items.push(button("mxw_dlx" + i, "x", x + cw - 34, sy + 13, 28, { tooltip: "Remove from the list" }));
        }
      });
    }
    var dlg = { h: HANDLE, name: NAME, visible: 1, modal: 0, blocked: 0, own: true, chassis: true, items: items };
    dlg.onAct = function (name) {
      var map = { mxw_close: "close", mxw_x: "close", mxw_back: "back", mxw_fwd: "forward", mxw_reload: "reload", mxw_home: "home", mxw_ext: "external" };
      if (map[name]) { send("modsweb\tcmd\t" + map[name]); return true; }
      var m = /^mxw_dl([crx])(\d)$/.exec(name);
      if (m) { var id = shown[+m[2]]; if (id) { send("modsweb\tdl\t" + { c: "cancel", r: "reveal", x: "dismiss" }[m[1]] + "\t" + id); if (m[1] === "x") { delete dls[id]; rerender(); } } return true; }
      return true;
    };
    return dlg;
  }
  // app.js: while open, the page shows only the toolbar (everything else would cover the browser - the HTML layer lies on top of it)
  function dialogs() { return st.open ? [build()] : []; }
  function isOpen() { return st.open; }
  // after each render: the browser's area in device pixels to the plugin (it places its window there)
  function place() {
    if (!st.open) { lastRect = ""; return; }
    var el = document.querySelector('#generic .g-dlg[data-name="' + NAME + '" i] .g-item[data-item="mxw_area" i]'); if (!el) return;
    // CSS pixels + the viewport + the scale: the plugin maps them onto the game window itself (any Windows scaling)
    var r = el.getBoundingClientRect(), k = root.devicePixelRatio || 1;
    var s = [r.left, r.top, r.width, r.height, root.innerWidth, root.innerHeight].map(function (v) { return v.toFixed(2); }).concat([k.toFixed(3)]).join("\t");
    if (s !== lastRect) { lastRect = s; send("modsweb\trect\t" + s); }
  }
  function open(url) { send("modsweb\topen\t" + (url || "https://mxb-mods.com/")); }
  function msg(m) {
    if (m.type === "modsweb") { st = m; rerender(); return true; }
    if (m.type === "modsdl") { if (!dls[m.id]) order.push(m.id); dls[m.id] = m; rerender(); return true; }
    return false;
  }
  root.MXBModsWeb = { NAME: NAME, dialogs: dialogs, isOpen: isOpen, place: place, open: open, msg: msg, init: function (r) { rerender = r || rerender; } };
})(window);
