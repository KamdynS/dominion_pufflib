"""Log a few greedy games of a trained network vs a bot, picking games with full-deck turns.

Usage (repo root, inside nix develop):
  python scripts/sample_games.py results/ke1b_anchor_s2.pt --kingdom 7 --opponent bm --out results/ke1b_s2_games.txt
Plays seeds in order, keeps the first N games where the network drew its whole deck at least
once (and N/2 more with none, for contrast), and writes their full logs to --out.
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from domlib import OPPONENTS, lib, load_policy, policy_action  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument("model")
ap.add_argument("--kingdom", type=int, required=True)
ap.add_argument("--opponent", default="bm")
ap.add_argument("--n", type=int, default=4)
ap.add_argument("--out", required=True)
ap.add_argument("--hidden", type=int, default=128)
ap.add_argument("--layers", type=int, default=2)
a = ap.parse_args()
pol = load_policy(a.model, a.hidden, a.layers)
OPP_NAME = a.opponent.encode()  # keep alive: the C side stores the pointer
tmp = a.out + ".tmp"
if os.path.exists(a.out):
    os.remove(a.out)
kept_full = kept_none = 0
for seed in range(1000):
    if kept_full >= a.n and kept_none >= a.n // 2:
        break
    if os.path.exists(tmp):
        os.remove(tmp)
    h = lib.dom_create(OPPONENTS[a.opponent], a.kingdom, seed)
    lib.dom_new_game(h, tmp.encode(), b"Network", OPP_NAME)
    while lib.dom_step(h, policy_action(pol, h, 0)) == 0:
        pass
    full = lib.dom_stat(h, 0, b"full_turns")
    lib.dom_set_log_file(h, None)
    head = (f"=== seed {seed}: Network {lib.dom_vp(h, 0)} VP vs {a.opponent} {lib.dom_vp(h, 1)} VP, "
            f"winner {'Network' if lib.dom_winner(h) == 0 else 'tie' if lib.dom_winner(h) < 0 else a.opponent}, "
            f"full-deck turns {full}, first on turn {lib.dom_stat(h, 0, b'first_full_turn')}, "
            f"double-Province turns {lib.dom_stat(h, 0, b'multi_prov_turns')} ===\n")
    lib.dom_destroy(h)
    keep = (full > 0 and kept_full < a.n) or (full == 0 and kept_none < a.n // 2)
    if keep:
        kept_full += full > 0
        kept_none += full == 0
        with open(a.out, "a") as f:
            f.write(head + open(tmp).read() + "\n")
        print(head, end="")
os.remove(tmp)
