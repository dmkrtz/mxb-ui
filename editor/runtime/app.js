/* MXB-UI - logic.
 *
 * Data flow:
 *   game -> HTML:  {type:"state", active, page, guide, dialogs:[{h,name,visible,modal,blocked,items:[...]}]}
 *                  {type:"key", vk}   (keys, while the HTML is active)
 *   HTML -> game:  "click\t<dialog-handle>\t<item-name>"   triggers the real button (engine event 9)
 *                  "esc" | "enter"                         like Esc/Enter in the native menu
 *                  "native"                                back to the classic UI
 *                  "ready", "log\t<text>"
 *
 * Custom pages: RENDERERS[dialogName] = function(dialog, state) {...}
 * Everything without its own renderer is shown by renderGeneric() (texts + buttons).
 */
(function () {
  "use strict";

  var bridge = window.chrome && window.chrome.webview;
  var preview = !bridge;
  var state = null;
  var focusIdx = 0;

  function send(msg) {
    if (bridge) bridge.postMessage(msg);
    else previewSend(msg);
  }
  if (window.MXBSound && bridge) window.MXBSound.init(send);   // menu sounds: in the game the plugin lets the game play them (without: the editor plays MXB-UI's own files)
  function click(dialog, item) { send("click\t" + dialog.h + "\t" + item); }

  // ------------------------------------------------------------------ Texts
  // Native texts come from the game (in the configured language). These are only additions.
  var t = window.MXB.t;
  function SUBTXT(id) { var k = "htmlui.sub." + id.toLowerCase(); return window.MXB.hasStr(k) ? t(k) : ""; }

  // Label of an item: runtime text of the game (already in the active language), otherwise text ID via MXB.t
  function label(it) {
    // "?????" = the game's placeholder while it waits for an answer; in the connection dialog (ID_INFO) it was the only text,
    // so the dialog stood empty - a readable line instead. Only that text field (it has a font): the replay's info toggle is also
    // called ID_INFO, has no font (the game draws no text on it) - "Connecting to the server" stood over its Rider row
    if (it.text === "?????" && /^id_info$/i.test(it.name || "") && it.font) return t("htmlui.connecting", "Connecting to the server ...");
    if (it.text && it.text.trim() && it.text !== "?????") return it.text;
    if (it.textid) return t(it.textid, "");
    return "";
  }  function esc(s) {
    return String(s).replace(/[&<>"]/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]; });
  }

  // one of our popups on top (update, notice, welcome, report ...): the plugin is told, the menu camera does not idle meanwhile
  var ownModalSent = "";
  function ownModalToPlugin() {
    var d = Array.prototype.filter.call(document.querySelectorAll("#generic .g-dlg.pop-mode, #generic .g-dlg.own-modal"), function (e) {
      return /^idd_mxbui_/i.test(e.dataset.name || "") && (e.offsetParent || getComputedStyle(e).position === "fixed") && getComputedStyle(e).visibility !== "hidden";
    }).pop();
    var n = d ? d.dataset.name : "";
    if (n !== ownModalSent) { ownModalSent = n; send("modal\t" + n); }
  }

  // ------------------------------------------------------------ Main menu
  var MENU_SKIP = { ID_HOME: 1, ID_ERROR: 1 };

  function renderMainMenu(dlg, st) {
    var root = document.getElementById("main-menu");
    root.hidden = false;
    var buttons = dlg.items.filter(function (it) {
      return it.type === 1 && !it.hidden && !MENU_SKIP[it.name.toUpperCase()] && it.rect;
    }).sort(function (a, b) { return a.rect[2] - b.rect[2]; });  // order like in the original (rect = [x1, x2, y1, y2])

    var menu = document.getElementById("menu");
    var html = "";
    buttons.forEach(function (it) {
      var id = it.name.toUpperCase();
      var cls = id === "ID_EXIT" ? "exit" : "";
      if (st.guide && st.guide.toUpperCase() === id) cls += " guide";
      html += '<button class="' + cls + '" data-item="' + esc(it.name) + '"' + (it.disabled ? " disabled" : "") + ">" +
        esc(label(it)) + (SUBTXT(id) ? '<span class="sub">' + esc(SUBTXT(id)) + "</span>" : "") + "</button>";
    });
    if (menu.innerHTML !== html) menu.innerHTML = html;

    var err = find(dlg, "ID_ERROR");
    document.getElementById("btn-error").hidden = !err || err.hidden;
    var home = find(dlg, "ID_HOME");
    document.getElementById("btn-viewer").hidden = !home || home.hidden;
    document.getElementById("toggle-key").textContent = st.toggleKey || "F9";
    window.MXBToggleKey = st.toggleKey || "F9";   // (Settings > Interface shows it; the player may change it)

    root.querySelectorAll("[data-item]").forEach(function (b) {
      b.onclick = function () { if (!b.disabled && !topBlocks(dlg)) click(dlg, b.getAttribute("data-item")); };
    });
  }

  // Default: original look for all dialogs (widgets.js). Custom modern main menu only with ?theme=modern.
  var RENDERERS = /theme=modern/.test(location.search) ? { main_menu: renderMainMenu } : {};

  // ---------------------------------------------------------- generic dialogs
  function renderGeneric(dlg, container) {
    var texts = dlg.items.filter(function (it) { return it.type === 10 && !it.hidden && label(it); });
    var buttons = dlg.items.filter(function (it) { return it.type === 1 && !it.hidden; })
      .sort(function (a, b) { return (a.rect ? a.rect[0] : 0) - (b.rect ? b.rect[0] : 0); });
    if (!texts.length && !buttons.length) return;   // e.g. idd_home (placeholders only) -> draw nothing
    var modal = dlg.modal || dlg.items.some(function (it) {
      return it.type === 12 && !it.hidden;   // dimming in the original
    });
    var layer = document.createElement("div");
    layer.className = "dlg-layer" + (modal ? " modal" : "");
    var box = document.createElement("div");
    box.className = "dlg";
    box.innerHTML = texts.map(function (t) { return '<div class="text">' + esc(label(t)) + "</div>"; }).join("") +
      '<div class="buttons">' + buttons.map(function (b) {
        return '<button data-item="' + esc(b.name) + '"' + (b.disabled ? " disabled" : "") + ">" + esc(label(b)) + "</button>";
      }).join("") + "</div>";
    box.querySelectorAll("button").forEach(function (b) {
      b.onclick = function () { if (!b.disabled) click(dlg, b.getAttribute("data-item")); };
    });
    layer.appendChild(box);
    container.appendChild(layer);
  }

  // ------------------------------------------------------------------ State
  function find(dlg, name) {
    name = name.toUpperCase();
    for (var i = 0; i < dlg.items.length; i++) if (dlg.items[i].name.toUpperCase() === name) return dlg.items[i];
    return null;
  }
  function visibleDialogs(st) { return (st.dialogs || []).filter(function (d) { return d.visible; }); }
  function topDialog(st) {
    var v = visibleDialogs(st).filter(function (d) { return !d.blocked; });
    return v[v.length - 1] || null;
  }
  function topBlocks(dlg) { return dlg.blocked; }

  // Context for the generic renderer (widgets.js)
  var uiCache = {}, uiPending = {};
  // own dialogs (e.g. idd_mxbui_options) bring their own handler (dlg.onAct); false = send it on like a game action
  function itemOf(dlg, name) { var l = dlg && dlg.items || []; for (var i = 0; i < l.length; i++) if (l[i].name === name) return l[i]; return null; }
  function snd(dlg, item, action) { if (window.MXBSound) window.MXBSound.forAction(itemOf(dlg, item), action); }   // the game's menu sound (sound.js)
  // Settings: the game asks "Discard Changes?" after Back even when nothing was changed (its own UI does the
  // same). Every action that goes to the game on the settings page counts as a change (also key binding, calibration ...), except
  // tabs, Back / Done and the answer itself; without any, the question is answered "Yes" (nothing to discard) by itself.
  var optEdited = false, optPage = "", optAutoAt = 0;
  function isSettingsPage(p) { return /(^|\/)settings$/.test(p || ""); }   // home/settings, pit/settings, background/settings, replay/background/settings
  function optNote(dlg, item) {
    if (!state || !isSettingsPage(state.page)) return;
    if (/^id_(back|done|yes|no|ok|cancel)$/i.test(item)) return;
    var it = itemOf(dlg, item); if (it && it.type === 2) return;   // (a tab)
    optEdited = true;
  }
  function optConfirm(st) {
    if (st.page !== optPage) { optPage = st.page; if (isSettingsPage(st.page)) optEdited = false; }
    if ((optEdited && !(window.MXBSettingsQuit && window.MXBSettingsQuit.isDiscarding())) || Date.now() - optAutoAt < 1500) return;
    var c = (st.dialogs || []).filter(function (d) { return d.visible && /^idd_options_confirm$/i.test(d.name || ""); })[0];
    if (c && itemOf(c, "id_yes")) { optAutoAt = Date.now(); send("log\tsettings: nothing changed - \"Discard Changes?\" answered by itself"); click(c, "id_yes"); }
  }
  // Input hold: right after MXB-UI updated itself the page loads again and the restart notice follows - a press in that time
  // reached a half-loaded menu (or the menu under the notice). Nothing is passed on (page, game) until the hold is over:
  // 2.5 s after such a load (menus.js startInstalling leaves the time in localStorage) and while notice.js asks for it.
  var inputHoldUntil = 0;
  function inputHeld() { return Date.now() < inputHoldUntil; }
  window.MXBHoldInput = function (ms) { inputHoldUntil = Math.max(inputHoldUntil, Date.now() + (+ms || 0)); };
  // ... and the player sees why: a veil over the whole window (blur + dim, base.css #mx-veil) with "Applying the new MXB-UI update ...
  // Reloading" on the freshly loaded page for as long as the hold lasts (before the reload the install notice of menus.js is in
  // front). Nobody presses buttons blind while the interface is replaced under the mouse.
  var veil = null, veilTimer = 0;
  function veilText() {
    if (!veil) return;
    var tr = window.MXB && window.MXB.tr ? window.MXB.tr : function (s) { return s; };
    veil.firstChild.textContent = tr("Applying the new MXB-UI update ...");
    veil.lastChild.textContent = tr("Reloading");
  }
  window.MXBUpdateVeil = function (ms) {   // ms: how long (0 / none = until the page is replaced, at most 60 s)
    var show = function () {
      if (!veil) {
        veil = document.createElement("div"); veil.id = "mx-veil";
        veil.appendChild(document.createElement("div")).className = "mv-title";
        veil.appendChild(document.createElement("div")).className = "mv-sub";
        document.body.appendChild(veil);
        if (window.MXB && window.MXB.onStrings) window.MXB.onStrings(veilText);
      }
      veilText(); veil.classList.remove("out");
      clearTimeout(veilTimer);
      veilTimer = setTimeout(function () { if (!veil) return; veil.classList.add("out"); var v = veil; veil = null; setTimeout(function () { v.remove(); }, 400); }, +ms > 0 ? +ms : 60000);
    };
    if (document.body) show(); else document.addEventListener("DOMContentLoaded", show);
  };
  try {
    var upAt = +localStorage.getItem("mxbui.afterUpdate") || 0;
    if (upAt && Date.now() - upAt < 300000) { inputHoldUntil = Date.now() + 2500; window.MXBUpdateVeil(2500); }   // (only a load within 5 min of starting the install)
    localStorage.removeItem("mxbui.afterUpdate");
  } catch (e) { /* storage off: no hold */ }
  var CTX = {
    click: function (dlg, item) { if (inputHeld()) return; snd(dlg, item, "click"); if (window.MXBRetry) window.MXBRetry.click(dlg, item); if (window.MXBServers) window.MXBServers.click(dlg, item); if (dlg.onAct && dlg.onAct(item, "click") !== false) return;
      // Back on a Settings page after changes: Save / Discard / Back instead of the game's "Discard Changes?" (settingsquit.js)
      if (window.MXBSettingsQuit && optEdited && /^idd_options$/i.test(dlg.name || "") && /^id_back$/i.test(item || "") && state && isSettingsPage(state.page) && !window.MXBSettingsQuit.isDiscarding()) { window.MXBSettingsQuit.ask(); return; }
      optNote(dlg, item); click(dlg, item); },
    act: function (dlg, item, action, value) {
      if (inputHeld()) return;
      snd(dlg, item, action);
      // the password typed for the server being joined: retry.js types it again into the password dialog after "Retry" (memory only)
      if (window.MXBRetry && /^id_password$/i.test(item || "") && (action === "input" || action === "blur" || action === "commit") && value !== undefined) window.MXBRetry.password(String(value));
      // a double click on a row of the server list joins like "Join" does: retry.js remembers the server for its Retry button
      if (action === "dbl" && /^id_sessionlist$/i.test(item || "") && window.MXBRetry) { var sb = { name: "idd_server_browser" }; window.MXBRetry.click(sb, "id_join"); if (window.MXBServers) window.MXBServers.click(sb, "id_join"); }   // (the list is in the world / LAN tab, the Join button in the browser's frame)
      // (handled on the page itself: counts as answered at once for the hold-to-repeat in widgets.js)
      if (dlg.onAct && dlg.onAct(item, action, value) !== false) { window.MXB_STATE_N = (window.MXB_STATE_N || 0) + 1; return; }
      optNote(dlg, item);
      send("act\t" + dlg.h + "\t" + item + "\t" + action + "\t" + (value === undefined ? "" : value));
      // Enter in a password field joins at once: the password dialog's OK, or the server browser's Join (only when a server is chosen -
      // the game enables Join then). The password is sent first (above), the click follows.
      if (action === "commit" && /^id_password$/i.test(item || "")) {
        var pick = function (d) { return d && (d.items || []).filter(function (i) { return /^(id_ok|id_join)$/i.test(i.name || "") && !i.hidden && !i.disabled; })[0]; };
        var gd = dlg, go = pick(dlg);
        if (!go && state) {   // (the server browser: the field is in the World / LAN tab, Join in the browser's frame)
          gd = (state.dialogs || []).filter(function (d) { return d.visible && /^idd_server_browser$/i.test(d.name || ""); })[0]; go = pick(gd);
        }
        if (go) setTimeout(function () { CTX.click(gd, go.name); }, 60);
      }
    },
    label: label,
    log: function (msg) { send("log\t" + msg); },
    field: function (dlg, item) { if (dlg && /^idd_bikechoose/i.test(dlg.name || "")) send("field\t" + item); },   // smart camera (modules)
    fieldClose: function (dlg, item) { if (dlg && /^idd_bikechoose/i.test(dlg.name || "")) send("fieldclose\t" + item); },   // a dropdown closed: camera back
    kbd: function (on) { send("kbd\t" + (on ? 1 : 0)); },
    ui: function (sprite) {   // image from ui.pkz (the installer puts the TGA files into img/ui/)
      if (uiCache[sprite] !== undefined) return uiCache[sprite];
      if (!uiPending[sprite] && window.fetch && location.protocol !== "file:") {
        uiPending[sprite] = true;
        fetch("img/ui/" + sprite).then(function (r) { if (!r.ok) throw 0; return r.arrayBuffer(); })
          .then(function (b) { uiCache[sprite] = decodeTga(b); if (state) render(state); })
          .catch(function () { uiCache[sprite] = ""; });
      }
      return "";
    }
  };

  var interactiveQueued = false;
  function checkInteractive() {
    if (interactiveQueued) return;
    interactiveQueued = true;
    requestAnimationFrame(function () {
      interactiveQueued = false;
      var interactive = Array.prototype.some.call(document.querySelectorAll("#generic .w-button, #generic .w-tab, #generic .w-check, #generic .w-spin, #generic .w-slider, #generic .w-edit, #generic .w-list, #generic .w-pull"),
        function (el) { return !!el.offsetParent; }) || !document.getElementById("main-menu").hidden || !!(window.MXBPlayers && window.MXBPlayers.isOpen()) || !!(window.MXBReport && window.MXBReport.isOpen()) || !!(window.MXBServers && window.MXBServers.isOpen && window.MXBServers.isOpen());
      var was = document.body.classList.contains("passive");
      if (was && interactive && Date.now() - lastMove > 400) pointerIdle(true);   // (operable now - the pointer waits for the mouse)
      document.body.classList.toggle("passive", !interactive);
      if (was === interactive && state && window.MXBNav) window.MXBNav.afterRender(state);   // (changed: keyboard / pad focus follows at once)
      // nothing to operate any more (back on the track): drop any page focus and give the keyboard back to the game, so no key
      // stays with the page (otherwise the keyboard navigation would take every key and the game gets none)
      if (!interactive) { var ae = document.activeElement; if (ae && ae !== document.body) { ae.blur(); send("kbd	0"); } if (!preview) cursor.style.display = "none"; }
    });
  }
  function render(st) {
    state = st;
    optConfirm(st);
    if (window.MXBMenus) window.MXBMenus.inject(st);   // our tabs "Menus" / "Plugins" as items of the settings dialog
    if (window.MXBFavorites) window.MXBFavorites.inject(st);   // server browser: the star column and the tab "Favorites"
    if (window.MXBServers) window.MXBServers.inject(st);   // server browser: the tab "History", the filter bar, order and groups
    if (window.MXBHeading) window.MXBHeading.inject(st);   // Settings > Input: "Heading" in the Advanced list (module Heading dead zone, heading.js)
    if (window.MXBChat && window.MXBChat.scan) window.MXBChat.scan(st);   // chat switched off on this server? (betterchat.js -> plugin)
    document.getElementById("main-menu").hidden = true;
    var generic = [];
    visibleDialogs(st).forEach(function (d) {
      var r = RENDERERS[d.name];
      if (r) r(d, st); else generic.push(d);
    });
    var own = window.MXBMenus ? window.MXBMenus.dialogs(st) : [];   // own dialogs of the plugin (rendered like the game's)
    if (window.MXBSceneButton) own = own.concat(window.MXBSceneButton.dialogs(st));   // the "Scene" button of the 3D menus
    if (window.MXBMods) own = own.concat(window.MXBMods.dialogs(st));   // the MXB-Mods widget of the main menu (mxbmods.js, mods-dialog.js)
    if (window.MXBNotice) own = own.concat(window.MXBNotice.dialogs(st));   // a notice of the plugin (notice.js: "Restart MX Bikes")
    if (window.MXBThemeOpts) own = own.concat(window.MXBThemeOpts.dialogs());   // theme options (themeopts.js: Settings > Menus > Customize)
    if (window.MXBSettingsQuit) own = own.concat(window.MXBSettingsQuit.dialogs(st));   // Save / Discard / Back when leaving Settings with changes (settingsquit.js)
    if (window.MXBCrash) own = own.concat(window.MXBCrash.dialogs(st));   // after a crash with MXB-UI / TrackTalk: send a report? (crashprompt.js)
    if (window.MXBRetry) own = own.concat(window.MXBRetry.dialogs(st));   // "Retry" when joining hangs on "Syncing..." (retry.js)
    if (window.MXBMusic) own = own.concat(window.MXBMusic.dialogs(st));   // music: the "Music" button of the main menu, "Now playing"
    if (window.MXBWelcome) own = own.concat(window.MXBWelcome.dialogs(st));   // welcome dialog of a new installation (welcome.js)
    if (window.MXBServers && window.MXBServers.dialogs) own = own.concat(window.MXBServers.dialogs());   // the server browser's filter window (serverbrowser.js)
    if (window.MXBReport) own = own.concat(window.MXBReport.dialogs());   // "Report a problem": the theme's popups, on top of everything
    if (window.MXBPluginHud) own = own.concat(window.MXBPluginHud.dialogs(st));   // other plugins' live status card while riding (MXB TrackTalk)
    if (window.MXBStability) own = own.concat(window.MXBStability.dialogs(st, own));
    // a plugin asked for its window (ShowWindow - e.g. MXB TrackTalk's first setup): opened in the main menu once no popup / modal of
    // ours is in front (the welcome dialog, the update question, a notice)
    if (window.MXBPlugins && window.MXBPlugins.tryWanted) window.MXBPlugins.tryWanted(st, own.some(function (d) { return d.popup || d.modal; }));
    // our popups / modals always on top of our other dialogs (the MXB-Mods widget sat above the update question's dimmed background)
    own = own.filter(function (d) { return !(d.popup || d.modal); }).concat(own.filter(function (d) { return d.popup || d.modal; }));
    // the plugin window (side menu / undocked) above the widgets: it lies over the MXB-Mods widget, the widget keeps its size
    var isWin = function (d) { return /^idd_mxbui_window$/i.test(d.name || ""); };
    own = own.filter(function (d) { return !isWin(d) || d.popup || d.modal; }).concat(own.filter(function (d) { return isWin(d) && !(d.popup || d.modal); }));
    // riding (mtrack*): the game types into its chat itself (its own "chat open" state ends only with its own Enter / Esc), the page only
    // shows it - see widgets.js (edit box) and nav.js (rideLock)
    document.body.classList.toggle("ride", /^mtrack/i.test(st.page || ""));
    document.body.classList.toggle("on-replay", /(^|\/)replay(\/|$)/i.test(st.page || ""));   // (replay: no TrackTalk list / plugin cards over its panels)
    if (st.mxbSample && st !== sampleFor) applySample(st);   // editor page with sample riders / quick chat (tools/editor_states.py)
    // the quick chat belongs to the multiplayer track: another page (or an editor page without it) closes it
    if (window.MXBPlayers && window.MXBPlayers.isOpen() && !(st.mxbSample ? st.mxbSample.players : (window.MXB_PV_ANYTRACK ? /^mtrack/ : /^mtrackm/).test(st.page || ""))) window.MXBPlayers.close();
    if (window.MXBQuickChat && window.MXBQuickChat.isOpen() && !(st.mxbSample ? st.mxbSample.qchat : /^mtrackm/.test(st.page || ""))) window.MXBQuickChat.close();
    // the MXB-Mods browser (modsweb.js) is open: only its toolbar - the HTML layer lies over the browser's window
    var webOpen = !!(window.MXBModsWeb && window.MXBModsWeb.isOpen());
    document.body.classList.toggle("mx-browser", webOpen);
    if (webOpen) { generic = []; own = window.MXBModsWeb.dialogs(); }
    // the stacking: a question of the GAME (Exit?, errors - the dialogs under it are "blocked") lies over our widgets (MXB-Mods,
    // Scene button) too; our own popups stay on top of everything
    var lastBlocked = -1; generic.forEach(function (d, i) { if (d.blocked) lastBlocked = i; });
    var ownTop = own.filter(function (d) { return d.popup || d.modal; }), ownRest = own.filter(function (d) { return !(d.popup || d.modal); });
    var stack = lastBlocked < 0 ? generic.concat(ownRest, ownTop) : generic.slice(0, lastBlocked + 1).concat(ownRest, generic.slice(lastBlocked + 1), ownTop);
    window.MXBGeneric.render(stack, document.getElementById("generic"), CTX);
    if (window.MXBModsWeb) window.MXBModsWeb.place();   // (its area to the plugin)
    // a focused input field that is gone / hidden now (the game hides its chat box after Enter) sends no blur: give the keyboard back to the game
    var fa = document.activeElement;
    if (fa && /^(INPUT|TEXTAREA)$/.test(fa.tagName) && !fa.offsetParent) { fa.blur(); send("kbd	0"); }
    if (window.MXBRatio) window.MXBRatio.observe(st);   // the game's "Screen ratio" option (for Display ratio: Game)
    if (window.MXBGlobal) window.MXBGlobal.update(st);   // hint box (guide), tooltip
    document.body.classList.toggle("mx-viewer-ui", visibleDialogs(st).some(function (d) { return /^idd_viewer$/i.test(d.name); }));   // (modules.js help line)
    // Display only without controls (e.g. while riding: testing_hud) -> no mouse pointer, everything goes to the game
    // (checked once the page is complete, at the frame: the visibility check needs the layout - read in the middle of the render it
    // forced an extra layout of the whole page, a large part of the render time on slow PCs)
    checkInteractive();
    if (window.MXBThemeEnv) window.MXBThemeEnv.stamp();   // data-role / data-state / data-slot + runtime variables (themeenv.js)
    if (window.MXBTextFit) window.MXBTextFit.run();   // (themes with --text-fit: on - labels fit their fields)
    // preview/editor only: the game shows its 3D scene (rider + bike) behind the home pages - show a photo of it instead
    if (preview) document.body.classList.toggle("home-bg", visibleDialogs(st).some(function (d) { return /^idd_home$/i.test(d.name); }));
    if (preview) document.body.classList.toggle("bikes-bg", visibleDialogs(st).some(function (d) { return /^idd_bike(choose2?|info)$/i.test(d.name); }));   // (its own camera)
    // pit (offline pit box, multiplayer pit and its admin setup): the bike on its stand at the track; gate selection: the starting gate
    if (preview) document.body.classList.toggle("pit-bg", /^(pit\/|chat\/pit\/)/.test(st.page || ""));
    if (preview) document.body.classList.toggle("gate-bg", /(^|\/)gate_choose$/.test(st.page || ""));
    if (preview) { var db = document.getElementById("devbar"); db.textContent = "Preview | page: " + st.page; db.hidden = /[?&]clean/.test(location.search); }
    if (/selftest/.test(location.search)) reportRects();
    if (lastPos) updateHover(lastPos.x, lastPos.y);   // sent to the game only when it changes
    if (window.MXBMenus) window.MXBMenus.update(st);     // plugin settings tab "Menus" in the game's Settings
    if (window.MXBPlugins && window.MXBPlugins.decorate) window.MXBPlugins.decorate();   // (key items: icons of their bindings)
    if (window.MXBPad && window.MXBPad.decorateInputs) window.MXBPad.decorateInputs(visibleDialogs(st));   // Options > Input: the bindings as icons
    ownModalToPlugin();
    if (window.MXBRetry) window.MXBRetry.render(st);
    if (window.MXBPolls && window.MXBPolls.render) window.MXBPolls.render(st);   // (poll designs: your vote marked)
    if (window.MXBGeneric.centerModals) { window.MXBGeneric.centerModals(); requestAnimationFrame(window.MXBGeneric.centerModals); }   // popups / modals: always in the middle of the window, never larger (again after the text fitting)
    if (window.MXBPluginHud && window.MXBPluginHud.decorate) window.MXBPluginHud.decorate();   // (the TrackTalk card's key icon)
    if (window.MXBBadge) window.MXBBadge.place(st);     // version badge: in the bottom bar, next to its buttons
    window.MXBGeneric.closeStalePulls();   // a list whose field is gone (page changed) must not stay open
    if (window.MXBNav) window.MXBNav.afterRender(st);   // keyboard/gamepad focus
    if (window.MXBChat) window.MXBChat.decorate(st);   // better chat: HUD chat lines with avatar + name
    if (window.MXBReplayPad) window.MXBReplayPad.decorate();   // the replay: controller hint bar
    if (window.MXBFavorites) window.MXBFavorites.decorate();   // server browser: the note over the favourites list
    confirmPainted();
  }
  // Seamless switch: the plugin keeps the game's own menu on the screen until the page reports that it has drawn the
  // state (number "seq") completely - templates loaded, fonts in place - and the browser has shown that frame.
  var paintSeq = 0;
  function confirmPainted() {
    if (!paintSeq || window.MXBGeneric.busy() || !window.MXBFont.settled()) return;   // called again after the next render
    var seq = paintSeq; paintSeq = 0;
    requestAnimationFrame(function () { requestAnimationFrame(function () { send("painted	" + seq); }); });
  }
  // Redraw when the game font has loaded or the window size changes (font masks are in pixels)
  window.MXBGeneric.onChange = function () { if (state) render(state); };   // e.g. dialog template loaded later
  ["main", "chat", "data"].forEach(function (f) { window.MXBFont.load(f); });   // all game fonts at once: no text jumps later
  window.MXBFont.onReady(function () { if (state) render(state); });
  window.MXB.onStrings(function () { if (state) render(state); });
  var rz; window.addEventListener("resize", function () { clearTimeout(rz); rz = setTimeout(function () { if (state) render(state); }, 120); });
  var lastPos = null;
  // The mouse pointer shows only when the mouse is really moved: it goes away with keyboard / pad input and when a
  // page becomes operable from riding (the pause menu) without the mouse having moved just before - it showed a frame before the menu.
  var lastMove = 0, moveFrom = null;
  // (going idle: the next mouse event only sets the starting point - the layer reports the current position once when it comes on,
  // compared with an old one from before riding it counted as a movement and the pointer showed at once)
  function pointerIdle(on) { document.body.classList.toggle("mx-cursor-idle", !!on); if (on) moveFrom = null; }
  document.addEventListener("mousemove", function (e) {
    lastPos = { x: e.clientX, y: e.clientY };
    if (!moveFrom) moveFrom = { x: e.clientX, y: e.clientY };
    if (Math.abs(e.clientX - moveFrom.x) + Math.abs(e.clientY - moveFrom.y) > 2) { lastMove = Date.now(); moveFrom = { x: e.clientX, y: e.clientY }; pointerIdle(false); }
  });

  if (/selftest/.test(location.search)) {
    window.addEventListener("resize", function () { setTimeout(reportRects, 300); });
    window.MXBGeneric.onOpen = function () { setTimeout(reportRects, 50); };
  }
  // Tests only (?selftest): report button positions in device pixels
  function reportRects() {
    function rep(name, el) {
      if (!el || el.hidden || !el.offsetParent) return;
      var r = el.getBoundingClientRect();
      if (r.width < 1 || r.height < 1) return;
      send("log\tRECT " + name.toUpperCase() + " " + Math.round(r.left + r.width / 2) + " " + Math.round(r.top + r.height / 2));
    }
    // MXB-UI's own pages: every element's box (left top right bottom) - to measure layouts in the game (rows against their panel)
    document.querySelectorAll(".g-dlg.own .g-item[data-item]").forEach(function (el) {
      if (el.hidden || !el.offsetParent) return;
      var r = el.getBoundingClientRect(); if (r.width < 1 || r.height < 1) return;
      send("log\tBOX " + el.getAttribute("data-item").toUpperCase() + " " + Math.round(r.left) + " " + Math.round(r.top) + " " + Math.round(r.right) + " " + Math.round(r.bottom));
    });
    document.querySelectorAll("#main-menu button[data-item], .g-item[data-item]").forEach(function (el) {
      var n = el.getAttribute("data-item");
      if (el.classList.contains("w-bitmap") || el.classList.contains("w-text") || el.classList.contains("w-dark")) return;
      rep(n, el);
      if (el._b1) rep(n + ":B1", el._b1);
      if (el._b2) rep(n + ":B2", el._b2);
      if (el._knob) rep(n + ":KNOB", el._knob);
      if (el.classList.contains("w-list")) {
        var L = el._L, cr = el._cv && el._cv.getBoundingClientRect();
        if (L && cr) {
          for (var i = 0; i < 3; i++) send("log\tRECT " + n.toUpperCase() + ":ROW" + i + " " + Math.round(cr.left + (L.x0 || 0) + (L.rowsW / 2)) + " " + Math.round(cr.top + L.headH + (i + 0.5) * L.rowH));
          L.colX.forEach(function (x, c) { send("log\tRECT " + n.toUpperCase() + ":HC" + c + " " + Math.round(cr.left + (L.x0 || 0) + x + L.colW[c] / 2) + " " + Math.round(cr.top + L.headH / 2)); });
        }
      }
    });
    document.querySelectorAll(".drop .opt").forEach(function (o) { rep("OPT:" + o.dataset.i, o); });
  }
  // ------------------------------------------------- Keyboard / focus
  function focusables() {
    var top = state && topDialog(state);
    if (!top) return [];
    var scope = RENDERERS[top.name] ? document.getElementById("main-menu") : document.querySelector('#generic .g-dlg[data-name="' + top.name + '"]');
    if (!scope) return [];
    return Array.prototype.slice.call(scope.querySelectorAll("button:not([disabled])")).filter(function (b) { return !b.hidden; });
  }
  function applyFocus() {
    var f = focusables();
    document.querySelectorAll("button.focus").forEach(function (b) { b.classList.remove("focus"); });
    if (!f.length) return;
    if (focusIdx >= f.length) focusIdx = f.length - 1;
    if (focusIdx < 0) focusIdx = 0;
    if (keyboardUsed) f[focusIdx].classList.add("focus");
  }
  var keyboardUsed = false;
  // editor pages of the riding online chat: sample riders for Better chat, the quick chat opened (and a group chosen)
  var sampleFor = null;
  function applySample(st) {
    sampleFor = st; var s = st.mxbSample;
    if (window.MXBChat) window.MXBChat.msg({ type: "chatRiders", on: true, list: s.riders || [], cfg: { qcstyle: s.qcstyle | 0 } });   // (quick chat design of the sample page)
    if (window.MXBPlayers) window.MXBPlayers.sample(s.players || null);   // player view (TAB)
    var q = window.MXBQuickChat;
    if (q) {
      q.msg({ type: "qchat", open: !!s.qchat, auto: ["See you at the gate!", "Good moto, gg", "Brb, changing bikes"] });
      if (s.qchat) { q.pad(0); var dir = { up: 1, left: 4, right: 8, down: 2 }[s.qchat]; if (dir) { q.pad(dir); q.pad(0); } }
    }
  }
  // Keys from the game (plugin) or the browser -> keyboard/gamepad navigation (nav.js)
  var VK_NAV = { 38: "up", 40: "down", 37: "left", 39: "right", 13: "ok", 32: "ok", 27: "back", 8: "back", 9: "down", 33: "tabprev", 34: "tabnext" };
  function onKey(vk) {
    if (inputHeld()) return;   // (the input hold after an update, see CTX)
    pointerIdle(true);
    // Enter/Esc via the game window while an HTML input field has focus: pass it on to the field
    var ae = document.activeElement;
    if ((vk === 13 || vk === 27) && Date.now() - (window.MXB_FIELD_CLOSED || 0) < 500) return;   // Enter/Esc that just closed a value field: not for the menu
    if ((vk === 13 || vk === 27) && ae && ae.closest && (ae.closest(".w-edit") || ae.closest(".value-edit"))) {
      ae.dispatchEvent(new KeyboardEvent("keydown", { key: vk === 13 ? "Enter" : "Escape", bubbles: true })); return;
    }
    if (vk === 27 || vk === 8) { var op = window.MXBGeneric.openPull(); if (op) { op.close(); return; } }   // Esc closes an open dropdown list first
    // Esc closes our prompt / floating window first (our Settings pages: like a game tab, see menus.js close)
    if ((vk === 27 || vk === 8) && window.MXBMenus && window.MXBMenus.isOpen() && window.MXBMenus.close() !== false) return;
    if (vk === 32 && state && /^(home\/viewer|(chat\/)?pit\/photo)$/.test(state.page || "")) return;   // viewer / pit photo: Space is the game's (hide / show interface)
    if (window.MXBPlayers && window.MXBPlayers.key(vk)) return;   // player view (TAB) open: its keys
    if (window.MXBQuickChat && window.MXBQuickChat.key && window.MXBQuickChat.key(vk)) return;   // quick chat open: its keys
    var name = VK_NAV[vk];
    if (name && window.MXBNav && window.MXBNav.input(name)) return;
    if (vk === 27 || vk === 8) send("esc");   // no controls on the page (e.g. riding): Esc still goes to the game
  }
  document.addEventListener("keydown", function (e) {
    if (inputHeld()) { e.preventDefault(); e.stopPropagation(); return; }   // (the input hold after an update, see CTX)
    var map = { Escape: 27, Backspace: 8, ArrowUp: 38, ArrowDown: 40, ArrowLeft: 37, ArrowRight: 39, Tab: 9, Enter: 13, " ": 32, PageUp: 33, PageDown: 34 };
    if (e.target && /INPUT|TEXTAREA/.test(e.target.tagName) && e.key !== "Escape" && e.key !== "Enter") return;
    // Ctrl+Shift / Ctrl+Alt + key: the camera / sun keys of the old UI (modules) - to the plugin, never navigation
    // (the page has the keyboard after a click into it, the game window then does not see these keys)
    if (e.ctrlKey && (e.shiftKey || e.altKey)) {
      if (["Control", "Shift", "Alt"].indexOf(e.key) < 0) { e.preventDefault(); send("hotkey	" + e.keyCode + "	1	" + (e.shiftKey ? 1 : 0) + "	" + (e.altKey ? 1 : 0)); }
      return;
    }
    if (map[e.key] !== undefined) { e.preventDefault(); onKey(map[e.key]); }
  });

  // ------------------------------------------------- Original logo (TGA)
  // The installer copies ui/logo_ui.tga from the ui.pkz of the respective installation to img/.
  // Browsers cannot read TGA -> decode here (type 2 = raw, type 10 = RLE; 24/32 bit).
  function decodeTga(buf) {
    var b = new Uint8Array(buf), idLen = b[0], type = b[2];
    var w = b[12] | (b[13] << 8), h = b[14] | (b[15] << 8), bpp = b[16] >> 3, desc = b[17];
    if ((type !== 2 && type !== 10) || (bpp !== 3 && bpp !== 4)) throw new Error("TGA type not supported");
    var px = new Uint8ClampedArray(w * h * 4), p = 18 + idLen, n = 0;
    function put(o) { px[n] = b[o + 2]; px[n + 1] = b[o + 1]; px[n + 2] = b[o]; px[n + 3] = bpp === 4 ? b[o + 3] : 255; n += 4; }
    while (n < px.length) {
      if (type === 2) { put(p); p += bpp; continue; }
      var c = b[p++], cnt = (c & 127) + 1;
      if (c & 128) { for (var i = 0; i < cnt; i++) put(p); p += bpp; }
      else { for (var k = 0; k < cnt; k++) { put(p); p += bpp; } }
    }
    var cv = document.createElement("canvas"); cv.width = w; cv.height = h;
    var img = new ImageData(px, w, h), ctx = cv.getContext("2d");
    if (desc & 32) ctx.putImageData(img, 0, 0);
    else { var t = document.createElement("canvas"); t.width = w; t.height = h; t.getContext("2d").putImageData(img, 0, 0);
           ctx.translate(0, h); ctx.scale(1, -1); ctx.drawImage(t, 0, 0); }   // origin bottom left
    return cv.toDataURL("image/png");
  }
  // Original logo (converted by the installation from ui/logo_ui.tga to img/ui/logo_ui.png)
  (function () {
    var im = new Image();
    im.onload = function () { var el = document.getElementById("logo"); el.innerHTML = ""; im.className = "logo-img"; im.alt = "MX Bikes"; el.appendChild(im); };
    if (!(window.MXB_ASSETS && window.MXB_ASSETS.placeholder)) im.src = "img/ui/logo_ui.png";   // editor without ui.pkz: no logo request
  })();
  // ---------------------------------------------------------- Mouse pointer
  var cursor = document.getElementById("cursor");
  var hoverState = null;
  var hoverAt = null;   // the pointer's last place (null: outside)
  // The plugin window: its whole frame. By its rectangle - the frame, the labels and the gaps between the rows let the pointer pass through
  // (pointer-events: none), elementFromPoint finds nothing there and the wheel over them also reached the camera behind the window.
  function overPluginWindow(x, y) {
    var w = document.querySelector('.g-dlg[data-name="idd_mxbui_window" i] [data-item="ID_BITMAP" i]'), r = w && w.getBoundingClientRect();
    return !!r && r.width > 0 && x >= r.left && x < r.right && y >= r.top && y < r.bottom;
  }
  function updateHover(x, y) {
    hoverAt = [x, y];
    var el = document.elementFromPoint(x, y);
    var over = overPluginWindow(x, y) || !!(el && el.closest && el.closest("#main-menu, .g-item:not(.native):not(.w-bitmap):not(.w-text), button, .drop, [mx-act], .bc-name, .bc-gear, .bc-grip, .bc-resize"));   // (side menu: all of it - the game's camera must not turn behind it)
    if (over !== hoverState) { hoverState = over; send("hover\t" + (over ? 1 : 0)); }
  }
  document.addEventListener("mousemove", function (e) {
    updateHover(e.clientX, e.clientY);
    if (keyboardUsed) { keyboardUsed = false; applyFocus(); }
    cursor.style.display = (preview && !document.body.classList.contains("ed-test")) || document.body.classList.contains("passive") ? "none" : "block";   // (UI editor, test mode: like in the game)
    cursor.style.left = e.clientX + "px";
    cursor.style.top = e.clientY + "px";
  });
  document.addEventListener("mouseleave", function () { cursor.style.display = "none"; hoverAt = null; });
  setInterval(function () { if (hoverAt) updateHover(hoverAt[0], hoverAt[1]); }, 250);   // (a window opened, closed or moved under a resting pointer)
  // Hardware pointer (the pointer felt choppy): #cursor moved only when the game passed a mouse move on and
  // the page drew again. The theme's pointer (picture, shadow, size - whatever #cursor shows) is drawn once into pixels and the
  // plugin makes it the real Windows pointer, moved by Windows at the display's rate, or (borderless / fullscreen window) draws it
  // into every game frame itself. #cursor stays the fallback (older plugin,
  // UI editor) and is hidden once the plugin confirms ({"type":"hwcursor"} -> body.hw-cursor).
  // UI editor (test mode): the same picture becomes the browser's own pointer (CSS cursor) - #cursor lagged there as well.
  (function hardwarePointer() {
    var key = "", shown = null, busy = false, edStyle = null;
    var editor = function () { return preview && !!window.MXBEditorBridge; };
    var urlOf = function (s) { var m = /url\("?([^")]*)"?\)/.exec(s || ""); return m ? m[1] : null; };
    function load(src) { return new Promise(function (ok) { if (!src) { ok(null); return; } var im = new Image(); im.onload = function () { ok(im); }; im.onerror = function () { ok(null); }; im.src = src; }); }
    function place(g, im, x, y, w, h, size) {   // like the CSS background: "contain" (left top) or stretched
      if (!im) return;
      if (/contain/.test(size) && im.naturalWidth && im.naturalHeight) { var k = Math.min(w / im.naturalWidth, h / im.naturalHeight); g.drawImage(im, x, y, im.naturalWidth * k, im.naturalHeight * k); }
      else g.drawImage(im, x, y, w, h);
    }
    function image() {
      if (busy || (preview && !editor())) return;
      var ed = editor(), zoom = ed ? (window.MXBEditorBridge.scale || 1) : 1;
      var cs = getComputedStyle(cursor), a = getComputedStyle(cursor, "::after"), b = getComputedStyle(cursor, "::before");
      var dpr = (window.devicePixelRatio || 1) * zoom, w = parseFloat(cs.width) || 0, h = parseFloat(cs.height) || 0;   // (editor: its zoom)
      var main = urlOf(a.backgroundImage), shadow = urlOf(b.backgroundImage);
      var mt = /matrix\(([^)]+)\)/.exec(b.transform || ""), mv = mt ? mt[1].split(",").map(Number) : [1, 0, 0, 1, 0, 0];
      var sx = mv[4] || 0, sy = mv[5] || 0, sprite = cursor.classList.contains("sprite") || !!cs.getPropertyValue("--pointer-image").trim();   // (tip top left)
      var k = [main, shadow, w, h, sx, sy, dpr, a.backgroundSize, b.backgroundSize, sprite].join("|");
      if (k === key || !main || w < 1 || h < 1) return;
      busy = true;
      Promise.all([load(main), load(shadow)]).then(function (ims) {
        busy = false; key = k;
        var W = Math.min(256, Math.ceil((w + Math.max(0, sx)) * dpr)), H = Math.min(256, Math.ceil((h + Math.max(0, sy)) * dpr));
        var cv = document.createElement("canvas"); cv.width = W; cv.height = H;
        var g = cv.getContext("2d"); g.scale(dpr, dpr);
        place(g, ims[1], sx, sy, w, h, b.backgroundSize); place(g, ims[0], 0, 0, w, h, a.backgroundSize);
        var px; try { px = g.getImageData(0, 0, W, H).data; } catch (e) { return; }   // (a picture from elsewhere: no pixels - #cursor stays)
        var bin = "";
        for (var i = 0; i < px.length; i += 4) bin += String.fromCharCode(px[i + 2], px[i + 1], px[i], px[i + 3]);   // RGBA -> BGRA
        var hx = sprite ? 0 : Math.round(w / 2 * dpr), hy = sprite ? 0 : Math.round(h / 2 * dpr);
        if (ed) {   // browser pointer: the picture at the screen's pixel density, hot spot in CSS pixels
          var url = cv.toDataURL("image/png"), r = window.devicePixelRatio || 1;
          if (!edStyle) { edStyle = document.createElement("style"); document.head.appendChild(edStyle); }
          edStyle.textContent = "html body.ed-test, html body.ed-test * { cursor: -webkit-image-set(url(\"" + url + "\") " + r + "x) " + Math.round(hx / r) + " " + Math.round(hy / r) + ", auto !important; }";
          document.body.classList.add("hw-cursor");
          return;
        }
        send("hwcur\timg\t" + W + "\t" + H + "\t" + hx + "\t" + hy + "\t" + btoa(bin));
        sync();
      });
    }
    function sync() {   // shown while the page would show #cursor
      if (preview) { image(); return; }
      var b = document.body.classList, want = !b.contains("passive") && !b.contains("mx-cursor-hidden") && !b.contains("mx-cursor-idle");
      if (want !== shown) { shown = want; send("hwcur\tshow\t" + (want ? 1 : 0)); }
    }
    new MutationObserver(sync).observe(document.body, { attributes: true, attributeFilter: ["class"] });
    // the on-screen keyboard is open: the game gets no buttons / D-pad meanwhile (it reads the pad itself - the D-pad also turned the
    // rider's head while typing)
    var oskWas = false;
    new MutationObserver(function () { var o = document.body.classList.contains("osk-open"); if (o !== oskWas) { oskWas = o; send("padblock\t" + (o ? 1 : 0)); } })
      .observe(document.body, { attributes: true, attributeFilter: ["class"] });
    setInterval(image, 1000);   // theme / size / pointer changed: a new picture (only when something changed)
    image(); sync();
  })();
  document.addEventListener("mousedown", function (e) { updateHover(e.clientX, e.clientY); });

  document.getElementById("btn-native").onclick = function () { send("native"); };

  // ------------------------------------------- Preview without game (browser)
  function btn(name, y, text) { return { type: 1, hidden: 0, disabled: 0, fs: 0.022222, align: 2, name: name, text: text, textid: "", rect: [0, 0.2125, y, y + 0.0444] }; }
  var MAIN = { h: 4096 + 1048576, name: "main_menu", visible: 1, modal: 0, blocked: 0, items: [
    { type: 12, hidden: 0, disabled: 0, name: "ID_DARKBOX" },
    btn("id_testing", 0.2778, "Testing"), btn("id_settings", 0.7222, "Settings"), btn("id_exit", 0.8111, "Exit"),
    btn("id_viewreplays", 0.4333, "View Replays"), btn("id_profiles", 0.5889, "Profiles"),
    btn("ID_MULTIPLAYER", 0.3444, "Race"), btn("ID_HOME", 0.9667, ""), btn("ID_BESTLAPS", 0.5, "Best Laps"),
    btn("ID_BIKE", 0.6556, "Bike Selection"), Object.assign(btn("ID_ERROR", 0.9667, "!"), { hidden: 1 })
  ] };
  var EXIT = { h: 8192 + 1048576, name: "exit_confirm", visible: 1, modal: 0, blocked: 0, items: [
    { type: 12, hidden: 0, disabled: 0, name: "idc_darkbox1", rect: [0, 1, 0, 1], color: 0x7f000000 },
    { type: 11, hidden: 0, disabled: 0, name: "ID_BITMAP", sprite: "dialog600x200.tga", rect: [0.3125, 0.6875, 0.388889, 0.611111] },
    { type: 12, hidden: 0, disabled: 0, name: "ID_DARKBOX1", rect: [0.31875, 0.68125, 0.566667, 0.6], color: 0x7f000000 },
    btn("id_no", 0.5667, "No"), btn("id_yes", 0.5667, "Yes"),
    { type: 10, hidden: 0, disabled: 0, name: "ID_TEXT", text: "Exit MX Bikes?", textid: "exit_confirm", fs: 0.022222, align: 2, rect: [0.31875, 0.68125, 0.4, 0.422222] }
  ] };
  EXIT.items[3].rect = [0.58125, 0.68125, 0.566667, 0.6]; EXIT.items[4].rect = [0.31875, 0.41875, 0.566667, 0.6];
  var pv = { type: "state", active: true, toggleKey: "F9", page: "home/main_menu", guide: "ID_PROFILES", dialogs: [MAIN] };

  if (window.MXBNav) window.MXBNav.init({ send: function (m) { send(m); } });
  if (window.MXBMenus) window.MXBMenus.init(function (m) { send(m); }, function () { if (state) render(state); });
  if (window.MXBSettingsQuit) window.MXBSettingsQuit.init(function () { if (state) render(state); }); if (window.MXBThemeOpts) window.MXBThemeOpts.init(function () { if (state) render(state); }); if (window.MXBMusic) window.MXBMusic.init(function () { if (state) render(state); }); if (window.MXBPluginHud) window.MXBPluginHud.init(function () { if (state) render(state); }); if (window.MXBMods) window.MXBMods.init(function () { if (state) render(state); }); if (window.MXBModsWeb) window.MXBModsWeb.init(function () { if (state) render(state); }); if (window.MXBNotice) window.MXBNotice.init(function () { if (state) render(state); }); if (window.MXBCrash) window.MXBCrash.init(function () { if (state) render(state); }); if (window.MXBRetry) window.MXBRetry.init(function (m) { send(m); }, function () { if (state) render(state); });
  window.MXB_STATE = function () { return state; };   // (retry.js: the last state)   // (plugin status cards)
  if (window.MXBSceneButton) window.MXBSceneButton.init(function () { if (state) render(state); });
  function startPreview() {
    window.MXB_PREVIEW = { render: render, state: function () { return state; } };   // for the editor's test mode
    document.body.classList.add("preview");
    var bgm = /[?&]bg=([^&]+)/.exec(location.search);   // preview: game image as background (Render-Preview.ps1 -Background)
    if (bgm) document.body.style.background = "#000 url(" + decodeURIComponent(bgm[1]) + ") center / cover no-repeat";
    window.MXB.loadStaticGameStrings((/[?&]lang=([a-z]+)/.exec(location.search) || [0, "english"])[1]);
    document.getElementById("devbar").hidden = false;
    window.MXB.setInputs([0.35, 0.8, 0.25, 0, 0.6, -0.4, 0.3]);   // sample values for the input monitor
    var sm = /[?&]state=([^&]+)/.exec(location.search);
    if (sm) {   // replay a state recorded in the game (state.json from %LOCALAPPDATA%\MXBikesHtmlUI)
      fetch(decodeURIComponent(sm[1])).then(function (r) { return r.json(); }).then(function (st) { render(st); })
        .catch(function (e) { document.getElementById("devbar").textContent = "state.json could not be loaded: " + e; });
      return;
    }
    if (/exit/.test(location.search)) { MAIN.blocked = 1; pv.dialogs = [MAIN, EXIT]; }
    render(pv);
  }
  function previewSend(msg) {
    if (window.MXB_SIM && window.MXB_SIM(msg)) return;   // editor test mode simulates the game
    var p = msg.split("\t");
    console.log("-> game:", msg);
    if (p[0] === "click" && /^id_exit$/i.test(p[2])) { MAIN.blocked = 1; pv.dialogs = [MAIN, EXIT]; }
    else if ((p[0] === "click" && /^id_no$/i.test(p[2])) || (p[0] === "esc" && pv.dialogs.length > 1)) { MAIN.blocked = 0; pv.dialogs = [MAIN]; }
    else if (p[0] === "esc") { MAIN.blocked = 1; pv.dialogs = [MAIN, EXIT]; }
    else if (p[0] === "click" && /^id_profiles$/i.test(p[2])) pv.guide = null;
    else { document.getElementById("devbar").textContent = "Would trigger in game: " + msg.replace(/\t/g, " | "); return; }
    render(pv);
  }

  // ------------------------------------------------------------- Connection
  if (bridge) {
    bridge.addEventListener("message", function (e) {
      var m = e.data;
      if (!m) return;
      try {
        if (m.type === "strings") { window.MXB.setGameStrings(m); return; }
      if (m.type === "inputs") { window.MXB.setInputs(m.v); if (/selftest/.test(location.search) && !window.__il) { window.__il = 1; send("log\tinputs-log first values " + m.v.join(",")); } return; }
      if (m.type === "idle") { document.body.classList.add("mx-idle"); return; }   // the plugin freezes the page: empty stage until the next state
      if (m.type === "state") {
          document.body.classList.remove("mx-idle");
          // (widgets.js repeater: a state arrived = the game has handled the last step)
          window.MXB_STATE_N = (window.MXB_STATE_N || 0) + 1;
          if (m.toggleKey) window.MXBToggleKey = m.toggleKey;   // (Settings > Interface and the welcome dialog name the key that switches the interface)
          if (m.uiKey) window.MXBUiKey = m.uiKey;   // (the key that hides / shows the whole interface - Settings > Interface)
          if (m.seq) paintSeq = m.seq;
          var t0 = performance.now();
          render(m);
          var dt = performance.now() - t0;
          if (dt > 30 || /selftest/.test(location.search)) send("log\trender " + m.page + " " + dt.toFixed(1) + " ms");
        }
        else if (window.MXBMods && window.MXBMods.msg(m)) {}   // MXB-Mods widget (mxbmods.js)
      else if (window.MXBModsWeb && window.MXBModsWeb.msg(m)) {}   // the MXB-Mods browser (modsweb.js)
      else if (window.MXBNotice && window.MXBNotice.msg(m)) {}
      else if (window.MXBThemeOpts && window.MXBThemeOpts.msg(m)) {}
      else if (window.MXBCrash && window.MXBCrash.msg(m)) {}   // a notice (notice.js)
      else if (window.MXBPluginHud && window.MXBPluginHud.msg(m)) {}   // other plugins' live status cards (pluginhud.js)
        else if (window.MXBModules && window.MXBModules.msg(m)) {}   // optional modules: curtain, vignette, showcase (modules.js)
        else if (m.type === "welcome" && window.MXBWelcome) window.MXBWelcome.msg(m);   // welcome dialog (welcome.js)
        else if (m.type === "report" && window.MXBReport) window.MXBReport.msg(m);   // "Report a problem" window (report.js)
        else if (m.type === "reports" && window.MXBMyReports) window.MXBMyReports.msg(m);   // "My Reports": the replies to the player's reports (myreports.js)
        else if (m.type === "sprite" && window.MXBSprite) window.MXBSprite.set(m);   // a game sprite for a list's image cells (sprites.h)
        else if (m.type === "key") onKey(m.vk);
        else if (m.type === "togglekey" && window.MXBMenus) window.MXBMenus.toggleKeyMsg(m);   // the key that switches the interface (Settings > Interface)
        else if (m.type === "uikey" && window.MXBMenus) window.MXBMenus.uiKeyMsg(m);   // the key that hides / shows the interface (Settings > Interface)
        else if (m.type === "uihidden") {}   // the interface was hidden / shown (the plugin stops drawing - nothing to do on the page)
        else if (m.type === "pvtest") window.MXB_PV_ANYTRACK = true;   // (test: the player view also on an offline track)
        else if (m.type === "pad" && window.MXBPlugins && window.MXBPlugins.padCapture && window.MXBPlugins.padCapture(m.b)) {}   // (a key item waits: the pad binds)
        else if (m.type === "pad" && window.MXBNav) { if (m.b && !m.h) pointerIdle(true); if (m.h) window.MXBNav.padBeat(m.b); else window.MXBNav.pad(m.b, true); }   // gamepad (XInput) via the plugin; h = still held
        else if (m.type === "themes" && window.MXBMenus) window.MXBMenus.themes(m.list, m.current);   // installed themes
    else if (m.type === "plugins" && window.MXBMenus) window.MXBMenus.plugins(m.list);            // other plugins with settings (page "Plugins")
    else if (m.type === "plugin" && window.MXBMenus) window.MXBMenus.plugin(m.h, m.json);        // a plugin's settings description
    else if (m.type === "pluglang" && window.MXBPlugins && window.MXBPlugins.lang) window.MXBPlugins.lang(m);   // a plugin's own language file (loader: ExtLangFile)
    else if (m.type === "plugwin" && window.MXBPlugins && window.MXBPlugins.want) window.MXBPlugins.want(m.id, m.page);   // a plugin asks for its window (ShowWindow)
    else if (m.type === "plugopen" && window.MXBPlugins && window.MXBPlugins.apiOpen) window.MXBPlugins.apiOpen(m.id, m.page);   // a plugin opens its window now (OpenWindow, API 4)
    else if (m.type === "barbtns" && window.MXBMusic && window.MXBMusic.plugButtons) window.MXBMusic.plugButtons(m.list);   // other plugins' buttons in the main menu's top bar (SetMenuButton, API 5)
    else if (m.type === "plugclose" && window.MXBPlugins && window.MXBPlugins.apiClose) window.MXBPlugins.apiClose();   // ... and closes it (CloseWindow)
    else if (m.type === "float" && window.MXBMenus) window.MXBMenus.float(m.open, m.plugin, m.side);
    else if (m.type === "update" && window.MXBMenus) window.MXBMenus.update_(m);   // self-update: state / question
    else if (m.type === "badge" && window.MXBBadge) window.MXBBadge.set(m);   // version badge (Ctrl+V): badge.js   // floating plugin settings window (key / pause menu)
      } catch (err) { send("log\tJS error: " + err); }
    });
    window.onerror = function (msg, src, line) { send("log\tJS error: " + msg + " @" + line); };
    send("ready");
    if (/[?&]uifps=1/.test(location.search)) (function () {   // htmlui.ini perf=1: every 5 s, measure the page's own frame rate for 2 s and log it
      function run() {
        var n = 0, t0 = performance.now(), last = t0, worst = 0;
        (function f(t) { n++; if (t - last > worst) worst = t - last; last = t;
          if (t - t0 < 2000) requestAnimationFrame(f);
          else send("log\tui frames: " + n + " in " + Math.round(t - t0) + " ms = " + (n * 1000 / (t - t0)).toFixed(1) + " fps, worst gap " + worst.toFixed(1) + " ms, refresh " + (window.devicePixelRatio || 1)); })(t0);
      }
      setInterval(function () { if (!document.hidden) run(); }, 5000);
    })();
    (function () {   // load timing for the log (startup speed)
      var nv = performance.getEntriesByType && performance.getEntriesByType("navigation")[0];
      send("log\tpage timing: ready at " + Math.round(performance.now()) + " ms" + (nv ? " (request " + Math.round(nv.requestStart) + ", response " + Math.round(nv.responseEnd) + ")" : ""));
      window.addEventListener("load", function () {
        var res = (performance.getEntriesByType("resource") || []).slice(0, 8);
        send("log\tpage timing: load at " + Math.round(performance.now()) + " ms; slowest: " + res.map(function (r) { return r.name.split("/").pop() + " " + Math.round(r.startTime) + "+" + Math.round(r.duration); }).join(", "));
      });
    })();
  } else {
    startPreview();
  }
})();
