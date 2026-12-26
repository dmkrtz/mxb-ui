/* MXB-UI - browser UI editor.
 * Model: one HTML template per dialog (same format as themes/<name>/dialogs/*.html), every top-level element carries a
 * temporary data-ed-id. The preview is the real plugin runtime (runtime/index.html?editor) fed with recorded game
 * states; runtime/editor-bridge.js handles selection, drag and resize inside the preview.
 * Export = themes/<name>/ { theme.css, theme.json, dialogs/<changed>.html, editor-project.json }.
 */
(function () {
  "use strict";
  const RT = "runtime/";
  const $ = (s) => document.querySelector(s);
  const STORE = "mxbui-editor-v1";
  const COLOR_ATTRS = /^(color\d?|back|border|head-back|head-color\d|drop-back|drop-color\d|search-back|search-color\d)$/;
  const ENUMS = { arrows: ["left", "split", "right", "none", "ends"], opener: ["left", "right", "none"], box: ["left", "right"],
                  scrollbar: ["right", "left", "none"], align: ["left", "center", "right"], "value-input": ["on", "off"] };
  const ACTIONS = { 1: ["click"], 2: ["select"], 3: ["inc", "dec"], 4: ["set"], 5: ["set"], 6: ["select"], 7: ["commit", "input"],
                    8: ["select", "dbl", "sort"], 9: ["pick", "step"] };
  const TYPE_NAMES = { 1: "button", 2: "tab", 3: "spin", 4: "slider", 5: "checkbox", 6: "radio", 7: "input", 8: "list", 9: "dropdown",
                       10: "text", 11: "bitmap", 12: "darkbox" };
  // placeholders whose content a script lays out ("bitmap" was misleading there): the area of the
  // Menus / Plugins page, the plugin window, the footer
  const SCRIPTED = /^(mx_menus_area|mx_plugins_area|mx_items_area|mxf_area|mx_footer)$/i;
  const scriptedKind = (item, fallback) => (item && SCRIPTED.test(item) ? "scripted" : fallback);
  // build stamp of this editor (Build-Editor.ps1 puts ?v=<stamp> on editor.js): the page states get it too - IIS keeps
  // files in its kernel cache and served the previous build's states after a rebuild (2026-12-09)
  const BUILD = ((document.querySelector('script[src*="editor.js"]') || {}).src || "").replace(/^.*[?&]v=(\w+).*$|^.*$/, "$1");
  const stateUrl = (f) => "states/" + f + (BUILD ? "?v=" + BUILD : "");

  const S = { name: "my-theme", base: "original", vars: {}, css: "", dialogs: {}, res: { files: {}, sprites: {}, fonts: {} }, local: {}, locks: {}, info: {}, options: [], optTry: {}, scoped: {}, kinds: {}, kindsMenu: {}, kindsSets: {}, kindsAreas: {}, kindsModal: {} };   // options = theme options declared in theme.json, optTry = values tried in the preview (not exported); kinds / kindsSets[kind] = [{dialogs, o}] (these pages) / kindsMenu[dialog]: global element styles; scoped[dialog][var] = value: theme variables for one menu only   // info = theme.json details + preview (data URL); dialogs[name] = {orig, html}; res = own resources (data URLs)
  let pages = [], page = null, pageState = null, sel = null, selection = [], assets = null, baseVars = [], clipboard = [], styleClip = null;
  // selection = all selected elements [{dlg, id}], sel = the primary (last selected) one
  function select(list) { selection = (list || []).filter(Boolean); sel = selection.length ? selection[selection.length - 1] : null; }
  const sameKey = (a, b) => a && b && a.dlg === b.dlg && a.id === b.id;
  const undo = [], redo = [];

  // ------------------------------------------------------------------ helpers
  const status = (t) => { $("#status").textContent = t || ""; $("#status").title = t || ""; };
  const strip = (h) => h.replace(/ data-ed-id="[^"]*"/g, "");
  function parse(html) { const t = document.createElement("template"); t.innerHTML = html; return t; }
  // the elements of a flow layout (themes like mxbui-original: a .mxl-screen with Flexbox / Grid inside): containers and placeholders,
  // not the own content of a placeholder (an <svg> in a button)
  const flowEls = (t) => Array.from(t.content.querySelectorAll(".mxl-screen *")).filter((e) => !e.parentElement.closest("[item]"));
  function withIds(html) {
    const t = parse(html); let n = 0;
    Array.from(t.content.children).forEach((e) => e.setAttribute("data-ed-id", "e" + (++n)));
    flowEls(t).forEach((e) => e.setAttribute("data-ed-id", "e" + (++n)));
    return t.innerHTML;
  }
  // an element placed by its container (inside a .mxl-screen), not by --x / --y
  const isFlowEl = (el) => !!(el && el.parentElement && el.parentElement.closest(".mxl-screen") && !el.classList.contains("mxl-screen"));
  function nextId(t) { let m = 0; t.content.querySelectorAll("[data-ed-id]").forEach((e) => { m = Math.max(m, +e.dataset.edId.slice(1) || 0); }); return "e" + (m + 1); }
  const bridge = () => { const w = $("#preview").contentWindow; return w && w.MXBEditorBridge; };
  function snapshot() { return JSON.stringify({ name: S.name, base: S.base, vars: S.vars, css: S.css, dialogs: S.dialogs, res: S.res, local: S.local, locks: S.locks, info: S.info, options: S.options, optTry: S.optTry, scoped: S.scoped, kinds: S.kinds, kindsMenu: S.kindsMenu, kindsSets: S.kindsSets, kindsAreas: S.kindsAreas, kindsModal: S.kindsModal }); }
  function restore(json) { const o = JSON.parse(json); Object.assign(S, o); fixRes(); syncHeader(); refreshAll(); renderRes(); }
  function fixRes() { Object.keys(S.vars || {}).forEach((k) => { if (/^--pop-/.test(k)) { const n = k.replace("--pop-", "--modal-"); if (S.vars[n] === undefined) S.vars[n] = S.vars[k]; delete S.vars[k]; } });   // older projects: --pop-* is now --modal-*
    S.res = Object.assign({ files: {}, sprites: {}, fonts: {} }, S.res || {}); S.local = S.local || {}; S.locks = S.locks || {}; S.info = S.info || {}; S.options = Array.isArray(S.options) ? S.options : []; S.optTry = S.optTry || {}; S.scoped = S.scoped || {}; S.kinds = S.kinds || {}; S.kindsMenu = S.kindsMenu || {}; S.kindsSets = S.kindsSets || {}; S.kindsAreas = S.kindsAreas || {}; S.kindsModal = S.kindsModal || {}; }
  // undo/redo: entries {s: state before the action, label}; the History tab lists them and jumps to any step
  // every step remembers the page it was made on: undo/redo first switches there, so the change is visible
  function remember(lab) { undo.push({ s: snapshot(), label: lab || (sel ? "Edit " + sel.dlg : "Edit"), page: page ? page.file : null }); if (undo.length > 100) undo.shift(); redo.length = 0; renderHistory(); }
  function stepUndo() { const e = undo.pop(); if (!e) return null; redo.push({ s: snapshot(), label: e.label, page: e.page }); restore(e.s); return e; }
  function stepRedo() { const e = redo.pop(); if (!e) return null; undo.push({ s: snapshot(), label: e.label, page: e.page }); restore(e.s); return e; }
  function followPage(e, what) {   // show the page the step belongs to
    if (!e) return;
    const p = e.page && pages.find((x) => x.file === e.page);
    if (p && page && p.file !== page.file) { gotoPage(p.file); const msg = what + ": " + e.label + "  (on " + p.label + ")"; setTimeout(() => status(msg), 700); }
    else status(what + ": " + e.label);
  }
  const pageShort = (f) => { const p = f && pages.find((x) => x.file === f); return p ? p.label.split(" - ").pop() : ""; };
  // the history is kept in the browser too (record "__history__"), so Undo/Redo still work after a reload.
  // Own images/fonts (data URLs) are stored once in a pool instead of once per step.
  const HISTORY = "__history__";
  let histTimer = null, histReady = false;
  function saveHistory() {
    if (!histReady) return;
    clearTimeout(histTimer);
    histTimer = setTimeout(() => {
      const pool = {};
      const pack = (s) => { const o = JSON.parse(s), f = (o.res && o.res.files) || {};
        Object.keys(f).forEach((p) => { const v = f[p]; if (typeof v !== "string") return; const k = p + "|" + v.length + "|" + v.slice(-48); pool[k] = v; f[p] = { $ref: k }; });
        return JSON.stringify(o); };
      const data = JSON.stringify({ undo: undo.map((e) => ({ l: e.label, p: e.page, s: pack(e.s) })), redo: redo.map((e) => ({ l: e.label, p: e.page, s: pack(e.s) })), pool });
      DB.put({ name: HISTORY, saved: Date.now(), data }).catch(() => status("History could not be saved in the browser (too large?) - your work itself is saved"));
    }, 800);
  }
  async function loadHistory() {
    try {
      const rec = await DB.get(HISTORY); if (!rec) return;
      const h = JSON.parse(rec.data), pool = h.pool || {};
      const unpack = (s) => { const o = JSON.parse(s), f = (o.res && o.res.files) || {};
        Object.keys(f).forEach((p) => { if (f[p] && f[p].$ref) f[p] = pool[f[p].$ref] || ""; });
        return JSON.stringify(o); };
      undo.length = 0; redo.length = 0;
      (h.undo || []).forEach((e) => undo.push({ label: e.l, page: e.p || null, s: unpack(e.s) }));
      (h.redo || []).forEach((e) => redo.push({ label: e.l, page: e.p || null, s: unpack(e.s) }));
    } catch (e) { /* no history */ }
  }
  function renderHistory() {
    saveHistory();
    const ul = document.getElementById("history"); if (!ul) return; ul.innerHTML = "";
    const add = (text, cls, fn) => { const li = document.createElement("li"); li.textContent = text; if (cls) li.className = cls; if (fn) li.onclick = fn; ul.appendChild(li); };
    add("Start (oldest saved step)", undo.length ? "" : "cur", undo.length ? () => { let last = null, e; while ((e = stepUndo())) last = e; renderHistory(); followPage(last, "Undo"); } : null);
    const withPage = (e) => e.label + (pageShort(e.page) ? "  \u00b7 " + pageShort(e.page) : "");
    undo.forEach((e, i) => add(withPage(e), i === undo.length - 1 ? "cur" : "", i === undo.length - 1 ? null : () => { let last = null; for (let k = undo.length - 1; k > i; k--) last = stepUndo(); renderHistory(); followPage(last, "Undo"); }));
    redo.slice().reverse().forEach((e, j) => add(withPage(e), "undone", () => { let last = null; for (let k = 0; k <= j; k++) last = stepRedo(); renderHistory(); followPage(last, "Redo"); }));
    const c = ul.querySelector(".cur"); if (c && c.scrollIntoView) c.scrollIntoView({ block: "nearest" });
    const n = document.getElementById("hist-count"); if (n) n.textContent = undo.length + " / " + (undo.length + redo.length);
  }
  let saveTimer = 0;
  // ---- browser storage: IndexedDB "mxbui-editor", store "projects" {name, saved, data}; "__autosave__" = current work
  const AUTOSAVE = "__autosave__";
  const UISTORE = "mxbui-editor-ui";   // view settings: last page, tab, zoom, transform handles
  const ui = (() => { try { return JSON.parse(localStorage.getItem(UISTORE)) || {}; } catch (e) { return {}; } })();
  if (ui.openDialogs) delete ui.openDialogs;   // older editor versions kept them for all pages
  const saveUi = (o) => { Object.assign(ui, o); try { localStorage.setItem(UISTORE, JSON.stringify(ui)); } catch (e) { /* ignore */ } };
  const DB = {
    open() { return this.p || (this.p = new Promise((ok, no) => { const r = indexedDB.open("mxbui-editor", 1);
      r.onupgradeneeded = () => r.result.createObjectStore("projects", { keyPath: "name" }); r.onsuccess = () => ok(r.result); r.onerror = () => no(r.error); })); },
    async run(mode, fn) { const db = await this.open(); return new Promise((ok, no) => { const tx = db.transaction("projects", mode), st = tx.objectStore("projects"), r = fn(st);
      tx.oncomplete = () => ok(r && r.result); tx.onerror = () => no(tx.error); }); },
    get(name) { return this.run("readonly", (s) => s.get(name)); },
    put(rec) { return this.run("readwrite", (s) => s.put(rec)); },
    del(name) { return this.run("readwrite", (s) => s.delete(name)); },
    all() { return this.run("readonly", (s) => s.getAll()); }
  };
  function save() { clearTimeout(saveTimer); saveTimer = setTimeout(() => {
    DB.put({ name: AUTOSAVE, saved: Date.now(), data: snapshot() }).catch(() => {
      try { localStorage.setItem(STORE, snapshot()); } catch (e) { status("Autosave failed - download the project file to keep your work"); } });
  }, 400); }

  // ------------------------------------------------------------------ theme chain and templates
  const chains = {};
  // themes/manifest.json (tools/theme_index.py): chain and the folder of every dialog template of the shipped themes - one request instead
  // of a theme.json per link and a lookup through the chain per dialog (each a round trip to the server)
  let manifestP = null;
  const manifest = () => manifestP || (manifestP = fetch(RT + "themes/manifest.json").then((r) => (r.ok ? r.json() : null)).catch(() => null));
  async function chainOf(base) {
    if (chains[base]) return chains[base];
    const mf = await manifest(); if (mf && mf[base] && mf[base].chain) return (chains[base] = mf[base].chain.slice());
    const chain = [];
    let th = base;
    while (th && th !== "original" && chain.length < 6 && !chain.includes(th)) {
      chain.push(th);
      try { const r = await fetch(RT + "themes/" + th + "/theme.json"); th = r.ok ? (await r.json()).extends : null; } catch (e) { th = null; }
    }
    chain.push("original");
    return (chains[base] = chain);
  }
  async function loadDialog(name) {
    const key = name.toLowerCase();
    if (S.dialogs[key] && S.dialogs[key].orig) return S.dialogs[key];
    const chain = await chainOf(S.base), mf = await manifest(), me = mf && mf[S.base];
    const folders = me && me.dialogs ? (me.dialogs[key] ? [me.dialogs[key]] : []) : chain;   // shipped theme: the one folder that has it
    for (const th of folders) {
      const r = await fetch(RT + "themes/" + th + "/dialogs/" + key + ".html");
      if (r.ok) {
        const orig = withIds(await r.text());
        S.dialogs[key] = S.dialogs[key] && S.dialogs[key].html ? Object.assign(S.dialogs[key], { orig }) : { orig, html: orig };
        return S.dialogs[key];
      }
    }
    return null;
  }
  const isModified = (d) => d && strip(d.html) !== strip(d.orig);
  function visibleDialogs() { return pageState ? pageState.dialogs.filter((d) => d.visible).map((d) => d.name.toLowerCase()) : []; }
  function pageItems() {
    const m = {};
    if (pageState) pageState.dialogs.forEach((d) => d.visible && d.items.forEach((it) => { m[it.name] = it.type; }));
    return m;
  }

  // ------------------------------------------------------------------ preview
  // theme: references -> data URL (preview) or /themes/<name>/... (export)
  const themeName = () => (S.name || "my-theme").replace(/[^a-z0-9_-]/gi, "-").toLowerCase();
  function resolveRefs(text, mode) {
    return String(text || "").replace(/theme:((?:img|fonts)\/[\w.-]+)/g, (m, p) => mode === "preview" ? (S.res.files[p] || m) : "/themes/" + themeName() + "/" + p)
      .replace(/game:(img\/[\w.\/-]+)/g, (m, p) => mode === "preview" ? new URL(RT + p, location.href).href : "/" + p);   // game graphics (picker): /img/ui/... in the game
  }
  function resCss(mode) {
    const url = (p) => mode === "preview" ? S.res.files[p] : "/themes/" + themeName() + "/" + p, out = [], root = [];
    Object.keys(S.res.fonts).forEach((n) => { const p = S.res.fonts[n]; if (!p || !S.res.files[p]) return;
      out.push('@font-face { font-family: "mxbui-' + themeName() + "-" + n + '"; src: url("' + url(p) + '"); }');
      root.push("  --font-" + n + ': "mxbui-' + themeName() + "-" + n + '";'); });
    Object.keys(S.res.sprites).forEach((n) => { const p = S.res.sprites[n];
      root.push("  --sprite-" + n + ": " + (p && S.res.files[p] ? 'url("' + url(p) + '") center / 100% 100% no-repeat' : "transparent") + ";"); });
    return (out.length ? out.join("\n") + "\n" : "") + (root.length ? ":root {   /* resources: replaced/removed sprites and fonts */\n" + root.join("\n") + "\n}\n" : "");
  }
  // per-element states ("only this element"): CSS variables on the element, they beat the sprite variables set by widgets.js
  function localCss() {
    const q = (s) => '"' + String(s).replace(/["\\]/g, "") + '" i';
    return Object.keys(S.local).map((k) => {
      const o = S.local[k], p = k.split("|"), it = '.g-dlg[data-name=' + q(p[0]) + '] .g-item[data-item=' + q(p[1]) + ']', decl = [];
      [0, 1, 2].forEach((i) => {
        const bg = o.bg && (o.bg[i] || o.bg[i - 1] || o.bg[0]), fr = o.frame && (o.frame[i] || o.frame[i - 1] || o.frame[0]);
        if (bg) decl.push("--bg" + (i + 1) + ": " + bg + " !important;");
        if (fr) decl.push("--frame" + (i + 1) + ": " + fr + " !important;");
      });
      if (o.round) decl.push("--round: " + o.round + " !important;");
      return decl.length ? it + ", " + it + " > .box, " + it + " > .arrow { " + decl.join(" ") + " }" : "";
    }).filter(Boolean).join("\n") + (Object.keys(S.local).length ? "\n" : "");
  }
  // per-menu variables ("only this menu"): the same theme variables, set on that dialog - they beat :root there
  function scopedCss() {
    return Object.keys(S.scoped || {}).map((d) => {
      const o = S.scoped[d], decl = Object.keys(o).filter((k) => o[k] !== "").map((k) => "  " + k + ": " + o[k] + ";");
      return decl.length ? '.g-dlg[data-name="' + String(d).replace(/["\\]/g, "") + '" i] {\n' + decl.join("\n") + "\n}\n" : "";
    }).join("");
  }
  function themeCss(mode) {
    const vars = Object.keys(S.vars).filter((k) => S.vars[k] !== "").map((k) => "  " + k + ": " + S.vars[k] + ";").join("\n");
    return resCss(mode || "preview") + (vars ? ":root {\n" + vars + "\n}\n" : "") + resolveRefs(kindsCss(), mode || "preview") + resolveRefs(scopedCss() + localCss(), mode || "preview") + resolveRefs(S.css || "", mode || "preview") + (mode === "export" ? "" : optTryCss());
  }
  function pushPreview() {
    const b = bridge(); if (!b) return;
    const map = {};
    visibleDialogs().forEach((n) => { if (S.dialogs[n]) map[n] = resolveRefs(S.dialogs[n].html, "preview"); });
    b.setCss(themeCss("preview"));
    b.setTemplates(map);
    b.setOptions({ transform: ui.transform !== false, outlines: $("#opt-outlines").checked, grid: +$("#opt-grid").value, smart: $("#opt-smart").checked, showGrid: $("#opt-showgrid").checked });
    b.setLocked(lockedKeys());
    if (b.setContext) b.setContext(visibleDialogs().filter(isContext));
    b.setSelection(selection);
    applyInput();
  }
  // toolbar "Input": the prompts of a controller / the keyboard on the page (padicons.js MXBPad.preview), after the page has drawn
  function applyInput() {
    const w = $("#preview").contentWindow, v = $("#opt-input").value;
    if (!w || !w.MXBPad || !w.MXBPad.preview) return;
    clearTimeout(applyInput.t);
    applyInput.t = setTimeout(() => { try { w.MXBPad.preview(v === "mouse" ? null : v); } catch (e) {} }, 120);
  }
  let loadedBase = null;   // base theme the preview iframe was loaded with
  async function openPage(p) {
    if (!p) return;
    if (!page || page.file !== p.file) ctxOpen = {};   // opened context dialogs only count for one page
    page = p; saveUi({ page: p.file });
    status("Loading " + p.label + " ...");
    pageState = await (await fetch(stateUrl(p.file))).json();
    for (const n of visibleDialogs()) await loadDialog(n);
    select([]); showInspector();
    const f = $("#preview"), live = bridge();
    // Page change with the same base theme: hand the new game state to the running preview instead of reloading it.
    // A reload would re-load the game fonts and briefly show the fallback font ("flash").
    if (live && loadedBase === S.base) {
      pushPreview();
      const st = mode === "test" && simStates[p.file] ? simStates[p.file] : pageState;
      live.renderState({ type: "state", active: true, dialogs: [] });   // drop the old dialogs (handles can repeat between recordings)
      live.renderState(JSON.parse(JSON.stringify(st)));
      setTimeout(() => { pushPreview(); renderTree(); }, 60);   // selection boxes/outlines after the layout settled
      renderTree(); renderSprites(); if (mode !== "test") status("");
      if (p.modal && !document.querySelector('.tabs button[data-tab="kinds"].on')) openKind("popup");
      return;
    }
    f.onload = () => {
      loadedBase = S.base;
      const b = bridge();
      if (!b) { status("Preview runtime not ready"); return; }
      b.onSelect = (list) => { select(list); showInspector(); renderTree(); };
      b.onMove = (changes) => { remember("Move / resize " + changes.length + " element(s)"); applyBoxes(changes); };
      b.onReorder = (r) => {   // layout element dragged between its neighbours
        remember("Move " + r.id + " in its container");
        editMany([{ dlg: r.dlg, id: r.id }], (el, c, t) => {
          const ref = r.before ? t.content.querySelector('[data-ed-id="' + r.before + '"]') : null;
          if (ref && ref.parentElement === el.parentElement) el.parentElement.insertBefore(el, ref);
          else if (!r.before) { const sib = Array.from(el.parentElement.children).filter((x) => x.dataset.edId && !/position:\s*absolute/.test(x.getAttribute("style") || "")); const last = sib[sib.length - 1]; if (last && last !== el) last.after(el); }
        });
      };
      b.onFlowSize = (r) => { remember("Resize " + r.id); editMany([{ dlg: r.dlg, id: r.id }], (el) => { const mm = styleMap(el); if (r.ww !== undefined) mm["--ww"] = String(r.ww); if (r.hh !== undefined) mm["--hh"] = String(r.hh); el.setAttribute("style", styleStr(mm)); }); };
      setTimeout(syncShape, 400);   // (after the theme's CSS: a flow theme or not)
      b.onKey = (e) => onKey(e);
      // a click into the preview (its own document) closes the context menu too - the editor page never sees that click
      f.contentWindow.addEventListener("pointerdown", (e) => { if (e.button !== 2) hideMenu(); }, true);
      b.onGame = (msg, st) => simGame(msg, st);
      b.setMode(mode);
      if (mode === "test" && simStates[p.file]) setTimeout(() => b.renderState(simStates[p.file]), 300);
      b.onZoom = (dy, x, y) => { const r = f.getBoundingClientRect(); zoomBy(dy < 0 ? 1.15 : 1 / 1.15, r.left + x * scale, r.top + y * scale); };
      if (b.setScale) b.setScale(scale);
      if (b.setRenderScale) setTimeout(() => b.setRenderScale(scale), 300);
      b.onPan = (dx, dy) => { const w = $("#stage-wrap"); w.scrollLeft -= dx; w.scrollTop -= dy; };
      b.onContext = (x, y) => { const r = f.getBoundingClientRect(); select(b.getSelection ? b.getSelection() : selection); showInspector(); renderTree(); showMenu(r.left + x * scale, r.top + y * scale); };
      if (assets) b.setAssets(assets);
      pushPreview(); renderTree(); renderSprites(); renderKinds(); if (mode !== "test") status("");
      if (p.modal && !document.querySelector('.tabs button[data-tab="kinds"].on')) openKind("popup");   // modals: the style is edited in Global styles
    };
    f.src = RT + "index.html?editor&clean&theme=" + encodeURIComponent(S.base) + "&state=../states/" + encodeURIComponent(p.file);
  }
  function refreshAll() { pushPreview(); renderTree(); showInspector(); renderPageList(); renderKinds(); save(); }
  // page list: "*" = the page's own dialog was edited, "+" = only a dialog it shares with other pages (frame, tabs ...)
  // was edited, "(custom)" = the plugin's own page (not a game dialog)
  function pageMark(p) {
    const own = p.label.split(" - ").pop().toLowerCase(), names = p.dialogs || [own];
    if (isModified(S.dialogs[own])) return "own";
    return names.some((n) => n !== own && !HIDDEN_DIALOGS[n] && isModified(S.dialogs[n])) ? "shared" : "";
  }
  // page picker: dropdown = area of the game ("Settings", "Garage" ...), tabs = the pages of that area
  // (one long list was confusing). Labels in states/index.json are "<area> - <dialog id>"; both are shown readable.
  let pageIdx = -1;
  const AREA_NAMES = { "home/bike_info": "Bike selection", "home/hostsetup": "Multiplayer", "home/multi_racesetup": "Multiplayer",
    "Riding (HUD)": "Riding", "Riding online (HUD)": "Riding online" };
  const PAGE_NAMES = { main_menu: "Main menu", exit_confirm: "Exit confirmation", graphic_options: "Graphics", input_options: "Input",
    input2_options: "Input 2", input3_options: "Input 3", misc_options: "Misc", others_options: "Others", "switch": "Switch (confirm)",
    wait_control: "Press a key", mxbui_options: "Interface", mxbui_plugins: "Plugins", mxbui_scene: "Scene button", viewer: "Viewer",
    setup_save: "Save setup (list + form)", export_save: "Export (list)", trainer_add: "Add (list)", setup_copyfrom: "Copy from (list)", setup_shared: "Shared setups (list)", replay_save: "Save replay (list)", mx_popup_message: "Message (1 button)", mx_popup_question: "Question (2 buttons)", mx_popup_three: "Three buttons", mx_popup_form: "Form (password)", options: "Frame (tab bar)", bestlaps: "Frame", testing_setup: "Frame", track_image: "Track image",
    testing_pit: "Frame", garage: "Garage frame", replay: "Controls", replay_classification: "Classification", server_browser: "Frame",
    multi_pit: "Pit frame", race_info: "Race info", race_setup: "Race setup frame", straightrhythm_pit: "Pit frame", straightrhythm_testing_pit: "Testing pit frame", testingday_pit: "Pit frame",
    mxbui_window: "Plugin window", mxbui_nowplaying: "Now playing", mxbui_update: "Update available", mxbui_welcome: "Welcome (new installation)", mxbui_report: "Report a problem", mxbui_report_sent: "What is sent (report)",
    profilemodify: "Profile (form)", bikechoose: "Bike list", bikechoose2: "Bike setup", bikeinfo: "Bike info", testing_set: "Testing setup",
    track_info_pit: "Track info", garage_suspensions2: "Suspensions", setup_notes: "Notes (text)", replay_info: "Info", replay_telemetry: "Telemetry",
    testing_hud: "HUD", multi_hud: "HUD", test_panel: "Test panel", connection_dialog: "Connection", chatswitch: "Chat tabs",
    multi_lan: "LAN", multi_world: "Internet", host_setup: "Host setup", host_racesetup: "Race setup", serverinfo4: "Server info (key / value)", bestoverall: "Best laps", viewreplays: "Replays" };
  const pageArea = (p) => { if (p.modal) return "Modals"; const a = p.label.split(" - ")[0]; return AREA_NAMES[a] || a; };   // modals: one area (Modal Designer)
  const pageName = (p) => {
    const raw = p.label.split(" - ").pop(), k = raw.replace(/^idd_/, "");
    if (PAGE_NAMES[k]) return PAGE_NAMES[k];
    const t = k.replace(/^(garage|straightrhythm|testingday)_/, "").replace(/_/g, " ").replace(/^race ideallaptime$/, "race ideal lap time")
      .replace(/^gatechoose$/, "gate selection").replace(/^race startinggrid$/, "race starting grid").replace(/(practice|race)(classification|runs)$/, "$1 $2").replace(/eventinfo/, "event info");
    return t.charAt(0).toUpperCase() + t.slice(1);
  };
  const areas = () => pages.reduce((a, p) => (a.includes(pageArea(p)) ? a : a.concat(pageArea(p))), []);
  // sub-groups inside a big area (the multiplayer pit has 27 pages) - by the dialog the page is named after
  const SUB_ORDER = ["Main", "Results", "Chat", "Garage", "Admin", "Gate"];
  const pageSub = (p) => {
    const d = p.label.split(" - ").pop().toLowerCase();
    if (/race_(results|classification|penalties|startinggrid|analysis|entries|ideallaptime|practice)|_results$|practiceclassification|practiceruns|raceruns|_races$|bestbike/.test(d)) return "Results";
    if (/chat|clients|poll|quick|players|better/.test(d) || /chat|players/i.test(p.label.split(" - ").pop())) return "Chat";
    if (/garage|setup_(save|delete|overwrite|copyfrom|shared|export|notes|saveconfirm|defaultsaveconfirm)|setupshare|export_|bikeinfo/.test(d)) return "Garage";
    if (/race_setup|host_racesetup|track_image/.test(d)) return "Admin";
    if (/gatechoose/.test(d)) return "Gate";
    return "Main";
  };
  function renderPageList() {
    const MARK = { own: "● ", shared: "○ ", "": "" }, cur = pages[pageIdx], area = cur ? pageArea(cur) : areas()[0];
    const esc = (t) => String(t).replace(/[<>&"]/g, "");
    $("#page-group").innerHTML = areas().map((a) => {
      const ps = pages.filter((p) => pageArea(p) === a), m = ps.some((p) => pageMark(p) === "own") ? "own" : ps.some((p) => pageMark(p)) ? "shared" : "";
      return "<option" + (a === area ? " selected" : "") + ">" + MARK[m] + esc(a) + " (" + ps.length + ")</option>";
    }).join("");
    const btn = (p, i) => {
      const m = pageMark(p), tip = p.label + " - " + (m === "own" ? "edited" : m === "shared" ? "a shared dialog of this page was edited (also shown on other pages)" : "unchanged") + (p.custom ? ", own page of MXB-UI" : "");
      return "<button role=\"tab\" data-i=\"" + i + "\" class=\"" + (i === pageIdx ? "on " : "") + (m ? "mod-" + m : "") + (p.custom ? " custom" : "") + "\" title=\"" + esc(tip) + "\">" + MARK[m] + esc(pageName(p)) + "</button>";
    };
    const inArea = pages.map((p, i) => [p, i]).filter(([p]) => pageArea(p) === area);
    const subs = inArea.length > 8 ? SUB_ORDER.filter((s) => inArea.some(([p]) => pageSub(p) === s)) : [];
    $("#page-tabs").innerHTML = subs.length > 1
      ? subs.map((s) => '<div class="page-sub">' + esc(s) + "</div>" + inArea.filter(([p]) => pageSub(p) === s).map(([p, i]) => btn(p, i)).join("")).join("")
      : inArea.map(([p, i]) => btn(p, i)).join("");
  }
  function setPage(i) { pageIdx = i; renderPageList(); }

  // ------------------------------------------------------------------ model edits
  function withEl(dlg, id, fn) {
    const d = S.dialogs[dlg]; if (!d) return;
    const t = parse(d.html), el = t.content.querySelector('[data-ed-id="' + id + '"]');
    if (!el) return;
    if (fn(el, t) === false) return;
    d.html = t.innerHTML; refreshAll();
  }
  function getEl(dlg, id, which) {
    const d = S.dialogs[dlg]; if (!d) return null;
    return parse(which === "orig" ? d.orig : d.html).content.querySelector('[data-ed-id="' + id + '"]');
  }
  const styleMap = (el) => {
    const m = {}; (el.getAttribute("style") || "").split(";").forEach((p) => { const i = p.indexOf(":"); if (i > 0) m[p.slice(0, i).trim()] = p.slice(i + 1).trim(); });
    return m;
  };
  const styleStr = (m) => Object.keys(m).filter((k) => m[k] !== "" && m[k] != null).map((k) => k + ":" + m[k]).join("; ");
  function setVars(dlg, id, v) { applyBoxes([Object.assign({ dlg, id }, v)]); }
  // several elements in one go (one refresh): changes = [{dlg, id, x?, y?, w?, h?}]
  function applyBoxes(changes) {
    changes = changes.filter((c) => !FIXED_LAYOUT.test(c.dlg || "") && !isFlowEl(getEl(c.dlg, c.id)));
    if (!changes.length) { status("The positions come from the layout (container / system) - drag to change the order, use the Layout fields for sizes and gaps"); return; }
    editMany(changes, (el, c) => {
      const m = styleMap(el);
      ["x", "y", "w", "h"].forEach((k) => { if (c[k] !== undefined && c[k] !== null && !isNaN(c[k])) m["--" + k] = String(Math.round(c[k])); });
      el.setAttribute("style", styleStr(m));
    });
  }
  // run fn(el, entry) for every listed element, each dialog parsed once, one refresh at the end
  function editMany(list, fn) {
    const byDlg = {};
    list.forEach((c) => { (byDlg[c.dlg] = byDlg[c.dlg] || []).push(c); });
    Object.keys(byDlg).forEach((dlg) => {
      const d = S.dialogs[dlg]; if (!d) return;
      const t = parse(d.html);
      byDlg[dlg].forEach((c) => { const el = t.content.querySelector('[data-ed-id="' + c.id + '"]'); if (el) fn(el, c, t); });
      d.html = t.innerHTML;
    });
    refreshAll();
  }
  const boxes = (list) => { const b = bridge(); return b ? b.getBoxes(list || selection) : []; };

  // ------------------------------------------------------------------ element list
  function label(el) {
    if (el.hasAttribute("item")) return el.getAttribute("item");
    if (el.classList && el.classList.contains("mxl-screen")) return "screen";
    if (isFlowEl(el)) { const c = Array.from(el.classList).filter((x) => /^mxl-/.test(x) && !/^mxl-(i|grow|tall|fill|bg)$/.test(x)); return (c.length ? c.map((x) => x.slice(4)).join(" ") : el.tagName.toLowerCase()) + " (" + el.tagName.toLowerCase() + ")"; }
    const t = el.getAttribute("mx-item") || el.getAttribute("mx-text");
    return (el.className && typeof el.className === "string" ? "." + el.className.split(" ")[0] : el.tagName.toLowerCase()) + (t ? " -> " + t : "");
  }
  // Shift+click in the element list selects the range from the last clicked entry (like Explorer), Ctrl+Shift adds it
  let treeAnchor = null, treeOrder = [];
  function renderTree() {
    const ul = $("#tree"), f = $("#tree-filter").value.toLowerCase(); ul.innerHTML = "";
    let count = 0;
    treeOrder = [];
    visibleDialogs().forEach((n) => {
      const d = S.dialogs[n]; if (!d || HIDDEN_DIALOGS[n]) return;
      const head = document.createElement("li"); head.className = "dlg"; head.textContent = n + (isModified(d) ? " (changed)" : ""); ul.appendChild(head);
      const ctxLink = (text, cls, tip) => {   // only this small link opens/locks a context dialog - no accidental clicks
        const s = document.createElement("small"); s.className = "ctx-note";
        s.appendChild(document.createTextNode(cls === "edit" ? "context (locked) " : "context, editable on this page "));
        const a = document.createElement("a"); a.href = "#"; a.textContent = text; a.title = tip; a.className = "ctx-" + cls;
        a.onclick = (ev) => { ev.preventDefault(); ev.stopPropagation(); toggleContext(n); };
        s.appendChild(a); head.appendChild(s);
      };
      if (FIXED_LAYOUT.test(n)) {   // laid out by the system: no element list (style it in Global styles > Modals)
        const s = document.createElement("small"); s.className = "ctx-note"; s.textContent = "laid out by the system - style it in Global styles > Modals"; head.appendChild(s); return;
      }
      if (isContext(n)) {   // context dialog: collapsed
        head.classList.add("ctx-dlg"); head.title = "Part of the page below/around this dialog - shown for orientation, locked";
        ctxLink("edit", "edit", "Edit this dialog on this page"); return;
      }
      if (n !== pageDialog() && ctxOpen[n]) { head.classList.add("opened"); ctxLink("lock", "lock", "Lock it again"); }
      // layout mode of this dialog (themes with the adaptive layout): the theme's automatic layout (Flexbox / Grid) or free positions (x / y /
      // w / h of the 1600 x 900 template, like the game's own dialogs) - everything for the same dialog, choose per dialog
      if (/mxl-screen/.test(d.orig)) {
        const isFlow = /mxl-screen/.test(d.html), s = document.createElement("small"); s.className = "ctx-note layout-mode";
        s.appendChild(document.createTextNode(isFlow ? "layout: automatic " : "layout: free "));
        const a = document.createElement("a"); a.href = "#"; a.className = "ctx-edit";
        a.textContent = isFlow ? "make free" : "back to automatic";
        a.title = isFlow ? "Every element gets the position and size it has now (x / y / w / h) - then you place everything by hand, in any theme"
                         : "The theme's own layout of this dialog again (your changes to this dialog are dropped)";
        a.onclick = (ev) => { ev.preventDefault(); ev.stopPropagation(); (isFlow ? makeFree : makeAutomatic)(n); };
        s.appendChild(a); head.appendChild(s);
      }
      const live = new Set(); (pageState.dialogs.find((x) => x.name.toLowerCase() === n) || { items: [] }).items.forEach((it) => !it.hidden && live.add(it.name.toLowerCase()));
      const orig = parse(d.orig);
      // flat list: top level front layer first (like a layers panel); a flow layout's elements follow their screen in their order, indented
      const list = [];
      const walk = (el, depth) => {
        if (el.dataset.edId) list.push({ el, depth });
        if (el.classList.contains("mxl-screen") || isFlowEl(el)) Array.from(el.children).forEach((c) => { if (!c.closest("[item]") || c === c.closest("[item]")) walk(c, depth + (el.dataset.edId && !el.classList.contains("mxl-screen") ? 1 : 0) + (el.classList.contains("mxl-screen") ? 1 : 0)); });
      };
      Array.from(parse(d.html).content.children).reverse().forEach((el) => walk(el, 0));
      const hasLive = (el) => { const it = el.getAttribute("item"); if (it) return live.has(it.toLowerCase()); const k = el.querySelectorAll("[item]"); return !k.length || Array.from(k).some((x) => live.has(x.getAttribute("item").toLowerCase())); };
      list.forEach(({ el, depth }) => {
        const item = el.getAttribute("item");
        if (!hasLive(el)) return;   // not on this page/state (a container: none of its game elements)
        const lb = label(el);
        if (f && !lb.toLowerCase().includes(f)) return;
        const li = document.createElement("li");
        if (depth) li.style.paddingLeft = (6 + depth * 12) + "px";
        const kind = el.classList.contains("mxl-screen") ? "screen" : isFlowEl(el) && !item ? "layout" : scriptedKind(item, el.tagName.toLowerCase().replace("mx-", ""));
        li.innerHTML = lb.replace(/[<>&]/g, "") + '<span class="t">' + kind + "</span>";
        const o = orig.content.querySelector('[data-ed-id="' + el.dataset.edId + '"]');
        if (!o || o.outerHTML !== el.outerHTML) li.classList.add("mod");
        const key = { dlg: n, id: el.dataset.edId };
        if (selection.some((s) => sameKey(s, key))) li.classList.add("sel");
        const locked = isLockedEl(n, el), lk = document.createElement("span");
        lk.className = "lk"; lk.textContent = locked ? "\u{1F512}" : "\u{1F513}"; lk.title = locked ? "Locked - click to unlock" : "Lock (cannot be selected or moved in the preview)";
        lk.onclick = (ev) => { ev.stopPropagation(); setLock([key], !locked); };
        li.insertBefore(lk, li.firstChild);
        if (locked) li.classList.add("locked");
        if (!locked) treeOrder.push(key);
        li.onclick = (ev) => {
          if (locked) { status("Locked - click the lock icon to unlock"); return; }
          const a = treeAnchor ? treeOrder.findIndex((k) => sameKey(k, treeAnchor)) : -1, z = treeOrder.findIndex((k) => sameKey(k, key));
          if (ev.shiftKey && a >= 0 && z >= 0) {   // range between the anchor and this entry (anchor stays)
            const range = treeOrder.slice(Math.min(a, z), Math.max(a, z) + 1);
            const base = (ev.ctrlKey || ev.metaKey) ? selection.filter((s) => !range.some((r) => sameKey(r, s))) : [];
            select(base.concat(range));
          } else {
            if (ev.ctrlKey || ev.metaKey) select(selection.some((s) => sameKey(s, key)) ? selection.filter((s) => !sameKey(s, key)) : selection.concat([key]));
            else select([key]);
            treeAnchor = key;
          }
          if (ev.shiftKey) document.getSelection().removeAllRanges();   // no text selection in the list
          const b = bridge(); if (b) b.setSelection(selection); showInspector(); renderTree();
        };
        li.oncontextmenu = (ev) => { ev.preventDefault(); if (locked) { showMenu(ev.clientX, ev.clientY, key); return; } if (!selection.some((s) => sameKey(s, key))) { select([key]); const b = bridge(); if (b) b.setSelection(selection); showInspector(); renderTree(); } showMenu(ev.clientX, ev.clientY); };
        li.draggable = !locked;
        li.ondragstart = (ev) => {
          const keys = selection.some((s) => sameKey(s, key)) ? selection.filter((s) => s.dlg === n) : [key];
          ev.dataTransfer.setData("text/x-mxb-layer", JSON.stringify(keys)); ev.dataTransfer.effectAllowed = "move";
        };
        li.ondragover = (ev) => {
          if (!ev.dataTransfer.types.includes("text/x-mxb-layer")) return;
          ev.preventDefault(); const r = li.getBoundingClientRect(), up = ev.clientY < r.top + r.height / 2;
          li.classList.toggle("drop-above", up); li.classList.toggle("drop-below", !up);
        };
        li.ondragleave = () => li.classList.remove("drop-above", "drop-below");
        li.ondrop = (ev) => {
          ev.preventDefault(); const r = li.getBoundingClientRect(), up = ev.clientY < r.top + r.height / 2;
          li.classList.remove("drop-above", "drop-below");
          try { dropLayer(JSON.parse(ev.dataTransfer.getData("text/x-mxb-layer")), key, up); } catch (er) { /* ignore */ }
        };
        ul.appendChild(li); count++;
      });
    });
    $("#tree-count").textContent = count ? "(" + count + ")" : "";
  }

  // ---- layout mode per dialog: automatic (the theme's Flexbox / Grid) <-> free (x / y / w / h)
  function makeFree(n) {
    const b = bridge(), d = S.dialogs[n]; if (!b || !d || !b.getRendered) return;
    if (shapeW() !== 1600) { status("Set Window to 16:9 first - free positions are in the 1600 x 900 template"); return; }
    const t = parse(d.html), items = Array.from(t.content.querySelectorAll("[data-ed-id][item]"));
    const boxes = {}; b.getRendered(items.map((e) => ({ dlg: n, id: e.dataset.edId }))).forEach((r) => { boxes[r.id] = r; });
    const out = [];
    items.forEach((e) => {
      const r = boxes[e.dataset.edId]; if (!r || r.w < 1 || r.h < 1) return;   // (not on this page: no place, not written)
      const c = e.cloneNode(true);
      c.className = Array.from(e.classList).filter((x) => !/^mxl-/.test(x)).join(" "); if (!c.className) c.removeAttribute("class");
      c.removeAttribute("data-ed-id");
      const keep = styleMap(e); ["--ww", "--hh", "--x", "--y", "--w", "--h", "margin-top", "align-self", "margin-left", "margin"].forEach((k) => delete keep[k]);
      keep["--x"] = Math.round(r.x); keep["--y"] = Math.round(r.y); keep["--w"] = Math.round(r.w); keep["--h"] = Math.round(r.h);
      c.setAttribute("style", styleStr(keep));
      out.push(c.outerHTML);
    });
    if (!out.length) { status("Nothing to place on this page"); return; }
    remember("Free layout of " + n);
    d.html = withIds("<!-- layout: free - every element at its own position (x / y / w / h of the 1600 x 900 template) -->\n" + out.join("\n"));
    refreshAll(); status("Free layout of " + n + ": " + out.length + " elements keep their places - drag them, set X / Y / W / H");
  }
  function makeAutomatic(n) {
    const d = S.dialogs[n]; if (!d) return;
    if (isModified(d) && !confirm("Back to the theme's automatic layout of " + n + "? Your changes to this dialog are dropped.")) return;
    remember("Automatic layout of " + n);
    d.html = d.orig; refreshAll(); status("The theme's layout of " + n);
  }

  // ------------------------------------------------------------------ inspector
  function field(name, value, opts) {
    const row = document.createElement("div"); row.className = "field";
    const lab = document.createElement("span"); lab.textContent = name; lab.title = name; row.appendChild(lab);
    const box = document.createElement("div"); box.className = "val"; row.appendChild(box);
    let input;
    if (opts && opts.choices) {
      input = document.createElement("select");
      ["", ...(value && opts.choices.indexOf(value) < 0 ? [value] : []), ...opts.choices].forEach((c) => { const o = document.createElement("option"); o.value = c; o.textContent = c || "(game value)"; input.appendChild(o); });
      input.value = value || "";
    } else {
      input = document.createElement("input"); input.type = "text"; input.value = value == null ? "" : value; input.spellcheck = false;
      if (opts && opts.list) input.setAttribute("list", opts.list);
    }
    box.appendChild(input);
    if (opts && opts.color) {
      const c = document.createElement("input"); c.type = "color";
      const hex = /^#([0-9a-f]{6})/i.exec(value || ""); c.value = hex ? "#" + hex[1] : "#000000";
      c.oninput = () => { const alpha = /^#[0-9a-f]{6}([0-9a-f]{2})$/i.exec(input.value); input.value = c.value + (alpha ? alpha[1] : ""); input.onchange(); };
      box.appendChild(c);
    }
    if (opts && opts.removable) { const x = document.createElement("button"); x.className = "x"; x.textContent = "x"; x.title = "Remove attribute"; x.onclick = () => opts.onchange(null); box.appendChild(x); }
    if (opts && opts.changed) row.classList.add("changed");
    input.onchange = () => opts.onchange(input.value);
    return row;
  }
  // ---- Layout (flow themes): what Flexbox / Grid need - the element's size and spacing, a container's direction, gap and alignment.
  // Sizes in template pixels (1 = one pixel of the 1600 x 900 template, scaled with the window); empty = as the theme has it.
  const TPX = (v) => (v === "" || v == null ? "" : /^-?[\d.]+$/.test(String(v).trim()) ? "calc(" + String(v).trim() + " * var(--u))" : String(v).trim());
  const fromTpx = (v) => { const mm = /^calc\(\s*(-?[\d.]+)\s*\*\s*var\(--u\)\s*\)$/.exec(v || ""); return mm ? mm[1] : (v || ""); };
  function setStyleProps(props, labelText) {
    remember(labelText);
    withEl(sel.dlg, sel.id, (e) => { const mm = styleMap(e); Object.keys(props).forEach((k) => { if (props[k] === "" || props[k] == null) delete mm[k]; else mm[k] = props[k]; }); e.setAttribute("style", styleStr(mm)); });
  }
  function layoutFields(el, m) {
    const wrap = document.createElement("div"); wrap.className = "layout-box";
    const h = document.createElement("h4"); h.textContent = "Layout"; wrap.appendChild(h);
    const note = document.createElement("p"); note.className = "muted";
    note.textContent = el.classList.contains("mxl-screen") ? "The screen of this dialog: title bar, body and bottom bar of the page." :
      "Placed by its container: drag it in the preview to move it between its neighbours. Sizes and gaps in template pixels.";
    wrap.appendChild(note);
    const cs = (() => { const b = bridge(), w = $("#preview").contentWindow; try { const live = w.document.querySelector('.g-dlg[data-name="' + sel.dlg + '" i] [data-ed-id="' + sel.id + '"]'); return live ? w.getComputedStyle(live) : null; } catch (e) { return null; } })();
    const isBox = cs && (cs.display.indexOf("flex") >= 0 || cs.display.indexOf("grid") >= 0);
    const add = (name, value, opts) => wrap.appendChild(field(name, value, opts));
    if (el.classList.contains("mxl-i")) {
      add("Width (template px)", m["--ww"] || "", { onchange: (v) => setStyleProps({ "--ww": v }, "Set width of " + label(el)) });
      add("Height (template px)", m["--hh"] || "", { onchange: (v) => setStyleProps({ "--hh": v }, "Set height of " + label(el)) });
    } else if (!el.classList.contains("mxl-screen")) {
      add("Width", fromTpx(m.width), { onchange: (v) => setStyleProps({ width: TPX(v) }, "Set width of " + label(el)) });
      add("Height", fromTpx(m.height), { onchange: (v) => setStyleProps({ height: TPX(v) }, "Set height of " + label(el)) });
    }
    if (!el.classList.contains("mxl-screen")) {
      const grow = el.classList.contains("mxl-grow");
      add("Fill the free room", grow ? "yes" : "no", { choices: ["yes", "no"], onchange: (v) => { remember("Fill of " + label(el)); withEl(sel.dlg, sel.id, (e) => e.classList.toggle("mxl-grow", v === "yes")); } });
      add("Margin (top right bottom left)", ["margin-top", "margin-right", "margin-bottom", "margin-left"].map((k) => fromTpx(m[k]) || "0").join(" "), { onchange: (v) => {
        const a = String(v || "").trim().split(/\s+/); const g = (i) => (a[i] === undefined || a[i] === "0" ? "" : TPX(a[i]));
        setStyleProps({ "margin-top": g(0), "margin-right": g(1), "margin-bottom": g(2), "margin-left": g(3) }, "Set margin of " + label(el)); } });
      add("Align in its row / column", m["align-self"] || "", { choices: ["start", "center", "end", "stretch"], onchange: (v) => setStyleProps({ "align-self": v }, "Align " + label(el)) });
    }
    if (isBox) {
      const h2 = document.createElement("h4"); h2.textContent = "Its content (" + (cs.display.indexOf("grid") >= 0 ? "grid" : "flex") + ")"; wrap.appendChild(h2);
      if (cs.display.indexOf("flex") >= 0) add("Direction", m["flex-direction"] || "", { choices: ["row", "column", "row-reverse", "column-reverse"], onchange: (v) => setStyleProps({ "flex-direction": v }, "Direction of " + label(el)) });
      add("Gap (template px)", fromTpx(m.gap), { onchange: (v) => setStyleProps({ gap: TPX(v) }, "Gap of " + label(el)) });
      add("Spread (main axis)", m["justify-content"] || "", { choices: ["start", "center", "end", "space-between", "space-around", "space-evenly"], onchange: (v) => setStyleProps({ "justify-content": v }, "Spread of " + label(el)) });
      add("Align (cross axis)", m["align-items"] || "", { choices: ["start", "center", "end", "stretch", "baseline"], onchange: (v) => setStyleProps({ "align-items": v }, "Align content of " + label(el)) });
      add("Padding (template px)", fromTpx(m.padding), { onchange: (v) => setStyleProps({ padding: String(v || "").trim().split(/\s+/).filter(Boolean).map(TPX).join(" ") }, "Padding of " + label(el)) });
      if (cs.display.indexOf("flex") >= 0) add("Wrap", m["flex-wrap"] || "", { choices: ["nowrap", "wrap"], onchange: (v) => setStyleProps({ "flex-wrap": v }, "Wrap of " + label(el)) });
    }
    return wrap;
  }
  function showInspector() {
    renderKinds();   // (Global styles tab: marks the values of the selected element)
    $("#align-bar").classList.toggle("off", !selection.length);
    if (selection.length > 1) { showMulti(); return; }
    $("#multi-note").hidden = true; $("#insp-content").parentNode.hidden = false; $("#btn-reset-el").hidden = false;
    const has = !!(sel && getEl(sel.dlg, sel.id));
    $("#inspector").hidden = !has; $("#inspector-empty").hidden = has;
    if (!has) { $("#html-view").value = ""; return; }
    const el = getEl(sel.dlg, sel.id), orig = getEl(sel.dlg, sel.id, "orig"), item = el.getAttribute("item");
    const types = pageItems(), type = item ? types[Object.keys(types).find((k) => k.toLowerCase() === item.toLowerCase())] : null;
    $("#insp-title").textContent = label(el);
    const li = layerInfo(sel); $("#insp-layer").textContent = li ? li.pos + " / " + li.count : "";
    $("#insp-sub").textContent = item && SCRIPTED.test(item) ? "Scripted area in " + sel.dlg + " - MXB-UI lays its content out inside it (position and size are yours)"
      : item ? "Game element (" + (TYPE_NAMES[type] || el.tagName.toLowerCase()) + ") in " + sel.dlg : "Own element in " + sel.dlg;
    const kd = item && kindOf(el, type), kl = $("#insp-kind"), sc = kd ? scopeOf(kd, sel.dlg) : null;
    kl.hidden = !item;
    if (item && !kd) kl.innerHTML = "No global style for this kind of element (images, pictures, monitors).";
    if (kd) { const inMenu = sc.scope === "menu", inSet = sc.scope === "pages", inArea = sc.scope === "area";
      const own = Object.keys(elementOverrides(sel.dlg, sel.id)).length;
      kl.innerHTML = "Style: inherits <b>" + KINDS[kd].label + "</b> (" + (inMenu ? "this menu" : inSet ? "these pages" : inArea ? "this area" : sc.scope === "modal" ? "all modals" : Object.keys(S.kinds[kd] || {}).length ? "all menus" : "theme") + ")" + (own ? "; " + own + " own value" + (own > 1 ? "s" : "") + " of this element win" : "") + "<br>";
      const b = document.createElement("button"); b.className = "kind-edit"; b.textContent = "Edit global styles for this type (" + KINDS[kd].label + ")";
      b.title = "Opens the Global styles tab for this kind of element; the values that affect the selected element are marked";
      b.onclick = () => openKind(kd, sc.scope, sc.idx); kl.appendChild(b); }
    const m = styleMap(el), flow = isFlowEl(el) || el.classList.contains("mxl-screen");
    $("#insp-xywh").hidden = flow; document.querySelector(".layer-row").hidden = flow;
    ["x", "y", "w", "h"].forEach((k) => { const i = $("#insp-" + k); i.value = m["--" + k] || ""; i.onchange = () => { remember("Set " + k.toUpperCase() + " of " + label(el)); setVars(sel.dlg, sel.id, { [k]: parseFloat(i.value) }); }; });
    const box = $("#insp-fields"); box.innerHTML = "";
    if (flow) box.appendChild(layoutFields(el, m));
    const set = (name) => (v) => { remember("Change " + name + " of " + label(el)); withEl(sel.dlg, sel.id, (e) => { if (v === null || (v === "" && !ENUMS[name])) e.removeAttribute(name); else if (v === "" ) e.removeAttribute(name); else e.setAttribute(name, v); }); };
    // own elements: action / value helpers first
    if (!item) {
      const items = Object.keys(types).sort();
      let dl = $("#dl-items"); if (!dl) { dl = document.createElement("datalist"); dl.id = "dl-items"; document.body.appendChild(dl); }
      dl.innerHTML = items.map((n) => '<option value="' + n + '">' + (TYPE_NAMES[types[n]] || "") + "</option>").join("");
      if (el.hasAttribute("mx-act") || el.hasAttribute("mx-item")) {
        box.appendChild(field("mx-item (target)", el.getAttribute("mx-item"), { list: "dl-items", onchange: set("mx-item") }));
        const tt = types[items.find((n) => n.toLowerCase() === (el.getAttribute("mx-item") || "").toLowerCase())];
        box.appendChild(field("mx-act (action)", el.getAttribute("mx-act"), { choices: ACTIONS[tt] || ["click", "select", "set", "inc", "dec", "pick", "step", "commit"], onchange: set("mx-act") }));
        box.appendChild(field("mx-value", el.getAttribute("mx-value"), { onchange: set("mx-value") }));
      }
      if (el.hasAttribute("mx-text")) box.appendChild(field("mx-text (shows)", el.getAttribute("mx-text"), { list: "dl-items", onchange: set("mx-text") }));
      if (el.tagName === "IMG") box.appendChild(field("src (image URL)", el.getAttribute("src"), { onchange: set("src") }));
      box.appendChild(field("class", el.getAttribute("class"), { onchange: set("class") }));
      const extra = Object.assign({}, m); ["--x", "--y", "--w", "--h"].forEach((k) => delete extra[k]);
      box.appendChild(field("style (extra)", styleStr(extra), { onchange: (v) => { remember("Change style of " + label(el)); withEl(sel.dlg, sel.id, (e) => {
        const mm = styleMap(e), keep = {}; ["--x", "--y", "--w", "--h"].forEach((k) => { if (mm[k]) keep[k] = mm[k]; });
        (v || "").split(";").forEach((p) => { const i = p.indexOf(":"); if (i > 0) keep[p.slice(0, i).trim()] = p.slice(i + 1).trim(); });
        e.setAttribute("style", styleStr(keep)); }); } }));
    }
    // all other attributes (game .mnu translation)
    Array.from(el.attributes).forEach((a) => {
      if (["item", "style", "data-ed-id", "class", "mx-item", "mx-act", "mx-value", "mx-text", "src", "mx-free"].includes(a.name)) return;
      const ov = orig ? orig.getAttribute(a.name) : null;
      box.appendChild(field(a.name, a.value, { color: COLOR_ATTRS.test(a.name), choices: ENUMS[a.name], changed: ov !== a.value, removable: !ENUMS[a.name], onchange: set(a.name) }));
    });
    Object.keys(ENUMS).forEach((k) => { if (item && !el.hasAttribute(k) && ["arrows", "align"].includes(k)) box.appendChild(field(k, "", { choices: ENUMS[k], onchange: set(k) })); });
    if (el.tagName === "MX-SLIDER") {   // slider value input (themes with --slider-input: value)
      let dl = $("#dl-items"); if (!dl) { dl = document.createElement("datalist"); dl.id = "dl-items"; document.body.appendChild(dl); }
      dl.innerHTML = Object.keys(types).sort().map((n) => '<option value="' + n + '">' + (TYPE_NAMES[types[n]] || "") + "</option>").join("");
      if (!el.hasAttribute("value-input")) box.appendChild(field("value-input", "", { choices: ENUMS["value-input"], onchange: set("value-input") }));
      if (!el.hasAttribute("value-text")) box.appendChild(field("value-text (shows the value)", "", { list: "dl-items", onchange: set("value-text") }));
    }
    renderStates(el, item, type);
    const c = $("#insp-content"); c.value = el.innerHTML.trim();
    c.onchange = () => { remember("Change content of " + label(el)); withEl(sel.dlg, sel.id, (e) => { e.innerHTML = c.value; }); };
    $("#btn-reset-el").disabled = !orig;
    $("#btn-delete-el").textContent = item ? "Hide element" : "Delete element";
    $("#html-view").value = strip(S.dialogs[sel.dlg].html);
  }

  // ------------------------------------------------------------------ states (CSS instead of textures)
  // Every state sprite (button1/2/3, check1/2 ...) can be a CSS background instead of an image:
  //   all elements:      --sprite-<name> / --frame-<name> / --round-<name> in :root (S.vars)
  //   only this element: --bg1..3 / --frame1..3 / --round on the element (S.local, see localCss)
  const normSprite = (s) => String(s || "").toLowerCase().replace(/\.tga$/, "");
  function spriteGroups(el) {
    const groups = [], tri = ["sprite1", "sprite2", "sprite3"].map((a) => el.getAttribute(a)).filter(Boolean).map(normSprite);
    if (tri.length) groups.push({ attr: "sprite", names: tri, main: true });
    Array.from(el.attributes).forEach((a) => {
      if (/^sprite\d$/.test(a.name) || !/sprite|^knob$|^track$|^arrow-|^scroll-/.test(a.name)) return;
      const n = a.value.split(/\s+/).filter(Boolean).map(normSprite); if (n.length) groups.push({ attr: a.name, names: n });
    });
    return groups;
  }
  function stateLabels(type, n) {
    if (type === 5 || type === 6) return ["Off", "On"];
    if (type === 2) return ["Normal", "Active"];
    return ["Normal", "Mouse over", "Pressed"].slice(0, Math.max(n, 1));
  }
  function varVal(v) { return S.vars[v] !== undefined ? S.vars[v] : (baseVars.defaults || {})[v]; }
  function stateInput(value, placeholder, onchange) {
    const w = document.createElement("span"); w.className = "st-in";
    const t = document.createElement("input"); t.type = "text"; t.value = value || ""; t.placeholder = placeholder; t.spellcheck = false;
    const c = document.createElement("input"); c.type = "color";
    const hex = /^#([0-9a-f]{6})/i.exec(value || ""); c.value = hex ? "#" + hex[1] : "#808080";
    c.oninput = () => { t.value = c.value; }; c.onchange = () => onchange(c.value);
    t.onchange = () => onchange(t.value.trim());
    w.appendChild(c); w.appendChild(t); return w;
  }
  const scopeUi = {};   // "dialog|sprite" -> "menu": the scope chosen before a value is set
  function renderStates(el, item, type) {
    const box = $("#insp-states"); box.innerHTML = "";
    const groups = spriteGroups(el); if (!groups.length) { box.hidden = true; return; }
    box.hidden = false;
    const kd = item && kindOf(el, type), key = sel.dlg + "|" + (item || ""), local = S.local[key], dlg = sel.dlg;
    // Elements of a kind (buttons, tabs ...): this section is for THIS element only; the look of all of them is set in
    // Global styles (one place - the same values were editable in two places before). Old projects that already set
    // sprite-wide values keep the old choice.
    const legacy = (g) => g.names.some((n) => ["--sprite-", "--frame-", "--round-"].some((pf) => S.vars[pf + n] !== undefined || (S.scoped[dlg] && S.scoped[dlg][pf + n] !== undefined)));
    const h = document.createElement("h4"); h.textContent = kd ? "States of this element (CSS instead of textures)" : "States (CSS instead of textures)"; box.appendChild(h);
    if (kd) { const note = document.createElement("p"); note.className = "muted"; note.innerHTML = "Only for this element. For all " + KINDS[kd].label.toLowerCase() + ": "; const gb = document.createElement("button"); gb.textContent = "Global styles"; gb.onclick = () => { const sc = scopeOf(kd, dlg); openKind(kd, sc.scope, sc.idx); }; note.appendChild(gb); box.appendChild(note); }
    const ensure = () => (S.local[key] = S.local[key] || { bg: [], frame: [] });
    const scopedVars = () => (S.scoped[dlg] = S.scoped[dlg] || {});
    groups.forEach((g) => {
      const elemOnly = !!(kd && g.main && !legacy(g)), only = g.main && item && (!!local || elemOnly), sec = document.createElement("div"); sec.className = "states";
      const vnames = (n) => ["--sprite-" + n, "--frame-" + n, "--round-" + n];
      const inMenu = !only && (scopeUi[dlg + "|" + g.names[0]] === "menu" || g.names.some((n) => vnames(n).some((v) => S.scoped[dlg] && S.scoped[dlg][v] !== undefined)));
      const head = document.createElement("div"); head.className = "st-head";
      head.innerHTML = "<b>" + (g.main ? "Surface" : g.attr) + "</b> <code>" + g.names.join(" ") + "</code>";
      // where the change applies: every menu (theme variables), this menu (the same variables on this dialog), this element
      const scopeSel = document.createElement("select"); scopeSel.title = "Where the change applies";
      [["all", "Applies globally (all menus)"], ["menu", "Only this menu"]].concat(g.main && item ? [["element", "Only this element"]] : []).forEach(([v, t]) => {
        const o = document.createElement("option"); o.value = v; o.textContent = t; scopeSel.appendChild(o); });
      scopeSel.value = only ? "element" : inMenu ? "menu" : "all";
      if (elemOnly) scopeSel.hidden = true;
      scopeSel.onchange = () => {
        remember("States: " + scopeSel.options[scopeSel.selectedIndex].text);
        const v = scopeSel.value;
        if (v !== "element") delete S.local[key];
        if (v !== "menu") { g.names.forEach((n) => vnames(n).forEach((x) => { if (S.scoped[dlg]) delete S.scoped[dlg][x]; })); delete scopeUi[dlg + "|" + g.names[0]]; }
        if (v === "element") S.local[key] = { bg: [], frame: [] };
        if (v === "menu") scopeUi[dlg + "|" + g.names[0]] = "menu";
        refreshAll();
      };
      head.appendChild(scopeSel);
      sec.appendChild(head);
      const labels = g.main ? stateLabels(type, g.names.length) : g.names.map((n, i) => g.names.length > 1 ? "State " + (i + 1) : "Normal");
      const grid = document.createElement("div"); grid.className = "st-grid";
      grid.innerHTML = "<span></span><span>Background</span><span>Frame</span>";
      g.names.forEach((n, i) => {
        const lab = document.createElement("span"); lab.textContent = labels[i] || n; lab.title = n; grid.appendChild(lab);
        if (only) {
          const o = S.local[key] || { bg: [], frame: [] };
          grid.appendChild(paintInput(o.bg[i], "(like the theme)", true, (v) => { remember("States: background"); ensure().bg[i] = v; refreshAll(); }));
          grid.appendChild(stateInput(o.frame[i], "none", (v) => { remember("States: frame"); ensure().frame[i] = v; refreshAll(); }));
        } else if (inMenu) {   // this menu: the theme's value is the placeholder
          const bv = "--sprite-" + n, fv = "--frame-" + n, sv = S.scoped[dlg] || {};
          const set = (v, val) => { remember("States (this menu): " + v); if (!val) delete scopedVars()[v]; else scopedVars()[v] = val; refreshAll(); };
          grid.appendChild(paintInput(sv[bv], varVal(bv) || "texture " + n + ".png", true, (val) => set(bv, val)));
          grid.appendChild(stateInput(sv[fv], varVal(fv) || "none", (val) => set(fv, val)));
        } else {
          const bv = "--sprite-" + n, fv = "--frame-" + n, cur = varVal(bv);
          const set = (v, val) => { remember("States: " + v); if (!val) delete S.vars[v]; else S.vars[v] = val; refreshAll(); renderVars(); };
          grid.appendChild(paintInput(cur, "texture " + n + ".png", true, (val) => set(bv, val)));
          grid.appendChild(stateInput(varVal(fv), "none", (val) => set(fv, val)));
        }
      });
      sec.appendChild(grid);
      const foot = document.createElement("div"); foot.className = "st-foot";
      const rl = document.createElement("label"); rl.textContent = "Corner radius ";
      const r = document.createElement("input"); r.type = "text"; r.spellcheck = false; r.placeholder = "e.g. 6 (template px)";
      const rv = only ? (S.local[key] || {}).round : inMenu ? (S.scoped[dlg] || {})["--round-" + g.names[0]] : varVal("--round-" + g.names[0]);
      const m = /^calc\(\s*([\d.]+)\s*\*\s*var\(--u\)\s*\)$/.exec(rv || ""); r.value = m ? m[1] : (rv || "");
      r.onchange = () => { remember("States: corner radius"); const v = r.value.trim(), css = /^[\d.]+$/.test(v) ? "calc(" + v + " * var(--u))" : v;
        if (only) ensure().round = css;
        else if (inMenu) g.names.forEach((n) => { if (css) scopedVars()["--round-" + n] = css; else delete scopedVars()["--round-" + n]; });
        else g.names.forEach((n) => { if (css) S.vars["--round-" + n] = css; else delete S.vars["--round-" + n]; });
        refreshAll(); renderVars(); };
      rl.appendChild(r); foot.appendChild(rl);
      const reset = document.createElement("button"); reset.textContent = only ? "Remove this element's states" : inMenu ? "Remove this menu's states" : "Back to textures";
      reset.title = only ? "Remove the overrides of this element" : "Remove your CSS colors for these sprites (the base theme decides again)";
      reset.onclick = () => { remember("States: reset");
        if (only) delete S.local[key];
        else if (inMenu) g.names.forEach((n) => vnames(n).forEach((x) => delete scopedVars()[x]));
        else g.names.forEach((n) => { delete S.vars["--sprite-" + n]; delete S.vars["--frame-" + n]; delete S.vars["--round-" + n]; });
        refreshAll(); renderVars(); };
      foot.appendChild(reset); sec.appendChild(foot);
      if (!only) { const note = document.createElement("p"); note.className = "muted"; note.textContent = inMenu ? "Applies to the elements using these sprites in " + dlg + " only. Empty = like all menus." : "Applies to every element using these sprites. Empty = texture (or the base theme's color)."; sec.appendChild(note); }
      box.appendChild(sec);
    });
  }

  // ------------------------------------------------------------------ global element styles
  // One definition per kind of element (buttons, dropdowns, check boxes ...): colors per state, surfaces (color or
  // picture), frame, rounding, font, text size / alignment / offset, height. Every element of that kind inherits it -
  // in every menu (S.kinds) or only in one menu (S.kindsMenu[dialog]). An element still wins with its own values:
  // attributes changed in the inspector and "Only this element" states (more specific CSS, see kindsCss).
  // Values are CSS: colors "#rrggbb(aa)", surfaces also url("game:img/ui/x.png") / url("theme:img/x.png").
  const PAINT = "paint", COLOR = "color";
  const KINDS = {
    button: { label: "Buttons", sel: '.w-button:is([data-sprite="button1"], [data-sprite="w_button1"], [data-sprite="r_button1"])', lbl: " > .lbl", round: [""],
      note: "Boxed text buttons (Dock, Close, Back to own view ...). Icon buttons and the menu texts are not included.",
      slots: [["Text", COLOR, "", ["--text1"]], ["Text: mouse over", COLOR, "", ["--text2"]], ["Text: pressed / on", COLOR, "", ["--text3"]],
        ["Surface", PAINT, "", ["--bg1"]], ["Surface: mouse over", PAINT, "", ["--bg2"]], ["Surface: pressed / on", PAINT, "", ["--bg3"]],
        ["Frame", COLOR, "", ["--frame1"]], ["Frame: mouse over", COLOR, "", ["--frame2"]], ["Frame: pressed / on", COLOR, "", ["--frame3"]]] },
    tab: { label: "Tabs", sel: ".w-tab", lbl: " > .lbl", round: [""],
      slots: [["Text", COLOR, "", ["--text1", "--text2"]], ["Text: active", COLOR, "", ["--text3"]],
        ["Surface", PAINT, "", ["--bg1"]], ["Surface: active", PAINT, "", ["--bg2"]]] },
    pull: { label: "Dropdowns", sel: ".w-pull", lbl: " .value > .lbl", round: ["", " > .value"],
      slots: [["Text", COLOR, " > .value", ["--text1"]], ["Field", COLOR, "", ["--back"]],
        ["Opener (arrow)", PAINT, " > .arrow", ["--bg1"]], ["Opener: open", PAINT, " > .arrow", ["--bg2"]],
        ["List background", COLOR, "", ["--drop-back"]], ["List text", COLOR, "", ["--drop-text1"]], ["List text: highlighted", COLOR, "", ["--drop-text2"]]] },
    spin: { label: "Spinners (arrow fields)", sel: ".w-spin", lbl: " .spin-text > .lbl", round: [""],
      slots: [["Text", COLOR, " .spin-text", ["--text1"]], ["Field", PAINT, "", ["background"]],
        ["Arrow left", PAINT, " > .sub-btn.b1", ["--bg1"]], ["Arrow left: mouse over", PAINT, " > .sub-btn.b1", ["--bg2"]], ["Arrow left: pressed", PAINT, " > .sub-btn.b1", ["--bg3"]],
        ["Arrow right", PAINT, " > .sub-btn.b2", ["--bg1"]], ["Arrow right: mouse over", PAINT, " > .sub-btn.b2", ["--bg2"]], ["Arrow right: pressed", PAINT, " > .sub-btn.b2", ["--bg3"]]] },
    check: { label: "Check boxes", sel: ".w-check:not(.w-radio)", lbl: " > .lbl", round: [" .box"],
      slots: [["Text", COLOR, "", ["--text1"]], ["Box: off", PAINT, " .box", ["--bg1"]], ["Box: on", PAINT, " .box", ["--bg2"]]] },
    radio: { label: "Radio buttons", sel: ".w-radio", lbl: " > .lbl", round: [" .box"],
      slots: [["Text", COLOR, "", ["--text1"]], ["Box: off", PAINT, " .box", ["--bg1"]], ["Box: on", PAINT, " .box", ["--bg2"]]] },
    slider: { label: "Sliders", sel: ".w-slider", lbl: null, round: [" .track", " .knob"],
      slots: [["Track", PAINT, " .track", ["--bg1"]], ["Knob", PAINT, " .knob", ["--bg1"]],
        ["Arrow left", PAINT, " > .sub-btn.b1", ["--bg1"]], ["Arrow right", PAINT, " > .sub-btn.b2", ["--bg1"]]] },
    edit: { label: "Input fields", sel: ".w-edit", lbl: " .lbl", round: [""],
      slots: [["Text", COLOR, "", ["--text1"]], ["Text: typing", COLOR, "", ["--text2"]], ["Field", COLOR, "", ["--back"]]] },
    list: { label: "Lists / tables", sel: ".w-list", lbl: null, round: [""],
      slots: [["Text", COLOR, "", ["--text1"]], ["Text 2 (second color)", COLOR, "", ["--text2"]], ["Text: selected", COLOR, "", ["--text3"]],
        ["Background", COLOR, "", ["--back"]], ["Header background", COLOR, "", ["--head-back"]], ["Header text", COLOR, "", ["--head-text1"]]] },
    text: { label: "Texts and headings", sel: ".w-text", lbl: " > .lbl", round: [""],
      note: "All labels; headings are texts with a background.",
      slots: [["Text", COLOR, "", ["--text1"]], ["Background", COLOR, "", ["--back"]]] },
    menubtn: { label: "Menu texts / icon buttons", sel: '.w-button:not([data-sprite="button1"]):not([data-sprite="w_button1"]):not([data-sprite="r_button1"])', lbl: " > .lbl", round: [""],
      note: "Buttons that are not boxed: the big texts of the main menu (Testing, Race ...), bottom bar texts (Back, Done), icon buttons.",
      slots: [["Text", COLOR, "", ["--text1"]], ["Text: mouse over", COLOR, "", ["--text2"]], ["Text: pressed / on", COLOR, "", ["--text3"]],
        ["Surface", PAINT, "", ["--bg1"]], ["Surface: mouse over", PAINT, "", ["--bg2"]], ["Surface: pressed / on", PAINT, "", ["--bg3"]]] },
    darkbox: { label: "Boxes and bars", sel: ".w-dark", lbl: null, round: [""],
      note: "Dark/light boxes and bars behind texts (e.g. the bottom bar, list backgrounds).",
      slots: [["Color", COLOR, "", ["--back"]]] },
    panel: { label: "Panels (dialog surfaces)", sel: ".w-bitmap.panel", lbl: null, round: [""],
      slots: [["Surface", PAINT, "", ["background"]], ["Frame", COLOR, "", ["box-shadow"]]] }
  };
  const KIND_OF_TYPE = { 12: "darkbox", 1: "button", 2: "tab", 3: "spin", 4: "slider", 5: "check", 6: "radio", 7: "edit", 8: "list", 9: "pull", 10: "text", 11: "panel" };
  // which kind an element of the editor belongs to (null: none, e.g. icon buttons)
  function kindOf(el, type) {
    const k = KIND_OF_TYPE[type]; if (!k) return null;
    const sp = normSprite(el.getAttribute("sprite1") || "");
    if (k === "button" && !/^(button1|w_button1|r_button1)$/.test(sp)) return "menubtn";
    if (k === "panel" && !/^dialog\d+x\d+t?$/.test(normSprite(el.getAttribute("sprite") || sp))) return null;
    return k;
  }
  const u = (v) => /^-?[\d.]+$/.test(String(v).trim()) ? "calc(" + String(v).trim() + " * var(--u))" : String(v).trim();
  const q = (s) => '"' + String(s).replace(/["\\]/g, "") + '" i';
  const ALIGN_CSS = { left: "left: calc(6 * var(--u)) !important; right: auto !important; transform: none !important;",
    center: "left: 50% !important; right: auto !important; transform: translateX(-50%) !important;",
    right: "right: calc(6 * var(--u)) !important; left: auto !important; transform: none !important;" };
  function kindRules(prefix, kind, o) {
    const K = KINDS[kind], rules = {}, add = (sel, d) => { (rules[sel] = rules[sel] || []).push(d); };
    // :where = no specificity: the element's own values (inspector, "Only this element") always win
    const bases = [":where(" + prefix + ".g-item" + K.sel + ")"];
    // in modals the bar buttons (OK, Cancel, Join ... without a box of their own) are the buttons of the modal as well
    if (kind === "button" && /mx-popup/.test(prefix)) bases.push(":where(" + prefix + ".pop-buttons .g-item.w-button)");
    bases.forEach((base) => {
      K.slots.forEach(([, t, sub, vars], i) => {
        const v = o["s" + i]; if (!v) return;
        vars.forEach((name) => add(base + sub, name === "box-shadow" ? "box-shadow: inset 0 0 0 calc(2 * var(--u)) " + v + " !important;" : name + ": " + v + " !important;"));
      });
      if (o.round !== undefined && o.round !== "") K.round.forEach((sub) => add(base + sub, "--round: " + u(o.round) + " !important; border-radius: " + u(o.round) + " !important;"));
      if (K.lbl) {
        const L = base + K.lbl;
        if (o.font) add(L, "font-family: " + o.font + " !important;");
        if (o.size) add(L, "font-size: " + u(o.size) + " !important; line-height: " + u(o.size) + " !important;");
        if (ALIGN_CSS[o.align]) add(L, ALIGN_CSS[o.align]);
        if (o.offset) add(L, "translate: 0 " + u(o.offset) + " !important;");
      }
    });
    if (o.height) {   // the placeholder of the template: new height, centred on the old one (--y / --h = template pixels)
      const H = parseFloat(o.height);
      if (H > 0) add(prefix + ".tpl [item]:has(> .g-item" + K.sel + ")", "top: round(calc((var(--y) + (var(--h) - " + H + ") / 2) * var(--u)), 1px) !important; height: calc(" + H + " * var(--u)) !important;");
    }
    return Object.keys(rules).map((s) => s + " { " + rules[s].join(" ") + " }").join("\n");
  }
  // element attributes changed in the inspector beat the kind's values (same variable, more specific rule)
  const ATTR_VARS = { color1: "--text1", color2: "--text2", color3: "--text3", back: "--back", "head-back": "--head-back", "drop-back": "--drop-back",
    "drop-color1": "--drop-text1", "drop-color2": "--drop-text2" };
  function kindExceptions() {
    const out = [];
    Object.keys(S.dialogs).forEach((dn) => {
      const d = S.dialogs[dn]; if (!d || !d.orig || !isModified(d)) return;
      const cur = parse(d.html).content, org = parse(d.orig).content;
      Array.from(cur.children).forEach((el) => {
        const it = el.getAttribute("item"); if (!it) return;
        const o = org.querySelector('[item="' + it + '"]'), decl = [];
        Array.from(el.attributes).forEach((a) => {
          if (o && o.getAttribute(a.name) === a.value) return;
          const tag = el.tagName.toLowerCase(), sub = a.name === "color" ? (tag === "mx-spin" ? " .spin-text" : tag === "mx-dropdown" ? " > .value" : "") : "";
          if (a.name === "color") decl.push([sub, "--text1: " + a.value + " !important;"]);
          else if (ATTR_VARS[a.name]) decl.push(["", ATTR_VARS[a.name] + ": " + a.value + " !important;"]);
          else if (/^sprite[123]$/.test(a.name)) { const n = normSprite(a.value); decl.push(["", "--bg" + a.name.slice(-1) + ": var(--sprite-" + n + ', url("game:img/ui/' + n + '.png") center / 100% 100% no-repeat) !important;']); }
        });
        decl.forEach(([sub, dd]) => out.push(".g-dlg[data-name=" + q(dn) + "] .g-item[data-item=" + q(it) + "]" + sub + " { " + dd + " }"));
      });
    });
    return out.join("\n");
  }
  // values the element sets itself (they win over the global style): inspector attributes and "Only this element" states
  // -> { cssVariable | "round": { text, undo() } }
  function elementOverrides(dlg, id) {
    const out = {}, el = getEl(dlg, id), orig = getEl(dlg, id, "orig"); if (!el) return out;
    const item = el.getAttribute("item"); if (!item) return out;
    Array.from(el.attributes).forEach((a) => {
      if (orig && orig.getAttribute(a.name) === a.value) return;
      const v = a.name === "color" ? "--text1" : ATTR_VARS[a.name] || (/^sprite[123]$/.test(a.name) ? "--bg" + a.name.slice(-1) : null);
      if (v) out[v] = { text: a.value, undo: () => { remember("Element value back to global: " + a.name); withEl(dlg, id, (e) => { if (orig && orig.hasAttribute(a.name)) e.setAttribute(a.name, orig.getAttribute(a.name)); else e.removeAttribute(a.name); }); } };
    });
    const lo = S.local[dlg + "|" + item];
    if (lo) {
      (lo.bg || []).forEach((v, i) => { if (v) out["--bg" + (i + 1)] = { text: v, undo: () => { remember("Element value back to global"); lo.bg[i] = ""; refreshAll(); } }; });
      (lo.frame || []).forEach((v, i) => { if (v) out["--frame" + (i + 1)] = { text: v, undo: () => { remember("Element value back to global"); lo.frame[i] = ""; refreshAll(); } }; });
      if (lo.round) out.round = { text: lo.round, undo: () => { remember("Element value back to global"); lo.round = ""; refreshAll(); } };
    }
    return out;
  }
  // the selected element, if it is of the kind shown in the Global styles tab
  function kindFocus() {
    if (!sel || selection.length !== 1) return null;
    const el = getEl(sel.dlg, sel.id); if (!el || !el.getAttribute("item")) return null;
    const types = pageItems(), item = el.getAttribute("item"), type = types[Object.keys(types).find((k) => k.toLowerCase() === item.toLowerCase())];
    if (kindOf(el, type) !== kindSel) return null;
    return { dlg: sel.dlg, id: sel.id, title: label(el), ov: elementOverrides(sel.dlg, sel.id) };
  }
  function kindsCss() {
    const parts = [];
    Object.keys(S.kinds || {}).forEach((k) => { if (KINDS[k]) parts.push(kindRules("", k, S.kinds[k])); });
    Object.keys(S.kindsModal || {}).forEach((k) => { if (KINDS[k]) parts.push(kindRules(":is(.g-dlg.mx-popup, .g-dlg.mx-modal) ", k, S.kindsModal[k])); });   // every modal (popup layout of the runtime)
    Object.keys(S.kindsAreas || {}).forEach((a) => Object.keys(S.kindsAreas[a]).forEach((k) => { if (KINDS[k]) areaDialogs(a).forEach((dn) => parts.push(kindRules(".g-dlg[data-name=" + q(dn) + "] ", k, S.kindsAreas[a][k]))); }));
    Object.keys(S.kindsSets || {}).forEach((k) => (S.kindsSets[k] || []).forEach((st) => st.dialogs.forEach((dn) => { if (KINDS[k]) parts.push(kindRules(".g-dlg[data-name=" + q(dn) + "] ", k, st.o)); })));
    Object.keys(S.kindsMenu || {}).forEach((dn) => Object.keys(S.kindsMenu[dn]).forEach((k) => { if (KINDS[k]) parts.push(kindRules(".g-dlg[data-name=" + q(dn) + "] ", k, S.kindsMenu[dn][k])); }));
    const css = parts.filter(Boolean).join("\n");
    return css ? "/* ---- global element styles (editor: Global styles) ---- */\n" + css + "\n" + kindExceptions() + "\n" : "";
  }
  const hasKinds = () => Object.keys(S.kinds || {}).some((k) => Object.keys(S.kinds[k]).length) || Object.keys(S.kindsModal || {}).some((k) => Object.keys(S.kindsModal[k]).length) || Object.keys(S.kindsAreas || {}).some((a) => Object.keys(S.kindsAreas[a]).some((k) => Object.keys(S.kindsAreas[a][k]).length)) || Object.keys(S.kindsSets || {}).some((k) => (S.kindsSets[k] || []).length) || Object.keys(S.kindsMenu || {}).some((d) => Object.keys(S.kindsMenu[d]).length);

  // ---- the "Global styles" tab
  let kindSel = "button", kindScope = "all"; const setIdx = {};   // setIdx[kind]: the chosen "these pages" set
  const kindSets = () => (S.kindsSets[kindSel] = S.kindsSets[kindSel] || []);
  function newSet(dialogs) { kindSets().push({ dialogs: dialogs || [], o: {} }); setIdx[kindSel] = kindSets().length - 1; return kindSets()[setIdx[kindSel]]; }
  function curSet() { const a = kindSets(); return a[Math.min(setIdx[kindSel] || 0, a.length - 1)] || null; }
  const curArea = () => (page ? pageArea(page) : "");
  const areaDialogs = (a) => pages.filter((p) => pageArea(p) === a).map((p) => p.label.split(" - ").pop().toLowerCase()).filter((d, i, arr) => !HIDDEN_DIALOGS[d] && arr.indexOf(d) === i);
  const isModalDlg = (d) => pages.some((p) => p.modal && p.label.split(" - ").pop().toLowerCase() === d);
  function kindStore(create) {
    if (kindScope === "modal") {
      if (create) return (S.kindsModal[kindSel] = S.kindsModal[kindSel] || {});
      return S.kindsModal[kindSel] || {};
    }
    if (kindScope === "area") {
      const a = curArea(); if (!a) return {};
      if (create) { S.kindsAreas[a] = S.kindsAreas[a] || {}; return (S.kindsAreas[a][kindSel] = S.kindsAreas[a][kindSel] || {}); }
      return (S.kindsAreas[a] || {})[kindSel] || {};
    }
    if (kindScope === "pages") {
      let st = curSet(); if (!st) { if (!create) return {}; st = newSet(pageDialog() ? [pageDialog()] : []); }
      return st.o;
    }
    if (kindScope === "menu") {
      const dn = pageDialog(); if (!dn) return null;
      if (create) { S.kindsMenu[dn] = S.kindsMenu[dn] || {}; return (S.kindsMenu[dn][kindSel] = S.kindsMenu[dn][kindSel] || {}); }
      return (S.kindsMenu[dn] || {})[kindSel] || {};
    }
    if (create) return (S.kinds[kindSel] = S.kinds[kindSel] || {});
    return S.kinds[kindSel] || {};
  }
  function kindSet(prop, val) {
    remember("Global style: " + KINDS[kindSel].label + " " + prop);
    const o = kindStore(true); if (!o) return;
    if (val === "" || val == null) delete o[prop]; else o[prop] = val;
    refreshAll(); renderKinds();
  }
  function fontChoices() {
    const own = Object.keys(S.res.fonts || {}).filter((n) => S.res.fonts[n]).map((n) => ["var(--font-" + n + ")", "Your font: " + n]);
    return [["", "(like the theme)"]].concat(own, [['"Segoe UI", sans-serif', "Segoe UI"], ["Arial, sans-serif", "Arial"], ["Verdana, sans-serif", "Verdana"],
      ['"Trebuchet MS", sans-serif', "Trebuchet MS"], ["Consolas, monospace", "Consolas"], ["Impact, sans-serif", "Impact"]]);
  }
  // forms of theme variables (no kind of element): the layout of MXB-UI's plugin window / side menu (web/plugins-dialog.js) and
  // the look of ALL popups (--modal-*, web/base.css). Types: num = plain template px, len = px with a unit (a number becomes
  // calc(N * var(--u))), color, css = any CSS value, align.
  const MXW = [["--mxw-row", "Row height", "30", "num"], ["--mxw-label", "Label column (% of the width)", "42", "num"], ["--mxw-tab", "Tab height", "30", "num"],
    ["--mxw-pad", "Inner margin", "10", "num"], ["--mxw-width", "Width when docked", "440", "num"]];
  const POPW = [["--modal-min-w", "Width (standard)", "600", "num", "Box"], ["--modal-max-w", "Maximum width", "800", "num"], ["--modal-min-h", "Height (standard)", "200", "num"],
    ["--modal-pad", "Inner margin", "10", "num"], ["--modal-gap", "Gap: title / text / buttons", "10", "num"], ["--modal-line-gap", "Gap between text lines", "5", "num"], ["--modal-col-gap", "Form: label to field", "10", "num"],
    ["--modal-back", "Background", "like the dialogs", "color", "Surface"], ["--modal-round", "Corner radius", "like the dialogs", "len"], ["--modal-border", "Border", "e.g. 1px solid #444", "css"], ["--modal-shadow", "Shadow", "e.g. 0 8px 30px #000a", "css"],
    ["--modal-title-color", "Title color", "like the game", "color", "Text"], ["--modal-text-color", "Text color", "like the game", "color"],
    ["--modal-bar-back", "Bar background", "like the game", "color", "Buttons"], ["--modal-bar-round", "Bar corner radius", "0", "len"], ["--modal-single-back", "Bar with one button", "none", "css"],
    ["--modal-button-w", "Button width", "160", "num"], ["--modal-button-h", "Button height", "30", "num"], ["--modal-button-gap", "Gap between buttons", "10", "num"], ["--modal-button-align", "Button text", "like the game", "align"]];
  // mouse pointer and menu sounds of the theme (web/base.css, themes/original/theme.css, web/sound.js)
  const POINTW = [["--pointer-image", "Pointer picture", "the game's pointer", "pointer", "Mouse pointer"], ["--pointer-image-shadow", "Shadow picture", "the game's shadow (none = no shadow)", "pic"],
    ["--pointer-image-w", "Width", "18", "len"], ["--pointer-image-h", "Height", "18", "len"],
    ["--ui-sounds", "Menu sounds", "", "sounds", "Sounds"]];
  const VARFORMS = {
    popup: { label: "Modals (chassis)", defs: POPW, intro: "The chassis of every modal of the game and of MXB-UI - exit, errors, questions, password, profile, server info, save / export ... : a box with title, lines, form rows and a button bar. Sizes in template pixels. The elements inside (buttons, dropdowns, spinners ...) follow the global element styles; \"Only in modals\" in Global styles sets them for all modals at once. Pages: area Modals." },
    chat: { label: "Chat (Better chat / quick chat)", defs: [
        ["--bc-design", "Chat design of this theme (classic / modern)", "modern", "", "Better chat"],
        ["--bc-sys", "Server messages", "#ffd23f", "color"], ["--bc-bad", "Kick / ban / disqualification", "#ff5a4e", "color"],
        ["--bc-good", "Session / race starts", "#5be37a", "color"],
        ["--qc-back", "Background", "rgba(0, 0, 0, .5)", "color", "Quick chat"], ["--qc-accent", "Heading \"QUICK CHAT\"", "#ffffff", "color"],
        ["--qc-text", "Messages", "#ffffff", "color"]],
      intro: "The multiplayer chat of MXB-UI: the design the chat starts with in this theme (classic = like the game, modern = messages with their own background - the player can still change everything on the page Chat), the colours of server messages and the quick chat (gamepad). The pages under Riding online show them with sample riders." },
    pointer: { label: "Mouse pointer & menu sounds", defs: POINTW, intro: "The mouse pointer of the theme: a picture (the game's graphics or your own images - add them under Resources), its shadow and size in template pixels. The tip is the top left corner of the picture. \"MXB-UI pointer\" is the modern white arrow of mxbui-original and mxbui-dark. Menu sounds: the game's own samples, MXB-UI's modern sounds (short and soft) or none - in the game both are played by the game itself (Settings > Sound > UI). Try both in the test mode." },
    textpos: { label: "Text position (own fonts)", defs: [
        ["--text-valign", "Texts in their element (buttons, tabs, check boxes, bars, dropdown / spinner values)", "like the game", "align", "Position"],
        ["--button-pad-x", "Button texts: at least this far from the edge (template px)", "like the game", "num"]],
      intro: "For themes with their own font (not the game's pixel font): the game places its texts with offsets made for its pixel font - with another font they sit too high or too close to the edge. \"Top\" / \"Centre\" / \"Bottom\" put the letters themselves there (plain CSS: the text box is trimmed to the capital letters - works for every font you choose, nothing to adjust by hand; Top / Bottom keep 18 % of the height to the edge, theme variable --text-edge); the button margin keeps texts away from the edge. Themes in the game's font (original, original-html, mxbui-original) leave both as they are." },
    smart: { label: "Typeface & adaptive layout", defs: [
        ["--game-font-source", "Game font (when drawn as text)", "like the theme", "choice", "Typeface", [["", "(like the theme)"], ["real", "Real typeface (Enter Sansman / Arial Bold)"], ["traced", "Traced from the game's font picture"]]],
        ["--game-font-render", "Drawn as", "like the theme", "choice", "", [["", "(like the theme)"], ["vector", "Text (sharp at every size)"], ["atlas", "Picture of the game's font (like the game)"]]],
        ["--text-fit", "Texts that do not fit their field", "like the theme", "choice", "Texts that fit", [["", "(like the theme)"], ["on", "Grow the field / column, else a smaller font"], ["off", "Cut at the edge like the game"]]],
        ["--mx-gap", "Gap between controls", "10", "len", "Adaptive layout (mxbui-original and themes on it)"], ["--mx-pad-x", "Margin to the screen edge", "10", "len"],
        ["--mx-pad-top", "Space under the title bar", "40", "len"], ["--mx-pad-bottom", "Space above the bottom bar", "20", "len"],
        ["--mx-panel", "Panel surface", "the original's brownish grey", "color"], ["--mx-round", "Panel corner radius", "6", "len"]],
      intro: "The game's typeface and the smart layout. \"Real typeface\": the fonts the game's letters were made from, drawn by the browser (sharp, measurable); \"traced\": the game's own font pictures traced into a font. Texts that fit: a too long text (other languages) makes its field wider where there is room - a label column grows for all its rows - and only gets a smaller font where there is none. The layout values apply to themes with the adaptive layout (mxbui-original, mxbui-dark): sizes in template pixels. Try them with Window = 21:9 and long texts." },
    mxw: { label: "Plugin window / side menu (layout)", defs: MXW, intro: "The settings window of MXB-UI (F8 / Scene button) and of other plugins: measures in template pixels, for every menu. Colors and fonts come from the kinds above (buttons, tabs, spinners ...). Page: MXB-UI > Plugin window." }
  };
  const formOn = (k) => VARFORMS[k].defs.some(([v]) => S.vars[v]);
  const kindOptions = () => Object.keys(KINDS).map((k) => '<option value="' + k + '"' + (k === kindSel ? " selected" : "") + ">" + (Object.keys(S.kinds[k] || {}).length || (S.kindsSets[k] || []).length || Object.keys(S.kindsAreas).some((a) => S.kindsAreas[a][k] && Object.keys(S.kindsAreas[a][k]).length) || Object.keys(S.kindsModal[k] || {}).length ? "● " : "") + KINDS[k].label + "</option>").join("") +
    Object.keys(VARFORMS).map((k) => '<option value="' + k + '"' + (kindSel === k ? " selected" : "") + ">" + (formOn(k) ? "● " : "") + VARFORMS[k].label + "</option>").join("");
  const arguments_opts = (v) => { for (const k of Object.keys(VARFORMS)) { const d = VARFORMS[k].defs.find((x) => x[0] === v); if (d && d[5]) return d[5]; } return null; };
  function renderVarForm(box, vf) {
    const n = document.createElement("p"); n.className = "muted"; n.textContent = vf.intro; box.appendChild(n);
    const set = (v, label, val) => { remember(vf.label + ": " + label); if (val === "" || val == null) delete S.vars[v]; else S.vars[v] = val; refreshAll(); renderVars(); };
    vf.defs.forEach(([v, label, def, type, group]) => {
      if (group) { const h = document.createElement("h4"); h.textContent = group; box.appendChild(h); }
      let ctl; const cur = S.vars[v] || "";
      if (type === "color") ctl = paintInput(cur, def, false, (x) => set(v, label, x));
      else if (type === "pic" || type === "pointer") {
        // a choice + (for an own picture) a picture button with a preview - not a colour field (squeezed form)
        const MOD = "var(--mx-pointer-modern)", GAME = "var(--pointer)";
        const opts = type === "pointer" ? [["", "(like the theme)"], [MOD, "MXB-UI pointer"], [GAME, "Game pointer"], ["pic", "Own picture ..."]]
          : [["", "(like the theme)"], ["none", "No shadow"], ["pic", "Own picture ..."]];
        const isPic = !!cur && !opts.some(([val]) => val === cur);
        ctl = document.createElement("div"); ctl.className = "pic-choice";
        const sel = document.createElement("select");
        opts.forEach(([val, t]) => { const o = document.createElement("option"); o.value = val; o.textContent = t; sel.appendChild(o); });
        sel.value = isPic ? "pic" : cur;
        const pick = () => pickPicture(cur, (x) => set(v, label, x));
        sel.onchange = () => {
          if (sel.value === "pic") { pick(); return; }
          if (sel.value === MOD && !S.vars["--pointer-image-w"]) {   // MXB-UI's arrow: with its size and without the game's shadow
            S.vars["--pointer-image-w"] = "calc(15 * var(--u))"; S.vars["--pointer-image-h"] = "calc(22.5 * var(--u))";
            if (!S.vars["--pointer-image-shadow"]) S.vars["--pointer-image-shadow"] = "none";
          }
          set(v, label, sel.value);
        };
        ctl.appendChild(sel);
        if (isPic) {
          const m = /url\("(game|theme):([^"]+)"\)/.exec(cur);
          const b = document.createElement("button"); b.type = "button"; b.className = "pic-thumb"; b.title = "Choose another picture";
          if (m) b.style.backgroundImage = 'url("' + (m[1] === "game" ? RT + m[2] : (S.res.files[m[2]] || "")) + '")';
          b.onclick = pick; ctl.appendChild(b);
        }
      }
      else if (type === "choice") { ctl = document.createElement("select"); (arguments_opts(v) || []).forEach(([val, t]) => { const o = document.createElement("option"); o.value = val; o.textContent = t; ctl.appendChild(o); }); ctl.value = cur; ctl.onchange = () => set(v, label, ctl.value); }
      else if (type === "sounds") { ctl = document.createElement("select"); [["", "(like the theme)"], ["game", "The game's sounds"], ["modern", "MXB-UI sounds (modern)"], ["off", "Off"]].forEach(([val, t]) => { const o = document.createElement("option"); o.value = val; o.textContent = t; ctl.appendChild(o); }); ctl.value = cur; ctl.onchange = () => set(v, label, ctl.value); }
      else if (type === "align") { ctl = document.createElement("select"); (v === "--text-valign" ? [["", "(like the game)"], ["top", "Top"], ["center", "Centre"], ["bottom", "Bottom"]] : [["", "(like the game)"], ["center", "Centre"]]).forEach(([val, t]) => { const o = document.createElement("option"); o.value = val; o.textContent = t; ctl.appendChild(o); }); ctl.value = cur; ctl.onchange = () => set(v, label, ctl.value); }
      else {
        ctl = document.createElement("input"); ctl.type = "text"; ctl.spellcheck = false; ctl.placeholder = def;
        const m = type === "len" && /^calc\(\s*([\d.]+)\s*\*\s*var\(--u\)\s*\)$/.exec(cur); ctl.value = m ? m[1] : cur;
        ctl.onchange = () => { const x = ctl.value.trim(); set(v, label, type === "len" && /^[\d.]+$/.test(x) ? "calc(" + x + " * var(--u))" : x); };
      }
      const r = document.createElement("div"); r.className = "field" + (cur ? " changed" : ""); const l = document.createElement("span"); l.textContent = label; r.appendChild(l);
      const vv = document.createElement("div"); vv.className = "val"; vv.appendChild(ctl); r.appendChild(vv); box.appendChild(r);
    });
  }
  function renderKinds() {
    const box = $("#kinds"); if (!box) return; box.innerHTML = "";
    const vf = VARFORMS[kindSel]; $("#kind-scope").disabled = !!vf;
    if (vf) { renderVarForm(box, vf); $("#kind-sel").innerHTML = kindOptions(); $("#kind-scope").value = "all"; return; }
    const K = KINDS[kindSel], o = kindStore(false) || {}, glob = S.kinds[kindSel] || {}, dn = pageDialog();
    const row = (label, inputEl, title) => { const r = document.createElement("div"); r.className = "field"; const l = document.createElement("span"); l.textContent = label; if (title) l.title = title; r.appendChild(l); const v = document.createElement("div"); v.className = "val"; v.appendChild(inputEl); r.appendChild(v); return r; };
    const ph = (p) => (kindScope === "menu" || kindScope === "pages" || kindScope === "area" || kindScope === "modal") && glob[p] ? glob[p] : "";
    const text = (p, placeholder) => { const i = document.createElement("input"); i.type = "text"; i.spellcheck = false; i.value = o[p] || ""; i.placeholder = ph(p) || placeholder || ""; i.onchange = () => kindSet(p, i.value.trim()); return i; };
    if (kindScope === "pages") renderSetPanel(box);
    if (K.note) { const n = document.createElement("p"); n.className = "muted"; n.textContent = K.note; box.appendChild(n); }
    const foc = kindFocus();
    if (foc) {
      const nOv = Object.keys(foc.ov).length, b = document.createElement("div"); b.className = "kind-focus";
      b.innerHTML = "Selected: <b>" + foc.title.replace(/[<>&]/g, "") + "</b><br><span class=\"dot inh\"></span> value of this style applies to it &nbsp; <span class=\"dot ov\"></span> it has its own value" + (nOv ? " (" + nOv + ")" : "") + ", which wins";
      box.appendChild(b);
    }
    // mark a row: orange = the selected element sets this itself (with "Use global"), blue = this style's value applies to it
    const mark = (r, vars, sub, own) => {
      if (!foc) return;
      const skipSprite = /sub-btn|\.arrow/.test(sub || "");
      const hit = (vars || []).filter((v) => !(skipSprite && /^--bg/.test(v)) && foc.ov[v]);
      if (hit.length) {
        r.classList.add("affects"); const ov = foc.ov[hit[0]];
        const n = document.createElement("div"); n.className = "ov-note"; n.innerHTML = "This element: <code></code> ";
        n.querySelector("code").textContent = ov.text.length > 34 ? ov.text.slice(0, 33) + "\u2026" : ov.text;
        const bt = document.createElement("button"); bt.textContent = "Use global"; bt.title = "Remove the element's own value - the style decides again"; bt.onclick = () => hit.forEach((v) => foc.ov[v].undo());
        n.appendChild(bt); r.appendChild(n);
      } else if (own) r.classList.add("inherits");
    };
    const h1 = document.createElement("h4"); h1.textContent = "Colors and surfaces"; box.appendChild(h1);
    K.slots.forEach(([label, t, sub, vars], i) => {
      const r = row(label, paintInput(o["s" + i], ph("s" + i) || (t === PAINT ? "like the theme" : "like the game"), t === PAINT, (v) => kindSet("s" + i, v)));
      if (o["s" + i]) r.classList.add("changed");
      mark(r, vars, sub, !!(o["s" + i] || glob["s" + i])); box.appendChild(r);
    });
    const h2 = document.createElement("h4"); h2.textContent = "Shape and text"; box.appendChild(h2);
    { const r = row("Corner radius", text("round", "template px, e.g. 4")); mark(r, ["round"], "", !!(o.round || glob.round)); box.appendChild(r); }
    if (K.lbl) {
      const f = document.createElement("select"); fontChoices().forEach(([v, t]) => { const op = document.createElement("option"); op.value = v; op.textContent = t; f.appendChild(op); });
      if (o.font && !fontChoices().some((c) => c[0] === o.font)) { const op = document.createElement("option"); op.value = o.font; op.textContent = o.font; f.appendChild(op); }
      f.value = o.font || ""; f.onchange = () => kindSet("font", f.value); box.appendChild(row("Font", f, "The game's bitmap fonts stay where the theme uses them as pictures"));
      box.appendChild(row("Text size", text("size", "template px, e.g. 18")));
      const a = document.createElement("select"); [["", "(like the game)"], ["left", "Left"], ["center", "Centre"], ["right", "Right"]].forEach(([v, t]) => { const op = document.createElement("option"); op.value = v; op.textContent = t; a.appendChild(op); });
      a.value = o.align || ""; a.onchange = () => kindSet("align", a.value); box.appendChild(row("Text alignment", a));
      box.appendChild(row("Text offset (down)", text("offset", "template px, e.g. 3"), "Moves the text down (negative: up) - e.g. to centre it vertically"));
    }
    box.appendChild(row("Height", text("height", "template px, e.g. 30"), "New height, centred on the element's place (elements in a template)"));
    const foot = document.createElement("div"); foot.className = "row actions";
    const rst = document.createElement("button"); rst.textContent = kindScope === "menu" ? "Remove this menu's " + K.label.toLowerCase() + " style" : kindScope === "pages" ? "Reset the values of this set" : kindScope === "area" ? "Remove this area's " + K.label.toLowerCase() + " style" : kindScope === "modal" ? "Remove the modal style of " + K.label.toLowerCase() : "Reset " + K.label.toLowerCase();
    rst.onclick = () => { remember("Global style: reset " + K.label);
      if (kindScope === "menu") { if (S.kindsMenu[dn]) delete S.kindsMenu[dn][kindSel]; } else if (kindScope === "modal") { delete S.kindsModal[kindSel]; } else if (kindScope === "area") { if (S.kindsAreas[curArea()]) delete S.kindsAreas[curArea()][kindSel]; } else if (kindScope === "pages") { const st = curSet(); if (st) st.o = {}; } else delete S.kinds[kindSel];
      refreshAll(); renderKinds(); };
    foot.appendChild(rst); box.appendChild(foot);
    const n2 = document.createElement("p"); n2.className = "muted";
    n2.textContent = kindScope === "modal" ? "Applies in every modal (popup, form, info, save dialogs ...: pages of the area Modals) and overrides the global style there; empty fields = like the global style (grey: its value)." : kindScope === "area" ? "Applies to every page of \"" + curArea() + "\" (" + areaDialogs(curArea()).length + " dialogs) and overrides the global style there; empty fields = like the global style (grey: its value)." : kindScope === "pages" ? "Applies to the checked pages only and overrides the global style there; empty fields = like the global style (grey: its value)." : kindScope === "menu" ? "Only in " + (dn || "this menu") + "; empty fields = like all menus (grey: the value for all menus)." : "Every menu of the theme. A single element still keeps its own values (inspector attributes, \"Only this element\").";
    box.appendChild(n2);
    $("#kind-sel").innerHTML = kindOptions();
    $("#kind-scope").value = kindScope;
    $("#kind-scope").querySelector("option[value=menu]").textContent = "Only this menu" + (dn ? " (" + dn + ")" : "");
    $("#kind-scope").querySelector("option[value=area]").textContent = "Only this area" + (curArea() ? " (all pages in \"" + curArea() + "\")" : "");
  }
  // which scope styles a kind in a dialog: the menu's own, a "these pages" set, or all menus
  function scopeOf(kd, dlg) {
    if (S.kindsMenu[dlg] && S.kindsMenu[dlg][kd] && Object.keys(S.kindsMenu[dlg][kd]).length) return { scope: "menu" };
    const k = (S.kindsSets[kd] || []).findIndex((st) => st.dialogs.includes(dlg) && Object.keys(st.o).length);
    if (k >= 0) return { scope: "pages", idx: k };
    const ar = Object.keys(S.kindsAreas).find((a) => S.kindsAreas[a][kd] && Object.keys(S.kindsAreas[a][kd]).length && areaDialogs(a).includes(dlg));
    if (ar) return { scope: "area" };
    if (isModalDlg(dlg) && S.kindsModal[kd] && Object.keys(S.kindsModal[kd]).length) return { scope: "modal" };
    return { scope: "all" };
  }
  function openKind(k, scope, idx) {
    kindSel = k; if (scope) kindScope = scope; if (idx !== undefined) setIdx[k] = idx;
    const b = document.querySelector('.tabs button[data-tab="kinds"]'); if (b) b.click();
    renderKinds();
  }

  // ---- picture / color picker for surfaces (game sprites, your images, a color, none)
  function paintInput(value, placeholder, withPicture, onchange) {
    const w = document.createElement("span"); w.className = "st-in";
    const c = document.createElement("input"); c.type = "color";
    const hex = /^#([0-9a-f]{6})/i.exec(value || ""); c.value = hex ? "#" + hex[1] : "#808080";
    const t = document.createElement("input"); t.type = "text"; t.value = value || ""; t.placeholder = placeholder; t.spellcheck = false;
    c.oninput = () => { t.value = c.value; }; c.onchange = () => onchange(c.value); t.onchange = () => onchange(t.value.trim());
    w.appendChild(c); w.appendChild(t);
    if (withPicture) {
      const sw = document.createElement("button"); sw.className = "pick"; sw.title = "Choose a picture (game graphics or your images)";
      const m = /url\("(game|theme):([^"]+)"\)/.exec(value || "");
      if (m) sw.style.backgroundImage = 'url("' + (m[1] === "game" ? RT + m[2] : (S.res.files[m[2]] || "")) + '")'; else sw.textContent = "\u{1F5BC}";
      sw.onclick = () => pickPicture(value, onchange);
      w.appendChild(sw);
    }
    return w;
  }
  const PIC = (ref) => 'url("' + ref + '") center / 100% 100% no-repeat';
  function pickPicture(current, done) {
    const d = $("#pic-picker"), grid = $("#pic-grid"), f = $("#pic-filter");
    const own = Object.keys(S.res.files || {}).filter((p) => /^img\//.test(p));
    const draw = () => {
      const flt = f.value.toLowerCase(); grid.innerHTML = "";
      const tile = (src, name, val) => { const b = document.createElement("button"); b.className = "pic"; b.title = name; const i = document.createElement("img"); i.loading = "lazy"; i.src = src; i.alt = name; b.appendChild(i);
        const s = document.createElement("span"); s.textContent = name; b.appendChild(s); if (current && current.includes(name)) b.classList.add("on"); b.onclick = () => { d.close(); done(val); }; grid.appendChild(b); };
      own.filter((p) => !flt || p.toLowerCase().includes(flt)).forEach((p) => tile(S.res.files[p], p.replace(/^img\//, ""), PIC("theme:" + p)));
      spriteNames.filter((n) => !flt || n.includes(flt)).slice(0, 400).forEach((n) => tile(RT + "img/ui/" + n + ".png", n, PIC("game:img/ui/" + n + ".png")));
    };
    f.value = ""; f.oninput = draw; draw();
    $("#pic-none").onclick = () => { d.close(); done("transparent"); };
    $("#pic-clear").onclick = () => { d.close(); done(""); };
    $("#pic-close").onclick = () => d.close();
    d.showModal(); f.focus();
  }

  // multi-edit: position fields and common attributes for all selected elements
  function showMulti() {
    const els = selection.map((k) => ({ k, el: getEl(k.dlg, k.id) })).filter((o) => o.el);
    $("#inspector").hidden = false; $("#inspector-empty").hidden = true; $("#multi-note").hidden = false;
    $("#insp-title").textContent = els.length + " elements";
    $("#insp-sub").textContent = Array.from(new Set(els.map((o) => o.k.dlg))).join(", ");
    const bx = boxes();
    ["x", "y", "w", "h"].forEach((k) => {
      const i = $("#insp-" + k), vals = bx.map((b) => Math.round(b[k])), same = vals.length && vals.every((v) => v === vals[0]);
      i.value = same ? vals[0] : ""; i.placeholder = same ? "" : "mixed";
      i.onchange = () => { if (i.value === "") return; remember("Set " + k.toUpperCase() + " of " + bx.length + " elements"); applyBoxes(bx.map((b) => ({ dlg: b.dlg, id: b.id, x: b.x, y: b.y, w: b.w, h: b.h, [k]: +i.value }))); };
    });
    const box = $("#insp-fields"); box.innerHTML = "";
    const skip = ["item", "style", "data-ed-id", "mx-free"];
    const names = els.length ? Array.from(els[0].el.attributes).map((a) => a.name).filter((n) => !skip.includes(n) && els.every((o) => o.el.hasAttribute(n))) : [];
    names.forEach((n) => {
      const vals = els.map((o) => o.el.getAttribute(n)), same = vals.every((v) => v === vals[0]);
      const row = field(n, same ? vals[0] : "", { color: COLOR_ATTRS.test(n), choices: ENUMS[n], onchange: (v) => {
        remember("Change " + n + " of " + selection.length + " elements"); editMany(selection, (el) => { if (v === null || v === "") el.removeAttribute(n); else el.setAttribute(n, v); }); } });
      if (!same) { const inp = row.querySelector("input[type=text]"); if (inp) { inp.placeholder = "mixed"; inp.classList.add("mixed"); } }
      box.appendChild(row);
    });
    if (!names.length) box.innerHTML = '<p class="muted">No common attributes.</p>';
    $("#insp-content").parentNode.hidden = true; $("#btn-reset-el").hidden = true;
    $("#btn-delete-el").textContent = "Delete / hide " + els.length;
    $("#html-view").value = "";
  }

  // ------------------------------------------------------------------ align / distribute
  // Elements that sit side by side form a row (their vertical ranges overlap); elements above each other form a column.
  // Horizontal align / distribute moves whole rows resp. columns as one block, so neighbours stay neighbours.
  function groups(list, axis) {   // axis "y": rows (overlap in y), axis "x": columns (overlap in x)
    const P = axis, S = axis === "y" ? "h" : "w", parent = list.map((b, i) => i);
    const root = (i) => (parent[i] === i ? i : (parent[i] = root(parent[i])));
    for (let i = 0; i < list.length; i++) for (let j = i + 1; j < list.length; j++) {
      const a = list[i], b = list[j], ov = Math.min(a[P] + a[S], b[P] + b[S]) - Math.max(a[P], b[P]);
      if (ov > 0.3 * Math.min(a[S], b[S])) parent[root(i)] = root(j);
    }
    const m = {}; list.forEach((b, i) => (m[root(i)] = m[root(i)] || []).push(b));
    return Object.values(m).map((items) => {
      const x = Math.min(...items.map((b) => b.x)), y = Math.min(...items.map((b) => b.y));
      return { items, x, y, w: Math.max(...items.map((b) => b.x + b.w)) - x, h: Math.max(...items.map((b) => b.y + b.h)) - y };
    });
  }
  const shift = (g, dx, dy) => g.items.forEach((b) => { b.x += dx; b.y += dy; });
  function align(kind) {
    if (selection.some((k) => isFlowEl(getEl(k.dlg, k.id)))) { status("Layout elements are aligned by their container - select the container and set its Align / Spread"); return; }
    const bx = boxes(); if (!bx.length) return;
    const one = bx.length === 1;
    const ref = one ? { x: 0, y: 0, w: 1600, h: 900 } : (() => { const x1 = Math.min(...bx.map((b) => b.x)), y1 = Math.min(...bx.map((b) => b.y));
      return { x: x1, y: y1, w: Math.max(...bx.map((b) => b.x + b.w)) - x1, h: Math.max(...bx.map((b) => b.y + b.h)) - y1 }; })();
    const last = bx[bx.length - 1], out = bx.map((b) => Object.assign({}, b));
    let msg = "";
    if (["left", "right", "hcenter"].includes(kind)) {
      const gs = groups(out, "y");   // rows move as a block
      gs.forEach((g) => shift(g, (kind === "left" ? ref.x : kind === "right" ? ref.x + ref.w - g.w : ref.x + (ref.w - g.w) / 2) - g.x, 0));
      msg = one ? "Aligned to the screen" : gs.length + (gs.length === 1 ? " row" : " rows") + " aligned " + (kind === "hcenter" ? "to the center" : kind) + (gs.length < out.length ? " (elements side by side stay together)" : "");
    }
    if (["top", "bottom", "vmiddle"].includes(kind)) {
      const gs = groups(out, "x");   // columns move as a block
      gs.forEach((g) => shift(g, 0, (kind === "top" ? ref.y : kind === "bottom" ? ref.y + ref.h - g.h : ref.y + (ref.h - g.h) / 2) - g.y));
      msg = one ? "Aligned to the screen" : gs.length + (gs.length === 1 ? " column" : " columns") + " aligned " + (kind === "vmiddle" ? "to the middle" : kind) + (gs.length < out.length ? " (elements above each other stay together)" : "");
    }
    if (kind === "same-w") { out.forEach((b) => { b.w = last.w; }); msg = "Width " + Math.round(last.w) + " (from the last selected)"; }
    if (kind === "same-h") { out.forEach((b) => { b.h = last.h; }); msg = "Height " + Math.round(last.h) + " (from the last selected)"; }
    if (kind === "dist-h" || kind === "dist-v") {
      // equal gaps: the outer two stay, everything in between is spaced evenly; columns (dist-h) / rows (dist-v) move as a block
      const H2 = kind === "dist-h", X = H2 ? "x" : "y", W = H2 ? "w" : "h";
      const gs = groups(out, H2 ? "x" : "y").sort((a, b) => a[X] - b[X]);
      if (gs.length < 3) { status("Distribute needs 3 or more " + (H2 ? "columns" : "rows") + " (now " + gs.length + ") - the outer two stay, the ones in between get equal gaps"); return; }
      const span = Math.max(...gs.map((g) => g[X] + g[W])) - gs[0][X], total = gs.reduce((t, g) => t + g[W], 0), gap = (span - total) / (gs.length - 1);
      let pos = gs[0][X]; gs.forEach((g) => { shift(g, H2 ? pos - g.x : 0, H2 ? 0 : pos - g.y); pos += g[W] + gap; });
      msg = gs.length + (H2 ? " columns" : " rows") + " distributed, gap " + Math.round(gap) + (gap < 0 ? " (they overlap: not enough room)" : "");
    }
    remember("Align: " + kind); applyBoxes(out); status(msg);
  }
  document.querySelectorAll("[data-align]").forEach((b) => b.onclick = () => align(b.dataset.align));

  // ------------------------------------------------------------------ locks
  // Locked elements cannot be selected or moved in the preview (they still act as snap targets).
  // Key: dialog + game item name, or dialog + editor id for own elements. Default: the menu frame placeholder.
  const DEFAULT_LOCKS = { "idd_home|i:id_placeholder": true };
  const HIDDEN_DIALOGS = { idd_home: true };   // menu frame: never shown in the editor (not in the list, not selectable)
  // modals laid out by the system with the game's positions (the calibration): shown like every modal, but its elements are not
  // selectable, not listed, not movable - like the parts of the popup modals (Server Info ...)
  const FIXED_LAYOUT = /^idd_calibration$/i;
  const DEFAULT_LOCK_ITEMS = { id_background: true };   // locked in every dialog unless unlocked
  const lockKey = (dlg, el) => dlg + "|" + (el.getAttribute("item") ? "i:" + el.getAttribute("item").toLowerCase() : "e:" + el.dataset.edId);
  // A page shows several dialogs on top of each other (e.g. "idd_chatswitch" adds one button over the pit page).
  // Only the dialog the page is named after is editable; the others are context: visible, dimmed, locked.
  // "edit" at a context dialog in the element list opens it for editing - only on this page, until the page changes.
  const pageDialog = () => (page ? page.label.split(" - ").pop().toLowerCase() : "");
  let ctxOpen = {};   // dialogs opened for editing on the current page (not saved)
  function isContext(n) { return !!page && !HIDDEN_DIALOGS[n] && n !== pageDialog() && !ctxOpen[n]; }
  function toggleContext(n) {
    if (ctxOpen[n]) delete ctxOpen[n]; else ctxOpen[n] = true;
    select(selection.filter((k) => !isContext(k.dlg))); refreshAll();
    status(ctxOpen[n] ? n + " can be edited on this page now (\"lock\" in the list, or changing the page, locks it again)" : n + " is context again (visible, not editable)");
  }
  function isLockedEl(dlg, el) {
    if (HIDDEN_DIALOGS[dlg] || isContext(dlg) || FIXED_LAYOUT.test(dlg)) return true;
    const k = lockKey(dlg, el), it = (el.getAttribute("item") || "").toLowerCase();
    return k in S.locks ? !!S.locks[k] : !!(DEFAULT_LOCKS[k] || DEFAULT_LOCK_ITEMS[it]);
  }
  function isLocked(k) { const el = getEl(k.dlg, k.id); return !!el && isLockedEl(k.dlg, el); }
  function lockedKeys() {
    const out = []; visibleDialogs().forEach((n) => { const d = S.dialogs[n]; if (!d) return;
      Array.from(parse(d.html).content.children).forEach((el) => { if (isLockedEl(n, el)) out.push({ dlg: n, id: el.dataset.edId }); }); });
    return out;
  }
  function setLock(list, on) {
    if (!list.length) return; remember((on ? "Lock " : "Unlock ") + list.length + " element(s)");
    list.forEach((k) => { const el = getEl(k.dlg, k.id); if (el) S.locks[lockKey(k.dlg, el)] = on; });
    if (on) select(selection.filter((s) => !list.some((k) => sameKey(k, s))));
    refreshAll(); status(list.length + " element(s) " + (on ? "locked - unlock with the lock icon in the element list" : "unlocked"));
  }
  function unlockPage() { setLock(lockedKeys(), false); }

  // ------------------------------------------------------------------ layers (stacking order)
  // The order of the elements in the dialog template is the stacking order: later = in front (like HTML).
  // Only elements present on the current page count as neighbours, so "forward" always has a visible effect.
  function liveSet(n) {
    const live = new Set(); (pageState && pageState.dialogs.find((x) => x.name.toLowerCase() === n) || { items: [] }).items.forEach((it) => !it.hidden && live.add(it.name.toLowerCase()));
    return live;
  }
  function onPage(el, live) { const it = el.getAttribute("item"); return !it || live.has(it.toLowerCase()); }
  function layerInfo(k) {
    const d = S.dialogs[k.dlg]; if (!d) return null;
    const live = liveSet(k.dlg), list = Array.from(parse(d.html).content.children).filter((e) => onPage(e, live));
    const i = list.findIndex((e) => e.dataset.edId === k.id);
    return i < 0 ? null : { pos: i + 1, count: list.length };
  }
  function moveLayer(how, list) {
    list = (list || selection).slice(); if (!list.length) return;
    remember("Layer: " + how);
    const byDlg = {}; list.forEach((k) => (byDlg[k.dlg] = byDlg[k.dlg] || []).push(k.id));
    Object.keys(byDlg).forEach((n) => {
      const d = S.dialogs[n]; if (!d) return;
      const t = parse(d.html), root = t.content, live = liveSet(n), ids = new Set(byDlg[n]);
      const isSel = (e) => ids.has(e.dataset.edId), kids = () => Array.from(root.children);
      const chosen = kids().filter(isSel);
      if (how === "front") chosen.forEach((e) => root.appendChild(e));
      else if (how === "back") chosen.slice().reverse().forEach((e) => root.insertBefore(e, root.firstChild));
      else if (how === "up") chosen.slice().reverse().forEach((e) => {
        let n2 = e.nextElementSibling; while (n2 && (!onPage(n2, live) || isSel(n2))) { if (isSel(n2)) return; n2 = n2.nextElementSibling; }
        if (n2) n2.after(e);
      });
      else if (how === "down") chosen.forEach((e) => {
        let p = e.previousElementSibling; while (p && (!onPage(p, live) || isSel(p))) { if (isSel(p)) return; p = p.previousElementSibling; }
        if (p) p.before(e);
      });
      d.html = t.innerHTML;
    });
    refreshAll();
    const li = selection.length === 1 && layerInfo(selection[0]);
    status(li ? "Layer " + li.pos + " of " + li.count + " (" + li.count + " = front)" : "Layer order changed");
  }
  // drag in the element list: put the dragged elements directly in front of / behind the target
  function dropLayer(keys, target, inFront) {
    if (keys.some((k) => k.dlg !== target.dlg) || keys.some((k) => sameKey(k, target))) { status("Elements can only be reordered inside their dialog"); return; }
    remember("Reorder layers");
    const d = S.dialogs[target.dlg], t = parse(d.html), root = t.content;
    const tg = root.querySelector('[data-ed-id="' + target.id + '"]'), ids = new Set(keys.map((k) => k.id));
    const moving = Array.from(root.children).filter((e) => ids.has(e.dataset.edId));
    if (inFront) tg.after(...moving); else tg.before(...moving);
    d.html = t.innerHTML; refreshAll();
  }

  // ------------------------------------------------------------------ context menu (preview and element list)
  const MENU = [
    ["front", "Bring to front", "Ctrl+Shift+]"], ["up", "Bring forward", "Ctrl+]"], ["down", "Send backward", "Ctrl+["], ["back", "Send to back", "Ctrl+Shift+["],
    "-", ["copy", "Copy", "Ctrl+C"], ["paste", "Paste", "Ctrl+V"], ["dup", "Duplicate", "Ctrl+D"],
    "-", ["copystyle", "Copy style", "Ctrl+Alt+C"], ["pastestyle", "Paste style", "Ctrl+Alt+V"],
    "-", ["lock", "Lock", "Ctrl+L"], ["unlock-page", "Unlock all on this page", ""],
    "-", ["reset", "Reset to original", ""], ["delete", "Delete / hide", "Del"]];
  let menuLocked = null;   // right click on a locked list entry: only "Unlock" makes sense
  function showMenu(x, y, lockedKey) {
    const m = $("#ctx-menu"); m.innerHTML = ""; menuLocked = lockedKey || null;
    const items = lockedKey ? [["unlock", "Unlock", ""], ["unlock-page", "Unlock all on this page", ""]] : MENU;
    items.forEach((it) => {
      if (it === "-") { m.appendChild(document.createElement("hr")); return; }
      const b = document.createElement("button"); b.innerHTML = it[1] + (it[2] ? "<kbd>" + it[2] + "</kbd>" : "");
      const needSel = it[0] !== "paste";
      if (it[0] === "pastestyle" && !styleClip) { b.disabled = true; }
      b.disabled = (needSel && !selection.length && !["unlock", "unlock-page"].includes(it[0])) || (it[0] === "unlock-page" && !lockedKeys().length) || (it[0] === "paste" && !clipboard.length) || (it[0] === "reset" && $("#btn-reset-el").disabled && selection.length === 1);
      b.onclick = () => { hideMenu(); menuCmd(it[0]); };
      m.appendChild(b);
    });
    const li = !lockedKey && selection.length === 1 && layerInfo(selection[0]);
    if (li) { const s = document.createElement("div"); s.className = "ctx-info"; s.textContent = "Layer " + li.pos + " of " + li.count; m.insertBefore(s, m.firstChild); }
    m.hidden = false;
    const r = m.getBoundingClientRect();
    m.style.left = Math.min(x, innerWidth - r.width - 4) + "px"; m.style.top = Math.min(y, innerHeight - r.height - 4) + "px";
  }
  function hideMenu() { $("#ctx-menu").hidden = true; }
  document.addEventListener("contextmenu", (e) => { if (!/INPUT|TEXTAREA/.test(e.target.tagName || "")) e.preventDefault(); });
  function menuCmd(c) {
    if (["front", "up", "down", "back"].includes(c)) moveLayer(c);
    else if (c === "copy") copySel();
    else if (c === "paste") paste(20);
    else if (c === "dup") { copySel(); paste(20); }
    else if (c === "copystyle") copyStyle();
    else if (c === "pastestyle") pasteStyle();
    else if (c === "reset") $("#btn-reset-el").click();
    else if (c === "lock") setLock(selection.slice(), true);
    else if (c === "unlock") setLock([menuLocked], false);
    else if (c === "unlock-page") unlockPage();
    else if (c === "delete") $("#btn-delete-el").click();
  }
  document.addEventListener("mousedown", (e) => { if (!e.target.closest("#ctx-menu")) hideMenu(); });
  window.addEventListener("blur", hideMenu);
  document.querySelectorAll("[data-layer]").forEach((b) => b.onclick = () => moveLayer(b.dataset.layer));

  // ------------------------------------------------------------------ clipboard (own elements)
  function copySel() {
    clipboard = selection.map((k) => getEl(k.dlg, k.id)).filter((el) => el && !el.hasAttribute("item")).map((el) => el.outerHTML);
    status(clipboard.length ? clipboard.length + " element(s) copied" : "Only own elements can be copied (game elements exist once)");
  }
  function paste(offset) {
    if (!clipboard.length) return;
    const dlg = sel ? sel.dlg : visibleDialogs().slice(-1)[0]; if (!dlg || !S.dialogs[dlg]) return;
    remember("Paste " + clipboard.length + " element(s)");
    const d = S.dialogs[dlg], t = parse(d.html), added = [];
    clipboard.forEach((h) => {
      const el = parse(h).content.firstElementChild, id = nextId(t), m = styleMap(el);
      if (m["--x"] !== undefined) { m["--x"] = String(+m["--x"] + offset); m["--y"] = String(+m["--y"] + offset); el.setAttribute("style", styleStr(m)); }
      el.setAttribute("data-ed-id", id); t.content.appendChild(el); added.push({ dlg, id });
    });
    d.html = t.innerHTML; select(added); refreshAll();
  }

  // ------------------------------------------------------------------ style (format painter)
  // Copy style: everything that makes an element look the way it does - its attributes (colours, sprites, font size,
  // alignment, arrows ...), its extra style (not the position / size), its own states ("only this element").
  // Paste style: onto every selected element of the same kind; position, size, content and what it does stay.
  const KEEP_ATTRS = ["item", "style", "data-ed-id", "mx-item", "mx-act", "mx-value", "mx-text", "src", "mx-free"];
  function copyStyle() {
    const el = sel && getEl(sel.dlg, sel.id); if (!el) return;
    const attrs = {}; Array.from(el.attributes).forEach((a) => { if (!KEEP_ATTRS.includes(a.name)) attrs[a.name] = a.value; });
    const extra = styleMap(el); ["--x", "--y", "--w", "--h"].forEach((k) => delete extra[k]);
    const item = el.getAttribute("item"), loc = item && S.local[sel.dlg + "|" + item];
    styleClip = { tag: el.tagName, attrs, extra, local: loc ? JSON.parse(JSON.stringify(loc)) : null, from: label(el) };
    status("Style of " + styleClip.from + " copied - select elements and Paste style (Ctrl+Alt+V)");
  }
  function pasteStyle() {
    if (!styleClip || !selection.length) return;
    const targets = selection.filter((k) => { const e = getEl(k.dlg, k.id); return e && e.tagName === styleClip.tag; });
    if (!targets.length) { status("Paste style: no selected element of the same kind (" + styleClip.tag.toLowerCase() + ")"); return; }
    remember("Paste style of " + styleClip.from + " onto " + targets.length + " element(s)");
    targets.forEach((k) => withEl(k.dlg, k.id, (e) => {
      Array.from(e.attributes).forEach((a) => { if (!KEEP_ATTRS.includes(a.name) && !(a.name in styleClip.attrs)) e.removeAttribute(a.name); });
      Object.keys(styleClip.attrs).forEach((n) => e.setAttribute(n, styleClip.attrs[n]));
      const m = styleMap(e), keep = {}; ["--x", "--y", "--w", "--h"].forEach((x) => { if (m[x] !== undefined) keep[x] = m[x]; });
      e.setAttribute("style", styleStr(Object.assign(keep, styleClip.extra)));
      const it = e.getAttribute("item"), key = it && k.dlg + "|" + it;
      if (key) { if (styleClip.local) S.local[key] = JSON.parse(JSON.stringify(styleClip.local)); else delete S.local[key]; }
    }));
    const skipped = selection.length - targets.length;
    status("Style pasted onto " + targets.length + " element(s)" + (skipped ? " - " + skipped + " of another kind skipped" : ""));
    refreshAll();
  }

  // ------------------------------------------------------------------ add / delete / reset
  function addElement(kind) {
    const dlg = sel ? sel.dlg : visibleDialogs().slice(-1)[0];
    if (!dlg || !S.dialogs[dlg]) return;
    remember("Add " + kind);
    const d = S.dialogs[dlg], t = parse(d.html), id = nextId(t);
    const base = ' mx-free data-ed-id="' + id + '" style="--x:700; --y:400; --w:220; --h:50';
    const html = {
      action: '<div class="my-action" mx-item="" mx-act="click"' + base + '; background:#c0392b; color:#fff; border-radius:6px; display:flex; align-items:center; justify-content:center; font:700 calc(20*var(--u)) Segoe UI, Arial, sans-serif">Action</div>',
      value: '<div class="my-value" mx-text=""' + base + '; color:#fff; font:700 calc(22*var(--u)) Segoe UI, Arial, sans-serif"></div>',
      text: '<div class="my-text"' + base + '; color:#fff; font:700 calc(22*var(--u)) Segoe UI, Arial, sans-serif">Text</div>',
      image: '<img class="my-image" src="" alt=""' + base.replace("--h:50", "--h:120") + '">',
      box: '<div class="my-box"' + base + '; background:rgba(0,0,0,.5); border-radius:8px"></div>'
    }[kind];
    t.content.appendChild(parse(html).content);
    d.html = t.innerHTML; select([{ dlg, id }]); refreshAll();
  }
  $("#btn-delete-el").onclick = () => {
    if (!selection.length) return; remember("Delete / hide " + selection.length + " element(s)");
    const list = selection.slice(); select([]);
    editMany(list, (e) => { if (e.hasAttribute("item")) e.setAttribute("style", styleStr(Object.assign(styleMap(e), { display: "none" }))); else e.remove(); });
  };
  $("#btn-reset-el").onclick = () => {
    if (!sel) return; const o = getEl(sel.dlg, sel.id, "orig"); if (!o) return; remember("Reset " + label(getEl(sel.dlg, sel.id)));
    withEl(sel.dlg, sel.id, (e) => { e.replaceWith(o); });
  };
  $("#btn-add-attr").onclick = () => {
    const n = $("#new-attr-name").value.trim(), v = $("#new-attr-value").value; if (!sel || !/^[a-z][\w-]*$/i.test(n)) return;
    remember("Add attribute " + n); withEl(sel.dlg, sel.id, (e) => e.setAttribute(n, v)); $("#new-attr-name").value = $("#new-attr-value").value = "";
  };
  $("#btn-apply-html").onclick = () => {
    if (!sel) return; remember("Edit HTML of " + sel.dlg);
    S.dialogs[sel.dlg].html = withIdsKeep($("#html-view").value, S.dialogs[sel.dlg].html); refreshAll();
  };
  function withIdsKeep(html, old) {   // re-attach ids by position so the selection survives a manual HTML edit
    const o = parse(old), t = parse(html), ids = Array.from(o.content.children).map((e) => e.dataset.edId), fids = flowEls(o).map((e) => e.dataset.edId);
    let n = Math.max(0, ...ids.concat(fids).map((i) => +String(i).slice(1) || 0));
    Array.from(t.content.children).forEach((e, i) => e.setAttribute("data-ed-id", ids[i] || "e" + (++n)));
    flowEls(t).forEach((e, i) => e.setAttribute("data-ed-id", fids[i] || "e" + (++n)));
    return t.innerHTML;
  }
  document.querySelectorAll("[data-add]").forEach((b) => b.onclick = () => addElement(b.dataset.add));

  // ------------------------------------------------------------------ theme variables + css
  async function loadVars() {
    baseVars = [];
    const seen = {};
    // the base's combined CSS (theme.flat.css: the chain with its imported files - improvements.css, palette.css, fam/*.css) when there is one,
    // else every theme.css of the chain (in parallel, applied base first)
    const flat = await fetch(RT + "themes/" + S.base + "/theme.flat.css").then((r) => (r.ok ? r.text() : null)).catch(() => null);
    const chainCss = flat ? [flat] : await Promise.all((await chainOf(S.base)).slice().reverse().map((th) => fetch(RT + "themes/" + th + "/theme.css").then((r) => r.text()).catch(() => null)));
    for (const raw of chainCss) {
      try {
        const css = raw.replace(/\/\*[\s\S]*?\*\//g, "");   // no comments
        const re = /(--[\w-]+)\s*:\s*([^;{}]+);/g; let m;
        while ((m = re.exec(css))) { if (!seen[m[1]]) baseVars.push(m[1]); seen[m[1]] = m[2].trim(); }
      } catch (e) { /* ignore */ }
    }
    baseVars.defaults = seen; renderVars(); loadInheritedOptions();
  }
  // the engine's theme switches (web/themes/README.md, "Theme switches"): always offered, also when the base theme does not set them
  const SWITCHES = { "--text-fit": ["on"], "--content-fit": ["stretch", "fit", "fill", "on"], "--unplaced": ["hide"], "--anchor": ["block"], "--modal-widgets": ["keep"],
    "--slider-steps": ["fields"], "--slider-input": ["value"], "--scroll-knob": ["proportional"], "--game-colors": ["dark"] };
  function renderVars() {
    const box = $("#vars"), f = $("#var-filter").value.toLowerCase(); box.innerHTML = "";
    const all = baseVars.concat(Object.keys(SWITCHES).filter((k) => baseVars.indexOf(k) < 0));
    all.filter((v) => !f || v.includes(f)).slice(0, 300).forEach((v) => {
      const def = baseVars.defaults[v] === undefined ? "" : baseVars.defaults[v], cur = S.vars[v] !== undefined ? S.vars[v] : def;
      box.appendChild(field(v, cur, { choices: SWITCHES[v], color: !SWITCHES[v] && /^#[0-9a-f]{3,8}$/i.test(String(cur).trim()), changed: S.vars[v] !== undefined,
        removable: S.vars[v] !== undefined,
        onchange: (val) => { remember("Theme variable " + v); if (val === null || val === def) delete S.vars[v]; else S.vars[v] = val; refreshAll(); renderVars(); } }));
    });
  }
  $("#var-filter").oninput = renderVars;
  $("#kind-sel").onchange = () => { kindSel = $("#kind-sel").value; renderKinds(); };
  $("#kind-scope").onchange = () => { kindScope = $("#kind-scope").value; renderKinds(); };
  $("#extra-css").onchange = () => { remember("Theme CSS"); S.css = $("#extra-css").value; refreshAll(); };

  // ------------------------------------------------------------------ export / import
  function exportFiles() {
    const name = themeName(), files = [];
    files.push({ name: name + "/theme.css", data: '@import url("../' + S.base + '/theme.css");\n/* Theme "' + name + '" - made with the MXB-UI editor */\n' + themeCss("export") });
    Object.keys(S.res.files).forEach((p) => files.push({ name: name + "/" + p, data: dataUrlBytes(S.res.files[p]) }));
    // theme.json: base theme + the details shown in the game's Settings > Menus; preview.png: the picture shown there
    const tj = {}; if (S.base !== "original") tj.extends = S.base;
    INFO_KEYS.forEach((k) => { const v = String(S.info[k] || "").trim(); if (v) tj[k] = v; });
    const od = S.options.map(cleanOption).filter(Boolean); if (od.length) tj.options = od;
    if (Object.keys(tj).length) files.push({ name: name + "/theme.json", data: JSON.stringify(tj, null, 1) + "\n" });
    if (S.info.preview) files.push({ name: name + "/preview.png", data: dataUrlBytes(S.info.preview) });
    Object.keys(S.dialogs).forEach((n) => { const d = S.dialogs[n]; if (isModified(d)) files.push({ name: name + "/dialogs/" + n + ".html", data: resolveRefs(strip(d.html), "export") }); });
    files.push({ name: name + "/editor-project.json", data: snapshot() });
    files.push({ name: name + "/README.txt", data: "Theme \"" + name + "\" for MXB-UI\r\n\r\nInstall: copy this folder to <MX Bikes>\\plugins\\mxb_htmlui_data\\web\\themes\\" + name +
      "\r\nthen choose it in the game: Settings > Menus (from Preview 1.2.22 a new theme is listed within seconds, no restart; Stable 1.2.4 needs a game restart; \"Reload interface\" there loads changed files) (or set  theme=" + name + "  in <MX Bikes>\\plugins\\mxb_htmlui_data\\htmlui.ini).\r\nEdit again: https://dmkrtz.github.io/mxb-ui/editor/ -> Import theme.\r\n" });
    return { name, files };
  }
  // ------------------------------------------------------------------ projects: save/open in the browser, project file
  const BLANK = () => ({ name: "my-theme", base: "original", vars: {}, css: "", dialogs: {}, res: { files: {}, sprites: {}, fonts: {} }, local: {}, locks: {}, info: {}, options: [], optTry: {}, scoped: {}, kinds: {}, kindsMenu: {}, kindsSets: {}, kindsAreas: {}, kindsModal: {} });
  const KEYS = Object.keys(BLANK());
  async function loadProject(o, label) {
    if (!o || typeof o !== "object" || !o.dialogs) throw new Error("not an editor project");
    undo.length = 0; redo.length = 0;   // another project: its own history (undo never jumps into a different project)
    Object.keys(S).forEach((k) => delete S[k]); Object.assign(S, BLANK());
    KEYS.forEach((k) => { if (o[k] !== undefined) S[k] = o[k]; });
    if (/^(original-improved|original-mxbui|mxbui)$/.test(S.base)) S.base = "mxbui-original";   // (renamed 2026-12-07 / 2026-12-14)
    if (/^(dark|dark-mxbui)$/.test(S.base)) S.base = "mxbui-dark";
    fixRes(); syncHeader();
    for (const n of Object.keys(S.dialogs)) if (!S.dialogs[n].orig) await loadDialog(n);
    select([]); await loadVars(); renderRes(); renderHistory(); if (page) openPage(page); save();
    status("Opened " + (label || S.name));
  }
  const projectData = () => JSON.stringify(Object.assign({ format: "mxbui-editor-project", version: 1, saved: new Date().toISOString() }, JSON.parse(snapshot())));
  function download(name, data, type) {
    const a = document.createElement("a"); a.href = URL.createObjectURL(new Blob([data], { type: type || "application/json" })); a.download = name; a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 5000);
  }
  async function saveProject() {
    try { await DB.put({ name: themeName(), saved: Date.now(), data: snapshot() }); status('Saved "' + themeName() + '" in this browser'); if ($("#projects").open) renderProjects(); }
    catch (e) { status("Saving failed: " + e.message + " - download the project file instead"); }
  }
  const fmtSize = (n) => n > 1048576 ? (n / 1048576).toFixed(1) + " MB" : Math.max(1, Math.round(n / 1024)) + " KB";
  async function renderProjects() {
    const tb = $("#proj-list"); tb.innerHTML = "";
    let list = []; try { list = (await DB.all()).filter((r) => !/^__.*__$/.test(r.name))   /* internal records: autosave, history */.sort((a, b) => b.saved - a.saved); } catch (e) { tb.innerHTML = '<tr><td colspan="4">Browser storage not available</td></tr>'; return; }
    if (!list.length) tb.innerHTML = '<tr><td colspan="4" class="muted">No saved projects yet - "Save in browser" stores the current one under its theme name.</td></tr>';
    list.forEach((r) => {
      const tr = document.createElement("tr");
      tr.innerHTML = "<td><b></b></td><td>" + new Date(r.saved).toLocaleString() + "</td><td>" + fmtSize(r.data.length) + "</td><td></td>";
      tr.querySelector("b").textContent = r.name;
      const act = tr.lastChild, btn = (t, fn, cls) => { const b = document.createElement("button"); b.textContent = t; if (cls) b.className = cls; b.onclick = fn; act.appendChild(b); };
      btn("Open", async () => { try { await loadProject(JSON.parse(r.data), r.name); $("#projects").close(); } catch (e) { status("Open failed: " + e.message); } }, "primary");
      btn("Download", () => download(r.name + ".mxbui-project.json", JSON.stringify(Object.assign({ format: "mxbui-editor-project", version: 1, saved: new Date(r.saved).toISOString() }, JSON.parse(r.data)))));
      btn("Delete", async () => { if (!confirm('Delete the saved project "' + r.name + '" from this browser?')) return; await DB.del(r.name); renderProjects(); });
      tb.appendChild(tr);
    });
  }
  $("#btn-projects").onclick = () => { $("#proj-current").textContent = themeName(); renderProjects(); $("#projects").showModal(); };
  $("#proj-save").onclick = saveProject;
  $("#proj-download").onclick = () => { download(themeName() + ".mxbui-project.json", projectData()); status("Project file downloaded - open it again with Projects -> Open project file"); };
  $("#proj-new").onclick = async () => {   // new theme on the chosen base; the current one is saved under Projects first
    if (hasWork()) { if (!confirm("Start a new theme based on \"" + S.base + "\"?\nYour current theme \"" + themeName() + "\" is saved under Projects first.")) return; await saveProject(); }
    await loadProject(Object.assign(BLANK(), { base: S.base }), "new theme based on " + S.base); $("#projects").close(); };
  $("#file-project").onchange = async (e) => {
    const f = e.target.files[0]; e.target.value = ""; if (!f) return;
    try {
      if (/\.zip$/i.test(f.name)) { $("#projects").close(); return importZip(f); }
      await loadProject(JSON.parse(await f.text()), f.name); $("#projects").close();
    } catch (er) { status("Open failed: " + er.message); }
  };

  $("#btn-export").onclick = () => {
    const { name, files } = exportFiles(), blob = window.MXBZip.build(files), a = document.createElement("a");
    a.href = URL.createObjectURL(blob); a.download = name + ".zip"; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 5000);
    status("Exported " + name + ".zip (" + (files.length - 2) + " files)");
  };
  $("#file-import").onchange = (e) => { const f = e.target.files[0]; e.target.value = ""; if (f) importZip(f); };
  async function importZip(f) {
    try {
      const files = await window.MXBZip.read(f), dec = new TextDecoder();
      const proj = files.find((x) => x.name.endsWith("editor-project.json"));
      if (proj) { await loadProject(JSON.parse(dec.decode(proj.data)), f.name); return; }
      remember("Import theme");
      {   // plain theme folder: dialogs + theme.css + theme.json
        files.forEach((x) => {
          const m = /dialogs\/([\w-]+)\.html$/i.exec(x.name);
          if (m) S.dialogs[m[1].toLowerCase()] = Object.assign(S.dialogs[m[1].toLowerCase()] || {}, { html: withIds(dec.decode(x.data)) });
          if (/theme\.css$/i.test(x.name)) S.css = dec.decode(x.data).replace(/^@import[^\n]*\n/, "");
          const r = /\/((?:img|fonts)\/[\w.-]+)$/i.exec(x.name); if (r) S.res.files[r[1]] = bytesDataUrl(x.data, r[1]);
          if (/^[^/]+\/preview\.png$/i.test(x.name)) S.info.preview = bytesDataUrl(x.data, "preview.png");
          if (/theme\.json$/i.test(x.name)) { try { applyThemeJson(JSON.parse(dec.decode(x.data))); } catch (er) { /* keep */ } }
        });
        const m = /^([^/]+)\//.exec(files[0] ? files[0].name : ""); if (m) S.name = m[1];
        syncHeader();
      }
      for (const n of Object.keys(S.dialogs)) { delete S.dialogs[n].orig; await loadDialog(n); }
      await loadVars(); if (page) openPage(page);
      status("Imported " + f.name);
    } catch (er) { status("Import failed: " + er.message); }
  }
  $("#file-pkz").onchange = async (e) => {
    const f = e.target.files[0]; if (!f) return;
    try {
      status("Reading " + f.name + " ...");
      assets = await window.MXBPkz.load(f, (d, n) => status("Reading " + f.name + " ... " + d + "/" + n));
      const b = bridge(); if (b) b.setAssets(assets);
      status("Game graphics loaded: " + Object.keys(assets.img).length + " sprites, " + Object.keys(assets.fonts).length + " fonts");
    } catch (er) { status("ui.pkz failed: " + er.message); }
  };

  // ------------------------------------------------------------------ resources: sprites, fonts, own files
  const MIME = { png: "image/png", jpg: "image/jpeg", jpeg: "image/jpeg", gif: "image/gif", webp: "image/webp", svg: "image/svg+xml",
                 ttf: "font/ttf", otf: "font/otf", woff: "font/woff", woff2: "font/woff2" };
  function dataUrlBytes(u) { const b = atob(u.split(",")[1] || ""), a = new Uint8Array(b.length); for (let i = 0; i < b.length; i++) a[i] = b.charCodeAt(i); return a; }
  function bytesDataUrl(bytes, name) { let s = ""; for (let i = 0; i < bytes.length; i += 32768) s += String.fromCharCode.apply(null, bytes.subarray(i, i + 32768));
    return "data:" + (MIME[(name.split(".").pop() || "").toLowerCase()] || "application/octet-stream") + ";base64," + btoa(s); }
  const readUrl = (f) => new Promise((res, rej) => { const r = new FileReader(); r.onload = () => res(r.result); r.onerror = rej; r.readAsDataURL(f); });
  const safeName = (n) => n.toLowerCase().replace(/[^a-z0-9._-]+/g, "-");
  async function addFile(f, folder) {
    const p = (folder || (/\.(ttf|otf|woff2?)$/i.test(f.name) ? "fonts" : "img")) + "/" + safeName(f.name);
    S.res.files[p] = await readUrl(f); return p;
  }
  let spriteNames = [], pick = null;
  async function loadSpriteNames() { try { spriteNames = await (await fetch(RT + "img/ui/index.json")).json(); } catch (e) { spriteNames = []; } }
  function usedSprites() {
    const used = new Set(), add = (s) => s && String(s).split(/\s+/).forEach((w) => w && used.add(w.toLowerCase().replace(/\.tga$/, "")));
    visibleDialogs().forEach((n) => { const d = S.dialogs[n]; if (!d) return;
      parse(d.html).content.querySelectorAll("*").forEach((el) => Array.from(el.attributes).forEach((a) => {
        if (/sprite|^knob$|^track$|^arrow-|^scroll-|^sort-sprites$|^sprite\d?$/.test(a.name)) add(a.value); })); });
    if (pageState) JSON.stringify(pageState).replace(/"([\w-]+)\.tga"/gi, (m, n) => { used.add(n.toLowerCase()); return m; });
    return used;
  }
  function renderRes() {
    // fonts
    const fb = $("#res-fonts"); fb.innerHTML = "";
    ["main", "chat", "data"].forEach((n) => {
      const row = document.createElement("div"); row.className = "fnt";
      const cur = S.res.fonts[n];
      row.innerHTML = "<b>" + n + "</b><span>" + (cur ? cur.replace(/^fonts\//, "") : "original bitmap font") + "</span>";
      const r = document.createElement("button"); r.textContent = "Replace"; r.onclick = () => { pick = { kind: "font", name: n }; $("#file-font").click(); };
      const x = document.createElement("button"); x.textContent = "Reset"; x.disabled = !cur; x.onclick = () => { remember("Reset font " + n); delete S.res.fonts[n]; refreshAll(); renderRes(); };
      row.appendChild(r); row.appendChild(x); fb.appendChild(row);
    });
    // own files
    const ul = $("#res-files"); ul.innerHTML = "";
    Object.keys(S.res.files).sort().forEach((p) => {
      const li = document.createElement("li");
      li.innerHTML = (p.startsWith("img/") ? '<img src="' + S.res.files[p] + '" alt="">' : "") + "<code>theme:" + p + "</code>";
      const c = document.createElement("button"); c.textContent = "Copy"; c.title = "Copy reference"; c.onclick = () => { navigator.clipboard && navigator.clipboard.writeText("theme:" + p); status("Copied theme:" + p); };
      li.appendChild(c);
      if (p.startsWith("img/")) { const u = document.createElement("button"); u.textContent = "Use"; u.title = "Use in the selected element";
        u.onclick = () => { if (!sel) { status("Select an element first"); return; } remember("Use file " + p);
          withEl(sel.dlg, sel.id, (el) => { if (el.tagName === "IMG") el.setAttribute("src", "theme:" + p); else el.innerHTML = '<img src="theme:' + p + '" alt="" style="max-width:100%;max-height:100%">'; }); };
        li.appendChild(u); }
      const d = document.createElement("button"); d.textContent = "Delete"; d.className = "danger";
      d.onclick = () => { remember("Delete file " + p); delete S.res.files[p];
        Object.keys(S.res.sprites).forEach((k) => { if (S.res.sprites[k] === p) delete S.res.sprites[k]; });
        Object.keys(S.res.fonts).forEach((k) => { if (S.res.fonts[k] === p) delete S.res.fonts[k]; }); refreshAll(); renderRes(); };
      li.appendChild(d); ul.appendChild(li);
    });
    if (!ul.children.length) ul.innerHTML = '<li class="muted">No own files yet.</li>';
    renderSprites();
  }
  function renderSprites() {
    const box = $("#res-sprites"), f = $("#sprite-filter").value.toLowerCase(), only = $("#sprite-page").checked;
    const used = only ? usedSprites() : null; box.innerHTML = "";
    const names = Array.from(new Set(spriteNames.concat(Object.keys(S.res.sprites)))).sort();
    names.filter((n) => (!f || n.includes(f)) && (!used || used.has(n))).slice(0, 400).forEach((n) => {
      const o = S.res.sprites[n], card = document.createElement("div"); card.className = "sprite" + (o !== undefined ? " changed" : "");
      const src = o === undefined ? (assets && assets.img[n]) || RT + "img/ui/" + n + ".png" : (o ? S.res.files[o] : "");
      card.innerHTML = '<div class="thumb">' + (src ? '<img loading="lazy" src="' + src + '" alt="">' : '<span class="muted">removed</span>') + '</div><div class="nm" title="' + n + '">' + n + "</div>";
      const bt = document.createElement("div"); bt.className = "bt";
      const r = document.createElement("button"); r.textContent = "Replace"; r.onclick = () => { pick = { kind: "sprite", name: n }; $("#file-sprite").click(); };
      const x = document.createElement("button"); x.textContent = "Remove"; x.onclick = () => { remember("Remove sprite " + n); S.res.sprites[n] = ""; refreshAll(); renderSprites(); };
      const z = document.createElement("button"); z.textContent = "Reset"; z.disabled = o === undefined; z.onclick = () => { remember("Reset sprite " + n); delete S.res.sprites[n]; refreshAll(); renderSprites(); };
      bt.appendChild(r); bt.appendChild(x); bt.appendChild(z); card.appendChild(bt); box.appendChild(card);
    });
    if (!box.children.length) box.innerHTML = '<p class="muted">No sprites' + (only ? " on this page" : "") + ".</p>";
  }
  $("#sprite-filter").oninput = renderSprites;
  $("#sprite-page").onchange = renderSprites;
  $("#file-sprite").onchange = async (ev) => { const f = ev.target.files[0]; ev.target.value = ""; if (!f || !pick) return;
    remember("Replace sprite " + pick.name); const p = await addFile(f, "img"); S.res.sprites[pick.name] = p; refreshAll(); renderRes(); status("Sprite " + pick.name + " replaced"); };
  $("#file-font").onchange = async (ev) => { const f = ev.target.files[0]; ev.target.value = ""; if (!f || !pick) return;
    remember("Replace font " + pick.name); const p = await addFile(f, "fonts"); S.res.fonts[pick.name] = p; refreshAll(); renderRes(); status("Font " + pick.name + " replaced"); };
  $("#file-res").onchange = async (ev) => { const fs = Array.from(ev.target.files); ev.target.value = ""; if (!fs.length) return;
    remember("Add " + fs.length + " file(s)"); for (const f of fs) await addFile(f); save(); renderRes(); status(fs.length + " file(s) added"); };

  // ------------------------------------------------------------------ header, undo, keys
  function syncHeader() { $("#theme-name").value = S.name; $("#theme-base").value = S.base; $("#extra-css").value = S.css || ""; syncInfo(); }
  // ---- theme details (theme.json) and preview picture (preview.png, 16:9) - shown in the game's Settings > Menus
  const INFO_KEYS = ["description", "author", "version", "game"];
  function syncInfo() {
    renderOptions();
    INFO_KEYS.forEach((k) => { const el = $("#info-" + k); if (el) el.value = (S.info || {})[k] || ""; });
    const img = $("#info-preview"); if (!img) return;
    img.src = (S.info || {}).preview || ""; img.hidden = !(S.info || {}).preview; $("#info-preview-none").hidden = !!(S.info || {}).preview;
  }
  INFO_KEYS.forEach((k) => { const el = $("#info-" + k); if (el) el.onchange = () => { remember("Theme info: " + k); S.info[k] = el.value.trim(); save(); }; });

  // ---- theme options (theme.json "options", see web/themeopts.js): the player changes them in the game under Settings > Menus > Customize
  const OPT_TYPES = ["color", "number", "choice", "image"], OPT_UNITS = ["", "u", "px", "%", "em", "s", "deg"];
  const OPT_ID = /^[a-z0-9_-]{1,40}$/, OPT_VAR = /^--[a-zA-Z0-9_-]{1,60}$/, OPT_COLOR = /^#([0-9a-f]{3}|[0-9a-f]{6}|[0-9a-f]{8})$/i;
  let inheritedOptions = [];   // options of the base theme chain (read only here, tried in the preview like the own ones)
  // the same checks as the engine's cleanDef: what is exported is what the game accepts
  function cleanOption(o) {
    if (!o || !OPT_ID.test(o.id || "") || !OPT_VAR.test(o["var"] || "") || OPT_TYPES.indexOf(o.type) < 0) return null;
    const r = { id: o.id, type: o.type, label: String(o.label || o.id).slice(0, 60), "var": o["var"] };
    if (o.group) r.group = String(o.group).slice(0, 30);
    if (o.type === "number") {
      r.min = isFinite(+o.min) ? +o.min : 0; r.max = isFinite(+o.max) ? +o.max : 100; if (r.max < r.min) r.max = r.min;
      r.step = +o.step > 0 ? +o.step : 1; if (OPT_UNITS.indexOf(o.unit || "") > 0) r.unit = o.unit;
    }
    if (o.type === "choice") {
      r.choices = (o.choices || []).filter((c) => c && /^[\w .%\/-]{1,40}$/.test(String(c.value))).slice(0, 24).map((c) => ({ value: String(c.value), label: String(c.label || c.value).slice(0, 40) }));
      if (!r.choices.length) return null;
    }
    if (o["default"] !== undefined && o["default"] !== "") r["default"] = o.type === "number" ? +o["default"] : o["default"];
    return r;
  }
  function optValueCss(d, v) {   // a value as the engine writes it (null = not valid)
    if (v === undefined || v === "") return null;
    if (d.type === "color") return OPT_COLOR.test(v) ? v : null;
    if (d.type === "choice") return (d.choices || []).some((c) => String(c.value) === String(v)) ? String(v) : null;
    if (d.type === "number") { const n = +v; if (!isFinite(n)) return null; const mn = d.min !== undefined && d.min !== "" && isFinite(+d.min) ? +d.min : 0, mx = d.max !== undefined && d.max !== "" && isFinite(+d.max) ? +d.max : 100; if (n < mn || n > mx) return null;
      return d.unit === "u" ? "calc(" + n + " * var(--u))" : n + (d.unit || ""); }
    return null;   // images need the player's own picture folder: not tried here
  }
  function optTryCss() {
    const all = inheritedOptions.concat(S.options), out = [];
    all.forEach((d) => { const v = optValueCss(d, S.optTry[d.id]); if (v !== null && OPT_VAR.test(d["var"] || "")) out.push("  " + d["var"] + ": " + v + " !important;"); });
    return out.length ? ":root {\n" + out.join("\n") + "\n}\n" : "";
  }
  function applyThemeJson(j) {   // a plain theme folder: base, details, options
    S.base = j.extends || "original";
    INFO_KEYS.forEach((k) => { if (typeof j[k] === "string") S.info[k] = j[k]; });
    S.options = (Array.isArray(j.options) ? j.options : []).map((o) => Object.assign({}, o)); S.optTry = {};
    syncInfo();
  }
  async function loadInheritedOptions() {   // the base theme chain, base first; a child overrides an option of the same id
    const chain = []; let th = S.base, n = 0;
    while (th && n++ < 8) { try { const r = await fetch(RT + "themes/" + encodeURIComponent(th) + "/theme.json"); const j = r.ok ? await r.json() : {}; chain.unshift(j); th = j.extends || (th !== "original" ? "original" : null); } catch (e) { th = null; } }
    const map = {}; chain.forEach((j) => (j.options || []).forEach((o) => { if (o && o.id) map[o.id] = o; }));
    inheritedOptions = Object.keys(map).map((k) => map[k]).filter((o) => !S.options.some((x) => x.id === o.id)); renderOptions();
  }
  function optInput(label, value, onchange, extra) {
    const l = document.createElement("label"); l.className = "opt-f"; l.appendChild(document.createTextNode(label + " "));
    const i = document.createElement("input"); i.value = value == null ? "" : value; i.spellcheck = false; if (extra) Object.assign(i, extra); i.onchange = () => onchange(i.value); l.appendChild(i); return l;
  }
  function tryControl(d) {   // try the option in the preview, as the player would in the Customize dialog
    const cur = S.optTry[d.id], set = (v) => { if (v === "" || v == null) delete S.optTry[d.id]; else S.optTry[d.id] = v; save(); pushPreview(); };
    const w = document.createElement("div"); w.className = "opt-try"; w.appendChild(document.createTextNode("Try "));
    if (d.type === "choice") {
      const sel = document.createElement("select"); [{ value: "", label: "(default)" }].concat(d.choices || []).forEach((c) => { const o = document.createElement("option"); o.value = c.value; o.textContent = c.label || c.value; sel.appendChild(o); });
      sel.value = cur || ""; sel.onchange = () => set(sel.value); w.appendChild(sel);
    } else if (d.type === "image") { const m = document.createElement("span"); m.className = "muted"; m.textContent = "(the player's own picture - not tried here)"; w.appendChild(m); }
    else {
      const i = document.createElement("input"); i.value = cur || ""; i.spellcheck = false; i.placeholder = d.type === "color" ? "#e0102b" : ((d.min == null ? 0 : d.min) + " ... " + (d.max == null ? 100 : d.max)); i.onchange = () => set(i.value.trim()); w.appendChild(i);
      if (d.type === "color") { const c = document.createElement("input"); c.type = "color"; c.value = OPT_COLOR.test(cur || "") && cur.length === 7 ? cur : "#e0102b"; c.oninput = () => { i.value = c.value; set(c.value); }; w.appendChild(c); }
      if (cur && optValueCss(d, cur) === null) { i.classList.add("bad"); i.title = "The game refuses this value"; }
    }
    return w;
  }
  function renderOptions() {
    const box = $("#opts"); if (!box) return; box.innerHTML = "";
    const edit = (i, fn, lab) => { remember(lab || "Theme option"); fn(S.options[i]); save(); renderOptions(); pushPreview(); };
    S.options.forEach((o, i) => {
      const card = document.createElement("div"); card.className = "opt-card"; const bad = !cleanOption(o); if (bad) card.classList.add("bad");
      const head = document.createElement("div"); head.className = "opt-head";
      const t = document.createElement("select"); OPT_TYPES.forEach((x) => { const e = document.createElement("option"); e.value = x; e.textContent = x; t.appendChild(e); }); t.value = o.type;
      t.onchange = () => edit(i, (d) => { d.type = t.value; }, "Theme option type");
      const x = document.createElement("button"); x.className = "x"; x.textContent = "x"; x.title = "Remove option"; x.onclick = () => edit(i, () => { S.options.splice(i, 1); }, "Remove theme option");
      head.appendChild(t); head.appendChild(optInput("id", o.id, (v) => edit(i, (d) => { d.id = v.trim(); }))); head.appendChild(x); card.appendChild(head);
      card.appendChild(optInput("Label", o.label, (v) => edit(i, (d) => { d.label = v; })));
      card.appendChild(optInput("Group", o.group, (v) => edit(i, (d) => { d.group = v; })));
      const vi = optInput("Variable", o["var"], (v) => edit(i, (d) => { d["var"] = v.trim(); }), { placeholder: "--my-accent" }); vi.querySelector("input").setAttribute("list", "opt-vars"); card.appendChild(vi);
      if (o.type !== "image") card.appendChild(optInput("Default", o["default"], (v) => edit(i, (d) => { d["default"] = v.trim(); })));
      if (o.type === "number") {
        const row = document.createElement("div"); row.className = "opt-row";
        ["min", "max", "step"].forEach((k) => row.appendChild(optInput(k, o[k], (v) => edit(i, (d) => { d[k] = v === "" ? undefined : +v; }), { size: 5 })));
        const u = document.createElement("select"); OPT_UNITS.forEach((q) => { const e = document.createElement("option"); e.value = q; e.textContent = q || "(none)"; u.appendChild(e); }); u.value = o.unit || ""; u.onchange = () => edit(i, (d) => { d.unit = u.value; });
        row.appendChild(document.createTextNode(" unit ")); row.appendChild(u); card.appendChild(row);
      }
      if (o.type === "choice") {
        const ta = document.createElement("textarea"); ta.rows = 3; ta.spellcheck = false; ta.placeholder = "value = Label (one per line)";
        ta.value = (o.choices || []).map((c) => c.value + (c.label && c.label !== c.value ? " = " + c.label : "")).join("\n");
        ta.onchange = () => edit(i, (d) => { d.choices = ta.value.split("\n").map((l) => { const m = /^\s*([^=]*?)\s*(?:=\s*(.*?))?\s*$/.exec(l); return m && m[1] ? { value: m[1], label: m[2] || m[1] } : null; }).filter(Boolean); });
        card.appendChild(ta);
      }
      if (bad) { const m = document.createElement("p"); m.className = "muted"; m.textContent = "Not exported yet: needs an id (a-z 0-9 _ -), a variable starting with -- and, for choices, at least one value."; card.appendChild(m); }
      else card.appendChild(tryControl(o));
      box.appendChild(card);
    });
    inheritedOptions.forEach((d) => { const clean = cleanOption(d) || d; const card = document.createElement("div"); card.className = "opt-card inherited";
      const h = document.createElement("div"); h.className = "opt-head"; h.textContent = clean.label + " (" + clean.type + ", " + clean["var"] + ") - from the base theme"; card.appendChild(h); card.appendChild(tryControl(clean)); box.appendChild(card); });
    const dl = $("#opt-vars"); if (dl) { dl.innerHTML = ""; (baseVars || []).slice(0, 400).forEach((v) => { const o = document.createElement("option"); o.value = v; dl.appendChild(o); }); }
    $("#opt-empty").hidden = !!(S.options.length || inheritedOptions.length);
  }
  $("#opt-add").onclick = () => { remember("Add theme option"); let n = 1; while (S.options.some((o) => o.id === "option-" + n)) n++; S.options.push({ id: "option-" + n, type: "color", label: "Option " + n, "var": "", "default": "" }); save(); renderOptions(); };
  $("#opt-reset").onclick = () => { S.optTry = {}; save(); renderOptions(); pushPreview(); };
  // any picture -> 640 x 360 PNG, cut to 16:9 from the middle
  $("#info-preview-file").onchange = (e) => {
    const f = e.target.files[0]; e.target.value = ""; if (!f) return;
    const img = new Image(), url = URL.createObjectURL(f);
    img.onload = () => {
      const c = document.createElement("canvas"); c.width = 640; c.height = 360;
      const s = Math.max(640 / img.width, 360 / img.height), w = img.width * s, h = img.height * s;
      c.getContext("2d").drawImage(img, (640 - w) / 2, (360 - h) / 2, w, h); URL.revokeObjectURL(url);
      remember("Theme preview"); S.info.preview = c.toDataURL("image/png"); syncInfo(); save(); status("Preview picture set (640 x 360, exported as preview.png)");
    };
    img.onerror = () => { URL.revokeObjectURL(url); status("Not a picture: " + f.name); };
    img.src = url;
  };
  $("#info-preview-clear").onclick = () => { if (!S.info.preview) return; remember("Theme preview removed"); delete S.info.preview; syncInfo(); save(); };
  $("#theme-name").onchange = () => { S.name = $("#theme-name").value.trim() || "my-theme"; save(); };
  // The base theme is the starting point of a theme, not an editing step: with own changes, choosing another base
  // starts a new theme (the current one is saved under Projects first); without changes it simply switches.
  function hasWork() {
    return Object.values(S.dialogs).some(isModified) || Object.keys(S.vars).length > 0 || !!(S.css || "").trim() ||
      Object.keys(S.res.files).length > 0 || Object.keys(S.res.sprites).length > 0 || Object.keys(S.res.fonts).length > 0 ||
      Object.keys(S.local || {}).length > 0 || Object.keys(S.locks || {}).length > 0 || Object.keys(S.scoped || {}).some((d) => Object.keys(S.scoped[d]).length > 0) || hasKinds();
  }
  $("#theme-base").onchange = async () => {
    const nb = $("#theme-base").value;
    if (hasWork()) {
      if (!confirm('Start a new theme based on "' + nb + '"?\n\nThe base theme is the starting point of a theme - choosing another one starts over.\n' +
                   'Your current theme "' + themeName() + '" is saved under Projects first, you can open it there anytime.')) { $("#theme-base").value = S.base; return; }
      await saveProject();
      await loadProject(Object.assign(BLANK(), { base: nb }), "new theme based on " + nb + ' ("' + themeName() + '" saved under Projects)');
      return;
    }
    S.base = nb;
    for (const n of Object.keys(S.dialogs)) delete S.dialogs[n];   // nothing changed: just load the templates of the new base
    if (page) for (const n of visibleDialogs()) await loadDialog(n);
    await loadVars(); if (page) openPage(page); save();
    status("Base theme: " + nb);
  };
  $("#btn-undo").onclick = () => { const e = stepUndo(); renderHistory(); followPage(e, "Undo"); };
  $("#btn-redo").onclick = () => { const e = stepRedo(); renderHistory(); followPage(e, "Redo"); };
  $("#hist-clear").onclick = () => { undo.length = 0; redo.length = 0; renderHistory(); };
  ["#opt-smart", "#opt-grid", "#opt-showgrid", "#opt-outlines"].forEach((s) => { $(s).onchange = pushPreview; });
  $("#opt-input").onchange = applyInput;
  $("#btn-help").onclick = () => $("#help").showModal();
  $("#tree-filter").oninput = renderTree;
  const pickPage = (i) => { if (i < 0 || i >= pages.length) return; testBack = []; setPage(i); openPage(pages[i]); };
  $("#page-group").onchange = () => { const a = areas()[$("#page-group").selectedIndex]; pickPage(pages.findIndex((p) => pageArea(p) === a)); };
  $("#page-tabs").onclick = (e) => { const b = e.target.closest("button[data-i]"); if (b) pickPage(+b.dataset.i); };
  $("#page-tabs").onkeydown = (e) => {   // arrows / Page Up / Page Down: neighbour page (also across areas)
    const d = { ArrowRight: 1, ArrowDown: 1, PageDown: 1, ArrowLeft: -1, ArrowUp: -1, PageUp: -1 }[e.key]; if (!d) return;
    e.preventDefault(); pickPage(pageIdx + d); const b = $("#page-tabs button.on"); if (b) b.focus();
  };
  document.querySelectorAll(".tabs button").forEach((b) => b.onclick = () => {
    document.querySelectorAll(".tabs button, .tab").forEach((x) => x.classList.remove("on"));
    b.classList.add("on"); $("#tab-" + b.dataset.tab).classList.add("on"); saveUi({ tab: b.dataset.tab });
  });
  function onKey(e) {
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "e") { e.preventDefault(); setMode(mode === "test" ? "design" : "test"); return; }
    if (mode === "test") {   // the UI gets the keys; only zoom stays with the editor
      if ((e.ctrlKey || e.metaKey) && ["+", "=", "-", "0"].includes(e.key)) { e.preventDefault(); if (e.key === "0") zoomTo(1); else zoomBy(e.key === "-" ? 0.8 : 1.25); }
      return;
    }
    if (e.target && /INPUT|TEXTAREA|SELECT/.test(e.target.tagName || "")) return;
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "z") { e.preventDefault(); $("#btn-undo").click(); return; }
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "y") { e.preventDefault(); $("#btn-redo").click(); return; }
    const ctrl = e.ctrlKey || e.metaKey, k = e.key.toLowerCase();
    if (ctrl && k === "a") { e.preventDefault(); const b = bridge(); if (b) { select(b.allKeys()); b.setSelection(selection); showInspector(); renderTree(); } return; }
    if (ctrl && !e.altKey && k === "v") { e.preventDefault(); paste(20); return; }
    if (ctrl && k === "s") { e.preventDefault(); saveProject(); return; }
    if (k === "t" && !e.altKey && (e.shiftKey || ctrl)) { e.preventDefault(); setTransform(ui.transform === false); return; }   // Shift+T (Ctrl+T only where the browser passes it on: Fullscreen)
    if (ctrl && (e.key === "+" || e.key === "=")) { e.preventDefault(); zoomBy(1.25); return; }
    if (ctrl && e.key === "-") { e.preventDefault(); zoomBy(1 / 1.25); return; }
    if (ctrl && e.key === "0") { e.preventDefault(); zoomTo(1); return; }
    if (ctrl && e.key === "1") { e.preventDefault(); zoomTo(1600 / fitWidth()); return; }
    if (e.key === "Escape") { hideMenu(); select([]); const b = bridge(); if (b) b.setSelection([]); showInspector(); renderTree(); return; }
    if (!selection.length) return;
    if (ctrl && e.altKey && k === "c") { e.preventDefault(); copyStyle(); return; }
    if (ctrl && e.altKey && k === "v") { e.preventDefault(); pasteStyle(); return; }
    if (ctrl && k === "c") { e.preventDefault(); copySel(); return; }
    if (ctrl && k === "l") { e.preventDefault(); setLock(selection.slice(), true); return; }
    if (ctrl && k === "d") { e.preventDefault(); copySel(); paste(20); return; }
    if (ctrl && (e.code === "BracketRight" || e.code === "BracketLeft")) { e.preventDefault(); moveLayer(e.code === "BracketRight" ? (e.shiftKey ? "front" : "up") : (e.shiftKey ? "back" : "down")); return; }
    const step = e.shiftKey ? 10 : 1, d = { ArrowLeft: [-step, 0], ArrowRight: [step, 0], ArrowUp: [0, -step], ArrowDown: [0, step] }[e.key];
    if (d) { e.preventDefault(); remember("Nudge"); applyBoxes(boxes().map((b) => ({ dlg: b.dlg, id: b.id, x: b.x + d[0], y: b.y + d[1], w: b.w, h: b.h }))); return; }
    if (e.key === "Delete") { e.preventDefault(); $("#btn-delete-el").click(); }
  }
  document.addEventListener("keydown", onKey);

  // ------------------------------------------------------------------ design / test mode
  // Design: clicks select and move elements. Test: the UI works like in the game - recorded clicks navigate
  // (states/nav.json from the recordings), value controls (check boxes, sliders, lists, tabs ...) change locally.
  let mode = "design", nav = { edges: [] }, testBack = [], simStates = {};
  fetch(stateUrl("nav.json")).then((r) => r.json()).then((j) => { nav = j; }).catch(() => {});
  function setMode(m) {
    mode = m; const b = bridge(); if (b) b.setMode(m);
    document.querySelectorAll("#mode-switch button").forEach((x) => x.classList.toggle("on", x.dataset.mode === m));
    document.body.classList.toggle("testing", m === "test");
    if (m === "test") { select([]); showInspector(); renderTree(); status("Test mode: use the UI like in the game - recorded clicks navigate, Esc goes back. Ctrl+E = design"); }
    else status("Design mode");
  }
  document.querySelectorAll("#mode-switch button").forEach((x) => x.onclick = () => setMode(x.dataset.mode));
  function gotoPage(file) {
    let i = pages.findIndex((p) => p.file === file && !p.under); if (i < 0) i = pages.findIndex((p) => p.file === file);   // (the page named after the top dialog, not one of its frames)
    if (i < 0) return false;
    if (/main-menu-main-menu/.test(file)) testBack = [];   // main menu = root of the test run
    setPage(i); openPage(pages[i]); return true;
  }
  const clone = (o) => JSON.parse(JSON.stringify(o));
  // key binding dialog ("press the key/button to assign", recorded in the game) for the test mode
  let waitDlg = null;
  const isWait = (d) => /^idd_wait_control$/i.test(d.name);
  function loadWaitDialog() {
    const wf = pages.find((p) => /wait-control/.test(p.file));
    if (wf) fetch(stateUrl(wf.file)).then((r) => r.json()).then((st) => { waitDlg = (st.dialogs || []).find(isWait) || null; }).catch(() => {});
  }
  // Back / Done / Cancel / OK / Close / No (and Esc) without a recorded click: like the game - back to where the
  // test came from, otherwise to the parent page (menu pages -> main menu, pit/garage/replay -> pit event info)
  const LIST_ENABLES = { id_sessionlist: ["id_serverinfo", "id_join", "id_spectate"] };
  const BACK_ITEMS = /^id_(back|done|cancel|ok|close|no|exit_back|return)$/i;
  function parentPage(file) {
    const f = (p) => (pages.find((x) => p.test(x.file)) || {}).file;
    if (/-(pit|replay)-/.test(file)) return f(/pit-time-trial-idd-eventinfo/) || f(/main-menu-main-menu/);
    return /main-menu-main-menu/.test(file) ? null : f(/main-menu-main-menu/);
  }
  function goBack(cur, why) {
    let to = testBack.pop();
    while (to && to === cur) to = testBack.pop();
    if (!to) to = parentPage(cur);
    if (!to || !gotoPage(to)) { status("Test: " + why + " - no page to go back to"); return true; }
    status("Test: " + why + " -> " + (pages.find((x) => x.file === to) || {}).label);
    return true;
  }
  function closeWait(st) {
    const s = clone(st); s.dialogs = s.dialogs.filter((d) => !isWait(d)); s.dialogs.forEach((d) => { d.blocked = 0; });
    simStates[page.file] = s; bridge().renderState(s); status("Test: key binding cancelled (simulation)");
  }
  function simGame(msg, st) {
    const p = msg.split("\t"), kind = p[0], cur = page && page.file, b = bridge();
    if (kind === "esc" && st && st.dialogs.some(isWait)) { closeWait(st); return true; }
    if (kind === "esc" && page && /main-menu-main-menu/.test(page.file)) {   // main menu: Esc asks "Exit MX Bikes?" like the game
      const ex = pages.find((x) => /main-menu-exit-confirm/.test(x.file)); if (ex) { gotoPage(ex.file); status("Test: Esc -> " + ex.label); } return true;
    }
    if (kind === "esc") return goBack(page && page.file, "Esc");
    if (["hover", "log", "ready", "kbd", "native"].includes(kind)) return true;   // no game here - nothing to show
    if (kind !== "click" && kind !== "act") { status("Test: '" + kind + "' (only in the game)"); return true; }
    if (!st) return true;
    const h = +p[1], name = (p[2] || "").toLowerCase(), action = p[3], value = p[4];
    const s = clone(st), dlg = s.dialogs.find((d) => d.h === h), it = dlg && dlg.items.find((i) => i.name.toLowerCase() === name);
    if (kind === "click" || action === "select") {   // recorded navigation?
      let e = nav.edges.find((x) => x.from === cur && x.item === name) || nav.edges.find((x) => dlg && x.dlg === dlg.name.toLowerCase() && x.item === name);
      // tabs: only one direction was recorded (World -> Local) - another tab of the same bar leads back to the page
      // the recorded tab click came from (Local -> World)
      if (!e && it && it.type === 2 && dlg && dlg.items.filter((i) => i.type === 2 && (i.group || 0) === (it.group || 0)).length === 2) {   // (two tabs: the other one is certain)
        const back = nav.edges.find((x) => x.to === cur && x.dlg === dlg.name.toLowerCase() && x.item !== name &&
          (dlg.items.find((i) => i.name.toLowerCase() === x.item) || {}).type === 2);
        if (back) e = { to: back.from };
      }
      if (e && e.to !== cur && pages.some((x) => x.file === e.to)) {
        if (!(it && it.type === 2)) testBack.push(cur);   // tabs are views of one page, not a step back
        gotoPage(e.to); status("Test: " + p[2] + " -> " + pages.find((x) => x.file === e.to).label); return true;
      }
    }
    if (dlg && isWait(dlg) && name === "id_cancel") { closeWait(st); return true; }
    if (kind === "click" && BACK_ITEMS.test(name)) return goBack(cur, p[2]);   // no recorded click for it (checked above)
    // a binding button on the input pages opens the game's "press a key" dialog
    if (kind === "click" && dlg && /^idd_input\d?_options$/i.test(dlg.name) && it && it.type === 1 && waitDlg) {
      s.dialogs.forEach((d) => { d.blocked = 1; });
      const w = clone(waitDlg); w.visible = 1; w.blocked = 0;
      if (s.dialogs.some((d) => d.h === w.h)) w.h += 1000003;
      const tt = w.items.find((i) => i.name.toLowerCase() === "id_title"); if (tt) tt.text = it.text || p[2];
      s.dialogs.push(w); simStates[cur] = s; b.renderState(s);
      status('Test: the game now waits for the key/button for "' + (it.text || p[2]) + '" - keyboard/gamepad navigation is off. Cancel or Esc closes it (simulation)');
      return true;
    }
    if (!it) { status("Test: " + p[2] + " - not part of this recording"); return true; }
    const T = it.type; let done = true;
    if (T === 2 && (kind === "click" || action === "select")) dlg.items.forEach((i) => { if (i.type === 2 && (i.group || 0) === (it.group || 0)) i.active = i === it ? 1 : 0; });
    else if (T === 5) it.checked = action === "set" ? +value : it.checked ? 0 : 1;
    else if (T === 6) dlg.items.forEach((i) => { if (i.type === 6 && (i.group || 0) === (it.group || 0)) i.checked = i === it ? 1 : 0; });
    else if (T === 4 && (action === "set" || action === "inc" || action === "dec")) {
      const steps = it.count || 0;
      let v = action === "set" ? +value : (+it.value || 0) + (action === "inc" ? 1 : -1) * (steps ? 1 : 0.05);
      v = steps ? Math.max(0, Math.min(steps, Math.round(v))) : Math.max(it.min || 0, Math.min(it.max || 1, v));
      it.value = v; it.pos = steps ? v / steps : (v - (it.min || 0)) / (((it.max || 1) - (it.min || 0)) || 1);
      if (b.sliderText) b.sliderText(dlg, it, v);   // the value text the game would show (learned scale)
    }
    else if (T === 9 && (action === "pick" || action === "step") && it.entries && it.entries.length) {
      const n = it.entries.length, v = action === "pick" ? +value : ((it.sel >= 0 ? it.sel : 0) + +value + n) % n;
      it.sel = v; it.text = it.entries[v]; it.open = 0;
    }
    else if (T === 8 && action === "select") {
      it.sel = +value;
      // like the game: picking a row enables the buttons that act on it (server list: Info, Join, Spectate)
      const on = LIST_ENABLES[name];
      if (on && +value >= 0) s.dialogs.forEach((d) => d.items.forEach((i) => { if (on.includes(i.name.toLowerCase())) i.disabled = 0; }));
    }
    else if (T === 7 && (action === "commit" || action === "input" || action === "blur")) it.text = value || "";
    else done = false;
    if (done) { simStates[cur] = s; b.renderState(s); status("Test: " + p[2] + (action ? " " + action + (value !== undefined && value !== "" ? " " + value : "") : "") + " (simulated)"); }
    else status("Test: " + p[2] + " " + (action || "click") + " - would happen in the game (no recording for this)");
    return true;
  }

  // ------------------------------------------------------------------ transform handles + zoom
  function setTransform(on) {
    saveUi({ transform: on }); const b = bridge(); if (b) b.setOptions({ transform: on });
    $("#btn-transform").classList.toggle("on", on); status("Transform handles " + (on ? "on" : "off") + " (Shift+T)");
  }
  $("#btn-transform").onclick = () => setTransform(ui.transform === false);
  // window shape of the preview: 16:9 is the template; wider / narrower shapes show how a flow layout (mxbui-original) adapts
  const SHAPES = { "16:9": 1600, "21:9": 2100, "32:9": 3200, "16:10": 1440, "4:3": 1200, "5:4": 1125 };
  let flowTheme = false;   // the base theme lays its pages out by Flexbox / Grid (--own-flow: 1, e.g. mxbui-original): only then other shapes
  const shapeW = () => (flowTheme && SHAPES[$("#opt-shape") ? $("#opt-shape").value : "16:9"]) || 1600;
  function syncShape() {
    const w = $("#preview").contentWindow;
    try { flowTheme = w.getComputedStyle(w.document.documentElement).getPropertyValue("--own-flow").trim() === "1"; } catch (e) { flowTheme = false; }
    const o = $("#opt-shape"); if (o) { o.disabled = !flowTheme; o.title = flowTheme ? o.dataset.tip || o.title : "Only for themes with the adaptive layout (mxbui-original, mxbui-dark): the classic themes are always 16:9"; }
    const b = bridge(); if (b && b.setShape) b.setShape(shapeW());
    applyZoom();
  }
  if ($("#opt-shape")) { $("#opt-shape").value = ui.shape && SHAPES[ui.shape] ? ui.shape : "16:9"; $("#opt-shape").dataset.tip = $("#opt-shape").parentNode.title; $("#opt-shape").onchange = () => { saveUi({ shape: $("#opt-shape").value }); syncShape(); }; }
  let zoom = 1;   // 1 = fit the panel; the iframe is resized, so the runtime renders sharp at every zoom level
  let scale = 1;   // screen pixels per template pixel (the iframe always renders 1600 x 900)
  // width on the screen of the 1600 px picture; the preview also shows MARGIN px around it (outlines at the edge stay visible)
  const MARGIN = 15;
  function fitWidth() { const w = $("#stage-wrap"), k = Math.min((w.clientWidth - 2) / (shapeW() + 2 * MARGIN), (w.clientHeight - 2) / (900 + 2 * MARGIN)); return Math.max(320, 1600 * k); }
  // The preview always renders at 1600 x 900 (1 template pixel = 1 pixel, like the game's template) and is only scaled
  // with CSS - zooming never re-lays out or re-draws the UI, so nothing jumps or flickers.
  function applyZoom(cx, cy) {
    const w = $("#stage-wrap"), box = $("#zoom-box"), f = $("#preview"), wr = w.getBoundingClientRect();
    const oldW = box.offsetWidth || 1, oldH = box.offsetHeight || 1;
    const px = cx === undefined ? wr.width / 2 : cx - wr.left, py = cy === undefined ? wr.height / 2 : cy - wr.top;
    const fx = (w.scrollLeft + px - box.offsetLeft) / oldW, fy = (w.scrollTop + py - box.offsetTop) / oldH;
    scale = fitWidth() * zoom / 1600;
    const W = Math.round((shapeW() + 2 * MARGIN) * scale), Hh = Math.round((900 + 2 * MARGIN) * scale);
    box.style.width = W + "px"; box.style.height = Hh + "px";
    f.style.width = (shapeW() + 2 * MARGIN) + "px";
    f.style.transform = "scale(" + scale + ")";
    w.classList.toggle("zoomed", zoom > 1.001);
    w.scrollLeft = box.offsetLeft + fx * W - px; w.scrollTop = box.offsetTop + fy * Hh - py;
    $("#zoom-val").textContent = Math.round(scale * 100) + "%"; $("#zoom-val").title = "1 template pixel = " + scale.toFixed(2) + " screen pixels (click: 100% = 1:1)";
    const b = bridge(); if (b && b.setScale) b.setScale(scale);
    clearTimeout(sharpTimer);   // when zooming has stopped: redraw sharp for this size
    sharpTimer = setTimeout(() => { const bb = bridge(); if (bb && bb.setRenderScale) bb.setRenderScale(scale * (window.devicePixelRatio || 1) / (bb.baseDpr || window.devicePixelRatio || 1)); }, 250);
  }
  let sharpTimer = null;
  function zoomTo(z, cx, cy) { zoom = Math.max(1, Math.min(8, z)); applyZoom(cx, cy); }
  function zoomBy(fct, cx, cy) { zoomTo(zoom * fct, cx, cy); }
  $("#zoom-in").onclick = () => zoomBy(1.25);
  $("#zoom-out").onclick = () => zoomBy(1 / 1.25);
  $("#zoom-fit").onclick = () => zoomTo(1);
  $("#zoom-val").onclick = () => zoomTo(1600 / fitWidth());   // 100 %: one template pixel per screen pixel
  $("#stage-wrap").addEventListener("wheel", (e) => { if (e.ctrlKey) { e.preventDefault(); zoomBy(e.deltaY < 0 ? 1.15 : 1 / 1.15, e.clientX, e.clientY); } }, { passive: false });
  window.addEventListener("resize", () => applyZoom());
  $("#btn-fullscreen").onclick = async () => {   // fullscreen + keyboard lock: lets the editor receive Ctrl+T / Ctrl+W / Ctrl+N
    try {
      if (document.fullscreenElement) { await document.exitFullscreen(); return; }
      await document.documentElement.requestFullscreen();
      if (navigator.keyboard && navigator.keyboard.lock) await navigator.keyboard.lock(["KeyT", "KeyW", "KeyN"]);
      status("Fullscreen: Shift+T or Ctrl+T toggle the transform handles (Esc: hold to leave fullscreen)");
    } catch (e) { status("Fullscreen not available: " + e.message); }
  };
  document.addEventListener("fullscreenchange", () => setTimeout(() => applyZoom(), 50));

  // ------------------------------------------------------------------ start
  (async function init() {
    try {
      const rec = await DB.get(AUTOSAVE).catch(() => null), saved = rec ? rec.data : localStorage.getItem(STORE);   // localStorage: older editor versions
      if (saved) Object.assign(S, JSON.parse(saved));
    } catch (e) { /* fresh start */ }
    fixRes(); await loadSpriteNames(); renderRes();
    syncHeader();
    pages = await (await fetch(stateUrl("index.json"))).json();
    // order: areas as in the game's flow (first appearance), pages inside an area by recording order (file number)
    const order = areas().filter((a) => a !== "Modals" && a !== "MXB-UI").concat(areas().filter((a) => a === "Modals" || a === "MXB-UI").sort((a, b) => (a === "Modals" ? -1 : 1) - (b === "Modals" ? -1 : 1))), num = (p) => parseInt(p.file, 10) || 0;
    pages.sort((a, b) => order.indexOf(pageArea(a)) - order.indexOf(pageArea(b)) || (a.under ? 0 : 1) - (b.under ? 0 : 1) || num(a) - num(b));   // (frames first)
    loadWaitDialog();
    await loadVars();
    const last = Math.max(0, pages.findIndex((p) => p.file === ui.page));
    setPage(last);
    if (ui.tab) { const b = document.querySelector('.tabs button[data-tab="' + ui.tab + '"]'); if (b) b.click(); }
    $("#btn-transform").classList.toggle("on", ui.transform !== false);   // saved setting, not the HTML default
    renderKinds();
    await loadHistory(); histReady = true;
    renderHistory(); applyZoom();
    openPage(pages[last]);
  })().catch((e) => status("Start failed: " + e.message));
})();
