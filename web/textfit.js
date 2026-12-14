/* MXB-UI - texts that fit their field (themes with  :root { --text-fit: on; }  and real text - --game-font-render: vector).
 * After every render each label is measured against its element:
 *   - it fits: nothing changes (at 16:9 with the original texts nothing changes at all);
 *   - it does not fit and its element is a flow placeholder with only empty room to its right (the last one in a flex row, or one
 *     before a spacer): the element grows by what the text needs (a button in a bar, a heading);
 *   - a label in front of its control: the labels of that column in all rows of the panel column grow together and push their
 *     controls right (the rows stay in line), if every row has the room;
 *   - otherwise the text gets a slightly smaller font, down to 75 %; what still does not fit is cut at the field's edge as before.
 * Long values that run (marquee) are left alone.
 */
(function (root) {
  "use strict";
  // read on every run (one style read per frame): the theme's CSS can arrive after the first renders, and the theme can change
  function enabled() { return getComputedStyle(document.documentElement).getPropertyValue("--text-fit").trim() === "on"; }
  // the texts: labels of texts / buttons / check boxes / tabs and the values of spinners and dropdowns
  var LABELS = "#generic .g-item > .lbl, #generic .g-item > .spin-text > .lbl, #generic .g-item > .value > .lbl";
  var queued = false;
  function run() {
    if (queued) return;
    queued = true;
    requestAnimationFrame(function () { queued = false; fitAll(); });
  }
  function rect(e) { return e.getBoundingClientRect(); }
  function flexRow(p) { if (!p) return false; var cs = getComputedStyle(p); return cs.display.indexOf("flex") >= 0 && cs.flexDirection.indexOf("row") === 0; }
  // room to the right of a flex row's items (a trailing spacer counts as room)
  function free(row) {
    var k = row.lastElementChild; if (!k) return 0;
    if (k.classList.contains("mxl-spacer")) return rect(k).width;
    return rect(row).right - rect(k).right;
  }
  function grow(host, w) {
    // a checkbox's box is a share of the item's width: keep its size
    Array.prototype.forEach.call(host.querySelectorAll(".box"), function (b) { if (!b._fitW) { b._fitW = b.style.width; b.style.width = rect(b).width + "px"; } });
    host.style.minWidth = w + "px"; host.style.flexShrink = "0"; host._fitGrow = true; grown.push(host);
  }
  var grown = [], fitVars = [];
  function undo(host) {
    host.style.minWidth = ""; host.style.flexShrink = ""; host._fitGrow = false; host._fitBy = 0;
    Array.prototype.forEach.call(host.querySelectorAll(".box"), function (b) { if (b._fitW !== undefined) { b.style.width = b._fitW; b._fitW = undefined; } });
  }
  function fitAll() {
    // 1. undo the last fit (the renderer may have drawn the label anew - its own size counts; a theme without text-fit: nothing stays)
    grown.forEach(undo); grown = [];
    fitVars.forEach(function (v) { document.documentElement.style.removeProperty(v); }); fitVars = [];
    Array.prototype.forEach.call(document.querySelectorAll(LABELS), function (l) {
      if (l._fitFs && l.style.fontSize === l._fitTo) l.style.fontSize = l._fitFs;
      l._fitFs = l._fitTo = null;
    });
    if (!enabled()) return;
    var labels = Array.prototype.filter.call(document.querySelectorAll(LABELS), function (l) {
      return !l.classList.contains("bmp") && !l.classList.contains("marquee") && l.textContent && l.parentElement.offsetParent !== null && !l.closest(".drop");
    });
    // 2. measure all, then change (one layout for the reads)
    var measure = function () {
      return labels.map(function (l) {
        var it = l.parentElement, W = it.clientWidth, w = l.offsetWidth;
        var inset = parseFloat(l.style.left || l.style.right) || 0;
        var avail = W - inset - Math.max(4, Math.min(inset, 12));
        return { l: l, it: it, w: w, avail: avail, need: w - avail, host: it.closest("[item]") };
      }).filter(function (t) { return t.need > 0.5 && t.avail > 8; });
    };
    var todo = measure();
    var done = [];
    // a column of items whose container names a CSS variable (data-fit-var, e.g. the settings' tab list): the layout widens the whole column -
    // in every dialog that uses the variable - by what its longest text needs (at most the column's own width again)
    var colNeed = {};
    todo.forEach(function (t) {
      var c = t.host && t.host.parentElement && t.host.parentElement.closest("[data-fit-var]");
      if (!c || c !== t.host.parentElement) return;
      var v = c.getAttribute("data-fit-var");
      colNeed[v] = Math.min(Math.max(colNeed[v] || 0, t.need + 2), c.getBoundingClientRect().width);
      t.byVar = true;
    });
    Object.keys(colNeed).forEach(function (v) { document.documentElement.style.setProperty(v, colNeed[v].toFixed(1) + "px"); fitVars.push(v); });
    // the wider column made other areas narrower (the settings panel): measure everything again for the steps below
    if (fitVars.length) todo = measure();
    todo.forEach(function (t) {
      var host = t.host;
      if (host && host.classList.contains("mxl-i") && done.indexOf(host) < 0 && flexRow(host.parentElement)) {
        var row = host.parentElement, nx = host.nextElementSibling, hr = rect(host);
        // a) the last item of its row (or one before a spacer): it grows into the empty room
        if (!nx || nx.classList.contains("mxl-spacer")) {
          var room = nx ? rect(nx).width : free(row);
          if (room >= t.need) { grow(host, hr.width + t.need + 2); done.push(host); return; }
        } else {
          // b) a label in front of its control: the whole column grows (the same item place in every row of the panel column) and
          //    pushes the controls right - the rows stay in line - if every row has the room
          var col = row.parentElement, peers = [];
          Array.prototype.forEach.call(col ? col.children : [], function (r) {
            if (!flexRow(r)) return;
            Array.prototype.forEach.call(r.children, function (c) {
              if (!c.classList.contains("mxl-i")) return;
              var cr = rect(c);
              if (Math.abs(cr.left - hr.left) < 1 && Math.abs(cr.width - hr.width) < 1) peers.push(c);
            });
          });
          var need = 0, room = Infinity;
          todo.forEach(function (u) { if (peers.indexOf(u.host) >= 0) need = Math.max(need, u.need); });
          peers.forEach(function (c) { if (c.nextElementSibling) room = Math.min(room, free(c.parentElement)); });
          var g = Math.min(need + 2, room);
          if (g >= 4) {   // (as far as the room goes - a text that still does not fit then gets the smaller font below)
            peers.forEach(function (c) { grow(c, hr.width + g); done.push(c); c._fitBy = g; });
            if (g >= t.need) return;
          }
        }
      }
      var by = host && done.indexOf(host) >= 0 ? host._fitBy || 0 : 0;
      if (host && done.indexOf(host) >= 0 && by >= t.need) return;
      // c) no room: a slightly smaller font (what still does not fit is cut at the field's edge as before)
      var fs = parseFloat(t.l.style.fontSize);
      if (!fs) return;
      var k = Math.min(1, Math.max(0.75, (t.avail + by) / t.w));
      t.l._fitFs = t.l.style.fontSize; t.l._fitTo = (fs * k).toFixed(2) + "px";
      t.l.style.fontSize = t.l._fitTo;
    });
  }
  // measured again when a font has finished loading (a render before it measured the fallback font) and when the window changes size
  if (document.fonts && document.fonts.addEventListener) document.fonts.addEventListener("loadingdone", run);
  root.addEventListener("resize", run);
  root.MXBTextFit = { run: run, now: fitAll };
})(window);
