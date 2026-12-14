// Evaluation of Check-Ratios.ps1 (node tools/layout-check/ratio-eval.js <out folder>). Reference: each page at 1920x1080 with Display ratio Auto (16:9 - everything there was checked).
// Flags, per theme and page:
//   - an element in the bottom bar / header at 16:9 that floats away from the page area's bottom / top edge in another shape or ratio
//   - an element that leaves the page area at the sides (fixed ratio narrower than the window) - not backgrounds (90 % of the area or wider)
//   - audit findings (outside the window, overlaps in one dialog, clipped labels) that the 16:9 reference does not have
const fs = require("fs");
const dir = process.argv[2];
const RUNS = ["window", "r43", "r1610", "game43", "r169w"];
function parse(f) {
  const pos = {}, audit = {};
  if (!fs.existsSync(f)) return { pos, audit };
  const lines = fs.readFileSync(f, "utf8").replace(/^\uFEFF/, "").split(/\r?\n/);
  let ev = null, cur = null;
  for (const l of lines) {
    let m;
    if ((m = /^\s*eval (\d+x\d+): (.*)$/.exec(l))) { try { const v = JSON.parse(m[2]); ev = { size: m[1], pw: v.pw, items: v.it, dims: v.dims || [] }; } catch (e) { ev = null; } continue; }
    if ((m = /^shot .*__(.+)__(\d+x\d+)\.png$/.exec(l))) {
      cur = { st: m[1], size: m[2] };
      if (ev && ev.size === m[2]) { const o = { _pw: ev.pw, _dims: ev.dims }; for (const it of ev.items) if (!(it[0] in o)) o[it[0]] = it.slice(1); (pos[m[1]] = pos[m[1]] || {})[m[2]] = o; }
      ev = null; continue;
    }
    if (cur && /^\s+(outside|overlap|clipped|no placeholder):/.test(l)) { const a = (audit[cur.st] = audit[cur.st] || {}); (a[cur.size] = a[cur.size] || []).push(l.trim()); }
  }
  return { pos, audit };
}
const nk = (x) => x.replace(/\s*\(\d+x\d+ px\)\s*$/, "");
for (const theme of ["mxbui-original", "mxbui-dark"]) {
  const data = {}; RUNS.forEach((r) => (data[r] = parse(dir + "/" + theme + "-" + r + ".txt")));
  const ref = data.window;
  console.log("==== " + theme + ": " + Object.keys(ref.pos).length + " pages");
  let n = 0;
  for (const st of Object.keys(ref.pos).sort()) {
    const base = ref.pos[st]["1920x1080"]; if (!base) continue;
    const baseAudit = new Set(((ref.audit[st] || {})["1920x1080"] || []).map(nk));
    const out = [];
    for (const run of RUNS) {
      const P = data[run].pos[st] || {}, A = data[run].audit[st] || {};
      for (const size of Object.keys(P)) {
        const o = P[size], tag = run + " " + size, W = +size.split("x")[0], pw = o._pw || W, side = (W - pw) / 2;
        (o._dims || []).forEach((d) => out.push(tag + "  DIM does not cover the window: " + d));
        if (run === "window" && size === "1920x1080") continue;
        for (const k of Object.keys(base)) {
          if (k[0] === "_") continue;
          const a = base[k], b = o[k]; if (!b) continue;
          if (a[1] <= 45 && b[1] > 60) out.push(tag + "  bottom bar -> floats " + b[1] + " px above the bottom: " + k);
          if (a[0] <= 110 && b[0] > a[0] + 40 && b[0] > 150) out.push(tag + "  header -> " + b[0] + " px from the top (16:9: " + a[0] + "): " + k);
          if (side > 4 && b[4] < pw * 0.9 && (b[2] < side - 3 || b[3] < side - 3)) out.push(tag + "  outside the page area (" + Math.round(side) + " px each side): left " + b[2] + ", right " + b[3] + ": " + k);
        }
        for (const x of (A[size] || [])) {
          if (baseAudit.has(nk(x))) continue;
          const m = /^overlap: ([^/]+)\/\S+ x ([^/]+)\//.exec(x);
          if (m && m[1] !== m[2]) continue;   // (two dialogs: a popup over its page)
          const px = /\((\d+)x(\d+) px\)/.exec(x); if (px && Math.min(+px[1], +px[2]) <= 3) continue;
          out.push(tag + "  audit: " + x);
        }
      }
    }
    if (out.length) { n++; console.log("-- " + st); [...new Set(out)].slice(0, 30).forEach((x) => console.log("   " + x)); }
  }
  console.log("pages with findings: " + n);
}
