/* MXB-UI - editor bridge. Only active with ?editor in the URL (the browser UI editor loads the runtime with it).
 * Lets the editor replace templates and CSS, load the player's own game assets, and select / move / resize elements.
 * Every template element (data-ed-id) can be picked - by position, not by pointer-events, so texts and images
 * (which are click-through in the game) work too. Themes with the flow layout (mxbui-original: .mxl-screen with Flexbox / Grid):
 * the elements inside it have no coordinates - dragging one moves it between its neighbours (order), the handles set its
 * width / height (--ww / --hh, template px); the editor's window shape (B.setShape) shows how the layout adapts.
 *   click = select, Ctrl+click = add/remove, drag on empty area or Ctrl+drag = selection rectangle, Alt+click = cycle
 *   through stacked elements, Shift while dragging = lock axis (resize: keep ratio), Alt while dragging = no snapping.
 * In the game this file does nothing.
 */
(function () {
  "use strict";
  if (!/[?&]editor(&|$)/.test(location.search)) return;
  var B = window.MXBEditorBridge = { onSelect: null, onMove: null, onKey: null, onContext: null, onZoom: null, onPan: null, transform: true, grid: 5, smart: true, showGrid: false };
  // Original graphics/fonts are published with the editor runtime (img/). Add ?noassets to preview without them.
  if (/[?&]noassets/.test(location.search) && !window.MXB_ASSETS) window.MXB_ASSETS = { img: {}, fonts: {}, strings: {}, placeholder: true };

  var sel = [], layer = null, drag = null, outlines = true, lastHit = null, insLine = null;
  var css = document.createElement("style");
  css.textContent =
    "body.mx-editor, body.mx-editor * { cursor: default !important; }" +
    // test mode: the theme's mouse pointer like in the game, the system pointer hidden
    "body.ed-test, body.ed-test * { cursor: none !important; }" +
    "body:not(.ed-test) #cursor { display: none !important; }" +
    "html[data-cur] body.mx-editor, html[data-cur] body.mx-editor * { cursor: var(--ed-cur) !important; }" +
    "#ed-layer .h[data-h=nw], #ed-layer .h[data-h=se] { cursor: nwse-resize !important; }" +
    "#ed-layer .h[data-h=ne], #ed-layer .h[data-h=sw] { cursor: nesw-resize !important; }" +
    "#ed-layer .h[data-h=n], #ed-layer .h[data-h=s] { cursor: ns-resize !important; }" +
    "#ed-layer .h[data-h=e], #ed-layer .h[data-h=w] { cursor: ew-resize !important; }" +
    "#ed-layer .h:hover { transform: scale(1.3); }" +
    "body.mx-editor.ed-outlines .g-dlg > [data-ed-id] { outline: calc(1px * var(--eds, 1)) dashed rgba(255,255,255,.25); outline-offset: calc(-1px * var(--eds, 1)); }" +
    "body.mx-editor.ed-outlines .g-dlg .mxl-screen [data-ed-id] { outline: calc(1px * var(--eds, 1)) dashed rgba(120,200,255,.28); outline-offset: calc(-1px * var(--eds, 1)); }" +
    "body.mx-editor.ed-outlines .g-dlg > .mxl-screen[data-ed-id] { outline: none; }" +
    "#ed-layer .ins { position: absolute; background: #2fd3ff; box-shadow: 0 0 calc(4px * var(--eds, 1)) #2fd3ff; }" +
    // the editor's window shape: the stage (and the flow layout's screens) as wide as the chosen shape, 900 high
    "body.mx-edframe #stage { width: var(--ed-w, 1600px); }" +
    "body.mx-edframe .mxl-screen { left: 15px !important; top: 15px !important; bottom: auto !important; width: var(--ed-w, 1600px) !important; height: 900px !important; }" +
    "body.mx-editor.ed-outlines .g-dlg[data-name=idd_home i] > [data-ed-id], body.mx-editor.ed-outlines .g-dlg.mx-modal > [data-ed-id] { outline: none; }" +
    "#ed-layer { position: absolute; inset: 0; z-index: 2000; pointer-events: none; }" +
    "#ed-layer.grid { background-image: linear-gradient(rgba(255,255,255,.12) calc(1px * var(--eds, 1)), transparent 0), linear-gradient(90deg, rgba(255,255,255,.12) calc(1px * var(--eds, 1)), transparent 0); }" +
    "#ed-layer .s { position: absolute; outline: calc(2px * var(--eds, 1)) solid #ff4d3a; }" +
    "#ed-layer .s.multi { outline-color: #ffb03a; }" +
    "#ed-layer .grp { position: absolute; outline: calc(1px * var(--eds, 1)) dashed #ff4d3a; }" +
    "#ed-layer .h { position: absolute; width: calc(10px * var(--eds, 1)); height: calc(10px * var(--eds, 1)); margin: calc(-5px * var(--eds, 1)) 0 0 calc(-5px * var(--eds, 1)); box-sizing: border-box; background: #ff4d3a; border: calc(2px * var(--eds, 1)) solid #fff; pointer-events: auto; }" +
    "#ed-layer .lab { position: absolute; transform: translateY(-100%); background: #ff4d3a; color: #fff; font: calc(11px * var(--eds, 1))/calc(16px * var(--eds, 1)) Segoe UI, Arial, sans-serif; padding: 0 calc(5px * var(--eds, 1)); white-space: nowrap; }" +
    "#ed-layer .gl { position: absolute; background: #2fd3ff; }" +
    "#ed-layer .mq { position: absolute; border: calc(1px * var(--eds, 1)) solid #2fd3ff; background: rgba(47,211,255,.12); }";
  document.head.appendChild(css);
  var user = document.createElement("style"); user.id = "ed-theme"; document.head.appendChild(user);   // after the theme link

  function stage() { return document.getElementById("stage"); }
  function U() { return (stage().clientHeight || 900) / 900; }   // (by the height: the stage can be wider than 16:9 - window shape)
  function roots() {   // dialog roots, bottom to top
    return Array.prototype.slice.call(document.querySelectorAll("#generic > .g-dlg")).sort(function (a, b) { return (+a.style.zIndex || 0) - (+b.style.zIndex || 0); });
  }
  function keyOf(el) { var r = el.closest(".g-dlg"); return { dlg: (r.dataset.name || "").toLowerCase(), id: el.getAttribute("data-ed-id") }; }
  function same(a, b) { return a.dlg === b.dlg && a.id === b.id; }
  function find(k) {
    var r = roots().filter(function (d) { return (d.dataset.name || "").toLowerCase() === k.dlg; })[0];
    return r ? r.querySelector('[data-ed-id="' + k.id + '"]') : null;
  }
  function visible(el) { var r = el.getBoundingClientRect(); return r.width > 0 && r.height > 0 && getComputedStyle(el).visibility !== "hidden"; }
  function rectU(el) {   // rendered box in template units
    var r = el.getBoundingClientRect(), s = stage().getBoundingClientRect(), u = U();
    return { x: (r.left - s.left) / u, y: (r.top - s.top) / u, w: r.width / u, h: r.height / u };
  }
  function all() {
    var out = [], z = 0;
    roots().forEach(function (root) {
      z++;
      Array.prototype.forEach.call(root.querySelectorAll("[data-ed-id]"), function (el, i) { if (visible(el) && !el.classList.contains("mxl-screen")) out.push({ el: el, z: z, i: i, r: rectU(el) }); });
    });
    return out;
  }
  var locked = {};   // "dlg|id" -> true (set by the editor)
  function isLocked(el) { var k = keyOf(el); return !!locked[k.dlg + "|" + k.id]; }
  function hits(x, y) {   // elements under the point: smallest first, then topmost
    return all().filter(function (o) { return !isLocked(o.el) && x >= o.r.x && x <= o.r.x + o.r.w && y >= o.r.y && y <= o.r.y + o.r.h; })
      .sort(function (a, b) { return (a.r.w * a.r.h - b.r.w * b.r.h) || (b.z - a.z) || (b.i - a.i); });   // same size: front layer first
  }
  function pointU(e) { var s = stage().getBoundingClientRect(), u = U(); return { x: (e.clientX - s.left) / u, y: (e.clientY - s.top) / u }; }
  function notify() { if (B.onSelect) B.onSelect(sel.slice()); }
  function vars(el) {   // template box: style vars, otherwise the rendered box (game position)
    var st = el.style, g = function (n) { var v = st.getPropertyValue(n); return v === "" ? null : parseFloat(v); };
    var v = { x: g("--x"), y: g("--y"), w: g("--w"), h: g("--h") };
    if (v.x === null || v.y === null || v.w === null || v.h === null) { var r = rectU(el); v = { x: r.x, y: r.y, w: r.w, h: r.h }; }
    return v;
  }
  // ---- flow layout: an element inside a .mxl-screen is placed by its container (Flexbox / Grid), not by coordinates
  function isFlow(el) { return !!(el && el.parentElement && el.parentElement.closest(".mxl-screen") && !el.classList.contains("mxl-screen")); }
  function pinned(el) { var p = getComputedStyle(el).position; return p === "absolute" || p === "fixed"; }   // (a background / logo laid over its group)
  function sizable(el) { return isFlow(el) && el.classList.contains("mxl-i"); }   // game placeholders: --ww / --hh in template px
  function siblingsOf(el) {   // the movable neighbours in the same container (own content of the theme and pinned ones stay out)
    return Array.prototype.filter.call(el.parentElement.children, function (c) { return c.hasAttribute("data-ed-id") && visible(c) && !pinned(c); });
  }
  function flowAxis(parent) {   // "x": a row, "y": a column (grids: by how the children lie)
    var cs = getComputedStyle(parent);
    if (cs.display.indexOf("flex") >= 0) return cs.flexDirection.indexOf("column") === 0 ? "y" : "x";
    var k = Array.prototype.filter.call(parent.children, visible);
    if (k.length > 1) { var a = rectU(k[0]), b = rectU(k[1]); return Math.abs(b.x - a.x) > Math.abs(b.y - a.y) ? "x" : "y"; }
    return "y";
  }
  function dropSpot(el, p) {   // where the dragged element would go: before which neighbour, and the line that shows it
    var sib = siblingsOf(el).filter(function (c) { return c !== el; }), ax = flowAxis(el.parentElement), before = null;
    for (var i = 0; i < sib.length; i++) { var r = rectU(sib[i]); if (ax === "x" ? p.x < r.x + r.w / 2 : p.y < r.y + r.h / 2) { before = sib[i]; break; } }
    var pr = rectU(el.parentElement), line;
    if (before) { var rb = rectU(before); line = ax === "x" ? { x: rb.x - 1, y: rb.y, w: 3, h: rb.h } : { x: rb.x, y: rb.y - 1, w: rb.w, h: 3 }; }
    else if (sib.length) { var rl = rectU(sib[sib.length - 1]); line = ax === "x" ? { x: rl.x + rl.w - 1, y: rl.y, w: 3, h: rl.h } : { x: rl.x, y: rl.y + rl.h - 1, w: rl.w, h: 3 }; }
    else line = { x: pr.x, y: pr.y, w: ax === "x" ? 3 : pr.w, h: ax === "x" ? pr.h : 3 };
    return { before: before, line: line };
  }
  function setBox(el, v) { var s = el.style; s.setProperty("--x", Math.round(v.x)); s.setProperty("--y", Math.round(v.y)); s.setProperty("--w", Math.round(v.w)); s.setProperty("--h", Math.round(v.h)); }

  // ---- overlay
  function px(v) { return v * U() + "px"; }
  function union(bs) { var x1 = Infinity, y1 = Infinity, x2 = -Infinity, y2 = -Infinity; bs.forEach(function (b) { x1 = Math.min(x1, b.x); y1 = Math.min(y1, b.y); x2 = Math.max(x2, b.x + b.w); y2 = Math.max(y2, b.y + b.h); }); return { x: x1, y: y1, w: x2 - x1, h: y2 - y1 }; }
  function label(el) { return el.getAttribute("item") || el.getAttribute("mx-item") || el.getAttribute("mx-text") || (typeof el.className === "string" && el.className.split(" ")[0]) || el.tagName.toLowerCase(); }
  function esc(s) { return String(s).replace(/[<>&"]/g, ""); }
  function draw(guides, marquee) {
    var st = stage(); if (!st) return;
    if (!layer) { layer = document.createElement("div"); layer.id = "ed-layer"; }
    if (layer.parentNode !== st) st.appendChild(layer);
    layer.classList.toggle("grid", !!B.showGrid);
    layer.style.backgroundSize = B.showGrid ? px(Math.max(5, B.grid)) + " " + px(Math.max(5, B.grid)) : "";
    var h = "", els = sel.map(find).filter(function (e) { return e && visible(e); }), boxes = els.map(rectU);
    boxes.forEach(function (b, i) {
      h += '<div class="s' + (boxes.length > 1 ? " multi" : "") + '" style="left:' + px(b.x) + ";top:" + px(b.y) + ";width:" + px(b.w) + ";height:" + px(b.h) + '"></div>';
      if (i === boxes.length - 1) h += '<div class="lab" style="left:' + px(b.x) + ";top:" + px(b.y) + '">' + esc(label(els[i])) + (boxes.length > 1 ? " +" + (boxes.length - 1) : "") +
        (isFlow(els[i]) ? "  " + Math.round(b.w) + "x" + Math.round(b.h) + "  (layout)" : "  " + Math.round(b.x) + "," + Math.round(b.y) + "  " + Math.round(b.w) + "x" + Math.round(b.h)) + "</div>";
    });
    if (boxes.length === 1 && B.transform && !(isFlow(els[0]) && !sizable(els[0]))) {
      var b = boxes[0];
      // layout elements: only width / height (right, bottom, corner) - their place comes from the container
      (isFlow(els[0]) ? [["e", 1, .5], ["se", 1, 1], ["s", .5, 1]] : [["nw", 0, 0], ["n", .5, 0], ["ne", 1, 0], ["e", 1, .5], ["se", 1, 1], ["s", .5, 1], ["sw", 0, 1], ["w", 0, .5]]).forEach(function (d) {
        h += '<div class="h" data-h="' + d[0] + '" style="left:' + px(b.x + b.w * d[1]) + ";top:" + px(b.y + b.h * d[2]) + '"></div>';
      });
    } else if (boxes.length > 1) {
      var g = union(boxes); h += '<div class="grp" style="left:' + px(g.x) + ";top:" + px(g.y) + ";width:" + px(g.w) + ";height:" + px(g.h) + '"></div>';
    }
    (guides || []).forEach(function (l) {
      h += l.v !== undefined ? '<div class="gl" style="left:' + px(l.v) + ';top:0;width:calc(1px * var(--eds, 1));height:100%"></div>' : '<div class="gl" style="top:' + px(l.h) + ';left:0;height:calc(1px * var(--eds, 1));width:100%"></div>';
    });
    if (marquee) h += '<div class="mq" style="left:' + px(marquee.x) + ";top:" + px(marquee.y) + ";width:" + px(marquee.w) + ";height:" + px(marquee.h) + '"></div>';
    if (insLine) h += '<div class="ins" style="left:' + px(insLine.x) + ";top:" + px(insLine.y) + ";width:" + px(insLine.w) + ";height:" + px(insLine.h) + '"></div>';
    layer.innerHTML = h;
  }
  var redraw = function () { setTimeout(function () { draw(); }, 60); };

  // ---- snapping: other elements' edges and centers + stage edges/center
  function snapLines(exclude) {
    var xs = [0, 800, 1600], ys = [0, 450, 900];
    all().forEach(function (o) {
      if (exclude.indexOf(o.el) >= 0 || o.r.w > 1500) return;   // full-screen panels are no useful targets
      xs.push(o.r.x, o.r.x + o.r.w / 2, o.r.x + o.r.w); ys.push(o.r.y, o.r.y + o.r.h / 2, o.r.y + o.r.h);
    });
    return { xs: xs, ys: ys };
  }
  function snapAxis(cands, lines, tol) {   // positions of the moving box (edges/center) -> best offset to a line
    var best = null;
    cands.forEach(function (c) { lines.forEach(function (l) { var d = l - c; if (Math.abs(d) <= tol && (best === null || Math.abs(d) < Math.abs(best.d))) best = { d: d, at: l }; }); });
    return best;
  }
  function gridSnap(v) { return B.grid > 1 ? Math.round(v / B.grid) * B.grid : Math.round(v); }

  // ---- API for the editor
  B.setTemplates = function (map) { window.MXB_TEMPLATE_OVERRIDE = map || {}; if (window.MXBGeneric.reloadTemplates) window.MXBGeneric.reloadTemplates(); redraw(); };
  var lastCss = null;
  function refreshFonts() { if (window.MXBFont && window.MXBFont.reset) window.MXBFont.reset(); if (window.MXBGeneric.reloadTemplates) window.MXBGeneric.reloadTemplates(); redraw(); }
  B.setCss = function (text) {
    if (text === lastCss) return;
    lastCss = text; user.textContent = text || "";
    refreshFonts();                                                                           // font variables may have changed
    if (document.fonts && document.fonts.ready) document.fonts.ready.then(refreshFonts);    // re-render once own fonts are loaded
  };
  B.setOptions = function (o) {
    if ("outlines" in o) { outlines = !!o.outlines; document.body.classList.toggle("ed-outlines", outlines); }
    if ("grid" in o) B.grid = Math.max(1, +o.grid || 1);
    if ("smart" in o) B.smart = !!o.smart;
    if ("showGrid" in o) B.showGrid = !!o.showGrid;
    if ("transform" in o) B.transform = !!o.transform;
    draw();
  };
  B.setSelection = function (list) { sel = (list || []).slice(); if (!sel.length && !drag) setCur(null); draw(); };
  B.getBoxes = function (list) {   // current boxes in template units (for align/distribute/nudge in the editor)
    return (list || sel).map(function (k) { var el = find(k); if (!el) return null; var v = vars(el); return { dlg: k.dlg, id: k.id, x: v.x, y: v.y, w: v.w, h: v.h }; }).filter(Boolean);
  };
  B.getSelection = function () { return sel.slice(); };
  // the boxes as rendered now (template units), whatever laid them out (the flow layout has no coordinates of its own)
  B.getRendered = function (list) { return (list || []).map(function (k) { var el = find(k); if (!el) return null; var r = rectU(el); return { dlg: k.dlg, id: k.id, x: r.x, y: r.y, w: r.w, h: r.h }; }).filter(Boolean); };
  // window shape of the preview (template px wide, 900 high): the flow layout uses the width like in a 21:9 / 4:3 window
  B.setShape = function (w) { var h = document.documentElement; if (w && w !== 1600) h.style.setProperty("--ed-w", w + "px"); else h.style.removeProperty("--ed-w"); if (window.MXBTextFit) window.MXBTextFit.run(); redraw(); };
  B.isFlow = function (k) { return isFlow(find(k)); };
  B.scale = 1;
  // Sharp after zooming: the editor scales the preview with CSS; once the zoom settles it raises the render resolution
  // (devicePixelRatio as seen by the runtime) and redraws - bitmap-font masks and list canvases are then drawn for the
  // zoomed size. Layout stays identical (CSS pixels), only the raster gets finer.
  var baseDpr = window.devicePixelRatio || 1, renderScale = 1;
  try { Object.defineProperty(window, "devicePixelRatio", { configurable: true, get: function () { return baseDpr * renderScale; } }); } catch (e) { /* keep native */ }
  B.setRenderScale = function (s) {
    s = Math.max(1, Math.min(4, Math.ceil((s || 1) * 4) / 4));
    if (s === renderScale) return false;
    renderScale = s;
    var st = window.MXB_PREVIEW && window.MXB_PREVIEW.state();
    if (st) window.MXB_PREVIEW.render(st);
    return true;
  };
  B.setScale = function (s) { B.scale = s || 1; document.documentElement.style.setProperty("--eds", String(1 / B.scale)); };
  // design = editing (clicks select/move), test = the UI works like in the game (editor simulates the game via onGame)
  B.mode = "design";
  B.setMode = function (m) {
    B.mode = m === "test" ? "test" : "design";
    document.body.classList.toggle("mx-editor", B.mode === "design");
    document.body.classList.toggle("ed-test", B.mode === "test");
    if (layer) layer.style.display = B.mode === "design" ? "" : "none";
    if (B.mode === "design") document.querySelectorAll(".nav-focus, .nav-opt").forEach(function (x) { x.classList.remove("nav-focus", "nav-opt"); });   // no keyboard/gamepad focus rings while designing
    drag = null; setCur(null); draw();
  };
  window.MXB_SIM = function (msg) { return B.mode === "test" && B.onGame ? B.onGame(msg, window.MXB_PREVIEW ? window.MXB_PREVIEW.state() : null) : false; };
  B.sliderText = function (dlg, it, v) { return window.MXBGeneric.sliderValueText ? window.MXBGeneric.sliderValueText(dlg, it, v) : null; };
  B.renderState = function (st) { if (window.MXB_PREVIEW) window.MXB_PREVIEW.render(st); };
  // context dialogs (not the one the page is about): dimmed and without outlines while designing
  var ctxStyle = document.createElement("style"); document.head.appendChild(ctxStyle);
  B.setContext = function (names) {
    ctxStyle.textContent = (names || []).map(function (n) {
      var q = String(n).replace(/["\\]/g, ""), s = 'body.mx-editor :is(.g-dlg[data-name="' + q + '" i], .g-dlg[data-part-of="' + q + '" i])';   // part-of: e.g. the plugin's "Menus" tab beside idd_options
      return s + " { filter: brightness(.55) saturate(.6); } " + s + " > [data-ed-id] { outline: none !important; }";
    }).join("\n");
  };
  B.setLocked = function (list) { locked = {}; (list || []).forEach(function (k) { locked[k.dlg + "|" + k.id] = true; }); sel = sel.filter(function (k) { return !locked[k.dlg + "|" + k.id]; }); draw(); };
  B.allKeys = function () { return all().filter(function (o) { return o.r.w < 1500 && !isLocked(o.el); }).map(function (o) { return keyOf(o.el); }); };
  B.setAssets = function (a) {
    window.MXB_ASSETS = a;
    var en = a && a.strings && (a.strings.english || a.strings[Object.keys(a.strings)[0]]);
    if (en && window.MXB && window.MXB.setGameStrings) window.MXB.setGameStrings({ type: "strings", lang: "english", langs: ["english"], map: en });
    refreshFonts();
  };

  // ---- mouse
  function block(e) { if (B.mode === "test") return; e.stopPropagation(); e.preventDefault(); }
  ["click", "dblclick", "contextmenu"].forEach(function (t) { document.addEventListener(t, block, true); });
  document.addEventListener("mousedown", function (e) { if (B.mode === "test") return; e.stopPropagation(); }, true);
  // mouse cursor: shows what a drag would do (move / resize / pan / rectangle)
  function setCur(c) { var h = document.documentElement; if (c) { h.dataset.cur = c; h.style.setProperty("--ed-cur", c); } else { delete h.dataset.cur; } }
  var space = false, pan = null;
  document.addEventListener("keydown", function (e) { if (B.mode === "test") return; if (e.code === "Space" && !space) { space = true; if (!drag) setCur("grab"); e.preventDefault(); } }, true);
  document.addEventListener("keyup", function (e) { if (e.code === "Space") { space = false; if (!pan) setCur(null); } }, true);
  document.addEventListener("wheel", function (e) { if (e.ctrlKey && B.onZoom) { e.preventDefault(); B.onZoom(e.deltaY, e.clientX, e.clientY); } }, { passive: false, capture: true });
  document.addEventListener("pointermove", function (e) {if (B.mode === "test") return; 
    if (pan) { if (B.onPan) B.onPan(e.screenX - pan.x, e.screenY - pan.y); pan = { x: e.screenX, y: e.screenY }; return; }
    if (drag || space) return;
    var p = pointU(e), hs = sel.length ? hits(p.x, p.y) : [], over = hs[0] && sel.some(function (s) { return same(s, keyOf(hs[0].el)); });
    setCur(over ? "move" : null);
  }, true);
  document.addEventListener("pointerleave", function () { if (!drag && !pan) setCur(null); });
  document.documentElement.addEventListener("mouseleave", function () { if (!drag && !pan) setCur(null); });
  window.addEventListener("contextmenu", function (e) { e.preventDefault(); }, true);   // never the browser menu in the preview
  document.addEventListener("pointerup", function () { if (B.mode === "test") return; if (pan) { pan = null; setCur(space ? "grab" : null); } }, true);
  document.addEventListener("pointerdown", function (e) {if (B.mode === "test") return; 
    block(e);
    if (e.button === 1 || (e.button === 0 && space)) { pan = { x: e.screenX, y: e.screenY }; setCur("grabbing"); return; }   // pan the zoomed preview
    if (e.button === 2) {   // right click: select the element under the mouse (keep a multi-selection), then context menu
      var hp = pointU(e), h0 = hits(hp.x, hp.y)[0];
      if (h0) { var hk = keyOf(h0.el); if (!sel.some(function (s) { return same(s, hk); })) { sel = [hk]; notify(); draw(); } }
      if (B.onContext) B.onContext(e.clientX, e.clientY, !!h0);
      return;
    }
    if (e.button !== 0) return;
    var p = pointU(e), add = e.ctrlKey || e.metaKey;
    var handle = e.target.closest && e.target.closest("#ed-layer .h");
    // modals with a fixed layout (the calibration, .mx-modal): like every modal, the positions come from the system - select and
    // style, but no moving / resizing
    var fixedEl = function (el) { return !!(el && el.closest && el.closest(".g-dlg.mx-modal")); };
    if (handle && sel.length === 1 && B.transform && !fixedEl(find(sel[0]))) {
      setCur(getComputedStyle(handle).cursor.replace(" !important", ""));
      var el0 = find(sel[0]);
      if (isFlow(el0)) { var r0 = rectU(el0); drag = { mode: "fresize", dir: handle.dataset.h, p: p, el: el0, w: r0.w, h: r0.h, moved: false }; return; }
      drag = { mode: "resize", dir: handle.dataset.h, p: p, el: el0, v: vars(el0), lines: snapLines([el0]), moved: false };
      return;
    }
    var hs = hits(p.x, p.y), pick = hs[0] ? hs[0].el : null;
    if (e.altKey && hs.length > 1) {   // cycle through stacked elements at the same spot
      var near = lastHit && Math.abs(lastHit.x - p.x) < 3 && Math.abs(lastHit.y - p.y) < 3;
      var idx = near ? (lastHit.i + 1) % hs.length : 0; pick = hs[idx].el; lastHit = { x: p.x, y: p.y, i: idx };
    } else lastHit = { x: p.x, y: p.y, i: 0 };
    if (!pick) { drag = { mode: "marquee", p: p, add: add, base: add ? sel.slice() : [], moved: false }; setCur("crosshair"); return; }
    var k = keyOf(pick), inSel = sel.some(function (s) { return same(s, k); });
    if (add) { drag = { mode: "maybe-toggle", p: p, key: k, inSel: inSel, moved: false }; return; }   // Ctrl: click toggles, drag = rectangle
    if (!inSel) { drag = { mode: "maybe-select", p: p, key: k, moved: false }; return; }   // click selects, drag = rectangle
    var els = sel.map(find).filter(Boolean);
    if (els.some(fixedEl)) { drag = { mode: "maybe-select", p: p, key: k, moved: false }; return; }   // (no moving: click selects, drag = rectangle)
    if (els.some(isFlow)) {   // layout elements: one at a time, moved between its neighbours (pinned ones / several at once: not movable)
      if (els.length === 1 && !pinned(els[0]) && siblingsOf(els[0]).length > 1) { drag = { mode: "reorder", p: p, el: els[0], moved: false }; setCur("grabbing"); }
      else drag = { mode: "maybe-select", p: p, key: k, moved: false };
      return;
    }
    drag = { mode: "move", p: p, els: els, start: els.map(vars), lines: snapLines(els), moved: false }; setCur("move");
    draw();
  }, true);
  document.addEventListener("pointermove", function (e) {if (B.mode === "test") return; 
    if (!drag) return;
    var p = pointU(e), dx = p.x - drag.p.x, dy = p.y - drag.p.y;
    if (!drag.moved && Math.abs(dx) + Math.abs(dy) < 3 / U() / B.scale) return;
    drag.moved = true;
    var tol = 6 / U() / B.scale, guides = [];
    if (drag.mode === "maybe-toggle") drag = { mode: "marquee", p: drag.p, add: true, base: sel.slice(), moved: true };
    if (drag.mode === "maybe-select") { drag = { mode: "marquee", p: drag.p, add: false, base: [], moved: true }; setCur("crosshair"); }
    if (drag.mode === "marquee") {
      var m = { x: Math.min(drag.p.x, p.x), y: Math.min(drag.p.y, p.y), w: Math.abs(dx), h: Math.abs(dy) };
      var inside = all().filter(function (o) { return o.r.w < 1500 && !isLocked(o.el) && o.r.x < m.x + m.w && o.r.x + o.r.w > m.x && o.r.y < m.y + m.h && o.r.y + o.r.h > m.y; }).map(function (o) { return keyOf(o.el); });
      sel = drag.base.slice(); inside.forEach(function (k) { if (!sel.some(function (s) { return same(s, k); })) sel.push(k); });
      draw(null, m); return;
    }
    if (drag.mode === "reorder") { var spot = dropSpot(drag.el, p); drag.before = spot.before; insLine = spot.line; draw(); return; }
    if (drag.mode === "fresize") {
      var nw = drag.w + (drag.dir.indexOf("e") >= 0 ? dx : 0), nh = drag.h + (drag.dir.indexOf("s") >= 0 ? dy : 0);
      if (!e.altKey) { nw = gridSnap(nw); nh = gridSnap(nh); }
      drag.nw = Math.max(4, nw); drag.nh = Math.max(4, nh);
      if (drag.dir.indexOf("e") >= 0) drag.el.style.setProperty("--ww", Math.round(drag.nw));
      if (drag.dir.indexOf("s") >= 0) drag.el.style.setProperty("--hh", Math.round(drag.nh));
      draw(); return;
    }
    if (drag.mode === "move") {
      if (e.shiftKey) { if (Math.abs(dx) > Math.abs(dy)) dy = 0; else dx = 0; }
      var g = union(drag.start), nx = g.x + dx, ny = g.y + dy;
      if (!e.altKey) {
        var sx = B.smart ? snapAxis([nx, nx + g.w / 2, nx + g.w], drag.lines.xs, tol) : null;
        var sy = B.smart ? snapAxis([ny, ny + g.h / 2, ny + g.h], drag.lines.ys, tol) : null;
        if (sx) { dx += sx.d; guides.push({ v: sx.at }); } else if (!(e.shiftKey && dx === 0)) dx = gridSnap(nx) - g.x;
        if (sy) { dy += sy.d; guides.push({ h: sy.at }); } else if (!(e.shiftKey && dy === 0)) dy = gridSnap(ny) - g.y;
      }
      drag.els.forEach(function (el, i) { var s0 = drag.start[i]; setBox(el, { x: s0.x + dx, y: s0.y + dy, w: s0.w, h: s0.h }); });
      draw(guides); return;
    }
    if (drag.mode === "resize") {
      var v = drag.v, d = drag.dir, x1 = v.x, y1 = v.y, x2 = v.x + v.w, y2 = v.y + v.h;
      if (d.indexOf("w") >= 0) x1 += dx;
      if (d.indexOf("e") >= 0) x2 += dx;
      if (d.indexOf("n") >= 0) y1 += dy;
      if (d.indexOf("s") >= 0) y2 += dy;
      var snapEdge = function (val, lines, axis) {
        if (e.altKey) return val;
        if (B.smart) { var s = snapAxis([val], lines, tol); if (s) { guides.push(axis === "x" ? { v: s.at } : { h: s.at }); return val + s.d; } }
        return gridSnap(val);
      };
      if (d.indexOf("w") >= 0) x1 = snapEdge(x1, drag.lines.xs, "x");
      if (d.indexOf("e") >= 0) x2 = snapEdge(x2, drag.lines.xs, "x");
      if (d.indexOf("n") >= 0) y1 = snapEdge(y1, drag.lines.ys, "y");
      if (d.indexOf("s") >= 0) y2 = snapEdge(y2, drag.lines.ys, "y");
      if (e.shiftKey && v.w && v.h) { var ratio = v.w / v.h; if (d === "n" || d === "s") x2 = x1 + (y2 - y1) * ratio; else y2 = y1 + (x2 - x1) / ratio; }   // keep aspect ratio
      setBox(drag.el, { x: Math.min(x1, x2 - 4), y: Math.min(y1, y2 - 4), w: Math.max(4, x2 - x1), h: Math.max(4, y2 - y1) });
      draw(guides);
    }
  }, true);
  document.addEventListener("pointerup", function () {if (B.mode === "test") return; 
    if (!drag) return;
    var d = drag; drag = null;
    if (d.mode === "maybe-toggle" && !d.moved) {
      sel = d.inSel ? sel.filter(function (s) { return !same(s, d.key); }) : sel.concat([d.key]);
      notify(); draw(); return;
    }
    if (d.mode === "maybe-select" && !d.moved) { sel = [d.key]; notify(); draw(); setCur("move"); return; }
    if (d.mode === "marquee") { if (!d.moved && !d.add) sel = []; notify(); draw(); setCur(null); return; }
    if (d.mode === "reorder") {
      insLine = null; setCur(null);
      if (!d.moved) { draw(); return; }
      var kk = keyOf(d.el);
      if (B.onReorder) B.onReorder({ dlg: kk.dlg, id: kk.id, before: d.before ? d.before.getAttribute("data-ed-id") : null });
      draw(); return;
    }
    if (d.mode === "fresize") {
      if (d.moved && B.onFlowSize) { var kf = keyOf(d.el); B.onFlowSize({ dlg: kf.dlg, id: kf.id, ww: d.dir.indexOf("e") >= 0 ? Math.round(d.nw) : undefined, hh: d.dir.indexOf("s") >= 0 ? Math.round(d.nh) : undefined }); }
      draw(); return;
    }
    if ((d.mode === "move" || d.mode === "resize") && d.moved && B.onMove) {
      var els = d.mode === "move" ? d.els : [d.el];
      B.onMove(els.map(function (el) { var k = keyOf(el), v = vars(el); return { dlg: k.dlg, id: k.id, x: v.x, y: v.y, w: v.w, h: v.h }; }));
    }
    draw();
  }, true);
  document.addEventListener("keydown", function (e) { if (B.onKey) B.onKey(e); }, true);
  window.addEventListener("resize", redraw);
  document.addEventListener("DOMContentLoaded", function () { document.body.classList.add("mx-editor", "mx-edframe"); document.body.classList.toggle("ed-outlines", outlines); });
})();
