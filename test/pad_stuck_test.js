// Pad hold / release test for web/nav.js (run: node test/pad_stuck_test.js, needs playwright).
// Simulates the plugin's pad messages ("b" bits, "h" heartbeats) with a fake clock and checks that a held direction / the right stick stop
// scrolling when the release message is lost (the old behaviour: endless scrolling in lists), and that normal holds still work.
const { chromium } = require("playwright");
const path = require("path");
const PAD = { down: 0x2, rsdown: 0x800000 };
(async () => {
  const br = await chromium.launch();
  const pg = await br.newPage();
  await pg.clock.install({ time: 0 });
  await pg.setContent("<body></body>");
  await pg.evaluate(() => {
    window.marks = 0; window.sends = 0;
    window.MXBGeneric = { openPull: () => ({ mark: () => { window.marks++; } }) };   // an open dropdown list: every scroll step = one mark()
  });
  await pg.addScriptTag({ path: path.join(__dirname, "..", "web", "nav.js") });
  await pg.evaluate(() => window.MXBNav.init({ send: () => { window.sends++; } }));
  const marks = () => pg.evaluate(() => window.marks);
  let fail = 0;
  const check = (name, ok, info) => { console.log((ok ? "ok   " : "FAIL ") + name + (info !== undefined ? "  (" + info + ")" : "")); if (!ok) fail = 1; };
  const beat = (bits) => pg.evaluate((b) => window.MXBNav.padBeat(b), bits);
  const pad = (bits) => pg.evaluate((b) => window.MXBNav.pad(b, true), bits);
  const heartbeats = async (bits, ms) => { for (let t = 0; t < ms; t += 80) { await pg.clock.runFor(80); await beat(bits); } };

  // 1. right stick held with heartbeats: scrolls; released with a message: stops
  await pad(PAD.rsdown); await heartbeats(PAD.rsdown, 800);
  let m1 = await marks(); check("stick held scrolls", m1 >= 6, m1);
  await pad(0); await pg.clock.runFor(1000);
  check("stick released stops", (await marks()) <= m1 + 1, (await marks()) - m1);

  // 2. right stick pushed, then the release message is LOST (no more messages at all): must stop by itself
  const m2 = await marks();
  await pad(PAD.rsdown); await heartbeats(PAD.rsdown, 400);
  await pg.clock.runFor(5000);
  const m2b = await marks();
  await pg.clock.runFor(5000);
  check("lost release: scrolling stops", (await marks()) === m2b, "steps after 5 s of silence: " + ((await marks()) - m2b));
  check("lost release: not endless in the first 2 s", m2b - m2 < 40, m2b - m2);

  // 3. a late heartbeat of the still held stick after a stall does not restart scrolling
  const m3 = await marks();
  await beat(PAD.rsdown); await pg.clock.runFor(500);
  check("late beat after stall: no restart", (await marks()) === m3, (await marks()) - m3);
  await pad(0);
  // ... and a real new push works again
  await pad(PAD.rsdown); await pg.clock.runFor(300); await pad(0);
  check("new push after that scrolls", (await marks()) > m3);

  // 4. D-pad hold repeat (dropdown open: down = mark): repeats while heartbeats arrive, stops on release, stops without heartbeats
  const m4 = await marks();
  await pad(PAD.down); await heartbeats(PAD.down, 1200);
  check("d-pad hold repeats", (await marks()) - m4 >= 5, (await marks()) - m4);
  await pad(0); const m4b = await marks(); await pg.clock.runFor(1000);
  check("d-pad release stops", (await marks()) === m4b);
  await pad(PAD.down); await heartbeats(PAD.down, 400); const m4c = await marks();
  await pg.clock.runFor(5000);
  check("d-pad lost release: stops", (await marks()) - m4c <= 3, (await marks()) - m4c);
  await br.close();
  process.exit(fail);
})();
