"""Play Dominion against a trained bot (or Big Money) in the terminal.

Usage (repo root, inside nix develop):
  python scripts/play.py results/b3_self_long.pt     # vs a trained bot
  python scripts/play.py bm                           # vs Big Money + Smithy
Options: --seed N (same seed = same shuffles), --show-bot (reveal the bot's hand; off by default)

At each choice, type the number of an option (or the start of a card name).
Other commands: d = my deck, s = supply, q = quit.
"""
import argparse
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from domlib import (OPP_BM, OPP_SELFPLAY, PASS, PILE_NAMES, legal, lib,  # noqa: E402
                    load_policy, policy_action)

sys.stdout.reconfigure(line_buffering=True)  # keep our prints in order with the C log

ap = argparse.ArgumentParser()
ap.add_argument("bot", help="path to a .pt model, or 'bm'")
ap.add_argument("--seed", type=int, default=None)
ap.add_argument("--show-bot", action="store_true")
a = ap.parse_args()

seed = a.seed if a.seed is not None else random.randrange(1 << 30)
bot_is_model = a.bot != "bm"
policy = load_policy(a.bot) if bot_is_model else None
bot_name = (os.path.basename(a.bot).replace(".pt", "") if bot_is_model else "BigMoney").encode()

h = lib.dom_create(OPP_SELFPLAY if bot_is_model else OPP_BM, seed)
if not a.show_bot:
    lib.dom_set_log_hide(h, 0b10)  # hide seat 1's hand and draws

PROMPTS = {
    "action": "Play an Action (or pass to go to your Buy phase)",
    "buy": "Buy a card (or pass to end your turn)",
    "cellar": "Cellar: discard a card (or pass to stop and draw that many)",
    "militia": "Militia: discard down to 3 cards",
    "mine_trash": "Mine: trash a Treasure (or pass)",
    "mine_gain": "Mine: gain a Treasure to your hand costing up to ${ctx}",
    "remodel_trash": "Remodel: trash a card",
    "remodel_gain": "Remodel: gain a card costing up to ${ctx}",
    "workshop": "Workshop: gain a card costing up to $4",
}


def counts(fn, seat=0):
    items = [(PILE_NAMES[i], fn(h, seat, i)) for i in range(PASS)]
    return ", ".join(f"{n} x{c}" if c > 1 else n for n, c in items if c) or "(nothing)"


def show_supply():
    print("  Supply: " + ", ".join(f"{PILE_NAMES[i]} (${lib.dom_cost(h, i)}) {lib.dom_supply(h, i)}"
                                   for i in range(PASS)))


def show_deck():
    print(f"  Your deck ({sum(lib.dom_owned(h, 0, i) for i in range(PASS))} cards): {counts(lib.dom_owned)}")
    print(f"  Draw pile: {counts(lib.dom_deck_count)}")
    print(f"  Discard:   {counts(lib.dom_discard)}")
    print(f"  Opponent owns: {counts(lib.dom_owned, 1)}")


def human_choice():
    options = legal(h)
    dec = lib.dom_decision_name(h).decode()
    print()
    print(f"  >> {PROMPTS.get(dec, dec).format(ctx=lib.dom_ctx(h))}")
    print(f"     hand: {counts(lib.dom_hand)}")
    if dec == "buy":
        print(f"     in play: {counts(lib.dom_play)}")
    if lib.dom_current(h) == 0:
        print(f"     ${lib.dom_coins(h)}  actions {lib.dom_actions(h)}  buys {lib.dom_buys(h)}")
    for k, o in enumerate(options):
        label = "pass / done" if o == PASS else PILE_NAMES[o]
        if dec in ("buy", "mine_gain", "remodel_gain", "workshop") and o != PASS:
            label += f"  (${lib.dom_cost(h, o)}, {lib.dom_supply(h, o)} left)"
        print(f"     {k}) {label}")
    while True:
        try:
            s = input("     > ").strip().lower()
        except EOFError:
            sys.exit()
        if s == "q":
            sys.exit()
        if s == "s":
            show_supply(); continue
        if s == "d":
            show_deck(); continue
        if s.isdigit() and int(s) < len(options):
            return options[int(s)]
        if s in ("p", "pass"):
            if PASS in options:
                return PASS
        matches = [o for o in options if o != PASS and PILE_NAMES[o].lower().startswith(s)] if s else []
        if len(matches) == 1:
            return matches[0]
        print("     ? type an option number, a card name, p (pass), d (deck), s (supply), q (quit)")


print(f"Seed {seed}. You are playing {bot_name.decode()}. Commands: d = deck, s = supply, q = quit.")
lib.dom_new_game(h, b"/dev/stdout", b"You", bot_name)
done = 0
while not done:
    seat = lib.dom_decider(h) if bot_is_model else 0
    a_ = policy_action(policy, h, 1) if seat == 1 else human_choice()
    done = lib.dom_step(h, a_)
print(f"\nFinal: You {lib.dom_vp(h, 0)} VP, {bot_name.decode()} {lib.dom_vp(h, 1)} VP.")
lib.dom_destroy(h)
