"""Selects recorded game states for the UI editor and scrubs personal/live data.

Usage: python tools/editor_states.py --src test/live --out <editor>/states
Picks one state per distinct page + visible dialogs (from the latest pass-original-* recordings), removes input field
contents, chat lines, player/server names in multiplayer lists and the profile name, and writes index.json.
"""
import argparse, glob, json, os, re

MP_DIALOG = re.compile(r"multi|client|race|chat|lan|serverinfo|poll|penalt|grid|world", re.I)
NICE = {"home/main_menu": "Main menu", "home/settings": "Settings", "home/testing_setup": "Testing setup",
        "home/profiles": "Profiles", "home/bike_choose": "Bike selection", "home/best_laps": "Best laps",
        "home/view_replay": "Replays", "home/viewer": "Main menu", "home/multisetup": "Multiplayer", "pit/time_trial": "Pit box",
        "pit/setup": "Garage", "pit/settings": "Settings", "mtrack": "Riding (HUD)", "replay": "Replay viewer",
        "connection": "Loading", "chat/pit/multi_pit": "Multiplayer pit", "mtrackm": "Riding online (HUD)",
        "chat/pit/multi_racesetup": "Multiplayer pit", "chat/gate_choose": "Multiplayer pit",
        "chat/pit/setup": "Multiplayer pit", "chat/pit/bike_info": "Multiplayer pit", "pit/photo": "Pit box",
        "pit/straightrhythm_pit": "Straight Rhythm", "pit/testingday_pit": "Testing Day", "setup_test": "Garage",
        "home/bike_info": "Bike selection", "home/hostsetup": "Multiplayer", "home/multi_racesetup": "Multiplayer"}


PERSONAL_ITEMS = {"id_name": "Rider", "id_guid": "FF0000000000000000", "id_nickname": "Rider", "id_ridername": "Rider"}


POP_TYPES = {1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}   # button, spin, slider, check, radio, edit, list, pull, text, bitmap, darkbox
MODAL_DIALOGS = re.compile(r"^(idd_calibration)$", re.I)   # always modals (same list as web/widgets.js MODAL_DIALOGS)


def is_modal(state, name):
    """The same rule as web/widgets.js popupParts: one dialog box with buttons + texts/fields inside; 400..640 x 140..320 anywhere
    (small popups) or up to 640 x 620 in the middle of the screen (larger modals). Page panels (wider) and side panels are no modals."""
    d = next((x for x in state.get("dialogs", []) if x.get("name") == name and x.get("visible")), None)
    if not d:
        return False
    items = [i for i in d.get("items", []) if not i.get("hidden") and i.get("rect")]
    panels = [i for i in items if i.get("type") == 11 and re.match(r"dialog\d+x\d+", (i.get("sprite") or "").lower().replace(".tga", ""))]
    if len(panels) != 1:
        return False
    m = re.match(r"dialog(\d+)x(\d+)", panels[0]["sprite"].lower()); bw, bh = int(m.group(1)), int(m.group(2))
    b = panels[0]["rect"]; cx, cy = (b[0] + b[1]) / 2, (b[2] + b[3]) / 2
    small = 400 <= bw <= 640 and 140 <= bh <= 320
    medium = 400 <= bw <= 640 and 320 < bh <= 620 and abs(cx - .5) < .03 and abs(cy - .5) < .03
    # wider message boxes over a dimmed screen (Corrupted Paints, Data Mismatch, Calibration: 800 x 500) are modals too
    dimmed = any(i.get("type") == 12 and i["rect"][1] - i["rect"][0] > .98 and i["rect"][3] - i["rect"][2] > .98 for i in items)
    large = dimmed and 640 < bw <= 820 and bh <= 620 and abs(cx - .5) < .03 and abs(cy - .5) < .03 and len(items) <= 8   # (same as widgets.js)
    if not (small or medium or large or MODAL_DIALOGS.match(name)):
        return False
    btn = body = 0
    for i in items:
        r = i["rect"]
        if i is panels[0] or (i.get("type") == 12 and r[1] - r[0] > .98 and r[3] - r[2] > .98):
            continue
        if not (r[0] >= b[0] - .01 and r[1] <= b[1] + .01 and r[2] >= b[2] - .01 and r[3] <= b[3] + .01):
            continue   # outside the box: page title, logo ...
        if i.get("type") not in POP_TYPES:
            return False
        if i.get("type") == 1:
            btn += 1
        elif i.get("type") in (3, 4, 5, 6, 7, 8, 9, 10):
            body += 1
    return btn > 0 and body > 0
