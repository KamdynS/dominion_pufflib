"""Shared helpers: ctypes bindings to env/dominion/libdominion.so and policy loading."""
import ctypes
import os
import sys

import torch

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import puffer  # noqa: E402,F401  (installs MaskedPolicy)
import pufferlib.models as models  # noqa: E402

OPP_BM, OPP_RANDOM, OPP_SELFPLAY = 0, 1, 2

_vp, _i, _s = ctypes.c_void_p, ctypes.c_int, ctypes.c_char_p
_SIG = {
    "dom_create": ([_i, ctypes.c_ulonglong], _vp),
    "dom_new_game": ([_vp, _s, _s, _s], None),
    "dom_obs": ([_vp, _i], ctypes.POINTER(ctypes.c_float)),
    "dom_step": ([_vp, _i], _i),
    "dom_pile_name": ([_i], _s),
    "dom_destroy": ([_vp], None),
    "dom_set_log_hide": ([_vp, _i], None),
    "dom_set_log_file": ([_vp, _s], None),
    "dom_decision_name": ([_vp], _s),
    "dom_legal": ([_vp, ctypes.POINTER(ctypes.c_ubyte)], _i),
    "dom_owned": ([_vp, _i, _i], _i),
    "dom_hand": ([_vp, _i, _i], _i),
    "dom_play": ([_vp, _i, _i], _i),
    "dom_deck_count": ([_vp, _i, _i], _i),
    "dom_discard": ([_vp, _i, _i], _i),
    "dom_supply": ([_vp, _i], _i),
    "dom_cost": ([_vp, _i], _i),
}
for _fn in ["dom_decider", "dom_winner", "dom_went_first", "dom_coins", "dom_actions", "dom_buys",
            "dom_ctx", "dom_current", "dom_decision"]:
    _SIG[_fn] = ([_vp], _i)
for _fn in ["dom_vp", "dom_turns", "dom_actions_played", "dom_max_actions_turn", "dom_cards_drawn"]:
    _SIG[_fn] = ([_vp, _i], _i)

lib = ctypes.CDLL(os.path.join(ROOT, "env/dominion/libdominion.so"))
for _fn, (_args, _res) in _SIG.items():
    getattr(lib, _fn).argtypes = _args
    getattr(lib, _fn).restype = _res

OBS = lib.dom_obs_size()
NUM_ACTIONS = lib.dom_num_actions()
PASS = NUM_ACTIONS - 1
PILE_NAMES = [lib.dom_pile_name(i).decode() for i in range(PASS)]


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
