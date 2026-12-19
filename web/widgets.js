/* MXB-UI - generic renderer for ALL dialogs in the original look.
 *
 * Division of labour:  this script = WHERE something is and WHAT it does (positions, values, clicks).
 *                      themes/<name>.css = HOW it looks (colors, radii, spacing, fonts). Instructions: themes/README.md
 * For that the script only sets classes, data attributes and CSS variables with the game's values:
 *   --bg1/--bg2/--bg3   sprite for normal/mouse over/pressed      -> var(--sprite-<name>, original PNG)
 *   --round, --frame1.. corner radius / frame color of the sprite -> var(--round-<name>), var(--frame-<name>)
 *   --text1/2/3         the game's text colors (normal/mouse/pressed or selected), --back the game's background color
 *   data-item, data-sprite, classes .checked .active .on .off .stepped .vertical .panel
 * Every dialog is built true to position (rectangles from the game: x1, x2, y1, y2 normalized to the 16:9 stage).
 * DOM nodes are kept (key dialog handle + item) so inputs keep their focus/knob.
 *
 * ctx (from app.js): act(dlg, item, action, value), click(dlg, item), label(item), kbd(on)
 */
(function () {
  "use strict";

  var T = { BUTTON: 1, TAB: 2, SPIN: 3, SLIDER: 4, CHECKBOX: 5, RADIO: 6, EDIT: 7, LIST: 8, PULL: 9, TEXT: 10, BITMAP: 11, DARKBOX: 12, SCROLL: 13 };

  // ------------------------------------------------------------------ Dimensions
  var stage = function () { return document.getElementById("stage"); };
  // The stage size is read once and kept until the stage changes size: reading clientWidth / clientHeight between DOM changes made
  // the browser lay out the whole page again on every call - over half the time of a render (measured 2026-12-08: settings tab
  // 137 ms of a slowed CPU, 169 ms of it in these reads).
  var stageSize = null;
  function stageDims() {
    if (!stageSize) { var el = stage(); stageSize = [el.clientWidth || 1600, el.clientHeight || 900]; }
    return stageSize;
  }
  function stageW() { return stageDims()[0]; }
  function stageH() { return stageDims()[1]; }
  window.addEventListener("resize", function () { stageSize = null; });
  if (window.ResizeObserver) document.addEventListener("DOMContentLoaded", function () { var el = stage(); if (el) new ResizeObserver(function () { stageSize = null; }).observe(el); });
  function place(el, r) {
    if (!r) { el.style.display = "none"; return; }
    el.style.display = "";
    el.style.left = (r[0] * 100) + "%";
    el.style.width = ((r[1] - r[0]) * 100) + "%";
    el.style.top = (r[2] * 100) + "%";
    el.style.height = ((r[3] - r[2]) * 100) + "%";
  }
  // Child rectangle relative to the parent rectangle (both absolutely normalized)
  function placeIn(el, r, parent) {
    var w = parent[1] - parent[0], h = parent[3] - parent[2];
    if (!r || w <= 0 || h <= 0) { el.style.display = "none"; return; }
    el.style.display = "";
    el.style.left = ((r[0] - parent[0]) / w * 100) + "%";
    el.style.width = ((r[1] - r[0]) / w * 100) + "%";
    el.style.top = ((r[2] - parent[2]) / h * 100) + "%";
    el.style.height = ((r[3] - r[2]) / h * 100) + "%";
  }
  // Game color -> CSS. The game stores colors like OpenGL: bytes R, G, B, A in memory, so as a number 0xAABBGGRR
  // (in the .mnu files accordingly "color A B G R"). Verified on the original: weather bar brown, current resolution red.
  function argb(v, fallback) {
    if (v === undefined || v === null) return fallback || "";
    v = v >>> 0;
    return "rgba(" + (v & 255) + "," + ((v >>> 8) & 255) + "," + ((v >>> 16) & 255) + "," + (((v >>> 24) & 255) / 255).toFixed(3) + ")";
  }

  // ------------------------------------------------------------------ Sprites -> Theme
  // The game names a sprite for every surface (e.g. "button1.tga"). How it looks is defined by the theme:
  //   --sprite-<name>  background (color/gradient/image). Without entry: original graphic img/ui/<name>.png
  //   --round-<name>   corner radius (without entry: 0)   --frame-<name>  frame color (without entry: none)
  function base(name) { return (name || "").toLowerCase().replace(/\.tga$/, "").replace(/[^a-z0-9_-]/g, "_"); }
  function isPanel(name) { return /^dialog\d+x\d+t?$/.test(base(name)); }
  function spriteVar(name) {
    var b = base(name);
    var own = b && window.MXB_ASSETS && window.MXB_ASSETS.img && window.MXB_ASSETS.img[b];   // editor: sprite from the player's ui.pkz
    if (own) return "var(--sprite-" + b + ", url(\"" + own + "\") center / 100% 100% no-repeat)";
    if (b && window.MXB_ASSETS && window.MXB_ASSETS.placeholder)   // editor without ui.pkz: visible placeholder
      return "var(--sprite-" + b + ", repeating-linear-gradient(45deg, rgba(255,255,255,.45) 0 3px, rgba(90,90,90,.45) 3px 6px))";
    // absolute address: url() in CSS variables would otherwise be resolved relative to the theme file (themes/)
    if (!b) return "transparent";
    var u = spriteUrl[b] || (spriteUrl[b] = new URL("img/ui/" + b + ".png", document.baseURI).href);   // (built once per picture)
    spriteLoad(b, u);
    if (spriteState[b] === 1) spriteWait = true;   // (this render uses a picture that is not decoded yet)
    return "var(--sprite-" + b + ", url(\"" + u + "\") center / 100% 100% no-repeat)";
  }
  // game sprites are decoded before the page reports "drawn" (busy() while one loads): a dialog no longer shows its buttons for
  // a frame without their picture (pause menu: lighter buttons, then the real ones). The sprites used are
  // remembered and decoded ahead of time at the next start.
  var spriteUrl = {}, spriteState = {}, spritePending = 0, spriteSeen = null, spriteWait = false, freshRoots = [];
  function spriteLoad(b, u) {
    if (spriteState[b]) return;
    spriteState[b] = 1; spritePending++;
    var im = new Image(), done = function () {
      if (spriteState[b] !== 1) return;
      spriteState[b] = 2; spritePending--;
      if ((!spritePending || document.querySelector(".g-dlg[data-held]")) && lastRender) rerender();   // (app.js reports "drawn" with this render; a held dialog is shown)
    };
    im.onload = function () { if (im.decode) im.decode().then(done, done); else done(); };
    im.onerror = done;
    im.src = u;
    setTimeout(done, 1500);   // (never wait longer than that)
    try {
      if (!spriteSeen) spriteSeen = JSON.parse(localStorage.getItem("mxbui.sprites") || "[]");
      if (spriteSeen.indexOf(b) < 0 && spriteSeen.length < 400) { spriteSeen.push(b); localStorage.setItem("mxbui.sprites", JSON.stringify(spriteSeen)); }
    } catch (e) {}
  }
  // Attach sprites for normal / mouse over / pressed (missing = previous) to an element
  function setSprites(el, s1, s2, s3) {
    var n = [s1 || s2, s2 || s1, s3 || s2 || s1];
    n.forEach(function (name, i) {
      el.style.setProperty("--bg" + (i + 1), spriteVar(name));
      el.style.setProperty("--frame" + (i + 1), name ? "var(--frame-" + base(name) + ", transparent)" : "transparent");
    });
    el.style.setProperty("--round", n[0] ? "var(--round-" + base(n[0]) + ", 0px)" : "0px");
    if (n[0]) el.dataset.sprite = base(n[0]); else delete el.dataset.sprite;
  }
  // Font of a typing field (input field, search field of a dropdown, chat history): the field's own game font as its
  // vector version (img/fonts/<font>.otf, same metrics as the labels) - like the text the field shows when not typing;
  // only while that is not loaded (or the theme uses its own font) the CSS replacement (Arial / --ui-font).
  function inputFont(el, it, defFs) {
    var hPx = (it.fs || defFs || 0.022) * stageH();
    var vec = window.MXBFont.isBitmap(it.font) && window.MXBFont.vector(window.MXBFont.atlas(it.font));
    // (fallback Arial: characters the game font lacks - password dots, typographic quotes / dashes, accents, Cyrillic - are drawn in it
    // instead of the font's empty box)
    if (vec) { el.style.fontFamily = "\"" + vec + "\", Arial, sans-serif"; el.style.fontWeight = 400; el.style.fontSize = hPx + "px"; el.style.lineHeight = hPx + "px"; return; }
    var css = window.MXBFont.css(it.font);
    el.style.fontFamily = css.family; el.style.fontWeight = css.weight; el.style.fontSize = (hPx * 0.8) + "px"; el.style.lineHeight = "";
  }
  // Value of a CSS property in px (e.g. min-width from the theme)
  function cssPx(el, prop) { return parseFloat(getComputedStyle(el)[prop]) || 0; }

  // ------------------------------------------------------------------ Text
  // Label inside an element: original bitmap font (main.fnt) as a mask, otherwise CSS Arial.
  function label(el, it, text, cls) {
    var l = el._lbl;
    if (!l) { l = el._lbl = document.createElement("span"); l.className = "lbl " + (cls || ""); el.appendChild(l); }
    var sh = stageH(), sw = stageW();
    var hPx = (it.fs || 0.022) * sh;
    // whole device pixels: the font is a bitmap mask - on a half pixel it is drawn soft (e.g. 2 px offset at 1920 = 2.4 px)
    var dpr = window.devicePixelRatio || 1, snap = function (v) { return Math.round(v * dpr) / dpr; };
    var padX = snap((it.px || 0) * sw), padY = snap((it.py || 0) * sh);
    // buttons of a theme with a normal font (theme switches --button-pad-x / --button-valign: center): the game's text offsets are
    // made for its bitmap font - with another font the text sat too high and too close to the edge (dark theme)
    var isBtn = !!(el.classList && el.classList.contains("w-button"));
    var bo = boxed(el) && !(window.MXBFont.isBitmap(it.font) && !window.MXBFont.display(window.MXBFont.atlas(it.font)) && !gameFontOff()) ? btnOpts() : null;
    var va = bo ? (bo.valign || (isBtn ? bo.btnValign : "")) : "";
    if (bo && !va) bo = isBtn && bo.padX ? { padX: bo.padX } : null;   // (nothing for this element)
    else if (bo) bo = { padX: isBtn ? bo.padX : 0, valign: va };
    if (bo && bo.padX && align0(el, it) !== 2) padX = Math.max(padX, snap(bo.padX * sw / 1600));
    var align = align0(el, it);   // align="..." on the placeholder; the theme may left-align the binding buttons (--binding-align)
    l._center = align === 2;   // placed below, from the mask's width (whole pixels, not translateX(-50%))
    // (characters the game font has only as an empty box - degree sign and the other Latin-1 symbols, anything beyond Latin-1:
    // the vector version with its fallback font draws them; the atlas would show the box - "20" + box in the scene's camera rows)
    var odd = /[\u00A0-\u00BF]|[^\u0000-\u00FF]/.test(window.MXBFont.plain(text || ""));
    var vec = window.MXBFont.isBitmap(it.font) && (window.MXBFont.display(window.MXBFont.atlas(it.font)) || (odd && window.MXBFont.vector(window.MXBFont.atlas(it.font))));
    var key = (it.font || "") + "|" + text + "|" + Math.round(hPx) + "|" + dpr + (vec ? "|v" : "") + "|" + align + "|" + padX + "|" + padY + (align === 2 && !vec ? "|" + el.clientWidth : "") + (bo && bo.valign ? "|va" + bo.valign + (it.rect ? Math.round((it.rect[3] - it.rect[2]) * sh) : 0) : "");
    if (l._key === key) return;   // unchanged: position and look stay as they are (nothing is reset before this point)
    l._key = key;
    // (the game's offset only here, after the check: set before it, every re-render with the same text put a centred text (it was measured then)
    // back to the game's offset - titles and buttons jumped when the game sent its next state)
    l.style.top = padY + "px";
    l.style.left = l.style.right = ""; l.style.transform = "";
    setValign(l, null);
    if (align === 1) l.style.right = padX + "px"; else if (align !== 2) l.style.left = padX + "px";
    if (vec && text) {   // the game font as a vector font: normal text, line box = the game's cell (ascent + descent = 1 em)
      l.classList.remove("bmp"); l.style.marginLeft = l.style.marginRight = "";
      l.style.webkitMaskImage = l.style.maskImage = "";
      l.style.width = l.style.height = "";
      l.style.fontFamily = "\"" + vec + "\", Arial, sans-serif"; l.style.fontWeight = 400;   // (fallback: see inputFont)
      l.style.fontSize = hPx + "px"; l.style.lineHeight = hPx + "px";
      if (align === 2) { l.style.left = "50%"; l.style.transform = "translateX(-50%)"; }
      if (bo && bo.valign) setValign(l, fits(it, hPx, sh) ? bo.valign : null);
      l.textContent = window.MXBFont.plain(text);   // characters the game font has only as a box -> plain ones
      runIfCut(el, l);
      return;
    }
    if (window.MXBFont.isBitmap(it.font) && text) {
      var m = window.MXBFont.mask(window.MXBFont.atlas(it.font), text, hPx);
      if (m) {
        l.classList.add("bmp");
        l.textContent = "";
        l.style.width = m.w + "px"; l.style.height = m.h + "px";
        // overhanging glyph parts (italic font): shift by the extra margin so the text itself stays in place
        l.style.marginLeft = l.style.marginRight = "";
        if (align === 2) { var cw = el.clientWidth || 0; l.style.left = snap((cw - m.w) / 2 + ((m.or || 0) - (m.ol || 0)) / 2) + "px"; }
        else if (align === 1) l.style.marginRight = snap(-(m.or || 0)) + "px";
        else l.style.marginLeft = snap(-(m.ol || 0)) + "px";
        l.style.webkitMaskImage = l.style.maskImage = "url(" + m.url + ")";
        runIfCut(el, l);   // (a long value: the drawn text runs like normal text - base.css .lbl.bmp.mx-run)
        return;
      }
      l._key = "";   // font not loaded yet -> retry later
    }
    var css = window.MXBFont.css(it.font);
    l.classList.remove("bmp"); l.style.marginLeft = l.style.marginRight = "";
    l.style.webkitMaskImage = l.style.maskImage = "";
    l.style.width = l.style.height = "";
    l.style.fontFamily = css.family; l.style.fontWeight = css.weight;
    l.style.fontSize = (hPx * 0.8) + "px";
    if (align === 2) { l.style.left = "50%"; l.style.transform = "translateX(-50%)"; }   // normal font: anti-aliased anyway
    l.style.lineHeight = hPx + "px";
    if (bo && bo.valign) setValign(l, fits(it, hPx, sh) ? bo.valign : null);
    l.textContent = text;
    runIfCut(el, l);
  }
  // The value of a spinner / dropdown longer than its field (a long option, a translation): instead of cut, it runs to its end and
  // back (pauses at both ends) - measured after the layout; left-aligned while it runs
  // Measured again whenever the field or the text changes size (the font arrives later, the plugin window slides in / is resized):
  // a value measured once too early ran although it fitted. While it runs, the field is clipped at the text's own left edge - it
  // never slides out of its box behind the spinner's arrows.
  var runRO = typeof ResizeObserver === "function" ? new ResizeObserver(function (es) { es.forEach(function (e) { var t = e.target, l = t._runLbl || t; if (l._runEl && l.isConnected) runMeasure(l._runEl, l); }); }) : null;
  function runMeasure(el, l) {
    var avail = el.clientWidth, w = l.offsetWidth;
    if (!avail || !w) return;
    var running = l.classList.contains("mx-run");
    var centred = !!l._center || (!running && l.style.transform !== "") || !!l._runCentred;
    var left = running && l._runStart !== undefined ? l._runStart : l.offsetLeft;
    var start = centred ? 4 : Math.max(0, left), over = start + w - avail + 2;
    if (over <= 2) {   // fits: plain text again (centred as it was)
      if (running) { l.classList.remove("mx-run"); l.style.removeProperty("--run"); el.style.clipPath = ""; if (l._runCentred) { l.style.left = "50%"; l.style.transform = "translateX(-50%)"; } }
      l._runCentred = false; l._runStart = undefined; return;
    }
    if (centred && !l._runCentred) { l._runCentred = true; l.style.left = start + "px"; l.style.transform = ""; }
    l._runStart = start;
    el.style.clipPath = "inset(-50% 0 -50% " + Math.max(0, start - 1) + "px)";
    l.style.setProperty("--run", -Math.round(over + 4) + "px");
    l.style.setProperty("--run-t", (3 + over / 35).toFixed(1) + "s");
    l.classList.add("mx-run");
  }
  function runIfCut(el, l) {
    var c = el.classList; if (!c) return;
    if (!(c.contains("spin-text") || (c.contains("value") && !!el.parentNode && el.parentNode.classList.contains("w-pull")))) return;
    l.classList.remove("mx-run"); l.style.removeProperty("--run"); el.style.clipPath = ""; l._runCentred = false; l._runStart = undefined;
    l._runEl = el; el._runLbl = l;
    if (runRO && !l._runObs) { l._runObs = true; runRO.observe(el); runRO.observe(l); }
    requestAnimationFrame(function () { if (l.isConnected) runMeasure(el, l); });
    if (document.fonts && document.fonts.ready) document.fonts.ready.then(function () { if (l.isConnected) runMeasure(el, l); });
  }
  // Text top / middle / bottom in its element (theme switch --text-valign: top | center | bottom; buttons only: --button-valign) -
  // plain CSS (base.css .lbl.va-*): the label's box is trimmed to the capital letters and the baseline (text-box: trim-both cap
  // alphabetic), so "middle" is the real middle of the letters for every font a theme or the editor chooses - nothing measured here
  // ("we work with HTML/CSS - why so complicated"; the measured version also jumped on a re-render).
  // Only when the text fits the element - a big text in a low element (main menu) keeps the game's offset.
  function fits(it, hPx, sh) { return !it.rect || (it.rect[3] - it.rect[2]) * sh >= hPx; }
  var VA = ["va-top", "va-center", "va-bottom"];
  function setValign(l, v) { VA.forEach(function (c) { l.classList.toggle(c, c === "va-" + v); }); }
  // elements with a box around their text: buttons, tabs, check boxes, bars with a background, the values of dropdowns and spinners
  function boxed(el) {
    var c = el.classList; if (!c) return false;
    if (c.contains("w-button") || c.contains("w-tab") || c.contains("w-check") || (c.contains("w-text") && c.contains("has-back"))) return true;
    return c.contains("spin-text") || (c.contains("value") && !!el.parentNode && el.parentNode.classList.contains("w-pull"));
  }
  function align0(el, it) {
    var h = el.closest ? el.closest("[item]") : null, aa = h && h.getAttribute("align");
    var al = aa === "left" ? 0 : aa === "right" ? 1 : aa === "center" ? 2 : it.align;
    // the binding buttons of Options > Input (centred by the game and the template): --binding-align: left in the theme puts text and icons on one line on the left
    if (al === 2 && it.type === 1 && btnOpts().bindLeft && el.closest && el.closest('.g-dlg[data-name^="idd_input" i]')) return 0;
    return al;
  }
  function gameFontOff() { var o = btnOpts(); return o.fontOff; }
  // the theme's button switches, read once per render (schemeCache is reset there): --button-pad-x (template pixels, minimum
  // space left / right), --button-valign: center; --game-font: off (the theme draws every text in its own font)
  var btnCache = null;
  function vaOf(v) { v = String(v || "").trim(); return v === "middle" ? "center" : /^(top|center|bottom)$/.test(v) ? v : ""; }
  function btnOpts() {
    if (btnCache && btnCache.at === schemeStamp) return btnCache;
    var cs = getComputedStyle(document.documentElement);
    btnCache = { at: schemeStamp, padX: parseFloat(cs.getPropertyValue("--button-pad-x")) || 0,
                 btnValign: vaOf(cs.getPropertyValue("--button-valign")), valign: vaOf(cs.getPropertyValue("--text-valign")),
                 fontOff: cs.getPropertyValue("--game-font").trim() === "off", bindLeft: cs.getPropertyValue("--binding-align").trim() === "left" };
    return btnCache;
  }
  // ---- Dark color scheme for the game's own colors (theme switch  :root { --game-colors: dark; })
  // The game hard-codes text and box colors for its light-gray look (black text, light-gray bars). A dark theme
  // can let the script convert them: light backgrounds -> dark gray, dark texts -> light, the hue is kept
  // (red stays red, just lighter). Without the switch (original, original-html) every color stays exactly as in the game.
  var schemeCache = null, schemeStamp = 0;
  function scheme() { if (schemeCache === null) schemeCache = getComputedStyle(document.documentElement).getPropertyValue("--game-colors").trim(); return schemeCache; }
  function toHsl(r, g, b) {
    r /= 255; g /= 255; b /= 255;
    var mx = Math.max(r, g, b), mn = Math.min(r, g, b), l = (mx + mn) / 2, h = 0, s = 0, d = mx - mn;
    if (d) { s = l > 0.5 ? d / (2 - mx - mn) : d / (mx + mn);
      h = mx === r ? (g - b) / d + (g < b ? 6 : 0) : mx === g ? (b - r) / d + 2 : (r - g) / d + 4; h /= 6; }
    return [h, s, l];
  }
  function hslCss(h, s, l, a) {
    function f(n) { var k = (n + h * 12) % 12, x = s * Math.min(l, 1 - l); return Math.round(255 * (l - x * Math.max(-1, Math.min(k - 3, 9 - k, 1)))); }
    return "rgba(" + f(0) + "," + f(8) + "," + f(4) + "," + a + ")";
  }
  function themed(css, role) {
    if (!css || scheme() !== "dark") return css;
    var m = /rgba?\(([\d.]+),\s*([\d.]+),\s*([\d.]+)(?:,\s*([\d.]+))?\)/.exec(css); if (!m) return css;
    var a = m[4] === undefined ? 1 : +m[4], hsl = toHsl(+m[1], +m[2], +m[3]), h = hsl[0], s = hsl[1], l = hsl[2];
    // one palette, no color chaos: all gray/black texts -> --scheme-text, all light surfaces -> --scheme-back;
    // only real signal colors (red, green ...) keep their hue and just get lighter
    if (role === "text" && l < 0.6) return s < 0.2 ? "var(--scheme-text, #e6e7ea)" : hslCss(h, s, 0.93 - l * 0.4, a);
    if (role === "back" && l > 0.4) return a < 0.99 ? "color-mix(in srgb, var(--scheme-back, #2a2d34) " + Math.round(a * 100) + "%, transparent)" : "var(--scheme-back, #2a2d34)";
    return css;
  }
  // The game's text colors as --text1 (normal), --text2 (mouse over/selected), --text3 (pressed/active)
  function colors(el, c1, c2, c3) {
    el.style.setProperty("--text1", themed(argb(c1, "#f0f0f0"), "text"));
    el.style.setProperty("--text2", themed(argb(c2 !== undefined ? c2 : c1, "#f0f0f0"), "text"));
    el.style.setProperty("--text3", themed(argb(c3 !== undefined ? c3 : c1, "#f0f0f0"), "text"));
  }
  function setVar(el, name, v) {
    if (v) v = themed(v, /back/.test(name) ? "back" : /text|color/.test(name) ? "text" : "");
    if (v) el.style.setProperty(name, v); else el.style.removeProperty(name);
  }

  // Auto-repeat while held (like the game arrows: click, after 400 ms every 110 ms)
  // Steps that go to the game (acked) wait for its answer (a new state): only one is under way at a time - a click while
  // one waits is dropped, never queued (for up to 1 s: a step at the end of a list changes nothing and gets no answer). When the game takes longer than 250 ms (it stalls, e.g. Best Laps reading its
  // records, a skin loading) the repeat ends: the release may not reach the page during a stall, and every late repeat
  // would start the next stall. The release is also caught outside the button, on leaving the window and when the
  // button is gone. Scrollbars and other local steps repeat freely.
  var ackSent = 0, ackN = 0;
  function ackWaiting() { return ackSent && (window.MXB_STATE_N || 0) === ackN && Date.now() - ackSent < 1000; }
  function repeater(el, fn, acked) {
    var t1, t2, held = false;
    function stop() { held = false; clearTimeout(t1); clearInterval(t2); }
    function fire(f) {
      if (acked) { ackSent = Date.now(); ackN = window.MXB_STATE_N || 0; }
      f();
    }
    function step(f) {
      if (!held || !el.isConnected || el.classList.contains("off")) { stop(); return; }
      if (acked && ackWaiting()) {
        if (Date.now() - ackSent > 250) { stop(); ackSent = 0; }
        return;
      }
      fire(f);
    }
    // right click / Shift+click: a big step (own dialogs, e.g. 10 degrees instead of 1)
    el.addEventListener("mousedown", function (e) {
      if ((e.button !== 0 && e.button !== 2) || el.classList.contains("off")) return;
      if (acked && ackWaiting()) return;
      var big = e.button === 2 || e.shiftKey, f = function () { fn(big); };
      stop(); held = true;
      fire(f);
      t1 = setTimeout(function () { t2 = setInterval(function () { step(f); }, 110); }, 400);
    });
    el.addEventListener("contextmenu", function (e) { e.preventDefault(); });
    el.addEventListener("mouseup", stop); el.addEventListener("mouseleave", stop);
    document.addEventListener("mouseup", stop, true);
    window.addEventListener("blur", stop);
  }
  function subButton(parent, cls) {
    var b = document.createElement("div"); b.className = "sub-btn " + cls; parent.appendChild(b); return b;
  }
  // Show arrow button (sprites from the game); its position is determined by the layout (Flexbox), no longer by the game rectangle
  function updSub(b, sb, show) {
    b.style.display = sb && show !== false ? "" : "none";
    if (sb) setSprites(b, sb.s1, sb.s2, sb.s3);
  }

  // ------------------------------------------------------------------ Layout attributes
  // The engine places arrows, dropdown button and checkbox as squares of element height one after another. The HTML
  // rebuilds that with Flexbox; which arrangement is given by an attribute on the template placeholder (e.g. <mx-spin arrows="split">).
  // Without an attribute the original arrangement applies. The chosen value is set on the element as data-<name> (for CSS).
  // Overview of all attributes: themes/README.md, section "Varianten".
  function opt(el, name, def, allowed) {
    var h = el._host, v = h ? h.getAttribute(name) : null;
    if (!v || (allowed && allowed.indexOf(v) < 0)) v = def;
    if (el.getAttribute("data-" + name) !== v) el.setAttribute("data-" + name, v);
    return v;
  }
  function arrange(parts) { parts.forEach(function (p, i) { if (p) p.style.order = i; }); }   // order of the parts
  var ARROWS = ["left", "split", "right", "none"];

  // Element height in px as CSS variable --hpx (for themes that want to style relative to the height)
  function setHpx(el, r) { if (r) el.style.setProperty("--hpx", ((r[3] - r[2]) * stageH()) + "px"); }

  // ------------------------------------------------------------------ Widgets
  var W = {};

  // A scrollbar on its own (own pages only, type 13: the rows of the Plugins page): exactly the DOM and classes of a
  // list's scrollbar (.w-list .scrollbar .track .knob, arrows .sub-btn), so every theme styles it like its tables.
  // it: count / vis / top (in rows), sb like a list's (sprites s1 knob, s2 track, knob height, b1/b2 arrows).
  // Actions: "scroll" with the new top row.
  W[T.SCROLL] = {
    create: function () {
      var d = document.createElement("div"); d.className = "w-scroll";
      var inner = document.createElement("div"); inner.className = "w-list"; inner.style.cssText = "position:absolute;inset:0"; d.appendChild(inner);
      var sb = d._sb = document.createElement("div"); sb.className = "scrollbar"; sb.style.cssText = "top:0;bottom:0;left:0;right:0"; inner.appendChild(sb);
      sb._up = subButton(sb, "up");
      sb._track = document.createElement("div"); sb._track.className = "track"; sb.appendChild(sb._track);
      sb._knob = document.createElement("div"); sb._knob.className = "knob"; sb._track.appendChild(sb._knob);
      sb._down = subButton(sb, "down");
      var go = function (v) { var it = d._it; if (!it) return; var max = Math.max(0, it.count - it.vis); v = Math.max(0, Math.min(max, Math.round(v))); if (v !== it.top) d._ctx.act(d._dlg, d._name, "scroll", v); };
      repeater(sb._up, function () { go(d._it.top - 1); });
      repeater(sb._down, function () { go(d._it.top + 1); });
      sb._track.addEventListener("mousedown", function (e) {
        var it = d._it; if (e.button !== 0 || !it) return;
        e.preventDefault(); e.stopPropagation();
        var tr = sb._track.getBoundingClientRect(), y = e.clientY - tr.top, ky = d._ky || 0, kh = d._kh || 0;
        if (y < ky || y > ky + kh) { go(it.top + (y < ky ? -it.vis : it.vis)); return; }   // beside the knob: page by page
        var off = y - ky, max = Math.max(1, it.count - it.vis);
        function mv(ev) { go((ev.clientY - tr.top - off) / Math.max(1, tr.height - (d._kh || 0)) * max); }
        function up() { document.removeEventListener("mousemove", mv); document.removeEventListener("mouseup", up); sb.classList.remove("drag"); }
        sb.classList.add("drag");
        document.addEventListener("mousemove", mv); document.addEventListener("mouseup", up);
      });
      return d;
    },
    update: function (el, it, dlg, ctx) {
      el._dlg = dlg; el._name = it.name; el._ctx = ctx; el._it = it;
      var s = it.sb || {}, sb = el._sb;
      setSprites(sb._track, s.s2 || "scroll"); setSprites(sb._knob, s.s1 || "scroll_box");
      if (s.b1) setSprites(sb._up, s.b1.s1, s.b1.s2, s.b1.s3); else sb._up.style.display = "none";
      if (s.b2) setSprites(sb._down, s.b2.s1, s.b2.s2, s.b2.s3); else sb._down.style.display = "none";
      // the track between the arrows (like the lists: top/bottom = arrow heights, here as a share of the bar)
      sb._track.style.top = (s.b1 ? (s.bh1 || 0) : 0) + "%"; sb._track.style.bottom = (s.b2 ? (s.bh2 || 0) : 0) + "%";
      sb.classList.toggle("inactive", it.count <= it.vis);
      // measured on the page only (a new element is not attached yet: no height, no theme values) - then next frame
      if (!el.isConnected) {   // not attached yet: once more in the next frame (only then are size and theme values known)
        if (!el._later) el._later = requestAnimationFrame(function () { el._later = 0; if (el.isConnected && el._it) W[T.SCROLL].update(el, el._it, el._dlg, el._ctx); });
        return;
      }
      // knob like the lists (drawList): proportional if the theme says so, otherwise the game's fixed small knob
      var trackH = sb._track.clientHeight, max = Math.max(0, it.count - it.vis);
      var prop = getComputedStyle(sb).getPropertyValue("--scroll-knob").trim() === "proportional";
      var kh = Math.min(trackH, prop ? Math.max(cssPx(sb._knob, "minHeight"), trackH * it.vis / Math.max(1, it.count))
                                     : Math.max(cssPx(sb._knob, "minHeight"), (s.knob || 0.022) * stageH()));
      var ky = (max ? it.top / max : 0) * (trackH - kh);
      sb._knob.style.top = ky + "px"; sb._knob.style.height = kh + "px"; el._ky = ky; el._kh = kh;
    }
  };
  W[T.DARKBOX] = {
    create: function () { var d = document.createElement("div"); d.className = "w-dark"; return d; },
    update: function (el, it) {
      if (it.raw) el.style.setProperty("--back", argb(it.color, "rgba(0,0,0,.5)"));   // a colour that is the content (swatch): never themed
      else setVar(el, "--back", argb(it.color, "rgba(0,0,0,.5)"));
      el.classList.toggle("full", !!(it.rect && it.rect[1] - it.rect[0] > 0.98));   // full-width dimming / top and bottom bars (themes: no rounding)
      el.classList.toggle("screen", !!(it.rect && it.rect[1] - it.rect[0] > 0.98 && it.rect[3] - it.rect[2] > 0.98));   // dimming behind a dialog: the whole screen (base.css)
    }
  };

  // Input monitor (ID_CONTROLS): values come ~30x/s from the plugin (MXB.inputs = [steering, throttle, brake, rear brake, clutch, riderX, riderY])
  var monitors = [];
  window.MXB = window.MXB || {};
  // Own lists (player view, players.js) in the look of the game's tables: the colours of its standard list (server list, Settings >
  // Menus theme list) as --back / --head-back / --text1..3 / --head-text1..2 - the theme maps them to --list-* (.w-list), in a dark
  // scheme they are converted like every game colour
  window.MXB.listColors = function (el) {
    setVar(el, "--back", argb(4292664540)); setVar(el, "--head-back", argb(4290032820));
    colors(el, 4283453520, 4280827120, 4278190080);
    setVar(el, "--head-text1", argb(4278190080)); setVar(el, "--head-text2", argb(4283453520));
  };
  // the game's font of its tables (main.fnt) for own HTML: its vector version, or what the theme puts in its place (--ui-font ...)
  window.MXB.tableFont = function () {
    var F = window.MXBFont; if (!F) return { family: "Arial, Helvetica, sans-serif", weight: 700 };
    if (F.isBitmap("main.fnt")) F.load(F.atlas("main.fnt"));   // (loads it if no page has asked for it yet)
    var vec = F.isBitmap("main.fnt") && F.vector(F.atlas("main.fnt"));
    if (vec) return { family: "\"" + vec + "\", Arial, sans-serif", weight: 400 };
    var c = F.css("main.fnt"); return { family: c.family, weight: c.weight, waiting: F.isBitmap("main.fnt") };
  };
  window.MXB.setInputs = function (v) { window.MXB.inputs = v; monitors.forEach(updMonitor); };
  function buildMonitor(el) {
    el.innerHTML = '<div class="mon-bars"><div class="mon-lean"><i></i></div>' +
      '<div class="mon-v"><div class="mon-bar throttle"><i></i></div><div class="mon-bar brake"><i></i></div><div class="mon-bar rearbrake"><i></i></div><div class="mon-bar clutch"><i></i></div></div></div>' +
      '<div class="mon-pad"><i></i></div>';
    el._mon = { lean: el.querySelector(".mon-lean i"), bars: el.querySelectorAll(".mon-bar i"), dot: el.querySelector(".mon-pad i") };
    monitors.push(el);
  }
  function updMonitor(el) {
    var v = window.MXB.inputs, m = el._mon; if (!v || !m || !el.isConnected) return;
    var c = function (x, a, b) { return Math.max(a, Math.min(b, x || 0)); };
    var l = c(v[0], -1, 1);                                     // steering: from the center
    m.lean.style.left = (50 + Math.min(0, l) * 50) + "%"; m.lean.style.width = (Math.abs(l) * 50) + "%";
    for (var i = 0; i < 4; i++) m.bars[i].style.height = (c(v[i + 1], 0, 1) * 100) + "%";
    m.dot.style.left = ((c(v[5], -1, 1) + 1) * 50) + "%"; m.dot.style.top = ((c(v[6], -1, 1) + 1) * 50) + "%";
  }

  W[T.BITMAP] = {
    create: function () { var d = document.createElement("div"); d.className = "w-bitmap"; return d; },
    update: function (el, it) {
      if (it.monitor === "input") {
        if (!el._mon) { el.classList.add("w-monitor"); buildMonitor(el); }
        updMonitor(el);
        return;
      }
      // Drawn by the game itself (key displays, gearbox diagram, tyre wear ...): rebuild the captured drawing.
      // it.draw = [["f",x1,y1,x2,y2,color] | ["p",x0,y0,..,x3,y3,color] | ["t",x,y,size,color,alignment,text]], relative to the element
      el.classList.toggle("custom", !!it.draw);
      if (it.draw) { drawCustom(el, it.draw, it.rect); return; }
      // an image file instead of a sprite (own dialogs, e.g. a theme's preview.png); empty = placeholder "No preview"
      if (it.url !== undefined) {
        el.classList.add("w-image");
        el.style.backgroundImage = it.url ? 'url("' + String(it.url).replace(/["\\]/g, "") + '")' : "";
        el.classList.toggle("empty", !it.url);
        return;
      }      // dialog surfaces (dialogBxH*.tga) get the class .panel and are styled entirely by the theme;
      // all other images via the sprite variables (--bg1).
      var sp = base(it.sprite);
      el.classList.toggle("native", !!it.native);
      el.classList.toggle("panel", isPanel(sp));
      if (sp && !isPanel(sp)) setSprites(el, sp); else { el.style.removeProperty("--bg1"); if (sp) el.dataset.sprite = sp; else delete el.dataset.sprite; }
    }
  };

  // SVG for fills/lines, texts as <span class="txt">. The game delivers coordinates relative to the element (0..1, may
  // extend far beyond, e.g. tyre wear 10 element heights above). Drawing happens in a layer as large as the
  // whole stage (.draw-stage), with stage coordinates - otherwise the element's pixel rounding multiplies.
  var SVGNS = "http://www.w3.org/2000/svg";
  function drawCustom(el, draw, rect) {
    var r = rect || [0, 1, 0, 1], w = (r[1] - r[0]) || 1, h = (r[3] - r[2]) || 1;
    var key = JSON.stringify(draw) + "|" + r.join(",");
    if (el._drawKey === key) return;
    el._drawKey = key;
    if (!el._svg) {
      el._stg = document.createElement("div"); el._stg.className = "draw-stage"; el.appendChild(el._stg);
      el._svg = document.createElementNS(SVGNS, "svg"); el._svg.setAttribute("class", "draw");
      el._svg.setAttribute("viewBox", "0 0 1 1"); el._svg.setAttribute("preserveAspectRatio", "none");
      el._stg.appendChild(el._svg);
      el._txt = document.createElement("div"); el._txt.className = "draw-text"; el._stg.appendChild(el._txt);
    }
    var s = el._stg.style;   // layer = stage, expressed relative to the element
    s.left = (-r[0] / w * 100) + "%"; s.top = (-r[2] / h * 100) + "%"; s.width = (100 / w) + "%"; s.height = (100 / h) + "%";
    var X = function (v) { return r[0] + v * w; }, Y = function (v) { return r[2] + v * h; };
    draw = draw.map(function (d) {   // element -> stage (0..1)
      if (d[0] === "f" || d[0] === "r") return [d[0], X(d[1]), Y(d[2]), X(d[3]), Y(d[4]), d[5]];
      if (d[0] === "p") return ["p", X(d[1]), Y(d[2]), X(d[3]), Y(d[4]), X(d[5]), Y(d[6]), X(d[7]), Y(d[8]), d[9]];
      if (d[0] === "t") return ["t", X(d[1]), Y(d[2]), d[3], d[4], d[5], d[6]];
      return d;
    });
    var shapes = "", texts = "";
    draw.forEach(function (d) {
      if (d[0] === "f") {
        var x = Math.min(d[1], d[3]), y = Math.min(d[2], d[4]);
        shapes += '<rect class="fill" x="' + x + '" y="' + y + '" width="' + Math.abs(d[3] - d[1]) + '" height="' + Math.abs(d[4] - d[2]) + '" style="--fill:' + argb(d[5]) + '"/>';
      } else if (d[0] === "r") {   // frame: as a box with border, which the browser snaps to whole pixels - like the engine's 1 px line
        var rx = Math.min(d[1], d[3]) * 100, ry = Math.min(d[2], d[4]) * 100;
        // engine: the line covers x1..x2 inclusive -> 1 px wider/taller than the rectangle (measured on the original)
        texts += '<div class="frame" style="left:' + rx + '%;top:' + ry + '%;width:calc(' + Math.abs(d[3] - d[1]) * 100 + '% + 1px);height:calc(' + Math.abs(d[4] - d[2]) * 100 + '% + 1px);--fill:' + argb(d[5]) + '"></div>';
      } else if (d[0] === "p") {
        shapes += '<polygon class="line" points="' + [d[1], d[2], d[3], d[4], d[5], d[6], d[7], d[8]].join(" ") + '" style="--fill:' + argb(d[9]) + '"/>';
      } else if (d[0] === "t") {
        var tr = d[5] === 2 ? "translate(-50%,0)" : d[5] === 1 ? "translate(-100%,0)" : "none";
        texts += '<span class="txt" style="left:' + (d[1] * 100) + '%;top:' + (d[2] * 100) + '%;--size:' + d[3] + ';--fill:' + argb(d[4]) + ';transform:' + tr + '">' + esc(d[6]) + "</span>";
      }
    });
    el._svg.innerHTML = shapes; el._txt.innerHTML = texts;
    el.classList.toggle("active", draw.length > 0);   // e.g. key pressed
  }

  W[T.TEXT] = {
    create: function () { var d = document.createElement("div"); d.className = "w-text"; return d; },
    update: function (el, it, dlg, ctx) {
      setVar(el, "--back", argb(it.back, ""));
      el.classList.toggle("has-back", !!(it.back >>> 24));   // text with its own background (heading bars, info bars) - for themes
      var bk = it.back >>> 0; el.classList.toggle("dark-back", !!(bk >>> 24) && ((bk & 255) * 0.2126 + ((bk >>> 8) & 255) * 0.7152 + ((bk >>> 16) & 255) * 0.0722) < 64);   // black heading bars
      colors(el, it.color);
      label(el, it, ctx.label(it));
    }
  };

  W[T.BUTTON] = {
    create: function () {
      var b = document.createElement("button"); b.className = "w-button";
      b.addEventListener("click", function () { if (!b.disabled) b._ctx.click(b._dlg, b._name); });
      b.addEventListener("mouseenter", function () { if (window.MXBSound) window.MXBSound.hover(b); });   // the game's hover sound
      return b;
    },
    update: function (el, it, dlg, ctx) {
      el._dlg = dlg; el._name = it.name; el._ctx = ctx;
      // Without sprite 1 the button is invisible in the game until the mouse is over it (e.g. main menu) -> leave --bg1 empty
      setSprites(el, it.s1, it.s2, it.s3);
      if (!it.s1) { el.style.setProperty("--bg1", "transparent"); el.style.setProperty("--frame1", "transparent"); }
      colors(el, it.c1, it.c2, it.c3);
      el.classList.toggle("on", !!it.on);
      el.disabled = !!it.disabled || !!dlg.blocked;
      label(el, it, ctx.label(it));
    }
  };

  W[T.TAB] = {
    create: function () {
      var b = document.createElement("button"); b.className = "w-tab";
      b.addEventListener("click", function () { if (!b.disabled) b._ctx.act(b._dlg, b._name, "select"); });
      return b;
    },
    update: function (el, it, dlg, ctx) {
      el._dlg = dlg; el._name = it.name; el._ctx = ctx;
      setSprites(el, it.s1, it.s2);   // --bg1 = tab, --bg2 = active tab
      colors(el, it.c1, it.c1, it.c2);
      el.classList.toggle("active", !!it.active);
      el.disabled = !!it.disabled || !!dlg.blocked;
      label(el, it, ctx.label(it));
    }
  };

  W[T.SPIN] = {
    create: function () {
      var d = document.createElement("div"); d.className = "w-spin";
      d._t = document.createElement("div"); d._t.className = "spin-text"; d.appendChild(d._t);
      d._b1 = subButton(d, "b1"); d._b2 = subButton(d, "b2");
      repeater(d._b1, function (big) { d._ctx.act(d._dlg, d._name, "dec", big && d._dlg.own ? "big" : undefined); }, true);
      repeater(d._b2, function (big) { d._ctx.act(d._dlg, d._name, "inc", big && d._dlg.own ? "big" : undefined); }, true);
      return d;
    },
    update: function (el, it, dlg, ctx) {
      el._dlg = dlg; el._name = it.name; el._ctx = ctx;
      // arrows: left = ◀▶ text (spin.type 0), split = ◀ text ▶ (spin.type 1), right = text ◀▶, none = no arrows
      var arrows = opt(el, "arrows", it.layout ? "split" : "left", ARROWS);
      updSub(el._b1, it.b1, arrows !== "none"); updSub(el._b2, it.b2, arrows !== "none");
      arrange(arrows === "split" ? [el._b1, el._t, el._b2] : arrows === "right" ? [el._t, el._b1, el._b2] : [el._b1, el._b2, el._t]);
      colors(el._t, it.color);
      label(el._t, it, it.text || "");
      el.classList.toggle("off", !!it.disabled || !!dlg.blocked);
    }
  };

  W[T.SLIDER] = {
    create: function () {
      var d = document.createElement("div"); d.className = "w-slider";
      d._track = document.createElement("div"); d._track.className = "track"; d.appendChild(d._track);
      d._knob = document.createElement("div"); d._knob.className = "knob"; d._track.appendChild(d._knob);
      d._b1 = subButton(d, "b1"); d._b2 = subButton(d, "b2");
      var last = 0, pend = null;
      function send(v, force) {
        v = Math.max(0, Math.min(d._it.count, v));
        d._view = v; render(d);
        var now = Date.now();
        if (force || now - last > 40) { last = now; d._ctx.act(d._dlg, d._name, "set", v); pend = null; }
        else pend = v;
      }
      function fromX(x) {
        var r = d._track.getBoundingClientRect(), it = d._it;
        var len = it.vertical ? r.height : r.width, p = it.vertical ? x.y - r.top : x.x - r.left;
        if (d._fields) return Math.max(0, Math.min(it.count, Math.floor(p / Math.max(1, len) * (it.count + 1))));   // field under the mouse
        var kp = Math.min(d._kpx || 0, len - 1);   // knob center follows the mouse
        var f = (p - kp / 2) / Math.max(1, len - kp);
        f = Math.max(0, Math.min(1, f));
        return Math.round(f * it.count);
      }
      d._track.addEventListener("mousedown", function (e) {
        if (e.button !== 0 || d.classList.contains("off")) return;
        d._drag = true; send(fromX({ x: e.clientX, y: e.clientY }));
        function mv(ev) { send(fromX({ x: ev.clientX, y: ev.clientY })); }
        function up() { d._drag = false; document.removeEventListener("mousemove", mv); document.removeEventListener("mouseup", up);
                        send(pend !== null ? pend : d._view, true); }
        document.addEventListener("mousemove", mv); document.addEventListener("mouseup", up);
      });
      repeater(d._b1, function () { send((d._view !== undefined ? d._view : d._it.value) - 1, true); }, true);
      repeater(d._b2, function () { send((d._view !== undefined ? d._view : d._it.value) + 1, true); }, true);
      return d;
    },
    update: function (el, it, dlg, ctx) {
      el._dlg = dlg; el._name = it.name; el._ctx = ctx; el._it = it;
      if (!el._drag) el._view = it.value;
      // arrows: ends = ◀ track ▶ (original with arrows), left = ◀▶ track, right = track ◀▶, none = track only
      var arrows = opt(el, "arrows", it.arrows ? "ends" : "none", ["ends", "left", "right", "none"]);
      updSub(el._b1, it.b1, arrows !== "none"); updSub(el._b2, it.b2, arrows !== "none");
      arrange(arrows === "left" ? [el._b1, el._b2, el._track] : arrows === "right" ? [el._track, el._b1, el._b2] : [el._b1, el._track, el._b2]);
      // .mnu slider { sprite1 = knob (slider_box.tga, size "size"), sprite2 = track (slider.tga) } - measured on the original
      setSprites(el._track, it.s2 || "");
      setSprites(el._knob, it.s1 || "slider_box");
      // without track sprite (e.g. replay timeline) -> .progress
      // (not the calibration's axis marker c_box: the game draws only that small box at the axis value, no bar)
      // the replay timeline: a light bar with the game's own knob (r_box) like in the original - handle (a bar filled up to the value: progress)
      var handle = !it.s2 && /^r_box/i.test(it.s1 || "");
      // the replay's start / end marks (id_marker_start / id_marker_end): only the small triangle picture at the value, no bar behind it
      var marker = !it.s2 && /^marker(start|end)/i.test(it.s1 || "");
      el.classList.toggle("handle", handle || marker);
      el.classList.toggle("marker", marker);
      el.classList.toggle("progress", !it.s2 && !handle && !marker && !/^c_box/i.test(it.s1 || ""));
      el.classList.toggle("vertical", !!it.vertical);
      el.classList.toggle("off", !!it.disabled || !!it.readonly || !!dlg.blocked);
      queueSlider(el);
    }
  };
  // Sliders are measured and placed together at the end of the render (a microtask, before the frame is drawn): each one read its
  // track size and theme values between the DOM changes of the others - a full layout per slider (graphics tab: most of its render
  // time on a slowed CPU, 2026-12-08). Now: all are read first (one layout), then all are set.
  var sliderQueue = [];
  function queueSlider(el) {
    if (sliderQueue.indexOf(el) >= 0) return;
    sliderQueue.push(el);
    if (sliderQueue.length === 1) Promise.resolve().then(function () {
      var q = sliderQueue; sliderQueue = [];
      var m = q.map(measure);
      q.forEach(function (el, i) { apply(el, m[i]); });
    });
  }
  function measure(el) {
    var it = el._it, k = el._knob, tr = el._track.getBoundingClientRect(), len = it.vertical ? tr.height : tr.width;
    return { len: len, thick: it.vertical ? tr.width : tr.height, fieldsCss: getComputedStyle(el).getPropertyValue("--slider-steps").trim() === "fields", min: cssPx(k, it.vertical ? "minHeight" : "minWidth") };
  }
  function render(el) { apply(el, measure(el)); }
  function apply(el, ms) {
    var it = el._it, f = it.count > 0 ? el._view / it.count : 0, k = el._knob;
    var kpx = (it.knob || 0.022) * stageH();
    var len = ms.len;
    if (el.classList.contains("progress")) {   // bar from 0 to the value
      if (it.vertical) { k.style.left = "0"; k.style.width = "100%"; k.style.top = (100 - f * 100) + "%"; k.style.height = (f * 100) + "%"; }
      else { k.style.top = "0"; k.style.height = "100%"; k.style.left = "0"; k.style.width = (f * 100) + "%"; }
      el._kpx = 0; return;
    }
    // Original: knob always knob-size, position proportional (value / count) on the track - even with few steps.
    // Theme switch --slider-steps: fields (e.g. mxbui-original): split stepped sliders (up to 11 steps) into equally sized fields,
    // the knob fills exactly one field, separators (.ticks) on the field borders, click selects the field under the mouse.
    var steps = it.count > 0 && it.count <= 10 && len > 0 ? it.count + 1 : 0;
    el.classList.toggle("stepped", !!steps);
    el._fields = !!steps && ms.fieldsCss;
    kpx = Math.max(kpx, ms.min);   // the theme may set a minimum length
    if (el.classList.contains("handle") && !it.vertical && ms.thick > 0) kpx = ms.thick;   // the knob is square (as high as the bar)
    el._kpx = kpx;
    var key = steps + "|" + Math.round(len);
    if (el._ticks !== key) {
      el._ticks = key;
      var tk = el._track.querySelector(".ticks"); if (tk) tk.remove();
      if (steps) {
        tk = document.createElement("div"); tk.className = "ticks"; var h = "";
        for (var i = 1; i < steps; i++) h += "<i style=\"" + (it.vertical ? "top" : "left") + ":" + (i / steps * 100) + "%\"></i>";
        tk.innerHTML = h; el._track.insertBefore(tk, el._knob);
      }
    }
    if (el._fields) {
      var pos = Math.round(f * it.count) / steps * 100, sz = 100 / steps + "%";
      if (it.vertical) { k.style.height = sz; k.style.width = "100%"; k.style.left = "0"; k.style.top = pos + "%"; }
      else { k.style.width = sz; k.style.height = "100%"; k.style.top = "0"; k.style.left = pos + "%"; }
      el._kpx = 0; return;
    }
    if (it.vertical) { k.style.height = kpx + "px"; k.style.width = "100%"; k.style.left = "0"; k.style.top = "calc(" + (f * 100) + "% - " + (f * kpx) + "px)"; }
    else { k.style.width = kpx + "px"; k.style.height = "100%"; k.style.top = "0"; k.style.left = "calc(" + (f * 100) + "% - " + (f * kpx) + "px)"; }
  }

  function makeCheck(cls, action) {
    return {
      create: function () {
        var b = document.createElement("button"); b.className = cls;
        b._box = document.createElement("span"); b._box.className = "box"; b.appendChild(b._box);
        b.addEventListener("click", function () {
          if (b.disabled) return;
          if (action === "set") b._ctx.act(b._dlg, b._name, "set", b._it.checked ? 0 : 1);
          else b._ctx.act(b._dlg, b._name, "select");
        });
        return b;
      },
      update: function (el, it, dlg, ctx) {
        el._dlg = dlg; el._name = it.name; el._ctx = ctx; el._it = it;
        var r = it.rect, w = r ? r[1] - r[0] : 1, h = r ? r[3] - r[2] : 1;
        // icon: position/size from the .mnu (spritepos/spritesize, relative to the rectangle)
        var sx = it.ssx || (h * 9 / 16), sy = it.ssy || h;
        // box: left = box on the left, text to its right (original) | right = text on the left, box on the right
        var side = opt(el, "box", "left", ["left", "right"]);
        el._box.style.left = side === "right" ? "auto" : ((it.spx || 0) / w * 100) + "%";
        el._box.style.right = side === "right" ? ((it.spx || 0) / w * 100) + "%" : "auto";
        el._box.style.top = ((it.spy || 0) / h * 100) + "%";
        el._box.style.width = (sx / w * 100) + "%"; el._box.style.height = (sy / h * 100) + "%";
        setSprites(el._box, it.s1, it.s2);   // --bg1 = empty, --bg2 = checked
        el.classList.toggle("checked", !!it.checked);
        el.disabled = !!it.disabled || !!dlg.blocked;
        colors(el, it.color);
        // with the box on the right, the text moves left by the box width
        label(el, side === "right" ? Object.assign({}, it, { px: Math.max(0, (it.px || 0) - sx) }) : it, ctx.label(it));
      }
    };
  }
  W[T.CHECKBOX] = makeCheck("w-check", "set");
  W[T.RADIO] = makeCheck("w-check w-radio", "select");

  // a password field: marked by the item (own popups), or the game's password fields by their name - the game itself does not
  // mark them (server browser World / LAN "id_password", the join window "ID_PASSWORD", Host setup)
  function isPassword(it) { return !!(it && (it.password || /^id_password$/i.test(it.name || ""))); }
  var EYE = '<svg viewBox="0 0 24 24" width="100%" height="100%" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">' +
            '<path d="M1 12s4-7 11-7 11 7 11 7-4 7-11 7S1 12 1 12z"/><circle cx="12" cy="12" r="3"/></svg>';
  var EYE_OFF = '<svg viewBox="0 0 24 24" width="100%" height="100%" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">' +
            '<path d="M1 12s4-7 11-7 11 7 11 7-4 7-11 7S1 12 1 12z"/><circle cx="12" cy="12" r="3"/><path d="M3 3l18 18"/></svg>';
  W[T.EDIT] = {
    create: function (it) {
      var d = document.createElement("div"); d.className = "w-edit";
      var inp = document.createElement(it.multiline ? "textarea" : "input");
      inp.spellcheck = false; inp.autocomplete = "off"; inp.setAttribute("autocapitalize", "off"); inp.setAttribute("data-lpignore", "true"); inp.setAttribute("data-1p-ignore", "");   // no autofill / password manager
      ["copy", "cut"].forEach(function (ev) { inp.addEventListener(ev, function (e) { if (inp._pw) e.preventDefault(); }); });   // (a password field cannot be copied)
      // Password fields show "*" in the UI font (like the original): the field holds the stars, the real text is kept in inp._real;
      // inp.value reads / writes the real text everywhere else in the code (instance property over the native one).
      if (inp.tagName === "INPUT") {
        var nat = Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, "value");
        var stars = function (n) { return new Array(n + 1).join("*"); };
        Object.defineProperty(inp, "value", { configurable: true,
          get: function () { return inp._pw ? (inp._real || "") : nat.get.call(inp); },
          set: function (v) { v = v === null || v === undefined ? "" : String(v); if (inp._pw) { inp._real = v; nat.set.call(inp, stars(v.length)); } else nat.set.call(inp, v); } });
        inp._setPw = function (on) {   // switch between plain and password display without losing the text
          if (!!on === !!inp._pw) return;
          if (on) { var cur = nat.get.call(inp); inp._pw = true; inp._real = cur; nat.set.call(inp, stars(cur.length)); }
          else { var r = inp._real || ""; inp._pw = false; nat.set.call(inp, r); inp._real = ""; }
        };
        inp.addEventListener("beforeinput", function (e) {
          if (!inp._pw) return;
          e.preventDefault();
          var t = e.inputType || "", r = inp._real || "", a0 = inp.selectionStart || 0, b0 = inp.selectionEnd || 0, ins = "";
          if (t.indexOf("insert") === 0 && t !== "insertLineBreak" && t !== "insertParagraph") ins = e.data != null ? e.data : (e.dataTransfer ? e.dataTransfer.getData("text") : "");
          else if (t.indexOf("delete") === 0) {
            if (a0 === b0) {
              if (t === "deleteContentBackward") a0 = Math.max(0, a0 - 1);
              else if (t === "deleteContentForward") b0 = Math.min(r.length, b0 + 1);
              else if (/Backward$/.test(t)) a0 = 0;          // word / line backward
              else b0 = r.length;                             // word / line forward
            }
          } else return;                                      // undo, line breaks ...: nothing
          var nr = r.slice(0, a0) + ins + r.slice(b0), max = inp.maxLength > 0 ? inp.maxLength : 0;
          if (max && nr.length > max) { ins = ins.slice(0, Math.max(0, ins.length - (nr.length - max))); nr = r.slice(0, a0) + ins + r.slice(b0); }
          inp._real = nr; nat.set.call(inp, stars(nr.length));
          inp.setSelectionRange(a0 + ins.length, a0 + ins.length);
          inp.dispatchEvent(new Event("input", { bubbles: true }));   // like typing: the "ongoing input" handler reads inp.value (the real text)
        });
      }
      d.appendChild(inp); d._in = inp;
      var timer = null;
      inp.addEventListener("focus", function () { d._focus = true; d._typed = false; d._backup = inp.value; d._ctx.kbd(true); });   // remember state for Esc
      // focus lost: keep the text but do NOT submit (like the original, msg 0x11/4) - otherwise e.g. a chat line would be sent
      inp.addEventListener("blur", function () { d._focus = false; d._ctx.kbd(false); if (d._dirty) { d._dirty = false; d._ctx.act(d._dlg, d._name, "blur", inp.value); } });
      inp.addEventListener("input", function () {
        d._dirty = true; d._typed = true; clearTimeout(timer);
        timer = setTimeout(function () { d._ctx.act(d._dlg, d._name, "input", inp.value); }, 150);
      });
      inp.addEventListener("keydown", function (e) {
        e.stopPropagation();   // keys belong to the field, not to the menu navigation
        // like the original (FUN_1401fc730): Enter always submits, even in multi-line fields (no line break via key);
        // Esc restores the previous text and reports "cancelled"
        // own multi-line fields that want line breaks (it.newlines, e.g. "What happened?" of a report): Enter = a new line, Ctrl+Enter submits
        if (e.key === "Enter" && d._it && d._it.newlines && !e.ctrlKey) return;
        if (e.key === "Enter") { e.preventDefault(); clearTimeout(timer); d._dirty = false; d._typed = false; d._committed = Date.now(); d._ctx.act(d._dlg, d._name, "commit", inp.value); }   // (_committed: the game's answer - an emptied chat line - is taken although the field has the focus)
        if (e.key === "Escape") {
          e.preventDefault(); clearTimeout(timer); inp.value = d._backup !== undefined ? d._backup : (d._it ? d._it.text : ""); d._dirty = false; d._ctx.act(d._dlg, d._name, "cancel", inp.value); inp.blur();
          // a dialog with a Cancel / Back button (Save As, Export ...): Esc also closes it, like in the game - not only the typing
          var dlgEl = d.closest && d.closest(".g-dlg");
          var cancel = dlgEl && Array.prototype.find.call(dlgEl.querySelectorAll(".g-item.w-button"), function (b) { return /^(id_cancel|id_back|id_no|id_close)$/i.test(b.dataset.item || "") && b.offsetParent; });
          if (cancel) setTimeout(function () { cancel.click(); }, 0);
        }
      });
      return d;
    },
    update: function (el, it, dlg, ctx) {
      el._dlg = dlg; el._name = it.name; el._ctx = ctx; el._it = it;
      var inp = el._in;
      // Password fields are NOT <input type="password">: a browser (the UI editor in Edge) would take the page for a login form and
      // offer to save / update a password. A text field that shows "*" itself (see the input's value property) does without that.
      if (inp.tagName === "INPUT") {   // textarea (multi-line) has no type
        inp.type = "text";
        var pw = isPassword(it);
        // the eye at the right end: shows / hides the password (only for this field, until the page is left)
        if (pw && !el._eye) {
          el._eye = document.createElement("span"); el._eye.className = "pw-eye"; el._eye.title = "Show password";
          el._eye.addEventListener("mousedown", function (e) { e.preventDefault(); e.stopPropagation(); });   // (the field keeps its focus)
          el._eye.addEventListener("click", function (e) {
            e.preventDefault(); e.stopPropagation();
            el._reveal = !el._reveal; el._eye.innerHTML = el._reveal ? EYE_OFF : EYE; el._eye.title = el._reveal ? "Hide password" : "Show password";
            inp._setPw(!el._reveal);
          });
          el._eye.innerHTML = EYE; el.appendChild(el._eye);
          var eyeColour = function () { if (el._eye) el._eye.style.color = getComputedStyle(inp).color; };
          inp.addEventListener("focus", function () { setTimeout(eyeColour, 0); });
          inp.addEventListener("blur", function () { setTimeout(eyeColour, 0); });
        }
        el.classList.toggle("has-eye", pw && !it.readonly);
        if (el._eye) el._eye.style.display = pw && !it.readonly ? "" : "none";
        // (the eye in the field's own text colour - every theme colours the input itself, also while typing)
        if (el._eye && pw) { var tc = getComputedStyle(inp).color; if (el._eye.style.color !== tc) el._eye.style.color = tc; }
        var masked = pw && !el._reveal;
        if (!inp._pw !== !masked) { inp._setPw(masked); inp.setAttribute("autocomplete", pw ? "off" : "on"); }
      }
      inp.readOnly = !!it.readonly; inp.disabled = !!it.disabled || !!dlg.blocked;
      if (inp.maxLength !== (it.maxlen > 2 ? it.maxlen - 2 : 524288) && it.maxlen > 2) inp.maxLength = it.maxlen - 2;
      if (inp.placeholder !== (it.placeholder || "")) inp.placeholder = it.placeholder || "";   // (our own fields: a hint in an empty field)
      // (while it has the focus the game's text is not taken - the caret would jump while typing; right after Enter it is: the game
      // empties a chat line it sent - the line stayed, a second Enter sent the message again)
      var afterCommit = el._committed && Date.now() - el._committed < 3000 && !el._typed;
      if ((!el._focus || afterCommit) && inp.value !== it.text) { inp.value = it.text; if (afterCommit) el._committed = 0; }
      // chat history and similar: read-only, multi-line, lines with their own color -> as a list of lines (.log > .line) instead of a text field
      var asLog = !!(it.readonly && it.multiline && it.lineText);
      el.classList.toggle("log", asLog);
      if (asLog) {
        if (!el._log) { el._log = document.createElement("div"); el._log.className = "log-lines"; el.appendChild(el._log); }
        // better chat: avatar + Steam name in front of a rider's line - only in chat windows (the loading screen shows its hints in the same
        // kind of field: no chat look there)
        var isChat = /chat/i.test((dlg && dlg.name) || "");
        el.classList.toggle("bc-chatlog", isChat);
        var bc = isChat ? window.MXBChat : null;
        var key = JSON.stringify(it.lineText) + (bc ? "|" + bc.version() : "");
        if (el._logKey !== key) {
          el._logKey = key;
          el._log.innerHTML = (bc ? bc.merge(it.lineText) : it.lineText).map(function (l) { return '<div class="line ' + (bc ? bc.kind(l[1]) : "") + '"' + (l[0] === null ? "" : ' style="--line:' + argb(l[0]) + '"') + '>' + ((bc ? bc.line(l[1]) : esc(l[1])) || "&nbsp;") + "</div>"; }).join("");
          el._log.scrollTop = it.scrollTop ? 0 : el._log.scrollHeight;   // newest line visible, like in the game (own boxes like the credits: from the top)
        }
        inputFont(el._log, it);
        // lines without their own colour (own boxes like the credits): the colour the theme gives its text fields
        if (it.scrollTop) { var fc = getComputedStyle(inp).color; if (el._log.style.color !== fc) el._log.style.color = fc; }
        el._log.style.textAlign = it.align === 2 ? "center" : it.align === 1 ? "right" : "";   // like the game (e.g. the loading screen tip: centred)
        // read-only text boxes that are not a chat (the loading screen's tip): the whole text, from its start, without a scrollbar - a
        // tip longer than the box grows it to both sides (the tip began mid-sentence with a scrollbar beside it)
        el.classList.toggle("log-fit", !isChat && !it.scrollTop);
      }
      // the game gives the field focus (e.g. chat opened with "T") -> keyboard goes straight to the HTML field;
      // if the game takes it away again, give focus back (only if it came from the game, not after our own click)
      // riding: the game itself types into the chat (T ... Enter / Esc) - the field only mirrors the game's text with a cursor mark and
      // never takes the keyboard (taking it left the game in its chat mode after Enter: no key worked any more)
      var mirror = document.body.classList.contains("ride") && !/^idd_mxbui/i.test((dlg && dlg.name) || "");
      el.classList.toggle("ride-mirror", mirror);
      if (mirror) {
        inp.tabIndex = -1;
        if (el._focus) inp.blur();
        var shown = it.focused ? (it.text || "") + "_" : (it.text || "");
        if (inp.value !== shown) { inp.value = shown; inp.scrollLeft = inp.scrollWidth; }   // long text: show its end, like the game
        el.classList.toggle("native-focus", !!it.focused);
      } else if (it.focused && !el._focus && !inp.disabled && !inp.readOnly) { el._autoFocus = true; setTimeout(function () { inp.focus(); var n = inp.value.length; try { inp.setSelectionRange(n, n); } catch (e) {} }, 0); }
      // the game ended its editing (closed the chat by itself): give the focus back - but not while the player types: every typed character
      // ends the game's own editing (plugin, action "input"), so the field lost its focus after the first letter
      else if (!it.focused && el._focus && el._autoFocus && !el._typed) { el._autoFocus = false; inp.blur(); }
      setVar(el, "--back", argb(it.back, "rgba(220,220,220,1)"));
      colors(el, it.c1 !== undefined ? it.c1 : 0xff505050, it.c2 !== undefined ? it.c2 : 0xff000000);   // --text1 normal, --text2 while typing
      inputFont(inp, it, 0.028);   // the field's game font (vector version), not Arial
      var al = el._host && el._host.getAttribute("align");   // align="left|center|right" on the placeholder, otherwise like in the game
      inp.style.textAlign = al || (it.align === 2 ? "center" : it.align === 1 ? "right" : "left");
      inp.style.paddingLeft = ((it.px || 0.003) * stageW()) + "px";
    }
  };

  // ------------------------------------------------------------------ List
  // Rows and header are drawn in the canvas (thousands of entries, game font). Their colors still come from the theme:
  // the script reads the element's CSS variables --list-* (see themes/original.css, section "Lists").
  // The scrollbar is normal HTML (.scrollbar > .up, .track > .knob, .down) and is styled like a slider.
  var imgCache = {};
  function uiImg(name) {
    var b = base(name); if (!b) return null;
    if (!imgCache[b]) { var im = new Image(); im.onload = function () { im._ok = true; redrawAll(); }; im.src = "img/ui/" + b + ".png"; imgCache[b] = im; }
    return imgCache[b]._ok ? imgCache[b] : null;
  }
  // the game's own sprites by handle (an image cell of a list: the replay's team.tga / status icon): the plugin reads each picture from the
  // game once and sends it as RGBA (sprites.h); until it has come the cell stays empty
  var gameSprites = {};
  window.MXBSprite = {
    set: function (m) {
      try {
        var raw = atob(m.d), n = m.w * m.ht * 4;
        if (!(m.w > 0 && m.ht > 0) || raw.length !== n) return;
        var cv = document.createElement("canvas"); cv.width = m.w; cv.height = m.ht;
        var cx = cv.getContext("2d"), id = cx.createImageData(m.w, m.ht);
        // (glGetTexImage gives the rows bottom-up: the game draws the sprite with the texture's v flipped)
        var rowB = m.w * 4;
        for (var yy = 0; yy < m.ht; yy++) { var src = (m.ht - 1 - yy) * rowB, dst = yy * rowB; for (var xx = 0; xx < rowB; xx++) id.data[dst + xx] = raw.charCodeAt(src + xx); }
        cx.putImageData(id, 0, 0);
        // the same picture without its translucent parts (the status icon's grey box): for the themes that put the row's background behind it
        var cv2 = document.createElement("canvas"); cv2.width = m.w; cv2.height = m.ht;
        var id2 = cx.createImageData(m.w, m.ht); id2.data.set(id.data);
        for (var q = 3; q < id2.data.length; q += 4) if (id2.data[q] < 230) id2.data[q] = 0;
        cv2.getContext("2d").putImageData(id2, 0, 0);
        cv.clean = cv2;
        gameSprites[m.h] = cv; redrawAll();
      } catch (e) {}
    },
    get: function (h) { return gameSprites[h] || null; }
  };
  var lists = [];
  function redrawAll() { lists.forEach(function (l) { if (l.isConnected && l._it) drawList(l); }); }
  // size of a list changed (window, fullscreen) -> redraw
  var listResize = window.ResizeObserver ? new ResizeObserver(function (es) { es.forEach(function (e) { if (e.target._it) drawList(e.target); }); }) : null;

  // Mouse wheel / touchpad -> rows: 3 rows per wheel notch (100 px), smaller steps add up - a touchpad sends many small events and
  // scrolled 3 rows on each of them ("scrolling on the laptop is very fast"). acc: an object that keeps the rest.
  function wheelRows(e, acc) {
    var px = e.deltaMode === 1 ? e.deltaY * 100 / 3 : e.deltaMode === 2 ? e.deltaY * 1000 : e.deltaY;
    acc.v = (acc.v || 0) + px;
    if (acc.t && Date.now() - acc.t > 400) acc.v = px;   // (a new gesture: no rest from the last one)
    acc.t = Date.now();
    var rows = acc.v > 0 ? Math.floor(acc.v / (100 / 3)) : Math.ceil(acc.v / (100 / 3));
    acc.v -= rows * 100 / 3;
    return rows;
  }
  window.MXBWheelRows = wheelRows;
  // A sorted table keeps its order when rows are added: the game sorts only when a header is clicked, rows that arrive later (the
  // server browser after Refresh) were just appended. The rows are ordered here by the column and direction the
  // game reports - numbers as numbers ("0/24", "8m + 2", ping), text alphabetically; the rows keep their game index (r.i), so
  // selecting / joining is unchanged.
  function sortedRows(it) {
    if (!it.sortbar || !it.sortFlag || !(it.sortCol >= 0) || !it.rows || it.rows.length < 2 || it.presorted) return it;   // (presorted: a page ordered the rows itself - the server browser's groups)
    var c = it.sortCol, dir = it.sortDesc ? -1 : 1;
    var keyOf = function (r) {
      var t = String((r.c && r.c[c] && r.c[c].t) || "").trim(), m = /^[-+]?\d+(?:[.,]\d+)?/.exec(t);
      return m ? { n: parseFloat(m[0].replace(",", ".")), t: t.toLowerCase() } : { n: null, t: t.toLowerCase() };
    };
    var rows = it.rows.map(function (r, i) { return { r: r, k: keyOf(r), i: i }; });
    rows.sort(function (a, b) {
      var x = a.k, y = b.k, v;
      if (x.n !== null && y.n !== null) v = x.n - y.n;
      else if (x.n !== null || y.n !== null) v = x.n !== null ? -1 : 1;   // (numbers before text like "-", in both directions)
      else v = x.t < y.t ? -1 : x.t > y.t ? 1 : 0;
      if (v && (x.n === null) === (y.n === null)) v *= dir;
      return v || a.i - b.i;
    });
    return Object.assign({}, it, { rows: rows.map(function (o) { return o.r; }) });
  }
  window.MXBSortedRows = sortedRows;   // (serverbrowser.js sorts the rows BEFORE it groups them, then marks the list presorted)
  // The sort order of a table (the game sorts; a click on a header = action "sort"): what the player chose is remembered per table
  // and set again when the game forgets it - e.g. the server browser after a refresh. The game toggles the
  // direction on a second click of the same column: up to two clicks, each only after the game showed the last one.
  function keepSort(el, it, dlg, ctx) {
    if (!it.sortbar || it.noKeepSort || dlg.blocked || document.body.classList.contains("preview")) return;
    var k = "mxbui.sort." + dlg.name + "." + it.name, now = Date.now(), cur = { c: it.sortFlag ? it.sortCol : -1, d: it.sortDesc ? 1 : 0 };   // (no arrow: not sorted)
    var want; try { want = JSON.parse(localStorage.getItem(k) || "null"); } catch (e) { want = null; }
    if (el._sortByUser && now - el._sortByUser < 2000) {   // the player's own click: its result is the new choice
      if (el._sortSeen !== cur.c + "|" + cur.d && cur.c >= 0) { try { localStorage.setItem(k, JSON.stringify(cur)); } catch (e) {} el._sortByUser = 0; }
      el._sortSeen = cur.c + "|" + cur.d; return;
    }
    el._sortSeen = cur.c + "|" + cur.d;
    if (!want || want.c < 0 || !it.count || (want.c === cur.c && want.d === cur.d)) { el._sortTries = 0; return; }
    if (el._sortAt && now - el._sortAt < 700) return;   // (the last click not shown yet)
    if ((el._sortTries = (el._sortTries || 0) + 1) > 3) return;   // (the game does not take it: give up until it changes again)
    el._sortAt = now;
    ctx.act(dlg, it.name, "sort", want.c);
  }
  W[T.LIST] = {
    create: function () {
      var d = document.createElement("div"); d.className = "w-list";
      var cv = d._cv = document.createElement("canvas"); d.appendChild(cv);
      d._top = 0; d._hover = -1; d._hhover = -1; d._sbBtn = 0;
      lists.push(d);
      if (listResize) listResize.observe(d);
      function hit(e) {
        var r = cv.getBoundingClientRect(); return { x: e.clientX - r.left, y: e.clientY - r.top };
      }
      function rowAt(p) {
        var L = d._L; if (!L) return -1;
        if (p.x < L.x0 || p.x > L.x0 + L.rowsW || p.y < L.headH) return -1;
        var k = Math.floor((p.y - L.headH) / L.rowH) + d._top;
        return k >= 0 && k < d._it.rows.length ? k : -1;
      }
      function colAt(p) {
        var L = d._L; if (!L || p.y >= L.headH) return -1;
        var x = p.x - L.x0;   // columns start at x0 (scrollbar on the left)
        for (var i = 0; i < L.colX.length; i++) if (x >= L.colX[i] && x < L.colX[i] + L.colW[i]) return i;
        return -1;
      }
      function scrollTo(v) { var L = d._L; if (!L) return; d._top = Math.max(0, Math.min(L.maxTop, Math.round(v))); drawList(d); }
      d._redraw = function () { drawList(d); };   // (nav.js: the chosen column header)
      // the list's tooltip (server browser: D / P / Comp ... explained) belongs to the column headers only - over the rows it stayed on screen
      // all the time (uiglobal.js asks before it counts the list as hovered)
      d._tipHit = function (e) { var L = d._L; if (!L || !(L.headH > 0)) return true; var r = cv.getBoundingClientRect(); return e.clientY - r.top < L.headH; };
      var wacc = {};
      d.addEventListener("wheel", function (e) { e.preventDefault(); var n = wheelRows(e, wacc); if (n) scrollTo(d._top + n); }, { passive: false });
      // scrollbar (HTML): arrows, track, knob
      var sb = d._sb = document.createElement("div"); sb.className = "scrollbar"; d.appendChild(sb);
      sb._up = subButton(sb, "up");
      sb._track = document.createElement("div"); sb._track.className = "track"; sb.appendChild(sb._track);
      sb._knob = document.createElement("div"); sb._knob.className = "knob"; sb._track.appendChild(sb._knob);
      sb._down = subButton(sb, "down");
      repeater(sb._up, function () { scrollTo(d._top - 1); });
      repeater(sb._down, function () { scrollTo(d._top + 1); });
      sb._track.addEventListener("mousedown", function (e) {
        var L = d._L; if (e.button !== 0 || !L || d.classList.contains("off")) return;
        var tr = sb._track.getBoundingClientRect(), y = e.clientY - tr.top;
        if (y < L.knobY || y > L.knobY + L.knobH) { scrollTo(d._top + (y < L.knobY ? -L.vis : L.vis)); return; }   // beside the knob: page by page
        var off = y - L.knobY;
        function mv(ev) { var L2 = d._L, f = (ev.clientY - tr.top - off) / Math.max(1, tr.height - L2.knobH); scrollTo(f * L2.maxTop); }
        function up() { document.removeEventListener("mousemove", mv); document.removeEventListener("mouseup", up); sb.classList.remove("drag"); }
        sb.classList.add("drag");
        document.addEventListener("mousemove", mv); document.addEventListener("mouseup", up);
      });
      cv.addEventListener("mousemove", function (e) {
        var p = hit(e), L = d._L; if (!L) return;
        var h = rowAt(p), hc = colAt(p);
        if (h !== d._hover || hc !== d._hhover) { if (h !== d._hover) d._hoverT = performance.now(); d._hover = h; d._hhover = hc; drawList(d); }
      });
      cv.addEventListener("mouseleave", function () { d._hover = -1; d._hhover = -1; drawList(d); });
      cv.addEventListener("mousedown", function (e) {
        if (e.button !== 0 || d.classList.contains("off")) return;
        var p = hit(e), L = d._L; if (!L) return;
        var c = colAt(p);
        if (c >= 0 && d._it.sortbar) { if (d._it.onSort && d._it.onSort(c) === true) return; if (d._it.noSort) return; d._sortByUser = Date.now(); d._ctx.act(d._dlg, d._name, "sort", c); return; }
        var k = rowAt(p);
        // a group heading folds / unfolds (serverbrowser.js); a row that is only shown (a server that is not online now) cannot be chosen
        if (k >= 0 && d._it.rows[k].hdr) { if (d._it.onHeader) d._it.onHeader(d._it.rows[k]); return; }
        if (k >= 0 && (d._it.rows[k].skip || d._it.rows[k].i < 0)) return;
        // the symbol in front of the first column (favorites.js: the star of a server) - its own click, before the row is selected
        if (k >= 0 && d._it.onPreClick && d._preW && p.x - L.x0 >= L.colX[0] && p.x - L.x0 < L.colX[0] + d._preW) {
          if (d._it.onPreClick(d._it.rows[k])) return;
        }
        if (k >= 0 && d._it.selectable) d._ctx.act(d._dlg, d._name, "select", d._it.rows[k].i);
      });
      cv.addEventListener("dblclick", function (e) {
        var k = rowAt(hit(e));
        if (k >= 0 && d._it.selectable && !d.classList.contains("off") && !d._it.rows[k].skip && !d._it.rows[k].hdr) d._ctx.act(d._dlg, d._name, "dbl", d._it.rows[k].i);
      });
      return d;
    },
    update: function (el, it, dlg, ctx) {
      el._dlg = dlg; el._name = it.name; el._ctx = ctx; el._it = sortedRows(it);
      el.classList.toggle("off", !!it.disabled || !!dlg.blocked);
      keepSort(el, it, dlg, ctx);
      if (el._lastCount !== undefined && it.count !== el._lastCount && el._top > Math.max(0, it.count - 1)) el._top = 0;
      el._lastCount = it.count;
      // the game's colors as variables; the theme maps them to the --list-* colors that the canvas reads
      setVar(el, "--back", argb(it.back, "rgb(220,220,220)"));
      setVar(el, "--head-back", argb(it.hback, "rgb(180,180,180)"));
      colors(el, it.c1, it.c2, it.c3);
      setVar(el, "--head-text1", argb(it.hc1, "#000"));
      setVar(el, "--head-text2", it.hc2 && (it.hc2 >>> 24) ? argb(it.hc2) : argb(it.hc1, "#000"));
      // (only while on the page: a list updated before it is attached would read no theme colours and stay light grey;
      // drawList reads them as soon as it is attached - seen 1.1.0: Plugins page list light on its second opening)
      el._css = el.isConnected ? listCss(el) : null;
      // scrollbar: sprites from the .mnu
      var s = it.sb, sb = el._sb;
      // scrollbar: right (original) | left | none
      var sbSide = opt(el, "scrollbar", s && s.rect && s.rect[1] > s.rect[0] ? "right" : "none", ["right", "left", "none"]);
      if (s && s.rect && s.rect[1] > s.rect[0] && sbSide !== "none") {
        // right-aligned with fixed width (template pixels), top/bottom like in the game - even if the list is made wider
        var lw = it.rect[1] - it.rect[0], lh = it.rect[3] - it.rect[2];
        sb.style.display = "";
        sb.style.width = "calc(" + ((s.rect[1] - s.rect[0]) * 1600).toFixed(1) + " * var(--u))";
        var edge = "calc(" + Math.max(0, (it.rect[1] - s.rect[1]) * 1600).toFixed(1) + " * var(--u))";
        if (sbSide === "left") { sb.style.left = edge; sb.style.right = "auto"; } else { sb.style.right = edge; sb.style.left = "auto"; }
        sb.style.top = ((s.rect[2] - it.rect[2]) / lh * 100) + "%"; sb.style.bottom = ((it.rect[3] - s.rect[3]) / lh * 100) + "%"; sb.style.height = "auto";
        setSprites(sb._track, s.s2 || "scroll"); setSprites(sb._knob, s.s1 || "scroll_box");
        if (s.b1) { placeIn(sb._up, s.b1.rect, s.rect); setSprites(sb._up, s.b1.s1, s.b1.s2, s.b1.s3); } else sb._up.style.display = "none";
        if (s.b2) { placeIn(sb._down, s.b2.rect, s.rect); setSprites(sb._down, s.b2.s1, s.b2.s2, s.b2.s3); } else sb._down.style.display = "none";
        var bh1 = s.b1 ? (s.b1.rect[3] - s.b1.rect[2]) / (s.rect[3] - s.rect[2]) * 100 : 0, bh2 = s.b2 ? (s.b2.rect[3] - s.b2.rect[2]) / (s.rect[3] - s.rect[2]) * 100 : 0;
        sb._track.style.top = bh1 + "%"; sb._track.style.bottom = bh2 + "%";
      } else sb.style.display = "none";
      drawList(el);
      if (!el._css) requestAnimationFrame(function () { if (el.isConnected) drawList(el); });
    }
  };
  function listCss(el) {
    var cs = getComputedStyle(el), v = function (n) { return cs.getPropertyValue(n).trim(); };
    if (!v("--list-back") && !v("--list-text")) return null;   // theme not on it (yet): read again at the next draw
    return { back: v("--list-back"), headBack: v("--list-head-back"), text: v("--list-text"), sel: v("--list-text-selected"),
             hover: v("--list-text-hover"), head: v("--list-head-text"), headHover: v("--list-head-text-hover"),
             // (selBold: the selected row bold - only if the theme wants it, --list-sel-bold: 1)
             selBold: v("--list-sel-bold") === "1",
             // --list-font-scale / --list-row-scale: factors for the text size and the row height (header included) - 1.3 for bigger lists (a theme's choice; without them as before)
             fontScale: Math.min(3, Math.max(0.5, parseFloat(v("--list-font-scale")) || 1)), rowScale: Math.min(3, Math.max(0.5, parseFloat(v("--list-row-scale")) || 1)),
             // the game's image cells (the replay's team picture / status) sit on no row background (their column has the "gap" bit);
             // --list-sprite-back: 1 puts the row's background behind them like behind the text cells (the MXB-UI themes)
             spriteBack: v("--list-sprite-back") === "1",
             // a fill behind the selected row / the row under the mouse (--list-sel-back / --list-hover-back; none by default: the game's
             // lists show them only by the text colour - for the replay's standings that is no change at all)
             selBack: v("--list-sel-back"), hoverBack: v("--list-hover-back"),
             groupBack: v("--list-group-back"), groupText: v("--list-group-text"),
             // --list-zebra: a fill on every second row; --list-line: a 1 px line under every row (none by default - the game's lists have neither)
             zebra: v("--list-zebra"), line: v("--list-line"),
             // cells in the table's normal text colour (the game's c1, dark grey) take the theme's text colour: --list-cell-text: theme
             // (dark themes - else Best Laps / the pit tables were dark grey on dark); cells in another colour keep theirs
             cellTheme: v("--list-cell-text") === "theme" };
  }

  function i0vc(d, row) {
    if (!window.MXBVoiceCounts || !/^id_sessionlist$/i.test(d._name || "") || !row.c || !row.c[0]) return 0;
    return window.MXBVoiceCounts.get(row.c[0].t, row.c[4] && row.c[4].t);
  }
  // a small microphone + the number, right-aligned at xr (green: the TrackTalk colour); returns the width (draw = false: measure only)
  function voiceBadge(g, font, n, xr, y, fs, draw) {
    var t = String(n), tw = window.MXBFont.width(font, t, fs), mw = fs * 0.55, w = mw + fs * 0.15 + tw;
    if (!draw) return w;
    var dark = scheme() === "dark";   // (the theme's switch --game-colors, as for the game's own colors)
    var x = xr - w, col = dark ? "#5fd283" : "#2e9e4f";   // (light green on dark themes - the dark green was hard to see)
    g.save(); g.fillStyle = col; g.strokeStyle = col; g.lineWidth = Math.max(1, fs * 0.08);
    var cx = x + mw / 2, top = y + fs * 0.12, bw = mw * 0.5, bh = fs * 0.45, r = bw / 2;   // capsule, cup, stand
    g.beginPath(); g.moveTo(cx - r, top + r); g.arc(cx, top + r, r, Math.PI, 0); g.lineTo(cx + r, top + bh - r); g.arc(cx, top + bh - r, r, 0, Math.PI); g.closePath(); g.fill();
    g.beginPath(); g.arc(cx, top + bh * 0.55, mw * 0.45, 0.15 * Math.PI, 0.85 * Math.PI); g.stroke();
    g.beginPath(); g.moveTo(cx, top + bh * 0.55 + mw * 0.45); g.lineTo(cx, top + fs * 0.78); g.stroke();
    g.restore();
    window.MXBFont.draw(g, font, t, x + mw + fs * 0.15, y, fs, col, 0);
    return w;
  }
  function drawList(d) {
    var it = d._it, r = it.rect, sw = stageW(), sh = stageH(), dpr = window.devicePixelRatio || 1;
    var W0 = d.clientWidth || (r[1] - r[0]) * sw, H0 = d.clientHeight || (r[3] - r[2]) * sh;
    if (W0 < 2 || H0 < 2) return;
    var cv = d._cv;
    if (cv.width !== Math.round(W0 * dpr) || cv.height !== Math.round(H0 * dpr)) { cv.width = Math.round(W0 * dpr); cv.height = Math.round(H0 * dpr); cv.style.width = W0 + "px"; cv.style.height = H0 + "px"; }
    var g = cv.getContext("2d");
    g.setTransform(dpr, 0, 0, dpr, 0, 0);
    g.clearRect(0, 0, W0, H0);
    // If all rows fit, the scrollbar gets .inactive - the original then hides it completely and the
    // list uses the full width (theme: .scrollbar.inactive { display: none }). Set before measuring.
    var rs0 = (d._css && d._css.rowScale) || 1;   // (the theme's --list-row-scale)
    var rnd0 = rs0 !== 1 ? Math.round : function (x) { return x; };   // (a theme's row scale: whole pixels, so the lines / zebra rows are all the same height)
    var headH0 = it.sortbar ? rnd0((it.sortbarH || 0.03) * sh * rs0) : 0, rowH0 = rnd0((it.rowH || 0.022) * sh * rs0);
    d._sb.classList.toggle("inactive", it.rows.length <= Math.max(1, Math.floor((H0 - headH0) / rowH0)));
    // row area next to the scrollbar (right: up to it, left: from it); everything after that is drawn relative to x0
    var sbOn = d._sb.style.display !== "none" && d._sb.offsetWidth > 0, sbLeft = d.getAttribute("data-scrollbar") === "left";
    var x0 = sbOn && sbLeft ? d._sb.offsetLeft + d._sb.offsetWidth : 0;
    var rowsW = sbOn ? (sbLeft ? W0 - x0 : d._sb.offsetLeft) : W0;
    g.setTransform(dpr, 0, 0, dpr, x0 * dpr, 0);
    if (!d._css && d.isConnected) d._css = listCss(d);   // (update ran while the list was not on the page)
    var C = d._css || {};   // colors from the theme (--list-*), read in update()
    var rowScale = C.rowScale || 1, fontScale = C.fontScale || 1;   // (a theme's --list-row-scale / --list-font-scale; without them 1)
    var rnd = rowScale !== 1 ? Math.round : function (x) { return x; };
    var headH = it.sortbar ? rnd((it.sortbarH || 0.03) * sh * rowScale) : 0, rowH = rnd((it.rowH || 0.022) * sh * rowScale);
    var vis = Math.max(1, Math.floor((H0 - headH) / rowH)), maxTop = Math.max(0, it.rows.length - vis);
    // the selection changed (keyboard/gamepad in edit mode, or the game): keep the selected row in view
    if (d._seenSel !== it.sel) {
      d._seenSel = it.sel;
      var ks = it.rows.findIndex(function (r) { return r.i === it.sel; });
      if (ks >= 0) { if (ks < d._top) d._top = ks; else if (ks >= d._top + vis) d._top = ks - vis + 1; }
    }
    if (d._top > maxTop) d._top = maxTop;
    // Like the original (FUN_1401ff770): with "fit" the list only extends as far as its rows (rest transparent)
    var bodyH = H0 - headH;
    if (it.fit) { bodyH = Math.min(bodyH, Math.min(it.rows.length, it.fitRows > 0 ? it.fitRows : it.rows.length) * rowH); g.save(); g.beginPath(); g.rect(-x0, 0, W0, headH + bodyH); g.clip(); }
    var colX = [], colW = [], x = 0;
    it.cols.forEach(function (c) { colW.push(c.w * sw); });
    // grow="N" on the placeholder: column N (from 1) gets the remaining space up to the scrollbar
    var grow = d.parentNode && d.parentNode.getAttribute ? parseInt(d.parentNode.getAttribute("grow"), 10) : 0;
    var used = colW.reduce(function (a, b) { return a + b; }, 0);
    if (grow > 0 && grow <= colW.length && used < rowsW) colW[grow - 1] += rowsW - used;
    colW.forEach(function (w) { colX.push(x); x += w; });
    // background: columns with type bit 1 get none (gaps between column groups), otherwise up to the scrollbar
    g.fillStyle = C.back || "rgb(220,220,220)";
    var runX = null;
    it.cols.forEach(function (c, i) {
      if (c.type & 2) { if (runX !== null) g.fillRect(runX, headH, colX[i] - runX, bodyH); runX = null; }
      else if (runX === null) runX = colX[i];
    });
    if (runX !== null || !it.cols.length) g.fillRect(runX || 0, headH, rowsW - (runX || 0), bodyH);
    // header row
    if (it.sortbar) {
      g.fillStyle = C.headBack || "rgb(180,180,180)"; g.fillRect(-x0, 0, W0, headH);
      var hs = it.hs || {}, hfs = (hs.fs || 0.02) * sh * fontScale;
      it.cols.forEach(function (c, i) {
        var col = i === d._hhover ? (C.headHover || "#000") : (C.head || "#000");
        var label = c.label !== undefined ? c.label : window.MXB.t(c.head, "");   // own lists (plugin pages) bring their header text
        // a theme's bigger header (--list-row-scale): the text sits in the middle of it; a theme's own sort triangle (--sort-arrow: triangle) takes room from the label
        var hyOff = rowScale !== 1 ? (headH - (it.sortbarH || 0.03) * sh) / 2 : 0, arrowRoom = it.sortFlag && it.sortCol === i && getComputedStyle(d).getPropertyValue("--sort-arrow").trim() === "triangle" ? Math.min(headH * 0.45, hfs * 0.7) + hfs * 0.3 + 4 : 0;
        window.MXBFont.draw(g, hs.font, window.MXBFont.fit(hs.font, label, hfs, colW[i] - (hs.px || 0) * sw - hfs * 0.35 - arrowRoom).text, colX[i] + (hs.px || 0) * sw, (hs.py || 0) * sh + hyOff, hfs, col, 0);
        if (d._padHead === i) {   // keyboard / pad: the column header chosen to sort by (nav.js) - in the focus ring's colour
          var rc = getComputedStyle(d).getPropertyValue("--nav-ring").trim() || "#ffcc33";
          g.save(); g.strokeStyle = rc; g.lineWidth = Math.max(2, headH * 0.08); g.strokeRect(colX[i] + 1, 1, colW[i] - 2, headH - 2); g.restore();
        }
        if (it.sortFlag && it.sortCol === i) {   // sort arrow (original: sort1/sort2.tga)
          var sp = it.sortSprites || ["sort1", "sort2"], z = headH * 0.45, sx = colX[i] + colW[i] - z - 2, sy = (headH - z) / 2;
          var dcs = getComputedStyle(d);
          if (dcs.getPropertyValue("--sort-arrow").trim() === "triangle") {   // theme draws the arrow itself (CSS color)
            z = Math.min(z, hfs * 0.7); sx = colX[i] + colW[i] - z - hfs * 0.3; sy = (hs.py || 0) * sh + hyOff + hfs * 0.5 - z / 2;   // (the triangle is as big as the label's letters, not as the header band)
            g.fillStyle = dcs.getPropertyValue("--sort-color").trim() || "#282828"; g.beginPath();
            if (it.sortDesc) { g.moveTo(sx, sy + z * 0.1); g.lineTo(sx + z, sy + z * 0.1); g.lineTo(sx + z / 2, sy + z * 0.9); }
            else { g.moveTo(sx + z / 2, sy + z * 0.1); g.lineTo(sx + z, sy + z * 0.9); g.lineTo(sx, sy + z * 0.9); }
            g.closePath(); g.fill();
          } else {
            var im = uiImg(it.sortDesc ? (sp[1] || sp[0]) : sp[0]);
            if (im) g.drawImage(im, sx, sy, z, z);
          }
        }
      });
    }
    // rows
    var fs = (it.fs || 0.02) * sh * fontScale, px = (it.px || 0) * sw, py = (it.py || 0) * sh * fontScale + (rowH - (it.rowH || 0.022) * sh) / 2;   // (text placement scales with the font and moves down by half the extra row height)
    g.save(); g.beginPath(); g.rect(0, headH, rowsW, H0 - headH); g.clip();
    d._marquee = false;
    for (var k = d._top; k < Math.min(it.rows.length, d._top + vis + 1); k++) {
      var row = it.rows[k], y = headH + (k - d._top) * rowH;
      if (row.hdr) {   // a group heading (serverbrowser.js): a band across the table, a folding triangle, the name with its count
        var gc = C.groupText || C.head || "#000", ax = px + fs * 0.15, ay = y + rowH / 2, z = fs * 0.32;
        g.fillStyle = C.groupBack || "rgba(0,0,0,.16)"; g.fillRect(0, y, rowsW, rowH);
        g.fillStyle = gc; g.beginPath();
        if (row.open) { g.moveTo(ax, ay - z * 0.55); g.lineTo(ax + z * 1.7, ay - z * 0.55); g.lineTo(ax + z * 0.85, ay + z * 0.75); }
        else { g.moveTo(ax + z * 0.2, ay - z); g.lineTo(ax + z * 1.4, ay); g.lineTo(ax + z * 0.2, ay + z); }
        g.closePath(); g.fill();
        window.MXBFont.draw(g, it.font, window.MXBFont.fit(it.font, String((row.c[0] && row.c[0].t) || ""), fs, rowsW - px - fs * 2.6).text, px + fs * 1.5, y + py, fs, gc, 0);
        continue;
      }
      var rc = null, isSel = it.selectable && row.i === it.sel;
      if (it.selectable && !row.off) rc = isSel ? C.sel : (k === d._hover ? C.hover : C.text);
      // bold for the selected row (theme switch --list-sel-bold: 1; off by default - hard on the eyes): the bitmap font
      // has no bold, so the text is drawn a second time slightly shifted
      var bx = isSel && C.selBold ? Math.max(1, fs * 0.05) : 0;
      if (C.zebra && k % 2) { g.fillStyle = C.zebra; g.fillRect(0, y, rowsW, rowH); }
      if (it.selectable && (isSel ? C.selBack : k === d._hover ? C.hoverBack : "")) { g.fillStyle = isSel ? C.selBack : C.hoverBack; g.fillRect(0, y, rowsW, rowH); }
      var put = function (t, x, yy, color, mw) {
        window.MXBFont.draw(g, it.font, t, x, yy, fs, color, 0, mw);
        if (bx) window.MXBFont.draw(g, it.font, t, x + bx, yy, fs, color, 0, mw);
      };
      // the server browser: riders with MXB TrackTalk on this server (pluginhud.js voicecounts) - a microphone + number at the end of the name
      var vcN = i0vc(d, row);
      row.c.forEach(function (c, i) {
        if (!colW[i]) return;
        if (it.cols[i].type & 1) {   // image column: the cell holds the game's sprite handle - its picture fills the cell like the game's (sprites.h)
          var sp = c.k ? gameSprites[c.k] : null;
          if (C.spriteBack) { g.fillStyle = C.back || "rgb(220,220,220)"; g.fillRect(colX[i], y, colW[i], rowH); }
          if (sp) g.drawImage(C.spriteBack && sp.clean ? sp.clean : sp, colX[i], y, colW[i], rowH);
          return;
        }
        var color = rc || (C.cellTheme && (!c.k || c.k === it.c1) ? C.text : argb(c.k, C.text)), avail = colW[i] - px - fs * 0.35;   // small gap to the next column
        if (i === 0 && vcN > 0) { var vw = voiceBadge(g, it.font, vcN, colX[0] + colW[0] - fs * 0.35, y + py, fs, false); avail -= vw + fs * 0.3; voiceBadge(g, it.font, vcN, colX[0] + colW[0] - fs * 0.35, y + py, fs, true); }
        // a symbol in front of the text in its own colour (c.pre = {t, k}: favorites.js, the star of a server) - clickable (it.onPreClick)
        var sx = colX[i] + px;
        if (c.pre) {
          var pw = fs * 1.15;
          g.save(); g.font = Math.round(fs * 0.95) + "px 'Segoe UI Symbol', 'Segoe UI', Arial, sans-serif"; g.textBaseline = "middle";
          g.fillStyle = argb(c.pre.k, color); g.fillText(c.pre.t, sx, y + rowH / 2); g.restore();
          sx += pw; avail -= pw; d._preW = px + pw;
        }
        var f = window.MXBFont.fit(it.font, c.t, fs, avail);
        if (f.cut && k === d._hover) {                     // scrolling text when hovering the row
          var full = window.MXBFont.width(it.font, c.t, fs), over = full - avail + fs * 0.5;
          var tt = (performance.now() - (d._hoverT || 0)) / 1000, period = 1.2 + over / (fs * 4);
          var ph = (tt % (2 * period)) / period, off = over * (ph < 1 ? Math.min(1, Math.max(0, ph * 1.3 - 0.15)) : Math.min(1, Math.max(0, (2 - ph) * 1.3 - 0.15)));
          g.save(); g.beginPath(); g.rect(sx, y, avail, rowH); g.clip();
          put(c.t, sx - off, y + py, color);
          g.restore();
          d._marquee = true;
        } else {
          put(f.text, sx, y + py, color, avail + fs * 0.3);
        }
      });
      if (C.line) { g.fillStyle = C.line; g.fillRect(0, y + rowH - 1, rowsW, 1); }
    }
    g.restore();
    if (it.fit) g.restore();
    // scrollbar knob: length = visible portion of the list, at least min-height from the theme
    // (the original has a fixed small knob, it.sb.knob)
    var knobY = 0, knobH = 0;
    if (sbOn) {
      var sbt = d._sb._track, k = d._sb._knob, trackH = sbt.clientHeight;
      // Original: fixed small knob (sb.knob, e.g. 20 x 20). Theme switch --scroll-knob: proportional -> knob as long
      // as the visible portion (at least min-height from the theme), e.g. mxbui-original.
      var prop = getComputedStyle(d._sb).getPropertyValue("--scroll-knob").trim() === "proportional";
      knobH = Math.min(trackH, prop ? Math.max(cssPx(k, "minHeight"), trackH * vis / Math.max(1, it.rows.length))
                                    : Math.max(cssPx(k, "minHeight"), ((it.sb && it.sb.knob) || 0.022) * sh));
      knobY = (maxTop ? d._top / maxTop : 0) * (trackH - knobH);
      k.style.top = knobY + "px"; k.style.height = knobH + "px";
    }
    // animate scrolling text while a shortened row is hovered
    if (d._marquee && !d._raf) d._raf = requestAnimationFrame(function () { d._raf = 0; if (d._hover >= 0 && d.isConnected && d.offsetParent) drawList(d); });   // stops when the list is gone
    d._L = { x0: x0, headH: headH, rowH: rowH, rowsW: rowsW, colX: colX, colW: colW, vis: vis, maxTop: maxTop, knobY: knobY, knobH: knobH };
  }
  W[T.PULL] = {
    create: function () {
      var d = document.createElement("div"); d.className = "w-pull";
      d._box = document.createElement("div"); d._box.className = "value"; d.appendChild(d._box);
      d._arrow = document.createElement("div"); d._arrow.className = "arrow"; d.appendChild(d._arrow);
      d._drop = document.createElement("div"); d._drop.className = "drop"; d._drop.hidden = true;
      d._b1 = subButton(d, "b1"); d._b2 = subButton(d, "b2");
      d._b1.addEventListener("click", function (e) { e.stopPropagation(); if (!d.classList.contains("off")) d._ctx.act(d._dlg, d._name, "step", -1); });
      d._b2.addEventListener("click", function (e) { e.stopPropagation(); if (!d.classList.contains("off")) d._ctx.act(d._dlg, d._name, "step", 1); });
      d.addEventListener("click", function (e) {
        if (d.classList.contains("off")) return;
        var opt = e.target.closest(".opt");
        if (opt) { d._ctx.act(d._dlg, d._name, "pick", opt.dataset.i); close(d); return; }
        if (e.target.closest(".drop") || e.target.closest(".sub-btn")) return;
        if (d._drop.hidden) open(d); else close(d);
      });
      return d;
    },
    update: function (el, it, dlg, ctx) {
      el._dlg = dlg; el._name = it.name; el._ctx = ctx; el._it = it;
      var srch = !!it.search;
      // game colors: --back/--text1 value field, --drop-back/--drop-text1/--drop-text2 dropdown list (normal/mouse/selected)
      setVar(el, "--back", argb(srch ? it.eback : it.back, "rgba(220,220,220,1)"));
      el.classList.toggle("search", srch);
      // arrows (paging without opening): none | left = ◀▶ ▼ field | split = ◀ ▼ field ▶ (original with arrows) | right = ▼ field ◀▶
      // opener (dropdown button ▼): left (original) | right | none (then a click on the field opens it)
      var arrows = opt(el, "arrows", it.b1 ? (it.layout ? "split" : "left") : "none", ARROWS);
      var opener = opt(el, "opener", "left", ["left", "right", "none"]);
      var hasArrows = !!it.b1 && arrows !== "none";
      el._hasArrows = hasArrows;   // nav.js: left/right page the value only when the field shows its arrows
      updSub(el._b1, it.b1, hasArrows); updSub(el._b2, it.b2, hasArrows);
      el._arrow.style.display = opener === "none" ? "none" : "";
      setSprites(el._arrow, it.os1 || "switch1", it.os2 || "switch2");   // ▼ button (opener sprite, original switch1/2)
      var seq = [];
      if (arrows === "left" || arrows === "split") seq.push(el._b1);
      if (arrows === "left") seq.push(el._b2);
      if (opener === "left") seq.push(el._arrow);
      seq.push(el._box);
      if (opener === "right") seq.push(el._arrow);
      if (arrows === "split" || arrows === "right") { if (arrows === "right") seq.push(el._b1); seq.push(el._b2); }
      arrange(seq);
      setVar(el, "--drop-back", argb(it.pullBack, "rgba(220,220,220,1)"));
      setVar(el, "--drop-text1", argb(it.pullC1, "#000")); setVar(el, "--drop-text2", argb(it.pullC2, "#0000ff"));
      el.style.setProperty("--row", ((it.pullRowH || (it.rect[3] - it.rect[2])) * stageH()) + "px");   // row height of the dropdown list (row-height)
      el._dropW = it.dropW ? it.dropW * stageW() : 0;                                                  // width of the dropdown list (drop-width)
      el.style.setProperty("--vis", Math.max(1, it.visRows || 8));
      colors(el._box, srch ? it.ec1 : it.color);
      label(el._box, it, it.noSel ? "" : (it.sel >= 0 ? it.entries[it.sel] : it.text));
      el.classList.toggle("off", !!it.disabled || !!dlg.blocked);
      if (!el._drop.hidden) fill(el);
    }
  };
  // ---- dropdown list. Only the rows in view are built (lists with thousands of entries, e.g. rider gear, open at
  // once); the list scrolls over a spacer of the full height. With "search" (the game's searchable lists) the value
  // field itself becomes the search field, like in the game: emptied, all entries shown, typing filters, Enter picks,
  // Esc / a click outside closes and the previous value is back.
  var openPulls = [];
  function open(d) {
    if (window.MXBSound) window.MXBSound.forAction(d._it, "open");
    if (d._ctx && d._ctx.field) d._ctx.field(d._dlg, d._name);   // bike selection: the smart camera looks at this part (modules)
    var st = stage(), sr = st.getBoundingClientRect(), r = d._box.getBoundingClientRect();
    st.appendChild(d._drop);
    d.classList.add("open");
    d._drop.style.left = (r.left - sr.left) + "px"; d._drop.style.top = (r.bottom - sr.top) + "px"; d._drop.style.width = (d._dropW || r.width) + "px";
    d._drop.style.setProperty("--row", d.style.getPropertyValue("--row"));
    ["--drop-back", "--drop-text1", "--drop-text2", "--vis"].forEach(function (v) { d._drop.style.setProperty(v, d.style.getPropertyValue(v)); });
    d._filter = ""; d._markP = -1; d._fKey = null;
    d._drop.textContent = "";
    var list = document.createElement("div"); list.className = "opts"; list._rows = {}; d._drop.appendChild(list);
    d._drop.hidden = false;
    d._drop.onscroll = function () { rows(d); };
    // opened with the gamepad: the list first (D-pad, A picks) - searching only on a second confirm (Y, or up past the
    // first entry), then with the on-screen keyboard. Mouse/keyboard: search field at once, as before.
    var byPad = !!window.MXBGeneric.openByPad;
    if (d._it.search && !byPad) startSearch(d);
    if (d._it.search && byPad) { var hint = d._hint = document.createElement("div"); hint.className = "pull-hint"; hint.textContent = "Y: search"; d._box.appendChild(hint); }
    fill(d);
    var p = d._idx.indexOf(d._it.sel); if (p >= 0) scrollTo(d, p);   // the current value in view
    smartDrop(d, r, sr);
    openPulls.push(d);
    if (window.MXBGeneric.onOpen) window.MXBGeneric.onOpen();
    setTimeout(function () {   // only if the list is still open (closed in the same moment: no listener left behind)
      if (!d.classList.contains("open") || d._outside) return;
      document.addEventListener("mousedown", d._outside = function (e) { if (!d.contains(e.target) && !d._drop.contains(e.target)) close(d); });
    }, 0);
    d._drop.addEventListener("click", d._dropClick = function (e) { var o = e.target.closest(".opt"); if (o) pick(d, +o.dataset.i); });
  }
  // the open list fits its entries and the window: as wide as its longest entry (at least the field; a theme's drop-width stays the
  // minimum), moved left when it would leave the window, and opened upwards when there is no room below (long entries were cut,
  // the list ran out of the window at the bottom). The width is measured with the game font's metrics, calibrated on a row in view.
  function smartDrop(d, r, sr) {
    try {
      var it = d._it, F = window.MXBFont, W = window.innerWidth, H = window.innerHeight, m = 4, drop = d._drop;
      var row = null; Array.prototype.some.call(drop.querySelectorAll(".opt"), function (o) { var l = o.querySelector(".lbl"); if (l && l.getBoundingClientRect().width > 4 && it.entries[+o.dataset.i]) { row = o; return true; } return false; });
      if (row && F && F.width) {
        var lb = row.querySelector(".lbl"), lr = lb.getBoundingClientRect(), or = row.getBoundingClientRect(), font = it.font || "main.fnt";
        var base = F.width(font, it.entries[+row.dataset.i], 100), k = base > 0 ? lr.width / base : 0;
        if (k > 0) {
          var most = 0, n = Math.min(it.entries.length, 3000);
          for (var i = 0; i < n; i++) { var e = it.entries[i]; if (e) most = Math.max(most, F.width(font, e, 100)); }
          var pad = (lr.left - or.left) * 2 + (drop.offsetWidth - drop.clientWidth) + 8;   // (text inset on both sides + the scrollbar)
          var need = Math.ceil(most * k + pad), cur = drop.getBoundingClientRect().width;
          if (need > cur) drop.style.width = Math.min(need, W - 2 * m) + "px";
        }
      }
      var b = drop.getBoundingClientRect();
      if (b.right > W - m) drop.style.left = (parseFloat(drop.style.left) - (b.right - (W - m))) + "px";   // (back into the window on the right)
      b = drop.getBoundingClientRect();
      if (b.left < m) drop.style.left = (parseFloat(drop.style.left) + (m - b.left)) + "px";
      if (b.bottom > H - m && r.top - b.height >= m) drop.style.top = (r.top - sr.top - b.height) + "px";   // (no room below: above the field)
    } catch (e) {}
  }
  function pick(d, i) { d._ctx.act(d._dlg, d._name, "pick", i); close(d); }
  function close(d) {
    if (!d.classList.contains("open")) return;
    d._drop.hidden = true;
    d.classList.remove("open", "searching");
    if (d._hint) { d._hint.remove(); d._hint = null; }
    if (d._search) { if (document.activeElement === d._search && d._ctx) d._ctx.kbd(false); d._search.remove(); d._search = null; }
    if (d._outside) { document.removeEventListener("mousedown", d._outside); d._outside = null; }
    if (d._dropClick) d._drop.removeEventListener("click", d._dropClick);
    if (d._drop.parentNode) d._drop.parentNode.removeChild(d._drop);
    openPulls = openPulls.filter(function (x) { return x !== d; });
    if (d._ctx && d._ctx.fieldClose) d._ctx.fieldClose(d._dlg, d._name);   // bike selection: the smart camera goes back (modules)
  }
  function startSearch(d) {
    var inp = d._search = document.createElement("input");
    inp.className = "inline-search"; inp.spellcheck = false;
    inp.placeholder = (d._box._lbl && d._box._lbl.textContent) || (d._it.entries[d._it.sel] || "");
    inputFont(inp, d._it);   // typed text in the dropdown's own game font, like the value it replaces
    d._box.appendChild(inp); d.classList.add("searching");
    inp.addEventListener("input", function () { d._filter = inp.value.toLowerCase(); d._markP = inp.value ? 0 : -1; fill(d); scrollTo(d, Math.max(0, d._markP)); });
    inp.addEventListener("focus", function () { d._ctx.kbd(true); });
    inp.addEventListener("blur", function () { d._ctx.kbd(false); });
    inp.addEventListener("mousedown", function (e) { e.stopPropagation(); });
    inp.addEventListener("click", function (e) { e.stopPropagation(); });
    inp.addEventListener("keydown", function (e) {
      e.stopPropagation();
      if (e.key === "Escape") { e.preventDefault(); close(d); }
      else if (e.key === "Enter") { e.preventDefault(); var p = d._markP >= 0 ? d._markP : 0; if (d._idx.length) pick(d, d._idx[p]); else close(d); }
      else if (e.key === "ArrowDown" || e.key === "ArrowUp") { e.preventDefault(); mark(d, (d._markP < 0 ? -1 : d._markP) + (e.key === "ArrowDown" ? 1 : -1)); }
    });
    setTimeout(function () { inp.focus(); }, 0);
  }
  function rowPx(d) { return parseFloat(d._drop.style.getPropertyValue("--row")) || 20; }
  function fill(d) {
    var it = d._it, list = d._drop.querySelector(".opts"); if (!list) return;
    var n = it.entries.length;
    // cheap change check (comparing thousands of entries on every update is what made big lists slow)
    var key = [n, it.entries[0], it.entries[n - 1], it.entries[n >> 1], d._filter, it.font, it.fs, it.px, it.py, it.align, stageH()].join("\u0001");
    if (d._fKey !== key) {
      d._fKey = key;
      var f = d._filter;
      d._idx = [];
      for (var i = 0; i < n; i++) if (!f || it.entries[i].toLowerCase().indexOf(f) >= 0) d._idx.push(i);
      list.style.height = (d._idx.length * rowPx(d)) + "px";
      for (var k in list._rows) list._rows[k].remove();
      list._rows = {};
    }
    rows(d);
  }
  function rows(d) {
    var it = d._it, list = d._drop.querySelector(".opts"); if (!list || !d._idx) return;
    var row = rowPx(d), top = d._drop.scrollTop, h = d._drop.clientHeight || row * 10;
    var from = Math.max(0, Math.floor(top / row) - 4), to = Math.min(d._idx.length, Math.ceil((top + h) / row) + 4);
    for (var k in list._rows) if (k < from || k >= to) { list._rows[k].remove(); delete list._rows[k]; }
    for (var p = from; p < to; p++) {
      var o = list._rows[p], i = d._idx[p];
      if (!o) {
        o = list._rows[p] = document.createElement("div");
        o.className = "opt"; o.style.position = "absolute"; o.style.left = "0"; o.style.right = "0"; o.style.top = (p * row) + "px";
        list.appendChild(o);
      }
      o.dataset.i = i; o.dataset.p = p;
      o.classList.toggle("sel", i === it.sel); o.classList.toggle("nav-opt", p === d._markP);
      if (o._t !== it.entries[i]) { o._t = it.entries[i]; label(o, it, it.entries[i]); }
    }
  }
  function scrollTo(d, p) {
    var row = rowPx(d), h = d._drop.clientHeight || row * 10, y = p * row;
    if (y < d._drop.scrollTop) d._drop.scrollTop = y;
    else if (y + row > d._drop.scrollTop + h) d._drop.scrollTop = y + row - h;
    rows(d);
  }
  function mark(d, p) { if (!d._idx || !d._idx.length) return; d._markP = Math.max(0, Math.min(d._idx.length - 1, p)); scrollTo(d, d._markP); }
  // for nav.js (keyboard / gamepad) and app.js (Esc): the open dropdown
  function pullApi(d) {
    return { mark: function (step) { mark(d, (d._markP < 0 ? Math.max(0, d._idx.indexOf(d._it.sel)) : d._markP) + step); },
             pick: function () { if (d._idx && d._idx.length) pick(d, d._idx[Math.max(0, d._markP < 0 ? d._idx.indexOf(d._it.sel) : d._markP)]); else close(d); },
             close: function () { close(d); }, el: d,
             search: function () { if (!d._it.search) return null; if (!d._search) startSearch(d); return d._search; },   // gamepad: Y = search (on-screen keyboard)
             atTop: function () { return d._markP <= 0; } };
  }
  // an open list whose field is gone (another page, dialog closed) or hidden: close it
  function closeStale() { openPulls.slice().forEach(function (d) { if (!d.isConnected || !d.offsetParent || getComputedStyle(d).visibility === "hidden") close(d); }); }
  function esc(s) { return String(s === undefined ? "" : s).replace(/[&<>"]/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]; }); }

  // cut-outs for surfaces the game draws itself (3D, runtime textures)
  function holes(el, r, nativeRects) {
    if (!r || !nativeRects.length) { el.style.clipPath = ""; return; }
    var w = r[1] - r[0], h = r[3] - r[2];
    if (w <= 0 || h <= 0) return;
    // the outer ring reaches far beyond the dialog box: a clip-path also cuts at its box, and the dialog box is the 16:9 stage - a page wider than that (21:9) lost everything outside it
    var O = "-1000% -1000%", pts = [O, "1100% -1000%", "1100% 1100%", "-1000% 1100%", O], any = false;
    nativeRects.forEach(function (n) {
      var x1 = Math.max(0, (n[0] - r[0]) / w), x2 = Math.min(1, (n[1] - r[0]) / w);
      var y1 = Math.max(0, (n[2] - r[2]) / h), y2 = Math.min(1, (n[3] - r[2]) / h);
      if (x2 <= x1 || y2 <= y1) return;
      any = true;
      var P = function (x, y) { return (x * 100).toFixed(3) + "% " + (y * 100).toFixed(3) + "%"; };
      pts.push(P(x1, y1), P(x1, y2), P(x2, y2), P(x2, y1), P(x1, y1), O);
    });
    el.style.clipPath = any ? "polygon(evenodd, " + pts.join(", ") + ")" : "";
  }

  function unknownType(t) {
    return { create: function () { var d = document.createElement("div"); d.className = "w-unknown"; d.textContent = "Typ " + t; return d; }, update: function () {} };
  }

  // ------------------------------------------------------------------ Dialog templates (HTML)
  // Every dialog has an HTML file: themes/<theme>/dialogs/<dialog>.html, otherwise themes/original/dialogs/<dialog>.html.
  // It contains placeholders <mx-TYPE item="NAME" style="--x; --y; --w; --h">. The placeholder is found by the
  // element name (identical names in order). Without placeholder or without template: element at the game position.
  var THEME = window.MXB_THEME || "original";
  var templates = {}, lastRender = null;
  // Theme chain: themes/<theme>/theme.json {"extends": "<base>"} -> e.g. [mxbui-dark, mxbui-original, original-html, original].
  // Missing files (dialogs, ui.html) are looked up in this chain in order; "original" is always the end.
  // themes/manifest.json (tools/theme_index.py): chain and "which folder has which dialog template" of the shipped themes - one request
  // instead of one theme.json per link and a lookup through the chain for every dialog. Custom themes (no entry) use the
  // lookup below.
  var manifestPromise = null;
  function manifest() {
    if (!manifestPromise) manifestPromise = window.fetch
      ? fetch("themes/manifest.json").then(function (r) { return r.ok ? r.json() : null; }).catch(function () { return null; }) : Promise.resolve(null);
    return manifestPromise;
  }
  var chainPromise = null;
  function themeChain() {
    if (chainPromise) return chainPromise;
    chainPromise = manifest().then(function (m) {
      var e = m && m[THEME];
      return e && e.chain ? e.chain.slice() : legacyChain();
    });
    return chainPromise;
  }
  function legacyChain() {
    return new Promise(function (done) {
      var chain = [];
      (function add(name) {
        if (!name || name === "original" || chain.indexOf(name) >= 0 || chain.length >= 6 || !window.fetch) { chain.push("original"); done(chain); return; }
        chain.push(name);
        fetch("themes/" + name + "/theme.json").then(function (r) { if (!r.ok) throw 0; return r.json(); })
          .then(function (j) { add(j && j.extends); }).catch(function () { add(null); });
      })(THEME);
    });
  }
  function template(name, quiet) {
    var key = name.toLowerCase(), t = templates[key];
    if (t) return t;
    t = templates[key] = { state: "loading", quiet: !!quiet };
    var over = window.MXB_TEMPLATE_OVERRIDE && window.MXB_TEMPLATE_OVERRIDE[key];   // editor: template being edited
    if (over !== undefined && over !== null) { t.state = "ok"; t.html = over; t.src = "editor"; return t; }
    // an MXB-UI module that brings its own look for a game dialog (polls.js: the poll in the chat's style) - in every theme
    var mod = window.MXBTemplateHook && window.MXBTemplateHook(key);
    if (mod) { t.state = "ok"; t.html = mod; t.src = "module"; return t; }
    Promise.all([themeChain(), manifest()]).then(function (r) {
      var chain = r[0], m = r[1], e = m && m[THEME];
      // shipped theme: the manifest says which folder has the template (one request, or none when no theme has it)
      var urls = e && e.dialogs ? (e.dialogs[key] ? ["themes/" + e.dialogs[key] + "/dialogs/" + key + ".html"] : [])
                                : chain.map(function (th) { return "themes/" + th + "/dialogs/" + key + ".html"; });
      (function next(i) {
        if (i >= urls.length || !window.fetch) { t.state = "none"; rerender(); return; }
        fetch(urls[i]).then(function (r) { if (!r.ok) throw 0; return r.text(); })
          .then(function (html) {
            t.state = "ok"; t.html = html; t.src = urls[i];
            preloadImages(html, urls[i]);
            if (!t.quiet || loading > 0) rerender();   // (loaded ahead of time: nothing to redraw unless a dialog waits for it)
          })
          .catch(function () { next(i + 1); });
      })(0);
    });
    return t;
  }
  // pictures of a template (img src, CSS url()) are fetched and decoded ahead of time: a dialog then shows complete in its first
  // frame instead of building up (visible transitions everywhere)
  var preloaded = {};
  function preloadImages(html, base) {
    var re = /(?:src\s*=\s*["']|url\(\s*["']?)([^"')\s]+\.(?:png|jpe?g|webp|gif|svg))/gi, m;
    while ((m = re.exec(html))) {
      var u; try { u = new URL(m[1], new URL(base, location.href)).href; } catch (e) { continue; }
      if (preloaded[u]) continue;
      var im = preloaded[u] = new Image(); im.src = u;
      if (im.decode) im.decode().catch(function () {});
    }
  }
  // all templates of the theme ahead of time, once the page is idle (local files, a few ms each): opening a dialog later never
  // waits for its template, so the previous page is never held while the new one loads
  function prefetchAll() {
    try { (JSON.parse(localStorage.getItem("mxbui.sprites") || "[]") || []).forEach(function (b) { if (/^[\w.-]+$/.test(b)) spriteLoad(b, new URL("img/ui/" + b + ".png", document.baseURI).href); }); } catch (e) {}
    manifest().then(function (m) {
      var e = m && m[THEME], names = e && e.dialogs ? Object.keys(e.dialogs) : [], i = 0;
      (function step() {
        for (var k = 0; k < 8 && i < names.length; k++, i++) template(names[i], true);
        if (i < names.length) setTimeout(step, 30);
      })();
    });
  }
  if (!window.MXB_EDITOR) setTimeout(function () { (window.requestIdleCallback || setTimeout)(prefetchAll); }, 1500);

  // template loaded -> redraw the whole page (via app.js, so focus/mouse/tests follow along)
  function rerender() {
    if (window.MXBGeneric.onChange) window.MXBGeneric.onChange();
    else if (lastRender) window.MXBGeneric.render.apply(null, lastRender);
  }

  // position from the game (normalized rectangle) as --x/--y/--w/--h in pixels of the 1600 x 900 template
  function rectVars(host, r) {
    if (!r) return;
    host.style.setProperty("--x", +(r[0] * 1600).toFixed(1)); host.style.setProperty("--y", +(r[2] * 900).toFixed(1));
    host.style.setProperty("--w", +((r[1] - r[0]) * 1600).toFixed(1)); host.style.setProperty("--h", +((r[3] - r[2]) * 900).toFixed(1));
  }
  // if the game position differs from the template (e.g. after a game update), report it once in the log
  var warned = {};
  function checkPos(host, it, dlg, ctx) {
    if (!it.rect || !ctx.log) return;
    var v = function (n) { return parseFloat(host.style.getPropertyValue(n)); };
    var d = Math.max(Math.abs(v("--x") - it.rect[0] * 1600), Math.abs(v("--y") - it.rect[2] * 900),
                     Math.abs(v("--w") - (it.rect[1] - it.rect[0]) * 1600), Math.abs(v("--h") - (it.rect[3] - it.rect[2]) * 900));
    var k = dlg.name + "/" + it.name;
    if (d > 2 && !warned[k] && !host.hasAttribute("moved")) { warned[k] = true; ctx.log("Template " + k + ": game position differs by " + Math.round(d) + " px"); }
  }

  // ------------------------------------------------------------------ .mnu attributes from the template
  // Every key of the menu file is an attribute on the placeholder (themes/README.md, "Attribut-Referenz").
  // The template takes precedence over the game value - unless the game changes the value itself at runtime (then the game wins).
  function tplColor(v) {                     // "#rrggbb(aa)" -> game color 0xAABBGGRR
    var m = /^#([0-9a-f]{6})([0-9a-f]{2})?$/i.exec(v || ""); if (!m) return undefined;
    var r = parseInt(m[1].substr(0, 2), 16), g = parseInt(m[1].substr(2, 2), 16), b = parseInt(m[1].substr(4, 2), 16), a = m[2] ? parseInt(m[2], 16) : 255;
    return ((a << 24) | (b << 16) | (g << 8) | r) >>> 0;
  }
  function tplNums(v) { return (v || "").trim().split(/\s+/).filter(Boolean).map(Number); }
  function tplSprites(v) { return (v || "").trim().split(/\s+/).filter(Boolean).map(function (s) { return s + ".tga"; }); }
  function applyTemplate(el, it, host) {
    if (!host || !host.attributes.length) return it;
    var o = Object.assign({}, it), first = el._first || (el._first = {});
    function A(n) { return host.getAttribute(n); }
    function pick(key, gameVal, tplVal) {     // detect a runtime change by the game
      if (tplVal === undefined || tplVal === null || (typeof tplVal === "number" && isNaN(tplVal))) return gameVal;
      var g = JSON.stringify(gameVal === undefined ? null : gameVal);
      if (!(key in first)) first[key] = g;
      return first[key] !== g ? gameVal : tplVal;
    }
    function set(field, attr, conv) { var v = A(attr); if (v !== null) o[field] = pick(field, it[field], conv ? conv(v) : v); }
    function sprites(target, field, attr) {   // "a1 a2 a3" -> target.s1..s3
      var v = A(attr); if (v === null || !target) return target;
      var s = tplSprites(v), t = Object.assign({}, target);
      ["s1", "s2", "s3"].forEach(function (k, i) { if (s[i]) t[k] = pick(field + "." + k, target[k], s[i]); });
      return t;
    }
    var px = function (v) { return Number(v) / 900; }, py = px, pxX = function (v) { return Number(v) / 1600; };
    // text (all types with a label)
    set("font", "font", function (v) { return v + ".fnt"; });
    set("fs", "font-size", px);
    var tp = A("text-pos"); if (tp !== null) { var t2 = tplNums(tp); o.px = pick("px", it.px, t2[0] / 1600); o.py = pick("py", it.py, t2[1] / 900); }
    set("align", "align", function (v) { return v === "right" ? 1 : v === "center" ? 2 : 0; });
    // colors
    [["c1", "color1"], ["c2", "color2"], ["c3", "color3"], ["color", "color"], ["back", "back"], ["hback", "head-back"],
     ["hc1", "head-color1"], ["hc2", "head-color2"], ["hc3", "head-color3"], ["pullBack", "drop-back"], ["pullC1", "drop-color1"],
     ["pullC2", "drop-color2"], ["eback", "search-back"], ["ec1", "search-color1"], ["ec2", "search-color2"]]
      .forEach(function (f) { set(f[0], f[1], tplColor); });
    // Sprites
    set("s1", "sprite1", function (v) { return v + ".tga"; }); set("s2", "sprite2", function (v) { return v + ".tga"; });
    set("s3", "sprite3", function (v) { return v + ".tga"; }); set("sprite", "sprite", function (v) { return v + ".tga"; });
    set("s2", "track", function (v) { return v + ".tga"; }); set("s1", "knob", function (v) { return v + ".tga"; });   // .mnu: sprite1 = knob, sprite2 = track
    set("knob", "knob-size", px);
    o.b1 = sprites(it.b1, "b1", "arrow-left"); o.b2 = sprites(it.b2, "b2", "arrow-right");
    var os = A("opener-sprite"); if (os !== null) { var s = tplSprites(os); o.os1 = s[0]; o.os2 = s[1] || s[0]; }
    // Checkbox / Radio
    var bp = A("box-pos"); if (bp !== null) { var b = tplNums(bp); o.spx = pick("spx", it.spx, pxX(b[0])); o.spy = pick("spy", it.spy, b[1] / 900); }
    var bs = A("box-size"); if (bs !== null) { var c = tplNums(bs); o.ssx = pick("ssx", it.ssx, pxX(c[0])); o.ssy = pick("ssy", it.ssy, c[1] / 900); }
    // Dropdown
    set("visRows", "rows", Number); set("pullRowH", "row-height", py); set("dropW", "drop-width", pxX);
    // list
    if (it.cols) {
      var cw = A("columns") !== null ? tplNums(A("columns")) : null, hd = A("headers") !== null ? A("headers").trim().split(/\s+/) : null;
      var ct = A("column-types") !== null ? tplNums(A("column-types")) : null;
      if (cw || hd || ct) o.cols = it.cols.map(function (col, i) {
        var n = Object.assign({}, col);
        if (cw && cw[i] !== undefined) n.w = pick("col" + i + ".w", col.w, cw[i] / 1600);
        if (hd && hd[i] !== undefined) n.head = pick("col" + i + ".head", col.head, hd[i] === "-" ? "" : hd[i]);
        if (ct && ct[i] !== undefined) n.type = pick("col" + i + ".type", col.type, ct[i]);
        return n;
      });
      if (A("row-height") !== null) o.rowH = pick("rowH", it.rowH, py(A("row-height")));
      set("sortbarH", "head-height", py);
      set("fit", "fit", Number);
      var ss = A("sort-sprites"); if (ss !== null) o.sortSprites = tplSprites(ss);
      if (it.hs) {
        var hs = Object.assign({}, it.hs);
        if (A("head-font") !== null) hs.font = pick("hs.font", it.hs.font, A("head-font") + ".fnt");
        if (A("head-font-size") !== null) hs.fs = pick("hs.fs", it.hs.fs, py(A("head-font-size")));
        if (A("head-text-pos") !== null) { var hp = tplNums(A("head-text-pos")); hs.px = pick("hs.px", it.hs.px, hp[0] / 1600); hs.py = pick("hs.py", it.hs.py, hp[1] / 900); }
        o.hs = hs;
      }
      if (it.sb) {
        var sb = Object.assign({}, it.sb);
        if (A("scroll-track") !== null) sb.s2 = pick("sb.s2", it.sb.s2, A("scroll-track") + ".tga");
        if (A("scroll-knob") !== null) sb.s1 = pick("sb.s1", it.sb.s1, A("scroll-knob") + ".tga");
        sb.b1 = sprites(it.sb.b1, "sb.b1", "arrow-up"); sb.b2 = sprites(it.sb.b2, "sb.b2", "arrow-down");
        o.sb = sb;
      }
    }
    return o;
  }

  // ------------------------------------------------------------------ Own pages in CSS flow (opt-in: theme switch  :root { --own-flow: 1; })
  // MXB-UI's own pages (Menus, Plugins, the plugin window) are described by JS as items with rects (template pixels). With the switch
  // on AND a template element marked  mx-flow  (the area of the page), the renderer does not place those items absolutely: it reads
  // their rects once as a LAYOUT DESCRIPTION - cuts them into rows / columns (XY cut: a gap with no item across = a cut; items that
  // overlap stay a small absolute cluster) - and builds a tree of Flexbox containers inside the mx-flow element. At the rect size of
  // the area the result lands on the same pixels (gaps = margins); with more room, what the original anchors at the right / bottom edge
  // keeps its edge, lists / headings / dropdown fields / edit fields / sliders take the extra width (and lists / scrollbars the height).
  // Any other theme (no mx-flow in the template): nothing of this runs.
  var flowCache = null;
  function ownFlow() { if (flowCache === null) flowCache = getComputedStyle(document.documentElement).getPropertyValue("--own-flow").trim() === "1"; return flowCache; }
  var FL = { EPS: 0.6, REACH: 12, BIG: 60, serial: 0 };
  function fu(n) { return "calc(" + (+n.toFixed(3)) + " * var(--u))"; }   // template pixels -> CSS length
  // XY cut: split a list of boxes where no box crosses (axis a0..a1); returns the groups in order
  function flowCut(list, a0, a1) {
    var s = list.slice().sort(function (p, q) { return p[a0] - q[a0] || p[a1] - q[a1]; }), groups = [], cur = null, end = -1e9;
    s.forEach(function (b) { if (!cur || b[a0] >= end - FL.EPS) { cur = []; groups.push(cur); end = b[a1]; } else end = Math.max(end, b[a1]); cur.push(b); });
    return groups;
  }
  function flowBox(n) {   // bounding box of a node's kids
    n.x0 = Math.min.apply(null, n.kids.map(function (k) { return k.x0; })); n.x1 = Math.max.apply(null, n.kids.map(function (k) { return k.x1; }));
    n.y0 = Math.min.apply(null, n.kids.map(function (k) { return k.y0; })); n.y1 = Math.max.apply(null, n.kids.map(function (k) { return k.y1; }));
    n.w = n.x1 - n.x0; n.h = n.y1 - n.y0; return n;
  }
  // free x intervals of a group of boxes inside [x0, x1]
  function flowFree(list, x0, x1) {
    var iv = list.map(function (b) { return [b.x0, b.x1]; }).sort(function (a, b) { return a[0] - b[0]; }), free = [], cur = x0;
    iv.forEach(function (v) { if (v[0] - cur > FL.EPS) free.push([cur, v[0]]); cur = Math.max(cur, v[1]); });
    if (x1 - cur > FL.EPS) free.push([cur, x1]);
    return free;
  }
  function flowMeet(a, b) { var r = []; a.forEach(function (p) { b.forEach(function (q) { var l = Math.max(p[0], q[0]), h = Math.min(p[1], q[1]); if (h - l > FL.EPS) r.push([l, h]); }); }); return r; }
  // columns side by side whose rows lie on the same heights (Interface | Controller): cut into rows first, they would become rows that
  // cross both columns, and the columns could not grow on their own. So consecutive rows with a common free vertical band (a gutter
  // with items left AND right of it) are joined to one block, which is cut into columns first.
  function flowColumns(g) {
    var X0 = Math.min.apply(null, g.map(function (r) { return Math.min.apply(null, r.map(function (b) { return b.x0; })); }));
    var X1 = Math.max.apply(null, g.map(function (r) { return Math.max.apply(null, r.map(function (b) { return b.x1; })); }));
    var out = [], i = 0;
    while (i < g.length) {
      var free = flowFree(g[i], X0, X1), j = i + 1, best = i;
      while (j < g.length) {
        var f2 = flowMeet(free, flowFree(g[j], X0, X1)), items = [].concat.apply([], g.slice(i, j + 1));
        // (a gutter only counts with items on both sides)
        var ok = f2.filter(function (v) { return items.some(function (b) { return b.x1 <= v[0] + FL.EPS; }) && items.some(function (b) { return b.x0 >= v[1] - FL.EPS; }); });
        if (!ok.length) break;
        free = ok; best = j; j++;
      }
      if (best > i) out.push({ block: [].concat.apply([], g.slice(i, best + 1)) }); else out.push({ rows: g[i] });
      i = best + 1;
    }
    return out;
  }
  function flowNode(list) {
    if (list.length === 1) return list[0];
    var g = flowCut(list, "y0", "y1"), kind = "col";
    if (g.length >= 2) {
      var parts = flowColumns(g);
      if (parts.length === 1 && parts[0].block) { g = flowCut(list, "x0", "x1"); kind = "row"; }   // (the whole list: columns)
      else return flowBox({ kind: "col", kids: parts.map(function (p) {
        if (p.rows) return flowNode(p.rows);
        var cols = flowCut(p.block, "x0", "x1");
        return cols.length > 1 ? flowBox({ kind: "row", kids: cols.map(flowNode) }) : flowNode(p.block);
      }) });
    }
    if (g.length < 2) { g = flowCut(list, "x0", "x1"); kind = "row"; }
    if (g.length < 2) return flowBox({ kind: "abs", kids: list.slice().sort(function (p, q) { return p.idx - q.idx; }) });   // overlapping items: a cluster at the original offsets
    return flowBox({ kind: kind, kids: g.map(flowNode) });
  }
  // which parts take extra room (cached per node)
  function flowLeafX(b) { var t = b.it.type; return t === T.LIST || t === T.PULL || t === T.EDIT || t === T.SLIDER || (t === T.TEXT && (!!(b.it.back >>> 24) || b.w >= 400)); }   // (a wide text - a note, a centred hint - takes the width of its column)
  function flowStretch(c, p) { var rg = p.x1 - c.x1, lo = c.x0 - p.x0; return rg <= FL.REACH && (lo <= FL.REACH || flowXEl(c)); }   // child of a column: fills the width?
  function flowXEl(n) {
    if (n.xel !== undefined) return n.xel;
    n.xel = false;   // (guard)
    var r = false;
    if (n.kind === "leaf") r = flowLeafX(n);
    else if (n.kind === "row") r = flowRow(n).any;
    else if (n.kind === "col") r = n.kids.some(function (c) { return flowXEl(c) && flowStretch(c, n); });
    return (n.xel = r);
  }
  function flowYEl(n) {
    if (n.yel !== undefined) return n.yel;
    var r = false;
    if (n.kind === "leaf") r = n.it.type === T.LIST || n.it.type === T.SCROLL;
    else if (n.kind !== "abs") r = n.kids.some(flowYEl);
    return (n.yel = r);
  }
  // a row: which kids flex (E), or which gap (spacer) - buttons side by side share the width; a big gap (Credits ... Report) is the spring
  function flowRow(n) {
    if (n._rf) return n._rf;
    var kids = n.kids, E = [], gaps = kids.map(function (k, i) { return i ? k.x0 - kids[i - 1].x1 : 0; });
    var btn = kids.length > 1 && kids.every(function (k, i) { return k.kind === "leaf" && (k.it.type === T.BUTTON || flowLeafX(k)) && (!i || gaps[i] < FL.BIG); });   // (buttons and wide texts side by side: they share the width - e.g. two columns' buttons and a hint that lie on one line)
    n._rf = { E: E, spacer: -1, any: false };   // (guard for recursion)
    kids.forEach(function (k) { if (btn || flowXEl(k)) E.push(k); });
    if (!E.length) { var best = -1; gaps.forEach(function (g, i) { if (i && g >= FL.BIG && (best < 0 || g > gaps[best])) best = i; }); n._rf.spacer = best; }
    n._rf.any = E.length > 0 || n._rf.spacer >= 0;
    return n._rf;
  }
  // a leaf: the item's element in its own cell (the cell is kept, so the element can move with it)
  function flowCell(b) {
    var el = b.el, c = el._cell;
    if (!c) { c = el._cell = document.createElement("div"); c.className = "own-cell"; }
    if (el.parentNode !== c) { el.classList.add("fill"); el.style.left = el.style.top = el.style.width = el.style.height = ""; el.style.display = ""; c.appendChild(el); }
    c.style.cssText = ""; return c;
  }
  // inside a cluster / the page: pin an element to the edges it is near (a wide one to both = it stretches, a small one keeps its size)
  function flowPin(cd, b, n) {
    var W = n.x1 - n.x0, H = n.y1 - n.y0, s = cd.style; s.position = "absolute";
    var ox0 = b.x0 - n.x0, ox1 = n.x1 - b.x1, oy0 = b.y0 - n.y0, oy1 = n.y1 - b.y1;
    if (b.w >= 0.6 * W) { s.left = fu(ox0); s.right = fu(ox1); } else if (ox0 > ox1) { s.right = fu(ox1); s.width = fu(b.w); } else { s.left = fu(ox0); s.width = fu(b.w); }
    if (b.h >= 0.6 * H) { s.top = fu(oy0); s.bottom = fu(oy1); } else if (oy0 > oy1) { s.bottom = fu(oy1); s.height = fu(b.h); } else { s.top = fu(oy0); s.height = fu(b.h); }
  }
  function flowEmit(n) {
    if (n.kind === "leaf") return flowCell(n);
    var d = document.createElement("div");
    if (n.kind === "abs") {
      d.className = "own-abs";
      n.kids.forEach(function (k) { var c = flowCell(k); flowPin(c, k, n); c.style.zIndex = k.idx; d.appendChild(c); });
      return d;
    }
    var row = n.kind === "row", rf = row ? flowRow(n) : null, prev = row ? n.x0 : n.y0, last = n.kids.length - 1;
    d.className = row ? "own-row" : "own-col";
    // a column whose last part hangs at the bottom (Credits / footer): the gap before it is a spring that takes extra height
    var spring = !row && n.kids.length > 1 && (n.kids[last].y0 - n.kids[last - 1].y1) >= FL.BIG / 1.5;
    n.kids.forEach(function (c, i) {
      var cd = flowEmit(c), s = cd.style;
      if (row) {
        var gap = c.x0 - prev; prev = c.x1;
        if (rf.spacer === i) { var sp = document.createElement("div"); sp.style.cssText = "flex:1 1 0;min-width:" + fu(gap); d.appendChild(sp); } else if (gap > 0) s.marginLeft = fu(gap);
        var el = rf.E.indexOf(c) >= 0;
        if (el) { s.flex = (+c.w.toFixed(3)) + " 1 " + fu(c.w); s.minWidth = "0"; } else { s.flex = "0 0 auto"; s.width = fu(c.w); }
        var to = c.y0 - n.y0, bo = n.y1 - c.y1;
        if (to <= 2 && bo <= 2 && (c.kind !== "leaf" || flowYEl(c)) && c.kind !== "abs") s.alignSelf = "stretch";
        else { s.alignSelf = "flex-start"; if (to > 0) s.marginTop = fu(to); if (c.kind === "leaf" || c.kind === "abs") s.height = fu(c.h); else s.minHeight = fu(c.h); }
      } else {
        var vg = c.y0 - prev; prev = c.y1;
        if (spring && i === last) { var sp2 = document.createElement("div"); sp2.style.cssText = "flex:1 1 0;min-height:" + fu(vg); d.appendChild(sp2); } else if (vg > 0) s.marginTop = fu(vg);
        var lo = c.x0 - n.x0, rg = n.x1 - c.x1;
        if (flowStretch(c, n)) { s.alignSelf = "stretch"; if (lo > 0) s.marginLeft = fu(lo); if (rg > 0) s.marginRight = fu(rg); }
        else if (rg <= FL.REACH && lo > FL.REACH) { s.alignSelf = "flex-end"; s.marginRight = fu(rg); s.width = fu(c.w); }
        else { s.alignSelf = "flex-start"; if (lo > 0) s.marginLeft = fu(lo); s.width = fu(c.w); }
        if (flowYEl(c) && !spring) { s.flex = (+c.h.toFixed(3)) + " 1 " + fu(c.h); s.minHeight = "0"; } else { s.flex = "0 0 auto"; if (c.kind === "leaf" || c.kind === "abs") s.height = fu(c.h); else s.minHeight = fu(c.h); }
      }
      d.appendChild(cd);
    });
    return d;
  }
  // lay the flow items of a dialog out in the mx-flow element (host); org = the item rect of that element (normalized)
  function flowLayout(D, fl, org) {
    var ox = org[0] * 1600, oy = org[2] * 900, W = (org[1] - org[0]) * 1600, H = (org[3] - org[2]) * 900, vis = [], marks = [], sig = [W.toFixed(1), H.toFixed(1)];
    var rd = function (v) { return Math.round(v * 20) / 20; };
    fl.forEach(function (f) {
      var r = f.it.rect, it = f.it;
      if (!f.el._fid) f.el._fid = ++FL.serial;
      if (it.hidden || !r) { sig.push("h" + f.el._fid); return; }
      var b = { kind: "leaf", it: it, el: f.el, idx: f.idx, x0: rd(r[0] * 1600 - ox), x1: rd(r[1] * 1600 - ox), y0: rd(r[2] * 900 - oy), y1: rd(r[3] * 900 - oy) };
      b.w = b.x1 - b.x0; b.h = b.y1 - b.y0;
      // invisible area markers (mx_items_area, mxf_area, the resize corner ...): no content, pinned to the edges - never part of the flow
      var marker = it.type === T.BITMAP && !it.sprite && !it.url && !it.draw;
      (marker ? marks : vis).push(b);
      sig.push(f.el._fid + ":" + [b.x0, b.y0, b.x1, b.y1].join(","));
    });
    var key = sig.join("|"), host = D.flowHost, root = D.flowRoot;
    if (!root) { root = D.flowRoot = document.createElement("div"); root.className = "own-flow-root"; }
    if (root.parentNode !== host || root !== host.lastChild) host.appendChild(root);
    if (D.flowSig === key) return;
    D.flowSig = key;
    root.textContent = ""; root.style.cssText = "";
    var box = { x0: 0, y0: 0, x1: W, y1: H };
    vis.forEach(function (b) { if (b.w < 0.5 && b.h < 0.5) b.dead = true; });
    vis = vis.filter(function (b) { return !b.dead; });
    if (vis.length) {
      var top = flowNode(vis);
      var kids = top.kind === "col" ? top : flowBox({ kind: "col", kids: [top] });
      var body = flowEmit(kids);
      // (the first / last margins and the page's inner edges: padding of the root, so the kids start where the original starts)
      root.style.paddingLeft = fu(kids.x0); root.style.paddingTop = fu(kids.y0); root.style.paddingRight = fu(Math.max(0, W - kids.x1)); root.style.paddingBottom = fu(Math.max(0, H - kids.y1));
      while (body.firstChild) root.appendChild(body.firstChild);
    }
    marks.forEach(function (b) { var c = flowCell(b); flowPin(c, b, box); root.appendChild(c); });
    fl.forEach(function (f) { if (f.it.hidden || !f.it.rect) { f.el._cell && f.el._cell.remove(); if (f.el.parentNode !== root) { root.appendChild(f.el); } } });
  }

  var dialogs = {}, loading = 0;
  // a dialog that just appeared shows its final look in its first frame: no hover fades (transition) while it is built - the theme's
  // button fade ran from "no background" and the buttons showed empty for a frame (visible transitions)
  function fresh(el) {
    el.classList.add("mx-fresh"); freshRoots.push(el);
    requestAnimationFrame(function () { requestAnimationFrame(function () { el.classList.remove("mx-fresh"); }); });
  }
  function unplacedHidden() { return getComputedStyle(document.documentElement).getPropertyValue("--unplaced").trim() === "hide"; }
  function renderDialog(dlg, container, ctx, z) {
    // own texts (own dialogs, own items in the game's dialogs) in the interface language (i18n.js)
    if (window.MXB && window.MXB.localizeDialog) window.MXB.localizeDialog(dlg);
    var t = template(dlg.name);
    if (t.state === "loading") return false;   // template arrives shortly (local, a few ms)
    // small popups (exit, errors, questions, our own) all use the theme's one popup look - unless the theme designed
    // this very dialog itself (its own dialogs/<name>.html, not the generated one of "original")
    var P = popupParts(dlg), ownTpl = t.state === "ok" && t.src !== "editor" && !/themes\/original\/dialogs\//.test(t.src);
    if (P && !ownTpl) return renderPopup(dlg, P, container, ctx, z);
    var D = dialogs[dlg.h];
    if (D && D.pop) { D.root.remove(); delete dialogs[dlg.h]; D = null; }   // was shown as a popup before
    if (!D) { D = dialogs[dlg.h] = { root: document.createElement("div"), items: {} }; D.root.className = "g-dlg"; D.root.dataset.name = dlg.name; fresh(D.root); }
    // modals with the game's layout (calibration): the look of every modal - chassis, text colour, button bar and the theme's modal
    // field styles (.pop-mode rules) - only the positions stay the game's
    var fixedModal = MODAL_DIALOGS.test(dlg.name || "");
    D.root.classList.toggle("mx-modal", fixedModal); D.root.classList.toggle("pop-mode", fixedModal);
    // own dialogs that are modal but laid out by their own code (the welcome dialog): the navigation keeps the focus inside them and
    // B / Esc press their Cancel / Close like in the popups (nav.js candidates, padicons.js modal)
    D.root.classList.toggle("own-modal", !!(dlg.own && dlg.modal));
    D.root.classList.toggle("mx-popdlg", !!P);   // a popup the theme laid out itself (its own template): still on the popups' layer, above every page and widget
    D.root.classList.toggle("own", !!dlg.own);   // (the game's dialogs: texts are not clipped, like in the game - base.css)
    if (D.root.parentNode !== container) container.appendChild(D.root);
    D.root.classList.toggle("mx-chassis", !!dlg.chassis || fixedModal);   // own dialogs with the modal chassis (plugin window, widgets)
    if (t.state === "ok" && !D.hosts) {
      // insert template and collect placeholders by name
      D.root.innerHTML = t.html; D.root.classList.add("tpl"); D.root.dataset.template = t.src;
      D.hosts = {};
      D.root.querySelectorAll("[item]").forEach(function (h) {
        var n = h.getAttribute("item").toLowerCase();
        (D.hosts[n] = D.hosts[n] || []).push(h);
        h._fixed = h.style.getPropertyValue("--x") !== "";   // position from the template, otherwise from the game
      });
      D.flowTpl = !!D.root.querySelector(".mxl-screen");   // a page of the fluid themes (mxbui-*): items without a placeholder are "unplaced" (see below)
      D.flowHost = D.root.querySelector("[item][mx-flow]");   // own pages in CSS flow: the element the page is laid out in (own-flow switch, see flowLayout)
    }
    // own page + theme switch --own-flow + a template element marked mx-flow: the items without a placeholder are laid out by CSS flow
    var flowItem = null, flowList = [];
    if (dlg.own && D.flowHost && ownFlow()) {
      var fn = D.flowHost.getAttribute("item").toLowerCase();
      dlg.items.forEach(function (it) { if (!flowItem && it.rect && it.name.toLowerCase() === fn) flowItem = it; });
    }
    if (!flowItem && D.flowRoot) { D.flowRoot.remove(); D.flowRoot = null; D.flowSig = ""; }
    // the scrolling rows of a plugin page / the plugin window (inside "mx_items_area" / "mxf_area"): placed by their rects as before -
    // the script builds only the rows in view, cut at the edges, on every scroll step; laid out by the flow they jumped and left a gap
    var scrollArea = null;
    if (flowItem) dlg.items.forEach(function (it) { if (!scrollArea && it.rect && /^mx_items_area$/i.test(it.name)) scrollArea = it.rect; });
    var inScroll = function (it) {
      if (!scrollArea || !it.rect || /^mx_items_area$/i.test(it.name)) return false;
      var r = it.rect, sa = scrollArea, e = 0.001;
      return r[0] >= sa[0] - e && r[1] <= sa[1] + e && r[3] > sa[2] - e && r[2] < sa[3] + e;
    };   // (the switch went off: back to the rects - the items are placed again below)
    // ... but relative to the area as the flow laid it out: the rows are built for exactly that area, so they go INTO its element
    // (a layer over mx_items_area) at their share of it. Placed by the stage before, they missed the column at a UI scale other than
    // 100 % (the flow is drawn in --u, which holds the UI scale; the stage is not): at 125 % they overlapped the page list.
    var rowsLayer = function () {
      var m = D.items["mx_items_area"]; if (!m) return D.root;
      var l = m._rows; if (!l) { l = m._rows = document.createElement("div"); l.className = "mx-rows"; l.style.cssText = "position:absolute;inset:0;pointer-events:none"; }
      if (l.parentNode !== m) m.appendChild(l);
      return l;
    };
    var uiScale = flowItem ? (parseFloat(getComputedStyle(document.documentElement).getPropertyValue("--ui-scale")) || 1) : 1;
    var hideUnplaced = D.flowTpl && unplacedHidden();
    D.root.style.zIndex = z;
    D.root.classList.toggle("blocked", !!dlg.blocked);
    D.root.classList.toggle("mx-popup", !!dlg.popup);   // own popups (popup.js): one hook for themes
    D.seen = true;
    var nativeRects = dlg.items.filter(function (it) { return it.native && !it.hidden && it.rect; }).map(function (it) { return it.rect; });
    var seen = {}, count = {}, bound = [], anchors = [];
    dlg.items.forEach(function (it, idx) {
      var key = dlg.own ? it.name : it.name + "#" + idx;   // own pages: names are unique - scrolling must not recreate elements
      seen[key] = true;
      var n = it.name.toLowerCase(), k = count[n] = (count[n] || 0) + 1;
      var host = D.hosts && D.hosts[n] && D.hosts[n][k - 1] || null;
      var Wt = W[it.type] || unknownType(it.type);
      var el = D.items[key];
      if (!el || el._type !== it.type || el._host !== host) {
        if (el) el.remove();
        el = D.items[key] = Wt.create(it, dlg, ctx);
        el._type = it.type; el._host = host;
        el.classList.add("g-item");
        el.dataset.item = it.name;
        if (host) {
          el.classList.add("fill");
          // Custom content in the placeholder (e.g. <mx-button item="id_settings"><svg>...</svg></mx-button>): moves into the
          // game element and replaces its label - action, hover, disabled state etc. stay the game's.
          var own = host._own || (host._own = Array.prototype.filter.call(host.children, function (c) { return !c.classList.contains("g-item"); }));   // remember once (element may be recreated)
          if (own.length) {
            var box = document.createElement("span"); box.className = "mx-content";
            own.forEach(function (c) { box.appendChild(c); });
            el.appendChild(box); el.classList.add("custom-content");
          }
          host.appendChild(el);
        } else if (flowItem && inScroll(it)) rowsLayer().appendChild(el);
        else if (!flowItem) D.root.appendChild(el);
      }
      if (flowItem && !host && !inScroll(it) && el.parentNode === D.root) el.remove();   // (was placed by rect before the switch)
      if (flowItem && !host && inScroll(it) && el.parentNode !== rowsLayer()) { if (el._cell) el._cell.remove(); rowsLayer().appendChild(el); el.classList.remove("fill"); }   // (a row that was in the flow / on the stage)
      if (!flowItem && !host && el.parentNode && el.parentNode.classList && el.parentNode.classList.contains("mx-rows")) D.root.appendChild(el);   // (the switch went off: back on the stage)
      el.classList.toggle("mx-inscroll", !!(flowItem && !host && inScroll(it)));   // (marked: placed by its rect on purpose - for themes and the layout check)
      if (host) {
        // inside the placeholder: fills it completely; position/size are determined by the template
        bound.push(host);
        host.classList.add("bound");
        host.hidden = !!it.hidden; el.hidden = false;
        if (host._fixed) checkPos(host, it, dlg, ctx); else rectVars(host, it.rect);
      } else if (flowItem && it.rect && !inScroll(it)) {
        el.hidden = !!it.hidden; el.style.zIndex = idx;   // (position: flowLayout, after the loop)
        flowList.push({ it: it, el: el, idx: idx });
        el._clipTop = (it.clipTop || 0) + (it.clipBottom || 0);
        if (it.clipTop || it.clipBottom) { var fch = (it.rect[3] - it.rect[2]) * 900; el.style.clipPath = "inset(" + ((it.clipTop || 0) / fch * 100).toFixed(3) + "% 0 " + ((it.clipBottom || 0) / fch * 100).toFixed(3) + "% 0)"; }
        else if (el.style.clipPath) el.style.clipPath = "";
      } else {
        // a game item the page's template has no placeholder for (drawn at its old place by its rect): marked for themes / the checks; a theme with
        // --unplaced: hide does not draw it (controls and texts only - backgrounds, dims and the game's own 3D view are not "unplaced items")
        var unplaced = !!(D.flowTpl && !flowItem && !host && !it.native && it.type !== T.DARKBOX && it.type !== T.BITMAP);
        el.classList.toggle("mx-unplaced", unplaced);
        el.hidden = !!it.hidden || (unplaced && hideUnplaced);
        if (flowItem && !host && inScroll(it)) placeIn(el, it.rect, scrollArea); else place(el, it.rect);   // (a row: its share of the laid-out area, see rowsLayer)
        el.style.zIndex = idx;
        if (!it.clipTop && !it.clipBottom && el._clipTop) el.style.clipPath = "";   // (no longer cut: see the clip after holes() below)
        el._clipTop = (it.clipTop || 0) + (it.clipBottom || 0);
      }
      setHpx(el, it.rect);
      if (flowItem && !host && inScroll(it) && it.rect && uiScale !== 1) el.style.setProperty("--hpx", ((it.rect[3] - it.rect[2]) * stageH() * uiScale) + "px");   // (its height in the flow's scale)
      if (!flowItem && it.rect && !it.hidden && !it.native) anchors.push({ el: host || el, r: it.rect, host: !!host, type: it.type });
      Wt.update(el, applyTemplate(el, it, host), dlg, ctx);   // template attributes (.mnu translation) take precedence
      // tooltip/hint box (uiglobal.js): text ID from the template, otherwise from the game
      el._tip = (host && host.getAttribute("tooltip")) || it.tooltip || "";
      el._guide = (host && host.getAttribute("guide")) || it.guide || "";
      el._rect = it.rect;
      if (it.type === T.BITMAP || it.type === T.DARKBOX) holes(el, it.rect, it.native ? [] : nativeRects);
      // a tall element scrolled partly out at the top (plugin rows: the chat preview): cut off there - after holes(), which sets
      // its own clip path on bitmaps / dark boxes (the cut was lost: the preview lay over the row above)
      if (it.clipTop || it.clipBottom) {   // (top / bottom of the scrolling area - like an image in an HTML scroll box)
        var ch = (it.rect[3] - it.rect[2]) * 900;
        el.style.clipPath = "inset(" + ((it.clipTop || 0) / ch * 100).toFixed(3) + "% 0 " + ((it.clipBottom || 0) / ch * 100).toFixed(3) + "% 0)";
      }
    });
    Object.keys(D.items).forEach(function (k) { if (!seen[k]) { D.items[k].remove(); delete D.items[k]; } });
    if (flowItem) flowLayout(D, flowList, flowItem.rect);
    if (D.hosts) Object.keys(D.hosts).forEach(function (n) { D.hosts[n].forEach(function (h) { if (bound.indexOf(h) < 0) h.classList.remove("bound"); }); });
    anchorFluid(D, dlg, flowItem ? [] : anchors);
    return true;
  }

  // ---- Dialogs on the 16:9 stage in a fluid theme (no fluid template of their own: the game's layout, or the theme "original"'s):
  // in a window - or a Display ratio (Settings > Interface; "Game": the Graphics page's Screen ratio) - taller than 16:9 the stage is
  // centred (--mx-lb above and below it), and the page's top / bottom bars floated in the middle while the fluid pages reach the edges
  // (2026-12-14: the viewer's bar, the replay's controls, the loading picture with black stripes, popup dims leaving the header bright).
  // Every element is anchored by where the game puts it: in the top band -> to the top edge of the page area, in the bottom band -> to
  // its bottom edge, over the whole height (dims, backgrounds) -> stretched over it; the rest stays centred. A small group (a widget, a
  // note, a button) moves as a whole with the band it is in. --mx-lb is 0 at 16:9 and in themes that are not fluid: nothing moves there.
  // Not here: dialogs with a fluid template (mxl- layout) and the ones base.css places itself (the pit's chat).
  var ANCHOR_SKIP = /^(idd_chat|idd_chatswitch|idd_home)$/i;
  var MODAL_SEL = ".mx-modal, .own-modal, .mx-popdlg, .mx-popup, .pop-mode";   // the game's popups, own popups, own modal windows

  // ---- Popups and modals: ALWAYS in the middle of the window and never larger than it - in every theme, also a theme's own template
  // (a card placed from the top sat above the middle in a taller window; Calibration sat 24 px above it even at 16:9). After each
  // layout the box is measured (its elements without the dim, which covers the window, and without a page header in the top band) and
  // moved - as one piece (the smallest element holding the whole box: a template's card) or element by element (the game's layout).
  // Floating windows (F8, Now playing, widgets) are no modals and keep their places.
  function centerModals() {
    if (document.body.classList.contains("mx-edframe")) return;   // (the UI editor: the game's positions, 1:1)
    var W = window.innerWidth, H = window.innerHeight;
    centerModals.retryShift = null;
    document.querySelectorAll("#generic .g-dlg").forEach(function (d) {
      (d._mxc || []).forEach(function (t) { t.style.transform = t._mxcOld || ""; t.style.transformOrigin = t._mxcOrg || ""; });
      d._mxc = [];
      if (!d.matches(MODAL_SEL) || d.hidden || d.offsetParent === null) return;
      var box = [], fluidTpl = !!d.querySelector(".mxl-screen");
      d.querySelectorAll(".g-item").forEach(function (e) {
        if (e.closest(".pop-outside, .mx-ab-screen") || e.matches(".screen")) return;
        var q = e.getBoundingClientRect();
        if (q.width < 2 || q.height < 2 || (e.matches(".w-dark") && q.width >= W * 0.95 && q.height >= H * 0.95)) return;   // (a dim)
        // (the page header: logo, title - in a fluid template (mxl-screen) the header is the template's own .mxl-head: a confirmation card that sits in the top band
        // before it is centred - small windows, 4:3 - is no header, else only its buttons moved and the card stayed at the top)
        if (q.top < H * 0.06 && q.bottom <= H * 0.2 && (fluidTpl ? !!e.closest(".mxl-head") : true)) return;
        if (getComputedStyle(e).visibility === "hidden") return;
        box.push({ e: e.closest("[item]") || e, q: q });
      });
      if (!box.length) return;
      var l = 1e9, t = 1e9, r = -1e9, b = -1e9;
      box.forEach(function (x) { l = Math.min(l, x.q.left); t = Math.min(t, x.q.top); r = Math.max(r, x.q.right); b = Math.max(b, x.q.bottom); });
      var dx = Math.round(W / 2 - (l + r) / 2), dy = Math.round(H / 2 - (t + b) / 2), s = Math.min(1, (W * 0.98) / (r - l), (H * 0.98) / (b - t));
      if (Math.abs(dx) < 2 && Math.abs(dy) < 2 && s >= 0.999) return;
      // the connection window moves: the Retry button (its own dialog, placed from the game's Cancel) moves with it - it sits next to Cancel
      if (/^connection_dialog$/i.test(d.dataset.name || "")) centerModals.retryShift = { dx: dx, dy: dy };
      // the smallest element that holds every box element (and no dim / header): moved as one piece
      var lca = box[0].e.parentElement;
      while (lca && lca !== d && !box.every(function (x) { return lca.contains(x.e); })) lca = lca.parentElement;
      var one = lca && lca !== d && d.contains(lca) && !lca.querySelector(".mx-ab-screen, .screen");
      var targets = one ? [lca] : box.map(function (x) { return x.e; }).filter(function (e, i, a) { return a.indexOf(e) === i && !a.some(function (o) { return o !== e && o.contains(e); }); });
      targets.forEach(function (el) {
        el._mxcOld = el.style.transform; el._mxcOrg = el.style.transformOrigin;
        var tr = "translate(" + dx + "px, " + dy + "px)";
        if (one && s < 0.999) {   // larger than the window: scaled around the box's middle
          var o = el.getBoundingClientRect();
          el.style.transformOrigin = ((l + r) / 2 - o.left) + "px " + ((t + b) / 2 - o.top) + "px";
          tr += " scale(" + s.toFixed(4) + ")";
        }
        el.style.transform = (el._mxcOld ? el._mxcOld + " " : "") + tr;
        d._mxc.push(el);
      });
    });
    var rt = document.querySelector('#generic .g-dlg[data-name="idd_mxbui_retry" i]'), sh = centerModals.retryShift;
    if (rt) { rt.style.transform = sh ? "translate(" + sh.dx + "px, " + sh.dy + "px)" : ""; }
  }
  window.addEventListener("resize", function () { requestAnimationFrame(centerModals); });
  // theme switch --anchor: block - a dialog of the 16:9 stage is anchored as ONE block (to the top / bottom edge only when all of it lies in one band), its top and
  // bottom parts are never moved separately (the main menu's logo to the top edge and the viewer to the bottom edge: they stay together on the stage)
  var anchorFor = null, anchorVal = false;
  function anchorBlock() {
    var t = window.MXB_THEME || "";
    if (anchorFor === t) return anchorVal;
    var v = getComputedStyle(document.documentElement).getPropertyValue("--anchor").trim() === "block";
    if (document.readyState === "complete") { anchorFor = t; anchorVal = v; }   // (before the theme's CSS is in: read again)
    return v;
  }
  function anchorFluid(D, dlg, list, perItem) {
    var old = D.anchored || [];
    old.forEach(function (e) { e.classList.remove("mx-ab-top", "mx-ab-bottom", "mx-ab-fill", "mx-ab-screen"); e.style.removeProperty("--ab-h"); });
    D.root.classList.remove("mx-ab-top", "mx-ab-bottom");
    D.anchored = [];
    if (!list.length || ANCHOR_SKIP.test(dlg.name || "")) return;
    // Over the whole stage: a dim (in every theme) or, in a fluid theme, a full-screen picture covers the whole WINDOW - also the sides
    // of a narrower Display ratio (a 21:9 monitor with 16:9) and the bands above / below: nothing of the game shows through at the edges
    // (a fluid template places its own pictures: there only dims)
    var fluidBody = document.body.classList.contains("mx-fluid"), fluidTpl = !perItem && !!D.root.querySelector(".mxl-screen, [class*='mxl-']");
    list = list.filter(function (a) {
      var r = a.r, whole = r[0] <= 0.01 && r[1] >= 0.99 && r[2] <= 0.01 && r[3] >= 0.99;
      if (!whole || (a.type !== T.DARKBOX && (!fluidBody || fluidTpl))) return true;
      a.el.classList.add("mx-ab-screen"); D.anchored.push(a.el);
      return false;
    });
    // a modal keeps its place here - centerModals() puts it in the middle of the window after the layout
    if (!list.length || fluidTpl || D.root.matches(MODAL_SEL)) return;
    var top = 1, bot = 0;
    list.forEach(function (a) { top = Math.min(top, a.r[2]); bot = Math.max(bot, a.r[3]); });
    var blockMode = fluidBody && anchorBlock();   // (fluid themes only: the original themes never read the switch)
    if ((!perItem || blockMode) && bot - top < 0.45) {   // a small group: as a whole
      if (top < 0.12) D.root.classList.add("mx-ab-top"); else if (bot > 0.93) D.root.classList.add("mx-ab-bottom");
      return;
    }
    if (blockMode) return;   // --anchor: block: no separate anchoring of single parts
    list.forEach(function (a) {
      var r = a.r, cls = r[2] <= 0.01 && r[3] >= 0.99 ? "mx-ab-fill" : r[2] < 0.12 && r[3] < 0.5 ? "mx-ab-top" : r[3] > 0.93 && r[2] > 0.5 ? "mx-ab-bottom" : "";
      if (!cls) return;
      a.el.classList.add(cls); D.anchored.push(a.el);
      if (cls === "mx-ab-fill") a.el.style.setProperty("--ab-h", a.host ? "calc(round(calc((var(--y) + var(--h)) * var(--u)), 1px) - var(--t))" : (a.el.style.height || "100%"));
    });
  }

  // ------------------------------------------------------------------ Popups: one look for every small dialog
  // Every small dialog (the game's exit / error / question / "press a key" popups and our own, popup.js) is laid out by
  // the theme's popup template instead of the game positions: themes/<theme>/popup.html (theme chain, else built in)
  // with the areas mx-slot="box|title|text|buttons". The box is at least the game's popup (600 x 200) and grows with
  // its content (long text wraps). Look: CSS variables --modal-* (older: --pop-*) (themes/README.md, "Popups"). Clicks, keyboard and
  // gamepad still go to the game's elements.
  var POP_HTML = '<div class="pop-box" mx-slot="box"><div class="pop-title" mx-slot="title"></div>' +
                 '<div class="pop-text" mx-slot="text"></div><div class="pop-buttons" mx-slot="buttons"></div></div>';
  var popTpl = null;
  function popupTemplate() {
    if (popTpl) return popTpl;
    popTpl = { state: "loading" };
    var over = window.MXB_TEMPLATE_OVERRIDE && window.MXB_TEMPLATE_OVERRIDE["@popup"];   // editor (later)
    if (over) { popTpl.state = "ok"; popTpl.html = over; return popTpl; }
    themeChain().then(function (chain) {
      (function next(i) {
        if (i >= chain.length || !window.fetch) { popTpl.state = "ok"; popTpl.html = POP_HTML; rerender(); return; }
        fetch("themes/" + chain[i] + "/popup.html").then(function (r) { if (!r.ok) throw 0; return r.text(); })
          .then(function (h) { popTpl.state = "ok"; popTpl.html = h; rerender(); })
          .catch(function () { next(i + 1); });
      })(0);
    });
    return popTpl;
  }
  // Popup configuration from a dialog - the same for the game's popups and our own (popup.js), like a SweetAlert call:
  //   { box, dim, title, rows: [{ texts: [it] } | { label: it|null, fields: [it, ...] }], buttons: [it], bar, extra: [it],
  //     outside: [it], opts: { width, minWidth, maxWidth, minHeight } }
  // A game dialog counts as a popup / modal when it has exactly one dialog box (dialogWxH sprite) with at least one button
  // and one text/field inside and only texts, buttons, fields (edit, dropdown, spinner, slider, check box, radio, list), bars and
  // pictures in it. Size: 400..640 x 140..320 anywhere (small popups: exit, errors ...), or up to 640 x 620 when the box is
  // in the middle of the screen (the larger modals: server info, profile, save / export, notes - page panels at the side,
  // like the bike selection, stay pages) - UI editor: Modals.
  // Items outside the box (page title, logo, background, dimming) stay at their game positions. Inside, the game's
  // layout is read like a form: items on the same height form a row - one text = a message line (the top one = title),
  // a text followed by a field / value = a form row (label + field). The game's box size is the call's minimum size,
  // relative to the theme's standard popup (600 x 200 = the theme's --modal-min-w / --modal-min-h).
  var POP_INSIDE = [T.TEXT, T.BUTTON, T.DARKBOX, T.BITMAP, T.EDIT, T.PULL, T.SPIN, T.SLIDER, T.CHECKBOX, T.RADIO, T.LIST];
  // game dialogs that are modals but keep the game's layout (Settings > Calibration - a table, pixel-exact like the
  // game): not laid out as a popup; marked "mx-modal" so the theme's / editor's modal element styles reach them
  var MODAL_DIALOGS = /^(idd_calibration)$/i;
  function popupParts(dlg) {
    if (dlg.own && !dlg.popup) return null;   // own pages (Menus, Plugins, floating window) are not popups
    var vis = dlg.items.filter(function (it) { return !it.hidden && it.rect; }), boxes = [], dim = null;
    vis.forEach(function (it) {
      var r = it.rect;
      if (it.type === T.BITMAP && isPanel(it.sprite)) boxes.push(it);
      else if (it.type === T.DARKBOX && r[1] - r[0] > 0.98 && r[3] - r[2] > 0.98) dim = it;
    });
    if (boxes.length !== 1) return null;
    var box = boxes[0], m = /dialog(\d+)x(\d+)/.exec(base(box.sprite)), bw = m ? +m[1] : 0, bh = m ? +m[2] : 0;
    var bx = box.rect, centred = Math.abs((bx[0] + bx[1]) / 2 - 0.5) < 0.03 && Math.abs((bx[2] + bx[3]) / 2 - 0.5) < 0.03;
    var small = bw >= 400 && bw <= 640 && bh >= 140 && bh <= 320, medium = bw >= 400 && bw <= 640 && bh > 320 && bh <= 620 && centred;
    // wider message boxes over a dimmed screen with few parts (Corrupted Paints, Data Mismatch: 800 x 500, a list + Close) are modals too
    // - not the calibration (many parts)
    var large = !!dim && bw > 640 && bw <= 820 && bh <= 620 && centred && vis.length <= 8;
    if (!dlg.popup && !small && !medium && !large) return null;
    var b = box.rect, e = 0.01, P = { dim: dim, box: box, title: null, rows: [], buttons: [], bar: null, extra: [], outside: [],
      opts: Object.assign({ minWidthF: bw / 600, minHeightF: bh / 200 }, dlg.popOpts || {}) };
    var body = [], darks = [];
    for (var i = 0; i < vis.length; i++) {
      var it = vis[i], r = it.rect;
      if (it === box || it === dim) continue;
      var inside = r[0] >= b[0] - e && r[1] <= b[1] + e && r[2] >= b[2] - e && r[3] <= b[3] + e;
      if (!inside) { P.outside.push(it); continue; }
      if (POP_INSIDE.indexOf(it.type) < 0) return null;   // e.g. radio buttons, lists: not a simple popup
      if (it.type === T.BUTTON && !it.inline) P.buttons.push(it);   // (inline: a button in the body, over the full width - popup.js blocks)
      else if (it.type === T.DARKBOX) darks.push(it);   // the dark button bar (or a content background - see below)
      else if (it.type === T.BITMAP) P.extra.push(it);
      else body.push(it);
    }
    if ((!P.buttons.length && !body.some(function (x) { return x.type === T.BUTTON; })) || !body.length) return null;   // (a popup of inline buttons only: popup.js blocks)
    P.buttons.sort(function (a, c) { return a.rect[0] - c.rect[0]; });
    // the bar = the dark box at the height of the buttons; other dark boxes are content backgrounds (the layout draws its own)
    var by = P.buttons.length ? (P.buttons[0].rect[2] + P.buttons[0].rect[3]) / 2 : -1;
    darks.forEach(function (d) { if (!P.bar && d.rect[2] <= by && d.rect[3] >= by) P.bar = d; });
    // rows: items whose vertical centres are close
    var mid = function (it) { return (it.rect[2] + it.rect[3]) / 2; };
    // (sorted by the top edge and grouped by top or middle: a tall field - e.g. a multi-line input - stays in the row of its label)
    body.sort(function (a, c) { return a.rect[2] - c.rect[2] || a.rect[0] - c.rect[0]; });
    var groups = [];
    body.forEach(function (it) {
      var g = groups[groups.length - 1];
      if (g && (Math.abs(mid(g[0]) - mid(it)) < 0.012 || Math.abs(g[0].rect[2] - it.rect[2]) < 0.008)) g.push(it); else groups.push([it]);
    });
    groups.forEach(function (g) {
      g.sort(function (a, c) { return a.rect[0] - c.rect[0]; });
      if (g.length === 1 && g[0].type === T.TEXT) P.rows.push({ texts: g });
      else if (g[0].type === T.TEXT && g.length > 1) P.rows.push({ label: g[0], fields: g.slice(1) });
      else P.rows.push({ label: null, fields: g });
    });
    var first = P.rows[0];
    if (first && first.texts && first.texts[0].rect[2] - b[2] < 0.03) P.title = P.rows.shift().texts[0];   // top line = title
    return P;
  }
  function ensureAt(parent, el, i) { if (parent.children[i] !== el) parent.insertBefore(el, parent.children[i] || null); }   // move only when needed (keeps focus)
  function renderPopup(dlg, P, container, ctx, z) {
    var pt = popupTemplate();
    if (pt.state === "loading") return false;
    var D = dialogs[dlg.h];
    if (D && !D.pop) { D.root.remove(); delete dialogs[dlg.h]; D = null; }   // was shown at the game positions before
    if (!D) {
      D = dialogs[dlg.h] = { root: document.createElement("div"), items: {}, pop: true, slots: {}, rowEls: [] };
      D.root.className = "g-dlg mx-popup pop-mode"; D.root.dataset.name = dlg.name; fresh(D.root);
      D.root.innerHTML = pt.html;
      D.root.querySelectorAll("[mx-slot]").forEach(function (h) { D.slots[h.getAttribute("mx-slot")] = h; });
      D.slots.box = D.slots.box || D.root;   // a theme template without some areas: the content goes to the next outer one
      D.slots.text = D.slots.text || D.slots.box;
      D.slots.title = D.slots.title || D.slots.text;
      D.slots.buttons = D.slots.buttons || D.slots.box;
      D.back = document.createElement("div"); D.back.className = "pop-outside"; D.root.insertBefore(D.back, D.root.firstChild);
    }
    if (D.root.parentNode !== container) container.appendChild(D.root);
    D.root.style.zIndex = z;
    D.root.classList.toggle("blocked", !!dlg.blocked);
    D.seen = true;
    // sizes: the theme's standard (--modal-*), per dialog in the theme (.mx-popup[data-name=...]), and the call's own values
    // (opts: width / minWidth / maxWidth / minHeight in template pixels; game popups: their box relative to the standard)
    var sw = stageW(), sh = stageH(), u = sw / 1600, cs = getComputedStyle(D.root), o = P.opts;
    var num = function (n, d) { var v = parseFloat(cs.getPropertyValue(n)); return isNaN(v) ? d : v; };
    var minW = (o.minWidth || num("--m-min-w", 600) * (o.minWidthF || 1)) * u;
    var minH = (o.minHeight || num("--m-min-h", 200) * (o.minHeightF || 1)) * u;
    var maxW = Math.max(minW, (o.maxWidth || num("--m-max-w", 800)) * u);
    if (o.width) minW = maxW = o.width * u;
    var pad = num("--m-pad", 10) * u, colGap = num("--m-col-gap", 10) * u;
    var btnMin = num("--m-button-w", 160) * u, btnH = num("--m-button-h", 30) * u, btnGap = num("--m-button-gap", 10) * u;
    var centerButtons = cs.getPropertyValue("--m-button-align").trim() === "center";
    var textOf = function (it) { return String(ctx.label(it) || "").replace(/\s+/g, " ").trim(); };
    var fsPx = function (it) { return (it.fs || 0.022) * sh; };
    var widthOf = function (it, t) { return window.MXBFont.width(it.font, t, fsPx(it)) || t.length * fsPx(it) * 0.55; };
    var rw = function (it) { return (it.rect[1] - it.rect[0]) * sw; }, rh = function (it) { return (it.rect[3] - it.rect[2]) * sh; };
    // box width: widest line / form row / button row, between minimum and maximum
    var lines = P.title ? [P.title] : [];
    P.rows.forEach(function (r) { if (r.texts) lines.push(r.texts[0]); });
    var labelCol = 0, fieldW = 0, need = 0;
    P.rows.forEach(function (r) {
      if (!r.fields) return;
      if (r.label) labelCol = Math.max(labelCol, widthOf(r.label, textOf(r.label)) + 4 * u);
      r.fields.forEach(function (f) { fieldW = Math.max(fieldW, f.type === T.TEXT ? widthOf(f, textOf(f)) : rw(f)); });
    });
    lines.forEach(function (it) { need = Math.max(need, widthOf(it, textOf(it))); });
    if (fieldW) need = Math.max(need, (labelCol ? labelCol + colGap : 0) + fieldW);
    var bw = P.buttons.map(function (it) {
      var base0 = P.buttons.length > 1 ? btnMin : Math.max(btnMin, rw(it));   // one button: the game's width (200)
      return Math.ceil(Math.max(base0, widthOf(it, textOf(it)) + 2 * (it.px || 0) * sw + 8 * u));
    });
    need = Math.max(need, bw.reduce(function (a, c) { return a + c; }, 0) + btnGap * (bw.length - 1));
    var boxW = Math.round(Math.min(maxW, Math.max(minW, need + 2 * pad))), wrapW = boxW - 2 * pad;
    D.root.style.setProperty("--m-w", boxW + "px");
    D.root.style.setProperty("--m-h", Math.round(minH) + "px");
    function wrap(it, t) {   // greedy word wrap with the game font
      if (widthOf(it, t) <= wrapW) return [t];
      var out = [], cur = "";
      t.split(" ").forEach(function (w) {
        var next = cur ? cur + " " + w : w;
        if (cur && widthOf(it, next) > wrapW) { out.push(cur); cur = w; } else cur = next;
      });
      if (cur) out.push(cur);
      return out;
    }
    var seen = {};
    function put(it, parent, idx) {
      var key = it.name + "#" + dlg.items.indexOf(it); seen[key] = true;
      var Wt = W[it.type] || unknownType(it.type), el = D.items[key];
      if (!el || el._type !== it.type) {
        if (el) el.remove();
        el = D.items[key] = Wt.create(it, dlg, ctx);
        el._type = it.type; el.classList.add("g-item"); el.dataset.item = it.name;
      }
      if (idx === undefined) { if (el.parentNode !== parent) parent.appendChild(el); } else ensureAt(parent, el, idx);
      el.hidden = false; el._rect = it.rect; el._tip = it.tooltip || ""; el._guide = it.guide || "";
      setHpx(el, it.rect);
      return el;
    }
    function textLines(el, it, t, w) {   // a text element as wrapped lines (.pop-line), each drawn with the game font
      var ls = w ? wrap(it, t) : [t], h = fsPx(it);
      setVar(el, "--back", ""); colors(el, it.color);
      while (el.children.length > ls.length) el.lastChild.remove();
      while (el.children.length < ls.length) { var ln = document.createElement("div"); ln.className = "pop-line"; el.appendChild(ln); }
      ls.forEach(function (s, i) { var ln = el.children[i]; ln.style.height = Math.round(h) + "px"; label(ln, it, s); });
    }
    // outside the box: at the game positions (dimming, page title, logo, background ...)
    D.root.classList.toggle("pop-sectioned", dlg.items.some(function (it) { return it.section && !it.hidden; }));
    var outside = (P.dim ? [P.dim] : []).concat(P.outside);
    var popAnchors = [];
    outside.forEach(function (it) {
      var el = put(it, D.back); el.classList.remove("pop-item"); place(el, it.rect); el.style.zIndex = dlg.items.indexOf(it); (W[it.type] || unknownType(it.type)).update(el, it, dlg, ctx);
      if (it.rect && !it.hidden && !it.native) popAnchors.push({ el: el, r: it.rect, host: false, type: it.type });
    });
    anchorFluid(D, dlg, popAnchors, true);   // (the dim over the whole page area; the box itself is centred by the popup layout)
    // title
    if (P.title) { var tel = put(P.title, D.slots.title, 0); tel.classList.add("pop-item"); textLines(tel, P.title, textOf(P.title), true); }
    // body rows in the game's order: message lines and form rows (label + field)
    var slot = D.slots.text, n0 = P.title && D.slots.title === slot ? 1 : 0, ri = 0;
    P.rows.forEach(function (r, i) {
      if (r.texts) {
        var el = put(r.texts[0], slot, n0 + i); el.classList.add("pop-item"); el.classList.remove("pop-label");
        el.classList.toggle("pop-section", !!r.texts[0].section);
        el.classList.toggle("pop-sep", !!r.texts[0].sep);   // a separator line (popup.js blocks)
        textLines(el, r.texts[0], textOf(r.texts[0]), true);
        return;
      }
      var row = D.rowEls[ri] || (D.rowEls[ri] = document.createElement("div")); ri++;
      row.className = "pop-row"; ensureAt(slot, row, n0 + i);
      if ((r.label || r.fields[0]).section) row.classList.add("pop-section");
      if (!r.label && r.fields.every(function (f) { return f.type === T.CHECKBOX || f.type === T.RADIO; })) row.classList.add("pop-checks");   // (a row of check boxes / radio buttons)
      var k = 0, rowH = 0;
      if (r.label) {
        var lel = put(r.label, row, k++); lel.classList.add("pop-item", "pop-label");
        lel.style.width = Math.ceil(labelCol) + "px"; lel.style.flex = "0 0 auto";
        textLines(lel, Object.assign({}, r.label, { align: 0 }), textOf(r.label), false);
        rowH = fsPx(r.label);
      }
      var restW = wrapW - (r.label ? Math.ceil(labelCol) + colGap : 0) - colGap * (r.fields.length - 1);
      r.fields.forEach(function (f) {
        var fel = put(f, row, k++); fel.classList.add("pop-item", "pop-field");
        var fw = Math.floor(restW / r.fields.length), fh = f.type === T.TEXT ? fsPx(f) : rh(f);
        fel.style.width = fw + "px"; fel.style.height = Math.round(fh) + "px"; rowH = Math.max(rowH, fh);
        if (f.type === T.TEXT) textLines(fel, Object.assign({}, f, { align: 0 }), textOf(f), false);
        else (W[f.type] || unknownType(f.type)).update(fel, f, dlg, ctx);
      });
      row.style.height = Math.round(rowH) + "px";
      while (row.children.length > k) row.lastChild.remove();
    });
    D.rowEls.slice(ri).forEach(function (x) { x.remove(); }); D.rowEls.length = ri;
    P.extra.forEach(function (it) {
      var el = put(it, slot); el.classList.add("pop-item");
      el.style.width = rw(it) + "px"; el.style.height = rh(it) + "px";
      W[it.type].update(el, it, dlg, ctx);
    });
    // buttons: one centred (like "Close"), several in the dark bar at the left / centre / right edge
    var nb = P.buttons.length;
    D.slots.buttons.classList.toggle("single", nb === 1);
    D.slots.buttons.style.display = nb ? "" : "none";   // (a popup of inline buttons only: no empty bar)
    if (P.bar) setVar(D.slots.buttons, "--back", argb(P.bar.color, "")); else D.slots.buttons.style.removeProperty("--back");
    P.buttons.forEach(function (it, i) {
      var el = put(it, D.slots.buttons, i); el.classList.add("pop-item");
      el.style.width = bw[i] + "px"; el.style.height = Math.round(btnH) + "px";
      var al = nb === 1 || centerButtons ? 2 : i === 0 ? 0 : i === nb - 1 ? 1 : 2;   // theme: --modal-button-align: center
      W[T.BUTTON].update(el, Object.assign({}, it, { align: al }), dlg, ctx);
    });
    Object.keys(D.items).forEach(function (k) { if (!seen[k]) { D.items[k].remove(); delete D.items[k]; } });
    return true;
  }

  // ------------------------------------------------------------------ Custom elements with game action / game value
  // Any HTML in a template can trigger actions and show values (themes/README.md, "Custom elements"):
  //   <div mx-item="ID_TESTING" mx-act="click">...</div>       click -> action "click" on the game element ID_TESTING
  //   <i mx-item="ID_ANTIALIAS" mx-act="set" mx-value="2">      action with value (as in the protocol, section 5.1)
  //   <span mx-text="ID_TRACKTEXT"></span>                      shows the text/value of a game element
  // The element is looked up in the topmost visible dialog that has it. State on the custom element: data-mx-state
  // = "ready" | "off" (disabled/blocked) | "missing" (not present) - for the theme (e.g. graying out).
  var bound = { list: null, ctx: null };
  function findItem(name) {
    var list = bound.list || [], want = String(name || "").toLowerCase();
    for (var i = list.length - 1; i >= 0; i--) {
      var d = list[i];
      if (!d.visible) continue;
      for (var k = 0; k < d.items.length; k++) if (d.items[k].name.toLowerCase() === want) return { dlg: d, it: d.items[k] };
    }
    return null;
  }
  function itemText(it) {
    if (it.type === T.EDIT) return isPassword(it) ? "" : (it.text || "");   // never show password fields
    if (it.type === T.PULL) return it.noSel ? "" : (it.sel >= 0 && it.entries ? it.entries[it.sel] : it.text || "");
    if (it.type === T.SLIDER) return String(it.value);
    if (it.type === T.CHECKBOX || it.type === T.RADIO) return it.checked ? "1" : "0";
    var c = bound.ctx; return (c && c.label) ? (c.label(it) || "") : (it.text || "");
  }
  function bindCustom(container) {
    container.querySelectorAll("[mx-act]").forEach(function (e) {
      var f = findItem(e.getAttribute("mx-item"));
      var st = !f ? "missing" : (f.it.hidden || f.it.disabled || f.dlg.blocked) ? "off" : "ready";
      if (e.getAttribute("data-mx-state") !== st) e.setAttribute("data-mx-state", st);
    });
    container.querySelectorAll("[mx-text]").forEach(function (e) {
      var f = findItem(e.getAttribute("mx-text")), v = f ? itemText(f.it) : "";
      if (e.textContent !== v) e.textContent = v;
    });
  }
  document.addEventListener("click", function (ev) {
    var e = ev.target && ev.target.closest ? ev.target.closest("[mx-act]") : null;
    if (!e || !bound.ctx) return;
    var f = findItem(e.getAttribute("mx-item"));
    if (!f || f.it.hidden || f.it.disabled || f.dlg.blocked) return;   // like the original: disabled = nothing
    var act = e.getAttribute("mx-act"), val = e.getAttribute("mx-value");
    bound.ctx.act(f.dlg, f.it.name, act, val === null ? undefined : val);
  });


  // ------------------------------------------------------------------ Slider value input (theme switch)
  // With  .w-slider { --slider-input: value; }  (mxbui-original and themes based on it) the text that shows a
  // slider's value ("50%", "1.0x", "90") can be clicked and typed into. Two-way: moving the slider updates the text
  // (the game reports it), typing a number moves the slider.
  // The game only knows slider steps (0..count); which number a step shows is learned from the game's own texts:
  // start data web/sliders.js (recordings) + every value seen while running (localStorage). Missing data -> one probe
  // step, then the slider is set; up to 6 corrections for non-linear scales.
  // Template attributes on the slider placeholder: value-text="ID_..." (which text shows the value), value-input="off".
  var SV = { learned: null, open: null, pending: {} };
  var SV_STORE = "mxbui-slider-values";
  function svNum(t) { var m = /-?\d+(?:[.,]\d+)?/.exec(t || ""); return m ? parseFloat(m[0].replace(",", ".")) : null; }
  function svKey(dlg, it) { return (dlg.name || "").toLowerCase() + "|" + it.name.toLowerCase(); }
  function svData(key) {
    if (!SV.learned) { try { SV.learned = JSON.parse(localStorage.getItem(SV_STORE)) || {}; } catch (e) { SV.learned = {}; } }
    var e = SV.learned[key];
    if (!e) {
      var d = (window.MXB_SLIDER_MAP || {})[key] || {};
      e = SV.learned[key] = { label: d.label || "", points: {} };
      (d.points || []).forEach(function (p) { e.points[p[0]] = p[1]; });
    }
    return e;
  }
  var svSaveT = null;
  function svSave() { if (/[?&]editor/.test(location.search)) return;   // editor test mode: simulated values are not learned
    clearTimeout(svSaveT); svSaveT = setTimeout(function () { try { localStorage.setItem(SV_STORE, JSON.stringify(SV.learned)); } catch (e) { /* ignore */ } }, 1000); }
  // value text item of a slider: template attribute, learned/start data, <name>_label naming, then position
  function svPair(dlg, it, host) {
    var items = dlg.items, by = {};
    items.forEach(function (i) { if (i.type === T.TEXT) by[i.name.toLowerCase()] = i; });
    var want = host && host.getAttribute("value-text");
    if (want) return by[want.toLowerCase()] || null;
    var known = svData(svKey(dlg, it)).label;
    if (known && by[known.toLowerCase()]) return by[known.toLowerCase()];
    var n = it.name.toLowerCase(), b = n.replace(/scale$/, "");
    var c = by[n + "_label"] || by[n + "label"] || by[b + "_label"] || by[b + "label"];
    if (c) return c;
    if (!it.rect) return null;
    var best = null;
    items.forEach(function (t) {
      if (t.type !== T.TEXT || t.hidden || !t.rect || svNum(t.text) === null || /:\s*$/.test(t.text || "")) return;
      var dy = it.rect[2] - t.rect[3], same = Math.min(it.rect[3], t.rect[3]) - Math.max(it.rect[2], t.rect[2]) > 0;
      if (!(same || (dy >= 0 && dy < 0.04 && t.rect[1] > it.rect[0] - 0.05 && t.rect[0] < it.rect[1]))) return;
      if (!best || Math.abs(dy) < best.d) best = { d: Math.abs(dy), t: t };
    });
    return best && best.t;
  }
  function svPoints(key) {
    var p = svData(key).points;
    return Object.keys(p).map(function (k) { return [+k, p[k]]; }).sort(function (a, b) { return a[0] - b[0]; });
  }
  // number -> slider step (piecewise linear over the known points); null = not enough data
  function svSolve(key, count, target) {
    var pts = svPoints(key);
    for (var i = 0; i < pts.length; i++) if (pts[i][1] === target) return pts[i][0];
    var dist = pts.filter(function (p, k) { return k === 0 || p[1] !== pts[k - 1][1]; });
    if (dist.length < 2) return null;
    var a = null, b = null;
    for (i = 0; i < dist.length - 1; i++) {
      var lo = Math.min(dist[i][1], dist[i + 1][1]), hi = Math.max(dist[i][1], dist[i + 1][1]);
      if (target >= lo && target <= hi) { a = dist[i]; b = dist[i + 1]; break; }
    }
    if (!a) {   // outside: extend the closest end
      var first = dist[0], last = dist[dist.length - 1], up = (last[1] - first[1]) * (target - first[1]) > 0;
      if (up) { a = dist[dist.length - 2]; b = last; } else { a = first; b = dist[1]; }
    }
    var v = a[0] + (target - a[1]) * (b[0] - a[0]) / (b[1] - a[1]);
    return Math.max(0, Math.min(count, Math.round(v)));
  }
  // number shown for a step (for the editor's test mode, which has no game): same interpolation the other way round
  function svTextFor(key, text, v) {
    var pts = svPoints(key);
    if (!pts.length) return text;
    var n;
    var ex = pts.filter(function (p) { return p[0] === v; })[0];
    if (ex) n = ex[1];
    else if (pts.length === 1) { var p0 = pts[0]; n = p0[0] ? p0[1] * v / p0[0] : v; }
    else {
      var a = pts[0], b = pts[pts.length - 1];
      for (var i = 0; i < pts.length - 1; i++) if (v >= pts[i][0] && v <= pts[i + 1][0]) { a = pts[i]; b = pts[i + 1]; break; }
      n = a[1] + (v - a[0]) * (b[1] - a[1]) / ((b[0] - a[0]) || 1);
    }
    var m = /-?\d+(?:[.,](\d+))?/.exec(text || "");
    if (!m) return String(Math.round(n));
    var dec = m[1] ? m[1].length : 0;
    return text.replace(m[0], n.toFixed(dec).replace(".", m[0].indexOf(",") >= 0 ? "," : "."));
  }
  function svSet(o, v) { o.ctx.act(o.dlg, o.it.name, "set", v); }
  // a typed value: solve, or probe one step to learn the scale; corrections follow in svUpdate when the game answers
  function svApply(o, target) {
    var key = svKey(o.dlg, o.it), cur = Math.round(o.it.value || 0), v = svSolve(key, o.it.count, target);
    if (v === null) { var probe = cur < o.it.count ? cur + 1 : cur - 1; SV.pending[key] = { target: target, tries: 0, last: probe }; svSet(o, probe); return; }
    if (v === cur) { delete SV.pending[key]; return; }
    SV.pending[key] = { target: target, tries: 0, last: v }; svSet(o, v);
  }
  // "75%" -> ["", "75", "%"]; "0.00 sec" -> ["", "0.00", " sec"]: only the number is typed, prefix/unit stay fixed
  function svParts(t) { var m = /^(.*?)(-?\d+(?:[.,]\d+)?)(.*)$/.exec(t || ""); return m ? [m[1], m[2], m[3]] : ["", t || "", ""]; }
  function svOpen(o) {
    if (SV.open) SV.open.close(false);
    var el = o.textEl, box = document.createElement("span"), pre = document.createElement("span"), inp = document.createElement("input"), unit = document.createElement("span");
    box.className = "value-edit"; pre.className = "pre"; unit.className = "unit";
    inp.type = "text"; inp.spellcheck = false; inp.inputMode = "decimal"; inp.autocomplete = "off";
    var parts = svParts(o.text.text);
    pre.textContent = parts[0]; inp.value = parts[1]; unit.textContent = parts[2];
    function fit() { inp.style.width = Math.max(1, inp.value.length) + 0.6 + "ch"; }   // the field grows with the number, the unit sticks to it
    inp.addEventListener("input", function () {   // numbers only
      var v = inp.value.replace(/[^0-9.,-]/g, "").replace(/(?!^)-/g, "");
      if (v !== inp.value) inp.value = v;
      fit();
    });
    fit();
    if (parts[0]) box.appendChild(pre);
    box.appendChild(inp); if (parts[2]) box.appendChild(unit);
    el.appendChild(box); el.classList.add("editing");
    var done = false;
    var api = SV.open = { el: el, o: o, inp: inp, close: function (commit) {
      if (done) return; done = true;
      var n = svNum(inp.value);
      box.remove(); el.classList.remove("editing"); SV.open = null; o.ctx.kbd(false); window.MXB_FIELD_CLOSED = Date.now();
      if (commit && n !== null && n !== svNum(api.o.text.text)) svApply(api.o, n);
    } };
    inp.addEventListener("keydown", function (e) {
      e.stopPropagation();
      if (e.key === "Enter") { e.preventDefault(); api.close(true); }
      else if (e.key === "Escape") { e.preventDefault(); api.close(false); }
      else if (e.key === "ArrowUp" || e.key === "ArrowDown") {   // one slider step, field stays open
        e.preventDefault(); var cur = api.o, base = api.target !== undefined ? api.target : Math.round(cur.it.value || 0);   // latest game state, not the one from opening
        var v = Math.max(0, Math.min(cur.it.count, base + (e.key === "ArrowUp" ? 1 : -1))); api.target = v; svSet(cur, v); api.stepped = true;
      }
    });
    inp.addEventListener("blur", function () { api.close(true); });
    box.addEventListener("mousedown", function (e) { e.stopPropagation(); if (e.target !== inp) { e.preventDefault(); inp.focus(); } });
    o.ctx.kbd(true);
    inp.focus(); inp.select();
  }
  function svUpdate(list, ctx) {
    var seen = {};
    // the theme switch of every slider is read first, in one go (read between the class changes below, each read cost a style pass)
    var css = new Map();
    list.forEach(function (dlg) {
      var D = dialogs[dlg.h]; if (!D) return;
      dlg.items.forEach(function (it, idx) {
        if (it.type !== T.SLIDER || it.hidden || !it.count) return;
        var el = D.items[it.name + "#" + idx]; if (el) css.set(el, getComputedStyle(el).getPropertyValue("--slider-input").trim() === "value");
      });
    });
    list.forEach(function (dlg) {
      var D = dialogs[dlg.h]; if (!D) return;
      dlg.items.forEach(function (it, idx) {
        if (it.type !== T.SLIDER || it.hidden || !it.count) return;
        var el = D.items[it.name + "#" + idx]; if (!el) return;
        var host = el._host, on = css.get(el) && !(host && host.getAttribute("value-input") === "off");
        var txt = svPair(dlg, it, host); if (!txt) return;
        var tIdx = dlg.items.indexOf(txt), tEl = D.items[txt.name + "#" + tIdx], key = svKey(dlg, it), n = svNum(txt.text);
        var data = svData(key);
        if (!el._drag && n !== null && it.value !== undefined && data.points[Math.round(it.value)] !== n) { data.points[Math.round(it.value)] = n; data.label = txt.name; svSave(); }
        if (!tEl) return;
        var o = { dlg: dlg, it: it, ctx: ctx, text: txt, textEl: tEl };
        seen[tEl.dataset.item + "|" + dlg.h] = true;
        tEl.classList.toggle("value-input", on && n !== null && !it.disabled && !it.readonly && !dlg.blocked);
        tEl._sv = on ? o : null;
        if (!tEl._svBound) {
          tEl._svBound = true;
          tEl.addEventListener("mousedown", function (e) { if (e.button === 0 && tEl._sv && tEl.classList.contains("value-input") && !tEl.classList.contains("editing")) { e.preventDefault(); e.stopPropagation(); svOpen(tEl._sv); } });
        }
        if (SV.open && SV.open.el === tEl) { SV.open.o = o; if (SV.open.target === Math.round(it.value)) SV.open.target = undefined; if (SV.open.stepped) { var sp = svParts(txt.text); SV.open.inp.value = sp[1]; SV.open.inp.style.width = Math.max(1, sp[1].length) + 0.6 + "ch"; SV.open.inp.select(); SV.open.stepped = false; } }
        // a typed value is still on its way: correct with the new knowledge (non-linear scales, probe step)
        var p = SV.pending[key];
        if (p && !el._drag && Math.round(it.value) === p.last) {
          if (n === p.target || p.tries >= 6) { delete SV.pending[key]; return; }
          p.tries++;
          var v = svSolve(key, it.count, p.target);
          if (v === null || v === p.last) { delete SV.pending[key]; return; }
          p.last = v; svSet(o, v);
        }
      });
    });
  }

  window.MXBGeneric = {

    TYPE: T,
    TYPES: W,
    util: { place: place, argb: argb, spriteVar: spriteVar, setSprites: setSprites, label: label },
    // the open dropdown list (keyboard / gamepad / Esc), null if none; lists of fields that are gone are closed
    openPull: function () { closeStale(); return openPulls.length ? pullApi(openPulls[openPulls.length - 1]) : null; },
    closeStalePulls: function () { closeStale(); },
    themeChain: themeChain,
    // editor: drop cached templates and rendered dialogs, render again (template overrides / assets changed)
    reloadTemplates: function () {
      templates = {};
      Object.keys(dialogs).forEach(function (h) { dialogs[h].root.remove(); delete dialogs[h]; });
      rerender();
    },   // Promise: [theme, ..., "original"]
    render: function (list, container, ctx) {
      lastRender = [list, container, ctx];
      stageSize = null;   // (read again once per render - the editor changes the stage frame by classes)
      schemeCache = null; schemeStamp++; flowCache = null;   // theme may have changed (editor)
      bound.list = list; bound.ctx = ctx;
      Object.keys(dialogs).forEach(function (h) { dialogs[h].seen = false; });
      loading = 0; spriteWait = false; freshRoots = [];
      list.forEach(function (dlg, i) { if (renderDialog(dlg, container, ctx, 10 + i) === false) loading++; });
      // a dialog that just appeared and needs a picture still being decoded: it stays invisible and the previous page stays, until
      // the picture is there (then a render shows both at once) - like a template that is still loading
      var holdNew = spriteWait && (freshRoots.length > 0 || !!container.querySelector(".g-dlg[data-held]"));
      if (holdNew) { freshRoots.forEach(function (r) { r.style.visibility = "hidden"; r.dataset.held = "1"; }); loading++; }
      else Object.keys(dialogs).forEach(function (h) { var r = dialogs[h].root; if (r.dataset.held) { r.style.visibility = ""; delete r.dataset.held; } });
      // surfaces the game draws below the HTML layer (e.g. track map in Track Info) are also cut out in all
      // lower dialogs - otherwise the page below covers what the upper dialog wants to show
      var above = [];
      for (var i = list.length - 1; i >= 0; i--) {
        var D = dialogs[list[i].h];
        if (D && D.seen) holes(D.root, [0, 1, 0, 1], above.slice());
        list[i].items.forEach(function (it) { if (it.native && !it.hidden && it.rect) above.push(it.rect); });
      }
      // a dialog whose template is still loading: keep the previous page until it can be drawn (no empty frame)
      if (!loading) Object.keys(dialogs).forEach(function (h) { if (!dialogs[h].seen) { dialogs[h].root.remove(); delete dialogs[h]; } });
      bindCustom(container);   // custom elements with mx-act / mx-text
      svUpdate(list, ctx);     // slider value input (theme switch --slider-input: value)
    },
    busy: function () { return loading > 0 || spritePending > 0; },   // a template is still loading: the page is not complete yet
    // load dialog templates ahead of time (own pages: their layout areas are then known before the first picture)
    prefetch: function (names) { (names || []).forEach(function (n) { template(n); }); },
    centerModals: centerModals,   // (app.js after every render: popups / modals in the middle of the window)
    // position of a placeholder straight from the template text (before the dialog is on the page): {x,y,w,h} or null
    templateRect: function (dlgName, item) {
      var t = templates[String(dlgName).toLowerCase()];
      if (!t || t.state !== "ok" || !t.html) return null;
      var re = new RegExp('<[^>]*\\bitem="' + String(item).replace(/[^\w]/g, "") + '"[^>]*>', "i"), m = re.exec(t.html);
      var st = m && /style="([^"]*)"/.exec(m[0]); if (!st) return null;
      var g = function (k) { var v = new RegExp("--" + k + ":\\s*(-?[\\d.]+)").exec(st[1]); return v ? parseFloat(v[1]) : NaN; };
      var r = { x: g("x"), y: g("y"), w: g("w"), h: g("h") };
      return isNaN(r.x) || isNaN(r.y) || isNaN(r.w) || isNaN(r.h) ? null : r;
    },
    // editor test mode (no game): the text the game would show for slider step v -> written into the state
    sliderValueText: function (dlg, it, v) {
      var txt = svPair(dlg, it, null); if (!txt) return null;
      txt.text = svTextFor(svKey(dlg, it), txt.text, v); return txt;
    }
  };
})();
