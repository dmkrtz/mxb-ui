// The plugin card's badge ("MIC OFF" of TrackTalk) is translated in every MXB-UI language by the plugin's own pack
// (voice/lang/<code>.json), the symbol stays in front of it.   node test/badge_i18n_test.js
"use strict";
const fs = require("fs"), path = require("path");
const root = path.join(__dirname, ".."), web = path.join(root, "web");
let pass = 0, fail = 0;
const ok = (c, n) => { if (c) pass++; else { fail++; console.log("FAIL " + n); } };
const store = {};
global.localStorage = { getItem: (k) => (k in store ? store[k] : null), setItem: (k, v) => { store[k] = String(v); }, removeItem: (k) => { delete store[k]; } };
global.document = { documentElement: {}, querySelectorAll: () => [] };
const read = (u) => { const p = path.join(web, u); return fs.existsSync(p) ? JSON.parse(fs.readFileSync(p, "utf8")) : null; };
global.fetch = (u) => { const j = read(u); return Promise.resolve(j ? { ok: true, json: () => Promise.resolve(j) } : { ok: false }); };
global.window = { fetch: global.fetch, chrome: { webview: { postMessage: () => {} } } };
Object.defineProperty(global, "navigator", { value: { language: "en-US" }, configurable: true });
eval(fs.readFileSync(path.join(web, "i18n.js"), "utf8"));
const M = window.MXB, tick = () => new Promise((r) => setTimeout(r, 30));
eval(fs.readFileSync(path.join(web, "pluginhud-dialog.js"), "utf8"));
const badge = (t) => window.MXBPluginHudDialog.build({ title: "x", badge: { text: t, tone: "off" } }, 0).items.filter((i) => i.name === "phd_state")[0].text;
(async () => {
  const voice = path.join(root, "voice", "lang");
  const codes = fs.readdirSync(voice).filter((f) => /^[a-z]{2}\.json$/.test(f)).map((f) => f.slice(0, 2));
  ok(codes.length >= 7, "TrackTalk packs found: " + codes.join(","));
  const maps = {}; codes.forEach((c) => { maps[c] = JSON.parse(fs.readFileSync(path.join(voice, c + ".json"), "utf8")); });
  M.addTexts("tracktalk", maps);
  for (const c of codes) {
    M.setUiLang(c); await tick();
    const want = maps[c]["MIC OFF"];
    ok(!!want && want !== "MIC OFF" || c === "en", c + ": the pack has a translation of MIC OFF");
    ok(badge("MIC OFF") === "● " + want, c + ": badge '" + badge("MIC OFF") + "' = symbol + '" + want + "'");
  }
  M.setUiLang("en"); await tick();
  ok(badge("MIC OFF") === "● MIC OFF", "en: unchanged");
  console.log(pass + " passed, " + fail + " failed"); process.exit(fail ? 1 : 0);
})();
