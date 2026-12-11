r"""Builds the public documentation site of the MXB-UI (static HTML + Markdown downloads + ZIP).

Usage: python tools/docs2html.py --out <folder>
Sources: the MXB-UI documents (documentation\, the TrackTalk page from voice\docs\) and the pictures in docs\img.
"""
import argparse, datetime, hashlib, html, io, os, re, zipfile
import markdown

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# Markdown sources: MXBUI_DOCS, else <repository>\documentation
DOCDIR = os.environ.get("MXBUI_DOCS") or os.path.join(ROOT, "documentation")
DOCS = [  # (slug, title, source, short description)
    ("user", "User Guide", os.path.join(DOCDIR, "MXBIKES-HTMLUI.md"),
     "For players: installation, usage, settings, controller, updates"),
    ("plugins", "For Developers: Plugin API", os.path.join(DOCDIR, "MXBIKES-HTMLUI-PLUGINS.md"),
     "Put your plugin's settings into the game's menus - seamless and native: API, step by step, complete C++ skeleton, examples"),
    ("tracktalk", "MXB TrackTalk: Proximity Voice & API", os.path.join(ROOT, "voice", "docs", "TRACKTALK.md"),   # (the mxb-tracktalk repository, checked out in voice\)
     "How the proximity voice chat works, and how other plugins read its state (who talks, ranges) - TrackTalk_State"),
    ("editor", "UI Editor", os.path.join(DOCDIR, "MXBIKES-HTMLUI-EDITOR.md"),
     "Build themes visually in the browser: pages, elements, resources, test mode, projects, export"),
    ("themes", "Themes & Attribute Reference", os.path.join(ROOT, "web", "themes", "README.md"),
     "Build your own themes by hand, all .mnu attributes, CSS hooks"),
    ("analysis", "Game Analysis: Findings & Solutions", os.path.join(DOCDIR, "MXBIKES-HTMLUI-ANALYSIS.md"),
     "How we analysed MX Bikes, what we found, what does what in the game, and how each problem is solved"),
    ("changelog", "Changelog", os.path.join(DOCDIR, "MXBIKES-HTMLUI-CHANGELOG.md"),
     "Everything that was built and fixed, version by version - newest first"),
    ("developer", "Technical Reference", os.path.join(DOCDIR, "MXBIKES-HTMLUI-DEVELOPER.md"),
     "How MXB-UI works inside: plugin interface, game <-> HTML protocol, all actions, engine API, updates, performance, test tools"),
]
DOCS = [d for d in DOCS if os.path.exists(d[2])]   # (a document of a repository that is not checked out: left out)
MD_FILE = {slug: "mxb-htmlui-%s.md" % slug for slug, _, _, _ in DOCS}
LINKS = {os.path.basename(src): slug for slug, _, src, _ in DOCS}   # cross-references between the documents

