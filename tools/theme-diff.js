// Pixel comparison of two theme-shots folders (same file names): node tools/theme-diff.js <baseDir> <newDir> [--out <diffDir>]
// Exit code 1 when any image differs. Uses playwright-core's page canvas (no extra packages): PNGs are decoded in Edge.
const fs = require("fs"), path = require("path");
let chromium; try { chromium = require("playwright-core").chromium; } catch (e) { chromium = require(path.join(process.env.MXBUI_PW || "C:/tmp/pwtest/node_modules", "playwright-core")).chromium; }
const args = process.argv.slice(2), A = args[0], B = args[1], i = args.indexOf("--out"), out = i >= 0 ? args[i + 1] : "", j = args.indexOf("--ignore"), ignore = j >= 0 ? args[j + 1].split(",") : [];
if (!A || !B) { console.error("usage: node tools/theme-diff.js <baseDir> <newDir> [--out <diffDir>]"); process.exit(2); }
(async () => {
  const edge = [process.env["ProgramFiles(x86)"] + "/Microsoft/Edge/Application/msedge.exe", process.env.ProgramFiles + "/Microsoft/Edge/Application/msedge.exe"].find(p => p && fs.existsSync(p));
  const b = await chromium.launch({ executablePath: edge }); const pg = await b.newPage();
  const files = fs.readdirSync(A).filter(f => f.endsWith(".png") && !ignore.some(x => f.includes(x))).sort();   // --ignore <part,part>: pages with late async content (the MXB-UI Settings page 138: theme preview + pad icons load at random)
  let bad = 0, missing = 0;
  if (out) fs.mkdirSync(out, { recursive: true });
  for (const f of files) {
    if (!fs.existsSync(path.join(B, f))) { missing++; console.log("MISSING " + f); continue; }
    const a64 = fs.readFileSync(path.join(A, f)).toString("base64"), b64 = fs.readFileSync(path.join(B, f)).toString("base64");
    const r = await pg.evaluate(async ([x, y]) => {
      const load = s => new Promise(res => { const im = new Image(); im.onload = () => res(im); im.src = "data:image/png;base64," + s; });
      const [ia, ib] = await Promise.all([load(x), load(y)]);
      if (ia.width !== ib.width || ia.height !== ib.height) return { size: true };
      const c = document.createElement("canvas"); c.width = ia.width; c.height = ia.height; const g = c.getContext("2d", { willReadFrequently: true });
      g.drawImage(ia, 0, 0); const da = g.getImageData(0, 0, c.width, c.height).data; g.clearRect(0, 0, c.width, c.height);
      g.drawImage(ib, 0, 0); const db = g.getImageData(0, 0, c.width, c.height).data;
      let n = 0, mx = 0, x0 = 1e9, y0 = 1e9, x1 = -1, y1 = -1; const dd = g.createImageData(c.width, c.height);
      for (let p = 0; p < da.length; p += 4) { const d = Math.max(Math.abs(da[p] - db[p]), Math.abs(da[p + 1] - db[p + 1]), Math.abs(da[p + 2] - db[p + 2])); if (d) { n++; if (d > mx) mx = d; const q = p >> 2, X = q % c.width, Y = (q / c.width) | 0; if (X < x0) x0 = X; if (X > x1) x1 = X; if (Y < y0) y0 = Y; if (Y > y1) y1 = Y; dd.data[p] = 255; dd.data[p + 1] = 0; dd.data[p + 2] = 0; dd.data[p + 3] = 255; } else { dd.data[p] = da[p] >> 2; dd.data[p + 1] = da[p + 1] >> 2; dd.data[p + 2] = da[p + 2] >> 2; dd.data[p + 3] = 255; } }
      g.putImageData(dd, 0, 0); return { n, mx, box: n ? [x0, y0, x1, y1] : null, png: n ? c.toDataURL("image/png").split(",")[1] : "" };
    }, [a64, b64]);
    if (r.size) { bad++; console.log("SIZE " + f); }
    else if (r.n) { bad++; console.log(`DIFF ${f}: ${r.n} px (max ${r.mx}) region x ${r.box[0]}-${r.box[2]}, y ${r.box[1]}-${r.box[3]}`); if (out) fs.writeFileSync(path.join(out, f), Buffer.from(r.png, "base64")); }
  }
  await b.close();
  console.log(`${files.length} images, ${bad} differ, ${missing} missing`);
  process.exit(bad || missing ? 1 : 0);
})();
