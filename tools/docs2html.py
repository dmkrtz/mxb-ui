r"""Builds the public documentation site of MXB-UI (static HTML + Markdown downloads + ZIP).

Usage: python tools/docs2html.py --out <folder> [--download-base <url>]
Sources: the MXB-UI documents (documentation\, the TrackTalk page from voice\docs\) and the pictures in docs\img.
The pages keep their names (user.html, plugins.html ...), so links from the game and other sites keep working.
"""
import argparse, datetime, hashlib, html, io, os, re, zipfile
import markdown

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = "https://github.com/dmkrtz/mxb-ui"
# Markdown sources: MXBUI_DOCS, else <repository>\documentation
DOCDIR = os.environ.get("MXBUI_DOCS") or os.path.join(ROOT, "documentation")
DOCS = [  # (slug, title, source, short description)
    ("features", "Features", os.path.join(DOCDIR, "MXBIKES-HTMLUI-FEATURES.md"),
     "Everything MXB-UI brings, with pictures: server browser, chat, player view, controller, themes, plugins, TrackTalk, Runtime Fixes"),
    ("user", "User Guide", os.path.join(DOCDIR, "MXBIKES-HTMLUI.md"),
     "For players: installation, usage, settings, controller, updates"),
    ("safety", "Privacy & Safety", os.path.join(DOCDIR, "MXBIKES-HTMLUI-SAFETY.md"),
     "What MXB-UI, TrackTalk and Runtime Fixes do on your PC and why: every connection, file, change to the game, update check and switch"),
    ("plugins", "Plugin API", os.path.join(DOCDIR, "MXBIKES-HTMLUI-PLUGINS.md"),
     "Put your plugin's settings into the game's menus - seamless and native: API, step by step, complete C++ skeleton, examples"),
    ("tracktalk", "MXB TrackTalk", os.path.join(ROOT, "voice", "docs", "TRACKTALK.md"),   # (the mxb-tracktalk repository, checked out in voice\)
     "Proximity voice chat: how it works, and how other plugins read its state (who talks, ranges)"),
    ("editor", "UI Editor", os.path.join(DOCDIR, "MXBIKES-HTMLUI-EDITOR.md"),
     "Build themes visually in the browser: pages, elements, resources, test mode, projects, export"),
    ("themes", "Themes & Attributes", os.path.join(ROOT, "web", "themes", "README.md"),
     "Build your own themes by hand: all .mnu attributes, CSS hooks"),
    ("analysis", "Game Analysis", os.path.join(DOCDIR, "MXBIKES-HTMLUI-ANALYSIS.md"),
     "How MX Bikes was analysed, what does what in the game, and how each problem is solved"),
    ("developer", "Technical Reference", os.path.join(DOCDIR, "MXBIKES-HTMLUI-DEVELOPER.md"),
     "How MXB-UI works inside: plugin interface, game <-> HTML protocol, actions, engine API, updates, performance, test tools"),
    ("known", "Known issues", os.path.join(DOCDIR, "MXBIKES-HTMLUI-KNOWN-ISSUES.md"),
     "Untested setups (AMD / Intel graphics, Windows 10, other game builds ...) and known limitations - with what you can do"),
    ("facts", "Why things are the way they are", os.path.join(DOCDIR, "MXBIKES-HTMLUI-FACTS-NOTES.md"),
     "Behaviours that can look unusual - held keys, the game's graphics made from your own files, the WebView2 loader, the Public default, how the game is changed, build, antivirus results"),
    ("changelog", "Changelog", os.path.join(DOCDIR, "MXBIKES-HTMLUI-CHANGELOG.md"),
     "Everything that was built and fixed, version by version - newest first"),
]
DOCS = [d for d in DOCS if os.path.exists(d[2])]   # (a document of a repository that is not checked out: left out)
MD_FILE = {slug: "mxb-htmlui-%s.md" % slug for slug, _, _, _ in DOCS}
LINKS = {os.path.basename(src): slug for slug, _, src, _ in DOCS}   # cross-references between the documents
# the sidebar's groups and the header's main links
GROUPS = [("Get started", ["features", "user", "safety", "known"]), ("Build", ["plugins", "tracktalk", "editor", "themes"]), ("Background", ["analysis", "developer", "facts", "changelog"])]
TOPNAV = [("features", "Features"), ("user", "Guide"), ("safety", "Safety"), ("plugins", "Plugin API"), ("tracktalk", "TrackTalk"), ("themes", "Themes"), ("changelog", "Changelog")]
SOURCE = {   # "View on GitHub" of each document
    "tracktalk": "https://github.com/dmkrtz/mxb-tracktalk/blob/main/docs/TRACKTALK.md",
    "themes": REPO + "/blob/main/web/themes/README.md",
}


