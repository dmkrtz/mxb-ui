/* Version badge (Ctrl+V in the game): replaces the game's own version text on the HTML pages with
 * "<game version> - <plugins> - MXB-UI x.y.z" (the plugin keeps the engine's text off there, see htmlui.cpp BadgeFrame).
 *
 * Bottom right, above every other element (the player asked for it to see the versions: the MXB-Mods widget of the main menu
 * covered it; above a page's bottom bar, so "Done" stays free). Right-aligned, it grows to the left and, when
 * longer than half the screen, upwards in further lines. Look of the original bottom bar (ID_DARKBOX1 of the settings
 * pages: black at 50 %, 30 of 900 units per line; text main.fnt 20 units, #F0F0F0, 10 units padding); where the page
 * has such a bar itself, only the text (one surface, not darker).
 * Fixed on purpose: a closed shadow DOM - no theme CSS and no UI editor reaches it.
 */
(function () {
  "use strict";
  var host = null, box = null, on = false, text = "";

  function make() {
    var stage = document.getElementById("stage") || document.body;
    if (host && host.isConnected) return;
    host = document.createElement("div");
    host.id = "mx-badge-host";
    // over everything on the stage (dialogs, widgets, popups) - it never takes the mouse
    host.style.cssText = "position:absolute;left:0;top:0;width:100%;height:100%;pointer-events:none;z-index:2147483000;";
    var root = host.attachShadow({ mode: "closed" });
    var st = document.createElement("style");
    st.textContent =
      ":host{all:initial}" +
      ".b{position:absolute;right:0;bottom:0;max-width:70%;box-sizing:border-box;text-align:right;white-space:normal;" +
      "overflow-wrap:normal;color:#f0f0f0;font-family:'MXB-main','Arial Black',Arial,sans-serif;font-weight:400}" +
      ".b.bar{background:rgba(0,0,0,.8)}" +
      ".e{white-space:nowrap}" +
      ".b[hidden]{display:none}";
    box = document.createElement("div"); box.className = "b"; box.hidden = true;
    root.appendChild(st); root.appendChild(box);
    stage.appendChild(host);
  }

  function layout(st) {
    if (!box) return;
    var stage = document.getElementById("stage"), u = (stage ? stage.clientHeight : 900) / 900;
    box.style.fontSize = (20 * u) + "px";
    box.style.lineHeight = (30 * u) + "px";                // one line = the bar's height
    box.style.padding = "0 " + (10 * u) + "px";
    var barTop = 1;   // the page's own bottom bar (a dark box over the full width at the bottom, with "Done" ...): its top edge
    ((st && st.dialogs) || []).forEach(function (d) {
      if (!d.visible) return;
      (d.items || []).forEach(function (it) {
        var r = it.rect;
        if (r && !it.hidden && it.type === 12 && r[2] >= 0.9 && r[3] >= 0.999 && r[0] <= 0.001 && r[1] >= 0.999) barTop = Math.min(barTop, r[2]);
      });
    });
    // readable everywhere: its own dark surface, and above such a bar instead of under its buttons (it was half covered by "Done")
    box.classList.add("bar");
    box.style.bottom = ((1 - barTop) * 900 * u) + "px";
  }

  // every entry ("MXB TrackTalk 1.0.28") stays in one piece: the line only breaks between entries, never inside a name
  function fill(t) {
    box.textContent = "";
    String(t).split(" - ").forEach(function (part, i, a) {
      var e = document.createElement("span"); e.className = "e"; e.textContent = part + (i < a.length - 1 ? " –" : "");
      if (i) box.appendChild(document.createTextNode(" "));
      box.appendChild(e);
    });
  }

  window.MXBBadge = {
    set: function (m) { make(); on = !!m.on; text = m.text || ""; fill(text); box.hidden = !on; layout(window.MXB_LAST_STATE); },
    place: function (st) { window.MXB_LAST_STATE = st; if (on) { make(); layout(st); } }
  };
})();
