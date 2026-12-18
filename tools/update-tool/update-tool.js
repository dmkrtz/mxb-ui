// the page of update-tool.html (the logic is in update-core.js: MXBUpdateTool)
(function () {
  "use strict";
  var T = window.MXBUpdateTool, $ = function (i) { return document.getElementById(i); }, zip = null;
  function msg(t, err) { var m = $("msg"); m.textContent = t || ""; m.className = err ? "err" : ""; }
  function lines(v) { return v.split(/\r?\n/).map(function (s) { return s.trim(); }).filter(Boolean); }
  function download(name, text) { var a = document.createElement("a"); a.href = URL.createObjectURL(new Blob([text], { type: "application/octet-stream" })); a.download = name; document.body.appendChild(a); a.click(); setTimeout(function () { URL.revokeObjectURL(a.href); a.remove(); }, 500); }
  function pub() { try { var k = $("priv").value.trim(); $("pub").textContent = k ? T.publicKeyOf(k) : "(none yet)"; return k ? T.publicKeyOf(k) : ""; } catch (e) { $("pub").textContent = "(not a valid key)"; return ""; } }
  $("sg").onchange = function () { $("sgbox").hidden = !$("sg").checked; };
  $("priv").oninput = pub;
  $("zip").onchange = function () { zip = this.files[0] || null; if (zip && !$("zurl").value) $("zurl").value = zip.name; };
  $("newkey").onclick = function () { T.newKey().then(function (k) { $("priv").value = k.privateJwk; $("dlkey").hidden = false; pub(); msg("New key made - save the private key file now."); }); };
  $("dlkey").onclick = function () { download(($("id").value || "plugin") + "-signing-key.json", $("priv").value); };
  $("keyfile").onchange = function () { var f = this.files[0]; if (!f) return; f.text().then(function (t) { $("priv").value = t.trim(); pub(); }); };
  function https(u) { return /^https:\/\/[A-Za-z0-9.-]+(:\d+)?(\/[^\s"\\<>`]*)?$/.test(u) && u.length <= 512; }
  function host(u) { return u.replace(/^https:\/\//, "").split(/[\/?#:]/)[0].toLowerCase(); }
  $("go").onclick = function () {
    var id = $("id").value.trim(), ver = $("ver").value.trim(), files = lines($("files").value), hot = lines($("hot").value);
    var st = $("stable").value.trim(), pv = $("preview").value.trim(), zu = $("zurl").value.trim(), signed = $("sg").checked;
    if (!/^[a-z0-9_-]{1,32}$/.test(id)) return msg("Plugin id: a-z, 0-9, - and _ (max. 32).", 1);
    if (!/^\d+\.\d+\.\d+$/.test(ver)) return msg("The version must look like 1.2.3.", 1);
    if (!files.length || files.length > 16 || files.some(function (f) { return !/^[A-Za-z0-9._-]{1,64}$/.test(f) || /^mxb_htmlui/i.test(f) || f.indexOf("..") >= 0; })) return msg("Files: 1-16 names (letters, digits . - _), none starting with mxb_htmlui.", 1);
    if (!https(st)) return msg("The Stable address must be an https address.", 1);
    if (pv && (!https(pv) || host(pv) !== host(st))) return msg("The Preview address must be https and on the same host as Stable.", 1);
    if (zip && !(https(zu) || /^[A-Za-z0-9._-]{1,100}$/.test(zu))) return msg("The ZIP address: a plain file name, or a whole https address.", 1);
    if (zip && zip.size > 64 * 1048576) return msg("The ZIP is larger than 64 MB (the limit of an update).", 1);
    var priv = $("priv").value.trim(), key = "";
    if (signed) { if (!priv) return msg("Make or paste a private key, or untick signing.", 1); try { key = T.publicKeyOf(priv); } catch (e) { return msg("That private key is not valid.", 1); } }
    msg("Working ...");
    // the .update file does not depend on the ZIP (make it first, put it into the ZIP); the description needs the finished ZIP
    (zip ? zip.arrayBuffer() : Promise.resolve(null)).then(function (buf) {
      if (!buf) return { out: "", sha: "", size: 0 };
      return T.sha256Hex(buf).then(function (sha) {
        var m = T.manifest({ version: ver, file: zu, sha256: sha, size: buf.byteLength, notes: lines($("notes").value).join("\n"), restart: $("restart").checked });
        return (signed ? T.sign(m, priv) : Promise.resolve(m)).then(function (out) { return { out: out, sha: sha, size: buf.byteLength }; });
      });
    }).then(function (r) {
      var upd = T.updateFile({ id: id, name: $("name").value.trim() || id, version: ver, stable: st, preview: pv, key: key, files: files, hotFiles: hot });
      $("n1").textContent = id + ".update"; $("n2").textContent = id + "-update.json"; $("o1").value = upd; $("o2").value = r.out; $("out").hidden = false; $("d2").hidden = !zip;
      $("sum").textContent = (zip ? "ZIP: " + zip.name + ", " + r.size + " bytes, SHA-256 " + r.sha + ". " + (signed ? "Signed (the signature is the last member of the description). " : "Not signed: players will see \"not signed\" and the source " + host(st) + ". ") : "") +
        (zip ? "" : "No ZIP picked yet: this is the .update file only. Put it into your update ZIP, then pick that ZIP and make the files again for the description. ") +
        "The .update file carries version " + ver + ": it belongs next to the .dlo in your download and inside the update ZIP.";
      msg("Done."); $("out").scrollIntoView({ behavior: "smooth" });
    }).catch(function (e) { msg("Failed: " + e.message, 1); });
  };
  document.querySelectorAll("[data-copy]").forEach(function (b) { b.onclick = function () { var t = $(b.dataset.copy); t.select(); try { navigator.clipboard.writeText(t.value); } catch (e) { document.execCommand("copy"); } }; });
  document.querySelectorAll("[data-save]").forEach(function (b) { b.onclick = function () { download($(b.dataset.name).textContent, $(b.dataset.save).value); }; });
})();