def source_url(slug, src):
    return SOURCE.get(slug) or REPO + "/blob/main/documentation/" + os.path.basename(src)


GH_ICON = ('<svg viewBox="0 0 16 16" width="18" height="18" aria-hidden="true"><path fill="currentColor" d="M8 0C3.58 0 0 3.58 0 8c0 3.54 2.29 6.53 5.47 7.59'
           '.4.07.55-.17.55-.38 0-.19-.01-.82-.01-1.49-2.01.37-2.53-.49-2.69-.94-.09-.23-.48-.94-.82-1.13-.28-.15-.68-.52-.01-.53.63-.01 1.08.58 1.23.82.72 1.21 1.87.87 '
           '2.33.66.07-.52.28-.87.51-1.07-1.78-.2-3.64-.89-3.64-3.95 0-.87.31-1.59.82-2.15-.08-.2-.36-1.02.08-2.12 0 0 .67-.21 2.2.82.64-.18 1.32-.27 2-.27.68 0 1.36.09 2 '
           '.27 1.53-1.04 2.2-.82 2.2-.82.44 1.1.16 1.92.08 2.12.51.56.82 1.27.82 2.15 0 3.07-1.87 3.75-3.65 3.95.29.25.54.73.54 1.48 0 1.07-.01 1.93-.01 2.2 0 .21.15.46.55.38'
           'A8.013 8.013 0 0016 8c0-4.42-3.58-8-8-8z"/></svg>')

