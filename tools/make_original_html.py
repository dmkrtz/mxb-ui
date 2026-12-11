# Generates web/themes/original-html/theme.css: the original look with every state sprite replaced by CSS.
# Shapes are SVG masks (geometry only), all colors and states are plain CSS variables / :hover / :active.
# Usage: python tools/make_original_html.py
import os, re, urllib.parse

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "web", "themes", "original-html", "theme.css")


def svg(body):
    # "WxH:" prefix = drawn on the grid of the original sprite (e.g. 56x32) and stretched to the element like the texture
    m = re.match(r"(\d+)x(\d+):", body)
    if m: body = body[m.end():]
    s = ("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 %s %s' preserveAspectRatio='none'>" % m.groups() if m else
         "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 32 32'>") + body + "</svg>"
    return 'url("data:image/svg+xml,' + urllib.parse.quote(s, safe=" /=:'.,-") + '")'


def path(d):
    return "<path d='" + d + "'/>"


def stroke(d, w=3):
    return "<path d='" + d + "' fill='none' stroke='black' stroke-width='" + str(w) + "' stroke-linecap='round'/>"


def R(x):           # triangle pointing right, flat side at x
    return "M%g 3 %g 16 %g 29z" % (x, x + 14, x)


def L(x, dy=0):     # triangle pointing left, tip at x
    return "M%g %g %g %g %g %gz" % (x + 13, 3 + dy, x - 1, 16 + dy, x + 13, 29 + dy)


def B(x):           # bar, 2 wide
    return "M%g 3h2v26h-2z" % x


def gear(cx=28, cy=16, ro=11.5, ri=8.6, n=8, hole=3.6):   # 8 teeth, a hole in the middle (fill-rule evenodd)
    import math
    pts = []
    for i in range(n):
        a, half = 2 * math.pi * i / n, math.pi / n
        for da, r in ((-0.5 * half, ri), (-0.3 * half, ro), (0.3 * half, ro), (0.5 * half, ri)):
            pts.append((cx + r * math.cos(a + da), cy + r * math.sin(a + da)))
    return ("M" + " L".join("%.2f %.2f" % p for p in pts) + "Z" +
            "M%.2f %.2f a%g %g 0 1 0 %g 0 a%g %g 0 1 0 %g 0Z" % (cx - hole, cy, hole, hole, 2 * hole, hole, hole, -2 * hole))


GEAR = gear()


ICONS = {
    "tri-l": path("M2 16 30 2v28z"),
    "tri-r": path("M30 16 2 2v28z"),
    "tri-u": path("M16 2 30 30H2z"),
    "tri-d": path("M16 30 30 2H2z"),
    # icons on dark boxes, measured from minus1.tga etc. (64 x 32 and 32 x 32)
    "minus": "64x32:" + path("M21 14h22v4H21z"),
    "plus": "64x32:" + path("M21 14h22v4H21zM30 5h4v22h-4z"),
    "refresh": "64x32:" + stroke("M33.5 6.5A10 10 0 1 1 22 17.5", 3) + path("M18.5 16.5 21.5 10.5 25 16.5z"),
    "play": "64x32:" + path("M16 5 46 16 16 27z"),
    "box-l": "32x32:" + path("M24 7 9 16 24 25z"),
    "box-r": "32x32:" + path("M8 7 23 16 8 25z"),
    "box-u": "32x32:" + path("M16 8 25.5 24H6.5z"),
    "box-d": "32x32:" + path("M16 24 25.5 8H6.5z"),
    # replay transport: measured from ff1.tga etc. (56 x 32): triangles 14 wide x 26 high, bars 2 wide
    "ff": "56x32:" + path(R(13) + R(29)),
    "ffend": "56x32:" + path(R(11) + R(27) + B(43)),
    "ffone": "56x32:" + path(R(19) + B(35)),
    "rw": "56x32:" + path(L(14, 1) + L(30, 1)),
    "rwend": "56x32:" + path(B(11) + L(16) + L(32)),
    "rwone": "56x32:" + path(B(19) + L(24)),
    "rwslow": "56x32:" + path(L(17) + B(33) + B(37)),
    "slowmo": "56x32:" + path(B(17) + B(21) + R(26)),
    "playpause": "56x32:" + path(R(17) + B(33) + B(37)),
    # MXB-UI's own icon "settings-gear" (music "Now playing"): a gear, drawn on the replay buttons' 56 x 32 grid
    "gear": "56x32:<path fill-rule='evenodd' d='" + GEAR + "'/>",
    "pause": "56x32:" + path("M20 5h5v22h-5zM31 5h5v22h-5z"),   # MXB-UI's own icon "pause" (Now playing while a song plays)
    "live": "56x32:<circle cx='21' cy='16.5' r='5'/>" + stroke("M30 8.5A9.5 9.5 0 0 1 30 24.5", 2.4) + stroke("M34.5 3.5A16 16 0 0 1 34.5 29.5", 2.4),
    "ring": "<circle cx='16' cy='16' r='7.5' fill='none' stroke='black' stroke-width='4'/>",
    "check": "<rect x='1.5' y='1.5' width='29' height='29' rx='5' fill='none' stroke='black' stroke-width='3'/>",
    "check-on": "<rect x='1.5' y='1.5' width='29' height='29' rx='5' fill='none' stroke='black' stroke-width='3'/>" + stroke("M5 5l22 22M27 5 5 27", 2.6),
    "radio": "<circle cx='16' cy='16' r='14.5' fill='none' stroke='black' stroke-width='3'/>",
    "radio-on": "<circle cx='16' cy='16' r='14.5' fill='none' stroke='black' stroke-width='3'/><circle cx='16' cy='16' r='8'/>",
}


