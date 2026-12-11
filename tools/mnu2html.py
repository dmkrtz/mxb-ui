"""mnu2html - translates PiBoSo menu files (*.mnu, from ui.pkz) 1:1 into HTML templates for MXB-UI.

Pure translation: every setting of the .mnu (rect, colors, font, sprites, sizes, switches) becomes an attribute,
nothing is changed. The result is the theme "original" (pixel-exact like the game). Deviations from the original
belong in a separate theme: either by hand or via a fix list (--fixes, e.g. fixes-original-mxbui.json).

Usage (development, not at runtime):
    python tools/mnu2html.py --game "C:/Program Files/MX Bikes" --game "<Steam>/MX Bikes" --out web/themes/original/dialogs
    python tools/mnu2html.py --game ... --game ... --fixes tools/fixes-original-mxbui.json --only-fixed --out web/themes/original-mxbui/dialogs

Every template contains one placeholder per game element, e.g.
    <mx-slider item="id_drawdist" knob="slider_box" track="slider" style="--x:780; --y:300; --w:300; --h:20"></mx-slider>
Positions in pixels of the 1600x900 template. If a value does not match in all given game versions
(or the element exists in only one), it is omitted: then the value reported by the game at runtime applies.
The order follows the menu file (= drawing order: later elements are on top).
All attributes: web/themes/README.md, section "Attribut-Referenz".
"""
import argparse
import io
import json
import os
import re
import zipfile

TAGS = {
    "item_button": "mx-button", "item_tab": "mx-tab", "item_spin": "mx-spin", "item_slider": "mx-slider",
    "item_checkbox": "mx-checkbox", "item_radio": "mx-radio", "item_editbox": "mx-edit", "item_list": "mx-list",
    "item_pull": "mx-pull", "item_text": "mx-text", "item_bitmap": "mx-bitmap", "item_darkbox": "mx-darkbox",
}
W, H = 1600, 900

# Fixes (only with --fixes): JSON  dialog -> element -> {"attrs": additional HTML attributes,
#   "rect": [x, y, w, h] new position, "why": reason}. Elements with a changed position get "moved".
FIXES = {}
HEADER = ""   # header comment of the theme file (JSON key "_theme")
import re as _re
ATTR_RE = _re.compile(r'([A-Za-z][\w-]*)(?:="([^"]*)")?')


def parse_blocks(text):
    """.mnu -> tree of {'key', 'props': [(k, v)], 'children': [...]}"""
    lines = [l.strip() for l in text.replace("\r", "").split("\n")]
    lines = [l for l in lines if l and not l.startswith("//")]
    root = {"key": "root", "props": [], "children": []}
    stack, i = [root], 0
    while i < len(lines):
        l = lines[i]
        if l == "}":
            stack.pop()
        elif l == "{":
            pass
        elif i + 1 < len(lines) and lines[i + 1] == "{":
            node = {"key": l, "props": [], "children": []}
            stack[-1]["children"].append(node)
            stack.append(node)
            i += 1
        else:
            k, _, v = l.partition(" ")
            stack[-1]["props"].append((k, v.strip()))
        i += 1
    return root


def prop(node, key):
    for k, v in node["props"]:
        if k == key:
            return v
    return None


def item_rect(node):
    # own rect, otherwise that of the type sub-block (button { rect }, list { rect }, slider { rect } ...)
    r = prop(node, "rect")
    if r is None:
        for c in node["children"]:
            if prop(c, "rect") is not None:
                r = prop(c, "rect")
                break
    if r is None:
        return None
    x1, y1, x2, y2 = [float(v) for v in r.split()]   # .mnu: x1 y1 x2 y2 (normalized)
    n = lambda v: round(v, 1) if abs(v - round(v)) > 0.05 else int(round(v))
    return (n(x1 * W), n(y1 * H), n((x2 - x1) * W), n((y2 - y1) * H))


def read_game(game):
    """returns {file name: text} of all .mnu and {textid: English text}"""
    mnus, strings = {}, {}
    with zipfile.ZipFile(os.path.join(game, "ui.pkz")) as z:
        for n in z.namelist():
            base = os.path.basename(n).lower()
            data = z.read(n)
            if base.endswith(".mnu") or base.endswith(".ui"):   # .ui = global UI settings (ui.ui)
                mnus[base] = data.decode("cp1252")
            elif base == "english.str":
                ls = data.decode("cp1252").replace("\r", "").split("\n")
                for k in range(0, len(ls) - 1, 2):
                    strings.setdefault(ls[k].strip().lower(), ls[k + 1].strip())
    return mnus, strings


