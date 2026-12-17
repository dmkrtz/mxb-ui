/* MXB-UI - the engine's view of the screen for themes (pure CSS hooks, nothing is drawn here; the themes `original` and `original-html`
 * ignore all of it, so they stay exactly like the game).
 *
 * Runtime values as CSS variables on :root (unitless numbers = pixels / ratio; use them with calc() / @container-free media-like tricks):
 *   --win-w, --win-h      the window in pixels
 *   --win-ratio           window width / height
 *   --stage-w, --stage-h  the page area in pixels (the window, narrowed by the "Display ratio" setting where the theme is fluid)
 *   --stage-ratio         stage width / stage height
 * Attributes on <html> (select them in CSS: html[data-shape="ultrawide"] ...):
 *   data-shape            narrow (< 1.4: 4:3, 5:4) | standard (< 1.7: 16:10, 15:9) | wide (< 2.1: 16:9) | ultrawide (>= 2.1: 21:9, 32:9)
 *   data-orient           landscape | portrait
 * Attributes on the elements of the pages (set after every render, by stamp()):
 *   data-role             what an item is: button, tab, spin, slider, progress, check, edit, list, pull, text, heading, bitmap, panel, image,
 *                         monitor, dim, scroll, unknown
 *   data-state            space-separated tokens: on, off, active, focus, drag, empty ...  ->  [data-state~="off"]
 *   data-slot             the regions of a page of the fluid themes: head | body | foot (the .mxl-head / .mxl-body / .mxl-foot elements)
 * Theme switches the engine reads (set them on :root in theme.css):
 *   --text-fit: on        labels fit their fields (textfit.js)
 *   --content-fit: on     html[data-content-fit="on"]: panels without a growing list take the height of their content instead of the whole body
 *   --unplaced: hide      game items without a placeholder in the page's template are not drawn (class mx-unplaced marks them either way)
 *   --list-zebra / --list-line   a fill on every second row / a 1 px line under every row of the canvas lists (see "Tables (lists)")
 * Layers: base.css declares  @layer mxl.engine, mxl.theme, mxl.user;  (unlayered rules - all older CSS - still win over layered ones).
 */
(function (root) {
  "use strict";
  var doc = root.document, de = doc.documentElement, last = "", fitFor = null;
  var ROLE = [["w-button", "button"], ["w-tab", "tab"], ["w-spin", "spin"], ["w-check", "check"], ["w-edit", "edit"], ["w-list", "list"], ["w-pull", "pull"],
    ["w-image", "image"], ["w-monitor", "monitor"], ["w-dark", "dim"], ["w-scroll", "scroll"], ["w-bitmap", "bitmap"], ["w-text", "text"], ["w-unknown", "unknown"]];
  var STATE = ["on", "off", "active", "nav-focus", "drag", "empty", "native", "stepped", "vertical", "has-back"];   // (class -> state token; "nav-focus" is written "focus")

  function stageRatio() {
    var vw = root.innerWidth || 1920, vh = root.innerHeight || 1080, r = 0;
    try { if (root.MXBRatio && /\bmx-fluid\b/.test(doc.body ? doc.body.className : "")) r = root.MXBRatio.effective(); } catch (e) {}
    return { w: r > 0 ? Math.min(vw, vh * r) : vw, h: vh, vw: vw, vh: vh };
  }
  function env() {
    var s = stageRatio(), set = de.style.setProperty.bind(de.style), key = [s.vw, s.vh, Math.round(s.w)].join("x");
    if (key === last) return; last = key;
    var wr = s.vw / s.vh, sr = s.w / s.h;
    set("--win-w", String(s.vw)); set("--win-h", String(s.vh)); set("--win-ratio", wr.toFixed(4));
    set("--stage-w", String(Math.round(s.w))); set("--stage-h", String(s.h)); set("--stage-ratio", sr.toFixed(4));
    de.setAttribute("data-shape", sr < 1.4 ? "narrow" : sr < 1.7 ? "standard" : sr < 2.1 ? "wide" : "ultrawide");
    de.setAttribute("data-orient", wr >= 1 ? "landscape" : "portrait");
  }
  function put(el, name, v) { if (v) { if (el.getAttribute(name) !== v) el.setAttribute(name, v); } else if (el.hasAttribute(name)) el.removeAttribute(name); }
  function roleOf(el) {
    var c = el.classList;
    if (c.contains("w-slider")) return c.contains("progress") ? "progress" : "slider";
    if (c.contains("w-text") && c.contains("has-back")) return "heading";
    if (c.contains("w-bitmap") && c.contains("panel")) return "panel";
    for (var i = 0; i < ROLE.length; i++) if (c.contains(ROLE[i][0])) return ROLE[i][1];
    return "";
  }
  function token(n) { return getComputedStyle(de).getPropertyValue(n).trim(); }
  function stamp(scope) {
    env();
    if (doc.readyState === "complete" && fitFor !== root.MXB_THEME) { fitFor = root.MXB_THEME; put(de, "data-content-fit", token("--content-fit") === "on" ? "on" : ""); }   // theme switch --content-fit: on -> html[data-content-fit="on"]; read once per theme, after all CSS is loaded (a style read on every render changed single pixels of the original themes)
    var all = (scope || doc).querySelectorAll('[class*="w-"]'), i, j, el, st;
    for (i = 0; i < all.length; i++) {
      el = all[i]; var r = roleOf(el); if (!r) continue;
      put(el, "data-role", r);
      st = [];
      for (j = 0; j < STATE.length; j++) if (el.classList.contains(STATE[j])) st.push(STATE[j] === "nav-focus" ? "focus" : STATE[j]);
      if (el.disabled) st.push("off");
      put(el, "data-state", st.join(" "));
    }
    var slots = (scope || doc).querySelectorAll(".mxl-head, .mxl-body, .mxl-foot");
    for (i = 0; i < slots.length; i++) {
      el = slots[i];
      put(el, "data-slot", el.classList.contains("mxl-head") ? "head" : el.classList.contains("mxl-foot") ? "foot" : "body");
    }
  }
  root.addEventListener("resize", env);
  env();
  root.MXBThemeEnv = { env: env, stamp: stamp };
})(window);
