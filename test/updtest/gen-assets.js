// Makes the files of test/updtest (the update tool's own code signs the descriptions): node gen-assets.js <outdir> <base-url> <skeleton.dlo>
const fs = require("fs"), path = require("path"), cp = require("child_process");
const T = require("../../tools/update-tool/update-core.js");
const [out, base, dlo] = process.argv.slice(2);
fs.mkdirSync(out, { recursive: true });
function updFile(id, ver, key, mf) { return T.updateFile({ id, name: id, version: ver, stable: base + mf, key, files: [id.replace(/-/g, "_") + ".dlo", id.replace(/-/g, "_") + ".update"] }); }
(async () => {
  const k1 = await T.newKey(), k2 = await T.newKey(); const keys = { good: k1.publicKey, other: k2.publicKey };
  fs.writeFileSync(path.join(out, "keys.json"), JSON.stringify(keys));
  const specs = [["upt-unsigned", ""], ["upt-signed", k1.publicKey], ["upt-badsig", k1.publicKey], ["upt-badsha", ""]];
  for (const [id, key] of specs) {
    const stem = id.replace(/-/g, "_"), dir = path.join(out, "z-" + id); fs.mkdirSync(dir, { recursive: true });
    fs.copyFileSync(dlo, path.join(dir, stem + ".dlo"));
    fs.writeFileSync(path.join(dir, stem + ".update"), updFile(id, "0.2.0", key, id + ".json"));
    const zip = path.join(out, id + "-0.2.0.zip"); try { fs.unlinkSync(zip); } catch (e) {}
    cp.execFileSync(process.env.SystemRoot + "/System32/tar.exe", ["-a", "-cf", zip, "-C", dir, stem + ".dlo", stem + ".update"]);
    const buf = fs.readFileSync(zip); let sha = await T.sha256Hex(buf);
    if (id === "upt-badsha") sha = "0".repeat(64);
    const file = id === "upt-unsigned" ? base + path.basename(zip) : path.basename(zip);   // (unsigned: a whole https address)
    let m = T.manifest({ version: "0.2.0", file, sha256: sha, size: buf.length, notes: "Test update for " + id + "\nsecond line", date: "2026-12-18" });
    if (id === "upt-signed") m = await T.sign(m, k1.privateJwk);
    if (id === "upt-badsig") m = await T.sign(m, k2.privateJwk);   // signed by another key than the one in its .update
    fs.writeFileSync(path.join(out, id + ".json"), m);
  }
  // initial (installed) .update files, version 0.1.0
  for (const [id, key] of specs) fs.writeFileSync(path.join(out, id.replace(/-/g, "_") + ".update.installed"), updFile(id, "0.1.0", key, id + ".json"));
  console.log("assets in", out);
})();
