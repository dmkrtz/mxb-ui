"""Analysis: which keys/sub-blocks each item type has in the .mnu files, with example values.
Usage: python tools/mnu_keys.py --game "<game folder>" [--game ...]"""
import argparse, collections, os, sys
sys.path.insert(0, os.path.dirname(__file__))
from mnu2html import read_game, parse_blocks

ap = argparse.ArgumentParser(); ap.add_argument("--game", action="append", required=True); a = ap.parse_args()
keys = collections.defaultdict(lambda: collections.defaultdict(collections.Counter))
count = collections.Counter()

def walk(node, typ, path):
    for k, v in node["props"]:
        if k in ("name", "textid", "tooltip", "guide") or k.startswith("columntextid") or k.startswith("columnsize"):
            v = "*"
        keys[typ][path + k][v if len(v) < 40 else v[:40]] += 1
    for c in node["children"]:
        walk(c, typ, path + c["key"] + ".")

for g in a.game:
    mnus, _ = read_game(g)
    for text in mnus.values():
        for d in parse_blocks(text)["children"]:
            for it in d["children"]:
                if it["key"].startswith("item_"):
                    count[it["key"]] += 1
                    walk(it, it["key"], "")

for typ in sorted(keys):
    print("==", typ, count[typ])
    for k in sorted(keys[typ]):
        vals = keys[typ][k]
        if k.endswith("rect") or k.endswith("pos") or "color" in k or k.endswith("size") or k.startswith("sample") or k.endswith(".sample"):
            print("   %-40s (%d values)" % (k, len(vals)))
        else:
            print("   %-40s %s" % (k, ", ".join("%s(%d)" % (v, n) for v, n in vals.most_common(6))))