def states(name, c1, c2, c3=None):
    return "--sprite-%s1: %s; --sprite-%s2: %s;%s" % (name, c1, name, c2, (" --sprite-%s3: %s;" % (name, c3)) if c3 else "")


def sel(names, suffix=""):
    return ",\n".join('[data-sprite="%s"]%s' % (n, suffix) for n in names)


# Glyphs: the element itself is the shape (mask), its background = state color
GLYPHS = {
    "tri-l": ["arrow_lf1", "r_arrow_lf1"],
    "tri-r": ["arrow_rg1", "r_arrow_rg1"],
    "tri-d": ["switch1", "r_switch1"],
}
# Icons: the element is a colored box (state color), the icon sits on top (::after)
ICON_BOXES = {
    "box-l": ["slider_lf1"], "box-r": ["slider_rg1"], "box-u": ["scroll_up1"], "box-d": ["scroll_dw1"],
    "minus": ["minus1"], "plus": ["plus1"], "refresh": ["refresh1"], "play": ["session1"], "ring": ["b_home1"],
    "ff": ["ff1"], "ffend": ["ffend1"], "ffone": ["ffone1"], "rw": ["rw1"], "rwend": ["rwend1"], "rwone": ["rwone1"],
    "rwslow": ["rwslow1"], "slowmo": ["slowmo1"], "playpause": ["play1"], "live": ["live1"], "gear": ["settings-gear1"], "pause": ["pause1"],
}
TRANSPORT = ["ff1", "ffend1", "ffone1", "rw1", "rwend1", "rwone1", "rwslow1", "slowmo1", "play1", "live1", "settings-gear1", "pause1"]
DARK_BOXES = ["slider_lf1", "slider_rg1", "scroll_up1", "scroll_dw1", "minus1", "plus1", "refresh1", "session1"]
ALL_ICON = [n for v in ICON_BOXES.values() for n in v]

L = []
w = L.append
w("""/* =================================================================================================
 * Theme "original-html" - the original look 1:1, built from HTML/CSS instead of sprites (base: original). No improvements:
 * those are in "original-mxbui", which builds on this theme.
 * GENERATED by tools/make_original_html.py - edit the generator, not this file.
 *
 * MX Bikes swaps a texture for every state (normal / mouse over / pressed, e.g. arrow_lf1/2/3).
 * Here every such sprite is plain CSS:
 *   - shapes (triangles, check marks, transport icons) are small SVG masks - geometry only, no colors
 *   - colors are the state variables below; states come from :hover / :active / .checked / .on
 * Change a color once (e.g. --state-3 for "pressed") and every arrow, icon button and box follows.
 * Remaining images are real content: logo, backgrounds, track markers, chat icons, mouse pointer.
 * ================================================================================================= */
@import url("../original/theme.css");

:root {
  /* ---- State colors ---------------------------------------------------------------------------- */
  --state-1: #3c3c3c;        /* dark controls: normal       */
  --state-2: #646464;        /*                mouse over   */
  --state-3: #b42d2d;        /*                pressed      */
  --state-icon: #f0f0f0;     /* icon on a dark box          */
  --state-r1: #bebebe;       /* light controls (race/replay screens): normal */
  --state-r2: #e6e6e6;       /*                mouse over   */
  --state-r3: #f02828;       /*                pressed / active */
  --state-r-icon: #505050;   /* icon on a light box         */
  --state-r-icon3: #e6e6e6;  /* icon on a light box, pressed */
  --state-round: calc(3 * var(--u));
  --state-speed: .08s;       /* hover fade */
""")
w("  /* ---- Icon shapes (masks: only the shape counts, black = visible) ----------------------------- */")
for k, v in ICONS.items():
    w("  --icon-%s: %s;" % (k, svg(v)))
w("""
  /* ---- Sprites -> state colors ----------------------------------------------------------------- */""")
for n in ["arrow_lf", "arrow_rg", "slider_lf", "slider_rg", "scroll_up", "scroll_dw", "minus", "plus", "refresh", "session"]:
    w("  " + states(n, "var(--state-1)", "var(--state-2)", "var(--state-3)"))
for n in ["r_arrow_lf", "r_arrow_rg", "ff", "ffend", "ffone", "rw", "rwend", "rwone", "rwslow", "slowmo", "play", "live", "settings-gear", "pause"]:
    w("  " + states(n, "var(--state-r1)", "var(--state-r2)", "var(--state-r3)"))