def child(node, key):
    for c in node["children"]:
        if c["key"] == key:
            return c
    return None


def variants(node):
    """Layout variants of the original as HTML attributes (see themes/README.md, "Varianten")."""
    k = node["key"]
    if k == "item_spin":
        sp = child(node, "spin")
        return {"arrows": "split" if sp and (prop(sp, "type") or "0") != "0" else "left"}
    if k == "item_pull":
        sp = child(node, "spin")
        return {"arrows": ("split" if (prop(sp, "type") or "0") != "0" else "left") if sp else "none", "opener": "left"}
    if k == "item_slider":
        sl = child(node, "slider")
        return {"arrows": "ends" if sl and child(sl, "button0") else "none"}
    if k in ("item_checkbox", "item_radio"):
        return {"box": "left"}
    if k == "item_list":
        return {"scrollbar": "right" if child(node, "slider") else "none"}
    return {}


# ---------------------------------------------------------------------------------------------------------------------
# Complete translation of the .mnu keys into HTML attributes (reference: themes/README.md, "Attribut-Referenz").
# Units: sizes/positions in pixels of the 1600 x 900 template, colors as #rrggbbaa, sprites without ".tga".

def u(v, axis):            # normalized .mnu number -> template pixels (axis "x" = 1600, "y" = 900)
    f = float(v) * (W if axis == "x" else H)
    return str(int(round(f))) if abs(f - round(f)) < 0.05 else ("%.1f" % f)


def col(v):                # .mnu "color A B G R" -> CSS #rrggbb(aa)
    p = [int(x) for x in v.split()]
    if len(p) != 4:
        return None
    a, b, g, r = p
    return "#%02x%02x%02x" % (r, g, b) + ("" if a == 255 else "%02x" % a)


def spr(v):
    return v[:-4] if v and v.lower().endswith(".tga") else v


def text_attrs(t, prefix=""):
    """text { font, pos, fontsize, align } -> font, text-pos, font-size, align"""
    if not t:
        return {}
    a = {}
    if prop(t, "font"):
        a[prefix + "font"] = prop(t, "font")[:-4] if prop(t, "font").lower().endswith(".fnt") else prop(t, "font")
    if prop(t, "fontsize"):
        a[prefix + "font-size"] = u(prop(t, "fontsize"), "y")
    if prop(t, "pos"):
        x, y = prop(t, "pos").split()[:2]
        a[prefix + "text-pos"] = "%s %s" % (u(x, "x"), u(y, "y"))
    if prop(t, "align") and not prefix:
        a["align"] = prop(t, "align")
    return a


def states(node, *names):  # sprite1/2/3 of a button sub-block -> "a b c"
    vals = [spr(prop(node, n)) for n in names if node and prop(node, n)]
    return " ".join(vals) if vals else None


