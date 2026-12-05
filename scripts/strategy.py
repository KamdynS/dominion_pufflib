"""Turn a bot's game logs into a human-readable strategy: openings + buy table.

Usage (repo root, inside nix develop):
  python scripts/strategy.py results/NAME.pt [--games 1000] [--vs results/OTHER.pt]

Plays --games games (greedy) via watch.py with full logs, then reports for the
model's seat:
  - opening buys (turns 1-2, order-independent)
  - buy table: for each $ amount x Provinces-left bucket, what it buys (most
    common choice, with its share)
"""
import argparse
import collections
import os
import re
import subprocess
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
ap = argparse.ArgumentParser()
ap.add_argument("model")
ap.add_argument("--games", type=int, default=1000)
ap.add_argument("--vs", default=None)
ap.add_argument("--kingdom", type=int, default=0)
a = ap.parse_args()

cmd = [sys.executable, os.path.join(ROOT, "scripts/watch.py"), a.model, "--games", str(a.games),
       "--logs", str(a.games), "--kingdom", str(a.kingdom)]
if a.vs:
    cmd += ["--vs", a.vs]
print(subprocess.run(cmd, capture_output=True, text=True, check=True).stdout)

name = os.path.basename(a.model).replace(".pt", "")
stem = name + (f"_vs_{os.path.basename(a.vs).replace('.pt', '')}" if a.vs else "") + \
    ("" if a.kingdom == 0 else f"_k{a.kingdom}")
log = open(os.path.join(os.path.dirname(a.model), f"{stem}_games.txt")).read()
if a.vs and name == os.path.basename(a.vs).replace(".pt", ""):
    name += "(A)"

header = re.compile(r"^--- (\S+) turn (\d+)\s+\[VP (-?\d+)-(-?\d+), Provinces left (\d+)\] ---")
treasure = re.compile(r"^  (\S+) plays treasures -> \$(\d+)")
buy = re.compile(r"^  (\S+) buys (.+)$")
play = re.compile(r"^  (\S+) plays ([^,]+?)( \(Vassal\))?(,|$)")

BUCKETS = [(7, 8, "8-7"), (5, 6, "6-5"), (3, 4, "4-3"), (1, 2, "2-1")]
openings = collections.Counter()
table = collections.defaultdict(collections.Counter)   # (coins, bucket) -> Counter(first buy)
plays = collections.Counter()
turn = None
for game in log.split("=== New game")[1:]:
    opening = []
    for line in game.splitlines():
        m = header.match(line)
        if m:
            me = m.group(1) == name
            turn = (int(m.group(2)), int(m.group(5))) if me else None
            coins, bought = 0, False
            continue
        if turn is None:
            continue
        if (m := treasure.match(line)):
            coins = int(m.group(2))
        elif (m := buy.match(line)):
            t, prov = turn
            if t <= 2:
                opening.append(m.group(2))
            if not bought:
                b = next(lbl for lo, hi, lbl in BUCKETS if lo <= prov <= hi)
                table[(min(coins, 11), b)][m.group(2)] += 1
                bought = True
        elif (m := play.match(line)) and m.group(2) != "treasures":
            plays[m.group(2)] += 1
        elif "draws:" in line and line.startswith(f"  {name} draws:") and not bought:
            # cleanup without a buy (passed)
            t, prov = turn
            b = next(lbl for lo, hi, lbl in BUCKETS if lo <= prov <= hi)
            table[(min(coins, 11), b)]["(nothing)"] += 1
            bought = True
    openings[" / ".join(sorted(opening)) or "(nothing)"] += 1

G = a.games
print(f"Openings for {name} (turns 1-2):")
for o, c in openings.most_common(6):
    print(f"  {c / G:6.1%}  {o}")
print(f"\nBuy table for {name}: first buy of the turn, by $ and Provinces left")
print(f"{'$':>4} " + "".join(f"{lbl:>22}" for _, _, lbl in BUCKETS))
for coins in range(0, 12):
    cells = []
    for _, _, lbl in BUCKETS:
        c = table.get((coins, lbl))
        if not c:
            cells.append(f"{'-':>22}")
            continue
        top, n = c.most_common(1)[0]
        cells.append(f"{f'{top} {n / sum(c.values()):.0%} (n={sum(c.values())})':>22}")
    print(f"{('11+' if coins == 11 else str(coins)):>4} " + "".join(cells))
print("\nActions played (total over all games): " +
      ", ".join(f"{k} {v}" for k, v in plays.most_common()))