CSS = """
:root { --fg:#1d1f24; --muted:#5b6270; --bg:#f7f7f5; --card:#fff; --line:#e3e3df; --accent:#c0392b; }
* { box-sizing: border-box; }
body { margin:0; font:16px/1.6 "Segoe UI", system-ui, sans-serif; color:var(--fg); background:var(--bg); }
html { -webkit-text-size-adjust:100%; }
header { background:#1d1f24; color:#fff; padding:14px 24px; display:flex; gap:24px; align-items:center; flex-wrap:wrap; }
header nav { display:flex; gap:24px; flex-wrap:wrap; }
header a { color:#fff; text-decoration:none; opacity:.85; } header a:hover, header a.on { opacity:1; text-decoration:underline; }
article img { max-width:100%; height:auto; border:1px solid var(--line); border-radius:6px; }
header .brand { font-weight:700; font-size:18px; opacity:1; margin-right:auto; }
main { max-width:1060px; margin:0 auto; padding:24px; }
.layout { display:grid; grid-template-columns: 260px 1fr; gap:28px; }
nav.toc { position:sticky; top:16px; align-self:start; max-height:calc(100vh - 32px); overflow:auto; font-size:14px; }
nav.toc ul { list-style:none; padding-left:12px; margin:4px 0; } nav.toc > ul { padding-left:0; }
nav.toc a { color:var(--muted); text-decoration:none; } nav.toc a:hover { color:var(--accent); }
article { background:var(--card); border:1px solid var(--line); border-radius:10px; padding:8px 32px 32px; min-width:0; }
h1, h2, h3 { line-height:1.25; } h2 { margin-top:2em; border-bottom:1px solid var(--line); padding-bottom:.3em; }
a { color:var(--accent); }
code { background:#f0f0ec; padding:1px 5px; border-radius:4px; font-size:.92em; overflow-wrap:anywhere; }
main, article, .card { overflow-wrap:break-word; }
pre { background:#1d1f24; color:#eaeaea; padding:14px 16px; border-radius:8px; overflow:auto; }
pre code { background:none; padding:0; color:inherit; }
table { border-collapse:collapse; width:100%; margin:1em 0; font-size:14px; display:block; overflow:auto; }
th, td { border:1px solid var(--line); padding:6px 10px; text-align:left; vertical-align:top; } th { background:#f0f0ec; }
.meta { color:var(--muted); font-size:14px; }
.cards { display:grid; grid-template-columns:repeat(auto-fill,minmax(300px,1fr)); gap:16px; margin:20px 0; }
.card { background:var(--card); border:1px solid var(--line); border-radius:10px; padding:18px; }
.card h3 { margin:0 0 6px; } .card.dl { margin:16px 0; border-color:var(--accent); } .card p { margin:0 0 12px; color:var(--muted); }
.btn { display:inline-block; padding:6px 12px; border:1px solid var(--line); border-radius:6px; text-decoration:none; margin:0 6px 6px 0; font-size:14px; }
.btn.primary { background:var(--accent); border-color:var(--accent); color:#fff; font-weight:600; padding:10px 18px; font-size:16px; }
details.toc-m { display:none; }
@media (max-width: 820px) {
  .layout { grid-template-columns:1fr; } nav.toc { display:none; } article { padding:4px 16px 20px; }
  details.toc-m { display:block; background:var(--card); border:1px solid var(--line); border-radius:10px; padding:10px 14px; font-size:15px; }
  details.toc-m summary { cursor:pointer; font-weight:600; } details.toc-m ul { list-style:none; padding-left:12px; margin:6px 0; }
  details.toc-m > ul { padding-left:0; } details.toc-m a { color:var(--muted); text-decoration:none; display:inline-block; padding:3px 0; }
}
@media (max-width: 640px) {
  body { font-size:15px; }
  header { padding:10px 14px 0; gap:0; display:block; }
  header .brand { display:block; padding-bottom:8px; }
  header nav { flex-wrap:nowrap; overflow-x:auto; gap:18px; padding-bottom:10px; white-space:nowrap; scrollbar-width:none; -webkit-overflow-scrolling:touch; }
  header nav::-webkit-scrollbar { display:none; }
  header nav { -webkit-mask-image:linear-gradient(90deg,#000 82%,transparent); mask-image:linear-gradient(90deg,#000 82%,transparent); padding-right:40px; }   /* (a hint that the row scrolls) */
  main { padding:14px; } h1 { font-size:1.55em; } h2 { font-size:1.3em; }
  article { padding:2px 12px 16px; border-radius:8px; }
  .cards { grid-template-columns:1fr; gap:12px; } .card { padding:14px; }
  pre { padding:10px 12px; font-size:13px; } table { font-size:13px; }
  .btn.primary { display:block; text-align:center; margin-right:0; }
}
"""


CSS_VER = None   # (set in main: hash of the CSS - Cloudflare caches .css per URL, so a new style gets a new URL)


def page(title, nav_slug, body, stamp):
    links = ['<a href="editor/">Open Editor</a>']
    for slug, t, _, _ in DOCS:
        links.append('<a href="%s.html"%s>%s</a>' % (slug, ' class="on"' if slug == nav_slug else "", html.escape(t)))
    links = ['<a class="brand" href="index.html">MXB-UI</a><nav>' + "".join(links) + '</nav>']
    return ("<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
            "<title>%s</title><link rel=\"stylesheet\" href=\"style.css?v=" + CSS_VER + "\"></head><body><header>%s</header><main>%s"
            "<p class=\"meta\">Last updated: %s</p><p class=\"meta\">All graphics, fonts and texts of the standard (original) theme come from MX Bikes (ui.pkz) and are the property of PiBoSo. They are shown here only so the editor looks exactly like the game; MXB-UI is an unofficial fan project.</p></main></body></html>") % (html.escape(title), "".join(links), body, stamp)


