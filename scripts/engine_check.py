"""Did the bot find an engine? Kamdyn's criteria, measured on greedy play.

Minimum engine (Kamdyn, 2026-12-07): it draws its whole deck, and after it can do that it
tries to buy double Provinces / other points. Nice to have: all four components
(trash, draw, villages, +Buy). Win rate is reported separately; it is not a criterion.

A "full-deck turn": when the Buy phase starts, every card the bot owns is in hand or in
play (see PlayerStats in env/dominion/dominion.h). Decks of 5 or fewer cards don't count.

Usage (repo root, inside nix develop):
  python scripts/engine_check.py results/ke_anchor_s0.pt --kingdom 7 --opponents bm,bm_cr,dm_smithy
  python scripts/engine_check.py --run ke_anchor_s0 --kingdom 7 --every 4      # every 4th checkpoint
  python scripts/engine_check.py A.pt --vs B.pt --kingdom 7                     # head to head
Games are played in parallel (one batched network call per step), so 2000 games take seconds.
"""
import argparse
import glob
import os
import sys

import numpy as np
import torch

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from domlib import (CARD_NAMES, OBS, OPPONENTS, OPP_SELFPLAY, ROOT, card_id, lib,  # noqa: E402
                    load_policy)

ROLES = [  # (label, cards) — deck at game end
    ("trash", ["Chapel", "Sentry"]),
    ("villages", ["Village", "Festival"]),
    ("terminal draw", ["Smithy", "Council Room"]),
    ("Lab", ["Laboratory"]),
    ("+Buy", ["Market", "Festival", "Council Room"]),
    ("Throne Room", ["Throne Room"]),
    ("Cellar", ["Cellar"]),
]
SHOW = ["Chapel", "Sentry", "Village", "Festival", "Smithy", "Council Room", "Laboratory", "Market",
        "Throne Room", "Cellar", "Copper", "Silver", "Gold", "Estate", "Duchy", "Province"]
STATS = ["full_turns", "first_full_turn", "first_full_owned", "turns_after_full", "vp_buys_after_full",
         "prov_buys_after_full", "multi_vp_after_full", "multi_prov_after_full", "multi_prov_turns",
         "max_actions_turn"]


def obs_of(h, seat):
    return np.ctypeslib.as_array(lib.dom_obs(h, seat), shape=(OBS,)).copy()


def greedy(pol, obs_list):
    with torch.no_grad():
        logits, _, _ = pol.forward_eval(torch.from_numpy(np.stack(obs_list)), ())
    return logits.argmax(-1).tolist()


def play(pol, kingdom, games, opponent="bm", opp_pol=None, seed=2026, batch=256):
    """Play `games` games; return a list of per-game dicts for seat 0 (the network)."""
    selfplay = opp_pol is not None
    opp = OPP_SELFPLAY if selfplay else OPPONENTS[opponent]
    hs = [lib.dom_create(opp, kingdom, seed * 100003 + i) for i in range(min(batch, games))]
    started, out = 0, []
    live = []
    for h in hs:
        if started < games:
            lib.dom_new_game(h, None, b"Bot", b"Opp")
            started += 1
            live.append(h)
    while live:
        seat = [lib.dom_decider(h) if selfplay else 0 for h in live]
        acts = [None] * len(live)
        for p, which in ((pol, 0), (opp_pol, 1)):
            idx = [i for i, s in enumerate(seat) if s == which]
            if idx:
                for i, a in zip(idx, greedy(p, [obs_of(live[i], which) for i in idx])):
                    acts[i] = a
        nxt = []
        for h, a in zip(live, acts):
            r = lib.dom_step(h, a)
            if r < 0:
                raise RuntimeError(f"illegal action {a}")
            if r == 0:
                nxt.append(h)
                continue
            g = {"win": lib.dom_winner(h) == 0, "tie": lib.dom_winner(h) < 0,
                 "vp": lib.dom_vp(h, 0), "opp_vp": lib.dom_vp(h, 1), "turns": lib.dom_turns(h, 0),
                 "actions": lib.dom_actions_played(h, 0), "drawn": lib.dom_cards_drawn(h, 0)}
            for s in STATS:
                g[s] = lib.dom_stat(h, 0, s.encode())
            for c in SHOW:
                g[c] = lib.dom_owned(h, 0, card_id(c))
            out.append(g)
            if started < games:
                lib.dom_new_game(h, None, b"Bot", b"Opp")
                started += 1
                nxt.append(h)
        live = nxt
    for h in hs:
        lib.dom_destroy(h)
    return out


