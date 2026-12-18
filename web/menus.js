/* MXB-UI - own settings pages as extra tabs in the game's Settings: "Menus" and "Plugins".
 *
 * The game's Settings have the tabs Input ... Simulation (dialog idd_options). This module adds our tabs after them
 * (in a row or a column - the theme's template decides) and opens the page's own dialog over the settings area:
 *   Menus   - idd_mxbui_options (menus-dialog.js): theme table with preview and details, reload, classic interface
 *   Plugins - idd_mxbui_plugins (plugins-dialog.js + plugins.js): the settings of other plugins
 * The dialogs are rendered by the same generic renderer as the game's dialogs - themes style/arrange them with
 * themes/<name>/dialogs/<dialog>.html and the UI editor edits them like any game page.
 * In the UI editor nothing is applied (project scope) - the editor's test mode only reports what would happen.
 * Theme list: from the plugin ({type:"themes", list:[...]}, also themes installed later), otherwise themes/index.json.
 */
(function () {
  "use strict";

  var G = window.MXBGeneric, T = G.TYPE, OPEN = null, sendFn = function () {}, themes = null, desc = {}, info = {}, sel = -1;
  var EDITOR = /[?&]editor(&|$)/.test(location.search);
  // self-update (plugin -> {"type":"update",...}): state for the "Updates" section, and the question at start
  var upd = { state: "idle", current: "", mode: "start" }, promptOpen = false, promptShown = false, promptDone = {};
  var promptHere = false;   // the update window was asked for on Settings > Interface ("Choose updates"): shown there, not only in the main menu
  var plugUpOpen = false;   // "Plugin Updates": the channel of each plugin (a popup over the Interface page)
  var creditsOpen = false;   // "Credits & licenses" (a popup over the Interface page)
  // UI editor: no plugin sends the state - a sample like in the game (version from version.txt, written by Build-Editor)
  if (EDITOR) {
    upd = { state: "none", current: "", mode: "start", interval: 30, channel: "stable", checked: "12:00" };
    fetch("version.txt").then(function (r) { return r.ok ? r.text() : ""; }).then(function (t) { upd.current = String(t || "").trim(); if (OPEN) request(); }).catch(function () {});
  }
  var current = ((/[?&]theme=([\w-]+)/.exec(location.search) || [0, "original"])[1]);

  // ================================================================== page "Menus": themes
  function apply(name) {
    if (!name || name === current || name === "----") return;
    if (window.chrome && window.chrome.webview) { remember(); sendFn("theme\t" + name); return; }   // plugin saves it in <save path>\\mxb-ui\\settings.ini and reloads
    var u = location.search.replace(/([?&])theme=[\w-]*&?/, "$1").replace(/[?&]$/, "");   // browser preview: new URL
    location.search = (u ? u + "&" : "?") + "theme=" + encodeURIComponent(name);
  }
  // a theme switch / reload loads the page anew: afterwards the Menus page opens again (it came back on Input)
  // the theme list follows the theme folder while the Menus page is open (a theme copied in / deleted shows up without a restart)
  var pollT = 0;
  function themesPoll() {
    if (pollT || EDITOR || !(window.chrome && window.chrome.webview)) return;
    pollT = setInterval(function () { if (OPEN !== "menus") { clearInterval(pollT); pollT = 0; return; } sendFn("themes"); }, 3000);
  }
  function remember() { try { sessionStorage.setItem("mxb-reopen", "menus"); } catch (e) {} }
  // returns false = not handled here: the normal path sends it on, e.g. to the editor's test mode
  function menusAct(item, action, value) {
    var names = themes || [current];
    if (item === "mx_theme_list" && action === "select") {
      var v = +value;
      if (names[v] === SEP) v = names[v > sel ? v + 1 : v - 1] !== undefined ? (v > sel ? v + 1 : v - 1) : sel;   // (the separator row: on to the next theme)
      sel = v; if (OPEN) request(); return EDITOR ? false : true;
    }
    if (EDITOR) return false;   // UI editor: show only - no theme switch, reload or classic interface
    if (item === "mx_theme_list" && action === "dbl") apply(names[+value]);
    else if (item === "mx_apply") apply(names[sel]);
    else if (item === "mx_reload") { remember(); if (window.chrome && window.chrome.webview) sendFn("reload"); else location.reload(); }
    else if (item === "mx_classic") sendFn("native");
    else if ((item === "mx_togglekey" || item === "mx_uikey") && action === "click" && Date.now() - capEndAt < 700) return true;   // (the key that was just chosen - Enter / A on the focused button - must not open the next capture)
    else if (item === "mx_togglekey" && action === "click") { tkCapture = !tkCapture; tkNote = ""; if (tkCapture && ukCapture) { ukCapture = false; sendFn("uikey\tcancel"); } sendFn(tkCapture ? "togglekey\tcapture" : "togglekey\tcancel"); request(); }   // "Switch interface key": the next key (below)
    else if (item === "mx_uikey" && action === "click") { ukCapture = !ukCapture; ukNote = ""; if (ukCapture && tkCapture) { tkCapture = false; sendFn("togglekey\tcancel"); } sendFn(ukCapture ? "uikey\tcapture" : "uikey\tcancel"); request(); }   // "Hide interface key" (below)
    else if (item === "mx_theme_folder") { sendFn("themesfolder"); themesPoll(); }
    else if (item === "mx_customize" && (action === "click" || action === "select") && window.MXBThemeOpts) window.MXBThemeOpts.open();   // theme options (themeopts.js)
    else if (item === "mx_snd_route" && action === "pick" && window.MXBSound) { window.MXBSound.setRoute(+value === 1 ? "page" : "game"); request(); }
    else if (item === "mx_uiscale" && action === "pick" && window.MXBRatio) { var sv = window.MXBRatio.SCALES[+value]; if (sv) window.MXBRatio.setScale(sv); request(); }
    else if (item === "mx_ratio" && action === "pick" && window.MXBRatio) { var rv = window.MXBRatio.LIST[+value]; if (rv) window.MXBRatio.set(rv[0]); request(); }
    else if (item === "mx_lang" && action === "pick" && window.MXB && window.MXB.setUiLang) { var ll = window.MXB.uiLangs(), i = +value; window.MXB.setUiLang(i <= 0 ? "auto" : (ll[i - 1] || ["auto"])[0]); request(); }
    else if (item === "mx_osk_on" && action === "pick" && window.MXBOsk) { window.MXBOsk.setEnabled(+value === 0); request(); }
    else if (item === "mx_pad_icons" && action === "pick" && window.MXBPad) { window.MXBPad.set(["auto", "xbox", "ps", "ps4"][+value] || "auto"); request(); }   // Auto / Xbox / PS5 / PS4
    else if (item === "mx_osk_layout" && action === "pick" && window.MXBOsk) { window.MXBOsk.setLayout(["auto", "en", "de"][+value] || "auto"); request(); }
    else if (item === "mx_credits") { creditsOpen = true; request(); }   // "Credits & licenses": a window of its own
    else if (item === "mx_welcome" && action === "click") sendFn("welcome\trestart");   // the welcome dialog once more (shown in the main menu)
    else if (item === "mx_myreports") sendFn("report\topen\tmine");   // "My Reports": the replies to the player's reports (myreports.js, in the report window)
    else if (item === "mx_report") sendFn("report\topen");   // "Report a problem" (report.js; the plugin opens the window)
    else if (item === "mx_upd_plugins") { plugUpOpen = true; request(); }
    else if (item === "mx_upd_check") sendFn("update\tcheck");
    else if (item === "mx_upd_install" && window.MXBMenusDialog.offers(upd).length > 1) { promptOpen = true; promptHere = true; request(); }   // several: the update window, here on the page (a tick each)
    else if (item === "mx_upd_install") { sendFn("update\tinstall"); startInstalling(window.MXBMenusDialog.offers(upd).some(function (x) { return x.id === "mxb-ui"; })); }   // (everything on offer)
    else if (item === "mx_upd_channel" && action === "pick") sendFn("update\tchannel\t" + (+value === 1 ? "preview" : "stable"));   // Stable / Preview
    else if (item === "mx_upd_mode" && action === "pick") sendFn("update\tmode\t" + (["off", "1", "30"][+value] || "30"));   // Off / 1 min / 30 min
    return true;
  }
  // Settings > Interface > "Switch interface key": click, then press the key (F1 - F24, or Ctrl + key; Esc cancels). The plugin checks it again
  // (not the plugin window's key, not F10) and keeps it in settings.ini; plugins' own key bindings are checked here
  var tkCapture = false, tkNote = "";
  function tr(t) { return window.MXB && window.MXB.tr ? window.MXB.tr(t) : t; }
  function chordNorm(t) { return String(t).toLowerCase().replace(/\s/g, "").split("+").sort().join("+"); }   // "Ctrl + Shift + I" = "shift+ctrl+i": the same keys in any order
  function tkClash(name) {
    var hit = "";
    var list = window.MXBPlugins && window.MXBPlugins.keyTexts ? window.MXBPlugins.keyTexts() : [];
    list.forEach(function (k) { if (!hit && chordNorm(k.text) === chordNorm(name)) hit = k.plugin; });
    return hit;
  }
  // Settings > Interface > "Hide interface key" (the interface switch, plugin API 3): click, then press an F-key, or Ctrl (+ Alt / Shift) + a key.
  // The plugin checks it again (not F10, not the keys of MXB-UI); plugins' own bindings are checked here like above
  var ukCapture = false, ukNote = "";
  function ukPick(raw) {
    var name = String(raw || ""), n = name.replace(/^(Ctrl\+)?(Alt\+)?(Shift\+)?/, "");
    if (!/^Ctrl\+/.test(name) && !/^F\d+$/.test(n)) ukNote = tr("Only an F-key, or Ctrl + a key");
    else if (n === "F10") ukNote = tr("F10 belongs to Windows");
    else if (tkClash(name)) ukNote = tr("Used by") + ": " + tkClash(name);
    else { sendFn("uikey\t" + name); ukNote = ""; }
    ukCapture = false;
    request();
  }
  function ukMsg(m) {   // the plugin's answer
    if (m.captured !== undefined) { ukPick(m.captured); return; }
    if (m.cancel) { ukCapture = false; if (OPEN) request(); return; }
    if (m.ok && m.key) { window.MXBUiKey = m.key; ukNote = ""; }
    else ukNote = tr("This key cannot be used");
    if (OPEN) request();
  }
  function tkPick(raw) {   // the plugin reports the first key pressed while the page waits (it polls the keys itself)
    var name = String(raw || ""), n = name.replace(/^Ctrl\+/, "");
    if (/(Alt|Shift)\+/.test(name)) tkNote = tr("Alt and Shift are not used here");
    else if (!/^Ctrl\+/.test(name) && !/^F\d+$/.test(n)) tkNote = tr("Only an F-key, or Ctrl + a key");
    else if (name === "F10") tkNote = tr("F10 belongs to Windows");
    else if (tkClash(name)) tkNote = tr("Used by") + ": " + tkClash(name);
    else { sendFn("togglekey\t" + name); tkNote = ""; }
    tkCapture = false;
    request();
  }
  function tkMsg(m) {   // the plugin's answer
    if (m.captured !== undefined) { tkPick(m.captured); return; }
    if (m.cancel) { tkCapture = false; if (OPEN) request(); return; }
    if (m.ok && m.key) { window.MXBToggleKey = m.key; tkNote = ""; }
    else tkNote = tr("This key cannot be used");
    if (OPEN) request();
  }
  var promptSince = 0;
  var updSel = {};   // the update window's ticks: id -> true / false; MXB-UI's own parts are ticked by default, another plugin's update is NOT (it comes from that plugin's own address and key)
  var OWN_UPDATES = ["mxb-ui", "tracktalk", "runtime-fixes"];
  function updTicked(id) { return updSel[id] === undefined ? OWN_UPDATES.indexOf(id) >= 0 : updSel[id] !== false; }
  function offerKey(m) { return window.MXBMenusDialog.offers(m || upd).map(function (x) { return x.id + ":" + x.version; }).join(","); }
  function promptAct(item, action, value) {
    // the first second after it appeared: no input (a press meant for the menu must not install or dismiss it)
    if (Date.now() - promptSince < 1000) return true;
    var ck = /^mx_upd_ck_(.+)$/.exec(item || "");
    if (ck) { updSel[ck[1]] = !updTicked(ck[1]); request(); return true; }   // (a tick: toggled)
    if (item === "mx_upd_pinstall") {
      var offs = window.MXBMenusDialog.offers(upd), ids;
      // ONE offer: the window has no tick boxes and says "Install now" - it is installed whatever plugin it is (another plugin's
      // update was "not ticked" by default, so the button did nothing at all)
      if (offs.length === 1) ids = [offs[0].id]; else ids = offs.map(function (x) { return x.id; }).filter(updTicked);
      if (!ids.length) { sendFn("log\tupdate window: install pressed with nothing ticked"); return true; }   // (nothing ticked: nothing to do)
      sendFn("log\tupdate window: install " + ids.join(","));
      sendFn("update\tinstall\t" + ids.join(",")); startInstalling(ids.indexOf("mxb-ui") >= 0);
    }
    else if (item === "mx_upd_pskip") sendFn("update\tskip");
    else if (item === "mx_upd_plater") sendFn("update\tlater");
    else if (!/^mx_upd_p(later)$/.test(item)) return true;
    promptOpen = false; promptHere = false; promptDone[offerKey()] = true; request();
    return true;
  }
  // "Install now": a window over everything until MXB-UI has reloaded (the question closed at once and the menus could be used -
  // then the interface reloaded under the player's hands); a failed update says why
  var installing = null;   // null | {at, failed: "" | error}
  // ui: MXB-UI itself is among them (it reloads at the end); only plugins: the window goes when they are done
  function startInstalling(ui) {
    installing = { at: Date.now(), failed: "", ui: ui !== false };
    // MXB-UI itself: the page loads again when it is installed - app.js holds the input for a moment then (no press on a half-loaded menu)
    if (ui !== false) { try { localStorage.setItem("mxbui.afterUpdate", String(Date.now())); } catch (e) {} }
    settleLater(); request();
  }
  // "Switch interface key" / "Hide interface key": the game's own waiting window (like every key assignment) - the key itself is read by
  // the plugin; Cancel (or Esc) ends it. A press that is still held when the window opens does not cancel it at once.
  var capSince = 0, capEndAt = 0, wasCap = false;
  function keyCaptureDialogs() {
    var cap = tkCapture || ukCapture;
    if (cap && !wasCap) capSince = Date.now();
    if (!cap && wasCap) capEndAt = Date.now();
    wasCap = cap;
    if (!cap || EDITOR) return [];
    var d = window.MXBPopup.build({ name: "idd_mxbui_waitkey", handle: 0x7f00a00d, title: tkCapture ? "Switch interface key" : "Hide interface key",
      lines: ["Waiting for key ...", "​"], buttons: [{ name: "mx_key_cancel", text: "Cancel" }] });
    d.onAct = function (n) {
      if (n === "mx_key_cancel" && Date.now() - capSince > 500) {
        if (tkCapture) { tkCapture = false; sendFn("togglekey	cancel"); }
        if (ukCapture) { ukCapture = false; sendFn("uikey	cancel"); }
        capEndAt = Date.now(); wasCap = false; request();
      }
      return true;
    };
    return [d];
  }
  function installDialogs() {
    if (!installing || EDITOR) return [];
    if (upd.state === "ready" && Date.now() - installing.at > 20000) { installing = null; return []; }   // (installed, but no reload came: the Menus page / a notice says the rest)
    if (installing.failed) {
      var f = window.MXBPopup.build({ name: "idd_mxbui_updating", handle: 0x7f00a00c, title: "The update could not be installed",
        lines: [installing.failed, "MXB-UI keeps running as it is. Settings > Interface: Check again."], buttons: [{ name: "mx_upd_failok", text: "OK" }] });
      f.onAct = function (n) { if (n === "mx_upd_failok") { installing = null; request(); } return true; };
      return [f];
    }
    var d = window.MXBPopup.build({ name: "idd_mxbui_updating", handle: 0x7f00a00c, title: "Installing the update",
      lines: installing.ui ? ["MXB-UI " + (upd.version || "") + " is being downloaded and installed.", "MXB-UI restarts by itself in a moment - please wait.", "\u200b"]
                           : ["The updates are being downloaded and installed - please wait.", "\u200b"],   // (an empty last line: the turning ring sits there)
      buttons: [{ name: "mx_upd_wait", text: upd.state === "downloading" && upd.progress > 0 ? "Downloading ... " + upd.progress + " %" : "Please wait ..." }] });
    d.items.forEach(function (it) { if (it.name === "mx_upd_wait") it.disabled = 1; });
    d.onAct = function () { return true; };   // (nothing to press - B / Esc do nothing either: an own dialog without Cancel)
    return [d];
  }
  // (the window's own end is checked again a moment later: a plugin installed within the 2 s gave its last message before the
  // window may close and none after it - the window stayed for good, reported 2026-12-13 with a TrackTalk update)
  var settleTimer = 0;
  function settleLater() { clearTimeout(settleTimer); if (installing && !installing.failed) settleTimer = setTimeout(function () { if (installing && !installing.failed) setUpdate(upd); }, 1200); }
  function setUpdate(m) {
    upd = m;
    var plugBusy = (m.plugins || []).some(function (p) { return p.status === "installing"; });
    if (installing && !installing.failed) {
      var plugFail = (m.plugins || []).filter(function (p) { return /^failed/.test(p.status || ""); })[0];
      if (m.state === "error") installing.failed = m.error || "unknown error";
      // (plugins only) a failure is said at once - it can come within the first 2 s (e.g. a write-protected game folder, checked
      // before downloading); the 2 s are only the wait for "done" when nothing failed
      else if (!installing.ui && !plugBusy && plugFail) installing = { at: installing.at, failed: plugFail.name + ": " + plugFail.status.replace(/^failed: /, ""), ui: false };
      else if (!installing.ui && !plugBusy && Date.now() - installing.at > 2000) installing = null;   // (plugins only: done)
      else if (installing.ui && !/^(available|downloading|installing|ready|checking)$/.test(m.state) && Date.now() - installing.at > 3000) installing = null;   // (nothing to install after all)
    }
    var anyOffer = window.MXBMenusDialog.offers(m).length > 0;
    if (m.prompt && anyOffer && !promptDone[offerKey(m)]) promptOpen = true;
    if (promptOpen && (!anyOffer || /^(downloading|installing|ready)$/.test(m.state) || plugBusy)) promptOpen = false;   // done or failed: the Interface page tells the rest
    settleLater();
    request();
  }
  // the page's area from the theme's template (element "mx_menus_area"), like the Plugins page's "mx_items_area"
  var menusArea = null;
  function areaOf() {
    var N = window.MXBMenusDialog.NAME, h = document.querySelector('.g-dlg.tpl[data-name="' + N + '" i] [item="mx_menus_area" i]');
    if (!h || h.style.getPropertyValue("--x") === "") return (window.MXBGeneric.templateRect && window.MXBGeneric.templateRect(N, "mx_menus_area")) || window.MXBMenusDialog.AREA;
    var g = function (n) { return parseFloat(h.style.getPropertyValue(n)) || 0; };
    return { x: g("--x"), y: g("--y"), w: g("--w"), h: g("--h") };
  }
  document.addEventListener("mxb-padkind", function () { if (OPEN === "menus") request(); });   // another pad kind: the "Button icons" faces
  function menusDialog() {
    var names = themes || [current];
    menusArea = areaOf();
    if (sel < 0 || sel >= names.length) sel = Math.max(0, names.indexOf(current));
    var flow = false; try { flow = getComputedStyle(document.documentElement).getPropertyValue("--own-flow").trim() === "1"; } catch (e) {}   // (themes with the fluid layout)
    var d = window.MXBMenusDialog.build({ toggleKey: window.MXBToggleKey || "F9", toggleCapture: tkCapture, toggleNote: tkNote, uiKey: window.MXBUiKey || "Ctrl+Shift+I", uiCapture: ukCapture, uiNote: ukNote, ratio: flow && window.MXBRatio ? { list: window.MXBRatio.LIST.map(function (e) { return e[1] || e[0]; }), sel: window.MXBRatio.index(),
             scales: !window.MXBRatio.scaleOffered ? null : window.MXBRatio.SCALES.map(function (v) { var mx = Math.floor(window.MXBRatio.maxScale() * 100); return v > 100 && v > mx ? v + " % (" + mx + " % fits)" : v + " %"; }), scaleSel: Math.max(0, window.MXBRatio.scaleIndex()),
             scaleNote: window.MXBRatio.scale() > 100 && window.MXBRatio.maxScale() < window.MXBRatio.scale() / 100 ? "This window has room for " + Math.floor(window.MXBRatio.maxScale() * 100) + " % at most - a wider window shape allows more" : "Size of the menu pages (above 100 % only as far as the window has room)" } : null, customize: !!(window.MXBThemeOpts && window.MXBThemeOpts.has() && names[sel] === current), themes: names, current: current, desc: desc, info: info[names[sel]] || null, sel: sel, update: upd, area: menusArea, soundRoute: window.MXBSound && window.MXBSound.route ? window.MXBSound.route() : "game",
      lang: window.MXB && window.MXB.uiLangs ? { choice: window.MXB.uiLangChoice(), list: window.MXB.uiLangs(), ui: window.MXB.uiLang() } : null,
      osk: window.MXBOsk ? { on: window.MXBOsk.enabled(), layout: window.MXBOsk.layout(), eff: window.MXBOsk.effectiveLayout(), icons: window.MXBPad ? window.MXBPad.get() : "xbox", iconMode: window.MXBPad ? window.MXBPad.mode() : "auto" } : null });
    d.onAct = menusAct;
    return d;
  }
  function loadThemes() {
    if (themes) return;
    themes = [];
    fetch("themes/index.json").then(function (r) { return r.json(); }).then(function (l) { if (!window.MXB_THEMES) setThemes(l); }).catch(function () {});
  }
  // order of the theme table: MXB-UI's own themes first, a separator row, then the game's look (original, original-html), then the rest
  var SEP = "----", FIRST = ["mxbui-original", "mxbui-dark"], GAME = ["original", "original-html"];
  function order(list) {
    var has = function (t) { return list.indexOf(t) >= 0; }, a = FIRST.filter(has), b = GAME.filter(has);
    var rest = list.filter(function (t) { return t !== SEP && FIRST.indexOf(t) < 0 && GAME.indexOf(t) < 0; }).sort(function (x, y) { return x.localeCompare(y); });
    b = b.concat(rest);
    return a.length && b.length ? a.concat([SEP], b) : a.concat(b);
  }
  function setThemes(list) {
    themes = order(list);
    themes.forEach(function (t) {
      if (t === SEP || desc[t] !== undefined) return; desc[t] = ""; info[t] = { preview: null };
      // theme.json: description, author, version, game (the game version it was made for); preview.png: 16:9 picture
      fetch("themes/" + t + "/theme.json").then(function (r) { return r.json(); }).then(function (j) {
        desc[t] = j.description || ""; Object.assign(info[t], { description: j.description, author: j.author, version: j.version, game: j.game });
        if (OPEN) request();
      }).catch(function () {});
      var img = new Image(), url = "themes/" + t + "/preview.png";
      img.onload = function () { info[t].preview = url; if (OPEN) request(); };
      img.src = url;
    });
    if (OPEN) request();
  }

  // ================================================================== the pages
  var PAGES = [
    { key: "menus", tab: "Interface", tabId: "htmlui.tab_interface", item: "mx_menus_tab", name: window.MXBMenusDialog.NAME, dialog: menusDialog,
      open: function () { loadThemes(); if (!EDITOR && window.chrome && window.chrome.webview) sendFn("update	open"); if (!EDITOR && window.chrome && window.chrome.webview) { sendFn("themes"); setTimeout(themesPoll, 0); } },   // themes copied in while the game runs show up at once   // checks again if the last check is old
      close: function () {} },
    { key: "plugins", tab: "Plugins", tabId: "htmlui.tab_plugins", item: "mx_plugins_tab", name: window.MXBPlugins.NAME, dialog: function () { return window.MXBPlugins.dialog(); },
      open: function () { window.MXBPlugins.onOpen(); }, close: function () { window.MXBPlugins.onClose(); } }
  ];
  var byKey = function (k) { return PAGES.filter(function (p) { return p.key === k; })[0]; };
  var rerender = function () {};
  function request() { rerender(); }   // re-render with new data
  function open(key) {
    if (OPEN === key) return;
    var old = byKey(OPEN); OPEN = key;
    if (old) old.close();
    var p = byKey(key); if (p) p.open();
    request();
  }

  // ---- our tabs: real items of the game's settings dialog idd_options ("100 % native")
  // They are added to the state before rendering, so the generic renderer draws them exactly like the game's tabs - same
  // layer, same dimming under a dialog above, same focus ring - and a theme's template places them like any tab
  // (<mx-tab item="mx_menus_tab"> / "mx_plugins_tab", generated by tools/own_dialogs.js after the last game tab).
  // Without a placeholder (a theme from before) they continue the game's row of tabs.
  var TABCTX = { act: function () {}, click: function () {}, label: function (it) { return it.text || ""; }, kbd: function () {}, log: function () {}, ui: function () { return ""; } };
  var TABDLG = { h: -78, name: "mxb_menus_tab", visible: 1, blocked: 0, items: [] };   // pause menu button (below)
  var optsH = 0;   // handle of the visible idd_options (UI editor: clicks on our tabs)
  function inject(st) {
    var opts = (st.dialogs || []).filter(function (d) { return d.visible && /^idd_options$/i.test(d.name); })[0];
    if (!opts) { optsH = 0; return; }
    optsH = opts.h;
    var re = null; try { re = sessionStorage.getItem("mxb-reopen"); if (re) sessionStorage.removeItem("mxb-reopen"); } catch (e) {}
    if (re && byKey(re) && !OPEN) setTimeout(function () { open(re); }, 0);   // (after this render)
    var shownKey = OPEN || inState(st);
    var game = opts.items.filter(function (i) { return i.type === T.TAB && i.rect && !/^mx_/.test(i.name); });
    var last = game.slice().sort(function (x, y) { return y.rect[1] - x.rect[1]; })[0];
    if (!last) return;
    var w = last.rect[1] - last.rect[0], h = last.rect[3] - last.rect[2], x0 = last.rect[1];
    if (x0 + PAGES.length * w > 1590 / 1600) w = (1590 / 1600 - x0) / PAGES.length;   // keep the row on the screen
    PAGES.forEach(function (p, i) {
      var it = opts.items.filter(function (q) { return q.name === p.item; })[0];
      if (!it) { it = {}; opts.items.push(it); }
      // (the tab's text in the game's language: web/lang)
      Object.assign(it, last, { name: p.item, text: window.MXB && window.MXB.t ? window.MXB.t(p.tabId, p.tab) : p.tab, textid: "",
        hidden: 0, disabled: 0, active: shownKey === p.key ? 1 : 0,
        rect: [x0 + i * w, x0 + (i + 1) * w, last.rect[2], last.rect[2] + h], own: 1 });
    });
  }
  function tagTabs() {   // classes for styling (.mx-own-tab .mx-<key>-tab) and for the click handler below
    PAGES.forEach(function (p) {
      document.querySelectorAll('#generic .g-dlg[data-name="idd_options" i] .g-item[data-item="' + p.item + '" i]').forEach(function (el) {
        el.classList.add("mx-own-tab", "mx-" + p.key + "-tab"); el.dataset.page = p.key;
      });
    });
  }

  // ---- app.js hooks
  function inState(st) {   // UI editor: the state is one of our pages
    var names = (st.dialogs || []).filter(function (d) { return d.visible; }).map(function (d) { return d.name; });
    var p = PAGES.filter(function (q) { return names.indexOf(q.name) >= 0; })[0];
    return p ? p.key : null;
  }
  // dialogs(st): own dialogs to render with the game's (only while one of our pages is open in the Settings)
  // The game remembers only its own settings tabs. Ours are remembered here (this game session): Settings left while
  // "Menus"/"Plugins" was open -> entering Settings again opens that page at once (it came back on
  // the game's last tab). And from our page to a game tab: our page stays until the game reports that tab active -
  // otherwise the game's page underneath (its previous tab) flashed up first.
  var lastOwn = null, hadOpts = false, pendingTab = null, pendingSince = 0;
  function dialogs(st) {
    if (window.MXBPlugins.isFloating()) return [window.MXBPlugins.floatDialog()];   // floating window: nothing else
    var optsDlg = (st.dialogs || []).filter(function (d) { return d.visible && /^idd_options$/i.test(d.name); })[0];
    var hasOpts = !!optsDlg;
    var ed = inState(st);
    if (!hasOpts && OPEN) { lastOwn = OPEN; open(null); }
    if (!hasOpts) pendingTab = null;
    if (hasOpts && !hadOpts && !OPEN && lastOwn && !EDITOR) open(lastOwn);   // Settings entered again: our page back
    hadOpts = hasOpts;
    if (pendingTab && OPEN) {
      var gt = optsDlg && optsDlg.items.filter(function (i) { return (i.name || "").toLowerCase() === pendingTab; })[0];
      if ((gt && gt.active) || Date.now() - pendingSince > 1500) { pendingTab = null; lastOwn = null; open(null); }
    }
    if (ed === "menus" || OPEN === "menus") loadThemes();
    var fl = (st.dialogs || []).filter(function (d) { return d.visible && d.name === window.MXBPlugins.WINDOW_NAME && d.sample; })[0];   // UI editor page of the plugin window
    if (fl) window.MXBPlugins.relayoutState(fl);
    if (ed === "menus") {   // UI editor page: the page laid out inside the theme's area, with the installed themes
      var md = (st.dialogs || []).filter(function (d) { return d.name === window.MXBMenusDialog.NAME; })[0];
      if (md) md.items = menusDialog().items;
    }
    if (ed === "plugins") window.MXBPlugins.relayoutState((st.dialogs || []).filter(function (d) { return d.name === window.MXBPlugins.NAME; })[0]);
    var p = byKey(OPEN), out = p && !ed ? [p.dialog()] : [];
    var wasShown = promptShown; promptShown = false;
    if (promptOpen && (st.page === "home/main_menu" || (promptHere && OPEN === "menus")) && !EDITOR) {   // the update question: a pop-up in the main menu (or on Settings > Interface when asked there)
      promptShown = true;
      if (!wasShown) promptSince = Date.now();
      var q = window.MXBMenusDialog.prompt(upd, updTicked); q.onAct = promptAct; out.push(q);
    }
    if (plugUpOpen && OPEN === "menus" && !EDITOR) {
      var pu = window.MXBMenusDialog.plugUp(upd);
      pu.onAct = function (item, action, value) {
        var m = /^mx_pu_(\d+)$/.exec(item || "");
        if (m && action === "pick") {   // Standard / Stable / Preview for that plugin (a plugin without Preview has the one entry only)
          var p = window.MXBMenusDialog.plugList(upd)[+m[1]];
          if (p && p.hasPreview !== false) sendFn("update\tplugchannel\t" + p.id + "\t" + ["default", "stable", "preview"][+value]);
        } else if (item === "mx_pu_close") { plugUpOpen = false; request(); }
        return true;
      };
      out.push(pu);
    } else plugUpOpen = false;
    if (creditsOpen && OPEN === "menus" && !EDITOR) {
      var c = window.MXBMenusDialog.credits();
      c.onAct = function (item) { if (item === "mx_cred_close") { creditsOpen = false; request(); } return true; };
      out.push(c);
    } else creditsOpen = false;
    return out.concat(keyCaptureDialogs(), installDialogs());   // (on every page: over everything until the reload)
  }
  // after rendering: tab states, the game's own settings page hidden while one of ours is shown
  // ---- pause menu (test_panel, riding): a button "Plugin settings" below it opens the floating window
  var pauseRoot = null, pauseEls = null, pauseHid = null;
  function updatePause(st) {
    var gen = document.getElementById("generic");
    var tp = (st.dialogs || []).filter(function (d) { return d.visible && d.name === "test_panel"; })[0];
    if (!tp || !gen || window.MXBPlugins.isFloating()) {
      if (pauseRoot) { pauseRoot.remove(); pauseEls.back.remove(); }
      pauseRoot = null; pauseEls = null;
      if (pauseHid) { pauseHid.style.visibility = ""; pauseHid = null; }   // (its own panel back)
      return;
    }
    var btns = tp.items.filter(function (i) { return i.type === T.BUTTON && !i.hidden && i.rect; });
    var panel = tp.items.filter(function (i) { return i.type === T.BITMAP && i.rect; })[0];
    if (!btns.length || !panel) return;
    var box = function (r) { return { x: r[0] * 1600, y: r[2] * 900, w: (r[1] - r[0]) * 1600, h: (r[3] - r[2]) * 900 }; };
    var pb = box(panel.rect), last = btns.slice().sort(function (a, b) { return b.rect[2] - a.rect[2]; })[0], bb = box(last.rect), look = {};
    // the theme's template places the pause menu: read panel and buttons from it
    var host = function (n) { var h = gen.querySelector('.g-dlg.tpl[data-name="test_panel" i] [item="' + n + '" i]'); if (!h || h.style.getPropertyValue("--x") === "") return null; var g = function (k) { return parseFloat(h.style.getPropertyValue(k)) || 0; }; return { x: g("--x"), y: g("--y"), w: g("--w"), h: g("--h"), el: h }; };
    var ph = host(panel.name); if (ph) pb = ph;
    var bh = host(last.name); if (bh) { bb = bh; ["sprite1", "sprite2", "sprite3"].forEach(function (a, i) { var v = bh.el.getAttribute(a); if (v) look["s" + (i + 1)] = v + ".tga"; }); }
    var R = function (x, y, w, h) { return [x / 1600, (x + w) / 1600, y / 900, (y + h) / 900]; };
    var py = pb.y + pb.h;
    // the panel grows behind the game's panel (one surface, no seam); the button looks like the others but is always enabled
    var pItem = Object.assign({}, panel, { name: "mx_pause_panel", rect: R(pb.x, pb.y, pb.w, pb.h + bb.h + 20) });
    var bItem = Object.assign({}, last, look, { name: "mx_pause_plugins", text: "Plugin settings", textid: "", disabled: 0, hidden: 0, rect: R(bb.x, py + 4, bb.w, bb.h) });
    var tpRoot = gen.querySelector('.g-dlg[data-name="test_panel" i]'), z = tpRoot ? (parseInt(tpRoot.style.zIndex, 10) || 1) : 1;
    if (!pauseRoot || pauseRoot.parentNode !== gen) {
      var mk = function (name) { var r = document.createElement("div"); r.className = "g-dlg mx-pause"; r.dataset.name = name; r.dataset.partOf = "test_panel"; gen.appendChild(r); return r; };
      pauseRoot = mk("mxb_pause_plugins"); pauseEls = { back: mk("mxb_pause_panel") };
      pauseEls.panel = G.TYPES[T.BITMAP].create(pItem, TABDLG, TABCTX); pauseEls.btn = G.TYPES[T.BUTTON].create(bItem, TABDLG, TABCTX);
      pauseEls.panel.classList.add("g-item"); pauseEls.btn.classList.add("g-item", "mx-pause-plugins"); pauseEls.btn.dataset.item = "mx_pause_plugins";
      pauseEls.back.appendChild(pauseEls.panel); pauseRoot.appendChild(pauseEls.btn);
    }
    pauseEls.back.style.zIndex = z - 1; pauseRoot.style.zIndex = z + 1;
    G.util.place(pauseEls.panel, pItem.rect); G.TYPES[T.BITMAP].update(pauseEls.panel, pItem, TABDLG, TABCTX);
    G.util.place(pauseEls.btn, bItem.rect); G.TYPES[T.BUTTON].update(pauseEls.btn, bItem, TABDLG, TABCTX);
    // the game's own panel is hidden while ours (the same, longer) lies under it: with a see-through theme panel the two lay on top of
    // each other - darker at the top, a visible step where ours goes on below
    var gp = tpRoot && tpRoot.querySelector('.g-item[data-item="' + panel.name + '" i]');
    if (gp && gp.style.visibility !== "hidden") { gp.style.visibility = "hidden"; pauseHid = gp; }
  }

  function update(st) {
    updatePause(st);
    if (window.MXBPlugins.isFloating()) {   // floating window: everything else hidden (also our tabs)
      var g = document.getElementById("generic");
      // (side menu in the menus: the menu stays visible next to it)
      // (the chat - lines at the top and the chat window - stays as well: changing the chat settings shows on the real chat)
      if (g) Array.prototype.forEach.call(g.querySelectorAll(".g-dlg"), function (d) { var n = (d.dataset.name || "").toLowerCase();
        d.style.visibility = window.MXBPlugins.isSide() || n === window.MXBPlugins.floatName() || /^idd_(multi_hud|chat_history)$/.test(n) ? "" : "hidden"; });
      document.body.classList.add("mx-floating");
      window.MXBPlugins.afterFloat();
      return;
    }
    document.body.classList.remove("mx-floating");
    var shownKey = OPEN || inState(st);
    tagTabs();
    if (OPEN === "plugins" || inState(st) === "plugins") window.MXBPlugins.afterRender();
    if ((OPEN === "menus" || inState(st) === "menus") && menusArea) {   // the template moved the area only now (first render): again
      var na = areaOf(); if (na.x !== menusArea.x || na.y !== menusArea.y || na.w !== menusArea.w || na.h !== menusArea.h) setTimeout(request, 0);
    }
    document.body.classList.toggle("mx-menus-open", !!shownKey);
    // Menus: "Button icons" shows the set's own A / B (Cross / Circle) inside the button
    var pib = (OPEN === "menus" || inState(st) === "menus") && window.MXBPad && document.querySelector('.g-dlg[data-name="' + window.MXBMenusDialog.NAME + '" i] [data-item="mx_pad_icons" i]');
    if (pib) {
      var fk = window.MXBPad.get(), fs = pib.querySelector(".mx-btn-faces");
      if (!fs) { fs = document.createElement("span"); fs.className = "mx-btn-faces"; pib.appendChild(fs); fs._k = ""; }
      if (fs._k !== fk) { fs._k = fk; fs.innerHTML = window.MXBPad.icon("a") + window.MXBPad.icon("b"); }
      // the hint under it ("A Open keyboard  Y Search  View Layout"): the game font draws no pictures - the set's own button icons
      // put in after the drawing (the plain names stay the text of the item: tooltip, other renderers)
      var nl = document.querySelector('.g-dlg[data-name="' + window.MXBMenusDialog.NAME + '" i] [data-item="mx_osk_note" i] .lbl');
      var tr = function (t) { return window.MXB && window.MXB.tr ? window.MXB.tr(t) : t; }, esc = function (t) { return String(t).replace(/[&<>"]/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]; }); };
      var nk = fk + "|" + (window.MXB && window.MXB.uiLang ? window.MXB.uiLang() : "");
      if (nl && (nl._padK !== nk || !nl.querySelector("img.pad-ic"))) {
        nl._padK = nk;
        // (drawn as a mask of the bitmap font: the HTML would be invisible - plain text in the game font's vector version instead)
        if (nl.classList.contains("bmp")) { nl.classList.remove("bmp"); nl.style.webkitMaskImage = nl.style.maskImage = ""; nl.style.width = nl.style.height = ""; nl.style.marginLeft = nl.style.marginRight = ""; }
        nl.innerHTML = [["a", "Open keyboard"], ["y", "Search"], ["view", "Layout"]].map(function (p) {
          return '<span class="mx-hint-item">' + window.MXBPad.icon(p[0]) + " " + esc(tr(p[1])) + "</span>";
        }).join("");
      }
    }
    var gen = document.getElementById("generic"); if (!gen) return;
    var keep = ["idd_home", "idd_options", window.MXBMenusDialog.PROMPT, window.MXBMenusDialog.PLUGUP, window.MXBMenusDialog.CREDITS].concat(PAGES.map(function (p) { return p.name.toLowerCase(); }));
    Array.prototype.forEach.call(gen.querySelectorAll(".g-dlg"), function (d) {
      var n = (d.dataset.name || "").toLowerCase();
      // (popups stay: "Report a problem" opened by the page's button, a notice of the plugin - the report window
      // only appeared after Done)
      d.style.visibility = shownKey && keep.indexOf(n) < 0 && !/^idd_mxbui_(report|notice|waitkey|updating|themeopts)/.test(n) ? "hidden" : "";
    });
  }
  // clicks: our tabs open their page, any game tab closes it again
  document.addEventListener("click", function (e) {
    var pb = e.target.closest && e.target.closest(".mx-pause-plugins");
    if (pb) { e.stopPropagation(); if (!EDITOR) window.MXBPlugins.openFloat(); return; }
    var t = e.target.closest && e.target.closest(".g-item.w-tab");
    if (!t) return;
    if (t.classList.contains("mx-own-tab")) {
      e.stopPropagation(); if (t.disabled) return;
      if (window.MXBSound && !t.classList.contains("active")) window.MXBSound.play("ui_tab.wav");   // like the game's tabs (mouse, LB / RB, keys)
      if (EDITOR) sendFn("click\t" + optsH + "\t" + t.dataset.item);   // UI editor test mode: go to the editor page of that dialog
      else open(t.dataset.page);
    }
    else if (OPEN && t.closest('.g-dlg[data-name="idd_options" i]')) {   // a game tab: switch when the game has it active
      pendingTab = (t.dataset.item || "").toLowerCase(); pendingSince = Date.now(); lastOwn = null;
      if (EDITOR) { pendingTab = null; open(null); }
      else { setTimeout(request, 0); setTimeout(request, 1600); }   // checked again even if the game sends nothing new
    }
  }, true);

  window.MXBMenus = {
    init: function (send, rerenderFn) { sendFn = send || sendFn; rerender = rerenderFn || rerender; window.MXBPlugins.init(sendFn, rerender); },
    dialogs: dialogs,
    promptOpen: function () { return !!promptOpen; },   // the update question is shown (welcome.js waits for it)
    inject: inject,   // app.js: before rendering - our tabs into the game's settings dialog
    update: update,
    toggleKeyMsg: tkMsg,
    uiKeyMsg: ukMsg,
    themes: function (list, cur) { window.MXB_THEMES = list; if (cur) current = cur; setThemes(list || []); },
    plugins: function (list) { window.MXBPlugins.list(list); },
    plugin: function (h, json) { window.MXBPlugins.data(h, json); },
    update_: setUpdate,
    isOpen: function () { return !!OPEN || promptShown || plugUpOpen || window.MXBPlugins.isFloating(); },   // Esc: what is on the screen
    // Esc: a prompt / the floating window close. Our page inside the Settings ("Menus" / "Plugins") is NOT closed here: false = Esc
    // goes on like on a game tab (content -> tabs, then the game leaves the Settings; the page comes back with the Settings)
    close: function () {
      if (plugUpOpen) { plugUpOpen = false; request(); }
      else if (creditsOpen) { creditsOpen = false; request(); }
      else if (promptShown) promptAct("mx_upd_plater");
      else if (window.MXBPlugins.isFloating()) window.MXBPlugins.closeFloat();
      else if (OPEN && optsH) return false;
      else if (OPEN) open(null);
      return true;
    },
    float: function (on, plugin, side) { window.MXBPlugins.float(!!on, plugin, !!side); }
  };
})();
