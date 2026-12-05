"""Evaluate a trained bot and write readable game logs.

Usage (repo root, inside nix develop):
  python scripts/watch.py results/A.pt                      # vs Big Money + Smithy
  python scripts/watch.py results/A.pt --opponent random
  python scripts/watch.py results/A.pt --vs results/B.pt    # model vs model
Options: --games 2000  --logs 3  --sample (draw from the policy instead of argmax)

Prints win rate and average final deck (both seats), and writes the first --logs
games to results/A_games.txt (or results/A_vs_B_games.txt).
"""
import argparse
import ctypes
import os
import sys

import torch

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import puffer  # noqa: E402  (MaskedPolicy)
import pufferlib.models as models  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument("model")
ap.add_argument("--vs", default=None, help="second model (plays seat 1)")
ap.add_argument("--games", type=int, default=2000)
ap.add_argument("--logs", type=int, default=3)
ap.add_argument("--opponent", default="bm", choices=["bm", "random"])
ap.add_argument("--sample", action="store_true")
ap.add_argument("--hidden", type=int, default=128)
ap.add_argument("--layers", type=int, default=2)
ap.add_argument("--seed", type=int, default=12345)
ap.add_argument("--quiet", action="store_true", help="one-line summary")
a = ap.parse_args()

vp = ctypes.c_void_p
lib = ctypes.CDLL(os.path.join(ROOT, "env/dominion/libdominion.so"))
sig = {
    "dom_create": ([ctypes.c_int, ctypes.c_ulonglong], vp),
    "dom_new_game": ([vp, ctypes.c_char_p, ctypes.c_char_p, ctypes.c_char_p], None),
    "dom_obs": ([vp, ctypes.c_int], ctypes.POINTER(ctypes.c_float)),
    "dom_decider": ([vp], ctypes.c_int),
    "dom_step": ([vp, ctypes.c_int], ctypes.c_int),
    "dom_winner": ([vp], ctypes.c_int),
    "dom_went_first": ([vp], ctypes.c_int),
    "dom_pile_name": ([ctypes.c_int], ctypes.c_char_p),
    "dom_destroy": ([vp], None),
}
for fn in ["dom_vp", "dom_turns", "dom_actions_played", "dom_max_actions_turn", "dom_cards_drawn"]:
    sig[fn] = ([vp, ctypes.c_int], ctypes.c_int)
sig["dom_owned"] = ([vp, ctypes.c_int, ctypes.c_int], ctypes.c_int)
for fn, (args, res) in sig.items():
    getattr(lib, fn).argtypes = args
    getattr(lib, fn).restype = res

OBS, NA = lib.dom_obs_size(), lib.dom_num_actions()
names = [lib.dom_pile_name(i).decode() for i in range(NA - 1)]


def load(path):
    pol = models.Policy(models.DefaultEncoder(OBS, a.hidden), models.DefaultDecoder([NA], a.hidden),
                        models.MLP(a.hidden, a.layers))
    pol.load_state_dict(torch.load(path, map_location="cpu"))
    return pol.eval()


def label(path):
    return os.path.basename(path).replace(".pt", "")


policies = [load(a.model), load(a.vs) if a.vs else None]
opp_code = 2 if a.vs else (1 if a.opponent == "random" else 0)
seat_names = [label(a.model).encode(),
              (label(a.vs) if a.vs else ("Random" if a.opponent == "random" else "BigMoney")).encode()]
if seat_names[0] == seat_names[1]:
    seat_names = [seat_names[0] + b"(A)", seat_names[1] + b"(B)"]

h = lib.dom_create(opp_code, a.seed)
stem = label(a.model) + (f"_vs_{label(a.vs)}" if a.vs else "")
log_path = os.path.join(os.path.dirname(a.model), f"{stem}_games.txt")
if os.path.exists(log_path):
    os.remove(log_path)

wins = [0, 0]
ties = first_games = first_wins = 0
keys = ["vp", "turns", "actions", "max_actions", "drawn"]
tot = [{k: 0 for k in keys} for _ in range(2)]
owned = [[0] * (NA - 1) for _ in range(2)]
with torch.no_grad():
    for gi in range(a.games):
        lib.dom_new_game(h, log_path.encode() if gi < a.logs else None, seat_names[0], seat_names[1])
        done = 0
        while not done:
            seat = lib.dom_decider(h) if a.vs else 0
            obs = torch.tensor(lib.dom_obs(h, seat)[:OBS]).unsqueeze(0)
            logits, _, _ = policies[seat].forward_eval(obs, ())
            act = torch.distributions.Categorical(logits=logits).sample() if a.sample else logits.argmax(-1)
            done = lib.dom_step(h, int(act))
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
            for i in range(NA - 1):
                owned[s][i] += lib.dom_owned(h, s, i)
lib.dom_destroy(h)

G = a.games
mode = "sampled" if a.sample else "greedy"
if a.quiet:
    print(f"{stem:<40} win {wins[0]/G:6.1%}  tie {ties/G:5.1%}  VP {tot[0]['vp']/G:5.1f}-{tot[1]['vp']/G:5.1f}  ({mode})")
    sys.exit()
print(f"{seat_names[0].decode()} vs {seat_names[1].decode()}, {G} games, {mode}")
print(f"  {seat_names[0].decode()} wins {wins[0]/G:.1%}, tie {ties/G:.1%}  "
      f"(going first {first_wins/max(1, first_games):.1%}, second {(wins[0]-first_wins)/max(1, G-first_games):.1%})")
for s in range(2):
    t = tot[s]
    print(f"  [{seat_names[s].decode()}] VP {t['vp']/G:.1f}, {t['turns']/G:.1f} turns, "
          f"actions/turn {t['actions']/max(1, t['turns']):.2f}, max actions in a turn {t['max_actions']/G:.1f}, "
          f"cards drawn by actions/turn {t['drawn']/max(1, t['turns']):.2f}")
    print("    final deck: " + ", ".join(f"{n} {c/G:.1f}" for n, c in zip(names, owned[s]) if c / G >= 0.05))
print(f"  logs: {log_path}")
