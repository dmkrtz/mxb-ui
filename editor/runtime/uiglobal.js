/* MXB-UI - global UI parts from ui.ui: mouse pointer, tooltip, hint box ("guide").
 *
 * Settings (graphics, font, colors) are in themes/<theme>/ui.html (translated from ui.ui by tools/mnu2html.py;
 * if the file is missing: next theme in the chain from theme.json "extends", finally themes/original/ui.html). Position and timing like in the game (read from the game code, 03.12.2026):
 *   Tooltip  (FUN_140200310/FUN_140200200): appears when the mouse stays on the same element for 1 s, at the mouse position
 *            40.5 units lower (pointer height + 4.5); if it does not fit, above it or to the left. Padding 8, line spacing 9.
 *   Guide    (FUN_1401fa370): next to the center of the element, towards the screen center; arrow image (32 x 18) points at the
 *            element. Padding 14.4, distance 4.5 + 18.
 *   Pointer  (FUN_140200940): tip = mouse position, shadow offset by (0.003 width, 0.003/aspect ratio height).
 * Dimensions in units of the 1600 x 900 template. Look of the boxes: theme.css (.mx-tooltip, .mx-guide).
 */
(function () {
  "use strict";
  var THEME = window.MXB_THEME || "original";
  var cfg = { ratio: 16 / 9, pointer: null, tooltip: null, guide: null }, ready = false;
  var stage = function () { return document.getElementById("stage"); };
  var U = function () { return (stage().clientWidth || 1600) / 1600; };   // px per unit
  var overlay, tipEl, guideEl, arrowEl, lastState = null;

  function attrs(el) { var o = {}; if (el) for (var i = 0; i < el.attributes.length; i++) o[el.attributes[i].name] = el.attributes[i].value; return o; }
  function load() {
    window.MXBGeneric.themeChain().then(function (chain) { loadFrom(chain.map(function (th) { return "themes/" + th + "/ui.html"; })); });
  }
  function loadFrom(urls) {
    (function next(i) {
      if (i >= urls.length || !window.fetch) { ready = true; apply(); return; }
      fetch(urls[i]).then(function (r) { if (!r.ok) throw 0; return r.text(); }).then(function (html) {
        var t = document.createElement("template"); t.innerHTML = html; var d = t.content;
        var ui = attrs(d.querySelector("mx-ui")), m = /^(\d+):(\d+)$/.exec(ui.ratio || "");
        if (m) cfg.ratio = +m[1] / +m[2];
        cfg.pointer = attrs(d.querySelector("mx-pointer"));
        cfg.tooltip = attrs(d.querySelector("mx-tooltip"));
        cfg.guide = attrs(d.querySelector("mx-guide"));
        ready = true; apply();
      }).catch(function () { next(i + 1); });
    })(0);
  }
  function nums(v, n) { var a = String(v || "").trim().split(/\s+/).map(Number); while (a.length < n) a.push(a[a.length - 1] || 0); return a; }
  function setVars(el, o, keys) {
    keys.forEach(function (k) { if (o && o[k]) el.style.setProperty("--" + k, o[k]); else el.style.removeProperty("--" + k); });
  }

  // ---- Mouse pointer: graphic + shadow as CSS variables on #cursor (look in the theme)
  function applyPointer() {
    var c = document.getElementById("cursor"), p = cfg.pointer;
    if (!c || !p) return;
    var sv = window.MXBGeneric.util.spriteVar, sz = nums(p.size, 2);
    c.style.setProperty("--pointer", p.sprite ? sv(p.sprite) : "none");
    c.style.setProperty("--pointer-shadow", p.shadow ? sv(p.shadow) : "none");
    c.style.setProperty("--pointer-w", "calc(" + sz[0] + " * var(--u))");
    c.style.setProperty("--pointer-h", "calc(" + sz[1] + " * var(--u))");
    c.style.setProperty("--pointer-shadow-x", "calc(" + (0.003 * 1600) + " * var(--u))");
    c.style.setProperty("--pointer-shadow-y", "calc(" + (0.003 / cfg.ratio * 900).toFixed(3) + " * var(--u))");
    c.classList.add("sprite");
  }

  // ---- Box with text lines (tooltip and guide): lines separated by "/r" like in the game
  function lines(text) { return String(text || "").split("/r").filter(function (l, i, a) { return l !== "" || i < a.length - 1; }); }
  function fill(box, c, rows) {
    box.textContent = "";
    var u = U(), size = +(c["font-size"] || 18), font = (c.font || "data") + ".fnt";
    rows.forEach(function (t, i) {
      var l = document.createElement("div"); l.className = "row"; box.appendChild(l);
      window.MXBGeneric.util.label(l, { font: font, fs: size / 900, px: 0, py: 0, align: 0 }, t);
    });
    return rows.map(function (t) { return window.MXBFont.width(font, t, size * u) / u; });   // widths in units
  }
  function place(el, x, y, w, h) {
    var u = U();
    el.style.left = x * u + "px"; el.style.top = y * u + "px"; el.style.width = w * u + "px"; el.style.height = h * u + "px";
  }
  function rowsAt(box, x0, y0, pad, size, gap) {
    Array.prototype.forEach.call(box.children, function (r, i) { place(r, pad, pad + i * (size + gap), 0, size); r.style.width = ""; });
  }
  function ensure() {
    if (overlay && overlay.isConnected) return;
    overlay = document.createElement("div"); overlay.id = "mx-overlay"; stage().appendChild(overlay);
    guideEl = document.createElement("div"); guideEl.className = "mx-guide"; guideEl.hidden = true; overlay.appendChild(guideEl);
    arrowEl = document.createElement("div"); arrowEl.className = "mx-guide-arrow"; arrowEl.hidden = true; overlay.appendChild(arrowEl);
    tipEl = document.createElement("div"); tipEl.className = "mx-tooltip"; tipEl.hidden = true; overlay.appendChild(tipEl);
  }
  var t = function (id) { return id && window.MXB && window.MXB.t ? window.MXB.t(id) : ""; };

  // ---- Tooltip
  var hoverEl = null, hoverSince = 0, tipShown = false, mouse = { x: 0, y: 0 }, timer = 0;
  function onMove(e) {
    var r = stage().getBoundingClientRect(), u = U();
    mouse.x = (e.clientX - r.left) / u; mouse.y = (e.clientY - r.top) / u;
    var el = e.target && e.target.closest ? e.target.closest(".g-item") : null;
    if (el && !el._tip) el = null;
    if (el && el._tipHit && !el._tipHit(e)) el = null;   // (a list: only over its column header)
    if (el !== hoverEl) { hoverEl = el; hoverSince = Date.now(); hideTip(); clearTimeout(timer); if (el) timer = setTimeout(showTip, 1000); }
  }
  function hideTip() { tipShown = false; if (tipEl) tipEl.hidden = true; }
  function showTip() {
    if (!ready || !cfg.tooltip || !hoverEl || !hoverEl.isConnected) return;
    var text = t(hoverEl._tip); if (!text) return;
    ensure();
    var c = cfg.tooltip, size = +(c["font-size"] || 18), rows = lines(text), pad = 8, gap = 9;
    setVars(tipEl, c, ["color", "back", "border"]);
    var ws = fill(tipEl, c, rows), w = Math.max.apply(null, ws.concat([0]));
    var bw = w + 2 * pad, bh = rows.length * size + (rows.length - 1) * gap + 2 * pad;
    var x = mouse.x, y = mouse.y + 36 + 4.5;
    if (x + bw > 0.994 * 1600) x -= x + bw - 0.994 * 1600;
    if (900 - 0.006 * cfg.ratio * 900 < y + bh) y = mouse.y - 4.5 - bh;
    place(tipEl, x, y, bw, bh); rowsAt(tipEl, x, y, pad, size, gap);
    tipEl.hidden = false; tipShown = true;
  }

  // ---- Hint box: element named state.guide
  var guideQueued = false;
  function updateGuide(st) {
    if (!ready || !cfg.guide) return;
    ensure();
    var el = null;
    if (st && st.guide) {
      var want = String(st.guide).toLowerCase();
      el = Array.prototype.filter.call(document.querySelectorAll("#generic .g-item"), function (e) {
        return e.dataset.item && e.dataset.item.toLowerCase() === want && e.offsetParent !== null;
      })[0] || null;
    }
    var text = el ? t(el._guide) : "";
    if (!el || !text || !el._rect) { guideEl.hidden = arrowEl.hidden = true; guideEl._key = ""; return; }
    var r = el._rect, x1 = r[0] * 1600, x2 = r[1] * 1600, y1 = r[2] * 900, y2 = r[3] * 900;
    var key = [text, x1, x2, y1, y2, U()].join("|");
    if (guideEl._key === key && !guideEl.hidden) return;
    guideEl._key = key;
    var c = cfg.guide, size = +(c["font-size"] || 18), rows = lines(text), pad = 0.009 * 1600, gap = 9, gapV = 4.5, aw = 32, ah = 18;
    setVars(guideEl, c, ["color", "back", "border"]);
    var ws = fill(guideEl, c, rows), w = Math.max.apply(null, ws.concat([0]));
    var bw = w + 2 * pad, bh = rows.length * size + (rows.length - 1) * gap + 2 * (0.009 * cfg.ratio * 900);
    var cx = (x1 + x2) / 2, cy = (y1 + y2) / 2, right = cx >= 800, low = cy >= 450;
    var bx = right ? cx - bw : cx, by = low ? y1 - gapV - ah - bh : y2 + ah + gapV;
    var ax = right ? cx - aw : cx, ay = low ? y1 - gapV - ah : y2 + gapV;
    var arrow = c["arrow-" + (low ? "b" : "t") + (right ? "r" : "l")];
    place(guideEl, bx, by, bw, bh); rowsAt(guideEl, bx, by, pad, size, gap);
    place(arrowEl, ax, ay, aw, ah);
    arrowEl.style.setProperty("--arrow", arrow ? window.MXBGeneric.util.spriteVar(arrow) : "none");
    guideEl.hidden = false; arrowEl.hidden = !arrow;
  }

  function apply() { applyPointer(); if (lastState) updateGuide(lastState); }
  document.addEventListener("mousemove", onMove, true);
  document.addEventListener("mousedown", function () { hideTip(); clearTimeout(timer); }, true);
  window.addEventListener("resize", function () { if (guideEl) guideEl._key = ""; hideTip(); });
  if (window.MXBFont && window.MXBFont.onReady) window.MXBFont.onReady(function () { if (guideEl) guideEl._key = ""; apply(); });

  window.MXBGlobal = {
    config: function () { return cfg; },
    // (the hint box looks for its field once the page is complete, at the frame: the visibility check needs the layout - in the middle
    // of the render it forced an extra layout of the whole page)
    update: function (st) {
      lastState = st; if (hoverEl && !hoverEl.isConnected) { hoverEl = null; hideTip(); }
      if (!guideQueued) { guideQueued = true; requestAnimationFrame(function () { guideQueued = false; updateGuide(lastState); }); }
    }
  };
  load();
})();
