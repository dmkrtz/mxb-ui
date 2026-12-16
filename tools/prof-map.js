// Resolves the "core+0x..." lines of the sampling profile (htmlui.ini prof=1, src/prof.h) to function names with the core's own symbol
// table (nm of mxbui_core.dll, static functions included).
//   node tools\prof-map.js <htmlui.log> [mxbui_core.dll]   - the last two blocks of the log with the functions, sums per function
const fs = require('fs'), cp = require('child_process'), path = require('path');
const log = fs.readFileSync(process.argv[2], 'utf8').split(/\r?\n/);
const dll = process.argv[3] || 'dist/plugins/mxb_htmlui_data/mxbui_core.dll';
const nm = path.join('C:/HomeServer/Tools/mingw-winlibs/mingw64/bin', 'nm.exe');
const out = cp.execFileSync(nm, ['-n', '-C', dll], { maxBuffer: 1 << 28 }).toString().split(/\r?\n/);
const syms = [];
for (const l of out) { const m = l.match(/^0000000(1[0-9a-f]{8}) [tTwW] (.+)$/); if (m) syms.push([parseInt(m[1], 16) - 0x180000000, m[2].replace(/\(.*$/, '')]); }
function find(rva) { let lo = 0, hi = syms.length - 1, r = null; while (lo <= hi) { const mid = (lo + hi) >> 1; if (syms[mid][0] <= rva) { r = syms[mid]; lo = mid + 1; } else hi = mid - 1; } return r ? r[1] : '?'; }
const blocks = []; log.forEach((l, i) => { if (/prof: block of/.test(l)) blocks.push(i); });
const n = +(process.argv[4] || 2), from = blocks.length >= n ? blocks[blocks.length - n] : blocks[0] || 0;
const sums = {};
for (const l of log.slice(from)) {
  const m = l.match(/prof:\s+core\+0x([0-9a-f]+)\s+([\d.]+) %/);
  if (m) { const f = find(parseInt(m[1], 16)); sums[f] = (sums[f] || 0) + parseFloat(m[2]) / n; }
  else if (/prof:/.test(l)) console.log(l.replace(/^[\d:.]+ /, ''));
}
console.log('\nper function in this core (% of all samples, average of the blocks):');
Object.entries(sums).sort((a, b) => b[1] - a[1]).slice(0, 25).forEach(([k, v]) => console.log(v.toFixed(2).padStart(7) + ' %  ' + k));
