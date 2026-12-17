/* Localization for MXB-UI.
 *
 * Two kinds of text:
 *   - the GAME's texts (game dialogs, IDs like "settings"): the language file the game loaded (ui\<language>.str or ui.pkz),
 *     sent live by the plugin - nothing to translate here, MXB.t(id) reads them.
 *   - MXB-UI's OWN texts (its pages, popups, the welcome dialog, the settings pages of MXB-UI and of plugins that use its
 *     settings window): written in English in the code; MXB.tr(text) gives them in the interface language. The English
 *     text itself is the key (lang/<code>.json: { "English text": "translation" }), so a text made in C++ or by another
 *     plugin is translated the same way. A key with {0}, {1} ... is a template: "MXB-UI {0} installed" matches
 *     "MXB-UI 1.0.46 installed"; the parts in braces are translated themselves when they are known texts ("On" -> "An").
 *     Own dialogs (dlg.own, or items marked own) are translated when they are drawn (MXB.localizeDialog, widgets.js).
 *
 * The interface language (MXB.uiLang()): the player's choice (Settings > Interface > Language, kept in localStorage
 * "mxbui.lang"), else "auto":
 *   1. the game's language file (Profile > Language) - by its name (deutsch, German, de, de-DE, francais, ...) or, for any
 *      other name, by what it calls "settings" (a modded language file "my_language.str" is recognised by its words). The
 *      game in English = English; a language without a pack = English;
 *   2. only a language file that cannot be recognised at all: the Windows display language (from the plugin);
 *   3. English.
 * lang/index.json lists the languages there are packs for (tools/i18n.js builds it).
 * Old id texts ("htmlui.*") still work through MXB.t: own pack, then the game, then English.
 */
