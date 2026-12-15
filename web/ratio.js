/* MXB-UI - display ratio of the interface (themes with the fluid layout, e.g. "mxbui-original": the pages use the whole window - the ratio narrows them to a
 * centred area of that shape). Setting "Display ratio" on Settings > Interface:
 *   Auto  - follows the window (the pages use its whole width)
 *   Game  - follows the "Screen ratio" option of the game's Graphics settings (the value last seen on that page; "Resolution" = Auto)
 *   4:3, 5:4, 16:10, 15:9, 16:9, 21:9, 32:9 - a fixed shape
 * Result: the CSS variable --mx-w (width of the page area) on :root; the theme's .mxl-screen uses it. Stored in localStorage like the other
 * interface settings (menu sounds ...). The window's size changes need no code: --mx-w is a CSS expression of 100vw / 100vh.
 * Also here: "UI scale" (Settings > Interface, same themes): --ui-scale on :root multiplies the unit --u (base.css), so every size of the
 * menu pages grows or shrinks - the fluid layout has less / more room and adapts. Only on menu pages (home, pit, multiplayer pit, loading):
 * not while riding or in a replay (the chat, polls and HUDs there keep their own sizes). Setting key mxbui.ui.scale (percent), kept in the file store.
 */
(function (root) {
  "use strict";
  var KEY = "mxbui.ratio", GKEY = "mxbui.gameRatio", SKEY = "mxbui.ui.scale";
  var SCALES = [80, 90, 100, 110, 125, 150, 175, 200], menuPage = true;
  function scale() { var v = +ls(SKEY); return SCALES.indexOf(v) >= 0 ? v : 100; }
  function scaleIndex() { return SCALES.indexOf(scale()); }
  var LIST = [["auto", "Auto (follows the window)"], ["game", "Game (follows the game's screen ratio)"], ["4:3"], ["5:4"], ["16:10"], ["15:9"], ["16:9"], ["21:9"], ["32:9"]];
  function ls(k, v) { try { if (v === undefined) return localStorage.getItem(k) || ""; localStorage.setItem(k, v); } catch (e) {} return ""; }
  function num(s) { var m = /^(\d+(?:\.\d+)?):(\d+(?:\.\d+)?)$/.exec(s || ""); return m && +m[2] > 0 ? +m[1] / +m[2] : 0; }
  function get() { var v = ls(KEY); return LIST.some(function (e) { return e[0] === v; }) ? v : "auto"; }
  function index() { var v = get(); for (var i = 0; i < LIST.length; i++) if (LIST[i][0] === v) return i; return 0; }
  function effective() { var v = get(); return v === "auto" ? 0 : v === "game" ? num(ls(GKEY)) : num(v); }   // 0 = the window's own shape
  var flowTheme = null, flowFor = "";
  function fluid() {   // only themes with the fluid layout (--own-flow: 1) use the ratio - others keep their 16:9 stage untouched
    var t = root.MXB_THEME || "";
    if (flowTheme === null || flowFor !== t) { flowFor = t; try { flowTheme = getComputedStyle(root.document.documentElement).getPropertyValue("--own-flow").trim() === "1"; } catch (e) { flowTheme = false; } }
    return flowTheme;
  }
  function apply() {
    var r = fluid() ? effective() : 0, s = root.document && root.document.documentElement && root.document.documentElement.style;
    if (!s) return;
    if (root.document.body) root.document.body.classList.toggle("mx-fluid", !!fluid());   // (base.css: the main menu's widgets sit at the window's edges)
    if (r > 0) s.setProperty("--mx-w", "min(100vw, calc(100vh * " + r.toFixed(5) + "))"); else s.removeProperty("--mx-w");
    var sc = fluid() && menuPage ? effectiveScale() : 1;
    if (Math.abs(sc - 1) > 0.001) s.setProperty("--ui-scale", sc.toFixed(3)); else s.removeProperty("--ui-scale");
  }
  // above 100 % the pages need room: their fixed parts (the list's columns ...) take about MINU units of width. The window's shape
  // decides how far it can go (16:9: 100 %, 21:9: about 130 %) - the setting is clamped, never overflows the window.
  var MINU = 1560;
  function maxScale() {
    var vw = root.innerWidth || 1920, vh = root.innerHeight || 1080, r = effective(), mxw = r > 0 ? Math.min(vw, vh * r) : vw;
    var base = Math.min(mxw, vh * 16 / 9) / 1600;
    return base > 0 ? Math.max(1, mxw / (MINU * base)) : 1;
  }
  // UI scale is not offered for now (1.1.0, 2026-12-15): the pages are not made to scroll or wrap yet, so a scale other than 100 %
  // squeezed them (overlaps at 125 % in 21:9) and the texts of some parts did not grow. A stored value stays stored and is ignored;
  // the code stays for the later rework (OFFERED = true brings the setting back).
  var OFFERED = false;
  function effectiveScale() { if (!OFFERED) return 1; var s = scale() / 100; return s > 1 ? Math.min(s, maxScale()) : s; }
  // the scale changes sizes without a window resize: the pages that measure (canvas lists, text fit, hit areas) listen to "resize"
  function setScale(v) {
    if (SCALES.indexOf(+v) < 0) return;
    ls(SKEY, String(+v)); apply();
    try { root.dispatchEvent(new Event("resize")); } catch (e) {}
  }
  function set(v) { ls(KEY, v); apply(); }
  // the game's own option: a dropdown ID_SCREENRATIO on its Graphics page ("Resolution", "4:3", "16:9", "15:9", "16:10", "5:4") - remember what it shows
  var applied = null;
  function observe(st) {
    var mp = !st || !st.page || /^(home|pit|chat|connection)/i.test(st.page);
    if (mp !== menuPage) { menuPage = mp; apply(); try { root.dispatchEvent(new Event("resize")); } catch (e) {} }
    if (applied === null || applied !== (fluid() ? 1 : 0)) { applied = fluid() ? 1 : 0; apply(); }   // (the theme's CSS is there by now: switch on / off with the theme)
    if (!st || !/option|setting/i.test(st.page || "")) return;
    var ds = st.dialogs || [];
    for (var i = 0; i < ds.length; i++) {
      var its = ds[i].items || [];
      for (var j = 0; j < its.length; j++) {
        if (String(its[j].name || "").toUpperCase() !== "ID_SCREENRATIO") continue;
        var t = /^\d+:\d+$/.test(String(its[j].text || "").trim()) ? String(its[j].text).trim() : "";
        if (t !== ls(GKEY)) { ls(GKEY, t); if (get() === "game") apply(); }
        return;
      }
    }
  }
  apply();
  if (root.addEventListener) root.addEventListener("resize", function () { if (scale() !== 100) apply(); });   // (the clamp depends on the window)
  if (root.addEventListener) root.addEventListener("load", function () { flowTheme = null; applied = null; apply(); });   // (all CSS is there now: look at the theme's switch again)
  root.MXBRatio = { scaleOffered: OFFERED, maxScale: maxScale, SCALES: SCALES, scale: scale, scaleIndex: scaleIndex, setScale: setScale, LIST: LIST, get: get, set: set, index: index, apply: apply, observe: observe, effective: effective, gameRatio: function () { return ls(GKEY); } };
})(window);
