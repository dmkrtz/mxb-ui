/* Localization for MXB-UI.
 *
 * Sources (in this order):
 *   1. lang/<language>.json  own texts of MXB-UI (new elements that do not exist in the game)
 *   2. game texts            the language file loaded by the game (ui\<language>.str or ui.pkz) - comes live from the plugin,
 *                            switches automatically with the language set in the game
 *   3. lang/english.json     own texts, English default
 *   4. the ID itself
 * Usage:      in HTML <span data-str="settings"></span>, <input data-str-placeholder="htmlui.search">
 *             in JS   MXB.t("settings")  or MXB.t("htmlui.toggle", "fallback text")
 * IDs are case-insensitive (like in the game).
 */
(function () {
  "use strict";
  var game = {}, custom = {}, fallback = {}, lang = "english", langs = [], listeners = [], loaded = "";

  function loadCustom(name) {
    if (!window.fetch) return Promise.resolve({});
    return fetch("lang/" + name + ".json").then(function (r) { return r.ok ? r.json() : {}; }).catch(function () { return {}; })
      .then(function (m) { var o = {}; Object.keys(m).forEach(function (k) { o[k.toLowerCase()] = m[k]; }); return o; });
  }
  loadCustom("english").then(function (m) { fallback = m; changed(); });

  function t(id, def) {
    if (!id) return def || "";
    var k = String(id).toLowerCase();
    if (custom[k] !== undefined) return custom[k];
    if (game[k] !== undefined) return game[k];
    if (fallback[k] !== undefined) return fallback[k];
    return def !== undefined ? def : id;
  }
  function has(id) { var k = String(id || "").toLowerCase(); return custom[k] !== undefined || game[k] !== undefined || fallback[k] !== undefined; }

  function apply(root) {
    (root || document).querySelectorAll("[data-str]").forEach(function (el) { el.textContent = t(el.getAttribute("data-str"), el.textContent); });
    (root || document).querySelectorAll("[data-str-placeholder]").forEach(function (el) { el.placeholder = t(el.getAttribute("data-str-placeholder")); });
    (root || document).querySelectorAll("[data-str-title]").forEach(function (el) { el.title = t(el.getAttribute("data-str-title")); });
  }
  function changed() { apply(); listeners.forEach(function (cb) { cb(); }); }

  window.MXB = window.MXB || {};
  window.MXB.t = t;
  window.MXB.hasStr = has;
  window.MXB.applyStrings = apply;
  window.MXB.onStrings = function (cb) { listeners.push(cb); };
  window.MXB.lang = function () { return lang; };
  window.MXB.langs = function () { return langs.slice(); };
  // From the plugin: {type:"strings", lang, langs, map}
  window.MXB.setGameStrings = function (msg) {
    game = msg.map || {};
    langs = msg.langs || [];
    var newLang = (msg.lang || "english").toLowerCase();
    var reload = newLang !== loaded;   // own texts of this language not loaded yet (english has none: loaded once)
    lang = newLang;
    document.documentElement.lang = lang;
    if (reload) { loaded = newLang; loadCustom(newLang).then(function (m) { if (lang !== newLang) return; custom = newLang === "english" ? {} : m; changed(); }); }
    else changed();
  };
  // Preview without the game: game texts from the installation (img/strings-<language>.json)
  window.MXB.loadStaticGameStrings = function (name) {
    if (!window.fetch || (window.MXB_ASSETS && window.MXB_ASSETS.placeholder)) return;   // editor without ui.pkz: nothing to load
    fetch("img/strings-" + name + ".json").then(function (r) { return r.json(); })
      .then(function (m) { window.MXB.setGameStrings({ lang: name, langs: [name], map: m }); }).catch(function () {});
  };
})();
