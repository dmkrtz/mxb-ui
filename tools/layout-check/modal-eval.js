// Evaluation of Check-Modals.ps1 (node tools/layout-check/modal-eval.js <out folder>): modal boxes outside the window or not centred (more than 2 % of the window off the middle, at least 6 px)
const fs = require("fs");
const dir = process.argv[2];
const files = fs.readdirSync(dir).filter((f) => f.endsWith(".txt")).sort();
let bad = 0;
for (const f of files) {
  const lines = fs.readFileSync(dir + "/" + f, "utf8").replace(/^\uFEFF/, "").split(/\r?\n/);
  let ev = null; const out = [];
  for (const l of lines) {
    let m;
    if ((m = /^\s*eval (\d+x\d+): (.*)$/.exec(l))) { try { ev = JSON.parse(m[2]); } catch (e) { ev = null; } continue; }
    if ((m = /^shot .*__(.+)__(\d+x\d+)\.png$/.exec(l)) && ev) {
      const W = ev.W, H = ev.H;
      for (const [name, L, T, R, B] of ev.m) {
        const p = [];
        if (L < -1 || T < -1 || R > W + 1 || B > H + 1) p.push("OUTSIDE the window (" + L + "," + T + " - " + R + "," + B + " in " + W + "x" + H + ")");
        const dx = (L + R) / 2 - W / 2, dy = (T + B) / 2 - H / 2;
        if (Math.abs(dx) > Math.max(6, W * 0.02) || Math.abs(dy) > Math.max(6, H * 0.02)) p.push("not centred (" + Math.round(dx) + ", " + Math.round(dy) + " px off; box " + L + "," + T + " - " + R + "," + B + ")");
        if (p.length) out.push(m[1] + " " + m[2] + "  " + name + ": " + p.join("; "));
      }
      ev = null;
    }
  }
  if (out.length) { console.log("==== " + f.replace(/\.txt$/, "")); [...new Set(out)].forEach((x) => console.log("   " + x)); bad += out.length; }
}
console.log("findings: " + bad);
