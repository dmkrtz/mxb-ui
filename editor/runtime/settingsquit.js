/* MXB-UI - leaving the Settings pages (main menu, garage, pause menu, replay) with the Back button / Esc / B after something was changed:
 * the game only asks "Discard Changes?" (Yes / No) there. Here the question has three answers: Save (= Done), Discard, Back (stay).
 * Done / Options saves and closes without a question; nothing changed: Back just closes (app.js answers the game's question itself).
 */
(function (root) {
  "use strict";
  var NAME = "idd_mxbui_settingsquit", HANDLE = 0x7f00a013;
  var isOpen = false, rerender = function () {}, discarding = 0;
  function t(k, d) { return root.MXB && root.MXB.t ? root.MXB.t(k, d) : d; }
  function gameButton(item) {
    var d = document.querySelector('#generic .g-dlg[data-name="idd_options"]');
    return d && d.querySelector('.g-item.w-button[data-item="' + item + '"]');
  }
  function later(fn) { setTimeout(fn, 80); }
  function dialogs(st) {
    if (isOpen && !(st && /(^|\/)settings$/.test(st.page || ""))) isOpen = false;
    if (!isOpen || !root.MXBPopup) return [];
    var d = root.MXBPopup.build({ name: NAME, handle: HANDLE, title: t("htmlui.sq_title", "Unsaved changes"),
      text: t("htmlui.sq_text", "You changed settings. Save them, or discard the changes?"),
      buttons: [{ name: "id_save", text: t("htmlui.sq_save", "Save") }, { name: "mx_sq_discard", text: t("htmlui.sq_discard", "Discard") }, { name: "mx_sq_back", text: t("htmlui.sq_back", "Back") }] });
    d.onAct = function (name) {
      if (name === "id_save") { isOpen = false; rerender(); later(function () { var b = gameButton("id_done"); if (b) b.click(); }); }
      else if (name === "mx_sq_discard") { isOpen = false; discarding = Date.now(); rerender(); later(function () { var b = gameButton("id_back"); if (b) b.click(); }); }
      else if (name === "mx_sq_back") { isOpen = false; rerender(); }
      return true;
    };
    return [d];
  }
  root.MXBSettingsQuit = {
    dialogs: dialogs,
    init: function (r) { rerender = r || rerender; },
    ask: function () { isOpen = true; rerender(); },
    isDiscarding: function () { return discarding && Date.now() - discarding < 4000; }   // the game's own question that follows is answered "Yes"
  };
})(window);