CSS = """
:root {
  --bg:#f6f7f9; --surface:#fff; --surface2:#f0f2f5; --fg:#1b1e24; --muted:#5f6673; --line:#e2e5ea;
  --accent:#d63a26; --accent-fg:#fff; --link:#c2331f; --head:#14161b; --head-fg:#f2f3f5; --code-bg:#eef0f3;
  --pre-bg:#16181d; --pre-fg:#e6e8eb; --shadow:0 1px 2px rgba(16,24,40,.05), 0 1px 3px rgba(16,24,40,.06);
  --radius:12px; --content:760px;
}
@media (prefers-color-scheme: dark) {
  :root { --bg:#0f1115; --surface:#161920; --surface2:#1c2028; --fg:#e7e9ed; --muted:#9aa2b1; --line:#262b35;
          --link:#ff7a66; --code-bg:#1f242d; --pre-bg:#0b0d10; --shadow:none; }
}
* { box-sizing:border-box; }
html { -webkit-text-size-adjust:100%; scroll-padding-top:76px; }
body { margin:0; font:16px/1.7 Inter, "Segoe UI", system-ui, -apple-system, Roboto, sans-serif; color:var(--fg); background:var(--bg); }
a { color:var(--link); text-decoration:none; } a:hover { text-decoration:underline; }
img { max-width:100%; height:auto; }

/* ---- header */
.site-head { position:sticky; top:0; z-index:20; background:var(--head); color:var(--head-fg); border-bottom:1px solid rgba(255,255,255,.06); }
.site-head .in { max-width:1280px; margin:0 auto; padding:0 24px; height:60px; display:flex; align-items:center; gap:28px; }
.brand { display:flex; align-items:center; gap:10px; color:#fff; font-weight:700; font-size:18px; letter-spacing:.2px; white-space:nowrap; }
.brand:hover { text-decoration:none; }
.brand .ver { font-size:12px; font-weight:600; color:#c9ccd3; background:rgba(255,255,255,.08); padding:2px 8px; border-radius:20px; }
.mainnav { display:flex; gap:4px; }
.mainnav a { color:#c9ccd3; padding:7px 11px; border-radius:8px; font-size:15px; }
.mainnav a:hover { color:#fff; background:rgba(255,255,255,.07); text-decoration:none; }
.mainnav a.on { color:#fff; background:rgba(255,255,255,.1); }
.actions { margin-left:auto; display:flex; align-items:center; gap:8px; }
.actions .icon { color:#c9ccd3; display:grid; place-items:center; width:38px; height:38px; border-radius:8px; }
.actions .icon:hover { color:#fff; background:rgba(255,255,255,.07); }
.btn { display:inline-flex; align-items:center; gap:8px; padding:8px 14px; border-radius:9px; font-size:14px; font-weight:600; border:1px solid var(--line);
       background:var(--surface); color:var(--fg); white-space:nowrap; }
.btn:hover { text-decoration:none; border-color:var(--muted); }
.btn.primary { background:var(--accent); border-color:var(--accent); color:var(--accent-fg); }
.btn.primary:hover { filter:brightness(1.07); }
.btn.ghost { background:transparent; color:#e6e8eb; border-color:rgba(255,255,255,.18); }
.btn.ghost:hover { border-color:rgba(255,255,255,.4); }
.btn.big { padding:12px 20px; font-size:16px; }
.menu { display:none; }

/* ---- docs layout: sidebar | article | on this page */
.docs { max-width:1280px; margin:0 auto; padding:28px 24px 40px; display:grid; grid-template-columns:220px minmax(0,1fr) 220px; gap:40px; }
.sidebar, .onpage { position:sticky; top:84px; align-self:start; max-height:calc(100vh - 100px); overflow:auto; font-size:14px; }
.sidebar h4, .onpage h4 { margin:18px 0 6px; font-size:12px; text-transform:uppercase; letter-spacing:.08em; color:var(--muted); }
.sidebar h4:first-child, .onpage h4:first-child { margin-top:0; }
.sidebar a { display:block; padding:5px 10px; border-radius:7px; color:var(--fg); }
.sidebar a:hover { background:var(--surface2); text-decoration:none; }
.sidebar a.on { background:var(--surface2); color:var(--link); font-weight:600; }
.onpage ul { list-style:none; margin:0; padding:0; } .onpage ul ul { padding-left:12px; }
.onpage a { display:block; padding:3px 0; color:var(--muted); line-height:1.4; } .onpage a:hover { color:var(--link); text-decoration:none; }
.onpage > div > ul > li > ul { display:none; }
article { min-width:0; max-width:var(--content); }
.doc-actions { display:flex; flex-wrap:wrap; gap:8px; margin:0 0 8px; }
.crumb { font-size:13px; color:var(--muted); margin-bottom:4px; }
article h1 { font-size:2.1em; line-height:1.2; margin:.2em 0 .5em; letter-spacing:-.01em; }
article h2 { font-size:1.45em; margin:2.2em 0 .6em; padding-bottom:.3em; border-bottom:1px solid var(--line); }
article h3 { font-size:1.15em; margin:1.8em 0 .5em; }
article h2, article h3 { line-height:1.3; }
.headerlink { margin-left:.35em; color:var(--muted); opacity:0; font-weight:400; }
h2:hover .headerlink, h3:hover .headerlink { opacity:.7; } .headerlink:hover { text-decoration:none; }
article img { border:1px solid var(--line); border-radius:8px; }
article blockquote { margin:1em 0; padding:.4em 1em; border-left:3px solid var(--accent); background:var(--surface2); border-radius:0 8px 8px 0; color:var(--muted); }
code { font-family:"Cascadia Code", Consolas, ui-monospace, monospace; font-size:.88em; background:var(--code-bg); padding:.12em .4em; border-radius:5px; overflow-wrap:anywhere; }
pre { background:var(--pre-bg); color:var(--pre-fg); padding:16px 18px; border-radius:10px; overflow:auto; font-size:14px; line-height:1.55; }
pre code { background:none; padding:0; color:inherit; font-size:inherit; overflow-wrap:normal; }
.table-wrap { overflow-x:auto; margin:1.2em 0; border:1px solid var(--line); border-radius:10px; }
table { border-collapse:collapse; width:100%; font-size:14px; }
th, td { padding:8px 12px; text-align:left; vertical-align:top; border-bottom:1px solid var(--line); }
th { background:var(--surface2); font-weight:600; } tr:last-child td { border-bottom:0; }
hr { border:0; border-top:1px solid var(--line); margin:2em 0; }
details.toc-m { display:none; }

/* ---- landing page */
.hero { background:radial-gradient(1200px 400px at 80% -10%, rgba(214,58,38,.35), transparent 60%), var(--head); color:var(--head-fg); }
.hero .in { max-width:1100px; margin:0 auto; padding:64px 24px 56px; }
.hero h1 { font-size:3em; line-height:1.1; margin:0 0 12px; letter-spacing:-.02em; color:#fff; }
.hero .tag { font-size:1.25em; color:#c9ccd3; margin:0 0 8px; }
.hero p { max-width:680px; color:#aeb3bd; margin:0 0 26px; }
.hero .cta { display:flex; flex-wrap:wrap; gap:10px; margin-bottom:14px; }
.hero .fine { font-size:13px; color:#8d93a0; } .hero .fine a { color:#c9ccd3; }
.wrap { max-width:1100px; margin:0 auto; padding:44px 24px; }
.wrap h2 { font-size:1.6em; margin:0 0 6px; } .wrap .lead { color:var(--muted); margin:0 0 22px; }
.grid { display:grid; grid-template-columns:repeat(auto-fill,minmax(250px,1fr)); gap:16px; }
.card { background:var(--surface); border:1px solid var(--line); border-radius:var(--radius); padding:20px; box-shadow:var(--shadow); display:flex; flex-direction:column; }
.card h3 { margin:0 0 6px; font-size:1.08em; } .card h3 a { color:var(--fg); }
.card p { margin:0 0 14px; color:var(--muted); font-size:14.5px; flex:1; }
.card .more { font-size:14px; font-weight:600; }
.card .kicker { font-size:12px; text-transform:uppercase; letter-spacing:.08em; color:var(--link); font-weight:700; margin-bottom:6px; }
.split { display:grid; grid-template-columns:1fr 1fr; gap:16px; }
.feats { display:grid; grid-template-columns:repeat(auto-fill,minmax(300px,1fr)); gap:18px; }
.feat { display:flex; flex-direction:column; background:var(--surface); border:1px solid var(--line); border-radius:var(--radius); overflow:hidden; box-shadow:var(--shadow); color:var(--fg); transition:transform .15s, box-shadow .15s; }
.feat:hover { text-decoration:none; transform:translateY(-2px); box-shadow:0 6px 20px rgba(16,24,40,.12); }
.feat img { display:block; width:100%; aspect-ratio:16/9; object-fit:cover; object-position:top left; background:#14161b; border-bottom:1px solid var(--line); }
.feat .t { padding:14px 16px 16px; } .feat h3 { margin:0 0 4px; font-size:1.05em; } .feat p { margin:0; color:var(--muted); font-size:14.5px; line-height:1.55; }
.feat-more { display:flex; flex-wrap:wrap; align-items:center; justify-content:space-between; gap:12px; margin-top:18px; color:var(--muted); font-size:14.5px; }
article img { border:1px solid var(--line); border-radius:8px; }
.band { background:var(--surface); border-top:1px solid var(--line); border-bottom:1px solid var(--line); }

/* ---- footer */
.site-foot { border-top:1px solid var(--line); color:var(--muted); font-size:13.5px; }
.site-foot .in { max-width:1280px; margin:0 auto; padding:28px 24px 36px; display:grid; grid-template-columns:1.4fr 1fr; gap:24px; }
.site-foot a { color:var(--muted); text-decoration:underline; } .site-foot p { margin:0 0 8px; }
.site-foot .links { display:flex; flex-wrap:wrap; gap:6px 18px; justify-content:flex-end; align-content:flex-start; }

/* ---- narrower screens */
@media (max-width: 1180px) {
  .docs { grid-template-columns:210px minmax(0,1fr); }
  .onpage { display:none; }
  details.toc-m { display:block; margin:6px 0 18px; background:var(--surface); border:1px solid var(--line); border-radius:10px; padding:10px 14px; font-size:14.5px; }
  details.toc-m summary { cursor:pointer; font-weight:600; }
  details.toc-m ul { list-style:none; padding-left:12px; margin:6px 0; } details.toc-m > div > ul { padding-left:0; }
  details.toc-m a { color:var(--muted); display:inline-block; padding:2px 0; }
}
@media (max-width: 900px) {
  .mainnav, .actions .txt { display:none; }
  .menu { display:block; margin-left:auto; position:relative; }
  .menu summary { list-style:none; cursor:pointer; width:40px; height:40px; display:grid; place-items:center; border-radius:8px; color:#fff; font-size:22px; }
  .menu summary::-webkit-details-marker { display:none; }
  .menu[open] summary { background:rgba(255,255,255,.1); }
  .menu .panel { position:absolute; right:0; top:48px; width:min(86vw,320px); background:var(--surface); color:var(--fg); border:1px solid var(--line);
                 border-radius:12px; padding:10px; box-shadow:0 12px 32px rgba(0,0,0,.28); max-height:calc(100vh - 80px); overflow:auto; }
  .menu .panel h4 { margin:10px 8px 4px; font-size:12px; text-transform:uppercase; letter-spacing:.08em; color:var(--muted); }
  .menu .panel a { display:block; padding:8px 10px; border-radius:8px; color:var(--fg); }
  .menu .panel a.on { background:var(--surface2); color:var(--link); font-weight:600; }
  .menu .panel .row { display:flex; gap:8px; padding:8px; border-top:1px solid var(--line); margin-top:8px; }
  .menu .panel .row .btn { flex:1; justify-content:center; }
  .actions { margin-left:0; } .actions .icon { display:none; }
  .docs { grid-template-columns:minmax(0,1fr); padding:18px 16px 32px; gap:0; }
  .sidebar { display:none; }
  .split { grid-template-columns:1fr; }
  .site-foot .in { grid-template-columns:1fr; } .site-foot .links { justify-content:flex-start; }
}
@media (max-width: 560px) {
  body { font-size:15.5px; }
  .site-head .in { padding:0 14px; gap:12px; }
  .brand .ver { display:none; }
  .actions .btn.primary { padding:7px 11px; }
  .hero .in { padding:40px 18px 36px; } .hero h1 { font-size:2.2em; } .hero .tag { font-size:1.1em; }
  .hero .cta .btn { flex:1 1 100%; justify-content:center; }
  .wrap { padding:32px 16px; }
  article h1 { font-size:1.7em; } article h2 { font-size:1.3em; }
  pre { font-size:13px; padding:12px 14px; margin-left:-4px; margin-right:-4px; }
}
"""

