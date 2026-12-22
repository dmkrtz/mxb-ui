/* MXB-UI - keyboard and gamepad navigation (couch mode).
 *
 * The original UI needs a mouse. Here every control can be reached with the arrow keys or a gamepad:
 *   direction (arrows / d-pad / left stick)  -> spatial focus move (nearest control in that direction)
 *   OK (Enter, Space / A)                    -> press button, toggle check box, open dropdown, list: "double click"
 *   back (Esc, Backspace / B, View)          -> close dropdown, otherwise "Esc" to the game (back)
 *   left/right on slider, spin, dropdown     -> change the value (LT/RT: 10 steps)
 *   up/down in a list                        -> select the previous/next row
 *   tab prev/next (PageUp/PageDown / LB, RB) -> switch tabs
 *   Start                                    -> Done / Start / Continue of the page
 * Input sources: game keys (plugin message "key"), gamepad via the plugin (XInput, message "pad") and the browser
 * Gamepad API (editor/preview). Moving the mouse hides the focus ring; the next key press shows it again.
 * Look: .nav-focus on the focused control, .drop .opt.nav-opt in an open dropdown, color via --nav-ring (themes).
 * Off while the game waits for a key/button to assign (idd_wait_control) or calibrates (idd_calibration): the plugin
 * then passes every key to the game and sends no gamepad data - key bindings work exactly as before.
 */
