"""Evaluate a trained bot and write readable game logs.

Usage (repo root, inside nix develop):
  python scripts/watch.py results/A.pt                      # vs Big Money (+Smithy / +Council Room)
  python scripts/watch.py results/A.pt --opponent random
  python scripts/watch.py results/A.pt --vs results/B.pt    # model vs model
Options: --kingdom 0|1|-1 (First Game, Deck Top, random)  --games 2000  --logs 3
         --sample (draw from the policy instead of argmax)  --quiet (one line)

Prints win rate and average final decks, and writes the first --logs games to
results/A_games.txt (or results/A_vs_B_games.txt).
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from domlib import (CARD_NAMES, KINGDOMS, NUM_CARDS, OPP_BM, OPP_RANDOM, OPP_SELFPLAY,  # noqa: E402
                    lib, load_policy, policy_action)

ap = argparse.ArgumentParser()
ap.add_argument("model")
ap.add_argument("--vs", default=None, help="second model (plays seat 1)")
ap.add_argument("--kingdom", type=int, default=0)
ap.add_argument("--games", type=int, default=2000)
ap.add_argument("--logs", type=int, default=3)
ap.add_argument("--opponent", default="bm", choices=["bm", "random", "engine"])
ap.add_argument("--sample", action="store_true")
ap.add_argument("--hidden", type=int, default=128)
ap.add_argument("--layers", type=int, default=2)
ap.add_argument("--seed", type=int, default=12345)
ap.add_argument("--quiet", action="store_true", help="one-line summary")
a = ap.parse_args()


def label(path):
    return os.path.basename(path).replace(".pt", "")


policies = [load_policy(a.model, a.hidden, a.layers), load_policy(a.vs, a.hidden, a.layers) if a.vs else None]
opp_code = OPP_SELFPLAY if a.vs else {"bm": OPP_BM, "random": OPP_RANDOM, "engine": 3}[a.opponent]
seat_names = [label(a.model).encode(),
              (label(a.vs) if a.vs else {"bm": "BigMoney", "random": "Random", "engine": "Engine"}[a.opponent]).encode()]
if seat_names[0] == seat_names[1]:
    seat_names = [seat_names[0] + b"(A)", seat_names[1] + b"(B)"]

h = lib.dom_create(opp_code, a.kingdom, a.seed)
kname = "random kingdoms" if a.kingdom < 0 else KINGDOMS[a.kingdom]
ktag = "" if a.kingdom == 0 else f"_k{a.kingdom}"
stem = label(a.model) + (f"_vs_{label(a.vs)}" if a.vs else "") + ktag
log_path = os.path.join(os.path.dirname(a.model), f"{stem}_games.txt")
if os.path.exists(log_path):
    os.remove(log_path)

wins = [0, 0]
ties = first_games = first_wins = 0
keys = ["vp", "turns", "actions", "max_actions", "drawn"]
tot = [{k: 0 for k in keys} for _ in range(2)]
owned = [[0] * NUM_CARDS for _ in range(2)]
for gi in range(a.games):
    lib.dom_new_game(h, log_path.encode() if gi < a.logs else None, seat_names[0], seat_names[1])
    done = 0
    while not done:
        seat = lib.dom_decider(h) if a.vs else 0
        done = lib.dom_step(h, policy_action(policies[seat], h, seat, a.sample))
        assert done >= 0, "illegal action"
    w = lib.dom_winner(h)
    if w >= 0:
        wins[w] += 1
    else:
        ties += 1
    if lib.dom_went_first(h):
        first_games += 1
        first_wins += w == 0
    for s in range(2):
        tot[s]["vp"] += lib.dom_vp(h, s)
        tot[s]["turns"] += lib.dom_turns(h, s)
        tot[s]["actions"] += lib.dom_actions_played(h, s)
        tot[s]["max_actions"] += lib.dom_max_actions_turn(h, s)
        tot[s]["drawn"] += lib.dom_cards_drawn(h, s)
        for c in range(NUM_CARDS):
            owned[s][c] += lib.dom_owned(h, s, c)
lib.dom_destroy(h)

G = a.games
mode = "sampled" if a.sample else "greedy"
if a.quiet:
    print(f"{stem:<44} win {wins[0]/G:6.1%}  tie {ties/G:5.1%}  VP {tot[0]['vp']/G:5.1f}-{tot[1]['vp']/G:5.1f}"
          f"  ({mode}, {kname})")
    sys.exit()
print(f"{seat_names[0].decode()} vs {seat_names[1].decode()}, {kname}, {G} games, {mode}")
print(f"  {seat_names[0].decode()} wins {wins[0]/G:.1%}, tie {ties/G:.1%}  "
      f"(going first {first_wins/max(1, first_games):.1%}, second {(wins[0]-first_wins)/max(1, G-first_games):.1%})")
for s in range(2):
    t = tot[s]
    print(f"  [{seat_names[s].decode()}] VP {t['vp']/G:.1f}, {t['turns']/G:.1f} turns, "
          f"actions/turn {t['actions']/max(1, t['turns']):.2f}, max actions in a turn {t['max_actions']/G:.1f}, "
          f"cards drawn by actions/turn {t['drawn']/max(1, t['turns']):.2f}")
    print("    final deck: " + ", ".join(f"{CARD_NAMES[c]} {n/G:.1f}" for c, n in enumerate(owned[s]) if n / G >= 0.05))
print(f"  logs: {log_path}")
