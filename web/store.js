/* MXB-UI - the player's settings in a file (first script of the page).
 *
 * What the interface remembers (favourites, server history and filters, language, on-screen keyboard, button icons,
 * display ratio, sound route, table sorting, UI scale ...) is kept in the page's localStorage by the modules. This file
 * mirrors those keys into  <save path>\mxb-ui\store\ui-settings.js  (normally Documents\PiBoSo\MX Bikes\mxb-ui\store\):
 *   - it survives a deleted WebView profile / a reinstall and can be copied to another PC (a backup)
 *   - the file is read BEFORE the other scripts (index.html loads it from the virtual host mxbuser.example), so the modules,
 *     which read localStorage while they load, already see the stored values - no module needed a change
 *   - once the file exists it is the master: a key that is not in it is removed from localStorage (a reset stays a reset);
 *     without a file (first start with this version) the current localStorage is written into it (nothing is lost)
 * Only the keys in KEEP are mirrored; caches (seen sprites, learned slider values, window positions, the game's screen
 * ratio) stay in localStorage only. Writing: every change of such a key is sent to the plugin ("store\t<json>", at most
 * once per second); the plugin writes the file atomically. Without the plugin (editor, browser) nothing happens.
 * File format: "window.__MXB_USER={...};" - one JSON object, key -> the stored string. Editable by hand while the game is closed.
 */
(function (root) {
  "use strict";
  var KEEP = /^mxbui\.(favorites|lang|osk\.|pad\.icons|ratio|sb\.|soundRoute|sort\.|ui\.|theme\.opt\.)/;
  var ls, nativeSet, nativeRemove;
  try { ls = root.localStorage; nativeSet = Storage.prototype.setItem; nativeRemove = Storage.prototype.removeItem; } catch (e) { return; }
  var user = root.__MXB_USER, hasFile = !!user && typeof user === "object";
  function keys() { var a = []; try { for (var i = 0; i < ls.length; i++) { var k = ls.key(i); if (KEEP.test(k)) a.push(k); } } catch (e) {} return a; }
  // 1. the file is the master
  if (hasFile) {
    try {
      Object.keys(user).forEach(function (k) { if (KEEP.test(k) && typeof user[k] === "string") nativeSet.call(ls, k, user[k]); });
      keys().forEach(function (k) { if (!Object.prototype.hasOwnProperty.call(user, k)) nativeRemove.call(ls, k); });
    } catch (e) { /* storage not available */ }
  }
  // 2. write-through (debounced)
  var timer = 0, last = "";
  function snapshot() { var o = {}; keys().sort().forEach(function (k) { o[k] = ls.getItem(k); }); return JSON.stringify(o); }
  function flush() {
    timer = 0;
    var s = snapshot();
    if (s === last) return;
    last = s;
    try { if (root.chrome && root.chrome.webview) root.chrome.webview.postMessage("store\t" + s); } catch (e) { /* no plugin */ }
  }
  function later() { if (!timer) timer = setTimeout(flush, 1000); }
  if (root.chrome && root.chrome.webview) {
    last = hasFile ? snapshot() : "";   // (a file that matches: nothing to write; no file: the first snapshot is written = the migration)
    Storage.prototype.setItem = function (k, v) { nativeSet.call(this, k, v); if (this === ls && KEEP.test(String(k))) later(); };
    Storage.prototype.removeItem = function (k) { nativeRemove.call(this, k); if (this === ls && KEEP.test(String(k))) later(); };
    Storage.prototype.clear = (function (orig) { return function () { orig.call(this); if (this === ls) later(); }; })(Storage.prototype.clear);
    if (!hasFile) later();
    root.addEventListener("pagehide", function () { if (timer) { clearTimeout(timer); flush(); } });
  }
  root.MXBStore = { keys: keys, flush: flush, hasFile: hasFile };
})(window);
