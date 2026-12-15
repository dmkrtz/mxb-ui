// One-off move (2026-12-15): the texts of MXB TrackTalk and MXB Runtime Fixes leave MXB-UI's language packs and go into the plugins'
// own language files (voice/lang/<code>.json, fixes/lang/<code>.json - shipped in their data folders, read by MXB-UI's loader).
// Every plugin translates itself; MXB-UI keeps only its own texts.
//   node tools/i18n-plugin-split.js          -> writes the plugin files, removes the plugin-only texts from web/lang and extra.json
// A plugin's file holds EVERY text the plugin shows (also the common words MXB-UI knows too - it works whatever MXB-UI's pack has).
"use strict";
const fs = require("fs"), path = require("path");
const root = path.join(__dirname, "..");
const cat = JSON.parse(fs.readFileSync(path.join(root, "tools/i18n/catalog.json"), "utf8"));
// texts made at runtime by TrackTalk's sound part (voice/web/voice.js) and its page-name context - not found by the scan
const TT_RUNTIME = ["Waiting for a multiplayer server", "Finding the room of this server ...", "Connecting to the voice service ...", "Paused - TrackTalk works while riding",
  "Microphone paused - the game is not in front", "Connected", "voice service address is invalid", "voice service: {0}", "no microphone ({0})", "HUD",
  "{0} (not connected)", "{0} - {1} rider(s) connected", "[page] Talking", "Status: {0}", "Status: ", "Off", "Talking", "Microphone muted", "starting the microphone ...", "Starting ..."];
const ABOUT_START = "The room is your server: TrackTalk asks servers.mxb-mods.com";
const plug = { voice: { dir: "voice/lang", keys: new Set(), only: new Set() }, fixes: { dir: "fixes/lang", keys: new Set(), only: new Set() } };
for (const [k, where] of Object.entries(cat)) {
  const files = String(where).split(/\s+/).filter(Boolean).map((f) => f.replace(/:\d+$/, ""));
  for (const name of Object.keys(plug)) {
    if (!files.some((f) => f.startsWith(name + "/"))) continue;
    plug[name].keys.add(k);
    if (files.every((f) => f.startsWith(name + "/"))) plug[name].only.add(k);
  }
}
const extraFile = path.join(root, "tools/i18n/extra.json"), extra = JSON.parse(fs.readFileSync(extraFile, "utf8"));
const de = JSON.parse(fs.readFileSync(path.join(root, "web/lang/de.json"), "utf8"));
for (const k of TT_RUNTIME) if (de[k] !== undefined) plug.voice.keys.add(k);
for (const k of Object.keys(de)) if (k.startsWith(ABOUT_START)) { plug.voice.keys.add(k); plug.voice.only.add(k); }
// runtime texts only TrackTalk uses: those the catalogue knows from "extra" alone
for (const k of TT_RUNTIME) { const w = String(cat[k] || ""); if (w === "extra" || w === "") plug.voice.only.add(k); }
const codes = fs.readdirSync(path.join(root, "web/lang")).filter((f) => /^[a-z]{2}\.json$/.test(f) && f !== "en.json").map((f) => f.slice(0, 2));
for (const code of codes) {
  const file = path.join(root, "web/lang", code + ".json"), pack = JSON.parse(fs.readFileSync(file, "utf8"));
  for (const name of Object.keys(plug)) {
    const out = {}; let missing = 0;
    for (const k of [...plug[name].keys].sort()) { if (pack[k] !== undefined) out[k] = pack[k]; else missing++; }
    fs.mkdirSync(path.join(root, plug[name].dir), { recursive: true });
    fs.writeFileSync(path.join(root, plug[name].dir, code + ".json"), JSON.stringify(out, null, 1) + "\n");
    if (code === "de") console.log(name + ": " + Object.keys(out).length + " texts (" + plug[name].only.size + " only its own" + (missing ? ", " + missing + " without a translation" : "") + ")");
  }
  let removed = 0;
  for (const name of Object.keys(plug)) for (const k of plug[name].only) if (pack[k] !== undefined) { delete pack[k]; removed++; }
  fs.writeFileSync(file, JSON.stringify(pack, null, 1) + "\n");
  if (code === "de") console.log("web/lang: " + removed + " plugin-only texts removed per language, " + Object.keys(pack).length + " left");
}
let ex = 0; for (const name of Object.keys(plug)) for (const k of plug[name].only) if (k in extra) { delete extra[k]; ex++; }
fs.writeFileSync(extraFile, JSON.stringify(extra, null, 1) + "\n");
console.log("extra.json: " + ex + " keys removed; languages: " + codes.join(", "));
