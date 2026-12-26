/* MXB-UI - table module: the one standard look of the plugin's own tables (Plugins page, theme list ...),
 * taken from the game's own tables (server browser, profiles ...): text dark grey, selected row red, row under the
 * mouse black, light background, grey header. Every own table uses it and can still change single values:
 *   MXBTable.style({ c2: 0xFF000000 })  -> the standard colours with this table's own values (ABGR like the game)
 * Like for the game's tables, the theme decides how it finally looks: --list-* on .w-list (global) or on one table
 * (.w-list[data-item="..."], themes/README.md "Tables").
 */
(function (root) {
  "use strict";
  var STANDARD = {
    c1: 0xFF505050,     // row text
    c2: 0xFF283CF0,     // selected row (red, like the server browser)
    c3: 0xFF000000,     // row under the mouse
    back: 0xFFDCDCDC,   // row background
    hc1: 0xFF000000, hc2: 0xFF505050, hc3: 0xFF000000, hback: 0xFFB4B4B4,   // header: text, hover, pressed, background
    hs: { fs: 0.02, align: 0, px: 0.00125, py: 0.00556, font: "main.fnt" }
  };
  function style(own) { return Object.assign({}, STANDARD, own || {}); }
  root.MXBTable = { STANDARD: STANDARD, style: style };
  if (typeof module !== "undefined") module.exports = root.MXBTable;
})(typeof window !== "undefined" ? window : globalThis);
