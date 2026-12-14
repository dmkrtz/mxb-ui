/* MXB-UI - polls in the style of Better chat (setting "Poll design" on the page "Chat" of the plugin window, cfg.poll):
 *   0 like the game, 1 Card (a box at the top centre: a "Poll" tag, who asked, the question, the vote keys and your vote),
 *   2 Compact (one line like a chat message, under the chat - where the game has it), 3 Banner (wide at the top centre, big buttons)
 * The game's two poll dialogs keep their elements (texts, the Yes / No buttons of the pit with mouse, keyboard and controller): only
 * their template is ours - given to the renderer through window.MXBTemplateHook (widgets.js template()), in every theme.
 *   idd_poll_hud  riding: ID_POLLCREATOR, ID_POLLMESSAGE, ID_VOTE (your vote), ID_VOTEHELP ("F2: Yes / F4: No")
 *   idd_poll      pit:    ID_POLLCREATOR, ID_POLLMESSAGE, ID_VOTE, ID_YES, ID_NO
 * Look: the chat's variables (--bc-back-a background, --bc-radius, shape classes bc-shape-*), CSS in base.css (.mxp ...).
 */
(function (root) {
  "use strict";
  var design = 0;
  var t = function (k, d) { return root.MXB && root.MXB.t ? root.MXB.t(k, d) : d; };
  var TXT = function (item, cls, extra) {   // a game text in the flow of our template (no back: the box is ours)
    return '<mx-text item="' + item + '" font="main" font-size="20" text-pos="2 0" align="' + ((extra && extra.align) || "left") + '" color="#ffffff" back="#00000000" class="mxp-i ' + cls + '"></mx-text>';
  };
  var BTN = function (item, cls) {
    return '<mx-button item="' + item + '" sprite1="button1" sprite2="button2" sprite3="button3" font="main" font-size="20" text-pos="0 5" align="center" color1="#f0f0f0" color2="#f0f0f0" color3="#f0f0f0" class="mxp-i mxp-btn ' + cls + '"></mx-button>';
  };
  var HIDE = '<mx-darkbox item="ID_DARKBOX" class="mxp-hide"></mx-darkbox>';   // (the pit dialog's black box: ours is the background)
  function tag() { return '<span class="mxp-tag">' + String(t("htmlui.poll", "Poll")).replace(/[<>&"]/g, "") + "</span>"; }
  function templates(n) {
    if (n === 1) return {   // Card
      hud: '<div class="mxp mxp-card mxp-hud"><div class="mxp-head">' + tag() + TXT("ID_POLLCREATOR", "mxp-creator") + "</div>" + TXT("ID_POLLMESSAGE", "mxp-q") +
        '<div class="mxp-row">' + TXT("ID_VOTEHELP", "mxp-help") + TXT("ID_VOTE", "mxp-vote", { align: "right" }) + "</div></div>",
      poll: HIDE + '<div class="mxp mxp-card mxp-pit"><div class="mxp-head">' + tag() + TXT("ID_POLLCREATOR", "mxp-creator") + "</div>" + TXT("ID_POLLMESSAGE", "mxp-q") +
        '<div class="mxp-row">' + BTN("ID_YES", "mxp-yes") + TXT("ID_VOTE", "mxp-vote", { align: "center" }) + BTN("ID_NO", "mxp-no") + "</div></div>"
    };
    if (n === 2) return {   // Compact
      hud: '<div class="mxp mxp-compact mxp-hud">' + tag() + TXT("ID_POLLMESSAGE", "mxp-q") + TXT("ID_POLLCREATOR", "mxp-creator") + TXT("ID_VOTE", "mxp-vote") + TXT("ID_VOTEHELP", "mxp-help") + "</div>",
      poll: HIDE + '<div class="mxp mxp-compact mxp-pit">' + tag() + TXT("ID_POLLMESSAGE", "mxp-q") + TXT("ID_POLLCREATOR", "mxp-creator") + TXT("ID_VOTE", "mxp-vote") + BTN("ID_YES", "mxp-yes") + BTN("ID_NO", "mxp-no") + "</div>"
    };
    if (n === 3) return {   // Banner
      hud: '<div class="mxp mxp-banner mxp-hud"><div class="mxp-head">' + tag() + TXT("ID_POLLCREATOR", "mxp-creator", { align: "center" }) + "</div>" + TXT("ID_POLLMESSAGE", "mxp-q", { align: "center" }) +
        '<div class="mxp-row">' + TXT("ID_VOTEHELP", "mxp-help", { align: "center" }) + TXT("ID_VOTE", "mxp-vote", { align: "center" }) + "</div></div>",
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
  root.MXBPolls = { setDesign: setDesign, design: function () { return design; } };
})(window);
