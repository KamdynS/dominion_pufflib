"""Shared helpers: ctypes bindings to env/dominion/libdominion.so and policy loading.

Cards and actions use global CardIds (same layout as the RL env): action
0..NUM_CARDS-1 = that card, PASS = NUM_CARDS.
"""
import ctypes
import os
import sys

import torch

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import puffer  # noqa: E402,F401  (installs MaskedPolicy)
import pufferlib.models as models  # noqa: E402

OPP_BM, OPP_RANDOM, OPP_SELFPLAY = 0, 1, 2
# Scripted opponents by name (see env/dominion/bots.h). dm_* are ported from Dominiate.
OPPONENTS = {"bm": 0, "random": 1, "engine": 3, "dm_bm": 4, "dm_smithy": 5, "dm_militia": 6,
             "bm_cr": 7, "kengine": 8}
OPP_LABELS = {"bm": "BigMoney", "random": "Random", "engine": "Engine", "dm_bm": "DM-BigMoney",
              "dm_smithy": "DM-BigSmithy", "dm_militia": "DM-DoubleMilitia",
              "bm_cr": "BM+CouncilRoom", "kengine": "KamdynEngine"}

_vp, _i, _s = ctypes.c_void_p, ctypes.c_int, ctypes.c_char_p
_SIG = {
    "dom_create": ([_i, _i, ctypes.c_ulonglong], _vp),
    "dom_new_game": ([_vp, _s, _s, _s], None),
    "dom_obs": ([_vp, _i], ctypes.POINTER(ctypes.c_float)),
    "dom_step": ([_vp, _i], _i),
    "dom_card_name": ([_i], _s),
    "dom_card_impl": ([_i], _i),
    "dom_kingdom_name": ([_i], _s),
    "dom_kingdom_card": ([_i, _i], _i),
    "dom_destroy": ([_vp], None),
    "dom_set_log_hide": ([_vp, _i], None),
    "dom_set_log_file": ([_vp, _s], None),
    "dom_decision_name": ([_vp], _s),
    "dom_legal": ([_vp, ctypes.POINTER(ctypes.c_ubyte)], _i),
    "dom_in_kingdom": ([_vp, _i], _i),
    "dom_supply": ([_vp, _i], _i),
    "dom_cost": ([_vp, _i], _i),
    "dom_known_top": ([_vp, _i, _i], _i),
    "dom_aside": ([_vp, _i], _i),
    "dom_stat": ([_vp, _i, _s], _i),
}
for _fn in ["dom_owned", "dom_hand", "dom_play", "dom_deck_count", "dom_discard"]:
    _SIG[_fn] = ([_vp, _i, _i], _i)
for _fn in ["dom_decider", "dom_winner", "dom_went_first", "dom_coins", "dom_actions", "dom_buys",
            "dom_ctx", "dom_current", "dom_decision", "dom_vassal_card"]:
    _SIG[_fn] = ([_vp], _i)
for _fn in ["dom_vp", "dom_turns", "dom_actions_played", "dom_max_actions_turn", "dom_cards_drawn"]:
    _SIG[_fn] = ([_vp, _i], _i)

lib = ctypes.CDLL(os.path.join(ROOT, "env/dominion/libdominion.so"))
for _fn, (_args, _res) in _SIG.items():
    getattr(lib, _fn).argtypes = _args
    getattr(lib, _fn).restype = _res

OBS = lib.dom_obs_size()
NUM_ACTIONS = lib.dom_num_actions()
NUM_CARDS = lib.dom_num_cards()
PASS = NUM_CARDS
CARD_NAMES = [lib.dom_card_name(i).decode() for i in range(NUM_CARDS)]
KINGDOMS = [lib.dom_kingdom_name(k).decode() for k in range(lib.dom_num_kingdoms())]


def kingdom_cards(k):
    return [lib.dom_kingdom_card(k, s) for s in range(10)]


def card_id(name):
    return CARD_NAMES.index(name)


def load_policy(path, hidden=128, layers=2):
    pol = models.Policy(models.DefaultEncoder(OBS, hidden), models.DefaultDecoder([NUM_ACTIONS], hidden),
                        models.MLP(hidden, layers))
    pol.load_state_dict(torch.load(path, map_location="cpu"))
    return pol.eval()


def policy_action(policy, h, seat, sample=False):
    obs = torch.tensor(lib.dom_obs(h, seat)[:OBS]).unsqueeze(0)
    with torch.no_grad():
        logits, _, _ = policy.forward_eval(obs, ())
    if sample:
        return int(torch.distributions.Categorical(logits=logits).sample())
    return int(logits.argmax(-1))


def legal(h):
    mask = (ctypes.c_ubyte * NUM_ACTIONS)()
    lib.dom_legal(h, mask)
    return [a for a in range(NUM_ACTIONS) if mask[a]]


def game_cards(h):
    """CardIds in the current game (basic cards + kingdom), in CardId order."""
    return [c for c in range(NUM_CARDS) if lib.dom_in_kingdom(h, c)]
