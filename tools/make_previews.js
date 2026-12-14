// Theme previews: three views of every theme - main menu, settings, bike selection - rendered by the real
// runtime (the published UI editor's runtime with recorded game states) at 1600 x 900 and saved as
//   web/themes/<theme>/preview-1.jpg .. preview-3.jpg (640 x 360) and preview.png (= the main menu, for older code).
// Needs an Edge / Chrome with --remote-debugging-port (tools/Make-ThemePreviews.ps1 starts one).
//   node tools/make_previews.js <runtimeBaseUrl> <cdpPort> [theme ...]
const path = require("path"), fs = require("fs");
const [base, port, ...only] = process.argv.slice(2);
const root = path.dirname(__dirname), web = path.join(root, "web");
const VIEWS = [   // (editor states: tools/editor_states.py)
  ["main menu", "01-home-main-menu-main-menu.json"],
  ["settings", "08-home-settings-idd-graphic-options.json"],
  ["bike selection", "16-home-bike-choose-idd-bikechoose.json"]
];
const ALIASES = /^(dark|original-improved|original-mxbui|dark-mxbui|mxbui)$/;   // old names that point to another theme (themes/<name>/ALIAS)
(async () => {
  const themes = only.length ? only : JSON.parse(fs.readFileSync(path.join(web, "themes", "index.json"), "utf8")).filter((t) => !ALIASES.test(t));
  const list = await (await fetch("http://127.0.0.1:" + port + "/json")).json();
  const pg = list.find((t) => t.type === "page");
  const ws = new WebSocket(pg.webSocketDebuggerUrl); let id = 0; const pend = {};
  await new Promise((r) => (ws.onopen = r));
  ws.onmessage = (e) => { const m = JSON.parse(e.data); if (m.id && pend[m.id]) { pend[m.id](m); delete pend[m.id]; } };
  const send = (method, params = {}) => new Promise((r) => { const i = ++id; pend[i] = r; ws.send(JSON.stringify({ id: i, method, params })); });
  const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
  await send("Network.enable"); await send("Network.setCacheDisabled", { cacheDisabled: true });
  await send("Emulation.setDeviceMetricsOverride", { width: 1600, height: 900, deviceScaleFactor: 1, mobile: false });
  for (const t of themes) {
    const dir = path.join(web, "themes", t);
    if (!fs.existsSync(path.join(dir, "theme.css"))) { console.log("skip (no theme.css):", t); continue; }
    for (let v = 0; v < VIEWS.length; v++) {
      const url = base + "index.html?clean&theme=" + t + "&state=" + encodeURIComponent("../states/" + VIEWS[v][1] + "?x=" + Date.now());
      await send("Page.navigate", { url }); await sleep(4500);   // fonts, sprites, templates
      const clip = { x: 0, y: 0, width: 1600, height: 900, scale: 0.4 };
      const r = await send("Page.captureScreenshot", { format: "jpeg", quality: 82, clip });   // (JPEG: a third of the PNG size - they travel in every update)
      const buf = Buffer.from(r.result.data, "base64");
      fs.writeFileSync(path.join(dir, "preview-" + (v + 1) + ".jpg"), buf);
      if (v === 0) { const p = await send("Page.captureScreenshot", { format: "png", clip }); fs.writeFileSync(path.join(dir, "preview.png"), Buffer.from(p.result.data, "base64")); }
      console.log(t, "preview-" + (v + 1), "(" + VIEWS[v][0] + ")", buf.length, "bytes");
    }
  }
  ws.close();
})().catch((e) => { console.error(e); process.exit(1); });