def personal_values(files):
    """Profile name, rider name and GUID of the recording account - replaced in every published state."""
    vals = {}
    for f in files:
        try:
            s = json.load(open(f, encoding="utf-8-sig"))
        except Exception:
            continue
        for d in s.get("dialogs", []):
            for it in d.get("items", []):
                n = it.get("name", "").lower()
                if n in PERSONAL_ITEMS and it.get("text") and len(it["text"]) > 2:
                    vals[it["text"]] = PERSONAL_ITEMS[n]
                if n == "id_curprofile":
                    for k, e in enumerate(it.get("entries", [])):
                        if len(e) > 2:
                            vals.setdefault(e, "Profile %d" % (k + 1))
    return vals


def scrub(state):
    names = {}
    def fake(kind, text):
        if not text or not re.search(r"[A-Za-z]{2}", text):
            return text
        key = text.lower()
        if key not in names:
            names[key] = "%s %d" % (kind, len(names) + 1)
        return names[key]
    for d in state.get("dialogs", []):
        mp = bool(MP_DIALOG.search(d.get("name", "")))
        for it in d.get("items", []):
            t = it.get("type")
            if t == 7:   # input fields: never publish contents (passwords, chat, profile name)
                it["text"] = ""
                if "lineText" in it:
                    it["lineText"] = [[c, "Sample chat line %d" % (i + 1)] for i, (c, _) in enumerate(it["lineText"][:6])]
            if t == 8 and mp:
                it["rows"] = it.get("rows", [])[:12]
                it["count"] = len(it["rows"])
                for r in it["rows"]:
                    for c in r.get("c", []):
                        c["t"] = fake("Player" if "client" in d["name"].lower() or "race" in d["name"].lower() else "Server", c.get("t", ""))
            if d.get("name", "").lower().startswith("idd_serverinfo"):   # server info: real server name -> placeholder
                n = it.get("name", "").lower()
                if n == "id_name":
                    it["text"] = fake("Server", it.get("text", ""))
                elif n == "id_class" and t == 7:
                    it["text"] = "MX1 OEM, MX2 OEM"   # sample (input fields are never published as recorded)
            if t == 9 and mp and d.get("name", "").lower().endswith("world"):
                it["entries"] = [fake("Server", e) for e in it.get("entries", [])]
    state.pop("guide", None)
    return state


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--src", required=True)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    for f in glob.glob(os.path.join(a.out, "*.json")):
        os.remove(f)
    files = sorted(glob.glob(os.path.join(a.src, "pass-original-*-state.json")), key=os.path.getmtime)
    extra = os.path.join(a.src, "extra-areas.json")   # extra recordings (e.g. dialogs opened from a page)
    extras = {k: v for k, v in json.load(open(extra, encoding="utf-8-sig")).items() if not k.startswith("_")} if os.path.exists(extra) else {}
    gen = os.path.join(a.src, "extra-areas-gen.json")   # written by tools/template_states.py
    if os.path.exists(gen): extras.update(json.load(open(gen, encoding="utf-8")))
    def rec_path(area, k):   # state k of an area: pass-original-<area>-k, or <rec>-(start+k) for an area taken from another run
        v = extras.get(area, {})
        if v.get("states"):   # explicit list: state k = states[k] (recordings of another run, in any order)
            st = v["states"]
            return os.path.join(a.src, "%s-state.json" % st[k]) if k < len(st) else os.path.join(a.src, "-missing-")
        if v.get("rec"):
            return os.path.join(a.src, "%s-%d-state.json" % (v["rec"], int(v.get("start", 0)) + k))
        return os.path.join(a.src, "pass-original-%s-%d-state.json" % (area, k))
    for area, v in extras.items():
        if v.get("rec") or v.get("states"):
            files += [rec_path(area, k) for k in range(len(v.get("steps", [])) + 1)]
    personal = personal_values(glob.glob(os.path.join(a.src, "*-state.json")))
    seen, index = set(), []
    file_of = {}   # page key -> published file
    def key_of(s):
        vis = [d["name"] for d in s.get("dialogs", []) if d.get("visible")]
        return s.get("page", "") + "|" + ",".join(sorted(n.lower() for n in vis)), vis
    for f in files:
        try:
            s = json.load(open(f, encoding="utf-8-sig"))
        except Exception:
            continue
        if not s.get("active"):
            continue
        key, vis = key_of(s)
        if not vis or key in seen:
            continue
        seen.add(key)
        tops = [n for n in vis if n.lower() != "idd_chatswitch"]
        top = tops[-1] if tops else vis[-1]
        label = "%s - %s" % (NICE.get(s.get("page", ""), s.get("page", "")), top)
        slug = re.sub(r"[^a-z0-9]+", "-", (s.get("page", "") + "-" + top).lower()).strip("-")
        name = "%02d-%s.json" % (len(index) + 1, slug)
        text = json.dumps(scrub(s), ensure_ascii=False, separators=(",", ":"))
        for real, fake_value in sorted(personal.items(), key=lambda kv: -len(kv[0])):
            text = text.replace(json.dumps(real, ensure_ascii=False)[1:-1], fake_value)
        open(os.path.join(a.out, name), "w", encoding="utf-8").write(text)
        entry = {"file": name, "label": label, "dialogs": [n.lower() for n in vis]}
        if is_modal(s, top):
            entry["modal"] = True   # editor area "Modals" (UI editor: Modal Designer)
        index.append(entry)
        file_of[key] = name
    # further modals that no recorded pass shows as a page of its own (extra-areas.json "_modals": [{state, dialog}])
    mods = []
    if os.path.exists(extra):
        mods = json.load(open(extra, encoding="utf-8-sig")).get("_modals", [])
    for m in mods:
        fp = os.path.join(a.src, m["state"] + "-state.json")
        if not os.path.exists(fp) or any(e["label"].lower().endswith(" - " + m["dialog"].lower()) for e in index):
            continue
        st = json.load(open(fp, encoding="utf-8-sig"))
        vis = [d["name"] for d in st.get("dialogs", []) if d.get("visible")]
        name = "%02d-modal-%s.json" % (len(index) + 1, re.sub(r"[^a-z0-9]+", "-", m["dialog"].lower()).strip("-"))
        text = json.dumps(scrub(st), ensure_ascii=False, separators=(",", ":"))
        for real, fake_value in sorted(personal.items(), key=lambda kv: -len(kv[0])):
            text = text.replace(json.dumps(real, ensure_ascii=False)[1:-1], fake_value)
        open(os.path.join(a.out, name), "w", encoding="utf-8").write(text)
        index.append({"file": name, "label": "%s - %s" % (NICE.get(st.get("page", ""), st.get("page", "")), m["dialog"]), "dialogs": [n.lower() for n in vis], "modal": True})
    # Better chat / quick chat (MXB-UI, riding online): pages with sample data (tools/editor_chat_template.json: the HUD + the chat
    # window, recorded and scrubbed); "mxbSample" lets the page show sample riders, messages and the quick chat (web/app.js)
    tpl_path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "editor_chat_template.json")
    if os.path.exists(tpl_path):
        riders = [{"sid": "s1", "num": 24, "name": "Kai", "bike": "", "persona": "kai_mx"}, {"sid": "s2", "num": 77, "name": "Mason", "bike": "", "persona": "mason77"}]
        hud = ["Kai: Good luck everyone!", "Race 1 starting", "Mason: Nice pass!"]
        log = [[4294967295, "Practice session starting"], [4292340651, "Kai: Waiting at the gate"], [4292340651, "Mason: Sick whip!"],
               [4294967295, "Rider99 has been kicked"], [4294967295, "Race 1 starting"], [4292340651, "Mason: Nice pass!"],
               [4292340651, "Kai: gg - that was a close moto, see you at the gate for race 2"]]
        # player view (TAB): eight riders and a made-up motocross track (a loop with rhythm-section wiggles), positions along it
        import math
        line = []
        for i in range(240):
            t = i / 240 * 2 * math.pi
            r = 160 + 38 * math.sin(3 * t) + 12 * math.sin(11 * t)
            line += [round(r * math.cos(t) * 1.45, 1), round(r * math.sin(t), 1)]
        pv_list = [{"num": n, "pos": i + 1, "best": b, "last": l, "laps": 6, "penalty": pen, "state": 0, "pit": 0, "name": nm, "bike": bk}
                   for i, (n, nm, bk, b, l, pen) in enumerate([
                       (24, "Kai", "Kawasaki KX450", 112874, 113402, 0), (77, "Mason", "Yamaha YZ450F", 113205, 113917, 0),
                       (12, "Lucas", "KTM 450 SX-F", 113950, 114312, 0), (5, "Noah", "Honda CRF450R", 114488, 115033, 5000),
                       (41, "Leon", "Husqvarna FC 450", 115102, 115900, 0), (8, "Elias", "GasGas MC 450F", 115770, 116204, 0),
                       (33, "Finn", "Suzuki RM-Z450", 116330, 117801, 10000), (99, "Ben", "Beta 450 RX", 0, 121044, 0)])]
        pv_pos = [[24, .42, 0], [77, .405, 0], [12, .37, 0], [5, .31, 0], [41, .22, 0], [8, .205, 1], [33, .12, 0], [99, .03, 0]]
        pv_riders = riders + [{"sid": "s%d" % (i + 3), "num": r["num"], "name": r["name"], "bike": r["bike"], "persona": ""} for i, r in enumerate(pv_list[2:])]
        def chat_page(slug, title, history, qchat, players=None, qcstyle=0):
            st = json.load(open(tpl_path, encoding="utf-8"))
            for d in st["dialogs"]:
                if d["name"] == "idd_chat_history":
                    d["visible"] = 1 if history else 0
                for it in d.get("items", []):
                    if d["name"] == "idd_multi_hud" and it.get("name", "").startswith("ID_CHAT"):
                        k = int(it["name"][-1]) - 1; it["text"] = hud[k] if k < len(hud) else ""; it["hidden"] = 0
                    if d["name"] == "idd_chat_history" and it.get("name") == "ID_EDIT":
                        it["lineText"] = log
            st["mxbSample"] = {"riders": pv_riders if players else riders, "qchat": qchat, "qcstyle": qcstyle}
            if players:
                st["mxbSample"]["players"] = {"track": "Sample Valley MX", "list": pv_list, "line": line, "sf": 0, "len": 0, "pos": pv_pos, "sel": 0}
            name = "%02d-mtrackm-%s.json" % (len(index) + 1, slug)
            open(os.path.join(a.out, name), "w", encoding="utf-8").write(json.dumps(st, ensure_ascii=False, separators=(",", ":")))
            vis = [d["name"] for d in st["dialogs"] if d.get("visible")]
            index.append({"file": name, "label": "Riding online (HUD) - " + title, "dialogs": [n.lower() for n in vis], "mxb": True})
        chat_page("better-chat", "Better chat: messages", False, "")
        chat_page("chat-window", "Better chat: chat window (F5)", True, "")
        chat_page("quick-chat", "Quick chat", False, "main")
        chat_page("quick-chat-group", "Quick chat: a group", False, "left")
        chat_page("quick-chat-cross", "Quick chat: design Center cross", False, "left", None, 1)
        chat_page("quick-chat-floating", "Quick chat: design Floating", False, "left", None, 2)
        chat_page("players", "Online players (TAB)", False, "", True)
    order = ["home/main_menu", "home/settings", "home/profiles", "home/bike_choose", "home/best_laps", "home/view_replay",
             "home/testing_setup", "pit/time_trial", "pit/setup", "replay", "mtrack", "home/multisetup", "chat/pit/multi_pit", "mtrackm"]
    def rank(e):
        st = json.load(open(os.path.join(a.out, e["file"]), encoding="utf-8")).get("page", "")
        return (order.index(st) if st in order else 99, e["label"])
    index.sort(key=rank)
    # dialogs that only appear under another one (frames like idd_options / idd_garage, the replay controls idd_replay and
    # idd_replay_classification ...) get a page of their own on the first recording that shows them - only the dialog a
    # page is named after is editable in the editor (the replay UI must be changeable completely)
    named = {e["label"].split(" - ")[-1].lower() for e in index} | {"idd_multi_hud", "idd_chat_history"}
    extra_pages = []
    for e in sorted(index, key=lambda x: ("Multiplayer pit - " not in x["label"], len(x["dialogs"]))):   # (pit dialogs: on the pit's own page)
        for n in e["dialogs"]:
            if n in named or n == "idd_home":
                continue
            named.add(n)
            extra_pages.append((index.index(e), {"file": e["file"], "label": e["label"].rsplit(" - ", 1)[0] + " - " + n, "dialogs": e["dialogs"], "under": True}))
    for k, (pos, entry) in sorted(enumerate(extra_pages), key=lambda x: (-x[1][0], -x[0])):
        index.insert(pos, entry)   # before the page it was found on (frames first, in the order the game stacks them)
    json.dump(index, open(os.path.join(a.out, "index.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    # navigation map for the editor's test mode: recorded click -> resulting page
    # (test/Run-FullPass.ps1: per area Open + Steps; state k was saved after step k, state 0 after Open)
    edges, areas = [], {}
    rf = os.path.join(os.path.dirname(os.path.abspath(a.src)), "Run-FullPass.ps1")
    for m in re.finditer(r"^\s*(\w+)\s*=\s*@\{\s*Open\s*=\s*'([^']*)';\s*Steps\s*=\s*@\(([^)]*)\)", open(rf, encoding="utf-8-sig").read(), re.M):
        areas[m.group(1)] = (m.group(2), re.findall(r"'([^']*)'", m.group(3)))
    for name, v in extras.items():
        areas[name] = (v.get("open", ""), v.get("steps", []))
    def fkey(area, k):
        p = rec_path(area, k)
        try:
            s = json.load(open(p, encoding="utf-8-sig"))
        except Exception:
            return None, None
        return (file_of.get(key_of(s)[0]) if s.get("active") else None), s
    main_menu = next((v for k, v in file_of.items() if k.startswith("home/main_menu|") and "exit" not in k), None)
    def add(frm, dlg, item, to):
        if frm and to and frm != to and item:
            e = {"from": frm, "dlg": dlg, "item": item.lower(), "to": to}
            if e not in edges:
                edges.append(e)
    def dlg_of(s, item):
        for d in (s or {}).get("dialogs", []):
            if d.get("visible") and any(i.get("name", "").lower() == item.lower() for i in d.get("items", [])):
                return d["name"].lower()
        return ""
    for area, (open_item, steps) in areas.items():
        prev, prev_s = fkey(area, 0)
        if open_item and main_menu:
            add(main_menu, "main_menu", open_item, prev)
        last = None   # last click edge (a following wait: step retargets it to the page after loading)
        for k, step in enumerate(steps, 1):
            cur, cur_s = fkey(area, k)
            if step.startswith("wait:"):
                if last is not None and cur:
                    last["to"] = cur
            elif ":" not in step and step != "OPT":   # plain clicks only (ITEM:B2 / OPT:n change values -> simulated)
                add(prev, dlg_of(prev_s, step), step, cur)
                last = edges[-1] if edges and edges[-1]["from"] == prev and edges[-1]["item"] == step.lower() else None
            else:
                last = None
            if cur:
                prev, prev_s = cur, cur_s
    # a "Settings" button always leads to the settings - the pit opens the same dialogs as the main menu (only the page
    # name differs: pit/settings), so one Settings area for all; every page that has one, whether a recorded click exists or not
    def first(prefix):
        return next((e["file"] for e in index if e["label"].startswith(prefix) and not e.get("under") and not e.get("modal")), None)
    home_set = first("Settings - idd_graphic_options") or first("Settings - ")   # (the tab the game opens first)
    for e in index:
        if e.get("under") or e.get("modal") or any(x["from"] == e["file"] and x["item"] == "id_settings" for x in edges):
            continue   # (a modal on top: its own buttons only; a recorded click wins)
        try:
            s = json.load(open(os.path.join(a.out, e["file"]), encoding="utf-8"))
        except Exception:
            continue
        to = home_set
        for d in s.get("dialogs", []):
            if not d.get("visible") or d.get("blocked"):
                continue
            for it in d.get("items", []):
                if it.get("type") == 1 and (it.get("name") or "").lower() == "id_settings" and not it.get("hidden"):
                    add(e["file"], d["name"], it["name"], to)
    json.dump({"edges": edges}, open(os.path.join(a.out, "nav.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    # refuse to publish if any personal value slipped through
    for fn in os.listdir(a.out):
        body = open(os.path.join(a.out, fn), encoding="utf-8").read()
        for real in personal:
            if real in body:
                raise SystemExit("personal data left in %s - not published" % fn)
    print("%d pages, %d personal values replaced, %d navigation edges" % (len(index), len(personal), len(edges)))


if __name__ == "__main__":
    main()