w("  --sprite-switch1: var(--state-1);   --sprite-switch2: #a02828;")
w("  --sprite-r_switch1: var(--state-r1); --sprite-r_switch2: var(--state-r3);")
w("  --sprite-check1: var(--state-1); --sprite-check2: var(--state-1); --sprite-radio1: var(--state-1); --sprite-radio2: var(--state-1);")
w("  --sprite-open: var(--state-r1); --sprite-close: var(--state-r3); --sprite-r_open: var(--state-r1); --sprite-r_close: var(--state-r3);")
w("  --sprite-b_home1: transparent; --sprite-b_home2: #787878; --sprite-b_home3: #a02828;")
for n in DARK_BOXES + ["open", "close", "r_open", "r_close"]:
    w("  --round-%s: var(--state-round);" % n)
w("""
  /* ---- Sort arrow in list headers (drawn by widgets.js instead of sort1/sort2.tga) --------------- */
  --sort-arrow: triangle;
  --sort-color: #282828;
}
""")
w("/* ---- Glyphs: the element is the shape ---------------------------------------------------------- */")
for icon, names in GLYPHS.items():
    w(sel(names) + " { mask: var(--icon-%s) center / contain no-repeat; }" % icon)
w(""".sub-btn, .w-pull .arrow, .w-button, .w-check .box { transition: background-color var(--state-speed), filter var(--state-speed); }

/* Check boxes and radio buttons: frame / check mark / dot as masks, color = --sprite-check1 etc. */
.w-check .box[data-sprite="check1"] { mask: var(--icon-check) center / contain no-repeat; }
.w-check.checked .box[data-sprite="check1"] { mask-image: var(--icon-check-on); }
.w-check .box[data-sprite="radio1"] { mask: var(--icon-radio) center / contain no-repeat; }
.w-check.checked .box[data-sprite="radio1"] { mask-image: var(--icon-radio-on); }
""")
w("/* ---- Icon boxes: state color as background, icon on top ---------------------------------------- */")
w(sel(ALL_ICON + ["open", "r_open"], "::after") + """ {
  content: ""; position: absolute; inset: 0; pointer-events: none;
  background: var(--icon-color, var(--state-icon));
  mask-image: var(--icon); mask-position: center; mask-repeat: no-repeat; mask-size: var(--icon-size, auto 60%);
}""")
for icon, names in ICON_BOXES.items():
    w(sel(names) + " { --icon: var(--icon-%s); }" % icon)
w(sel(TRANSPORT) + " { --icon-color: var(--state-r-icon); --icon-size: 100% 100%; }")
w(",\n".join('.w-button.on[data-sprite="%s"], .w-button:active:not([disabled])[data-sprite="%s"]' % (n, n) for n in TRANSPORT) + " { --icon-color: var(--state-r-icon3); }")
w("""[data-sprite="b_home1"] { box-shadow: inset 0 0 0 calc(2 * var(--u)) rgba(180, 180, 180, .75); --icon-color: rgba(180, 180, 180, .75); }
.w-button:hover:not([disabled])[data-sprite="b_home1"], .w-button.focus[data-sprite="b_home1"] { box-shadow: inset 0 0 0 calc(2 * var(--u)) #d2d2d2; --icon-color: #d2d2d2; }
.w-button:active:not([disabled])[data-sprite="b_home1"], .w-button.on[data-sprite="b_home1"] { box-shadow: inset 0 0 0 calc(2 * var(--u)) #dcbebe; --icon-color: #dcbebe; }
[data-sprite="minus1"], [data-sprite="plus1"], [data-sprite="refresh1"], [data-sprite="session1"],
[data-sprite="slider_lf1"], [data-sprite="slider_rg1"], [data-sprite="scroll_up1"], [data-sprite="scroll_dw1"] { --icon-size: 100% 100%; }

/* Chat player list tab (checkbox "open"/"close"): grey tab with a dark arrow, red tab with a light arrow when open */
.w-check .box[data-sprite="open"]   { --icon: var(--icon-tri-r); --icon-color: var(--state-r-icon); --icon-size: 55% auto; }
.w-check.checked .box[data-sprite="open"] { --icon: var(--icon-tri-l); --icon-color: var(--state-r-icon3); }
.w-check .box[data-sprite="r_open"] { --icon: var(--icon-tri-l); --icon-color: var(--state-r-icon); --icon-size: 55% auto; }
.w-check.checked .box[data-sprite="r_open"] { --icon: var(--icon-tri-r); --icon-color: var(--state-r-icon3); }
""")
os.makedirs(os.path.dirname(OUT), exist_ok=True)
open(OUT, "w", encoding="utf-8", newline="\n").write("\n".join(L))
open(os.path.join(os.path.dirname(OUT), "theme.json"), "w", encoding="utf-8", newline="\n").write('{"extends":"original","description":"Original look 1:1 in HTML/CSS (no textures)","author":"MXB-UI","version":"1.0","game":"beta21"}\n')
print("written", OUT, len("\n".join(L)), "bytes")
