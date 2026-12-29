// MXB-UI translations (web/i18n.js): the catalogue of MXB-UI's own English texts and the state of every language pack.
//
//   node tools/i18n.js scan    -> tools/i18n/catalog.json: every own text found in web/*.js and in the C++ that builds pages
//                                 (settings pages of MXB-UI, MXB TrackTalk and MXB Runtime Fixes, update / report texts), with
//                                 templates for texts put together in code ("MXB-UI " + v + " installed" -> "MXB-UI {0} installed")
//   node tools/i18n.js check   -> per pack in web/lang: missing / unknown keys, placeholders that do not match; writes
//                                 web/lang/index.json (the packs the game offers)
//   node tools/i18n.js todo <code> -> tools/i18n/todo-<code>.json: the catalogue texts the pack has no translation for
//   node tools/i18n.js merge <code> <file> -> adds the translations of <file> ({ "English": "translation" }) to web/lang/<code>.json
//
// The English text is the key. Texts the scan does not find (made at runtime from parts) show up in a run with
// localStorage "mxbui.i18nMissing" = "1" (i18n.js logs them) and are added to tools/i18n/extra.json by hand.
"use strict";
const fs = require("fs"), path = require("path");
const root = path.join(__dirname, "..");
const out = path.join(__dirname, "i18n");
const langDir = path.join(root, "web", "lang");

const JS_SKIP = new Set(["editor-bridge.js", "i18n.js", "fonts.js", "padicons.js"]);
const CPP = ["src/modules/modhost.cpp", "src/modules/music.cpp", "src/update.h", "src/htmlui.cpp", "src/online.h", "src/serverlist.h",
             "src/mxbmods.h", "src/modsweb.h", "src/betterchat.h"];
// (MXB TrackTalk and MXB Runtime Fixes are not scanned any more: every plugin translates itself - voice/lang/<code>.json,
// fixes/lang/<code>.json, moved there by tools/i18n-plugin-split.js on 2026-12-15; MXB-UI's packs hold MXB-UI's texts)

// ---------------------------------------------------------------- literals
function literals(src, cpp) {
  const res = [];   // {s, start, end, line}
  let i = 0, line = 1;
  while (i < src.length) {
    const c = src[i];
    if (c === "\n") { line++; i++; continue; }
    if (c === "/" && src[i + 1] === "/") { while (i < src.length && src[i] !== "\n") i++; continue; }
    if (c === "/" && src[i + 1] === "*") { const e = src.indexOf("*/", i + 2); for (let k = i; k < (e < 0 ? src.length : e); k++) if (src[k] === "\n") line++; i = e < 0 ? src.length : e + 2; continue; }
    if (cpp && c === "'" ) { i++; while (i < src.length && src[i] !== "'") { if (src[i] === "\\") i++; i++; } i++; continue; }
    if (c === '"' || (!cpp && c === "'")) {
      const q = c, start = i; let s = ""; i++;
      while (i < src.length && src[i] !== q) {
        if (src[i] === "\\") {
          const n = src[i + 1];
          // \x escapes are bytes of UTF-8 ("\xC2\xB7" = one middle dot): kept as \u0001<byte> and decoded below
          if (n === "x") { s += "\u0001" + String.fromCharCode(parseInt(src.substr(i + 2, 2), 16)); i += 4; continue; }
          s += n === "n" ? "\n" : n === "t" ? "\t" : n === "u" ? String.fromCharCode(parseInt(src.substr(i + 2, 4), 16)) : n;
          i += n === "u" ? 6 : 2; continue;
        }
        if (src[i] === "\n") break;
        s += src[i]; i++;
      }
      i++;
      s = s.replace(/(?:\u0001[\s\S])+/g, (run) => Buffer.from(run.replace(/\u0001/g, ""), "latin1").toString("utf8"));
      res.push({ s, start, end: i, line });
      continue;
    }
    if (!cpp && c === "`") { i++; while (i < src.length && src[i] !== "`") { if (src[i] === "\n") line++; i++; } i++; continue; }
    i++;
  }
  return res;
}
// C++: "a" "b" (only white space between) is one literal
function joinAdjacent(src, lits) {
  const o = [];
  for (const l of lits) {
    const p = o[o.length - 1];
    if (p && /^\s*$/.test(src.slice(p.end, l.start))) { p.s += l.s; p.end = l.end; continue; }
    o.push(Object.assign({}, l));
  }
  return o;
}

