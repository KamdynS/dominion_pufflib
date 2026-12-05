"""Evaluate a trained bot and write readable game logs.

Usage (repo root, inside nix develop):
  python scripts/watch.py results/NAME.pt [--games 2000] [--logs 3] [--opponent bm|random] [--sample]

Plays --games games (greedy by default; --sample draws from the policy like in
training), prints win rate and average final deck, and writes the first --logs
games to results/NAME_games.txt.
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
ap.add_argument("--games", type=int, default=2000)
ap.add_argument("--logs", type=int, default=3)
ap.add_argument("--opponent", default="bm", choices=["bm", "random"])
ap.add_argument("--sample", action="store_true")
ap.add_argument("--hidden", type=int, default=128)
ap.add_argument("--layers", type=int, default=2)
ap.add_argument("--seed", type=int, default=12345)
a = ap.parse_args()

lib = ctypes.CDLL(os.path.join(ROOT, "env/dominion/libdominion.so"))
lib.dom_create.restype = ctypes.c_void_p
lib.dom_create.argtypes = [ctypes.c_int, ctypes.c_ulonglong]
lib.dom_obs.restype = ctypes.POINTER(ctypes.c_float)
lib.dom_pile_name.restype = ctypes.c_char_p
for fn in ["dom_new_game", "dom_obs", "dom_step", "dom_winner", "dom_went_first", "dom_vp", "dom_turns",
           "dom_owned", "dom_actions_played", "dom_max_actions_turn", "dom_cards_drawn", "dom_destroy"]:
    getattr(lib, fn).argtypes = [ctypes.c_void_p] + {
        "dom_new_game": [ctypes.c_char_p], "dom_step": [ctypes.c_int], "dom_vp": [ctypes.c_int],
        "dom_turns": [ctypes.c_int], "dom_owned": [ctypes.c_int, ctypes.c_int],
        "dom_actions_played": [ctypes.c_int], "dom_max_actions_turn": [ctypes.c_int],
        "dom_cards_drawn": [ctypes.c_int]}.get(fn, [])

OBS, NA = lib.dom_obs_size(), lib.dom_num_actions()
names = [lib.dom_pile_name(i).decode() for i in range(NA - 1)]

policy = models.Policy(models.DefaultEncoder(OBS, a.hidden), models.DefaultDecoder([NA], a.hidden),
                       models.MLP(a.hidden, a.layers))
policy.load_state_dict(torch.load(a.model, map_location="cpu"))
policy.eval()

h = lib.dom_create(1 if a.opponent == "random" else 0, a.seed)
log_path = a.model.replace(".pt", "_games.txt")
if os.path.exists(log_path):
    os.remove(log_path)

wins = ties = first_games = first_wins = 0
tot = {"vp": 0, "opp_vp": 0, "turns": 0, "actions": 0, "max_actions": 0, "drawn": 0}
owned = [0] * (NA - 1)
with torch.no_grad():
    for gi in range(a.games):
        lib.dom_new_game(h, log_path.encode() if gi < a.logs else None)
        done = 0
        while not done:
            obs = torch.tensor(lib.dom_obs(h)[:OBS]).unsqueeze(0)
            logits, _, _ = policy.forward_eval(obs, ())
            act = torch.distributions.Categorical(logits=logits).sample() if a.sample else logits.argmax(-1)
            done = lib.dom_step(h, int(act))
            assert done >= 0, "illegal action"
        w = lib.dom_winner(h)
        wins += w == 0
        ties += w == -1
        if lib.dom_went_first(h):
            first_games += 1
            first_wins += w == 0
        tot["vp"] += lib.dom_vp(h, 0); tot["opp_vp"] += lib.dom_vp(h, 1)
        tot["turns"] += lib.dom_turns(h, 0)
        tot["actions"] += lib.dom_actions_played(h, 0)
        tot["max_actions"] += lib.dom_max_actions_turn(h, 0)
        tot["drawn"] += lib.dom_cards_drawn(h, 0)
        for i in range(NA - 1):
            owned[i] += lib.dom_owned(h, 0, i)
lib.dom_destroy(h)

G = a.games
print(f"{os.path.basename(a.model)} vs {a.opponent}, {G} games, {'sampled' if a.sample else 'greedy'}")
print(f"  win {wins/G:.1%}  tie {ties/G:.1%}  (going first {first_wins/max(1,first_games):.1%}, "
      f"second {(wins-first_wins)/max(1,G-first_games):.1%})")
print(f"  VP {tot['vp']/G:.1f} vs {tot['opp_vp']/G:.1f}, {tot['turns']/G:.1f} turns, "
      f"actions/turn {tot['actions']/max(1,tot['turns']):.2f}, max actions in a turn {tot['max_actions']/G:.1f}, "
      f"cards drawn by actions/turn {tot['drawn']/max(1,tot['turns']):.2f}")
print("  final deck: " + ", ".join(f"{n} {c/G:.1f}" for n, c in zip(names, owned) if c / G >= 0.05))
print(f"  logs: {log_path}")