CSS_VER = None   # (set in main: hash of the CSS - a new style gets a new URL)
DL_BASE = ""
VERSION = ""          # the Stable version (what the download buttons give); --stable, else srcersion.h
PREVIEW = ""          # a newer Preview version, if there is one (--preview) - named on the landing page


def nav_links(active):
    return "".join('<a href="%s.html"%s>%s</a>' % (s, ' class="on"' if s == active else "", html.escape(t)) for s, t in TOPNAV if s in MD_FILE)


def grouped(active, cls=""):
    titles = {s: t for s, t, _, _ in DOCS}
    out = []
    for g, slugs in GROUPS:
        items = "".join('<a href="%s.html"%s>%s</a>' % (s, ' class="on"' if s == active else "", html.escape(titles[s])) for s in slugs if s in titles)
        if items: out.append("<h4>%s</h4>%s" % (g, items))
    return "".join(out)


def download_url():
    return (DL_BASE or "download/") + "mxb-htmlui-latest.zip"


def installer_url():
    return (DL_BASE or "download/") + "MXB-UI-Setup.exe"


def page(title, active, body, stamp, desc=""):
    ver = '<span class="ver">v%s</span>' % html.escape(VERSION) if VERSION else ""
    head = ('<header class="site-head"><div class="in">'
            '<a class="brand" href="index.html">MXB-UI %s</a>'
            '<nav class="mainnav">%s</nav>'
            '<div class="actions"><a class="btn ghost txt" href="editor/">UI Editor</a>'
            '<a class="icon" href="%s" title="Source on GitHub">%s</a>'
            '<a class="btn ghost txt" href="%s" title="MXB-UI only: the plugins folder as a ZIP">ZIP</a>'
            '<a class="btn primary" href="%s" title="MXB-UI-Setup.exe: finds your game and installs MXB-UI (TrackTalk and Runtime Fixes optional)">Installer</a></div>'
            '<details class="menu"><summary aria-label="Menu">&#9776;</summary><div class="panel">%s'
            '<div class="row"><a class="btn primary" href="%s">Installer</a><a class="btn" href="%s">ZIP</a></div>'
            '<div class="row"><a class="btn" href="editor/">UI Editor</a><a class="btn" href="%s">%s GitHub</a></div></div></details>'
            '</div></header>') % (ver, nav_links(active), REPO, GH_ICON, download_url(), installer_url(), grouped(active), installer_url(), download_url(), REPO, GH_ICON)
    foot = ('<footer class="site-foot"><div class="in"><div>'
            '<p><b>MXB-UI</b> is made by dmkrtz, developed together with Claude (Anthropic). Source-available '
            '(<a href="%s/blob/main/LICENSE">licence</a>) &middot; <a href="%s/blob/main/THIRD-PARTY-NOTICES.md">credits &amp; third-party notices</a>.</p>'
            '<p>MX Bikes is a game by PiBoSo. MXB-UI is an independent plugin, not affiliated with PiBoSo. Graphics, fonts and texts of the original '
            'theme come from MX Bikes (ui.pkz) and are the property of PiBoSo.</p><p>Last updated %s</p></div>'
            '<div class="links"><a href="%s">GitHub</a><a href="%s/releases">Releases</a><a href="%s/issues">Issues</a>'
            '<a href="changelog.html">Changelog</a><a href="mxb-htmlui-docs.zip">All docs (ZIP)</a></div></div></footer>') % (REPO, REPO, stamp, REPO, REPO, REPO)
    meta = '<meta name="description" content="%s">' % html.escape(desc) if desc else ""
    return ('<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">'
            '<meta name="color-scheme" content="light dark"><title>%s</title>%s<link rel="stylesheet" href="style.css?v=%s"></head>'
            '<body>%s<main>%s</main>%s</body></html>') % (html.escape(title), meta, CSS_VER, head, body, foot)


