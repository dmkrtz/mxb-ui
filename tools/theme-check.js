// npm run theme:check - measures the two mxbui themes in three window shapes (16:9, 4:3, 21:9) and in the theme's own panel mode plus `fill`
// (items without placeholder, bars without content, clipped texts, items outside the window or their panel). Exit code 1 on any finding.
//   node tools/theme-check.js [--quick]      --quick: 16:9 and the theme's own mode only
const { spawnSync } = require("child_process"), path = require("path");
const quick = process.argv.includes("--quick");
const themes = ["mxbui-original", "mxbui-dark"], sizes = quick ? ["1920x1080"] : ["1920x1080", "1280x960", "2560x1080"];
const modes = quick ? [["theme", ""]] : [["theme", ""], ["fill", ":root:root{--content-fit:fill}"]];
let bad = 0;
for (const t of themes) for (const sz of sizes) for (const [m, css] of modes) {
  const out = path.join(__dirname, "..", "_dev", "shots", "check", t, sz, m);
  const a = [path.join(__dirname, "theme-shots.js"), t, out, "--check", "--size", sz].concat(css ? ["--css", css] : []);
  console.log(`== ${t} ${sz} ${m}`);
  const r = spawnSync(process.execPath, a, { stdio: "inherit" });
  if (r.status) bad++;
}
console.log(bad ? `${bad} run(s) with findings` : "no findings");
process.exit(bad ? 1 : 0);
