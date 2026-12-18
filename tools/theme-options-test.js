// Offline test of the theme options (web/themeopts.js, web/themes/README.md "Theme options"): a temporary theme with every option type is
// created, good and bad values are applied and what reaches the CSS is checked; the Customize dialog is opened (page 1 and 2, reset);
// the original themes must not offer any option. Needs playwright-core and Microsoft Edge like tools/theme-shots.js. Exit code 1 on a failure.
//   node tools/theme-options-test.js [--shots <dir>]
const http = require("http"), fs = require("fs"), path = require("path");
let chromium; try { chromium = require("playwright-core").chromium; } catch (e) { chromium = require(path.join(process.env.MXBUI_PW || "C:/tmp/pwtest/node_modules", "playwright-core")).chromium; }
const web = path.join(__dirname, "..", "web");
const settings = (() => { try { return JSON.parse(fs.readFileSync(path.join(__dirname, "..", "local.settings.json"), "utf8")); } catch (e) { return {}; } })();
const statesDir = path.join(settings.siteRoot || "C:/HomeServer/Tools/mxb-ui-release", "editor", "states");
const si = process.argv.indexOf("--shots"), shots = si > 0 ? process.argv[si + 1] : "";
const THEME = "_opttest", themeDir = path.join(web, "themes", THEME), imgDir = path.join(web, "theme-images", THEME);
const T = { ".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".json": "application/json", ".png": "image/png", ".jpg": "image/jpeg", ".svg": "image/svg+xml", ".ttf": "font/ttf", ".otf": "font/otf", ".woff2": "font/woff2" };
let fails = 0;
const check = (name, ok, extra) => { console.log((ok ? "ok    " : "FAIL  ") + name + (extra ? " - " + extra : "")); if (!ok) fails++; };

function png64() {   // a 64 x 64 PNG made by hand (no packages)
  const zlib = require("zlib"), crc = (b) => { let c, t = []; for (let n = 0; n < 256; n++) { c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c >>> 0; } let r = 0xffffffff; for (const x of b) r = t[(r ^ x) & 255] ^ (r >>> 8); return (r ^ 0xffffffff) >>> 0; };
  const chunk = (type, data) => { const len = Buffer.alloc(4); len.writeUInt32BE(data.length); const td = Buffer.concat([Buffer.from(type), data]); const c = Buffer.alloc(4); c.writeUInt32BE(crc(td)); return Buffer.concat([len, td, c]); };
  const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(64, 0); ihdr.writeUInt32BE(64, 4); ihdr[8] = 8; ihdr[9] = 2;
  const row = Buffer.concat([Buffer.from([0]), Buffer.from(Array(64).fill([40, 120, 200]).flat())]);
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", ihdr), chunk("IDAT", zlib.deflateSync(Buffer.concat(Array(64).fill(row)))), chunk("IEND", Buffer.alloc(0))]);
}
function setup() {
  fs.mkdirSync(themeDir, { recursive: true }); fs.mkdirSync(imgDir, { recursive: true });
  fs.writeFileSync(path.join(imgDir, "pic.png"), png64());
  fs.writeFileSync(path.join(themeDir, "theme.css"), '@import url("../mxbui-original/theme.css");\n.mxl-panel { background-image: var(--opt-bg, none) !important; background-size: cover; }\n');
  fs.writeFileSync(path.join(themeDir, "theme.json"), JSON.stringify({ extends: "mxbui-original", description: "temporary test theme", author: "test", version: "0", game: "beta21", options: [
    { id: "panel", type: "color", label: "Panel colour", group: "Colours", var: "--mx-panel", default: "#b8aa9ef0" },
    { id: "accent", type: "color", label: "Accent", group: "Colours", var: "--opt-accent", default: "#e0102b" },
    { id: "radius", type: "number", label: "Corner radius", group: "Shape", var: "--mx-round", min: 0, max: 16, step: 2, unit: "u", default: 6 },
    { id: "density", type: "choice", label: "Density", group: "Shape", var: "--opt-density", choices: [{ value: "cosy", label: "Cosy" }, { value: "tight", label: "Tight" }], default: "cosy" },
    { id: "bg", type: "image", label: "Panel picture", group: "Pictures", var: "--opt-bg" },
    { id: "extra", type: "color", label: "Extra colour", var: "--opt-extra", default: "#00aa00" },
    { id: "evil", type: "color", label: "Bad variable", var: "color: red; } body { display:none" },
    { id: "nope", type: "script", label: "Bad type", var: "--opt-nope" }
  ] }, null, 1));
}
function cleanup() { fs.rmSync(themeDir, { recursive: true, force: true }); fs.rmSync(path.join(web, "theme-images"), { recursive: true, force: true }); }

const srv = http.createServer((q, r) => {
  const u = decodeURIComponent(q.url.split("?")[0]);
  const f = u.startsWith("/states/") ? path.join(statesDir, u.slice(8)) : path.join(web, u === "/" ? "index.html" : u);
  fs.readFile(f, (e, d) => { if (e) { r.writeHead(404); return r.end(); } r.writeHead(200, { "Content-Type": T[path.extname(f).toLowerCase()] || "application/octet-stream" }); r.end(d); });
});
(async () => {
  setup();
  try {
    await new Promise(r => srv.listen(0, r)); const port = srv.address().port;
    const edge = [process.env["ProgramFiles(x86)"] + "/Microsoft/Edge/Application/msedge.exe", process.env.ProgramFiles + "/Microsoft/Edge/Application/msedge.exe"].find(p => p && fs.existsSync(p));
    const b = await chromium.launch({ executablePath: edge }), ctx = await b.newContext({ viewport: { width: 1920, height: 1080 } }), pg = await ctx.newPage();
    const errs = []; pg.on("pageerror", e => errs.push(e.message));
    const go = async (theme) => { await pg.goto(`http://localhost:${port}/index.html?theme=${theme}&clean&state=/states/138-home-settings-idd-mxbui-options.json`); await pg.waitForTimeout(1800); };
    const cv = n => pg.evaluate(n => getComputedStyle(document.documentElement).getPropertyValue(n).trim(), n);
    const val = (id) => pg.evaluate(id => MXBThemeOpts.value(id), id);
    const set = (id, v) => pg.evaluate(([id, v]) => MXBThemeOpts.set(id, v), [id, v]);

    await go(THEME);
    const ids = await pg.evaluate(() => MXBThemeOpts.options().map(o => o.id));
    check("declared options are read (bad variable / bad type rejected)", JSON.stringify(ids) === JSON.stringify(["panel", "accent", "radius", "density", "bg", "extra"]), ids.join(","));
    await set("accent", "#FF00AA"); check("color applies", (await cv("--opt-accent")) === "#ff00aa", await cv("--opt-accent"));
    check("a colour with CSS text is refused and changes nothing", (await set("accent", "red;}")) === false && (await val("accent")) === "#ff00aa" && (await cv("--opt-accent")) === "#ff00aa");
    await set("panel", "#123"); check("short colour #RGB accepted", (await val("panel")) === "#123");
    await set("radius", 99); check("number is clamped to max and written in template units", (await val("radius")) === "16" && /^calc\(16 \* /.test(await cv("--mx-round")), await cv("--mx-round"));
    check("a non-number is refused and changes nothing", (await set("radius", "abc")) === false && (await val("radius")) === "16");
    check("a choice outside the declared ones is refused", (await set("density", "evil")) === false && (await val("density")) === undefined);
    await set("density", "tight"); check("declared choice applies", (await cv("--opt-density")) === "tight");
    for (const bad of ["../../x.png", "http://evil/x.png", "a/b.png", "x.exe", "x.png;}", "data:image/png;base64,AAAA"]) { await set("bg", bad); check("image value refused: " + bad, (await val("bg")) === undefined); }
    await set("bg", "pic.png"); const bgv = await cv("--opt-bg"); check("image becomes a url() inside theme-images/<theme>/", /^url\("theme-images\/_opttest\/pic\.png"\)$/.test(bgv), bgv);
    check("an undeclared id is ignored", (await set("evil", "#fff")) === false && (await set("unknown", "#fff")) === false);
    const style = await pg.evaluate(() => document.getElementById("mx-user-theme").textContent);
    check("everything is in the layer mxl.user, every declaration !important", /^@layer mxl\.user \{ :root \{ .* \} \}$/.test(style) && style.replace(/^@layer mxl\.user \{ :root \{ | \} \}$/g, "").split("; ").every(x => /!important;?$/.test(x)), style.slice(0, 140));
    check("the stored values are JSON under mxbui.theme.opt.<theme>", await pg.evaluate(() => { try { const j = JSON.parse(localStorage.getItem("mxbui.theme.opt._opttest")); return j && j.accent === "#ff00aa" && j.density === "tight"; } catch (e) { return false; } }));
    await pg.reload(); await pg.waitForTimeout(1500);
    check("values survive a reload", (await cv("--opt-density")) === "tight" && /^calc\(16/.test(await cv("--mx-round")));

    // the dialog
    await set("accent", "#ff00aa");
    await pg.evaluate(() => MXBThemeOpts.open()); await pg.waitForTimeout(1200);
    const vis = () => pg.evaluate(() => { const d = document.querySelector('.g-dlg[data-name="idd_mxbui_themeopts"]'); return !!d && getComputedStyle(d).visibility !== "hidden" && !!d.querySelector(".pop-box"); });
    check("the Customize dialog is shown", await vis());
    const names = () => pg.evaluate(() => [...document.querySelectorAll('.g-dlg[data-name="idd_mxbui_themeopts"] .g-item')].map(e => e.dataset.item));
    let n1 = await names(); check("page 1 has the first four options", ["mx_to_panel", "mx_to_accent", "mx_to_radius", "mx_to_density"].every(x => n1.includes(x)), n1.filter(x => /^mx_to_/.test(x)).join(","));
    if (shots) { fs.mkdirSync(shots, { recursive: true }); await pg.screenshot({ path: path.join(shots, "options-page1.png") }); }
    await pg.evaluate(() => { const b = [...document.querySelectorAll(".g-item")].find(e => e.dataset.item === "mx_to_page"); b && b.click(); }); await pg.waitForTimeout(800);
    let n2 = await names(); check("page 2 shows the rest", n2.includes("mx_to_bg") && n2.includes("mx_to_extra"), n2.filter(x => /^mx_to_/.test(x)).join(","));
    if (shots) await pg.screenshot({ path: path.join(shots, "options-page2.png") });
    await pg.evaluate(() => { const b = [...document.querySelectorAll(".g-item")].find(e => e.dataset.item === "mx_to_reset"); b && b.click(); }); await pg.waitForTimeout(800);
    check("Reset all clears every value and the CSS", (await val("density")) === undefined && (await pg.evaluate(() => document.getElementById("mx-user-theme").textContent)) === "" && (await cv("--opt-density")) === "");
    await pg.evaluate(() => { const b = [...document.querySelectorAll(".g-item")].find(e => e.dataset.item === "mx_to_close"); b && b.click(); }); await pg.waitForTimeout(600);
    check("Close hides the dialog", !(await pg.evaluate(() => !!document.querySelector('.g-dlg[data-name="idd_mxbui_themeopts"]'))));

    // the picture list from the plugin (the message of src/htmlui.cpp ThemeImagesMessage)
    await pg.evaluate(() => { MXBThemeOpts.msg({ type: "themeimgs", theme: "_opttest", files: [{ name: "pic.png", size: 10 }, { name: "../evil.png", size: 5 }, { name: "ok one.jpg", size: 5 }, { name: "bad.exe", size: 1 }] }); MXBThemeOpts.open(); });
    await pg.waitForTimeout(800);
    check("only plain picture file names of the plugin's list are used", await pg.evaluate(() => JSON.stringify(MXBThemeOpts.files().map(f => f.name)) === JSON.stringify(["pic.png", "ok one.jpg"])), await pg.evaluate(() => JSON.stringify(MXBThemeOpts.files().map(f => f.name))));

    // switching the theme: another theme's options do not leak
    await go("original"); check("original declares no options and writes no CSS", !(await pg.evaluate(() => MXBThemeOpts.has())) && (await pg.evaluate(() => (document.getElementById("mx-user-theme") || { textContent: "" }).textContent)) === "");
    await go("original-html"); check("original-html declares no options", !(await pg.evaluate(() => MXBThemeOpts.has())));
    await go("mxbui-original"); check("mxbui-original declares no options and has no leftover from the test theme", !(await pg.evaluate(() => MXBThemeOpts.has())) && (await cv("--opt-density")) === "");
    check("no page error", errs.length === 0, errs.join(" | "));
    await b.close();
  } finally { srv.close(); cleanup(); }
  console.log(fails ? fails + " check(s) failed" : "all checks passed");
  process.exit(fails ? 1 : 0);
})().catch(e => { try { cleanup(); } catch (x) {} console.error(e); process.exit(2); });
