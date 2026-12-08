"""When does a bot start greening vs Big Money? Province timing, +Buy use, how games end.

Usage: python scripts/timing.py MODEL.pt [MODEL2.pt ...] --kingdom 2 --games 500
"""
import argparse
import os
import statistics as st
import sys
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from domlib import OPPONENTS, card_id, lib, load_policy, policy_action  # noqa: E402

PROV, DUCHY, ESTATE = card_id("Province"), card_id("Duchy"), card_id("Estate")
MARKET, FESTIVAL = card_id("Market"), card_id("Festival")
GREEN = (PROV, DUCHY, ESTATE)


def run(path, kingdom, games, seed=4242, opponent="bm"):
    pol = load_policy(path)
    h = lib.dom_create(OPPONENTS[opponent], kingdom, seed)
    first = [[], []]            # turn of first Province, per seat
    plus_buy_at_first = []      # Markets + Festivals owned at bot's first Province
    prov_turns = Counter()      # bot: Provinces gained per turn -> count of turns
    green_multi = 0             # bot turns gaining >= 2 green cards
    green_turns = 0
    wins = 0
    lengths, ends = [], Counter()
    first_lost = []             # bot first-Province turn in games it lost
    for _ in range(games):
        lib.dom_new_game(h, None, b"Bot", b"BM")
        f = [None, None]
        per_turn_prov, per_turn_green = Counter(), Counter()
        done = 0
        while not done:
            t0 = lib.dom_turns(h, 0) + 1
            before = [[lib.dom_owned(h, s, c) for c in GREEN] for s in range(2)]
            done = lib.dom_step(h, policy_action(pol, h, 0))
            after = [[lib.dom_owned(h, s, c) for c in GREEN] for s in range(2)]
            for s in range(2):
                t = t0 if s == 0 else lib.dom_turns(h, 1)
                dp = after[s][0] - before[s][0]
                if dp > 0 and f[s] is None:
                    f[s] = t
                    if s == 0:
                        plus_buy_at_first.append(lib.dom_owned(h, 0, MARKET) + lib.dom_owned(h, 0, FESTIVAL))
                if s == 0:
                    per_turn_prov[t] += max(0, dp)
                    per_turn_green[t] += sum(max(0, a - b) for a, b in zip(after[0], before[0]))
        for s in range(2):
            if f[s] is not None:
                first[s].append(f[s])
        for t, n in per_turn_prov.items():
            if n:
                prov_turns[n] += 1
        for t, n in per_turn_green.items():
            if n:
                green_turns += 1
                green_multi += n >= 2
        w = lib.dom_winner(h) == 0
        wins += w
        if not w and f[0] is not None:
            first_lost.append(f[0])
        lengths.append(max(lib.dom_turns(h, 0), lib.dom_turns(h, 1)))
        ends["provinces" if lib.dom_supply(h, PROV) == 0 else "3 piles/turn cap"] += 1
    lib.dom_destroy(h)
    tot_prov = sum(k * v for k, v in prov_turns.items())
    name = os.path.basename(os.path.dirname(path)) + "/" + os.path.basename(path) if "_ckpt" in path \
        else os.path.basename(path)
    print(f"{name}: win {wins/games:.1%}, game length {st.mean(lengths):.1f} turns, ended by {dict(ends)}")
    print(f"  first Province: bot turn {st.mean(first[0]):.1f} (median {st.median(first[0])}),"
          f" BM turn {st.mean(first[1]):.1f} (median {st.median(first[1])})")
    if first_lost:
        print(f"  ...in games the bot lost: bot's first Province on turn {st.mean(first_lost):.1f}")
    print(f"  Markets+Festivals owned at first Province: {st.mean(plus_buy_at_first):.1f}")
    print(f"  bot Provinces/game {tot_prov/games:.2f}; share bought in multi-Province turns "
          f"{sum(k * v for k, v in prov_turns.items() if k >= 2)/max(1, tot_prov):.0%};"
          f" turns gaining 2+ green cards {green_multi/max(1, green_turns):.0%} of greening turns;"
          f" Provinces-per-turn histogram {dict(sorted(prov_turns.items()))}")


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("models", nargs="+")
    ap.add_argument("--kingdom", type=int, default=2)
    ap.add_argument("--games", type=int, default=500)
    ap.add_argument("--opponent", default="bm", choices=list(OPPONENTS))
    a = ap.parse_args()
    for m in a.models:
        run(m, a.kingdom, a.games, opponent=a.opponent)
