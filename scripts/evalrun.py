"""Evaluate every checkpoint of a run vs Big Money, with engine metrics.

Usage (repo root, inside nix develop):
  python scripts/evalrun.py RUN --kingdom K [--games 1000] [--hidden 128 --layers 2]

One line per checkpoint (results/RUN_ckpt/*.pt, then results/RUN.pt):
  win% vs BM | VP | actions/turn | avg max actions in a turn | cards drawn/turn | top kingdom cards
"""
import argparse
import glob
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from domlib import (CARD_NAMES, NUM_CARDS, OPP_BM, ROOT, kingdom_cards, lib,  # noqa: E402
                    load_policy, policy_action)


def evaluate(path, kingdom, games, hidden, layers, seed=777):
    pol = load_policy(path, hidden, layers)
    h = lib.dom_create(OPP_BM, kingdom, seed)
    wins = vp = turns = actions = maxact = drawn = 0
    owned = [0] * NUM_CARDS
    for _ in range(games):
        lib.dom_new_game(h, None, b"Bot", b"BM")
        done = 0
        while not done:
            done = lib.dom_step(h, policy_action(pol, h, 0))
        wins += lib.dom_winner(h) == 0
        vp += lib.dom_vp(h, 0)
        turns += lib.dom_turns(h, 0)
        actions += lib.dom_actions_played(h, 0)
        maxact += lib.dom_max_actions_turn(h, 0)
        drawn += lib.dom_cards_drawn(h, 0)
        for c in kingdom_cards(kingdom):
            owned[c] += lib.dom_owned(h, 0, c)
    lib.dom_destroy(h)
    top = sorted(((owned[c] / games, CARD_NAMES[c]) for c in kingdom_cards(kingdom)), reverse=True)
    return (wins / games, vp / games, actions / max(1, turns), maxact / games, drawn / max(1, turns),
            ", ".join(f"{n} {v:.1f}" for v, n in top[:5] if v >= 0.1))


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("run")
    ap.add_argument("--kingdom", type=int, required=True)
    ap.add_argument("--games", type=int, default=1000)
    ap.add_argument("--hidden", type=int, default=128)
    ap.add_argument("--layers", type=int, default=2)
    a = ap.parse_args()
    paths = sorted(glob.glob(os.path.join(ROOT, "results", f"{a.run}_ckpt", "*.pt")))
    final = os.path.join(ROOT, "results", f"{a.run}.pt")
    if os.path.exists(final):
        paths.append(final)
    print(f"{a.run}  (vs BM, kingdom {a.kingdom}, {a.games} games, greedy)")
    print(f"  {'ckpt':<8} {'win':>6} {'VP':>5} {'act/t':>6} {'maxact':>6} {'draw/t':>6}  kingdom cards")
    for p in paths:
        w, v, at, ma, dr, top = evaluate(p, a.kingdom, a.games, a.hidden, a.layers)
        name = os.path.basename(p).replace(".pt", "") if "_ckpt" in p else "final"
        print(f"  {name:<8} {w:6.1%} {v:5.1f} {at:6.2f} {ma:6.1f} {dr:6.2f}  {top}", flush=True)