# the landing page's feature tiles: (picture in img/features, title, text, anchor on features.html)
FEATURES = [
    ("main-menu.jpg", "Every page, rebuilt", "The whole menu interface as a web page in the original look - in every display mode, any window shape, nine languages. F9 brings back the game's own menus.", "works-everywhere"),
    ("server-browser.jpg", "A smarter server browser", "Favorites, history, filters, live riders, Retry when joining hangs on \"Syncing\", Enter joins from the password field.", "server-browser"),
    ("chat-window.jpg", "Better chat", "Your chat look, Steam avatars and names, coloured server messages, polls that show your vote, quick chat for the gamepad.", "chat"),
    ("players.jpg", "Online player view", "Tab: every rider with lap times and penalties next to a live track map - and a private message in two keys.", "riding-online"),
    ("quick-chat.jpg", "Made for the controller", "Every page with the gamepad: focus ring, button prompts, on-screen keyboard, quick chat, replay control.", "controller-and-keyboard"),
    ("side-menu.jpg", "Your menu, your scene", "Camera per menu, smart camera, sun and background, menu music from your files, YouTube or Spotify.", "main-menu-and-scene"),
    ("plugins.jpg", "Plugins in the game", "Other plugins get native settings pages in your theme, live cards on the track and one update window.", "plugins-in-the-game"),
    ("theme-dark.jpg", "Themes and the UI editor", "Four themes included - build your own by hand or visually in the browser.", "looks-and-themes"),
]


