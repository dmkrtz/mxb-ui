// Test of web/i18n.js without the game: language detection (file names, a modded file by its words, Windows),
// the player's choice, exact texts, templates with translated parts, own dialogs.   node test/i18n_test.js
"use strict";
const fs = require("fs"), path = require("path");
const web = path.join(__dirname, "..", "web");
let pass = 0, fail = 0;
function ok(c, name) { if (c) pass++; else { fail++; console.log("FAIL " + name); } }
function eq(a, b, name) { ok(a === b, name + " (" + JSON.stringify(a) + " vs " + JSON.stringify(b) + ")"); }

const packs = {
  "lang/index.json": { languages: ["de", "en", "fr"] },
  "lang/en.json": { "htmlui.tab_interface": "Interface" },
  "lang/de.json": { "htmlui.tab_interface": "Oberfläche", "On": "An", "Off": "Aus", "On-screen keyboard: {0}": "Bildschirmtastatur: {0}",
                    "MXB-UI {0} installed": "MXB-UI {0} installiert", "{0} of {1} active": "{1}: {0} aktiv", "Apply": "Übernehmen", " in range": " in Reichweite" },
  "lang/fr.json": { "Apply": "Appliquer" }
};
const store = {}, posted = [];
global.localStorage = { getItem: (k) => (k in store ? store[k] : null), setItem: (k, v) => { store[k] = String(v); }, removeItem: (k) => { delete store[k]; } };
global.document = { documentElement: {}, querySelectorAll: () => [] };
global.fetch = (u) => Promise.resolve(packs[u] ? { ok: true, json: () => Promise.resolve(JSON.parse(JSON.stringify(packs[u]))) } : { ok: false });
global.window = { fetch: global.fetch, chrome: { webview: { postMessage: (m) => posted.push(m) } } };
Object.defineProperty(global, "navigator", { value: { language: "en-US" }, configurable: true });
eval(fs.readFileSync(path.join(web, "i18n.js"), "utf8"));
const M = window.MXB;
const tick = () => new Promise((r) => setTimeout(r, 20));