(function () {
  "use strict";

  var fromTab = false;   // the focus was on a tab when the page changed (a tab was picked)
  var scroller = null;    // a scrolling area (plugins.js): { contains(el), scroll(dy) -> scrolled }
  var resumeNav = false;   // the navigation was on when a binding dialog switched it off (afterRender)
  var afterReload = null;   // {item, until}: the control to focus once it is there after the page reloaded (first())
  var ctx = { send: function () {} }, cur = null, navMode = false, dropEl = null, dropIdx = -1, memory = {}, lastPage = "", blocked = false, rideLock = false;
  var SEL = ".g-item.w-button, .g-item.w-tab, .g-item.w-check, .g-item.w-spin, .g-item.w-slider, .g-item.w-pull, .g-item.w-list, .g-item.w-edit, #generic [mx-act], #main-menu button[data-item], #mx-bar:not([hidden]) [mx-act]";

  // ------------------------------------------------------------------ candidates
  function visible(el) { var r = el.getBoundingClientRect(); return r.width > 2 && r.height > 2 && getComputedStyle(el).visibility !== "hidden"; }
  function usable(el) {
    if (el.disabled || el.classList.contains("off") || el.hidden || el.closest("[hidden]")) return false;
    var d = el.closest(".g-dlg"); if (d && d.classList.contains("blocked")) return false;
    if (el.classList.contains("w-list") && !(el._it && el._it.selectable && el._it.rows && el._it.rows.length)) return false;
    if (el.classList.contains("w-edit") && el.classList.contains("log")) return false;   // read-only text boxes (chat history, credits): scrolled, not focused
    return visible(el);
  }
  function candidates() {
    // only the topmost dialog layer that accepts input (modal dialogs block the ones below)
    var all = Array.prototype.filter.call(document.querySelectorAll(SEL), usable);
    var z = function (el) { var d = el.closest(".g-dlg"); return d ? +d.style.zIndex || 0 : 0; };
    var top = all.reduce(function (m, el) { return Math.max(m, z(el)); }, -1);
    var modal = all.some(function (el) { var d = el.closest(".g-dlg"); return d && z(el) === top && ((d.dataset.name && /confirm|error|popup|dialog|question/i.test(d.dataset.name)) || d.classList.contains("mx-popup") || d.classList.contains("own-modal")); });
    return modal ? all.filter(function (el) { return z(el) === top; }) : all;
  }
  function center(r) { return { x: r.left + r.width / 2, y: r.top + r.height / 2 }; }
  function key(el) { return (el.dataset.item || el.getAttribute("mx-item") || "") + "@" + ((el.closest(".g-dlg") || {}).dataset || {}).name; }

  // ------------------------------------------------------------------ focus
  // Slider edit mode: left/right on a focused slider move the focus like everywhere else; A / Enter switches the slider
  // into edit mode (ring turns green, .nav-edit), then left/right (LT/RT: big steps) change the value; A, B / Esc or
  // up/down end it. Without it a page with sliders traps horizontal navigation.
  var editEl = null;
  function setEdit(el) {
    if (editEl && editEl !== el) { editEl.classList.remove("nav-edit"); if (editEl._padHead != null) { editEl._padHead = null; if (editEl._redraw) editEl._redraw(); } }
    editEl = el;
    if (el) el.classList.add("nav-edit");
  }
  function isSlider(el) { return !!(el && el.classList.contains("w-slider")); }
  // every control with a value that left/right change: slider, arrow field (spin), dropdown with arrows - changed only
  // in edit mode (green ring), entered with A ("every input only when it is active")
  function isValue(el) { return !!el && (isSlider(el) || el.classList.contains("w-spin") || (el.classList.contains("w-pull") && !!el._hasArrows) || el.hasAttribute("mx-step")); }
  // lists (tables) the same way: A enters them (green ring), then up/down page the rows, A opens/applies the selected
  // row, B or left/right leave them - otherwise a table catches every up/down
  function isList(el) { return !!(el && el.classList.contains("w-list")); }
  // the replay's standings need no "enter the table" step: up / down choose the rider, A watches him
  function autoList(el) { return isList(el) && !!el.closest('.g-dlg[data-name="idd_replay_classification" i]'); }
  function show(el) {
    if (editEl && editEl !== el) setEdit(null);
    document.querySelectorAll(".nav-focus").forEach(function (e) { if (e !== el) e.classList.remove("nav-focus"); });
    cur = el;
    if (!el) return;
    el.classList.add("nav-focus");
    // (a popup's own buttons are not remembered: after "press a key" (assign a control) closes, the focus goes back to the control
    // that was assigned - the popup's Cancel had replaced it and the focus jumped to the top)
    if (!(el.closest && el.closest(".pop-mode"))) memory[lastPage] = key(el);
  }
  // the MXB-Mods widget of the main menu: never chosen by itself (Esc from Settings put the ring on its "Trending" tab) - only when
  // the player navigates into it
  function isWidget(el) { var d = el && el.closest && el.closest(".g-dlg"); return !!(d && /^idd_mxbui_mods/i.test(d.dataset.name || "")) || !!(el && el.closest && el.closest("#mx-bar")); }   // (also MXB-UI's settings bar, music.js)
  function first(list) {
    var own = list.filter(function (el) { return !isWidget(el); });
    if (own.length) list = own;
    // remembered control of this page, otherwise the game's hint (guide), otherwise top left
    var m = memory[lastPage], g = window.MXB_GUIDE && window.MXB_GUIDE.toLowerCase();
    // the update question: "Later" first - installing always needs a deliberate choice
    var later = list.filter(function (el) { return /^mx_upd_plater$/i.test(el.dataset.item || ""); })[0];
    if (later) return later;
    var tabs = list.filter(function (el) { return el.classList.contains("w-tab"); });
    var tabOpen = tabs.some(function (t) { return t.classList.contains("active"); });
    // the server browser: always the server list first (also after LB / RB or a tab) - picking a server is what the page is for
    var sessions = list.filter(function (el) { return /^id_sessionlist$/i.test(el.dataset.item || ""); })[0];
    if (sessions) { fromTab = false; return sessions; }
    if (fromTab && tabOpen) { fromTab = false; return activeTab(tabs); }   // a tab was picked: the focus stays on it
    fromTab = false;
    var hit = m && list.filter(function (el) { return key(el) === m; })[0];
    if (hit) return hit;
    // the control that had the focus before the page reloaded itself (a theme picked with the controller in the welcome dialog -
    // after the reload the ring was not on the theme dropdown any more); MXBNav.afterReload, kept for 15 s
    if (afterReload && Date.now() < afterReload.until) {
      hit = list.filter(function (el) { return (el.dataset.item || "").toLowerCase() === afterReload.item; })[0];
      if (hit) { afterReload = null; return hit; }
    } else afterReload = null;
    // the server browser (Local / World): straight on the server list - picking a server is what the page is for
    // (the tab bar had the focus first)
    hit = list.filter(function (el) { return /^id_sessionlist$/i.test(el.dataset.item || ""); })[0];
    if (hit) return hit;
    // a page with tabs (Settings ...): the tab that is open - not the first one at the top (entering
    // Settings on "Simulation" or picking "Graphics" put the focus on "Input")
    if (tabOpen) return activeTab(tabs);
    hit = g && list.filter(function (el) { return (el.dataset.item || "").toLowerCase() === g; })[0];
    if (hit) return hit;
    return list.slice().sort(function (a, b) { var ra = a.getBoundingClientRect(), rb = b.getBoundingClientRect(); return (ra.top - rb.top) || (ra.left - rb.left); })[0] || null;
  }
  function ensure() {
    var list = candidates();
    if (!list.length) { show(null); return null; }
    if (!cur || list.indexOf(cur) < 0) show(first(list));
    return cur;
  }
  // nearest control in direction dx/dy: distance along the direction + 2x the sideways offset, overlap preferred
  // the tabs as a row (the server browser's Local / World / Favorites / History at the bottom) instead of a column (Settings): then they
  // are ordinary controls of the page - up / down leave the row and reach it, left / right walk along it, B does not stop there
  function tabRow(tabs) {
    if (tabs.length < 2) return false;
    var r = tabs.map(function (t) { return t.getBoundingClientRect(); }), h = Math.max.apply(null, r.map(function (x) { return x.height; })) || 1;
    var top = r[0].top;
    return r.every(function (x) { return Math.abs(x.top - top) < h / 2; }) && (Math.max.apply(null, r.map(function (x) { return x.left; })) - Math.min.apply(null, r.map(function (x) { return x.left; }))) > h;
  }
  function move(dx, dy) {
    var list = candidates(); if (!list.length) return;
    if (!cur || list.indexOf(cur) < 0) { show(first(list)); return; }
    // two zones: the tab column and the page content. In the content the arrows only reach content - "left" goes to the
    // active tab when nothing else is there; in the tabs up/down stay in the column and "right" goes back into the content.
    var isTab = function (el) { return el.classList.contains("w-tab"); }, inTabs = isTab(cur);
    var tabs = list.filter(isTab), content = list.filter(function (el) { return !isTab(el); });
    var target;
    if (tabRow(tabs) && !(scroller && scroller.contains(cur))) {
      target = inTabs && dx ? nearest(tabs, dx, 0) : nearest(list, dx, dy);   // (a row of tabs: plain neighbours)
      if (inTabs && dy < 0) { var sl0 = content.filter(function (el) { return /^id_sessionlist$/i.test(el.dataset.item || ""); })[0]; if (sl0) target = sl0; }   // (server browser: up = the server list)
    } else if (inTabs) {
      if (dx > 0 && content.length) {   // into the content: where we left it, else the nearest control
        var m = memory[lastPage + "#content"];
        target = (m && content.filter(function (el) { return key(el) === m; })[0]) || nearest(content, dx, dy) || first(content);
      } else target = nearest(dy ? tabs : list, dx, dy);
    } else if (dy && scroller && scroller.contains(cur)) {
      // a scrolling area (plugin settings rows): up/down stay inside and scroll it; only at its top/bottom the focus
      // leaves it ("up" jumped to the plugin choice although more rows were above)
      var inside = function () { return candidates().filter(function (el) { return scroller.contains(el); }); };
      target = nearest(inside(), 0, dy);
      for (var tries = 0; !target && tries < 8 && scroller.scroll(dy); tries++) {
        var k = key(cur), again = inside().filter(function (el) { return key(el) === k; })[0];
        if (!again) { var all = inside(); target = dy > 0 ? all[all.length - 1] : all[0]; break; }
        cur = again;
        target = nearest(inside(), 0, dy);
      }
      if (!target) target = nearest(candidates().filter(function (el) { return !isTab(el); }), 0, dy);   // top/bottom: leave
    } else if (dx && scroller && scroller.contains(cur)) {
      // inside the scrolling area left/right stay inside as long as there is something in that direction
      target = nearest(content.filter(function (el) { return scroller.contains(el); }), dx, 0) || nearest(content, dx, 0);
      if (!target && dx < 0 && tabs.length) target = activeTab(tabs);
    } else {
      target = nearest(content, dx, dy);
      if (scroller && target) {
        var ar = scroller.rect && scroller.rect(), inArea = content.filter(function (el) { return scroller.contains(el); });
        var cr = cur.getBoundingClientRect(), tr = target.getBoundingClientRect();
        if (dy && ar && inArea.length && !scroller.contains(target)) {
          // the scrolling area lies between here and the target (e.g. "Profile" at the top right, "Done" at the bottom):
          // go into the area first
          var between = dy > 0 ? (ar.top >= cr.bottom - 2 && ar.bottom <= tr.top + 2) : (ar.bottom <= cr.top + 2 && ar.top >= tr.bottom - 2);
          if (between) target = nearest(inArea, 0, dy) || target;
        }
        if (dx && scroller.contains(target) && Math.min(cr.bottom, tr.bottom) - Math.max(cr.top, tr.top) <= 4) {
          // sideways from outside: never slip diagonally into the area (e.g. footer button -> right = "Done")
          target = nearest(content.filter(function (el) { return !scroller.contains(el); }), dx, 0);
        }
      }
      if (!target && dx < 0 && tabs.length) target = activeTab(tabs);   // nothing further left: the tab column
    }
    if (target) { show(target); if (window.MXBSound) window.MXBSound.hover(target); }   // like the mouse over a button
    if (cur && !isTab(cur)) memory[lastPage + "#content"] = key(cur);
  }
  function activeTab(tabs) {
    return tabs.filter(function (t) { return t.classList.contains("active") && t.classList.contains("mx-own-tab"); })[0] || tabs.filter(function (t) { return t.classList.contains("active"); })[0] || tabs[0];
  }
  function nearest(list, dx, dy) {
    var a = cur.getBoundingClientRect(), ca = center(a), best = null;
    list.forEach(function (el) {
      if (el === cur) return;
      var b = el.getBoundingClientRect(), cb = center(b);
      var along = dx ? (cb.x - ca.x) * dx : (cb.y - ca.y) * dy;
      if (along <= 2) return;
      // the near edge must lie beyond the middle of the current control in that direction: a tall table that starts
      // above "Classic interface" and only reaches far down is not "below" it
      var beyond = dx ? (dx > 0 ? b.left >= ca.x : b.right <= ca.x) : (dy > 0 ? b.top >= ca.y : b.bottom <= ca.y);
      if (!beyond) return;
      // edge distance in the direction (so long neighbours count from their near edge)
      var gap = dx ? (dx > 0 ? b.left - a.right : a.left - b.right) : (dy > 0 ? b.top - a.bottom : a.top - b.bottom);
      // sideways: distance between the edges (0 when they overlap) - a control right below but a bit to the left
      // still beats one far below that happens to overlap
      var sideGap = dx ? Math.max(0, Math.max(a.top, b.top) - Math.min(a.bottom, b.bottom)) : Math.max(0, Math.max(a.left, b.left) - Math.min(a.right, b.right));
      if (sideGap > Math.max(0, gap) * 4 + 200) return;   // far off to the side: not "in this direction"
      // same column (up/down) or same row (left/right) first: up/down stay in the column, changing columns is left/right
      // (from the theme table "down" went to "Check now" in the right column instead of "Apply")
      var overlap = dx ? Math.min(a.bottom, b.bottom) - Math.max(a.top, b.top) : Math.min(a.right, b.right) - Math.max(a.left, b.left);
      var inLine = overlap > 4;
      var score = Math.max(0, gap) + sideGap;
      if (!best || (inLine && !best.inLine) || (inLine === best.inLine && score < best.s)) best = { s: score, el: el, inLine: inLine };
    });
    return best && best.el;
  }
  // Settings (the game's own page, from the main menu or the pause menu): its "Back" button is the Cancel - Esc / B / Options act exactly like it, once
  // (the game itself took Esc / Options as "Done": the whole dialog closed and saved - also while a pop-up was open)
  function settingsCancel() {
    var d = document.querySelector('#generic .g-dlg[data-name="idd_options"]');
    if (!d || !(d.offsetParent || getComputedStyle(d).position === "fixed")) return null;
    var b = Array.prototype.filter.call(d.querySelectorAll(".g-item.w-button"), function (e) { return (e.dataset.item || "").toLowerCase() === "id_back" && e.offsetParent && !e.disabled && !e.classList.contains("disabled"); })[0];
    return b || null;
  }
  // B: from the content to the page's tabs (the active one) - from the tabs it leaves the menu (Esc to the game)
  function toTabs() {
    if (!cur || cur.classList.contains("w-tab")) return false;
    var tabs = candidates().filter(function (el) { return el.classList.contains("w-tab"); });
    if (!tabs.length || tabRow(tabs)) return false;   // (a row of tabs: B goes back at once)
    memory[lastPage + "#content"] = key(cur);
    show(activeTab(tabs)); return true;
  }
  function stepTab(d) {
    var tabs = Array.prototype.filter.call(document.querySelectorAll(".g-item.w-tab"), usable);
    if (!tabs.length) return;
    tabs.sort(function (a, b) { var ra = a.getBoundingClientRect(), rb = b.getBoundingClientRect(); return (ra.left - rb.left) || (ra.top - rb.top); });
    // our own tabs (Menus, Plugins) first: while one is open, the game's tab underneath stays "active" as well
    var i = tabs.findIndex(function (t) { return t.classList.contains("active") && t.classList.contains("mx-own-tab"); });
    if (i < 0) i = tabs.findIndex(function (t) { return t.classList.contains("active"); });
    var n = tabs[(Math.max(0, i) + d + tabs.length) % tabs.length];
    if (!n) return;
    n.click();
    // the focus goes along (our own pages Menus/Plugins do not change the game's page, so nothing else would move it)
    if (navMode) show(n);
    // (the server browser: back to the server list of the new tab once it is drawn)
    setTimeout(function () { var sl = candidates().filter(function (el) { return /^id_sessionlist$/i.test(el.dataset.item || ""); })[0]; if (sl) show(sl); }, 120);
  }

  // ------------------------------------------------------------------ actions on the focused control
  function act(el, action, value) { if (el._ctx) el._ctx.act(el._dlg, el._name, action, value); }
  // the arrow button that left/right stand for shows "pressed" for a moment, like a click on it
  function pressArrow(el, d) {
    var b = d > 0 ? el._b2 : el._b1; if (!b || b.style.display === "none") return;
    b.classList.add("pressed"); clearTimeout(b._pressT);
    b._pressT = setTimeout(function () { b.classList.remove("pressed"); }, 140);
  }
  function change(el, d) {   // left/right on value controls; returns false when the control has no value
    if (el.hasAttribute("mx-step") && el._step) { el._step(d); return true; }   // (own HTML value controls: the settings bar's volume)
    var it = el._it;
    if (el.classList.contains("w-slider") && it) {
      var v = Math.max(0, Math.min(it.count, Math.round(it.value || 0) + d));
      if (v !== Math.round(it.value || 0)) { act(el, "set", v); pressArrow(el, d); } return true;
    }
    if (el.classList.contains("w-spin")) { for (var i = 0; i < Math.abs(d); i++) act(el, d > 0 ? "inc" : "dec"); pressArrow(el, d); return true; }
    // dropdown: left/right page the value only when it has arrow buttons (like the game); a plain dropdown (only the
    // ▼ button) changes only through its list (A / Enter / click) - left/right move on
    if (el.classList.contains("w-pull") && el._hasArrows && it && it.entries && it.entries.length) { act(el, "step", d > 0 ? 1 : -1); pressArrow(el, d); return true; }
    return false;
  }
  function padHead(el, col) { el._padHead = col; if (el._redraw) el._redraw(); }
  function listStep(el, d) {
    var it = el._it; if (!it || !it.rows || !it.rows.length) return false;
    var k = it.rows.findIndex(function (r) { return r.i === it.sel; });
    var n = Math.max(0, Math.min(it.rows.length - 1, (k < 0 ? (d > 0 ? -1 : it.rows.length) : k) + d));
    // rows that cannot be chosen (group headings like "PROFILE" on the Plugins page: row.skip) are stepped over -
    // choosing one jumped back to the first page of its group, so "up" got stuck at it
    while (it.rows[n] && it.rows[n].skip && n + d >= 0 && n + d < it.rows.length) n += d;
    if (it.rows[n] && it.rows[n].skip) n = k;
    if (n === k) return false;   // at the end: leave the list
    act(el, "select", it.rows[n].i); return true;
  }
  function ok(el, src) {
    if (el.classList.contains("w-pull")) {
      window.MXBGeneric.openByPad = src === "pad";   // the list opens without the search field (see widgets.js)
      try { el.click(); } finally { window.MXBGeneric.openByPad = false; }
      var op = window.MXBGeneric.openPull(); if (op) op.mark(0); return;
    }
    // text field with the gamepad: the on-screen keyboard (with a real keyboard: the field gets the focus as before)
    if (el.classList.contains("w-edit") && src === "pad" && window.MXBOsk && window.MXBOsk.enabled()) {
      var fi = el.querySelector("input, textarea");
      if (fi && !fi.readOnly && !fi.disabled) {
        fi.focus();
        window.MXBOsk.open({ input: fi, title: "", onClose: function (ok) {
          // (Done on a password field: like Enter - the password is taken and the join starts, app.js)
          if (ok && /^id_password$/i.test(el.dataset.item || "")) fi.dispatchEvent(new KeyboardEvent("keydown", { key: "Enter", bubbles: true }));
          fi.blur(); } });
        return;
      }
    }
    if (el.classList.contains("w-list")) { var it = el._it; if (it && it.sel !== undefined && it.sel >= 0) act(el, "dbl", it.sel); return; }
    if (el.classList.contains("w-edit")) { var inp = el.querySelector("input, textarea"); if (inp) inp.focus(); return; }
    if (el.classList.contains("w-spin")) { change(el, 1); return; }
    if (el.classList.contains("w-slider")) return;
    el.click();
  }
  function opts() { return dropEl ? Array.prototype.slice.call(dropEl._drop.querySelectorAll(".opt")) : []; }
  function markOpt() {
    var o = opts(); o.forEach(function (e) { e.classList.remove("nav-opt"); });
    if (!o.length) return;
    dropIdx = Math.max(0, Math.min(o.length - 1, dropIdx));
    var target = o.filter(function (e) { return +e.dataset.i === dropIdx; })[0] || o[dropIdx];
    target.classList.add("nav-opt"); if (target.scrollIntoView) target.scrollIntoView({ block: "nearest" });
  }
  function start() {   // Start button: the page's main action
    var names = ["id_done", "id_start", "id_continue", "id_ok", "id_yes", "id_totrack", "id_join"];   // (pit: To Track; server browser: Join)
    // the exit questions: only A answers Yes (Start pressed by mistake must not quit the game / the race)
    var md = window.MXBPad && window.MXBPad.modal && window.MXBPad.modal();
    if (md && /^(exit_confirm|idd_raceexit)$/i.test(md.dlg.dataset.name || "")) return;
    var list = candidates();
    for (var i = 0; i < names.length; i++) {
      var b = list.filter(function (el) { return (el.dataset.item || "").toLowerCase() === names[i]; })[0];
      if (b) { b.click(); return; }
    }
  }

  // ------------------------------------------------------------------ input
  // name: up down left right ok back tabprev tabnext start bigleft bigright
  var userActAt = 0, repeatNow = false;   // repeatNow: the call comes from holding the button (not a new press)
  function input(name, src) {
    // every navigation step is activity: the plugin's idle showcase waits (it only knew the mouse and new pad presses)
    if (Date.now() - userActAt > 500) { userActAt = Date.now(); ctx.send("useract"); }
    // Esc only goes back / closes: it switches the prompts neither on nor off (key prompts show once the keyboard NAVIGATES)
    var escOnly = src !== "pad" && name === "back";
    if (src !== "pad" && padActive && !escOnly) { padActive = false; prompts(); }   // keyboard: no controller prompts
    if (src !== "pad" && !escOnly) { if (window.MXBPad) window.MXBPad.input("kbd"); if (!kbdActive) { kbdActive = true; prompts(); } }   // keyboard: key prompts
    if (document.body.classList.contains("mx-editor")) return false;   // UI editor, design mode: keys belong to the editor
    if (blocked) return false;   // the game is waiting for a key/button to assign
    if (rideLock) return false;   // on the track (chat, chat history, messages): no navigation at all - every key stays with the chat / the game
    if (window.MXBOsk && window.MXBOsk.isOpen()) return window.MXBOsk.input(name);   // on-screen keyboard open: everything goes there
    if (document.body.classList.contains("passive")) return false;   // riding etc.: no controls, everything stays with the game
    var ae = document.activeElement;
    if (src !== "pad" && ae && ae.classList && ae.classList.contains("inline-search")) return false;   // dropdown search field: its own keys
    // the search field of an open dropdown (opened with the mouse): the pad still pages the list / Y opens the keyboard
    var padInSearch = src === "pad" && ae && ae.classList && ae.classList.contains("inline-search");
    if (ae && /INPUT|TEXTAREA/.test(ae.tagName) && name !== "back" && name !== "ok" && !padInSearch) return false;   // typing in a field
    if (padInSearch && name !== "back" && name !== "ok") ae.blur();
    if (ae && /INPUT|TEXTAREA/.test(ae.tagName)) { ae.blur(); if (name === "back") return true; }
    var wasVisible = navMode && cur && cur.classList.contains("nav-focus");
    // a new window above (pop-up, question): the first press only shows where the focus is in it - a press meant for the
    // menu behind must not trigger anything in a window that just appeared
    if (wasVisible && candidates().indexOf(cur) < 0) wasVisible = false;
    navMode = true; document.body.classList.add("nav-mode");
    var pl = window.MXBGeneric.openPull();   // open dropdown list (opened by mouse, keyboard or gamepad)
    if (pl) {
      var oskOk = src === "pad" && window.MXBOsk && window.MXBOsk.enabled();
      if (name === "up" && oskOk && pl.atTop()) name = "y";   // up past the first entry: search
      if (name === "up" || name === "down") pl.mark(name === "down" ? 1 : -1);
      else if (name === "bigleft" || name === "bigright") pl.mark(name === "bigright" ? 10 : -10);
      else if (name === "ok") pl.pick();
      else if (name === "back") pl.close();
      else if (name === "y" && oskOk) {   // Y: search the list with the on-screen keyboard
        var si = pl.search();
        // B closes only the keyboard: the typed filter stays and the pad pages through the filtered list again
        // (B also closed the dropdown); Done/Start picks the marked entry as before
        if (si) window.MXBOsk.open({ input: si, title: "Search", keepOnBack: true, onClose: function (ok) { if (!ok) si.blur(); } });
      }
      return true;
    }
    // the replay: the buttons that matter while watching are direct (replaypad.js: rider, play / pause, rewind / forward, camera)
    if (src === "pad" && window.MXBReplayPad && !(editEl && (name === "bigleft" || name === "bigright")) && window.MXBReplayPad.input(name, repeatNow)) return true;
    if (editEl && (editEl !== cur || !editEl.isConnected)) setEdit(null);   // focus went elsewhere / slider gone
    if (editEl && (name === "back" || (name === "ok" && isValue(editEl) && !editEl.classList.contains("w-pull")))) { setEdit(null); return true; }   // leave edit mode
    if (editEl && isValue(editEl) && (name === "up" || name === "down")) setEdit(null);   // value control: and move on
    // list: left/right move on - unless it has sortable column headers (then they choose a header, see "left" / "right" below)
    if (editEl && isList(editEl) && (name === "left" || name === "right") && !(editEl._it && editEl._it.sortbar && editEl._it.cols && editEl._it.cols.length)) setEdit(null);
    // back: from the content to the tabs; otherwise straight to the game (no focus ring shown first - it would flash on Back)
    // back on one of OUR popups on top (report, update ...): its negative button (Cancel / Close) - the game knows nothing of them, so
    // the Esc must not go to the game (Esc did not close "Report a problem" / "What is sent")
    if (name === "back") {
      var om = window.MXBPad && window.MXBPad.modal && window.MXBPad.modal();
      if (om && om.neg && /^idd_mxbui_/i.test(om.dlg.dataset.name || "")) { om.neg.click(); return true; }
      // one of our dialogs without a Cancel / Close (welcome: only "Let's ride" on Start): B / Esc do nothing - they must not reach the
      // game (in the main menu its Esc opens "Exit?")
      if (om && !om.neg && /^idd_mxbui_/i.test(om.dlg.dataset.name || "")) return true;
      // the plugin window (F8 / Scene button: idd_mxbui_window) is open: B / Esc closes it like its "Close" (only the
      // Scene button or Close did) - a dropdown / slider in it was already handled above (editEl / dropEl)
      if (window.MXBPlugins && window.MXBPlugins.isFloating()) { window.MXBPlugins.closeFloat(); return true; }
    }
    if (name === "back" || name === "start") {
      // a pop-up (question / dialog) on top: Esc / B / Options = its negative button, nothing else is touched (the exit questions: only B / Esc)
      var mp = window.MXBPad && window.MXBPad.modal && window.MXBPad.modal();
      if (mp && !mp.wait && mp.neg && (name === "back" || !/^(exit_confirm|idd_raceexit)$/i.test(mp.dlg.dataset.name || ""))) { mp.neg.click(); return true; }
      if (!mp && name === "back") { var sc = settingsCancel(); if (sc) { sc.click(); return true; } }
    }
    if (name === "back") { if (!(wasVisible && toTabs())) ctx.send("esc"); return true; }
    // back from the mouse: the control clicked last is where the keyboard/pad continues - a direction moves on from
    // there at once (e.g. clicked the tab "Simulation", then right = into its settings), A only shows the ring
    if (!wasVisible && mouseEl && mouseEl.isConnected && usable(mouseEl) && candidates().indexOf(mouseEl) >= 0) {
      var from = mouseEl; mouseEl = null;
      show(from);
      if (name === "up" || name === "down" || name === "left" || name === "right") wasVisible = true;
    }
    mouseEl = null;
    // a dialog on top (modal): B / Esc = its negative button (No / Cancel / Close), A / Enter = its positive one (Yes / OK) - unless the
    // ring is on one of its buttons (then A presses that one) or a field is being edited
    var md = window.MXBPad && window.MXBPad.modal && window.MXBPad.modal();
    if (md && !md.wait && (name === "back" || name === "ok") && !editEl) {
      var ae = document.activeElement, typingNow = ae && /^(INPUT|TEXTAREA)$/.test(ae.tagName) && md.dlg.contains(ae);
      if (name === "back" && md.neg) { md.neg.click(); return true; }
      if (name === "ok" && !typingNow && md.pos && !(wasVisible && cur && md.dlg.contains(cur) && cur.classList.contains("w-button"))) { md.pos.click(); return true; }
    }
    var el = ensure();
    if (!el) return name === "back" ? (ctx.send("esc"), true) : false;
    if (!wasVisible && name !== "back" && name !== "tabprev" && name !== "tabnext" && name !== "start" && name !== "y") { show(el); return true; }   // first press: only show where we are
    switch (name) {
      case "up": case "down":
        if (isList(el) && editEl === el && el._padHead != null) { padHead(el, null); break; }   // from the column headers back to the rows
        if (isList(el) && editEl === el) { listStep(el, name === "down" ? 1 : -1); break; }   // in the table: rows
        if (autoList(el) && listStep(el, name === "down" ? 1 : -1)) break;   // the replay's standings: the rows at once (past the ends: on)
        move(0, name === "down" ? 1 : -1); break;
      case "left": case "right":
        // a table with sortable columns (server browser ...), in edit mode: left / right choose a column header, A sorts by it
        // (the headers could not be reached with the pad)
        if (isList(el) && editEl === el && el._it && el._it.sortbar && el._it.cols && el._it.cols.length) {
          var nc = el._it.cols.length, hc = el._padHead == null ? (name === "right" ? 0 : nc - 1) : Math.max(0, Math.min(nc - 1, el._padHead + (name === "right" ? 1 : -1)));
          padHead(el, hc); break;
        }
        // a value control (slider, arrow field, dropdown with arrows) changes only in edit mode - also in one column (Bike
        // Selection): first A (green ring), then left/right
        if ((!isValue(el) || editEl === el) && change(el, name === "right" ? 1 : -1)) break;
        move(name === "right" ? 1 : -1, 0); break;
      case "bigleft": case "bigright": if (!isValue(el) || editEl === el) change(el, name === "bigright" ? 10 : -10); break;
      case "ok":
        if (autoList(el)) { var li = el._it; if (li && li.rows && li.rows.length) { var cr = li.rows.filter(function (r) { return r.i === li.sel; })[0] || li.rows[0]; act(el, "select", cr.i); } break; }   // watch that rider
        if (isList(el) && editEl === el && el._padHead != null) { el._sortByUser = Date.now(); act(el, "sort", el._padHead); break; }   // sort by the chosen column
        if (el.classList.contains("w-pull") && editEl === el) { setEdit(null); ok(el, src); break; }   // dropdown with arrows: A again opens the list
        if (isValue(el) || (isList(el) && editEl !== el)) setEdit(el); else ok(el, src);
        break;
      case "back": ctx.send("esc"); break;
      case "x": {   // X / Square: "Info" of the selected server (server browser; the game enables it only with a server chosen)
        if (repeatNow) break;
        var info = candidates().filter(function (e) { return /^id_serverinfo$/i.test(e.dataset.item || ""); })[0];
        if (info) info.click();
        break;
      }
      case "y": {   // Y / Triangle: the server browser's name filter - straight into typing (on-screen keyboard)
        var nf = candidates().filter(function (e) { return /^id_filter$/i.test(e.dataset.item || ""); })[0];
        if (nf) { show(nf); setEdit(null); ok(nf, src); }
        break;
      }
      case "tabprev": stepTab(-1); break;
      case "tabnext": stepTab(1); break;
      case "start": start(); break;
    }
    return true;
  }
  // the control clicked last with the mouse (see input: the keyboard/pad continues there)
  var mouseEl = null;
  document.addEventListener("mousedown", function (e) {
    var el = e.target && e.target.closest && e.target.closest(SEL);
    if (!el) return;
    mouseEl = el;
    if (!el.classList.contains("w-tab")) memory[lastPage + "#content"] = key(el);
  }, true);
  // mouse use hides the ring (the game's own hover takes over again)
  document.addEventListener("mousemove", function (e) {
    // the pointer waits for a real movement (app.js: body.mx-cursor-idle until the mouse moved): the event the layer sends when it comes
    // on (pause menu opened with Options - the "movement" from the old position) is not mouse use - the controller ring and the button
    // prompts stayed hidden
    if (document.body.classList.contains("mx-cursor-idle")) return;
    if ((padActive || kbdActive) && (Math.abs(e.movementX) + Math.abs(e.movementY)) >= 2) { padActive = kbdActive = false; prompts(); if (window.MXBPad) window.MXBPad.input("mouse"); }
    if (!navMode || (Math.abs(e.movementX) + Math.abs(e.movementY)) < 2) return;
    navMode = false; document.body.classList.remove("nav-mode");
    document.querySelectorAll(".nav-focus").forEach(function (x) { x.classList.remove("nav-focus"); });
  });

  // ------------------------------------------------------------------ gamepad (bits as sent by the plugin, XInput layout)
  var PAD = { up: 0x1, down: 0x2, left: 0x4, right: 0x8, start: 0x10, view: 0x20, lb: 0x100, rb: 0x200, a: 0x1000, b: 0x2000, x: 0x4000, y: 0x8000,
              sup: 0x10000, sdown: 0x20000, sleft: 0x40000, sright: 0x80000, lt: 0x100000, rt: 0x200000,
              rsup: 0x400000, rsdown: 0x800000, rsleft: 0x1000000, rsright: 0x2000000 };
  // right stick: scrolls (held: again and again) - an open dropdown list, the plugin rows, a focused table
  var rsTimer = null, aOnRelease = false;
  function rsScroll(dy) {
    if (blocked || (window.MXBOsk && window.MXBOsk.isOpen())) return;
    var pl = window.MXBGeneric.openPull();
    if (pl) { pl.mark(dy); return; }
    if (scroller && scroller.rect && scroller.rect()) {
      if (scroller.scroll(dy) && cur && !cur.isConnected) cur = null;   // the focused row scrolled away: start again where it is
      return;
    }
    if (cur && isList(cur) && cur.isConnected) {   // a table: move its view like the mouse wheel (selection stays)
      var r = cur.getBoundingClientRect();
      cur.dispatchEvent(new WheelEvent("wheel", { deltaY: dy * 40, clientX: r.left + r.width / 2, clientY: r.top + r.height / 2, bubbles: true, cancelable: true }));
      // ... and the chosen row goes along: when it left the view, the nearest visible row is chosen - D-pad down goes on from there
      var it = cur._it, L = cur._L;
      if (it && L && it.rows && it.rows.length && L.vis) {
        var top = cur._top || 0, k = it.rows.findIndex(function (x) { return x.i === it.sel; });
        if (k < top || k > top + L.vis - 1) {
          var n = dy > 0 ? top : Math.min(it.rows.length - 1, top + L.vis - 1);
          while (it.rows[n] && it.rows[n].skip && n >= top && n <= top + L.vis - 1) n += dy > 0 ? 1 : -1;
          if (it.rows[n] && !it.rows[n].skip) act(cur, "select", it.rows[n].i);
        }
      }
    }
    else {   // otherwise a read-only text box of the page that scrolls (Menus: the credits)
      var lg = Array.prototype.filter.call(document.querySelectorAll("#generic .w-edit.log:not(.bc-chatlog) .log-lines"), function (e) { return e.scrollHeight > e.clientHeight + 2 && visible(e); })[0];
      if (lg) lg.scrollTop += dy * 30;
    }
  }
  function rsHold(bits) {
    var dy = bits & PAD.rsdown ? 1 : bits & PAD.rsup ? -1 : 0;
    if (!dy) { clearInterval(rsTimer); rsTimer = null; rsHold.dy = 0; return; }
    if (rsTimer && rsHold.dy === dy) return;
    clearInterval(rsTimer); rsHold.dy = dy; rsScroll(dy);
    // like the D-pad repeat (pad()): only while the plugin confirms the stick is still pushed (heartbeat) - a stalled game or a lost
    // release message must not turn into endless scrolling
    rsTimer = setInterval(function () { if (!lastPluginPad || Date.now() - lastPluginPad < 250) rsScroll(rsHold.dy); }, 90);
  }
  // controller prompts (padicons.js) while the gamepad is the input in use; the mouse or the keyboard hides them again
  var padActive = false, kbdActive = false;   // controller / keyboard navigation in use: its prompts on the buttons (Xbox / PS / keys)
  function prompts() {
    // (blocked = the game waits for a key: no navigation, but the prompt "Esc / Xbox / PS button = cancel" on its Cancel)
    var waitPrompt = blocked && window.MXBPad && window.MXBPad.modal && (window.MXBPad.modal() || {}).wait;
    var ok = !rideLock && (!blocked || waitPrompt) && !document.body.classList.contains("mx-editor") && !document.body.classList.contains("passive");
    if (window.MXBPad && window.MXBPad.prompts) window.MXBPad.prompts(ok && (padActive ? "pad" : kbdActive ? "kbd" : false));
  }
  document.addEventListener("mxb-padkind", function () { if (padActive) prompts(); });
  var padBits = 0, repeat = null, lastPluginPad = 0, padUsed = false, guideHint = null, inputPage = false, bumpDown = 0, bumpSince = {};
  var MAP = [[PAD.up | PAD.sup, "up", true], [PAD.down | PAD.sdown, "down", true], [PAD.left | PAD.sleft, "left", true], [PAD.right | PAD.sright, "right", true],
             [PAD.a, "ok"], [PAD.b, "back"], [PAD.lb, "tabprev"], [PAD.rb, "tabnext"], [PAD.start, "start"], [PAD.lt, "bigleft", true], [PAD.rt, "bigright", true],
             [PAD.x, "x", true], [PAD.y, "y"]];
  var viewWas = false;   // View/Select: switches the on-screen keyboard's layout while it is open
  // Safety net: the plugin sends a heartbeat every ~80 ms while anything is held. If none arrives for STALE_MS although the page thinks
  // a button / the stick is still down, the release message was lost (or the layer was hidden meanwhile): everything is let go, the
  // repeat and the stick scrolling stop. Bits that are still reported as held afterwards are ignored until they are released
  // really (staleMask) - a late heartbeat must not count as a new press.
  var STALE_MS = 1200, rawHeld = 0, staleMask = 0;
  function releaseStale() {
    if (!(rawHeld || padBits || rsTimer) || !lastPluginPad || Date.now() - lastPluginPad < STALE_MS) return false;
    staleMask = rawHeld | padBits; rawHeld = padBits = bumpDown = 0; aOnRelease = false;
    clearTimeout(repeat); repeat = null; rsHold(0);
    return true;
  }
  setInterval(releaseStale, 250);
  function pad(bits, fromPlugin) {
    staleMask &= bits; bits &= ~staleMask; rawHeld = bits;
    if (blocked) { bumpDown = 0; aOnRelease = false; }   // "assign a control": nothing of it counts afterwards (LB / RB switched the tab, A opened the dialog again)
    var view = !!(bits & PAD.view);
    if (view && !viewWas && !blocked && window.MXBOsk && window.MXBOsk.isOpen()) window.MXBOsk.input("view");   // keyboard layout
    viewWas = view;
    if (bits && window.MXBPad) window.MXBPad.input("pad");
    var qc = window.MXBQuickChat;   // quick chat open (and not typing with the on-screen keyboard): it takes the pad
    if (qc && qc.isOpen() && !(window.MXBOsk && window.MXBOsk.isOpen())) { padBits = bits; clearTimeout(repeat); repeat = null; rsHold(0); qc.pad(bits); return; }
    var pv = window.MXBPlayers;   // player view (TAB) open: it takes the pad the same way
    if (pv && pv.isOpen() && !(window.MXBOsk && window.MXBOsk.isOpen())) { padBits = bits; clearTimeout(repeat); repeat = null; rsHold(0); pv.pad(bits); return; }
    if (rideLock) { padBits = bits; clearTimeout(repeat); repeat = null; rsHold(0); return; }   // on the track: the pad only drives the bike
    if (bits) { padUsed = true; kbdActive = false; if (window.MXBPad) window.MXBPad.input("pad"); if (!padActive) { padActive = true; prompts(); } }
    // Settings > Input (pages idd_input*_options): the left stick and the triggers only drive the game's input display
    // there - testing a control never moves the menu; D-pad and the buttons navigate (replaces the
    // controller test mode that had to be switched on with View/Select). LB/RB (often clutch / rear brake): a short tap
    // switches the tab when it is released, holding it only tests the control.
    if (!inputPage) rsHold(bits); else rsHold(0);   // right stick: scrolling (on Settings > Input it only tests the control)
    if (inputPage) {
      var now = Date.now();
      [[PAD.lb, "tabprev"], [PAD.rb, "tabnext"]].forEach(function (m) {
        var down = !!(bits & m[0]), was = !!(bumpDown & m[0]);
        if (down && !was) bumpSince[m[0]] = now;
        if (!down && was && now - (bumpSince[m[0]] || now) < 350) input(m[1], "pad");
      });
      bumpDown = bits & (PAD.lb | PAD.rb);
      bits &= ~(PAD.sup | PAD.sdown | PAD.sleft | PAD.sright | PAD.lt | PAD.rt | PAD.lb | PAD.rb);
    } else bumpDown = 0;
    bits &= ~(PAD.rsup | PAD.rsdown | PAD.rsleft | PAD.rsright);   // right stick: only scrolling (above), never navigation
    if (fromPlugin) lastPluginPad = Date.now(); else if (Date.now() - lastPluginPad > 2000) lastPluginPad = 0;   // browser pad: no heartbeat
    var pressed = bits & ~padBits, released = padBits & ~bits;
    padBits = bits;
    // Settings > Input: A acts when it is released - pressed on "assign a control", the game would otherwise take the still held A
    // as the new control
    if (inputPage) {
      if (pressed & PAD.a) { pressed &= ~PAD.a; aOnRelease = true; }
      if ((released & PAD.a) && aOnRelease) { aOnRelease = false; input("ok", "pad"); }
    } else aOnRelease = false;
    clearTimeout(repeat); repeat = null;
    MAP.forEach(function (m) {
      if (!(pressed & m[0]) || (padBits & m[0] & ~pressed)) return;   // newly pressed (not already held via the other source)
      input(m[1], "pad");
      if (m[2]) {   // hold: repeat after 380 ms every 110 ms
        var mask = m[0], name = m[1];
        // repeat only while the plugin confirms the button is still held (heartbeat "h", ~80 ms): during a stall of the
        // game no heartbeat arrives, and the release would come late - a burst of repeats would land (one press = 9 steps)
        var again = function () {
          if (!(padBits & mask)) return;
          if (!lastPluginPad || Date.now() - lastPluginPad < 250) { repeatNow = true; try { input(name, "pad"); } finally { repeatNow = false; } }
          repeat = setTimeout(again, 110);
        };
        repeat = setTimeout(again, 380);
      }
    });
  }
  // browser / editor: standard Gamepad API (only when the plugin is not delivering pad data)
  var STD = [[12, PAD.up], [13, PAD.down], [14, PAD.left], [15, PAD.right], [9, PAD.start], [8, PAD.view], [4, PAD.lb], [5, PAD.rb], [0, PAD.a], [1, PAD.b], [2, PAD.x], [3, PAD.y], [6, PAD.lt], [7, PAD.rt]];
  function pollGamepads() {
    if (Date.now() - lastPluginPad > 2000 && navigator.getGamepads) {
      var bits = 0;
      Array.prototype.forEach.call(navigator.getGamepads() || [], function (g) {
        if (!g || !g.connected) return;
        STD.forEach(function (s) { var b = g.buttons[s[0]]; if (b && (b.pressed || b.value > 0.5)) bits |= s[1]; });
        var x = g.axes[0] || 0, y = g.axes[1] || 0;
        if (y < -0.5) bits |= PAD.sup; if (y > 0.5) bits |= PAD.sdown; if (x < -0.5) bits |= PAD.sleft; if (x > 0.5) bits |= PAD.sright;
        var ry = g.axes[3] || 0; if (ry < -0.5) bits |= PAD.rsup; if (ry > 0.5) bits |= PAD.rsdown;
      });
      if (bits !== padBits) pad(bits, false);
    }
    requestAnimationFrame(pollGamepads);
  }
  // only without the game (browser preview, editor): in the game the plugin is the one source of pad data - a second
  // source made the controller test mode toggle twice / stay on
  var inGame = !!(window.chrome && window.chrome.webview);
  window.addEventListener("gamepadconnected", function () { if (!inGame && !pollGamepads.on) { pollGamepads.on = true; requestAnimationFrame(pollGamepads); } });

  window.MXBNav = {
    init: function (c) { ctx = c || ctx; },
    input: input,
    pad: pad,
    padBeat: function (bits) { if (bits === padBits || (bits & ~staleMask) === rawHeld) lastPluginPad = Date.now(); else pad(bits, true); },   // plugin: button still held
    setScroller: function (s) { scroller = s; },
    // after each render: page changed -> forget the old focus; keep the ring on a control while navigating
    afterRender: function (st) {
      window.MXB_GUIDE = st && st.guide;
      // on-screen keyboard whose field is gone (dialog closed by the game, page changed): close it silently, otherwise
      // it would keep taking all gamepad input
      if (window.MXBOsk && window.MXBOsk.isOpen() && !window.MXBOsk.fieldAlive()) window.MXBOsk.drop();
      var vis = ((st && st.dialogs) || []).filter(function (d) { return d.visible; });
      // key binding / calibration: the game listens to every key and button itself
      blocked = vis.some(function (d) { return /^idd_(wait_control|calibration)$/i.test(d.name); });
      // On the track the whole navigation is off - chat (T), chat history (F5) and messages only take typing, the keyboard and the pad
      // keep driving the bike. Only the pause menu (Esc / Start) and the plugin window are navigated (the navigation
      // took over the chat and locked all input).
      rideLock = /^mtrack/i.test((st && st.page) || "") && !vis.some(function (d) { return /test_panel/i.test(d.name); })
        && !document.querySelector('#generic .g-dlg[data-name="idd_mxbui_window"]') && !(window.MXBQuickChat && window.MXBQuickChat.isOpen()) && !(window.MXBPlayers && window.MXBPlayers.isOpen()) && !(window.MXBReport && window.MXBReport.isOpen());
      // "assign a control": every pad button becomes the binding - only Select + Options held together cancel (the plugin
      // reads it, the game cannot). Shown when a controller was used in this session; our own layer, so it fits every
      // theme (colours: --pad-banner-back / --pad-banner-text)
      var waiting = vis.some(function (d) { return /^idd_wait_control$/i.test(d.name); });
      inputPage = vis.some(function (d) { return /^idd_input\d?_options$/i.test(d.name); });
      if (!guideHint) { guideHint = document.createElement("div"); guideHint.id = "pad-hint"; guideHint.className = "pad-banner"; (document.getElementById("stage") || document.body).appendChild(guideHint); }
      guideHint.textContent = (window.MXB && window.MXB.t ? window.MXB.t("htmlui.pad_cancel_binding", "Controller: Select + Options = cancel") : "Controller: Select + Options = cancel");   // (both middle buttons held together)
      guideHint.hidden = !(waiting && padUsed);
      // (assigning a control switches the navigation off - the game takes every key; remembered, so the ring comes back on the control
      // that was assigned as soon as the binding dialog closes - the focus was gone after assigning)
      if (blocked && navMode) resumeNav = true;
      if (blocked || rideLock || document.body.classList.contains("mx-editor") || document.body.classList.contains("passive")) { if (window.MXBPad && window.MXBPad.prompts) prompts();   /* (prompts() decides: off, or the cancel hint while a key is awaited) */ navMode = false; document.body.classList.remove("nav-mode"); document.querySelectorAll(".nav-focus, .nav-opt").forEach(function (x) { x.classList.remove("nav-focus", "nav-opt"); }); return; }
      var page = ((st && st.page) || "") + "|" + vis.map(function (d) { return d.name; }).join(",");
      if (page !== lastPage) { fromTab = !!(cur && cur.classList.contains("w-tab")); lastPage = page; cur = null; dropEl = null; }
      if (cur && !document.contains(cur)) cur = null;
      if (resumeNav) { resumeNav = false; navMode = true; document.body.classList.add("nav-mode"); }
      if (navMode) { var el = ensure(); if (el) el.classList.add("nav-focus"); }
      if (padActive || kbdActive) prompts();   // the page changed: prompts on its buttons again
    },
    current: function () { return cur; },
    // before the page reloads itself (theme switch): keep the focused control and whether the navigation was on - restored
    // after the reload as soon as that control is on the page again (sessionStorage survives the reload of the same page)
    rememberForReload: function (item) {
      try { sessionStorage.setItem("mxbui-nav-reload", JSON.stringify({ item: String(item || (cur && cur.dataset.item) || "").toLowerCase(), nav: navMode })); } catch (e) {}
    }
  };
  try {
    var rr = JSON.parse(sessionStorage.getItem("mxbui-nav-reload") || "null");
    sessionStorage.removeItem("mxbui-nav-reload");
    if (rr && rr.item) afterReload = { item: rr.item, until: Date.now() + 60000 };   // (the ring comes with the next controller / key input - first())
  } catch (e) {}
})();