def features():
    tiles = "".join(
        '<a class="feat" href="features.html#%s"><img src="img/features/%s" alt="%s" loading="lazy"><div class="t"><h3>%s</h3><p>%s</p></div></a>'
        % (a, img, html.escape(t), html.escape(t), html.escape(d)) for img, t, d, a in FEATURES)
    extra = ('<div class="feat-more"><div><b>Also inside:</b> MXB TrackTalk proximity voice chat &middot; MXB Runtime Fixes (faster loading, crash fixes) &middot; '
             'signed updates &middot; installer &middot; report window &middot; MXB-Mods browser &middot; settings backup file</div>'
             '<a class="btn" href="features.html">All features &rarr;</a></div>')
    return '<section class="wrap"><h2>What you get</h2><p class="lead">MXB-UI at a glance - pictures from the theme mxbui-original.</p><div class="feats">%s</div>%s</section>' % (tiles, extra)


def landing():
    titles = {s: (t, d) for s, t, _, d in DOCS}
    def card(s, kicker=""):
        if s not in titles: return ""
        t, d = titles[s]
        return ('<div class="card">%s<h3><a href="%s.html">%s</a></h3><p>%s</p><a class="more" href="%s.html">Read &rarr;</a></div>'
                % ('<div class="kicker">%s</div>' % kicker if kicker else "", s, html.escape(t), html.escape(d), s))
    sums = (DL_BASE or "download/") + "SHA256SUMS.txt"
    return (
        '<section class="hero"><div class="in"><h1>MXB-UI</h1><p class="tag">The MX Bikes UI total overhaul mod</p>'
        '<p>Replaces the complete user interface of MX Bikes with HTML, CSS and JavaScript &ndash; in the original look or in your own themes, '
        'with mouse, keyboard and gamepad. Adds what the game lacks, gives other plugins native settings pages, and works with '
        '<a href="tracktalk.html" style="color:#fff">MXB TrackTalk</a> (proximity voice chat) and MXB Runtime Fixes (faster loading, crash fixes).</p>'
        '<div class="cta"><a class="btn primary big" href="%s">Download installer%s</a>'
        '<a class="btn ghost big" href="%s">Download ZIP</a>'
        '<a class="btn ghost big" href="editor/">Open the UI Editor</a>'
        '<a class="btn ghost big" href="%s">%s View on GitHub</a></div>'
        '<div class="fine">For MX Bikes Standalone and Steam. <b>Installer</b> (<code>MXB-UI-Setup.exe</code>, the easy way): finds your game, installs MXB-UI and offers MXB TrackTalk and MXB Runtime Fixes. '
        '<b>ZIP</b>: MXB-UI only &ndash; close the game and copy the <b>plugins</b> folder into your MX Bikes folder (next to mxbikes.exe). Updates then come through the game. %s<a href="%s">SHA-256</a></div></div></section>'
        '%s'
        '<section class="wrap"><h2>Documentation</h2><p class="lead">Everything about using, extending and understanding MXB-UI.</p>'
        '<div class="grid">%s%s%s</div></section>'
        '<section class="band"><div class="wrap"><h2>For plugin developers</h2><p class="lead">Put your plugin into the game&rsquo;s menus, or read the voice state of TrackTalk.</p>'
        '<div class="split">%s%s</div></div></section>'
        '<section class="wrap"><h2>How it&rsquo;s built</h2><p class="lead">How MX Bikes was analysed, and how MXB-UI works inside.</p>'
        '<div class="grid">%s%s%s</div></section>'
    ) % (installer_url(), " v" + html.escape(VERSION) if VERSION else "", download_url(), REPO, GH_ICON,
         ("The downloads are the Stable release %s; the newer Preview %s comes through the game&rsquo;s update window (Settings &gt; Interface &gt; Updates) or as a ZIP on the <a href=\"%s/releases\">releases page</a>. " % (html.escape(VERSION), html.escape(PREVIEW), REPO)) if PREVIEW and PREVIEW != VERSION else "",
         sums, features(),
         card("features", "Players") + card("user", "Players"), card("editor", "Themes"), card("themes", "Themes"),
         card("plugins", "API"), card("tracktalk", "API"),
         card("analysis"), card("developer"), card("changelog"))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    # GitHub Pages: the downloads are the assets of the repository's newest release, e.g.
    # https://github.com/dmkrtz/mxb-ui/releases/latest/download/
    ap.add_argument("--download-base", default="")
    # the version of the Stable download (update.json) and of the Preview (update-preview.json); without them srcersion.h counts
    ap.add_argument("--stable", default="")
    ap.add_argument("--preview", default="")
    a = ap.parse_args()
    global DL_BASE, CSS_VER, VERSION, PREVIEW
    DL_BASE = a.download_base
    PREVIEW = a.preview
    VERSION = a.stable
    vh = os.path.join(ROOT, "src", "version.h")
    if not VERSION and os.path.exists(vh):
        m = re.search(r'#define MXBUI_VERSION "([^"]+)"', io.open(vh, encoding="utf-8").read())
        VERSION = m.group(1) if m else ""
    os.makedirs(a.out, exist_ok=True)
    stamp = datetime.datetime.now().strftime("%Y-%m-%d")
    img = os.path.join(ROOT, "docs", "img")   # pictures referenced as img/<name> in the documents
    if os.path.isdir(img):
        import shutil
        shutil.copytree(img, os.path.join(a.out, "img"), dirs_exist_ok=True)
    CSS_VER = hashlib.sha256(CSS.encode("utf-8")).hexdigest()[:8]
    io.open(os.path.join(a.out, "style.css"), "w", encoding="utf-8", newline="\n").write(CSS.strip() + "\n")
    zpath = os.path.join(a.out, "mxb-htmlui-docs.zip")
    with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED) as z:
        for slug, title, src, desc in DOCS:
            text = io.open(src, encoding="utf-8-sig").read()
            io.open(os.path.join(a.out, MD_FILE[slug]), "w", encoding="utf-8", newline="\n").write(text)
            z.writestr(MD_FILE[slug], text)
            # read lists directly after a text line (no blank line) as a list, like GitHub does
            out, prev, fence = [], "", False
            for line in text.split("\n"):
                if line.lstrip().startswith("```"):
                    fence = not fence
                if not fence and re.match(r"\s*([*-]|\d+\.) ", line) and prev.strip() and not re.match(r"\s*([*-]|\d+\.) ", prev) and not prev.lstrip().startswith("|"):
                    out.append("")
                out.append(line); prev = line
            text = "\n".join(out)
            md = markdown.Markdown(extensions=["tables", "fenced_code", "toc", "sane_lists"],
                                   extension_configs={"toc": {"toc_depth": "2-3", "permalink": "#", "permalink_class": "headerlink"}})
            body = md.convert(text)
            for name, target in LINKS.items():   # references to other documents -> pages of this website
                body = body.replace("<code>%s</code>" % name, '<a href="%s.html"><code>%s</code></a>' % (target, name))
                body = re.sub(r'href="[^"#]*?\b%s(#[^"]*)?"' % re.escape(name), lambda m, t=target: 'href="%s.html%s"' % (t, m.group(1) or ""), body)   # Markdown links to the file
            if DL_BASE: body = body.replace('href="download/', 'href="' + DL_BASE)   # (e.g. the SDK in the Plugin API document)
            body = body.replace("<table>", '<div class="table-wrap"><table>').replace("</table>", "</table></div>")
            toc = md.toc if "<li>" in md.toc else ""
            actions = ('<div class="doc-actions"><a class="btn" href="%s">%s View on GitHub</a><a class="btn" href="%s" download>Markdown</a></div>'
                       % (source_url(slug, src), GH_ICON, MD_FILE[slug]))
            tocm = '<details class="toc-m"><summary>On this page</summary>%s</details>' % toc if toc else ""
            group = next((g for g, slugs in GROUPS if slug in slugs), "Docs")
            content = ('<div class="docs"><aside class="sidebar">%s</aside><article><div class="crumb">Docs / %s</div>%s%s%s</article>'
                       '<aside class="onpage">%s</aside></div>') % (
                grouped(slug), html.escape(group), actions, tocm, body, "<h4>On this page</h4>" + toc if toc else "")
            io.open(os.path.join(a.out, slug + ".html"), "w", encoding="utf-8", newline="\n").write(page(title + " - MXB-UI", slug, content, stamp, desc))
            print("  %s.html  <- %s" % (slug, os.path.basename(src)))
    # the plugin update tool (tools/update-tool): one page, the logic inline - everything runs in the visitor's browser
    ut = os.path.join(ROOT, "tools", "update-tool")
    if os.path.isdir(ut):
        rd = lambda n: io.open(os.path.join(ut, n), encoding="utf-8").read()
        body = rd("update-tool.html") + "<script>" + rd("update-core.js").replace("</", "<\\/") + "</script><script>" + rd("update-tool.js").replace("</", "<\\/") + "</script>"
        io.open(os.path.join(a.out, "update-tool.html"), "w", encoding="utf-8", newline="\n").write(page("Plugin update tool - MXB-UI", "plugins", body, stamp,
            "Make the files a plugin needs to be updated through MXB-UI - without GitHub, without code, optional signature; everything runs in your browser."))
        print("  update-tool.html")
    io.open(os.path.join(a.out, "index.html"), "w", encoding="utf-8", newline="\n").write(
        page("MXB-UI - The MX Bikes UI total overhaul mod", "", landing(), stamp,
             "MXB-UI replaces the complete MX Bikes user interface with HTML, CSS and JavaScript - themes, UI editor, plugin API, proximity voice chat."))
    if DL_BASE:   # GitHub Pages: no Jekyll (files and folders as they are)
        io.open(os.path.join(a.out, ".nojekyll"), "w").close()
    print("  index.html, style.css, mxb-htmlui-docs.zip (downloads: %s)" % (DL_BASE or "download/"))


if __name__ == "__main__":
    main()