def attrs(node):
    """All rendering-relevant .mnu keys of an item as HTML attributes (order = reading order)."""
    k, a = node["key"], {}
    def put(name, value):
        if value not in (None, ""):
            a[name] = value
    def c(name, key, n=node):
        if n and prop(n, key):
            put(name, col(prop(n, key)))
    if k == "item_button":
        b = child(node, "button")
        put("sprite1", spr(prop(b, "sprite1"))); put("sprite2", spr(prop(b, "sprite2"))); put("sprite3", spr(prop(b, "sprite3")))
        a.update(text_attrs(child(node, "text")))
        c("color1", "color1"); c("color2", "color2"); c("color3", "color3")
    elif k == "item_tab":
        put("sprite1", spr(prop(node, "sprite1"))); put("sprite2", spr(prop(node, "sprite2"))); put("group", prop(node, "group"))
        a.update(text_attrs(child(node, "text")))
        c("color1", "color1"); c("color2", "color2")
    elif k in ("item_checkbox", "item_radio"):
        put("sprite1", spr(prop(node, "sprite1"))); put("sprite2", spr(prop(node, "sprite2")))
        if prop(node, "spriteposx") is not None:
            put("box-pos", "%s %s" % (u(prop(node, "spriteposx"), "x"), u(prop(node, "spriteposy") or "0", "y")))
        if prop(node, "spritesizex") is not None:
            put("box-size", "%s %s" % (u(prop(node, "spritesizex"), "x"), u(prop(node, "spritesizey") or "0", "y")))
        put("group", prop(node, "group"))
        a.update(text_attrs(child(node, "text")))
        c("color", "color")
    elif k == "item_spin":
        sp = child(node, "spin")
        put("arrow-left", states(child(sp, "button1"), "sprite1", "sprite2", "sprite3"))
        put("arrow-right", states(child(sp, "button2"), "sprite1", "sprite2", "sprite3"))
        a.update(text_attrs(child(node, "text")))
        c("color", "color")
    elif k == "item_slider":
        sl = child(node, "slider")
        put("knob", spr(prop(sl, "sprite1"))); put("track", spr(prop(sl, "sprite2")))   # sprite1 = knob, sprite2 = track (measured on the original)
        if sl and prop(sl, "size"):
            put("knob-size", u(prop(sl, "size"), "x"))
        put("arrow-left", states(child(sl, "button0"), "sprite1", "sprite2", "sprite3"))
        put("arrow-right", states(child(sl, "button1"), "sprite1", "sprite2", "sprite3"))
    elif k == "item_pull":
        put("opener-sprite", " ".join(x for x in (spr(prop(node, "sprite1")), spr(prop(node, "sprite2"))) if x))
        sp = child(node, "spin")
        if sp:
            put("arrow-left", states(child(sp, "button1"), "sprite1", "sprite2", "sprite3"))
            put("arrow-right", states(child(sp, "button2"), "sprite1", "sprite2", "sprite3"))
        put("rows", prop(node, "visiblerows"))
        if prop(node, "spacing"):
            put("row-height", u(prop(node, "spacing"), "y"))
        if prop(node, "pullwidth"):
            put("drop-width", u(prop(node, "pullwidth"), "x"))
        a.update(text_attrs(child(node, "text")))
        c("color", "textcolor"); c("back", "backcolor")
        c("drop-back", "pullbackcolor"); c("drop-color1", "pulltextcolor1"); c("drop-color2", "pulltextcolor2")
        e = child(node, "editbox")
        if e and (prop(node, "search") or "0") != "0":
            c("search-back", "backcolor", e); c("search-color1", "color1", e); c("search-color2", "color2", e)
    elif k == "item_editbox":
        e = child(node, "editbox")
        if e and prop(e, "spacing") and float(prop(e, "spacing")) > 0:
            put("line-height", u(prop(e, "spacing"), "y"))
        a.update(text_attrs(child(e, "text") if e else None))
        c("back", "backcolor", e); c("color1", "color1", e); c("color2", "color2", e)
    elif k == "item_list":
        L = child(node, "list")
        if L:
            n = int(prop(L, "numcolumns") or "0")
            put("columns", " ".join(u(prop(L, "columnsize%d" % i) or "0", "x") for i in range(n)) if n else None)
            heads = [prop(L, "columntextid%d" % i) or "-" for i in range(n)]
            put("headers", " ".join(heads) if any(h != "-" for h in heads) else None)
            types = [prop(L, "columntype%d" % i) or "0" for i in range(n)]
            put("column-types", " ".join(types) if any(t != "0" for t in types) else None)
            if prop(L, "spacing"):
                put("row-height", u(prop(L, "spacing"), "y"))
            if (prop(L, "sortbar") or "0") != "0" and prop(L, "sortbarheight"):
                put("head-height", u(prop(L, "sortbarheight"), "y"))
            put("fit", "1" if (prop(L, "autosizeback") or "0") != "0" else None)
            a.update(text_attrs(child(L, "text")))
            a.update(text_attrs(child(L, "sortbartext"), "head-"))
            c("back", "backcolor", L); c("color1", "color1", L); c("color2", "color2", L); c("color3", "color3", L)
            c("head-back", "sortbackcolor", L); c("head-color1", "sortbartextcolor", L)
            c("head-color2", "sortbartextcolor2", L); c("head-color3", "sortbartextcolor3", L)
            put("sort-sprites", " ".join(x for x in (spr(prop(L, "sortsprite1")), spr(prop(L, "sortsprite2"))) if x))
        sl = child(node, "slider")
        if sl:
            put("scroll-track", spr(prop(sl, "sprite2"))); put("scroll-knob", spr(prop(sl, "sprite1")))
            put("arrow-up", states(child(sl, "button0"), "sprite1", "sprite2", "sprite3"))
            put("arrow-down", states(child(sl, "button1"), "sprite1", "sprite2", "sprite3"))
    elif k == "item_text":
        a.update(text_attrs(child(node, "text")))
        c("color", "color"); c("back", "backcolor")
    elif k == "item_bitmap":
        put("sprite", spr(prop(node, "sprite")))
    elif k == "item_darkbox":
        c("color", "color")
    put("tooltip", prop(node, "tooltip"))   # text ID of the tooltip (text from the language table)
    put("guide", prop(node, "guide"))       # text ID of the hint box
    return a


