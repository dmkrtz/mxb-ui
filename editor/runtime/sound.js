/* MXB-UI - menu sounds: the game's own UI samples (ui.pkz) for the HTML menus, like in the original:
 *   button: mouse over -> ui_button_over.wav, click -> ui_button_click.wav (sample1 / sample2 in the .mnu files)
 *   tab -> ui_tab.wav, checkbox -> ui_checkbox.wav, radio -> ui_button_radiobox.wav,
 *   dropdown (pick / arrow step / open) -> ui_pullswitch.wav, slider (value change) -> ui_slider.wav
 * The page only names the sample; the plugin lets the game play it ("sound\t<name>") with the game's UI volume - the
 * samples are never extracted (ui.pkz keeps them encrypted). Theme switch on :root: --ui-sounds: off mutes the menus,
 * --ui-sounds: modern plays MXB-UI's own short, soft sounds instead (original-mxbui, dark): WAV files web/sounds/mxbui_<kind>.wav
 * (tools/make_sounds.js), played by the GAME as well, like its own samples - every sound goes through the game's sound output
 * and follows Settings > Sound > UI (owner 2026-12-08). Without the game (UI editor) the page plays the files itself.
 *   MXBSound.init(send); MXBSound.play(name); MXBSound.forAction(item, action); MXBSound.hover(el)
 */
(function (root) {
  "use strict";
  var T = { BUTTON: 1, TAB: 2, SPIN: 3, SLIDER: 4, CHECKBOX: 5, RADIO: 6, PULL: 9 };
  var send = null, last = {}, modeCache = null, modeAt = 0;
  function mode() {   // theme switch ("" = the game's samples, "off", "modern"), read at most every 2 s
    var now = Date.now();
    if (modeCache === null || now - modeAt > 2000) {
      modeAt = now;
      modeCache = typeof getComputedStyle === "function" ? getComputedStyle(document.documentElement).getPropertyValue("--ui-sounds").trim() : "";
    }
    return modeCache;
  }
  function off() { return mode() === "off"; }
  // ---- "modern": MXB-UI's own samples (the plugin loads them into the game's sample table in memory and lets the game play them)
  var MODERN = { "ui_button_over.wav": "hover", "ui_button_click.wav": "click", "ui_tab.wav": "tab", "ui_checkbox.wav": "click",
                 "ui_button_radiobox.wav": "click", "ui_pullswitch.wav": "open", "ui_slider.wav": "tick" };
  // Route of MXB-UI's own sounds (owner 2026-12-08), chosen in Settings > Menus: "game" (default) - the game plays them like
  // its own samples (same audio output as the game: per-app routing like SteelSeries Sonar keeps them on the game's channel);
  // "page" - fallback: the page plays the files itself (WebView: a separate app for the audio mixer). The game's own samples
  // always go through the game.
  var KEY = "mxbui.soundRoute", audio = {};
  function route() { try { return localStorage.getItem(KEY) === "page" ? "page" : "game"; } catch (e) { return "game"; } }
  function setRoute(v) { try { localStorage.setItem(KEY, v === "page" ? "page" : "game"); } catch (e) {} }
  function playFile(name) {
    if (typeof Audio !== "function") return;
    // volume 0.1: the files are as loud as the game's own samples and the game plays them at ~0.1 (its UI volume, measured
    // 2026-12-08) - the page does not know the game's setting, so the fallback uses that level
    try { var a = audio[name] || (audio[name] = new Audio("sounds/" + name)); a.volume = 0.1; a.currentTime = 0; a.play().catch(function () {}); } catch (e) { /* no audio */ }
  }
  function play(name) {
    var m = mode();
    if (!name || m === "off") return;
    if (m === "modern") name = "mxbui_" + (MODERN[name] || "click") + ".wav";
    var now = Date.now();
    if (last[name] && now - last[name] < 35) return;   // the same sound twice within a frame or two: once
    last[name] = now;
    if (m === "modern" && (!send || route() === "page")) { playFile(name); return; }   // (UI editor: no game - always the file)
    if (send) send("sound\t" + name);
  }
  // sound of an action on an element, like the game: clicks, picks, value changes
  function forAction(it, action) {
    if (!it) return;
    switch (it.type) {
      case T.BUTTON: if (action === "click") play("ui_button_click.wav"); break;
      case T.TAB: if (action === "click" || action === "select") play("ui_tab.wav"); break;   // (the tab widget reports "select")
      case T.CHECKBOX: if (action === "click" || action === "set" || action === "toggle") play("ui_checkbox.wav"); break;
      case T.RADIO: if (action === "click" || action === "set" || action === "select") play("ui_button_radiobox.wav"); break;
      case T.PULL: if (action === "pick" || action === "step" || action === "open") play("ui_pullswitch.wav"); break;
      case T.SLIDER: if (action === "set" || action === "step") play("ui_slider.wav"); break;
    }
  }
  // mouse over / gamepad focus on a button: the hover sound (only buttons have one in the game)
  function hover(el) {
    if (!el || !el.classList || !el.classList.contains("w-button") || el.disabled || el.classList.contains("off")) return;
    play("ui_button_over.wav");
  }
  root.MXBSound = { init: function (fn) { send = fn; }, play: play, forAction: forAction, hover: hover, mode: mode, route: route, setRoute: setRoute };
  if (typeof module !== "undefined") module.exports = root.MXBSound;
})(typeof window !== "undefined" ? window : globalThis);
