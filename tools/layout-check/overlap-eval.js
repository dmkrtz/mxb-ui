// Evaluation of Check-Overlaps.ps1 (node tools/layout-check/overlap-eval.js <out folder>): elements of a page that overlap partly
// (overlap-probe.js), per theme / run / page / window size
const fs = require("fs");
const dir = process.argv[2];
const files = fs.readdirSync(dir).filter((f) => f.endsWith(".txt")).sort();
let bad = 0;
for (const f of files) {
  const lines = fs.readFileSync(dir + "/" + f, "utf8").replace(/^﻿/, "").split(/\r?\n/);
  let ev = null; const out = [];
  for (const l of lines) {
    let m;
    if ((m = /^\s*eval (\d+x\d+): (.*)$/.exec(l))) { try { ev = JSON.parse(m[2]); } catch (e) { ev = null; } continue; }
    if ((m = /^shot .*__(.+)__(\d+x\d+)\.png$/.exec(l)) && ev) {
      for (const [dlg, a, b, ix, iy] of ev.o) out.push(m[1] + " " + m[2] + "  " + dlg + ": " + a + " / " + b + " (" + ix + " x " + iy + " px)");
      ev = null;
    }
  }
  if (out.length) { console.log("==== " + f.replace(/\.txt$/, "")); [...new Set(out)].forEach((x) => console.log("   " + x)); bad += out.length; }
}
console.log("findings: " + bad);