def ui_html(text, src):
    """ui.ui (global settings: aspect ratio, mouse pointer, tooltip, hint box) -> ui.html of the theme"""
    root = parse_blocks(text)
    lines = ['<!-- Global UI settings (original: %s), generated by mnu2html. Dimensions in pixels of the 1600 x 900 template. -->' % src]
    ratio, vol = prop(root, "ratio"), prop(root, "volume_attenuation")
    lines.append('<mx-ui%s%s></mx-ui>' % (' ratio="%s"' % ratio if ratio else "", ' volume-attenuation="%s"' % vol if vol else ""))
    ptr = child(child(root, "pointer") or {"children": []}, "normal") if child(root, "pointer") else None
    if ptr:
        a = {"sprite": spr(prop(ptr, "sprite")), "shadow": spr(prop(ptr, "shadow")),
             "size": "%s %s" % (u(prop(ptr, "sizex") or "0", "x"), u(prop(ptr, "sizey") or "0", "y"))}
        lines.append('<mx-pointer%s></mx-pointer>' % "".join(' %s="%s"' % (k, v) for k, v in a.items() if v))
    for key, tag in (("tooltip", "mx-tooltip"), ("guide", "mx-guide")):
        b = child(root, key)
        if not b:
            continue
        a = {}
        if prop(b, "font"):
            a["font"] = prop(b, "font")[:-4] if prop(b, "font").lower().endswith(".fnt") else prop(b, "font")
        if prop(b, "fontsize"):
            a["font-size"] = u(prop(b, "fontsize"), "y")
        for k2, name in (("fontcolor", "color"), ("backcolor", "back"), ("bordercolor", "border")):
            if prop(b, k2):
                a[name] = col(prop(b, k2))
        for corner in ("tl", "tr", "bl", "br"):
            if prop(b, "arrow_" + corner):
                a["arrow-" + corner] = spr(prop(b, "arrow_" + corner))
        lines.append('<%s%s></%s>' % (tag, "".join(' %s="%s"' % (k, v) for k, v in a.items()), tag))
    return "\n".join(lines) + "\n"


def dialogs_of(mnus):
    """{dialog name: (file, [items])}, item = (tag, name, rect, textid)"""
    out = {}
    for fname, text in sorted(mnus.items()):
        for d in parse_blocks(text)["children"]:
            if d["key"] != "dialog":
                continue
            items = []
            for c in d["children"]:
                if c["key"] in TAGS:
                    v = variants(c); v.update(attrs(c))
                    items.append((TAGS[c["key"]], prop(c, "name") or "", item_rect(c), prop(c, "textid"), v))
            out[prop(d, "name")] = (fname, items)
    return out


def merge(versions):
    """Union of all versions; position only if it is identical everywhere."""
    merged = {}
    for v in versions:
        for dname, (fname, items) in v.items():
            if dname not in merged:
                merged[dname] = (fname, [list(i) + [1] for i in items])   # [tag, name, rect, textid, variants, number of versions]
                continue
            cur = merged[dname][1]
            seen = {}
            for it in items:
                key = (it[0], it[1].lower())
                k = seen.get(key, 0)
                seen[key] = k + 1
                same = [c for c in cur if (c[0], c[1].lower()) == key]
                if k < len(same):
                    c = same[k]
                    c[5] += 1
                    if c[2] != it[2]:
                        c[2] = None
                    for key in list(c[4].keys()):   # attribute only if it is identical in all versions
                        if it[4].get(key) != c[4][key]:
                            del c[4][key]
                else:
                    cur.append(list(it) + [1])
    n = len(versions)
    for fname, items in merged.values():
        for c in items:
            if c[5] < n:
                c[2] = None   # present in only one version -> runtime position
    return merged


def comment(s):
    return s.replace("--", "- -").replace("<", "").replace(">", "")


