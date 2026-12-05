"""Convert First Game models from the old pile-indexed layout (v1, 17 piles) to the
card-indexed layout (v2, every base-set card). Exact: the converted network makes
the same choices as the original.

Usage: python scripts/transplant.py OLD.pt NEW.pt
"""
import ctypes
import os
import sys

import torch

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from domlib import CARD_NAMES, NUM_ACTIONS, OBS, PASS, lib  # noqa: E402

lib.dom_obs_offset.argtypes = [ctypes.c_char_p]
lib.dom_obs_offset.restype = ctypes.c_int
new = {k: lib.dom_obs_offset(k.encode()) for k in
       ["decision", "ctx", "empty_piles", "hand", "play", "draw", "discard", "owned", "opp_owned",
        "supply", "trash", "mask"]}

# v1 layout (First Game, piles in this order)
OLD_PILES = ["Copper", "Silver", "Gold", "Estate", "Duchy", "Province", "Curse", "Cellar", "Market",
             "Merchant", "Militia", "Mine", "Moat", "Remodel", "Smithy", "Village", "Workshop"]
NP, OLD_DEC = 17, 9
old = {"decision": 0, "ctx": OLD_DEC}
old["empty_piles"] = old["ctx"] + 15          # ctx .. empty_piles: 16 scalars, same order in both
for i, b in enumerate(["hand", "play", "draw", "discard", "owned", "opp_owned", "supply", "trash", "mask"]):
    old[b] = old["empty_piles"] + 1 + i * NP
OLD_OBS, OLD_ACT = old["mask"] + NP + 1, NP + 1
assert new["empty_piles"] - new["ctx"] == 15

card = [CARD_NAMES.index(n) for n in OLD_PILES]
col = {}                                       # old obs index -> new obs index
for d in range(OLD_DEC):
    col[old["decision"] + d] = new["decision"] + d
for k in range(16):
    col[old["ctx"] + k] = new["ctx"] + k
for b in ["hand", "play", "draw", "discard", "owned", "opp_owned", "supply", "trash", "mask"]:
    for p in range(NP):
        col[old[b] + p] = new[b] + card[p]
col[old["mask"] + NP] = new["mask"] + PASS     # pass flag
row = {p: card[p] for p in range(NP)}          # old action -> new action
row[NP] = PASS

sd = torch.load(sys.argv[1], map_location="cpu")
enc_w, dec_w, dec_b = "encoder.encoder.weight", "decoder.decoder.weight", "decoder.decoder.bias"
assert sd[enc_w].shape[1] == OLD_OBS and sd[dec_w].shape[0] == OLD_ACT, "not a v1 model"
w = torch.zeros(sd[enc_w].shape[0], OBS)
for o, n in col.items():
    w[:, n] = sd[enc_w][:, o]
sd[enc_w] = w
dw = torch.zeros(NUM_ACTIONS, sd[dec_w].shape[1])
db = torch.zeros(NUM_ACTIONS)
for o, n in row.items():
    dw[n], db[n] = sd[dec_w][o], sd[dec_b][o]
sd[dec_w], sd[dec_b] = dw, db
torch.save(sd, sys.argv[2])
print(f"{sys.argv[1]} -> {sys.argv[2]}  (obs {OLD_OBS}->{OBS}, actions {OLD_ACT}->{NUM_ACTIONS})")
