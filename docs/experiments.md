# Experiments log

## 2026-12-05 — Reward sweep: "you get what you pay for"

Setup: First Game kingdom, agent vs Big Money + Smithy, 30M steps each (~2 min on a
Ryzen 7700X, CPU only), MLP 2×128, masked actions. Reward = win/loss (+1/−1) at game end
**plus one** shaping term paid every agent turn (coef 0.05, normalized so a good turn ≈ 1),
or the end-of-game VP margin. Evaluated over 1000 sampled games with `scripts/watch.py`.

| run | shaping | win vs BM | VP (bot–BM) | turns | actions/turn | cards drawn/turn | final deck (notable) |
|---|---|---|---|---|---|---|---|
| r_coins | coins per turn | 0.0% | 6–72 | 40 | 0.6 | 1.0 | **17 Gold**, 6 Silver, 5 Militia, 3 Smithy, 0.6 Province |
| r_actions | actions played per turn | 0.0% | 0–71 | 33 | **19.2** | 18.0 | 10 Village, 7 Market, 6 Merchant, 6 Moat, 3 Smithy, **Coppers trashed** |
| r_draw | cards drawn per turn | 0.0% | 4–72 | 34 | 12.4 | **34.7** | **8 Village + 7 Smithy**, 7 Cellar |
| r_buys | buys per turn | 0.0% | −1–70 | 31 | 3.3 | 4.3 | 10 Market, 8 Cellar, 5 Militia, 5 Moat |
| r_vp | final VP margin (blend 0.5) | 0.1% | 19–41 | **19** | 1.1 | 0.8 | 6 Duchy, 5 Cellar, 4 Remodel — no treasure bought |

What each bot actually learned (from game logs):

- **coins → Big Money that never greens.** Hits $16 turns and buys Gold forever, because
  Provinces lower next turn's coins. Loses every game on points.
- **actions → an engine with no payoff.** Remodels away its Coppers, then chains Village /
  Market / Merchant: 19 Actions per turn, ~35 in its best turn. Real engine structure, zero VP.
- **draw → Village + Smithy, discovered.** It pairs the two (8 + 7) and adds Cellar to
  redraw — every turn draws its whole deck. Answers "will it pair Village with Smithy when
  draw is rewarded?" with yes. Still never buys a Province.
- **buys → Market spam** and Cellars (cheap buys).
- **VP margin → a three-pile rush.** It can't out-score BM, so it shortens the game:
  Remodel → Remodel → Duchy, emptying Cellar/Remodel/Duchy piles to end the game at turn 19
  and cap BM's lead (41 VP instead of ~70). A real Dominion tactic, found to game a
  margin-based reward.

Takeaways:
1. The agent optimizes exactly what's paid for — engine *components* emerge readily when
   rewarded, but no proxy taught it to convert an engine into Provinces.
2. All 0% vs BM: proxies alone don't solve the "never wins → no win signal" problem.

Earlier pipeline lessons (same day):
- With γ < 1 and a loss every game, the agent learned to **stall** (Cellar loops, 430+
  decisions/game) — a delayed −1 discounts toward 0. Fixed with γ = 1.
- PufferLib clamps rewards to [−1, 1]; shaping must be designed to fit inside it.