def summarize(gs):
    n = len(gs)
    m = lambda k: sum(g[k] for g in gs) / n  # noqa: E731
    full = [g for g in gs if g["first_full_turn"] > 0]
    after = sum(g["turns_after_full"] for g in gs) or 1
    s = {
        "games": n, "win": m("win"), "tie": m("tie"), "vp": m("vp"), "opp_vp": m("opp_vp"), "turns": m("turns"),
        "act_turn": sum(g["actions"] for g in gs) / max(1, sum(g["turns"] for g in gs)),
        "max_act": m("max_actions_turn"),
        "full_games": len(full) / n,
        "first_full": sum(g["first_full_turn"] for g in full) / max(1, len(full)),
        "full_deck_size": sum(g["first_full_owned"] for g in full) / max(1, len(full)),
        "full_turns": m("full_turns"),
        "vp_per_turn_after": sum(g["vp_buys_after_full"] for g in gs) / after,
        "multi_vp_after": sum(g["multi_vp_after_full"] for g in gs) / after,
        "multi_prov_after": sum(g["multi_prov_after_full"] for g in gs) / after,
        "prov_after_share": sum(g["prov_buys_after_full"] for g in gs) / max(1, sum(g["Province"] for g in gs)),
        "dbl_prov_turns": m("multi_prov_turns"),
    }
    for c in SHOW:
        s[c] = m(c)
    for label, cards in ROLES:
        s["role:" + label] = sum(s[c] for c in cards)
    return s


def verdict(s):
    """Kamdyn's minimum: draws its whole deck, then buys points in multiples."""
    draws = s["full_games"] >= 0.5 and s["full_turns"] >= 2
    greens = s["multi_vp_after"] >= 0.10 or s["multi_prov_after"] >= 0.05
    comps = sum([s["role:trash"] >= 0.5, s["role:villages"] >= 0.5,
                 s["role:terminal draw"] + s["Laboratory"] >= 1, s["role:+Buy"] >= 0.5])
    v = "ENGINE" if draws and greens else ("draws deck, doesn't green in multiples" if draws else "no")
    return v, comps


def line(name, s):
    v, comps = verdict(s)
    return (f"  {name:<14} win {s['win']:6.1%}  VP {s['vp']:4.1f}-{s['opp_vp']:4.1f}  act/t {s['act_turn']:4.2f} "
            f"max {s['max_act']:4.1f} | full-deck: {s['full_games']:5.1%} of games, 1st turn "
            f"{s['first_full']:4.1f} (deck {s['full_deck_size']:4.1f}), {s['full_turns']:4.1f}/game | after: "
            f"{s['vp_per_turn_after']:.2f} VP/turn, 2+VP {s['multi_vp_after']:5.1%}, 2+Prov "
            f"{s['multi_prov_after']:5.1%} | {v}, {comps}/4 parts")


def deck_line(s):
    return "      deck: " + ", ".join(f"{c} {s[c]:.1f}" for c in SHOW if s[c] >= 0.05)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("paths", nargs="*")
    ap.add_argument("--run", help="evaluate results/RUN_ckpt/*.pt and results/RUN.pt")
    ap.add_argument("--every", type=int, default=1, help="with --run: every Nth checkpoint (+ final)")
    ap.add_argument("--kingdom", type=int, required=True)
    ap.add_argument("--opponents", default="bm")
    ap.add_argument("--vs", help="a second network to play head to head")
    ap.add_argument("--games", type=int, default=2000)
    ap.add_argument("--deck", action="store_true", help="print the final deck too")
    ap.add_argument("--hidden", type=int, default=128)
    ap.add_argument("--layers", type=int, default=2)
    a = ap.parse_args()
    torch.set_num_threads(int(os.environ.get("EVAL_THREADS", "2")))
    paths = list(a.paths)
    if a.run:
        ck = sorted(glob.glob(os.path.join(ROOT, "results", f"{a.run}_ckpt", "*.pt")))
        paths += ck[a.every - 1::a.every]
        final = os.path.join(ROOT, "results", f"{a.run}.pt")
        if os.path.exists(final):
            paths.append(final)
    vs = load_policy(a.vs, a.hidden, a.layers) if a.vs else None
    for p in paths:
        pol = load_policy(p, a.hidden, a.layers)
        name = os.path.basename(p).replace(".pt", "")
        print(f"{name}  ({os.path.relpath(p, ROOT)}, kingdom {a.kingdom}, {a.games} games, greedy)", flush=True)
        for o in ([os.path.basename(a.vs)] if vs else a.opponents.split(",")):
            s = summarize(play(pol, a.kingdom, a.games, o, opp_pol=vs))
            print(line("vs " + o.replace(".pt", ""), s), flush=True)
            if a.deck:
                print(deck_line(s), flush=True)
