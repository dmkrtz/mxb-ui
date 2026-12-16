/* MXB-UI - the replay with a controller. The replay page (idd_replay: timeline, rewind / play / forward buttons, the Rider and Camera
 * dropdowns; idd_replay_classification: the standings) is navigated like every page (nav.js: d-pad moves the ring, A presses) - on top
 * of that the buttons that matter while watching are direct, nothing to navigate to:
 *   LB / RB   previous / next rider          X   play / pause              A   (on the standings) watch that rider
 *   LT / RT   rewind / fast forward (a tap per speed step, like the buttons)   Y   next camera        B   back   Start   Done
 * A hint bar with the controller's own symbols shows them while a controller is in use (nothing for mouse / keyboard).
 * nav.js calls input(name, repeated) for every controller input; true = taken here.
 */
(function (root) {
  "use strict";
  var bar = null, barKey = "";
  function dlg() { return document.querySelector('#generic .g-dlg[data-name="idd_replay" i]'); }
  function active() {
    var d = dlg(); if (!d || d.offsetParent === null) return null;
    if (document.querySelector("#generic .g-dlg.pop-mode, #generic .g-dlg.mx-popdlg, #generic .g-dlg.own-modal, #generic .g-dlg.mx-popup")) return null;   // a question on top: its own buttons
    return d;
  }
  function item(d, name) { return d.querySelector('.g-item[data-item="' + name + '" i]'); }
  function click(d, name) { var b = item(d, name); if (b && !b.disabled && !b.classList.contains("off")) { b.click(); return true; } return false; }
  function step(d, name, dir) {   // a dropdown with arrows: the next / previous entry
    var el = item(d, name); if (!el || !el._ctx) return false;
    el._ctx.act(el._dlg, el._name, "step", dir); return true;
  }
  function input(name, repeated) {
    var d = active(); if (!d) return false;
    switch (name) {
      case "tabprev": return step(d, "id_change_driver", -1);
      case "tabnext": return step(d, "id_change_driver", 1);
      case "x": if (!repeated) click(d, "id_play_pause"); return true;
      case "y": return step(d, "id_change_camera", 1);
      case "bigleft": if (!repeated) click(d, "id_rewind"); return true;
      case "bigright": if (!repeated) click(d, "id_fast_forward"); return true;
    }
    return false;
  }
  function t(s) { return root.MXB && root.MXB.tr ? root.MXB.tr(s) : s; }
  function esc(s) { return String(s).replace(/[&<>"]/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]; }); }
  // the hint bar: only while the page is the replay and the controller was the last input
  function decorate() {
    var d = active(), pad = !!(root.MXBPad && root.MXBPad.lastInput && root.MXBPad.lastInput() === "pad");
    if (!d || !pad) { if (bar) bar.hidden = true; return; }
    var P = root.MXBPad, I = function (n) { return P.icon(n); };
    var parts = [[I("a"), t("Select")], [I("lb") + I("rb"), t("Rider")], [I("lt") + I("rt"), t("Rewind") + " / " + t("Forward")], [I("x"), t("Play / Pause")], [I("y"), t("Camera")], [I("menu"), t("Done")]];
    var key = P.get() + "|" + parts.map(function (p) { return p[1]; }).join("|");
    if (!bar) { bar = document.createElement("div"); bar.id = "mx-replaypad"; (document.getElementById("stage") || document.body).appendChild(bar); }
    bar.hidden = false;
    if (key !== barKey) { barKey = key; bar.innerHTML = parts.map(function (p) { return '<span class="rp-i">' + p[0] + "<b>" + esc(p[1]) + "</b></span>"; }).join(""); }
  }
  root.MXBReplayPad = { input: input, decorate: decorate, active: function () { return !!active(); } };
})(window);
