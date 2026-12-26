/* MXB-UI - theme options: a theme declares options in its theme.json, the player changes them in Settings > Menus ("Customize"),
 * the engine writes them as CSS variables into the cascade layer  mxl.user  (themes/README.md, "Theme options").
 *
 *   theme.json:  "options": [ { "id": "accent", "type": "color", "label": "Accent colour", "group": "Colours", "var": "--tl-accent", "default": "#e0102b" },
 *                             { "id": "tile-race", "type": "image", "label": "Race tile", "var": "--tl-img-race" },
 *                             { "id": "radius", "type": "number", "label": "Corner radius", "var": "--tl-r", "min": 0, "max": 16, "step": 1, "unit": "u", "default": 6 },
 *                             { "id": "density", "type": "choice", "label": "Density", "var": "--tl-density", "choices": [ { "value": "cosy", "label": "Cosy" } ], "default": "cosy" } ]
 *   Labels, groups and choice labels are English texts: a language pack translates them like every MXB-UI text (the English text is the key;
 *   a theme that brings its own option texts adds them to tools/i18n/extra.json so they are in the catalogue).
 *   The options of the parent themes ("extends") are inherited, a child overrides an option of the same id.
 *
 * Applying: <style id="mx-user-theme"> with  @layer mxl.user { :root { --var: value !important; } }  - an !important declaration in a layer beats
 * every normal declaration of the theme (and its !important ones: with !important the layers are compared in the reverse order).
 * Only variables the theme declared are written, and only values that pass the check of their type:
 *   color  #RGB / #RRGGBB / #RRGGBBAA          number  within min / max (unit "u" = calc(n * var(--u)), "px", "%", "em", "s", "deg" or none)
 *   choice one of the declared values           image   a file NAME (letters, digits, space, . _ - ( ), a picture extension) from the player's folder
 *                                               <save path>\mxb-ui\store\theme-images\<theme>\  - the page builds the address itself
 *                                               (https://mxbuser.example/theme-images/<theme>/<file>; that host maps only the store folder).
 *                                               No external addresses, nothing that is not a name from that folder.
 * Storage: localStorage "mxbui.theme.opt.<theme>" = JSON { id: value } (store.js mirrors it into ui-settings.js: survives a reinstall),
 * plus "mxbui.theme.optcss.<theme>" = the generated CSS (applied at once at the next start, before the theme.json is read; not mirrored).
 * The Customize dialog is a popup of the theme's popup look (popup.js): at most 4 options per page, colours as hex fields with a chip row
 * (current colour / the theme's default), the others as drop-down lists; an empty field or the first entry = the theme's own value.
 * The list of the player's pictures comes from the plugin: page -> "themeimgs\tlist\t<theme>", plugin -> {"type":"themeimgs","files":[{name,size}]}.
 */
