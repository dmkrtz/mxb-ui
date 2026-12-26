/* MXB-UI - page side of the optional modules (src/modules, from the old UI): what the old overlay drew.
 *   curtain  {"type":"curtain","on":true}   black over the game's 3D menu and the menu until the start intro is ready, then fades out
 *   vignette {"type":"vignette","k":0..1,"r","g","b"}   darkens the picture's edges (start intro: hides the floor's end)
 *   showcase {"type":"showcase","on":true}  the idle orbit: the menu fades out (any input ends it - handled by the plugin)
 *   cursor   {"type":"cursor","hidden":true}
 */
(function (root) {
  "use strict";
  var curtain = null, vignette = null;
  function el(id, css) {
    var d = document.getElementById(id);
    if (!d) { d = document.createElement("div"); d.id = id; d.style.cssText = css; document.body.appendChild(d); }
    return d;
  }
  function msg(m) {
    if (m.type === "curtain") {
      // (over the menu: menu and scene appear together when the scene is loaded - the menu alone on black looked unfinished.
      // The wait is the game loading the rider and bike; a small spinner shows that something happens)
      curtain = curtain || el("mx-curtain", "position:fixed;inset:0;background:#000;z-index:3000;pointer-events:none;opacity:0;transition:opacity .6s ease");
      if (!curtain.firstChild) {
        var sp = document.createElement("div");
        sp.style.cssText = "position:absolute;right:calc(var(--u,1px)*40);bottom:calc(var(--u,1px)*40);width:calc(var(--u,1px)*28);height:calc(var(--u,1px)*28);" +
          "border:calc(var(--u,1px)*3) solid rgba(255,255,255,.18);border-top-color:rgba(255,255,255,.7);border-radius:50%;animation:mx-spin 1s linear infinite";
        curtain.appendChild(sp);
      }
      if (m.on) { curtain.style.transition = "none"; curtain.style.opacity = "1"; }
      else { curtain.style.transition = "opacity .6s ease"; curtain.style.opacity = "0"; }
      return true;
    }
    if (m.type === "vignette") {
      vignette = vignette || el("mx-vignette", "position:fixed;inset:0;z-index:2990;pointer-events:none");
      var k = Math.max(0, Math.min(1, +m.k || 0)), c = "rgba(" + Math.round((m.r || 0) * 255) + "," + Math.round((m.g || 0) * 255) + "," + Math.round((m.b || 0) * 255) + ",";
      vignette.style.background = k > 0 ? "radial-gradient(ellipse at center, " + c + "0) " + Math.round(55 - 25 * k) + "%, " + c + k.toFixed(3) + ") 100%)" : "none";
      return true;
    }
    if (m.type === "showcase") {   // (drawn again at once: the widgets that leave for the showcase - MXB-Mods, the settings bar, Scene - came
      // back only with the game's next state, i.e. sometimes not at all - reported 2026-12-13)
      document.body.classList.toggle("mx-showcase", !!m.on);
      if (root.MXBGeneric && root.MXBGeneric.onChange) root.MXBGeneric.onChange();
      return true;
    }
    if (m.type === "cursor") { document.body.classList.toggle("mx-cursor-hidden", !!m.hidden); return true; }
    if (m.type === "modhint") {   // a help line at the bottom (viewer with the camera module), only while the game shows its interface
      var h = el("mx-modhint", "");
      h.innerHTML = "";
      (m.lines || []).forEach(function (t, i) { var d = document.createElement("div"); d.textContent = t; if (!i) d.className = "head"; h.appendChild(d); });
      h.hidden = !(m.lines && m.lines.length);
      return true;
    }
    if (m.type === "hwcursor") { document.body.classList.toggle("hw-cursor", !!m.ok); return true; }   // the plugin shows the theme's pointer itself (Windows' pointer or drawn into the game's frame)
    if (m.type === "padkind") { if (root.MXBPad) root.MXBPad.detected(m.kind); return true; }   // Xbox / PlayStation pad in use (icons "Auto")
    if (m.type === "players") return root.MXBPlayers ? root.MXBPlayers.msg(m) : true;   // online player view (TAB)
    if (m.type === "qchat") return root.MXBQuickChat ? root.MXBQuickChat.msg(m) : true;   // quick chat (gamepad)
    if (m.type === "chatRiders" || m.type === "chatAvatar" || m.type === "chatnote") return root.MXBChat ? root.MXBChat.msg(m) : true;   // better chat (chatnote: own notes, e.g. TrackTalk)
    if (m.type === "heading") return root.MXBHeading ? root.MXBHeading.msg(m) : true;   // module "Heading dead zone" (heading.js)
    if (m.type === "music") return root.MXBMusic ? root.MXBMusic.msg(m) : true;
    if (m.type === "scenebtn") return root.MXBSceneButton ? root.MXBSceneButton.msg(m) : true;
    if (m.type === "riderState" || m.type === "riderHidden") return true;   // (the old UI's scene panel; settings now on the plugin page)
    return false;
  }
  root.MXBModules = { msg: msg };
})(typeof window !== "undefined" ? window : globalThis);