DL_BASE = ""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    # GitHub Pages: the downloads are the assets of the site repository's newest release,
    # e.g. https://github.com/dmkrtz/mxb-ui/releases/latest/download/ - no IIS web.config
    ap.add_argument("--download-base", default="")
    a = ap.parse_args()
    global DL_BASE
    DL_BASE = a.download_base
    os.makedirs(a.out, exist_ok=True)
    stamp = datetime.datetime.now().strftime("%Y-%m-%d %H:%M")
    img = os.path.join(ROOT, "docs", "img")   # pictures referenced as img/<name> in the documents
    if os.path.isdir(img):
        import shutil
        shutil.copytree(img, os.path.join(a.out, "img"), dirs_exist_ok=True)
    global CSS_VER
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
                                   extension_configs={"toc": {"toc_depth": "2-3"}})
            body = md.convert(text)
            for name, target in LINKS.items():   # references to other documents -> pages of this website
                body = body.replace("<code>%s</code>" % name, '<a href="%s.html"><code>%s</code></a>' % (target, name))
                body = re.sub(r'href="[^"#]*?\b%s(#[^"]*)?"' % re.escape(name), lambda m, t=target: 'href="%s.html%s"' % (t, m.group(1) or ""), body)   # Markdown links to the file
            toc = md.toc if "<li>" in md.toc else ""
            if DL_BASE: body = body.replace('href="download/', 'href="' + DL_BASE)   # (e.g. the SDK in the Plugin API document)
            dl = '<p><a class="btn" href="%s" download>Download Markdown</a><a class="btn" href="mxb-htmlui-docs.zip">All as ZIP</a></p>' % MD_FILE[slug]
            tocm = '<details class="toc-m"><summary>Contents</summary>%s</details>' % toc if toc else ""
            content = '<div class="layout"><nav class="toc">%s</nav>%s<article>%s%s</article></div>' % (toc, tocm, dl, body)
            io.open(os.path.join(a.out, slug + ".html"), "w", encoding="utf-8", newline="\n").write(page(title + " - MXB-UI", slug, content, stamp))
            print("  %s.html  <- %s" % (slug, os.path.basename(src)))
    # download link with the package's hash: Cloudflare caches .zip per URL, so every build gets its own URL
    zp = os.path.join(a.out, "download", "mxb-htmlui-latest.zip")
    ver = hashlib.sha256(open(zp, "rb").read()).hexdigest()[:10] if os.path.exists(zp) else stamp.replace(" ", "")
    cards = "".join('<div class="card"><h3><a href="%s.html">%s</a></h3><p>%s</p><a class="btn" href="%s.html">Read</a><a class="btn" href="%s" download>Markdown</a></div>'
                    % (s, html.escape(t), html.escape(d), s, MD_FILE[s]) for s, t, _, d in DOCS)
    intro = ("<h1>MXB-UI &ndash; The MX Bikes UI total overhaul mod</h1><p class=\"meta\">Documentation</p><p>A plugin that replaces the complete MX Bikes user interface with HTML/CSS/JS "
             "&ndash; in the original look, with custom themes and a 1:1 converter for PiBoSo's menu files.</p><p><b>Plugin developers:</b> to put your plugin's settings into the game's menus &ndash; seamless and native &ndash; start with <a href='plugins.html'>For Developers: Plugin API</a>. <b>How it was done:</b> <a href='analysis.html'>Game Analysis</a> explains how MX Bikes was analysed, what does what, and how each problem is solved.</p>"
             '<div class="card dl"><h3>Download the plugin</h3><p>For MX Bikes (Standalone and Steam), always the newest release: close the game and copy the ' +
             '<b>plugins</b> folder from the ZIP into your MX Bikes folder (next to mxbikes.exe). Updates then come through the game.</p>' +
             ('<a class="btn primary" href="' + DL_BASE + 'mxb-htmlui-latest.zip">Download MXB-UI</a><a class="btn" href="' + DL_BASE + 'SHA256SUMS.txt">SHA-256</a></div>' if DL_BASE else
              '<a class="btn primary" href="download/mxb-htmlui-latest.zip?v=' + ver + '">Download MXB-UI</a><a class="btn" href="download/SHA256SUMS.txt?v=' + ver + '">SHA-256</a></div>') +
             '<div class="card dl"><h3><a href="editor/">UI Editor</a></h3><p>Build your own UI in the browser: move and resize elements, change fonts, colors and sprites, ' +
             'add icon buttons, action tiles and live values, then export your theme as ZIP. Load your own ui.pkz to see the real game graphics (it stays in your browser).</p>' +
             '<a class="btn" href="editor/">Open the UI Editor</a></div>' +
             '<p><a class="btn" href="mxb-htmlui-docs.zip">Download all documents as ZIP</a></p><div class="cards">%s</div>') % cards
    dev = re.search(r"<p><b>Plugin developers:</b>.*?</p>", intro).group(0)   # (players first: the download right after the first sentence)
    intro = intro.replace(dev, "", 1).replace('<p class="meta">Documentation</p>', "", 1)
    intro = intro.replace('<p><a class="btn" href="mxb-htmlui-docs.zip">', dev + '<p><a class="btn" href="mxb-htmlui-docs.zip">', 1)
    io.open(os.path.join(a.out, "index.html"), "w", encoding="utf-8", newline="\n").write(page("MXB-UI - The MX Bikes UI total overhaul mod", "", intro, stamp))
    if DL_BASE:   # GitHub Pages: no IIS, no Jekyll (files and folders as they are)
        io.open(os.path.join(a.out, ".nojekyll"), "w").close()
        print("  index.html, style.css, mxb-htmlui-docs.zip (downloads: %s)" % DL_BASE)
        return
    # otherwise IIS does not serve .md
    io.open(os.path.join(a.out, "web.config"), "w", encoding="utf-8", newline="\n").write(
        '<?xml version="1.0" encoding="UTF-8"?>\n<configuration>\n  <system.webServer>\n    <staticContent>\n'
        '      <clientCache cacheControlMode="UseMaxAge" cacheControlMaxAge="00:01:00" />\n'
        '      <remove fileExtension=".md" />\n      <mimeMap fileExtension=".md" mimeType="text/markdown; charset=utf-8" />\n'
        '    </staticContent>\n    <defaultDocument enabled="true"><files><clear /><add value="index.html" /></files></defaultDocument>\n'
        '  </system.webServer>\n</configuration>\n')
    print("  index.html, style.css, mxb-htmlui-docs.zip, web.config")


if __name__ == "__main__":
    main()
