// MXB-UI's own menu sounds ("modern", themes mxbui-original / mxbui-dark) as WAV files: web/sounds/mxbui_<kind>.wav
//   node tools/make_sounds.js
// The game plays them itself like its own UI samples (plugin: OwnUiSample loads them into the game's sample table in memory - no file is written), so they run through
// the game's sound output and follow Settings > Sound > UI (every sound through the game's channel).
// The sounds are the old UI's (handoff sound.js): short oscillator sweeps with an exponential envelope, 44.1 kHz 16 bit mono.
"use strict";
const fs = require("fs"), path = require("path");
const RATE = 44100;
// Loudness like the game's own UI samples ("match the volume of the original sounds"). Measured in the game
// (test/audiopeak.exe, same steps, theme original vs original-mxbui): the game plays every UI sample with the same gain, so
// the file's peak decides. Game samples: click (ui_button_click) 0.0816, tab (ui_tab) 0.1016 at a gain of 0.1034 -> file
// peaks 0.79 / 0.98. Hover, dropdown and slider: provisional with the click's factor until the game's hover is measured.
const PEAK = { click: 0.79, tab: 0.98, hover: 0.149, open: 0.307, tick: 0.118 };
const OUT = path.join(path.dirname(__dirname), "web", "sounds");

// one tone: frequency f0 -> f1 (exponential) over dur s, gain up to v in 4 ms and down exponentially, starting at `at` s
function tone(buf, type, f0, f1, dur, v, at) {
  at = at || 0;
  const start = Math.round(at * RATE), n = Math.round((dur + 0.02) * RATE);
  let ph = 0;
  for (let i = 0; i < n && start + i < buf.length; i++) {
    const t = i / RATE;
    const f = t < dur ? f0 * Math.pow(f1 / f0, t / dur) : f1;
    const g = t < 0.004 ? 0.0001 * Math.pow(v / 0.0001, t / 0.004) : t < dur ? v * Math.pow(0.0001 / v, (t - 0.004) / (dur - 0.004)) : 0;
    ph += f / RATE; ph -= Math.floor(ph);
    const s = type === "sine" ? Math.sin(2 * Math.PI * ph) : 1 - 4 * Math.abs(ph - 0.5);   // triangle
    buf[start + i] += s * g;
  }
}
const SOUNDS = {
  hover: (b) => tone(b, "sine", 2400, 1700, 0.03, 0.05),
  tick: (b) => tone(b, "sine", 2000, 1500, 0.02, 0.04),
  click: (b) => { tone(b, "triangle", 520, 160, 0.07, 0.22); tone(b, "sine", 1800, 900, 0.025, 0.06); },
  open: (b) => { tone(b, "sine", 420, 640, 0.07, 0.10); tone(b, "sine", 640, 960, 0.08, 0.08, 0.05); },
  tab: (b) => tone(b, "triangle", 900, 600, 0.05, 0.12)
};
function wav(samples, peak) {
  const max = samples.reduce((m, v) => Math.max(m, Math.abs(v)), 0) || 1, k = peak / max;   // normalised to the target peak
  const data = Buffer.alloc(samples.length * 2);
  samples.forEach((v, i) => data.writeInt16LE(Math.max(-32768, Math.min(32767, Math.round(v * k * 32767))), i * 2));
  const h = Buffer.alloc(44);
  h.write("RIFF", 0); h.writeUInt32LE(36 + data.length, 4); h.write("WAVE", 8); h.write("fmt ", 12);
  h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20); h.writeUInt16LE(1, 22); h.writeUInt32LE(RATE, 24); h.writeUInt32LE(RATE * 2, 28);
  h.writeUInt16LE(2, 32); h.writeUInt16LE(16, 34); h.write("data", 36); h.writeUInt32LE(data.length, 40);
  return Buffer.concat([h, data]);
}
fs.mkdirSync(OUT, { recursive: true });
for (const k of Object.keys(SOUNDS)) {
  const buf = new Float64Array(Math.round(0.16 * RATE));
  SOUNDS[k](buf);
  let end = buf.length; while (end > 1 && Math.abs(buf[end - 1]) < 1e-5) end--;   // trim the silent tail
  fs.writeFileSync(path.join(OUT, "mxbui_" + k + ".wav"), wav(Array.from(buf.subarray(0, end + 64)), PEAK[k]));
}
console.log("sounds: " + Object.keys(SOUNDS).length + " files in " + OUT);
