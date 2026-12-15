// Layout preview for theme work (no game needed): renders a recorded game page with a theme in headless Edge, at several window
// sizes, and checks the layout (elements outside the window, overlaps, clipped texts).
//
//   node tools/mxbui-shot.js --theme mxbui-original --state multi-world [--size 1920x1080,3440x1440,1280x1024] [--out DIR] [--wait 4500] [--no-audit]
//   ... [--scrollbars]          show scroll bars (hidden by default; own pages that scroll draw a themed one)
//   ... [--jobs N]              N browsers at once (default 3); a page is taken as soon as it is ready (loaded, fonts there, quiet
//                               for 400 ms) - --wait is only the upper limit. All 134 pages with --compare: about 80 s with 4 jobs.
//   ... [--translate map.json]  the game's texts replaced by { "English": "other" } (layout with longer texts)
//   node tools/mxbui-shot.js --list [text]          list the recorded pages (optionally only those containing text)
//
// --state: the file name or a part of it (first match; the same page can be rendered with several states by listing them: a,b).
// The page is served LIVE from web/ (no build step: edit themes/<name>/dialogs/*.html, run again). The recorded game states come from
// the editor build (tools\Build-Editor.ps1 -Out <repo>\_dev\editor, once; _dev is not in git).
// Output: DIR/<theme>__<state>__<w>x<h>.png and a report of the audit on stdout.
const http = require("http"), fs = require("fs"), path = require("path"), os = require("os"), cp = require("child_process");
const root = path.dirname(__dirname), web = path.join(root, "web");
const argv = process.argv.slice(2), opt = {};
for (let i = 0; i < argv.length; i++) { if (argv[i].startsWith("--")) { const k = argv[i].slice(2); const v = argv[i + 1] && !argv[i + 1].startsWith("--") ? argv[++i] : true; opt[k] = v; } }
const statesDir = opt.states || path.join(root, "_dev", "editor", "states");
if (!fs.existsSync(statesDir)) { console.error("no recorded states in " + statesDir + " - build them once: powershell tools\\Build-Editor.ps1 -Out " + path.join(root, "_dev", "editor")); process.exit(2); }
const all = fs.readdirSync(statesDir).filter((f) => f.endsWith(".json") && f !== "nav.json" && f !== "index.json");
if (opt.list) { all.filter((f) => opt.list === true || f.includes(String(opt.list))).forEach((f) => console.log(f)); process.exit(0); }
const theme = opt.theme || "mxbui-original", sizes = String(opt.size || "1920x1080,3440x1440").split(","), outDir = opt.out || path.join(root, "_dev", "shots");
const states = String(opt.state || "").split(",").map((s) => all.find((f) => f === s || f.includes(s))).filter(Boolean);
if (!states.length) { console.error("state not found: " + opt.state + " (node tools/mxbui-shot.js --list)"); process.exit(2); }
fs.mkdirSync(outDir, { recursive: true });
const mime = { ".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".json": "application/json", ".png": "image/png", ".jpg": "image/jpeg", ".svg": "image/svg+xml", ".wav": "audio/wav", ".woff2": "font/woff2", ".ttf": "font/ttf", ".otf": "font/otf", ".tga": "application/octet-stream", ".fnt": "application/octet-stream" };
const server = http.createServer((req, res) => {
  let p = decodeURIComponent(req.url.split("?")[0]);
  // /themes/ref-<name>/...: a frozen copy of an old theme as the reference of --compare (_dev/ref-themes, not shipped; e.g.
  // ref-original-mxbui = the theme mxbui-original was measured against before it replaced it)
  const refs = path.join(root, "_dev", "ref-themes");
  let f = p.startsWith("/states/") ? path.join(statesDir, p.slice(8)) : /^\/themes\/ref-/.test(p) ? path.join(refs, p.slice(8)) : path.join(web, p === "/" ? "index.html" : p);
  if (!path.resolve(f).startsWith(path.resolve(web)) && !path.resolve(f).startsWith(path.resolve(statesDir)) && !path.resolve(f).startsWith(path.resolve(refs))) { res.writeHead(403); return res.end(); }
  if (/theme\.flat\.css$|themes\/manifest\.json$/.test(p)) { res.writeHead(404); return res.end(); }   // (live: the chain's own files, no generated flat copies)
  fs.readFile(f, (e, d) => { if (e) { res.writeHead(404); return res.end(); }
    if (TR && p.startsWith("/states/")) {   // --translate: the game's texts in another language (as the game would send them)
      const walk = (o) => { if (Array.isArray(o)) o.forEach(walk); else if (o && typeof o === "object") for (const k in o) { if (k === "text" && typeof o[k] === "string" && TR[o[k].trim()]) o[k] = TR[o[k].trim()]; else walk(o[k]); } };
      try { const j = JSON.parse(d); walk(j); d = Buffer.from(JSON.stringify(j)); } catch (x) {}
    } res.writeHead(200, { "Content-Type": mime[path.extname(f).toLowerCase()] || "application/octet-stream", "Cache-Control": "no-store" }); res.end(d); });
});
// --translate map.json: { "English text": "other text" } - the recorded pages with the texts of another language (long texts: does the layout fit them?)
const TR = opt.translate ? JSON.parse(fs.readFileSync(opt.translate, "utf8")) : null;
const PREVIEW_BG = "body.preview.home-bg{background:#2a2c31 url(preview/menu-bg.jpg) center/cover no-repeat!important}body.preview.home-bg.bikes-bg{background-image:url(preview/bikes-bg.jpg)!important}body.preview.pit-bg{background:#2a2c31 url(preview/pit-bg.jpg) center/cover no-repeat!important}body.preview.gate-bg{background:#2a2c31 url(preview/gate-bg.jpg) center/cover no-repeat!important}body.preview #stage{background:none!important}";   // (preview only: the recorded game picture behind the page over the whole window, not only the 16:9 stage)
const AUDIT = `(function () {
  var W = innerWidth, H = innerHeight, out = { outside: [], overlap: [], clipped: [], auto: [], items: 0 };
  var items = Array.prototype.filter.call(document.querySelectorAll("#generic .g-dlg .g-item"), function (e) { return e.offsetParent !== null || getComputedStyle(e).position === "fixed"; });
  var name = function (e) { var d = e.closest(".g-dlg"); return (d ? d.dataset.name : "?") + "/" + (e.dataset.item || e.className); };
  var inter = [];
  items.forEach(function (e) {
    var r = e.getBoundingClientRect(); if (r.width < 2 || r.height < 2) return;
    if (e.parentElement && e.parentElement.classList.contains('tpl') && !e.hidden && !e.classList.contains('mx-inscroll')) out.auto.push(name(e) + " (no placeholder in the template: drawn at the game's old 16:9 position)");
    var kind = (e.className.match(/w-(\\w+)/) || [])[1] || ""; out.items++;
    if (r.left < -1 || r.top < -1 || r.right > W + 1 || r.bottom > H + 1) out.outside.push(name(e) + " [" + Math.round(r.left) + "," + Math.round(r.top) + "," + Math.round(r.right) + "," + Math.round(r.bottom) + "]");
    if (!/^(bitmap|dark|list)$/.test(kind) && !e.classList.contains("panel")) inter.push({ e: e, r: r, n: name(e), kind: kind });
    // a text that runs out of its element (it is cut at the element's edge or runs into the neighbour)
    var l = e.querySelector(":scope > .lbl, :scope > .spin-text > .lbl, :scope > .value > .lbl");
    if (l && kind !== "list" && !l.classList.contains("marquee") && l.textContent.trim()) { var lr = l.getBoundingClientRect(); if (lr.right > r.right + 3 || lr.left < r.left - 3) out.clipped.push(name(e) + " (" + Math.round(Math.max(lr.right - r.right, r.left - lr.left)) + " px: " + l.textContent.trim().slice(0, 30) + ")"); }
  });
  for (var i = 0; i < inter.length; i++) for (var j = i + 1; j < inter.length; j++) {
    var a = inter[i].r, b = inter[j].r, w = Math.min(a.right, b.right) - Math.max(a.left, b.left), h = Math.min(a.bottom, b.bottom) - Math.max(a.top, b.top);
    if (w > 3 && h > 3 && !inter[i].e.contains(inter[j].e) && !inter[j].e.contains(inter[i].e)) out.overlap.push(inter[i].n + " x " + inter[j].n + " (" + Math.round(w) + "x" + Math.round(h) + " px)");
  }
  return JSON.stringify(out);
})()`;
// Ready instead of a fixed pause: the page has loaded, its fonts are there, the dialogs are drawn and nothing has changed for QUIET ms
// (then the textfit / flow passes are done too) - at most --wait ms (default 4500, the old fixed pause). --jobs N: N browsers at once.
const QUIET = 400, CAP = +opt.wait || 4500, JOBS = Math.max(1, Math.min(8, +opt.jobs || 3));
const READY = (tok) => `(function(){if(location.href.indexOf(${JSON.stringify(tok)})<0)return "";var w=window;if(!w.__mxq){w.__mxq={t:performance.now()};new MutationObserver(function(){w.__mxq.t=performance.now()}).observe(document.documentElement,{subtree:true,childList:true,attributes:true,characterData:true})}var g=document.getElementById("generic");return JSON.stringify({rs:document.readyState,f:document.fonts?document.fonts.status:"loaded",n:g?g.querySelectorAll(".g-dlg").length:0,q:performance.now()-w.__mxq.t})})()`;
const edge = ["C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe", "C:\\Program Files\\Microsoft\\Edge\\Application\\msedge.exe"].find((p) => fs.existsSync(p));
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
async function browser() {   // one headless Edge with its own profile (a background tab would be throttled - separate browsers are not)
  const prof = fs.mkdtempSync(path.join(os.tmpdir(), "mxbui-shot-"));
  const proc = cp.spawn(edge, ["--headless=new", "--remote-debugging-port=0", "--user-data-dir=" + prof, "--disable-gpu"].concat(opt.scrollbars ? [] : ["--hide-scrollbars"], ["--force-device-scale-factor=1", "about:blank"]), { stdio: "ignore" });
  const close = () => { try { cp.execSync("taskkill /T /F /PID " + proc.pid, { stdio: "ignore" }); } catch (e) {} try { fs.rmSync(prof, { recursive: true, force: true }); } catch (e) {} };
  let port = 0; for (let i = 0; i < 80 && !port; i++) { await sleep(150); try { port = +fs.readFileSync(path.join(prof, "DevToolsActivePort"), "utf8").split("\n")[0]; } catch (e) {} }
  if (!port) { close(); throw new Error("Edge did not start"); }
  const pg = (await (await fetch("http://127.0.0.1:" + port + "/json")).json()).find((t) => t.type === "page");
  const ws = new WebSocket(pg.webSocketDebuggerUrl); let id = 0; const pend = {};
  await new Promise((r) => (ws.onopen = r));
  ws.onmessage = (e) => { const m = JSON.parse(e.data); if (m.id && pend[m.id]) { pend[m.id](m); delete pend[m.id]; } };
  const send = (method, params = {}) => new Promise((r) => { const i = ++id; pend[i] = r; ws.send(JSON.stringify({ id: i, method, params })); });
  await send("Network.enable"); await send("Network.setCacheDisabled", { cacheDisabled: true });
  return { send, close: () => { try { ws.close(); } catch (e) {} close(); } };
}
let capped = 0;
async function open(send, url) {   // navigate and wait until the page is ready (see READY)
  const tok = "t=" + Date.now() + Math.random().toString(36).slice(2, 7);
  await send("Page.navigate", { url: url + "&" + tok });
  const t0 = Date.now();
  for (;;) {
    await sleep(100);
    const r = await send("Runtime.evaluate", { expression: READY(tok), returnByValue: true });
    let v = null; try { v = JSON.parse((r.result && r.result.result && r.result.result.value) || "null"); } catch (e) {}
    if (v && v.rs === "complete" && v.f === "loaded" && v.n > 0 && v.q >= QUIET) return;
    if (Date.now() - t0 >= CAP) { capped++; return; }
  }
}
(async () => {
  await new Promise((r) => server.listen(0, "127.0.0.1", r));
  const base = "http://127.0.0.1:" + server.address().port;
  if (!edge) throw new Error("Microsoft Edge not found");
  const page = (th, st) => base + "/index.html?clean&theme=" + th + "&state=" + encodeURIComponent("/states/" + st);
  const work = []; for (const st of states) for (const sz of sizes) work.push([st, sz]);
  const t0 = Date.now();
  async function one(send, st, sz, log) {
      const [w, h] = sz.split("x").map(Number);
      await send("Emulation.setDeviceMetricsOverride", { width: w, height: h, deviceScaleFactor: 1, mobile: false });
      if (opt.ls) {   // --ls key=value[,key=value]: set localStorage entries (settings) and load the page again
        await open(send, page(theme, st));
        for (const kv of String(opt.ls).split(",")) { const i = kv.indexOf("="); await send("Runtime.evaluate", { expression: "localStorage.setItem(" + JSON.stringify(kv.slice(0, i)) + "," + JSON.stringify(kv.slice(i + 1)) + ")" }); }
      }
      await open(send, page(theme, st));
      await send("Runtime.evaluate", { expression: "(function(){var s=document.createElement('style');s.textContent=" + JSON.stringify(PREVIEW_BG) + ";document.head.appendChild(s)})()" });
      if (opt.eval) {   // --eval "<expression>": run it in the page and print the result (measurements)
        const ev = await send("Runtime.evaluate", { expression: String(opt.eval), returnByValue: true, awaitPromise: true });
        log("  eval " + sz + ": " + (ev.result && ev.result.result ? (typeof ev.result.result.value === "string" ? ev.result.result.value : JSON.stringify(ev.result.result.value)) : JSON.stringify(ev)));
      }
      const file = path.join(outDir, theme + "__" + st.replace(/\.json$/, "") + "__" + sz + ".png");
      const shot = await send("Page.captureScreenshot", { format: "png" });
      fs.writeFileSync(file, Buffer.from(shot.result.data, "base64"));
      log("shot " + file);
      if (!opt["no-audit"]) {
        const a = await send("Runtime.evaluate", { expression: AUDIT, returnByValue: true });
        const r = JSON.parse(a.result.result.value);
        log("  audit " + sz + ": " + r.items + " items; outside the window: " + r.outside.length + "; overlaps: " + r.overlap.length + "; clipped labels: " + r.clipped.length + "; WITHOUT PLACEHOLDER: " + r.auto.length);
        r.auto.slice(0, 20).forEach((s) => log("    no placeholder: " + s));
        r.outside.slice(0, 12).forEach((s) => log("    outside: " + s)); r.overlap.slice(0, 12).forEach((s) => log("    overlap: " + s)); r.clipped.slice(0, 12).forEach((s) => log("    clipped: " + s));
      }
      if (opt.compare) {   // --compare <theme>: the same page in that theme (MXB-UI's themes: ref-original-mxbui, the frozen old theme in _dev/ref-themes), then a difference image + the share of differing pixels
        await open(send, page(opt.compare, st));
        await send("Runtime.evaluate", { expression: "(function(){var s=document.createElement('style');s.textContent=" + JSON.stringify(PREVIEW_BG) + ";document.head.appendChild(s)})()" });
        const ref = await send("Page.captureScreenshot", { format: "png" });
        fs.writeFileSync(file.replace(/\.png$/, "__ref-" + opt.compare + ".png"), Buffer.from(ref.result.data, "base64"));
        await send("Page.navigate", { url: "about:blank" }); await sleep(150);
        const dexpr = "(async function(){var L=function(b){return new Promise(function(r){var i=new Image();i.onload=function(){r(i)};i.src='data:image/png;base64,'+b})};var a=await L(" + JSON.stringify(shot.result.data) + "),b=await L(" + JSON.stringify(ref.result.data) + ");var w=a.width,h=a.height;var c=document.createElement('canvas');c.width=w;c.height=h;var x=c.getContext('2d',{willReadFrequently:true});x.drawImage(a,0,0);var A=x.getImageData(0,0,w,h);x.clearRect(0,0,w,h);x.drawImage(b,0,0);var B=x.getImageData(0,0,w,h);var o=x.createImageData(w,h),n=0,rows={};for(var i=0;i<A.data.length;i+=4){var d=Math.abs(A.data[i]-B.data[i])+Math.abs(A.data[i+1]-B.data[i+1])+Math.abs(A.data[i+2]-B.data[i+2]);if(d>60){n++;o.data[i]=255;o.data[i+1]=0;o.data[i+2]=0;o.data[i+3]=255;var y=((i/4)/w)|0;rows[y>>5]=(rows[y>>5]||0)+1}else{var g=(B.data[i]+B.data[i+1]+B.data[i+2])/3*0.35+40;o.data[i]=o.data[i+1]=o.data[i+2]=g;o.data[i+3]=255}}x.putImageData(o,0,0);return JSON.stringify({pct:100*n/(w*h),png:c.toDataURL('image/png').split(',')[1],rows:rows})})()";
        const dr = await send("Runtime.evaluate", { expression: dexpr, awaitPromise: true, returnByValue: true });
        const d = JSON.parse(dr.result.result.value);
        const dfile = file.replace(/\.png$/, "__diff-vs-" + opt.compare + ".png"); fs.writeFileSync(dfile, Buffer.from(d.png, "base64"));
        const worst = Object.entries(d.rows).sort((u, v) => v[1] - u[1]).slice(0, 4).map(([k, v]) => "y~" + (k * 32) + "-" + (k * 32 + 31) + ":" + v).join(" ");
        log("  compare " + sz + " vs " + opt.compare + ": " + d.pct.toFixed(2) + " % of the pixels differ (red in " + dfile + ")   most in rows " + worst);
      }
  }
  // the work is shared by JOBS browsers; the lines of one page are printed together (one job: the old order)
  let next = 0;
  const jobs = Math.min(JOBS, work.length);
  await Promise.all(Array.from({ length: jobs }, async () => {
    const b = await browser();
    try {
      while (next < work.length) {
        const [st, sz] = work[next++], lines = [];
        try { await one(b.send, st, sz, (l) => lines.push(l)); } catch (e) { lines.push("  ERROR " + st + " " + sz + ": " + (e && e.message || e)); }
        console.log(lines.join("\n"));
      }
    } finally { b.close(); }
  }));
  server.close();
  console.error("done: " + work.length + " page(s) in " + ((Date.now() - t0) / 1000).toFixed(1) + " s with " + jobs + " browser(s)" + (capped ? "; " + capped + " load(s) not quiet within " + CAP + " ms (taken as they were)" : ""));
})().catch((e) => { console.error(String(e && e.stack || e)); process.exit(1); });
