"""Print a comparison table of results/*.json (kingdom piles shown by card name)."""
import glob
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from domlib import CARD_NAMES, kingdom_cards  # noqa: E402

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "results")
names = sys.argv[1:]
paths = [os.path.join(root, f"{n}.json") for n in names] if names else sorted(glob.glob(f"{root}/*.json"))
cols = [("win", "win", 3), ("win_vs_bm", "vs_bm", 3), ("vp", "vp", 1), ("opp_vp", "opp", 1),
        ("turns", "turns", 1), ("episode_length", "dec/game", 0), ("actions_per_turn", "act/turn", 2),
        ("draw_per_turn", "draw/turn", 2), ("max_coins_turn", "max$", 1), ("provinces", "prov", 2),
        ("own_silver", "silver", 1), ("own_gold", "gold", 1)]


def kingdom_of(overrides):
    m = re.search(r"--env\.kingdom (-?\d+)", " ".join(overrides))
    return int(m.group(1)) if m else 0


for path in paths:
    r = json.load(open(path))
    f, k = r["final"], kingdom_of(r["overrides"])
    head = "".join(f"{h:>10}" for _, h, _ in cols)
    print(f"{r['name']:<18}{head}")
    print(f"{'':<18}" + "".join(f"{f.get(key, float('nan')):>10.{d}f}" for key, _, d in cols))
    if k >= 0 and "own_k0" in f:
        deck = [(CARD_NAMES[c], f.get(f"own_k{i}", 0)) for i, c in enumerate(kingdom_cards(k))]
        print(f"{'':<18}kingdom: " + ", ".join(f"{n} {v:.1f}" for n, v in deck if v >= 0.05))
