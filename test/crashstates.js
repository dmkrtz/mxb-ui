// builds preview states of the crash window (offline): node crashstates.js
var fs = require("fs"), vm = require("vm");
global.window = global; global.chrome = { webview: { postMessage: function (s) { global.__sent = s; } } };
require("../web/popup.js"); require("../web/crashprompt.js");
var base = JSON.parse(fs.readFileSync("live/sd-0-state.json", "utf8"));
var readable = "Problem: crash\nText: Crash report (sent by MXB-UI after the game crashed; MXB-UI or MXB TrackTalk took part)\n\ncode=0xc0000005\nat=mxbikes.exe+0x45f0\naccess=read 0x1f979a64fae0\nframe0=mxbikes.exe+0x45f0\nframe1=mxbikes.exe+0x47b2\nframe2=mxbikes.exe+0xab1c9\nframe3=mxbui_core.dll+0x4e3f5\nours=1\nmxbui=1.2.17";
var hint = { title: "joining a server", issue: "#18", installed: false }, off = { title: "joining a server", issue: "#18", installed: true };
function make(name, msg, act) {
  var rerender = function () {};
  window.MXBCrash.init(function () {});
  window.MXBCrash.msg(Object.assign({ type: "crash", at: "mxbikes.exe+0x45f0", readable: readable }, msg));
  var st = JSON.parse(JSON.stringify(base));
  var ds = window.MXBCrash.dialogs(st);
  (act || []).forEach(function (a) { ds[0].onAct(a); ds = window.MXBCrash.dialogs(st); });
  var s = JSON.parse(JSON.stringify(base));
  ds.forEach(function (d) { var c = Object.assign({}, d); delete c.onAct; s.dialogs.push(c); });
  fs.writeFileSync("state-crash-" + name + ".json", JSON.stringify(s));
}
make("unk", { ask: true });
make("unkgame", { ask: true, ours: false });
make("gamehint", { ask: true, ours: false, hint: hint });
make("std", { ask: true, hint: hint });
make("open", { ask: true, hint: hint }, ["mx_crash_fold"]);
make("game", { ask: false, hint: hint });
make("off", { ask: true, hint: off });
make("gameoff", { ask: false, hint: off });
make("guide", { ask: true, hint: hint }, ["mx_crash_get"]);