(async () => {
  // which language a game file is
  eq(M.langOfGameFile("deutsch", {}), "de", "deutsch");
  eq(M.langOfGameFile("German", {}), "de", "German");
  eq(M.langOfGameFile("de-DE", {}), "de", "de-DE");
  eq(M.langOfGameFile("de", {}), "de", "de");
  eq(M.langOfGameFile("francais", {}), "fr", "francais");
  eq(M.langOfGameFile("Français_v2", {}), "fr", "Français_v2");
  eq(M.langOfGameFile("english", {}), "en", "english");
  eq(M.langOfGameFile("my_translation", { settings: "Ustawienia" }), "pl", "modded file by its word for settings");
  eq(M.langOfGameFile("community", { settings: "Paramètres" }), "fr", "modded file, French word");
  eq(M.langOfGameFile("xyz", {}), null, "unknown file");

  await tick();
  // game in English, Windows German: German
  // the game in English = English, whatever Windows says
  M.setGameStrings({ lang: "english", langs: ["english"], map: { settings: "Settings" }, sys: "de-DE" }); await tick();
  eq(M.uiLang(), "en", "English game + German Windows -> en");
  M.setGameStrings({ lang: "deutsch", langs: ["english", "deutsch"], map: { settings: "Einstellungen" }, sys: "en-US" }); await tick();
  eq(M.uiLang(), "de", "German game -> de");
  eq(M.tr("Apply"), "Übernehmen", "exact text");
  eq(M.tr("Not in the pack"), "Not in the pack", "unknown text stays");
  eq(M.tr("On-screen keyboard: On"), "Bildschirmtastatur: An", "template with a translated part");
  eq(M.tr("MXB-UI 1.0.46 installed"), "MXB-UI 1.0.46 installiert", "template with a value");
  eq(M.tr("3 of 12 active"), "12: 3 aktiv", "template, parts reordered");
  eq(M.tr("  Apply "), "  Übernehmen ", "spaces kept around a known text");
  eq(M.t("htmlui.tab_interface"), "Oberfläche", "id text");
  ok(posted.some((m) => /i18n: missing \(de\) "Not in the pack"/.test(m)), "a missing text is logged");
  // game in French: French (the game's language wins over Windows)
  M.setGameStrings({ lang: "francais", langs: ["english", "francais"], map: { settings: "Paramètres" }, sys: "de-DE" }); await tick();
  eq(M.uiLang(), "fr", "French game -> fr");
  eq(M.tr("Apply"), "Appliquer", "French text");
  // a language without a pack: Windows decides, else English
  M.setGameStrings({ lang: "suomi", langs: [], map: {}, sys: "de-AT" }); await tick();
  eq(M.uiLang(), "en", "Finnish game (no pack here) -> en, not Windows");
  M.setGameStrings({ lang: "my_mod_language", langs: [], map: { settings: "???" }, sys: "de-AT" }); await tick();
  eq(M.uiLang(), "de", "a game language that cannot be recognised -> Windows (de)");
  M.setGameStrings({ lang: "english", langs: [], map: {}, sys: "ja-JP" }); await tick();
  eq(M.uiLang(), "en", "no pack for Windows' language -> en");
  // the player's choice wins
  M.setUiLang("de"); await tick();
  eq(M.uiLang(), "de", "choice de");
  eq(M.uiLangChoice(), "de", "choice kept");
  M.setGameStrings({ lang: "francais", langs: [], map: {}, sys: "fr-FR" }); await tick();
  eq(M.uiLang(), "de", "choice wins over the game");
  M.setUiLang("auto"); await tick();
  eq(M.uiLang(), "fr", "back to auto");
  M.setUiLang("de"); await tick();
  // own dialogs: texts, tooltips, pull entries; not edit fields, not list cells, not items of game dialogs
  const dlg = { own: true, items: [
    { type: 1, text: "Apply", tooltip: "Off" },
    { type: 7, text: "Apply" },
    { type: 8, text: "Apply", cols: [{ label: "On" }] },
    { type: 9, text: "On", entries: ["On", "Off"] },
    { type: 9, text: "On", entries: ["On", "Off"], noTranslate: 1 }] };
  M.localizeDialog(dlg);
  eq(dlg.items[0].text, "Übernehmen", "button text"); eq(dlg.items[0].tooltip, "Aus", "tooltip");
  eq(dlg.items[1].text, "Apply", "edit field kept"); eq(dlg.items[2].text, "Apply", "list kept"); eq(dlg.items[2].cols[0].label, "An", "list header");
  eq(dlg.items[3].entries.join(","), "An,Aus", "pull entries"); eq(dlg.items[4].entries.join(","), "On,Off", "noTranslate entries");
  M.localizeDialog(dlg);
  eq(dlg.items[0].text, "Übernehmen", "a second pass changes nothing");
  const game = { own: false, items: [{ type: 1, text: "Apply" }, { type: 2, text: "Apply", own: 1 }] };
  M.localizeDialog(game);
  eq(game.items[0].text, "Apply", "game item kept"); eq(game.items[1].text, "Übernehmen", "own item in a game dialog");
  // the plugin card's badge: the text is translated, the symbol stays in front of it
  eval(fs.readFileSync(path.join(web, "pluginhud-dialog.js"), "utf8"));
  const badgeOf = (t) => window.MXBPluginHudDialog.build({ title: "x", badge: { text: t, tone: "on" } }, 0).items.filter((i) => i.name === "phd_state")[0];
  eq(badgeOf("On").text, "\u25CF An", "card badge translated"); eq(badgeOf("Unknown thing").text, "\u25CF Unknown thing", "card badge without translation");
  eq(badgeOf("").text, "", "card badge empty");
  M.localizeDialog({ items: [badgeOf("On")] }); 
  // real packs: valid JSON, placeholders as in the key
  for (const f of fs.readdirSync(path.join(web, "lang")).filter((f) => /^[a-z]{2}\.json$/.test(f))) {
    const p = JSON.parse(fs.readFileSync(path.join(web, "lang", f), "utf8"));
    const bad = Object.keys(p).filter((k) => typeof p[k] === "string" && (k.match(/\{\d\}/g) || []).sort().join() !== (p[k].match(/\{\d\}/g) || []).sort().join());
    ok(bad.length === 0, f + " placeholders: " + bad.slice(0, 3).join(" | "));
  }
  console.log(pass + " passed, " + fail + " failed");
  process.exit(fail ? 1 : 0);
})();