// ---------------------------------------------------------------- is it a text a player reads?
const BAD = [/^[a-z0-9_.\-]+$/, /^[A-Z0-9_]+$/, /\t/, /^[{[<#./\\]/, /:\/\//, /\.(js|json|png|tga|svg|css|html?|ini|dll|dlo|exe|jpg|wav|mp3|txt|log|fnt|otf|str|pkz)\b/i,
  /^[a-z]+[A-Z]\w*$/, /^\w+\(/, /[;{}]$/, /^(GET|POST|PUT|DELETE|HEAD)$/, /^#[0-9a-f]{3,8}$/i, /^\d[\d\s.,:%x+\-]*$/, /^\d+[a-z]+$/i, /^%/, /^[a-z]+:[a-z]/, /\bpx\b/, /^-?\d+(\.\d+)?$/,
  /^(true|false|null|undefined|auto|none|hidden|block|flex|inline|absolute|relative|fixed|center|left|right|top|bottom|bold|normal|pointer)$/i,
  /^(click|select|pick|dbl|inc|dec|change|keydown|keyup|mousedown|mouseup|wheel|input|focus|blur|load|error|message|resize)$/i];
function isText(s) {
  const t = s.trim();
  if (t.length < 2 || !/[A-Za-z]{2,}/.test(t)) return false;
  if (BAD.some((r) => r.test(t))) return false;
  // JSON pieces, formats, identifiers, headers
  if (/["\\]|%[sdlufx0-9.]|^[,;:)\]}]|\w_\w|^[A-Z][a-z]+-[A-Z][a-z]+:|application\//.test(t)) return false;
  // css-ish names (mx-{0}-tab, "bc-sys bc-bad"), css values, command lines, regex pieces
  if (!/\s/.test(t.replace(/\{\d\}/g, "")) && /[a-z]-|-[a-z]/.test(t)) return false;
  if (/^([a-z0-9]+-[a-z0-9-]*\s*)+$/.test(t) || /var\(|gradient\(|\.exec|^--|^\?|^-> /.test(t)) return false;
  if (/^[a-z]/.test(t) && !/\s/.test(t)) return false;   // a single lower-case word: an id or a key
  if (/[=&]\w+=/.test(t) || /\$\{/.test(t)) return false;
  return /\s/.test(t) || /^[A-Z][a-z]/.test(t) || /^[A-Z]{2,}[a-z]/.test(t);
}
const SKIP_LINE = /\b(Log|logf|LogLine|console\.(log|warn|error)|throw|Error\(|OutputDebugString|fprintf|logLine|dbg|debug\()|log\(\s*["']|\bLog\(|status\(\s*"log/;

// ---------------------------------------------------------------- templates: "a" + x + "b" -> "a{0}b"
function templatesOf(src, lits) {
  const out = [];
  for (let i = 0; i < lits.length; i++) {
    let parts = [lits[i]], j = i;
    while (j + 1 < lits.length) {
      const gap = src.slice(lits[j].end, lits[j + 1].start);
      // literal + expr + literal: the expression between must be simple (no , ; ? : brackets left open)
      const m = /^\s*\+\s*([^;,"'{}?\n]{1,80}?)\s*\+\s*$/.exec(gap);
      if (!m || /[()]/.test(m[1].replace(/\([^()]*\)/g, "")) || /\b(function|return|var|let|const)\b/.test(m[1])) break;
      parts.push({ expr: m[1] }, lits[j + 1]); j++;
    }
    if (parts.length >= 3) {
      let s = "", n = 0;
      for (const p of parts) s += p.expr ? "{" + (n++) + "}" : p.s;
      if (n <= 4 && isText(s.replace(/\{\d\}/g, " x "))) out.push({ s, line: parts[0].line });
      i = j;
    }
  }
  // literal + expr (end): "Layout: " + lay  -> "Layout: {0}" ; expr + literal (start): x + " installed" -> "{0} installed"
  for (let i = 0; i < lits.length; i++) {
    const after = src.slice(lits[i].end, lits[i].end + 60), before = src.slice(Math.max(0, lits[i].start - 60), lits[i].start);
    const t = lits[i].s;
    if (/^\s*\+\s*[\w.()[\]"' ]+?\s*[,)\];]/.test(after) && /[:\-(] ?$|\s$/.test(t) && isText(t)) out.push({ s: t + "{0}", line: lits[i].line });
    if (/[,(=\[:]\s*[\w.()[\]]+\s*\+\s*$/.test(before) && /^\s/.test(t) && isText(t)) out.push({ s: "{0}" + t, line: lits[i].line });
  }
  return out;
}

// ---------------------------------------------------------------- C++: values inside JSON built in strings
function jsonValues(s) {
  const o = [];
  const re = /"(label|text|tooltip|status|title|note|placeholder|hint)"\s*:\s*"((?:[^"\\]|\\.)*)"/g;
  let m; while ((m = re.exec(s))) o.push(m[2].replace(/\\(.)/g, "$1"));
  const opt = /"(options|entries)"\s*:\s*\[([^\]]*)\]/g;
  while ((m = opt.exec(s))) (m[2].match(/"((?:[^"\\]|\\.)*)"/g) || []).forEach((q) => o.push(q.slice(1, -1)));
  return o;
}

function scan() {
  const cat = new Map();
  const add = (s, file, line) => {
    s = s.replace(/\r/g, "");
    // Exclude diagnostic fragments, PowerShell syntax and fixed memory units.
    if (file === "web/app.js" && /worst gap| ms = |ms, refresh/.test(s)) return;
    if (file === "web/notice.js" && /^(?: · \{0\})? MiB$/.test(s)) return;
    if (file === "src/update.h" && /^(?:& \{ \$game = |incomplete plugin directory listing|through Steam|update: (?:check|periodic check))/.test(s)) return;
    if (file === "src/htmlui.cpp" && /^(?:borderless \/ fullscreen|(?:theme )?files changed|theme switch)$/.test(s)) return;
    if (s.length > 400 || !isText(s.replace(/\{\d\}/g, " x "))) return;
    const e = cat.get(s) || { files: [] };
    const at = file + ":" + line;
    if (e.files.length < 4 && !e.files.includes(at)) e.files.push(at);
    cat.set(s, e);
  };
  const lineOf = (src, l) => src.split("\n")[l - 1] || "";
  for (const f of fs.readdirSync(path.join(root, "web"))) {
    if (!f.endsWith(".js") || JS_SKIP.has(f)) continue;
    const src = fs.readFileSync(path.join(root, "web", f), "utf8"), lits = literals(src, false);
    for (const l of lits) if (!SKIP_LINE.test(lineOf(src, l.line))) add(l.s, "web/" + f, l.line);
    for (const t of templatesOf(src, lits)) if (!SKIP_LINE.test(lineOf(src, t.line))) add(t.s, "web/" + f, t.line);
  }
  for (const f of CPP) {
    const p = path.join(root, f); if (!fs.existsSync(p)) continue;
    const src = fs.readFileSync(p, "utf8"), lits = joinAdjacent(src, literals(src, true));
    for (const l of lits) {
      const ln = lineOf(src, l.line);
      if (SKIP_LINE.test(ln)) continue;
      if (l.s.indexOf('"') >= 0 && /"(type|label|text|tooltip|options)"/.test(l.s)) { jsonValues(l.s).forEach((v) => add(v, f, l.line)); continue; }
      add(l.s, f, l.line);
    }
    for (const t of templatesOf(src, lits)) if (!SKIP_LINE.test(lineOf(src, t.line))) add(t.s, f, t.line);
  }
  const extra = path.join(out, "extra.json");
  if (fs.existsSync(extra)) for (const s of Object.keys(JSON.parse(fs.readFileSync(extra, "utf8")))) if (!s.startsWith("_")) { const e = cat.get(s) || { files: [] }; e.files.push("extra"); cat.set(s, e); }
  const skip = path.join(out, "skip.json");
  if (fs.existsSync(skip)) for (const s of JSON.parse(fs.readFileSync(skip, "utf8"))) cat.delete(s);
  const obj = {}; [...cat.keys()].sort((a, b) => a.localeCompare(b)).forEach((k) => { obj[k] = cat.get(k).files.join(" "); });
  fs.mkdirSync(out, { recursive: true });
  fs.writeFileSync(path.join(out, "catalog.json"), JSON.stringify(obj, null, 1) + "\n");
  console.log("catalog: " + Object.keys(obj).length + " texts -> tools/i18n/catalog.json");
}

function catalog() { return JSON.parse(fs.readFileSync(path.join(out, "catalog.json"), "utf8")); }
function packs() { return fs.readdirSync(langDir).filter((f) => /^[a-z]{2}\.json$/.test(f)).map((f) => f.slice(0, 2)); }
function holes(s) { return (s.match(/\{\d\}/g) || []).sort().join(""); }
function check() {
  const cat = catalog(), keys = Object.keys(cat), langs = [];
  for (const code of packs()) {
    const p = JSON.parse(fs.readFileSync(path.join(langDir, code + ".json"), "utf8"));
    if (code === "en") { langs.push(code); continue; }
    const missing = keys.filter((k) => !p[k]), unknown = Object.keys(p).filter((k) => !k.startsWith("_") && !/^htmlui\./i.test(k) && cat[k] === undefined);
    const badHoles = Object.keys(p).filter((k) => typeof p[k] === "string" && holes(k) !== holes(p[k]));
    console.log(code + ": " + (keys.length - missing.length) + "/" + keys.length + " translated" + (unknown.length ? ", " + unknown.length + " unknown (old texts)" : "") + (badHoles.length ? ", PLACEHOLDERS WRONG: " + badHoles.slice(0, 5).join(" | ") : ""));
    if (keys.length - missing.length > keys.length * 0.5) langs.push(code);
  }
  fs.writeFileSync(path.join(langDir, "index.json"), JSON.stringify({ _info: "written by tools/i18n.js check: the language packs offered (at least half translated)", languages: langs.sort() }, null, 1) + "\n");
  console.log("index.json: " + langs.join(", "));
}
function todo(code) {
  const cat = catalog(), f = path.join(langDir, code + ".json"), p = fs.existsSync(f) ? JSON.parse(fs.readFileSync(f, "utf8")) : {};
  const o = {}; Object.keys(cat).forEach((k) => { if (!p[k]) o[k] = ""; });
  fs.writeFileSync(path.join(out, "todo-" + code + ".json"), JSON.stringify(o, null, 1) + "\n");
  console.log(code + ": " + Object.keys(o).length + " to translate -> tools/i18n/todo-" + code + ".json");
}
function merge(code, file) {
  const f = path.join(langDir, code + ".json"), p = fs.existsSync(f) ? JSON.parse(fs.readFileSync(f, "utf8")) : { _info: "MXB-UI texts in " + code + " (key: the English text; tools/i18n.js)" };
  const add = JSON.parse(fs.readFileSync(file, "utf8")); let n = 0;
  for (const [k, v] of Object.entries(add)) if (typeof v === "string" && v.trim() && holes(k) === holes(v)) { p[k] = v; n++; }
  fs.writeFileSync(f, JSON.stringify(p, null, 1) + "\n");
  console.log(code + ": " + n + " merged");
}
// texts the code no longer has: out of every pack (the "htmlui.*" ids and "_" notes stay)
function prune() {
  const cat = catalog();
  for (const code of packs()) {
    const f = path.join(langDir, code + ".json"), p = JSON.parse(fs.readFileSync(f, "utf8")), o = {}; let n = 0;
    for (const [k, v] of Object.entries(p)) { if (k.startsWith("_") || /^htmlui\./i.test(k) || cat[k] !== undefined) o[k] = v; else n++; }
    if (n) { fs.writeFileSync(f, JSON.stringify(o, null, 1) + "\n"); console.log(code + ": " + n + " old texts removed"); }
  }
}
const [cmd, a1, a2] = process.argv.slice(2);
if (cmd === "prune") prune();
else if (cmd === "scan") scan(); else if (cmd === "check") check(); else if (cmd === "todo") todo(a1); else if (cmd === "merge") merge(a1, a2);
else console.log("node tools/i18n.js scan | check | prune | todo <code> | merge <code> <file>");