def write_templates(merged, strings, out, versions_txt, only_fixed=False):
    os.makedirs(out, exist_ok=True)
    index = {}
    for dname, (fname, items) in sorted(merged.items()):
        width = max([len(i[1]) for i in items] + [4])
        fixes = FIXES.get(dname.lower(), {})
        lines = (["<!-- %s -->" % comment(HEADER)] if HEADER and fixes else []) + [
            "<!-- Dialog \"%s\" (original: %s). Generated from the menu files of %s - free to edit." % (dname, fname, versions_txt),
            "     Every game element is a placeholder <mx-TYPE item=\"NAME\">, the script fills it with content and state.",
            "     Position/size: style=\"--x; --y; --w; --h\" in pixels of the 1600 x 900 template (without style: position from the game).",
            "     Variants (arrows, opener, box, scrollbar, align ...) are as in the original and may be changed.",
            "     Order = drawing order (later = further on top). Custom HTML elements may be added. -->",
        ]
        fixes = FIXES.get(dname.lower(), {})
        if only_fixed and not fixes:
            continue
        for tag, name, rect, textid, var, _ in items:
            fx = fixes.get(name.lower(), {})
            av = dict(var)   # all .mnu values as attributes; fixes replace attributes of the same name
            for k, v in ATTR_RE.findall(fx.get("attrs", "")):
                av[k] = v if v != "" or k not in ("moved",) else None
            if fx.get("rect"):
                rect, av["moved"] = tuple(fx["rect"]), None
            extra = "".join(' %s' % k if v is None else ' %s="%s"' % (k, v) for k, v in av.items())
            style = ' style="--x:%s; --y:%s; --w:%s; --h:%s"' % rect if rect else ""
            txt = strings.get((textid or "").lower(), textid or "")
            note = "  <!-- %s -->" % comment(txt) if txt else ""
            if fx.get("why"):
                note += "  <!-- Fix: %s -->" % comment(fx["why"])
            lines.append('<%s item="%s"%s%s>%s</%s>%s' % (tag, name, extra, style, fx.get("content", ""), tag, note))   # "content": custom content instead of the label
        for extra_html in fixes.get("_append", []):   # custom elements (e.g. with mx-act / mx-text) at the end of the dialog
            lines.append(extra_html)
        with io.open(os.path.join(out, dname.lower() + ".html"), "w", encoding="utf-8", newline="\n") as f:
            f.write("\n".join(lines) + "\n")
        index[dname.lower()] = fname
    if not only_fixed:   # theme with only some dialogs: missing ones come from "original"
        with io.open(os.path.join(out, "index.json"), "w", encoding="utf-8", newline="\n") as f:
            json.dump(index, f, indent=1, sort_keys=True)
    return index


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", action="append", required=True, help="game folder with ui.pkz (repeatable: Standalone, Steam ...)")
    ap.add_argument("--out", required=True)
    ap.add_argument("--fixes", help="JSON with fixes (otherwise pure 1:1 translation)")
    ap.add_argument("--only-fixed", action="store_true", help="only write dialogs with fixes (for an overlay theme)")
    a = ap.parse_args()
    if a.fixes:
        with io.open(a.fixes, encoding="utf-8-sig") as f:   # also with BOM (e.g. from Windows editors)
            fx = json.load(f)
        global HEADER
        HEADER = fx.pop("_theme", "")
        FIXES.update({d.lower(): {e.lower(): v for e, v in els.items()} for d, els in fx.items()})
    versions, strings = [], {}
    for g in a.game:
        mnus, s = read_game(g)
        versions.append(dialogs_of(mnus))
        for k, v in s.items():
            strings.setdefault(k, v)
    ui_src = None
    for g in a.game:   # ui.ui: first version that has one (differences between versions are reported)
        m, _ = read_game(g)
        if "ui.ui" in m:
            if ui_src is None:
                ui_src = (m["ui.ui"], os.path.basename(g.rstrip("/\\")))
            elif m["ui.ui"].split() != ui_src[0].split():
                print("Note: ui.ui differs between the versions, using: %s" % ui_src[1])
    merged = merge(versions)
    idx = write_templates(merged, strings, a.out, ", ".join(os.path.basename(g.rstrip("/\\")) for g in a.game), a.only_fixed)
    if ui_src and not a.only_fixed:   # theme folder = parent folder of dialogs/
        with io.open(os.path.join(os.path.dirname(os.path.abspath(a.out)), "ui.html"), "w", encoding="utf-8", newline="\n") as f:
            f.write(ui_html(*ui_src))
    total = sum(len(i) for _, i in merged.values())
    fixed = sum(1 for _, i in merged.values() for c in i if c[2])
    print("%d dialogs, %d elements, %d of them with a fixed position" % (len(idx), total, fixed))


if __name__ == "__main__":
    main()
