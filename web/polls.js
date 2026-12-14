/* MXB-UI - polls in the style of Better chat (setting "Poll design" on the page "Chat" of the plugin window, cfg.poll):
 *   0 like the game, 1 Card (a box at the top centre: a "Poll" tag, who asked, the question, the two choices and your vote),
 *   2 Compact (one line like a chat message, under the chat - where the game has it), 3 Banner (wide at the top centre, big choices)
 * The game's two poll dialogs keep their elements (texts, the Yes / No buttons of the pit with mouse, keyboard and controller): only
 * their template is ours - given to the renderer through window.MXBTemplateHook (widgets.js template()), in every theme.
 *   idd_poll_hud  riding: ID_POLLCREATOR, ID_POLLMESSAGE, ID_VOTE (your vote), ID_VOTEHELP ("F2: Yes / F4: No")
 *   idd_poll      pit:    ID_POLLCREATOR, ID_POLLMESSAGE, ID_VOTE, ID_YES, ID_NO
 * Your vote must be plain to see (the game only writes a small "Yes" / "No" next to the keys - it was easy to miss what you voted):
 *   riding: the keys line is shown as two choices [F2 Yes] [F4 No] (made from the game's own ID_VOTEHELP text, so its language and
 *           its keys); after voting the chosen one lights up (yes green, no red, with a tick and "Your vote"), the other one fades
 *   pit:    the chosen button of ID_YES / ID_NO is marked the same way
 * render(st) (app.js, after every render) reads ID_VOTE and marks it. If the keys text cannot be read as two choices, the game's
 * texts stay as they are.
 * Look: the chat's variables (--bc-back-a background, --bc-radius, shape classes bc-shape-*), CSS in base.css (.mxp ...).
 */
