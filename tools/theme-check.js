// npm run theme:check - measures the two mxbui themes in three window shapes (16:9, 4:3, 21:9) and in the theme's own panel mode plus `fill`
// (items without placeholder, bars without content, clipped texts, items outside the window or their panel); `--anchor: block` and `fill` on the pages where they matter. Exit code 1 on any finding.
//   node tools/theme-check.js [--quick] [--themes a,b]      --quick: 16:9 and the theme's own mode only
const { spawnSync } = require("child_process"), path = require("path");
const quick = process.argv.includes("--quick");
const ti = process.argv.indexOf("--themes"), themes = ti > 0 ? process.argv[ti + 1].split(",") : ["mxbui-original", "mxbui-dark"], sizes = quick ? ["1920x1080"] : ["1920x1080", "1280x960", "2560x1080"];
// every state in the theme's own settings; the other switches on the pages where they matter (panels, confirmation cards, main menu, pit pages)
const SUBSET = "01-home-main-menu,02-home-profiles,22-pit-setup-idd-garage-general,32-home-hostsetup,34-chat-pit-multi-pit-idd-race-info,75-,76-,77-,78-,79-,95-pit-time-trial-idd-trainer-overwrite,19-pit-time-trial-idd-laps,140-home,07-home-main-menu-exit-confirm,143-home,145-home,146-home";
const modes = quick ? [["theme", "", ""]] : [["theme", "", ""], ["fill", ":root:root{--content-fit:fill}", SUBSET], ["anchor-block", ":root:root{--anchor:block}", SUBSET]];
let bad = 0;
for (const t of themes) for (const sz of sizes) for (const [m, css, only] of modes) {
  const out = path.join(__dirname, "..", "_dev", "shots", "check", t, sz, m);
  const a = [path.join(__dirname, "theme-shots.js"), t, out, "--check", "--size", sz].concat(css ? ["--css", css] : [], only ? ["--only", only] : []);
  console.log(`== ${t} ${sz} ${m}`);
  const r = spawnSync(process.execPath, a, { stdio: "inherit" });
  if (r.status) bad++;
}
if (!quick) {   // the theme options (web/themeopts.js): a temporary theme with every option type, good and bad values
  console.log("== theme options");
  if (spawnSync(process.execPath, [path.join(__dirname, "theme-options-test.js")], { stdio: "inherit" }).status) bad++;
}
console.log(bad ? `${bad} run(s) with findings` : "no findings");
process.exit(bad ? 1 : 0);
