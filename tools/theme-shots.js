// Renders every recorded state of the HTML UI in one theme as a PNG (Edge headless via playwright-core) - the basis of theme:preview / theme:check
// and of the pixel comparison that keeps the original themes exactly as they are (tools/theme-diff.js).
//   node tools/theme-shots.js <theme> <outDir> [--states <dir>] [--only <text>] [--size 1920x1080] [--css <rules>] [--check]
// --css: extra CSS added after the theme (try a switch: --css ":root:root{--content-fit:fill}")
// --check: also measures every state (items without a placeholder, bars without content, clipped texts, items outside the window), prints the findings
// and exits 1 when there are any (npm run theme:check). Only mxbui-* themes are expected to pass; the original themes keep the game's own quirks.
// The states are the editor's recordings (<siteRoot>/editor/states, made by tools/Build-Editor.ps1). playwright-core: `npm i playwright-core`
// (needs Microsoft Edge, which Windows has; no browser download).
const http = require("http"), fs = require("fs"), path = require("path");
let chromium; try { chromium = require("playwright-core").chromium; } catch (e) { try { chromium = require(path.join(process.env.MXBUI_PW || "C:/tmp/pwtest/node_modules", "playwright-core")).chromium; } catch (e2) { console.error("playwright-core not found (npm i playwright-core, or set MXBUI_PW to its node_modules folder)"); process.exit(2); } }
const args = process.argv.slice(2), theme = args[0], outDir = args[1];
const opt = (n, d) => { const i = args.indexOf(n); return i >= 0 ? args[i + 1] : d; };
if (!theme || !outDir) { console.error("usage: node tools/theme-shots.js <theme> <outDir> [--states <dir>] [--only <text>] [--size WxH]"); process.exit(2); }
const web = path.join(__dirname, "..", "web");
const settings = (() => { try { return JSON.parse(fs.readFileSync(path.join(__dirname, "..", "local.settings.json"), "utf8")); } catch (e) { return {}; } })();
const statesDir = opt("--states", path.join(settings.siteRoot || "C:/HomeServer/Tools/mxb-ui-release", "editor", "states"));
const check = args.includes("--check"), extraCss = opt("--css", "");
const only = opt("--only", ""), [W, H] = opt("--size", "1920x1080").split("x").map(Number);
const T = { ".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".json": "application/json", ".png": "image/png", ".jpg": "image/jpeg", ".svg": "image/svg+xml", ".ttf": "font/ttf", ".otf": "font/otf", ".woff2": "font/woff2", ".tga": "image/x-tga" };
const srv = http.createServer((q, r) => {
  const u = decodeURIComponent(q.url.split("?")[0]);
  const f = u.startsWith("/states/") ? path.join(statesDir, u.slice(8)) : path.join(web, u === "/" ? "index.html" : u);
  fs.readFile(f, (e, d) => { if (e) { r.writeHead(404); return r.end(); } r.writeHead(200, { "Content-Type": T[path.extname(f).toLowerCase()] || "application/octet-stream", "Cache-Control": "no-store" }); r.end(d); });
});
(async () => {
  await new Promise(r => srv.listen(0, r));
  const port = srv.address().port;
  const files = fs.readdirSync(statesDir).filter(f => f.endsWith(".json") && !/^(nav|index)/.test(f) && (!only || only.split(",").some(x => f.includes(x)))).sort();
  fs.mkdirSync(outDir, { recursive: true });
  const edge = [process.env["ProgramFiles(x86)"] + "/Microsoft/Edge/Application/msedge.exe", process.env.ProgramFiles + "/Microsoft/Edge/Application/msedge.exe"].find(p => p && fs.existsSync(p));
  const b = await chromium.launch({ executablePath: edge, args: ["--force-color-profile=srgb", "--disable-lcd-text", "--font-render-hinting=none", "--disable-gpu"] });
  const pg = await b.newPage({ viewport: { width: W, height: H }, deviceScaleFactor: 1 });
  if (extraCss) await pg.addInitScript(x => document.addEventListener("DOMContentLoaded", () => { const s = document.createElement("style"); s.textContent = x; document.head.appendChild(s); }), extraCss);
  // same pixels every run: clock, performance.now and Math.random are fixed (pages with a time / a random pick differed between two runs)
  await pg.addInitScript(() => { const T = 1.7e12, D = Date; window.Date = class extends D { constructor(...a) { a.length ? super(...a) : super(T); } static now() { return T; } }; performance.now = () => 1000; let s = 1; Math.random = () => { s = (s * 16807) % 2147483647; return s / 2147483647; };
    const st = document.createElement("style"); st.textContent = "*,*::before,*::after{animation:none!important;transition:none!important;caret-color:transparent!important}"; document.documentElement.appendChild(st); });
  let n = 0, issues = 0;
  for (const f of files) {
    await pg.goto(`http://localhost:${port}/index.html?theme=${theme}&clean&state=/states/${f}`);
    await pg.waitForTimeout(700);
    await pg.evaluate(async () => { await document.fonts.ready; await Promise.all([...document.images].map(i => i.complete ? 0 : new Promise(r => { i.onload = i.onerror = r; }))); });
    await pg.waitForLoadState("networkidle").catch(() => {});
    await pg.waitForTimeout(500);
    await pg.addStyleTag({ content: "*,*::before,*::after{animation:none!important;transition:none!important;caret-color:transparent!important}" });
    await pg.waitForTimeout(150);
    // pages with late content (lists loaded by fetch, icons): shoot until two shots in a row are identical
    let shot = await pg.screenshot();
    for (let k = 0; k < 8; k++) { await pg.waitForTimeout(250); const again = await pg.screenshot(); if (again.equals(shot)) break; shot = again; }
    fs.writeFileSync(path.join(outDir, f.replace(".json", ".png")), shot);
    n++;
    if (check) {
      const m = await pg.evaluate(() => {
        const q = x => [...document.querySelectorAll(x)], shown = e => e.offsetParent !== null || getComputedStyle(e).position === "fixed";
        const name = e => e.dataset.item || e.getAttribute("item") || e.className;
        const W = innerWidth, H = innerHeight;
        return {
          unplaced: q(".mx-unplaced").filter(e => !e.hidden && shown(e)).map(name),
          emptyBars: q(".mxl-head,.mxl-foot").filter(b => !b.querySelector("[item].bound:not([hidden])") && getComputedStyle(b).backgroundColor !== "rgba(0, 0, 0, 0)").map(b => b.className),
          clipped: q(".g-item.w-text,.g-item.w-button,.g-item.w-tab").filter(e => shown(e) && e.scrollWidth > e.clientWidth + 2).map(name),
          outsidePanel: q(".mxl-body > .mxl-panel").flatMap(p => { const pr = p.getBoundingClientRect(); return q(".g-item").filter(e => p.contains(e) && shown(e) && !e.classList.contains("mxl-bg") && e.getBoundingClientRect().height > 0 && e.getBoundingClientRect().bottom > pr.bottom + 2).map(name); }),
          outside: q(".g-item").filter(e => { if (!shown(e)) return false; const r = e.getBoundingClientRect(); return r.width > 0 && (r.left < -2 || r.top < -2 || r.right > W + 2 || r.bottom > H + 2); }).map(name),
        };
      });
      const bad = Object.entries(m).filter(([, v]) => v.length);
      if (bad.length) { issues++; console.log(f.replace(".json", "") + ": " + bad.map(([k, v]) => k + " " + v.length + " (" + [...new Set(v)].slice(0, 4).join(", ") + ")").join("; ")); }
    }
  }
  await b.close(); srv.close();
  console.log(`${n} states of ${theme} -> ${outDir}` + (check ? `, ${issues} with findings` : ""));
  if (check && issues) process.exitCode = 1;
})();