(function (root) {
  "use strict";
  var design = 0;
  var t = function (k, d) { return root.MXB && root.MXB.t ? root.MXB.t(k, d) : d; };
  var tr = function (s) { return root.MXB && root.MXB.tr ? root.MXB.tr(s) : s; };
  var TXT = function (item, cls, extra) {   // a game text in the flow of our template (no back: the box is ours)
    return '<mx-text item="' + item + '" font="main" font-size="20" text-pos="2 0" align="' + ((extra && extra.align) || "left") + '" color="#ffffff" back="#00000000" class="mxp-i ' + cls + '"></mx-text>';
  };
  var BTN = function (item, cls) {
    return '<mx-button item="' + item + '" sprite1="button1" sprite2="button2" sprite3="button3" font="main" font-size="20" text-pos="0 5" align="center" color1="#f0f0f0" color2="#f0f0f0" color3="#f0f0f0" class="mxp-i mxp-btn ' + cls + '"></mx-button>';
  };
  var HIDE = '<mx-darkbox item="ID_DARKBOX" class="mxp-hide"></mx-darkbox>';   // (the pit dialog's black box: ours is the background)
  function tag() { return '<span class="mxp-tag">' + String(t("htmlui.poll", "Poll")).replace(/[<>&"]/g, "") + "</span>"; }
  // the two choices of the riding poll (filled by render() from ID_VOTEHELP)
  function choices() {
    var one = function (c) { return '<span class="mxp-ch mxp-ch-' + c + '"><span class="mxp-key"></span><span class="mxp-lab"></span><span class="mxp-mine"></span></span>'; };
    return '<div class="mxp-choices">' + one("yes") + one("no") + "</div>";
  }
  function templates(n) {
    // (ID_VOTEHELP and ID_VOTE stay in the template - the renderer needs a place for every item; shown only when the choices cannot be made)
    var src = TXT("ID_VOTEHELP", "mxp-help mxp-src") + TXT("ID_VOTE", "mxp-vote mxp-src", { align: "right" });
    if (n === 1) return {   // Card
      hud: '<div class="mxp mxp-card mxp-hud"><div class="mxp-head">' + tag() + TXT("ID_POLLCREATOR", "mxp-creator") + "</div>" + TXT("ID_POLLMESSAGE", "mxp-q") +
        choices() + '<div class="mxp-row mxp-srcrow">' + src + "</div></div>",
      poll: HIDE + '<div class="mxp mxp-card mxp-pit"><div class="mxp-head">' + tag() + TXT("ID_POLLCREATOR", "mxp-creator") + "</div>" + TXT("ID_POLLMESSAGE", "mxp-q") +
        '<div class="mxp-row">' + BTN("ID_YES", "mxp-yes") + TXT("ID_VOTE", "mxp-vote", { align: "center" }) + BTN("ID_NO", "mxp-no") + "</div></div>"
    };
    if (n === 2) return {   // Compact
      hud: '<div class="mxp mxp-compact mxp-hud">' + tag() + TXT("ID_POLLMESSAGE", "mxp-q") + TXT("ID_POLLCREATOR", "mxp-creator") + choices() + src + "</div>",
      poll: HIDE + '<div class="mxp mxp-compact mxp-pit">' + tag() + TXT("ID_POLLMESSAGE", "mxp-q") + TXT("ID_POLLCREATOR", "mxp-creator") + TXT("ID_VOTE", "mxp-vote") + BTN("ID_YES", "mxp-yes") + BTN("ID_NO", "mxp-no") + "</div>"
    };
    if (n === 3) return {   // Banner
      hud: '<div class="mxp mxp-banner mxp-hud"><div class="mxp-head">' + tag() + TXT("ID_POLLCREATOR", "mxp-creator", { align: "center" }) + "</div>" + TXT("ID_POLLMESSAGE", "mxp-q", { align: "center" }) +
        choices() + '<div class="mxp-row mxp-srcrow">' + src + "</div></div>",
      poll: HIDE + '<div class="mxp mxp-banner mxp-pit"><div class="mxp-head">' + tag() + TXT("ID_POLLCREATOR", "mxp-creator", { align: "center" }) + "</div>" + TXT("ID_POLLMESSAGE", "mxp-q", { align: "center" }) +
        '<div class="mxp-row">' + BTN("ID_YES", "mxp-yes") + TXT("ID_VOTE", "mxp-vote", { align: "center" }) + BTN("ID_NO", "mxp-no") + "</div></div>"
    };
    return null;
  }
  var cur = null;
  root.MXBTemplateHook = function (key) {
    if (!cur) return null;
    return key === "idd_poll_hud" ? cur.hud : key === "idd_poll" ? cur.poll : null;
  };
  function setDesign(n) {
    n = n | 0; if (n < 0 || n > 3) n = 0;
    if (n === design) return;
    design = n; cur = templates(n);
    if (root.MXBGeneric && root.MXBGeneric.reloadTemplates) root.MXBGeneric.reloadTemplates();
  }

  // ---- your vote
  function norm(s) { return String(s || "").replace(/\s+/g, " ").trim().toLowerCase(); }
  // "F2: Yes / F4: No" (the game's text, in its language and with the player's keys) -> [{key: "F2", lab: "Yes"}, {key: "F4", lab: "No"}]
  function parseHelp(s) {
    var parts = String(s || "").split("/");
    if (parts.length !== 2) return null;
    var out = parts.map(function (p) { var m = /^\s*(.+?)\s*:\s*(.+?)\s*$/.exec(p); return m ? { key: m[1], lab: m[2] } : null; });
    return out[0] && out[1] ? out : null;
  }
  // the vote text against the two choices: "yes" | "no" | "" (not voted / not readable)
  var YES = /^(yes|ja|oui|s[ií]|sim|да|kyll[aä]|tak)\b/i, NO = /^(no|nein|non|n[aã]o|нет|ei|nie)\b/i;
  function which(vote, yesLab, noLab) {
    var v = norm(vote); if (!v) return "";
    var y = norm(yesLab), n = norm(noLab);
    if (y && (v === y || v.indexOf(y) >= 0) && !(n && v.indexOf(n) >= 0 && n.length > y.length)) return "yes";
    if (n && (v === n || v.indexOf(n) >= 0)) return "no";
    return YES.test(v) ? "yes" : NO.test(v) ? "no" : "";
  }
  function textOf(d, name) {
    var it = (d.items || []).filter(function (x) { return x.name === name; })[0];
    return it && !it.hidden ? String(it.text || "") : "";
  }
  function render(st) {
    if (!design || !st || !st.dialogs) return;
    st.dialogs.forEach(function (d) {
      if (!d.visible || !/^idd_poll(_hud)?$/i.test(d.name || "")) return;
      var el = document.querySelector('.g-dlg[data-name="' + d.name + '" i] .mxp');
      if (!el) return;
      var hud = /_hud$/i.test(d.name), vote = textOf(d, "ID_VOTE"), mine;
      if (hud) {
        var c = parseHelp(textOf(d, "ID_VOTEHELP"));
        el.classList.toggle("mxp-parsed", !!c);
        if (!c) return;
        mine = which(vote, c[0].lab, c[1].lab);
        ["yes", "no"].forEach(function (k, i) {
          var ch = el.querySelector(".mxp-ch-" + k); if (!ch) return;
          var key = ch.querySelector(".mxp-key"), lab = ch.querySelector(".mxp-lab"), m = ch.querySelector(".mxp-mine");
          if (key.textContent !== c[i].key) key.textContent = c[i].key;
          if (lab.textContent !== c[i].lab) lab.textContent = c[i].lab;
          var txt = mine === k ? tr("Your vote") : "";
          if (m.textContent !== txt) m.textContent = txt;
        });
      } else {
        var yes = textOf(d, "ID_YES"), no = textOf(d, "ID_NO");
        mine = which(vote, yes, no);
        ["ID_YES", "ID_NO"].forEach(function (n, i) {
          var b = el.querySelector('[data-item="' + n + '" i]'); if (!b) return;
          b.classList.toggle("mxp-chosen", mine === (i ? "no" : "yes"));
          b.classList.toggle("mxp-other", !!mine && mine !== (i ? "no" : "yes"));
        });
      }
      el.classList.toggle("mxp-voted", !!mine);
      el.classList.toggle("mxp-voted-yes", mine === "yes");
      el.classList.toggle("mxp-voted-no", mine === "no");
    });
  }
  root.MXBPolls = { setDesign: setDesign, design: function () { return design; }, render: render, _parseHelp: parseHelp, _which: which };
})(window);