(function (root) {
  "use strict";
  var KEY = "mxbui.theme.opt.", CSSKEY = "mxbui.theme.optcss.";
  var NAME = "idd_mxbui_themeopts", HANDLE = 0x7f00a015, PER = 4, MAXOPT = 64;
  var UNITS = ["", "u", "px", "%", "em", "s", "deg"];
  var theme = root.MXB_THEME || "", defs = [], values = {}, files = null, loaded = false;
  var isOpen = false, page = 0, rerender = function () {}, styleEl = null;

  function tr(k, d) { return root.MXB && root.MXB.t ? root.MXB.t(k, d) : d; }
  function ls(k, v) { try { if (v === undefined) return root.localStorage.getItem(k) || ""; if (v === null) root.localStorage.removeItem(k); else root.localStorage.setItem(k, v); } catch (e) {} return ""; }
  function post(m) { if (root.chrome && root.chrome.webview) root.chrome.webview.postMessage(m); }
  function inGame() { return !!(root.chrome && root.chrome.webview); }

  // ---- the declarations of a theme.json ----
  function cleanDef(o) {
    if (!o || typeof o !== "object") return null;
    var id = String(o.id || ""), type = String(o.type || ""), v = String(o["var"] || "");
    if (!/^[a-z0-9_-]{1,40}$/.test(id) || !/^--[a-zA-Z0-9_-]{1,60}$/.test(v) || ["color", "image", "number", "choice"].indexOf(type) < 0) return null;
    var d = { id: id, type: type, "var": v, label: String(o.label || id).slice(0, 60), group: String(o.group || "").slice(0, 30), def: o["default"] };
    if (type === "number") {
      d.min = isFinite(+o.min) ? +o.min : 0; d.max = isFinite(+o.max) ? +o.max : 100; if (d.max < d.min) d.max = d.min;
      d.step = +o.step > 0 ? +o.step : 1; d.unit = UNITS.indexOf(String(o.unit || "")) >= 0 ? String(o.unit || "") : "";
      if (Math.floor((d.max - d.min) / d.step) > 400) d.step = (d.max - d.min) / 400;
    }
    if (type === "choice") {
      d.choices = (Array.isArray(o.choices) ? o.choices : []).slice(0, 24).map(function (c) {
        return { value: String((c && c.value) === undefined ? "" : c.value), label: String((c && (c.label || c.value)) || "").slice(0, 40) };
      }).filter(function (c) { return /^[\w .%\/-]{1,40}$/.test(c.value); });
      if (!d.choices.length) return null;
    }
    return d;
  }
  function fetchJson(url) {
    return fetch(url, { cache: "no-store" }).then(function (r) { return r.ok ? r.json() : null; }).catch(function () { return null; });
  }
  function loadDefs(cb) {   // the chain of the theme (base first), their "options" merged by id
    var chain = [], seen = {};
    (function next(t) {
      if (!t || seen[t] || chain.length > 8 || !/^[\w.-]{1,64}$/.test(t)) return finish();
      seen[t] = 1;
      fetchJson("themes/" + encodeURIComponent(t) + "/theme.json").then(function (j) {
        chain.unshift(j || {});
        var e = j && j.extends ? String(j.extends) : (t !== "original" ? "original" : "");
        next(e);
      });
    })(theme);
    function finish() {
      var map = {}, order = [];
      chain.forEach(function (j) {
        (Array.isArray(j.options) ? j.options : []).forEach(function (o) {
          var d = cleanDef(o); if (!d) return;
          if (!map[d.id]) order.push(d.id);
          map[d.id] = d;
        });
      });
      defs = order.slice(0, MAXOPT).map(function (id) { return map[id]; });
      loaded = true; cb && cb();
    }
  }

  // ---- values ----
  function readValues() { try { var j = JSON.parse(ls(KEY + theme) || "{}"); values = j && typeof j === "object" ? j : {}; } catch (e) { values = {}; } }
  function saveValues() { var k = Object.keys(values); ls(KEY + theme, k.length ? JSON.stringify(values) : null); }
  function numStr(n) { return String(Math.round(n * 1000) / 1000); }
  function validValue(d, v) {
    if (v === undefined || v === null || v === "") return null;
    v = String(v);
    if (d.type === "color") return /^#([0-9a-fA-F]{3}|[0-9a-fA-F]{6}|[0-9a-fA-F]{8})$/.test(v) ? v.toLowerCase() : null;
    if (d.type === "number") { var n = +v; if (!isFinite(n)) return null; n = Math.min(d.max, Math.max(d.min, n)); return numStr(n); }
    if (d.type === "choice") return d.choices.some(function (c) { return c.value === v; }) ? v : null;
    if (d.type === "image") return /^[\w .()\-]{1,80}\.(png|jpe?g|webp|gif)$/i.test(v) && v.indexOf("..") < 0 ? v : null;
    return null;
  }
  function cssValue(d, v) {
    if (d.type === "number") return d.unit === "u" ? "calc(" + v + " * var(--u))" : v + d.unit;
    if (d.type === "image") return 'url("' + (inGame() ? "https://mxbuser.example/" : "") + "theme-images/" + encodeURIComponent(theme) + "/" + encodeURIComponent(v) + '")';
    return v;
  }
  function buildCss() {
    var rules = [];
    defs.forEach(function (d) { var v = validValue(d, values[d.id]); if (v !== null) rules.push(d["var"] + ": " + cssValue(d, v) + " !important;"); });
    return rules.length ? "@layer mxl.user { :root { " + rules.join(" ") + " } }" : "";
  }
  function setStyle(css) {
    if (!styleEl) { styleEl = document.getElementById("mx-user-theme"); if (!styleEl) { styleEl = document.createElement("style"); styleEl.id = "mx-user-theme"; (document.head || document.documentElement).appendChild(styleEl); } }
    if (styleEl.textContent !== css) { styleEl.textContent = css; try { root.dispatchEvent(new Event("resize")); } catch (e) {} }   // (the lists and the text fit measure again)
  }
  function apply() { var css = buildCss(); ls(CSSKEY + theme, css || null); setStyle(css); }
  function setValue(d, v) {   // "" / null / undefined = back to the theme's own value; a value that fails its check changes nothing (returns false)
    if (v === "" || v === null || v === undefined) delete values[d.id];
    else { var ok = validValue(d, v); if (ok === null) return false; values[d.id] = ok; }
    saveValues(); apply();
    return true;
  }

  // ---- the dialog ----
  function pages() { return Math.max(1, Math.ceil(defs.length / PER)); }
  function chips(list) {   // a row of colour chips: the current colour (big) and the theme's default (small square)
    var w = 560, cw = Math.floor(w / PER), svg = '<svg xmlns="http://www.w3.org/2000/svg" width="' + w + '" height="62" viewBox="0 0 ' + w + ' 62">';
    list.forEach(function (d, i) {
      var cur = validValue(d, values[d.id]), def = validValue(d, d.def) || "#808080", x = i * cw + 4;
      svg += '<rect x="' + x + '" y="2" width="' + (cw - 12) + '" height="34" rx="5" fill="' + (cur || def) + '" stroke="#00000055"/>' +
             '<rect x="' + (x + cw - 36) + '" y="26" width="16" height="16" rx="3" fill="' + def + '" stroke="#00000066"/>' +
             '<text x="' + x + '" y="55" font-family="Arial, sans-serif" font-size="12" fill="#303030">' + String(tr(d.label, d.label)).replace(/[<>&"]/g, "").slice(0, 18) + (cur ? "" : defTxt()) + "</text>";
    });
    return "data:image/svg+xml;utf8," + encodeURIComponent(svg + "</svg>");
  }
  function defTxt() { return " " + tr("htmlui.to_default", "(theme default)"); }
  function entriesOf(d) {
    var def = tr("htmlui.to_default", "(theme default)");
    if (d.type === "choice") return [def].concat(d.choices.map(function (c) { return tr(c.label, c.label); }));
    if (d.type === "number") { var a = [def], n = 0; for (var v = d.min; v <= d.max + 1e-9 && n < 401; v += d.step, n++) a.push(numStr(v) + (d.unit && d.unit !== "u" ? d.unit : "")); return a; }
    if (d.type === "image") return [def].concat((files || []).map(function (f) { return f.name; })).concat([tr("htmlui.to_folder", "Open the pictures folder ...")]);
    return [def];
  }
  function selOf(d) {
    var cur = validValue(d, values[d.id]); if (cur === null) return 0;
    if (d.type === "choice") { for (var i = 0; i < d.choices.length; i++) if (d.choices[i].value === cur) return i + 1; return 0; }
    if (d.type === "number") return Math.max(0, Math.min(Math.floor((d.max - d.min) / d.step) + 1, Math.round((+cur - d.min) / d.step) + 1));
    if (d.type === "image") { var k = (files || []).map(function (f) { return f.name; }).indexOf(cur); return k < 0 ? 0 : k + 1; }
    return 0;
  }
  function dialogs() {
    if (!isOpen || !root.MXBPopup || !defs.length) return [];
    page = Math.max(0, Math.min(pages() - 1, page));
    var list = defs.slice(page * PER, page * PER + PER), inputs = [], selects = [], lastGroup = null, colors = [];
    list.forEach(function (d) {
      var head = d.group && d.group !== lastGroup ? tr(d.group, d.group) : undefined; lastGroup = d.group || lastGroup;
      if (d.type === "color") { colors.push(d); inputs.push({ name: "mx_to_" + d.id, label: tr(d.label, d.label), value: values[d.id] || "", maxlen: 9, heading: head }); }
      else selects.push({ name: "mx_to_" + d.id, label: tr(d.label, d.label), entries: entriesOf(d), sel: selOf(d), heading: head });
    });
    var btns = [{ name: "mx_to_reset", text: tr("htmlui.to_reset", "Reset all") }];
    if (pages() > 1) btns.push({ name: "mx_to_page", text: tr("htmlui.to_page", "Page") + " " + (page + 1) + " / " + pages() });
    btns.push({ name: "mx_to_close", text: tr("htmlui.to_close", "Close") });
    var d = root.MXBPopup.build({ name: NAME, handle: HANDLE, title: tr("htmlui.to_title", "Customize") + ": " + theme,
      text: tr("htmlui.to_text", "Changes apply at once. An empty colour field or \"(theme default)\" uses the theme's own value."),
      selects: selects, inputs: inputs, image: colors.length ? { name: "mx_to_chips", url: chips(colors), w: 560, h: 62 } : undefined, buttons: btns });
    d.onAct = onAct;
    return [d];
  }
  function find(name) { var id = String(name).replace(/^mx_to_/i, "").toLowerCase(); for (var i = 0; i < defs.length; i++) if (defs[i].id === id) return defs[i]; return null; }
  function onAct(name, action, value) {
    var n = String(name || "").toLowerCase();
    if (n === "mx_to_close") { if (action === "click" || action === "select") { isOpen = false; rerender(); } return true; }
    if (n === "mx_to_reset") { if (action !== "click" && action !== "select") return true; values = {}; saveValues(); apply(); rerender(); return true; }
    if (n === "mx_to_page") { if (action !== "click" && action !== "select") return true; page = (page + 1) % pages(); rerender(); return true; }
    var d = find(n); if (!d) return true;
    if (d.type === "color") {   // typing: the colour applies as soon as the text is a valid colour (no redraw: the field keeps its focus); Enter redraws the chip row
      if (action === "cancel") return true;
      var v = String(value == null ? "" : value).trim();
      if (v === "" || validValue(d, v) !== null) { setValue(d, v); if (action === "enter") rerender(); }
      return true;
    }
    if (action !== "pick") return true;
    var i = +value;
    if (d.type === "image") {
      var fl = files || [];
      if (i === fl.length + 1) { post("themeimgs\tfolder\t" + theme); post("themeimgs\tlist\t" + theme); rerender(); return true; }   // (the last entry opens the folder)
      setValue(d, i <= 0 ? "" : (fl[i - 1] || {}).name || "");
    } else if (d.type === "choice") setValue(d, i <= 0 ? "" : (d.choices[i - 1] || {}).value);
    else if (d.type === "number") setValue(d, i <= 0 ? "" : d.min + (i - 1) * d.step);
    rerender();
    return true;
  }

  function open() {
    if (!loaded) { loadDefs(function () { open(); }); return; }
    if (!defs.length) return;
    page = 0; isOpen = true; post("themeimgs\tlist\t" + theme); rerender();
  }
  function msg(m) {
    if (!m || m.type !== "themeimgs") return false;
    if (m.theme && m.theme !== theme) return true;
    files = (Array.isArray(m.files) ? m.files : []).filter(function (f) { return f && validValue({ type: "image" }, f.name) !== null; }).slice(0, 200);
    if (isOpen) rerender();
    return true;
  }

  // ---- start: the CSS of the last time at once, then the theme.json is read and everything is checked and written again ----
  readValues();
  (function () { var c = ls(CSSKEY + theme); if (c && /^@layer mxl\.user \{ :root \{[^{}<>]*\} \}$/.test(c)) setStyle(c); })();
  loadDefs(function () { apply(); });

  root.MXBThemeOpts = {
    NAME: NAME, HANDLE: HANDLE, dialogs: dialogs, msg: msg, open: open, init: function (r) { rerender = r || rerender; },
    files: function () { return (files || []).slice(); }, options: function () { return defs.slice(); }, has: function () { return defs.length > 0; }, ready: function () { return loaded; },
    value: function (id) { return values[id]; }, set: function (id, v) { for (var i = 0; i < defs.length; i++) if (defs[i].id === id) return setValue(defs[i], v); return false; },
    reset: function () { values = {}; saveValues(); apply(); }, css: buildCss
  };
})(window);
