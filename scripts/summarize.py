"""Print a comparison table of results/*.json."""
import glob
import json
import os
import sys

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "results")
names = sys.argv[1:]
paths = [os.path.join(root, f"{n}.json") for n in names] if names else sorted(glob.glob(f"{root}/*.json"))
cols = [("win", "win", 3), ("win_vs_bm", "vs_bm", 3), ("vp", "vp", 1), ("opp_vp", "opp", 1), ("turns", "turns", 1),
        ("episode_length", "dec/game", 0), ("actions_per_turn", "act/turn", 2),
        ("draw_per_turn", "draw/turn", 2), ("max_coins_turn", "max$", 1), ("provinces", "prov", 2),
        ("own_village", "vill", 1), ("own_smithy", "smithy", 1), ("own_market", "mkt", 1),
        ("own_merchant", "merch", 1), ("own_cellar", "cellar", 1), ("own_militia", "milit", 1),
        ("own_moat", "moat", 1), ("own_silver", "silver", 1), ("own_gold", "gold", 1)]
print(f"{'run':<16}" + "".join(f"{h:>10}" for _, h, _ in cols))
for path in paths:
    r = json.load(open(path))
    f = r["final"]
    print(f"{r['name']:<16}" + "".join(f"{f.get(k, float('nan')):>10.{d}f}" for k, _, d in cols))
