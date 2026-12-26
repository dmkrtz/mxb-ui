/* Module "Heading dead zone" (src/modules/headingmod.cpp): Settings > Input > Advanced gets a "Heading" entry in the control list
 * (Lean, Throttle, Brake ... Rider L/R Lean, Heading). The game does not know it: our entry is added to the dropdown here, and while it
 * is chosen the four sliders (Dead zone, Linearity, Smooth press / release) show and change the Heading values of the plugin - the
 * game's own selection and values stay as they are (nothing is sent to the game).
 * The plugin filters the axis Heading is bound to (controls.txt, C_AXIS) before the game reads it; off (Features) = no entry, no filter.
 *   MXBHeading.msg(m)      {"type":"heading","on","dz","lin","sp","sr"} from the plugin
 *   MXBHeading.inject(st)  app.js: before the page is drawn
 */
(function (root) {
  "use strict";
  var cfg = { on: 0, dz: 0, lin: 100, sp: 0, sr: 0 };
  var active = false;
  function renderAgain() { if (root.MXBGeneric && root.MXBGeneric.onChange) root.MXBGeneric.onChange(); }   // (the same state drawn again)
  // slider item -> [config key, label item, text of a step]
  var MAP = {
    id_deadzone: ["dz", "id_deadzone_label", function (v) { return v + "%"; }],
    id_linearity: ["lin", "id_linearity_label", function (v) { return v + "%"; }],
    id_smoothpress: ["sp", "id_smoothpress_label", function (v) { return v + "%"; }],
    id_smoothrelease: ["sr", "id_smoothrelease_label", function (v) { return v + "%"; }]
  };
  function name() { return root.MXB && root.MXB.t ? root.MXB.t("htmlui.input.heading", "Heading") : "Heading"; }
  function lc(s) { return String(s || "").toLowerCase(); }
  function find(d, n) { return (d.items || []).filter(function (i) { return lc(i.name) === n; })[0]; }
  function dialog(st) { return (st.dialogs || []).filter(function (d) { return d.visible && lc(d.name) === "idd_input_options"; })[0]; }

  function msg(m) {
    if (!m || m.type !== "heading") return false;
    cfg = { on: +m.on ? 1 : 0, dz: +m.dz || 0, lin: m.lin === undefined ? 100 : +m.lin, sp: +m.sp || 0, sr: +m.sr || 0 };
    if (!cfg.on) active = false;
    renderAgain();
    return true;
  }
  function inject(st) {
    var d = dialog(st);
    if (!d || !cfg.on) { active = false; return; }
    var pull = find(d, "id_curcontrol");
    if (!pull || !pull.entries || !pull.entries.length) { active = false; return; }
    var n = name();
    if (pull._hd === undefined) {   // (this state object is not ours yet)
      pull._hd = pull.sel;
      pull.entries = pull.entries.concat([n]);
    }
    var idx = pull.entries.length - 1;
    // the game's own selection changed (other entry picked with the pad / keys, another page): leave Heading
    if (active && root.MXBHeading._gameSel !== undefined && root.MXBHeading._gameSel !== pull._hd) active = false;
    root.MXBHeading._gameSel = pull._hd;
    pull.sel = active ? idx : pull._hd;   // (the same state drawn again after a change here: back to the game's values)
    Object.keys(MAP).forEach(function (k) {
      var sl = find(d, k), lb = find(d, MAP[k][1]);
      if (sl && sl._o === undefined) sl._o = sl.value;
      if (lb && lb._o === undefined) lb._o = lb.text;
      var v = cfg[MAP[k][0]];
      if (sl) sl.value = active ? v : sl._o;
      if (lb) lb.text = active ? MAP[k][2](v) : lb._o;
    });
    if (d._hdAct) return;   // (the same state drawn again: already hooked)
    d._hdAct = true;
    var prev = d.onAct;
    d.onAct = function (item, action, value) {
      var it = lc(item);
      if (it === "id_curcontrol") {
        if (action === "pick") {
          if (+value === idx) { active = true; renderAgain(); return true; }
          active = false; return false;   // (the game's own entry: the game takes it)
        }
        if (active && action === "step") { active = false; renderAgain(); return true; }
        return false;
      }
      if (active && MAP[it]) {
        if (action === "set") {
          var v = Math.max(0, Math.min(it === "id_deadzone" ? 50 : it === "id_linearity" ? 200 : 100, Math.round(+value) || 0));
          cfg[MAP[it][0]] = v;
          if (root.chrome && root.chrome.webview) root.chrome.webview.postMessage("heading\t" + MAP[it][0] + "\t" + v);
          renderAgain();
        }
        return true;   // (nothing of it goes to the game: its values belong to the real control)
      }
      return prev ? prev.apply(this, arguments) : false;
    };
  }
  root.MXBHeading = { msg: msg, inject: inject, active: function () { return active; }, config: function () { return cfg; } };
})(typeof window !== "undefined" ? window : globalThis);
