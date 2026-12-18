// MXB-UI plugin update tool - the logic (used by update-tool.html in the browser and by the tests in node).
// Everything runs locally: nothing is uploaded. Formats: documentation/MXBIKES-HTMLUI-PLUGINS.md, "Updates through MXB-UI".
(function (root) {
  "use strict";
  var subtle = (root.crypto && root.crypto.subtle) || (typeof require === "function" ? require("node:crypto").webcrypto.subtle : null);
  function hex(buf) { return Array.prototype.map.call(new Uint8Array(buf), function (b) { return ("0" + b.toString(16)).slice(-2); }).join(""); }
  function unhex(h) { var o = new Uint8Array(h.length / 2); for (var i = 0; i < o.length; i++) o[i] = parseInt(h.substr(i * 2, 2), 16); return o; }
  function b64(buf) { var s = "", a = new Uint8Array(buf); for (var i = 0; i < a.length; i++) s += String.fromCharCode(a[i]); return (root.btoa || function (x) { return Buffer.from(x, "binary").toString("base64"); })(s); }
  function utf8(s) { return new TextEncoder().encode(s); }
  function sha256Hex(bytes) { return subtle.digest("SHA-256", bytes).then(hex); }
  function clean(s) { return String(s == null ? "" : s).replace(/\t/g, " ").replace(/\r\n?/g, "\n"); }
  // JSON text the way the game reads it: one line, \n for line breaks, no other escapes
  function jstr(s) { return JSON.stringify(clean(s)); }
  var P256 = { name: "ECDSA", namedCurve: "P-256" };
  // a new key pair: privateJwk (keep it secret; paste it back later to sign) and publicKey = the 128 hex digits for "key" in the .update / MXBUI_UPDATE_INFO
  function newKey() {
    return subtle.generateKey(P256, true, ["sign", "verify"]).then(function (kp) {
      return Promise.all([subtle.exportKey("jwk", kp.privateKey), subtle.exportKey("raw", kp.publicKey)]).then(function (r) {
        return { privateJwk: JSON.stringify(r[0]), publicKey: hex(r[1]).slice(2) };   // (raw = 04 | x | y)
      });
    });
  }
  function publicKeyOf(privateJwk) {
    var j = JSON.parse(privateJwk), x = unhex(b64u(j.x)), y = unhex(b64u(j.y));
    return hex(x) + hex(y);
    function b64u(v) { var s = v.replace(/-/g, "+").replace(/_/g, "/"); while (s.length % 4) s += "="; return hex(Uint8Array.from((root.atob || function (z) { return Buffer.from(z, "base64").toString("binary"); })(s), function (c) { return c.charCodeAt(0); })); }
  }
  // the description of ONE version: o = { version, file (name next to the description, or a whole https address), sha256, size, notes, restart, minLoader, date }
  function manifest(o) {
    var d = o.date || new Date().toISOString().slice(0, 10);
    var s = '{"version":' + jstr(o.version) + ',"file":' + jstr(o.file) + ',"sha256":' + jstr(o.sha256) + ',"size":' + (o.size | 0) + ',"date":' + jstr(d) + ',"notes":' + jstr(o.notes || "") + (o.restart ? ',"restart":true' : "") + "}";
    return s;
  }
  // signs a description (the text of manifest()) and returns it with "sig" as the LAST member: the signature covers the text without that member
  function sign(manifestText, privateJwk) {
    if (manifestText.charAt(manifestText.length - 1) !== "}") throw new Error("not a compact description");
    return subtle.importKey("jwk", JSON.parse(privateJwk), P256, false, ["sign"]).then(function (k) {
      return subtle.sign({ name: "ECDSA", hash: "SHA-256" }, k, utf8(manifestText));   // r|s, 64 bytes
    }).then(function (sig) { return manifestText.slice(0, -1) + ',"sig":"' + b64(sig) + '"}'; });
  }
  // the <plugin>.update file (next to the plugin's .dlo): id, name, the installed version, where the description lies, the files the update may replace
  // o = { id, name, version, stable, preview, key (hex, or "" = unsigned), files: [..], hotFiles: [..] }
  function updateFile(o) {
    var f = { id: o.id, name: o.name || o.id, version: o.version, stable: o.stable };
    if (o.preview) f.preview = o.preview;
    if (o.key) f.key = o.key;
    f.files = o.files; if (o.hotFiles && o.hotFiles.length) f.hotFiles = o.hotFiles;
    return JSON.stringify(f, null, 2) + "\n";
  }
  var api = { sha256Hex: sha256Hex, newKey: newKey, publicKeyOf: publicKeyOf, manifest: manifest, sign: sign, updateFile: updateFile };
  if (typeof module !== "undefined" && module.exports) module.exports = api; else root.MXBUpdateTool = api;
})(typeof window !== "undefined" ? window : globalThis);