(function () {
  "use strict";
  // code -> names a language file may have (lower case, letters only) and the game's word for "settings" in it
  var LANGS = {
    en: { n: "English", a: ["english", "en", "eng", "enus", "engb"], s: ["settings"] },
    de: { n: "Deutsch", a: ["deutsch", "german", "de", "dede", "deat", "dech", "ger", "deu"], s: ["einstellungen"] },
    fr: { n: "Français", a: ["francais", "français", "french", "fr", "frfr", "frbe", "frch", "fra"], s: ["paramètres", "parametres", "options", "réglages", "reglages"] },
    es: { n: "Español", a: ["espanol", "español", "spanish", "es", "eses", "esmx", "spa", "castellano"], s: ["configuración", "configuracion", "ajustes", "opciones"] },
    it: { n: "Italiano", a: ["italiano", "italian", "it", "itit", "ita"], s: ["impostazioni", "opzioni"] },
    pt: { n: "Português", a: ["portugues", "português", "portuguese", "pt", "ptpt", "ptbr", "brazilian", "brasileiro", "por"], s: ["configurações", "configuracoes", "definições", "definicoes", "opções", "opcoes"] },
    nl: { n: "Nederlands", a: ["nederlands", "dutch", "nl", "nlnl", "nlbe", "vlaams", "nld"], s: ["instellingen", "opties"] },
    pl: { n: "Polski", a: ["polski", "polish", "pl", "plpl", "pol"], s: ["ustawienia", "opcje"] },
    cs: { n: "Čeština", a: ["cestina", "čeština", "czech", "cs", "cz", "cscz", "ces"], s: ["nastavení", "nastaveni"] },
    sk: { n: "Slovenčina", a: ["slovencina", "slovenčina", "slovak", "sk", "sksk", "slk"], s: ["nastavenia"] },
    sl: { n: "Slovenščina", a: ["slovenscina", "slovenščina", "slovenian", "slovene", "sl", "slsi", "slv"], s: ["nastavitve"] },
    hr: { n: "Hrvatski", a: ["hrvatski", "croatian", "hr", "hrhr", "hrv"], s: ["postavke"] },
    sr: { n: "Srpski", a: ["srpski", "serbian", "sr", "srrs", "srp"], s: ["podešavanja", "podesavanja", "подешавања"] },
    hu: { n: "Magyar", a: ["magyar", "hungarian", "hu", "huhu", "hun"], s: ["beállítások", "beallitasok"] },
    ro: { n: "Română", a: ["romana", "română", "romanian", "ro", "roro", "ron", "rum"], s: ["setări", "setari", "opțiuni", "optiuni"] },
    bg: { n: "Български", a: ["български", "bulgarski", "bulgarian", "bg", "bgbg", "bul"], s: ["настройки"] },
    el: { n: "Ελληνικά", a: ["ελληνικά", "ellinika", "greek", "el", "elgr", "gr", "ell"], s: ["ρυθμίσεις"] },
    ru: { n: "Русский", a: ["русский", "russkiy", "russian", "ru", "ruru", "rus"], s: ["настройки"] },
    uk: { n: "Українська", a: ["українська", "ukrainska", "ukrainian", "uk", "ua", "ukua", "ukr"], s: ["налаштування"] },
    tr: { n: "Türkçe", a: ["turkce", "türkçe", "turkish", "tr", "trtr", "tur"], s: ["ayarlar"] },
    sv: { n: "Svenska", a: ["svenska", "swedish", "sv", "svse", "swe"], s: ["inställningar", "installningar"] },
    da: { n: "Dansk", a: ["dansk", "danish", "da", "dadk", "dan"], s: ["indstillinger"] },
    no: { n: "Norsk", a: ["norsk", "norwegian", "no", "nb", "nn", "nbno", "nor", "bokmal", "bokmål"], s: ["innstillinger"] },
    fi: { n: "Suomi", a: ["suomi", "finnish", "fi", "fifi", "fin"], s: ["asetukset"] },
    et: { n: "Eesti", a: ["eesti", "estonian", "et", "etee", "est"], s: ["seaded"] },
    lv: { n: "Latviešu", a: ["latviesu", "latviešu", "latvian", "lv", "lvlv", "lav"], s: ["iestatījumi", "iestatijumi"] },
    lt: { n: "Lietuvių", a: ["lietuviu", "lietuvių", "lithuanian", "lt", "ltlt", "lit"], s: ["nustatymai"] }
  };
  // ("settings" is the same word in more than one language: Bulgarian and Russian - the language file's name decides then)
  var game = {}, gameLang = "english", langs = [], sysLang = "", listeners = [];
  var available = null;   // codes with a pack (lang/index.json) - null until loaded
  var ui = "en", pack = {}, packIds = {}, templates = [], fallbackIds = {}, cache = new Map();

  function fetchJson(url) {
    if (!window.fetch) return Promise.resolve(null);
    return fetch(url).then(function (r) { return r.ok ? r.json() : null; }).catch(function () { return null; });
  }
  function norm(s) { return String(s || "").toLowerCase().replace(/[\s_\-.()\[\]0-9]+/g, ""); }
  // the language of the game's language file: by its name, else by its word for "settings"
  function codeOfGame(name, map) {
    var n = norm(name);
    var best = null;
    Object.keys(LANGS).forEach(function (c) {
      LANGS[c].a.forEach(function (al) { if (!best && (n === al || (al.length >= 4 && n.indexOf(al) === 0))) best = c; });
    });
    if (best) return best;
    var w = String((map && (map.settings || map.id_settings)) || "").toLowerCase().trim();
    if (w) Object.keys(LANGS).forEach(function (c) { if (!best && LANGS[c].s.indexOf(w) >= 0) best = c; });
    return best;
  }
  function has(code) { return code === "en" || (available ? available.indexOf(code) >= 0 : false); }
  function choice() { try { return localStorage.getItem("mxbui.lang") || "auto"; } catch (e) { return "auto"; } }
  function resolve() {
    var c = choice();
    if (c !== "auto" && has(c)) return c;
    // Auto = the game's language (Profile > Language): English when the game is in English; a language without a pack: English.
    // Only a language file that cannot be recognised at all (neither by its name nor by its words) leaves it to Windows
    var g = codeOfGame(gameLang, game);
    if (g) return has(g) ? g : "en";
    var s = String(sysLang || "").toLowerCase().split(/[-_]/)[0];
    if (s === "nb" || s === "nn") s = "no";
    if (s && has(s)) return s;
    return "en";
  }
  function escRe(s) { return s.replace(/[.*+?^${}()|[\]\\]/g, "\\$&"); }
  // Texts of other plugins: every plugin translates its own texts - language files in its data folder (lang\<code>.json), or
  // "lang": { "de": { "English": "Deutsch" } } in its settings description (documentation: Plugins, "Translations"; plugins.js hands
  // both over, per language). They fill what MXB-UI's own pack does not have - a text both know keeps MXB-UI's translation, so one
  // word reads the same everywhere. Only for the languages MXB-UI has a pack for (the interface language is one of those).
  var basePack = {}, pluginTexts = {}, pluginSig = {};
  function addTexts(id, maps) {
    if (!id || !maps || typeof maps !== "object") return;
    var mine = pluginTexts[id] || (pluginTexts[id] = {}), ch = false;
    Object.keys(maps).forEach(function (code) {
      var m = maps[code]; if (!m || typeof m !== "object") return;
      var sig; try { sig = JSON.stringify(m); } catch (e) { return; }
      if (pluginSig[id + "/" + code] === sig) return;
      pluginSig[id + "/" + code] = sig; mine[code] = Object.assign({}, mine[code] || {}, m);
      if (code === ui) ch = true;
    });
    if (ch && ui !== "en") { setPack(ui, basePack); changed(); }
  }
  function setPack(code, m) {
    basePack = m || {};
    var all = {};
    Object.keys(pluginTexts).forEach(function (id) { var pm = pluginTexts[id] && pluginTexts[id][code]; if (pm && typeof pm === "object") Object.keys(pm).forEach(function (k) { if (!/^htmlui\./i.test(k)) all[k] = pm[k]; }); });
    Object.keys(basePack).forEach(function (k) { all[k] = basePack[k]; });
    m = all;
    ui = code; pack = {}; packIds = {}; templates = []; cache = new Map();
    Object.keys(m || {}).forEach(function (k) {
      var v = m[k];
      if (typeof v !== "string" || !v || k.charAt(0) === "_") return;
      if (/^htmlui\./i.test(k)) { packIds[k.toLowerCase()] = v; return; }
      pack[k] = v;
      if (k.indexOf("{0}") >= 0) {
        var parts = k.split(/\{(\d)\}/), re = "^", order = [];
        for (var i = 0; i < parts.length; i++) { if (i % 2) { re += "([\\s\\S]*?)"; order.push(+parts[i]); } else re += escRe(parts[i]); }
        templates.push({ re: new RegExp(re + "$"), order: order, out: v, len: k.length });
      }
    });
    templates.sort(function (a, b) { return b.len - a.len; });   // (the most specific first)
    document.documentElement.lang = code;
  }
  var loading = "";
  function update() {
    var want = resolve();
    if (want === ui && (want === "en" || Object.keys(pack).length)) { changed(); return; }
    if (want === "en") { setPack("en", {}); changed(); return; }
    if (loading === want) return;
    loading = want;
    fetchJson("lang/" + want + ".json").then(function (m) {
      if (loading !== want) return;
      loading = "";
      setPack(m ? want : "en", m || {});
      changed();
    });
  }

  // texts with no translation in the pack: once each into htmlui.log ("i18n: missing ...") - tools/i18n.js adds them
  // (tools/i18n/extra.json) - at most 150 a session; names, numbers and other values are not looked at
  var missed = new Set();
  function missing(text) {
    if (missed.size >= 150 || missed.has(text) || text.length > 200 || !/[A-Za-z]{3,}/.test(text) || /^[\d\s.,:%+\-]+$/.test(text)) return;
    missed.add(text);
    try { if (window.chrome && window.chrome.webview) window.chrome.webview.postMessage("log\ti18n: missing (" + ui + ") " + JSON.stringify(text)); } catch (e) {}
  }
  // an own text in the interface language (unknown texts stay as they are)
  function tr(text) {
    if (ui === "en" || typeof text !== "string" || !text) return text;
    var hit = cache.get(text);
    if (hit !== undefined) return hit;
    var out = pack[text];
    if (out === undefined) {
      out = text;
      var lead = /^\s*/.exec(text)[0], trail = /\s*$/.exec(text)[0], core = text.trim();
      var colon = /^(.*?)\s*:$/.exec(core);   // ("Rotate:" - a label the page puts a colon after: the text is "Rotate")
      if (core !== text && pack[core] !== undefined) out = lead + pack[core] + trail;
      else if (colon && pack[colon[1]] !== undefined) out = lead + pack[colon[1]] + ":" + trail;
      else for (var i = 0; i < templates.length; i++) {
        var m = templates[i].re.exec(text);
        if (!m) continue;
        var t = templates[i];
        out = t.out.replace(/\{(\d)\}/g, function (_, d) { var j = t.order.indexOf(+d); return j >= 0 ? tr(m[j + 1]) : ""; });
        break;
      }
    }
    if (out === text && pack[text] === undefined && pack[text.trim()] === undefined) missing(text);
    if (cache.size > 5000) cache.clear();
    cache.set(text, out);
    return out;
  }
  // a text with a context: the pack may hold "[page] Talking" next to "Talking" (the same English word, two meanings - the name of a
  // settings page and the status "is talking"); without such a key it is the plain text
  function trCtx(ctx, text) {
    if (ui === "en" || typeof text !== "string" || !text) return text;
    var k = "[" + ctx + "] " + text;
    return pack[k] !== undefined ? pack[k] : tr(text);
  }
  // own dialogs: every text an item shows - not what the player typed, not list cells (names, values)
  var T_EDIT = 7, T_LIST = 8;
  function localizeItem(it) {
    // (no "done" mark: a dialog may keep an item and change its English text - a translated text is not a key, so a second
    // pass leaves it as it is)
    if (!it) return;
    if (it.type !== T_EDIT && it.type !== T_LIST && !it.noTranslate && typeof it.text === "string") it.text = tr(it.text);   // (noTranslate: names, or a text translated already)
    if (typeof it.tooltip === "string") it.tooltip = tr(it.tooltip);
    if (typeof it.label === "string") it.label = tr(it.label);
    if (it.entries && it.type !== T_LIST && !it.noTranslate) it.entries = it.entries.map(function (e) { return typeof e === "string" ? tr(e) : e; });
    if (it.cols) it.cols.forEach(function (c) { if (c && typeof c.label === "string") c.label = tr(c.label); });
  }
  // the game writes a few values in English whatever its language (event info: "On" / "Off") - these, and only these, are
  // translated in the game's own dialogs too
  var GAME_VALUES = { On: 1, Off: 1 };
  function localizeDialog(dlg) {
    if (!dlg || ui === "en" || !dlg.items) return dlg;
    dlg.items.forEach(function (it) {
      if (dlg.own || it.own) localizeItem(it);
      else if (it && it.type === 10 && typeof it.text === "string" && GAME_VALUES[it.text]) it.text = tr(it.text);
    });
    return dlg;
  }

  // game texts by ID (and the older "htmlui.*" ids of own texts)
  function t(id, def) {
    if (!id) return def || "";
    var k = String(id).toLowerCase();
    if (packIds[k] !== undefined) return packIds[k];
    if (game[k] !== undefined) return game[k];
    if (fallbackIds[k] !== undefined) return fallbackIds[k];
    return def !== undefined ? tr(def) : id;
  }
  function hasStr(id) { var k = String(id || "").toLowerCase(); return packIds[k] !== undefined || game[k] !== undefined || fallbackIds[k] !== undefined; }
  function apply(root) {
    (root || document).querySelectorAll("[data-str]").forEach(function (el) { el.textContent = t(el.getAttribute("data-str"), el.textContent); });
    (root || document).querySelectorAll("[data-str-placeholder]").forEach(function (el) { el.placeholder = t(el.getAttribute("data-str-placeholder")); });
    (root || document).querySelectorAll("[data-str-title]").forEach(function (el) { el.title = t(el.getAttribute("data-str-title")); });
  }
  function changed() { apply(); listeners.forEach(function (cb) { try { cb(); } catch (e) {} }); }

  // own views that build their HTML themselves (not as dialogs): the TAB player view, quick chat, the on-screen keyboard,
  // controller hints, badges, the voice list. Their text nodes and titles are translated when they appear or change -
  // only whole known texts (a rider's name is no key). The chat itself is not here: what players write stays as it is.
  var ROOTS = "#mx-players, #mx-qchat, #osk, #pad-hint, .pad-banner, #mx-badge-host, #mx-voicelist";
  function inRoot(n) { var e = n.nodeType === 1 ? n : n.parentElement; return !!(e && e.closest && e.closest(ROOTS)); }
  function trNode(n) {
    if (ui === "en" || !n) return;
    if (n.nodeType === 3) { var v = n.nodeValue; if (v && /[A-Za-z]/.test(v)) { var o = tr(v); if (o !== v) n.nodeValue = o; } return; }
    if (n.nodeType !== 1 || n.isContentEditable || /^(INPUT|TEXTAREA|SCRIPT|STYLE)$/.test(n.tagName)) return;
    if (n.title) { var t2 = tr(n.title); if (t2 !== n.title) n.title = t2; }
    for (var c = n.firstChild; c; c = c.nextSibling) trNode(c);
  }
  function domPass() { if (ui === "en" || !document.querySelectorAll) return; document.querySelectorAll(ROOTS).forEach(trNode); }
  if (typeof MutationObserver !== "undefined" && document.documentElement && document.documentElement.nodeType) {
    new MutationObserver(function (list) {
      if (ui === "en") return;
      list.forEach(function (m) {
        if (!inRoot(m.target)) return;
        if (m.type === "characterData") trNode(m.target);
        else if (m.type === "attributes") trNode(m.target);
        else m.addedNodes.forEach(trNode);
      });
    }).observe(document.documentElement, { subtree: true, childList: true, characterData: true, attributes: true, attributeFilter: ["title"] });
  }
  listeners.push(domPass);

  fetchJson("lang/en.json").then(function (m) {
    Object.keys(m || {}).forEach(function (k) { if (/^htmlui\./i.test(k)) fallbackIds[k.toLowerCase()] = m[k]; });
    changed();
  });
  fetchJson("lang/index.json").then(function (m) { available = (m && m.languages) || []; update(); });

  window.MXB = window.MXB || {};
  window.MXB.t = t;
  window.MXB.tr = tr;
  window.MXB.trCtx = trCtx;
  window.MXB.addTexts = addTexts;
  window.MXB.localizeDialog = localizeDialog;
  window.MXB.hasStr = hasStr;
  window.MXB.applyStrings = apply;
  window.MXB.onStrings = function (cb) { listeners.push(cb); };
  window.MXB.lang = function () { return gameLang; };       // the game's language file (e.g. "deutsch")
  window.MXB.langs = function () { return langs.slice(); };
  window.MXB.uiLang = function () { return ui; };           // MXB-UI's interface language (code)
  window.MXB.uiLangChoice = choice;                          // "auto" or a code
  // the languages for the choice on the Interface page: [[code, native name], ...] (those with a pack, English first)
  window.MXB.uiLangs = function () {
    var l = [["en", LANGS.en.n]];
    (available || []).forEach(function (c) { if (c !== "en" && LANGS[c]) l.push([c, LANGS[c].n]); });
    return l;
  };
  window.MXB.setUiLang = function (code) {
    try { if (!code || code === "auto") localStorage.removeItem("mxbui.lang"); else localStorage.setItem("mxbui.lang", code); } catch (e) {}
    update();
  };
  window.MXB.langOfGameFile = codeOfGame;   // (tests)
  // From the plugin: {type:"strings", lang, langs, map, sys}
  window.MXB.setGameStrings = function (msg) {
    game = msg.map || {};
    langs = msg.langs || [];
    gameLang = String(msg.lang || "english").toLowerCase();
    if (msg.sys) sysLang = String(msg.sys);
    update();
  };
  // Preview without the game: game texts from the installation (img/strings-<language>.json)
  window.MXB.loadStaticGameStrings = function (name) {
    if (!window.fetch || (window.MXB_ASSETS && window.MXB_ASSETS.placeholder)) return;   // editor without ui.pkz: nothing to load
    fetch("img/strings-" + name + ".json").then(function (r) { return r.json(); })
      .then(function (m) { window.MXB.setGameStrings({ lang: name, langs: [name], map: m, sys: navigator.language }); }).catch(function () {});
  };
})();
