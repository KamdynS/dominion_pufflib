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

## 2026-12-05 — Batch 2: curriculum, combined rewards, self-play (100M steps each, ~5 min)

| run | setup | win vs BM (eval, greedy, 4000 games) | what it plays |
|---|---|---|---|
| b2_cur_win | opponents random→BM over 50M, win/loss only | 0% | beat random with junk; collapsed to stalling once all-BM |
| b2_cur_vp | random→BM + VP margin fading out | **54.8%** | Smithy Big Money |
| b2_combo_const | vs BM, draw + coins + VP margin, constant | 0% | Village/Smithy/Cellar draw engine, never greens |
| b2_combo_fade | same, fading to win/loss | 0% | same; shaping habits never unlearned |
| b2_cur_combo_fade | random→BM + combo fading | 0% | same |
| **b2_self** | **self-play, win/loss only** (10% of envs vs BM, for measurement) | **56.9%** | Smithy Big Money, tuned |
| b2_self_draw | self-play + draw shaping fading | 56.0% | same as b2_self |

Head-to-head: b2_self vs b2_cur_vp 47.3% / 7.2% tie — about even.

**Self-play with pure win/loss reward rediscovered Big Money + Smithy and beats our
hand-coded version 57%.** It never used Villages; draw shaping early didn't change where it
ended up. Differences from the hand-coded bot (from `scripts/strategy.py`):
- Opens Silver/Smithy 84%, Smithy/nothing 16%; ends with 1.2 Smithies (BM bot: 1.7).
- At $8 with 7–8 Provinces left: Province only 65% (else Gold).
- Duchies earlier: at $5 from 6 Provinces left; at $6–7 from 4 left (over Gold).
- Estates at $2–4 with ≤ 2 Provinces left; buys nothing at $2 early.

Why the others failed: win/loss-only curriculum learns to beat *random* opponents with
strategies that don't transfer, then gets zero signal against BM. Per-turn draw rewards
create an engine habit that survives even after the reward fades.

## 2026-12-05 — Batch 3: longer self-play, pure self-play

| run | setup | win vs BM+Smithy | strategy |
|---|---|---|---|
| b3_self_long | self-play (10% BM envs), 600M steps / ~31 min | 54% (39M) → 57% (157M) → **59%** (471M+) | Smithy-BM, refined; never a Village |
| **b3_self_pure** | **100% self-play**, no BM games at all, 100M | **58.9%** (61% in a 1000-game run) | **Militia + Market Big Money** |

- Long training refines but doesn't change strategy: the 600M bot is dead even (50.5%) with
  the 100M bot from batch 2. No engines at any checkpoint.
- **Pure self-play found a different, stronger answer**: opens Militia/Silver (84%), buys
  Militia at $4 and Market at $5 early, Gold at $6–7, Duchy dancing from ~4 Provinces left.
  Final deck ≈ 4 Gold, 2.5 Silver, 2.4 Market, 2.4 Militia, 4 Provinces. Beats the
  Smithy-BM self-play bot 55% head-to-head.
- Interpretation: 10% of games vs a fixed BM bot was enough to pull training toward the
  counter-BM strategy (Smithy-BM). In pure self-play the opponent is itself, so the attack
  (Militia) becomes valuable.

Play against any of these: `python scripts/play.py results/b3_self_pure.pt`

## 2026-12-05 — Card-indexed network + Deck Top

Redesign: observations/actions are now laid out over every 2nd-edition base card (555 inputs,
34 actions), so each card keeps its weights across kingdoms. The First Game bots were copied
into the new layout exactly — same win rates to the decimal (e.g. b3_self_pure 58.9% / 3.3% tie).

Deck Top (Artisan, Bureaucrat, Council Room, Festival, Harbinger, Laboratory, Moneylender,
Sentry, Vassal, Village). Pure self-play, win/loss only, 60M steps (~7 min each). Measured
against BM + Council Room (greedy, 2000–4000 games):

| snapshot | dt_self (from scratch) | dt_self_warm (from the First Game bot) |
|---|---|---|
| 10M | 8.0% | **52.5%** |
| 20M | 35.1% | 57.0% |
| 31M | 52.9% | 58.2% |
| 41M | 56.8% | 59.1% |
| 52M | 55.5% | 60.3% |
| final (60M) | 57.2% | **61.0%** |

Head-to-head: warm beats scratch 51.0% – 43.9% (5.1% ties).

**Both found the same strategy — Bureaucrat + Council Room Big Money, not an engine:**
opens Bureaucrat/Silver (84%), one Council Room at $5, Gold at $6–7, Province at $8, Duchy
from ~5–6 Provinces left. Final deck ≈ 7 Silver, 2.5 Gold, 1 Bureaucrat, 1.3 Council Room.
Lab / Village / Festival / Sentry / Moneylender: essentially never bought.

- Transfer works: knowledge of Silver/Gold/Province/Duchy timing carried over from First Game
  and got the warm-started bot to 52% vs BM after 10M steps (scratch: 8%), and a better final bot.
- Open question: is BM genuinely best here, or is self-play stuck? An engine needs several
  coordinated buys before it pays off, which random exploration rarely stumbles into, and an
  early half-built engine loses to BM — so gradient descent pushes away from it.

## 2026-12-05 — Engine hunt on Deck Top (6 variations, 50M steps each, ~5 min)

All: pure self-play from scratch, win/loss reward only. Evaluated vs BM + Council Room
(greedy, 3000 games). "Max act" = most Actions played in a single turn (an engine chains many).

| run | change | vs BM+CR | act/turn | max act | notable buys |
|---|---|---|---|---|---|
| dt_self (baseline, 60M) | — | 57.1% | 0.36 | 1.0 | Bureaucrat 1, Council Room 1 |
| dt_ent | entropy 0.01 → 0.03 (explore more) | **59.7%** | 0.39 | ~1 | same + a sprinkle of everything |
| dt_lam | GAE λ 0.95 → 0.99 (longer credit) | 54.0% | 0.49 | 1.8 | **~1 Laboratory** added |
| dt_lam_ent | both | 59.5% | 0.45 | 1.5 | Lab 0.6, Harbinger 0.3 |
| dt_big | 256×3 network + λ 0.99 | 58.4% | 0.37 | ~1 | same as baseline |
| dt_explore | exploring starts: 50% of training games start with 3 random kingdom cards | 39.6% | 0.59 | 2.1 | **Festival 1.5 instead of Gold** |
| dt_draw_fade | draw reward fading out + λ 0.99 | 59.6% | 0.39 | ~1 | Lab 0.2 |

**No variation found an engine.** Every bot converged to Bureaucrat + Council Room Big Money
(~8 Silver, ~2.5 Gold, 1 Bureaucrat, 1 Council Room), with small twists:
- Longer credit assignment (λ 0.99) made it add a Laboratory — the first sign of a non-terminal
  draw card, but just one.
- Exploring starts made it *worse* (39.6%): it learned "Festival money" (Festivals as Gold
  substitutes) from games that began with random action cards, which doesn't hold up.
- Exploration, bigger network, and fading draw shaping all land within noise of the baseline.

## 2026-12-05 — Past-self pool, positive control, reference engine

**Past-self pool** (scripts/pool.py): half the envs put the learner against a frozen older
snapshot (pool of 12, new snapshot every ~5M steps, recent-weighted); the snapshot's moves are
excluded from training. **Engine Test kingdom** (custom positive control, no terminal draw):
Cellar, Festival, Harbinger, Laboratory, Market, Merchant, Moneylender, Remodel, Sentry, Village.

| run | kingdom | setup | vs Big Money | max act | buys |
|---|---|---|---|---|---|
| et_self | Engine Test | self-play | 64.2% (vs plain BM) | 1.9 | BM + 2 Labs |
| et_pool | Engine Test | + pool | 65.3% | 2.0 | BM + 2 Markets |
| dt_pool | Deck Top | + pool | 54.6% (vs BM+CR) | 1.0 | Bureaucrat/CR money |
| dt_pool_lam_ent | Deck Top | + pool + λ0.99 + ent 0.03 | 55.6% | 1.6 | same + ~1 Lab |

**Reference engine bot** (bots.h `bot_engine`, evaluation only — never trained against):
Village + terminal draw + Lab, Market/Festival payload, Moneylender trashing; 7 parameters
grid-searched against BM (scripts/tune_engine.sh). First version won 8%; after fixing a
Province-timing bug and tuning, best results:

| | First Game | Deck Top | Engine Test |
|---|---|---|---|
| engine bot vs BM | 28.7% | 38.0% | **64.4%** |
| best self-play bot vs engine bot | — | 66.1% (dt_self_warm) | **45.9–46.9%** |

- The tuned "engine" drifts toward money: best parameters buy Province at $8 always, Gold
  early, up to 5 Silver. In Engine Test it plays ~0.75 Actions/turn — Labs and Markets as
  better Silvers ("Lab/Market money"), not a chaining engine.
- **Positive control result:** in Engine Test, that hand-tuned Lab/Market money beats the
  self-play bots 53–54% head-to-head. Self-play found a slightly weaker member of the same
  family — not a different strategy class.
- Every strong strategy so far, learned or hand-written, is money plus a few good cards.
  I could not hand-build a chaining engine that beats Big Money on these boards.

## 2026-12-05 — 🎉 Self-play discovers an engine (Engine Test kingdom, long run)

Setup (`et_long`): pure self-play + past-self pool (50% of games vs older snapshots) +
GAE λ 0.99 (longer credit) + entropy 0.03, **200M steps (~22 min)**, win/loss reward only.
Nothing engine-specific in the reward or opponents.

| snapshot | vs plain BM | Actions/turn | max Actions in a turn | cards drawn/turn | deck (kingdom cards) |
|---|---|---|---|---|---|
| 26M | 69.0% | 0.79 | 2.6 | 0.9 | Lab 1.8, Moneylender 1 |
| 52M | 73.2% | 0.85 | 2.7 | 0.9 | Lab 1.6, Moneylender 0.9 |
| 78M | 83.2% | 1.22 | 3.5 | 1.2 | Remodel 2.1, Lab 1.8, Merchant 1 |
| **104M** | **88.9%** | **3.58** | **9.7** | **4.9** | **Lab 5, Merchant 2.5, Cellar 1.2, Remodel 1.1** |
| 131M | 88.7% | 4.66 | 12.9 | 6.1 | Lab 5.2, Merchant 4.2, Cellar 2.6, Market 1.7, Remodel 1.2 |
| final (200M) | 81.6% | 3.79 | 10.7 | 4.8 | Merchant 4.3, Lab 4.2, Cellar 1.6, Remodel 1.1, Market 0.9 |

**A phase transition between ~78M and ~104M steps:** from "Lab money" (≤ 1 Action/turn) to a
thinning cantrip engine (4–5 Actions/turn, 10–13 in its biggest turn, drawing ~5 extra cards
per turn). Head-to-head, the final bot beats: plain BM **90.3%**, the hand-tuned reference
engine **90.3%**, and the 50M-step pool bot (BM + Markets) **85.8%**.

What the engine does (from game logs + strategy table, 131M snapshot):
- Opens **Moneylender/Silver** (83%) or Remodel.
- **Thins:** Remodel turns Estates into Merchants/Moneylender and Coppers into Cellars;
  Moneylender trashes Coppers.
- **Builds:** Laboratory at $5–10 while 7–8 Provinces remain (even at $8–10!), Merchants at $3–4.
- **Greens in bursts:** Market's +Buy for Province + Duchy turns; VP 0 → 9 → 18 → 24 → 30 over
  four turns in a typical game. Duchy over Province with 3–4 Provinces left.

Deck Top with the same settings (`dt_long`, 200M): still Bureaucrat + Council Room money
(60% vs BM+CR, 53% vs the previous best), adding a little Sentry/Lab/Festival — no transition.

### Ablation: what caused it? (3 more 200M runs, Engine Test, 500 games vs BM per checkpoint)

| run | settings | engine appears | peak vs BM | final vs BM |
|---|---|---|---|---|
| `et_long` | pool + λ0.99 + ent 0.03, seed 0 | 78–104M | 88.9% (104M) | 81.6% |
| `et_long_s2` | same, **different seed** | 78–104M | 87.8% (131M) | **45.6%** |
| `et_long_nopool` | λ0.99 + ent 0.03, **no pool** | ~104–131M (gradual) | 84.2% (78M) | 69.0% |
| `et_plain_long` | **default settings**, plain self-play | ~183M | 87.8% (final) | 87.8% |

`et_long_s2` checkpoints, for the shape of it:

| snapshot | vs BM | Actions/turn | max Actions in a turn | deck (kingdom cards) |
|---|---|---|---|---|
| 78M | 80.6% | 1.02 | 3.1 | Lab 1.8, Remodel 1.5 |
| 104M | 84.8% | 4.83 | 14.2 | Merchant 5.5, Market 4.3, Lab 4.2, Cellar 1.6 |
| 131M | 87.8% | 3.97 | 12.4 | Merchant 4.7, Lab 3.9, Market 2.8, Cellar 1.8 |
| 157M | 59.2% | 5.71 | 18.9 | Market 6.8, Merchant 5.8, Lab 5.1, Cellar 2.4 |
| final | 45.6% | 5.55 | 18.8 | Market 6.6, Merchant 5.7, Lab 5.2, Cellar 2.7 |

**The engine replicates, and it needs no special settings, just time.** Every run found the
same Lab/Merchant/Cellar/Remodel (+Market) engine. Plain self-play with default settings got
there too, about 80M steps later (its last checkpoint is still climbing). The pool and
λ/entropy *speed it up*; they don't *cause* it.

**Self-play is non-transitive.** After the engine appears, `et_long_s2` keeps optimizing for
its own engine mirror:
- Its final bot beats its own 131M snapshot **60%**, beats `et_long` **54.5%**, and beats the
  reference engine **91.8%**.
- But it beats plain Big Money only **~46–50%**, down from 88%.
- Its decks get bigger (18.8 Actions in its biggest turn, 6–7 Markets) and it greens later.
  Against another engine that's right; against BM, BM takes 4.5 Provinces first.

This is rock-paper-scissors drift. The past-self pool doesn't stop it, because by 157M every
snapshot in the pool is an engine too. Fixing it would mean keeping old, money-playing
opponents in the mix (e.g. anchor BM games or a fixed league). That's the next lever.

Other head-to-heads (1000 games):

| matchup | win rate |
|---|---|
| `et_long_nopool` vs `et_long` | 43.0% |
| `et_plain_long` vs `et_long` | 13.4% |
| `et_long_nopool` vs reference engine | 78.3% |
| `et_plain_long` vs reference engine | 76.6% |

`et_plain_long`'s engine is still young: it wins 87.8% vs BM but only 13.4% vs the mature engine.

## 2026-12-05 — The other recommended kingdoms (self-play + pool + λ0.99 + ent 0.03, 50M steps)

⚠️ These kingdoms use the 7 newest cards and kingdom lists written from memory — pending
Kamdyn's rules check. Measured vs Big Money (with Smithy where the kingdom has it, otherwise
plain BM — a weak yardstick, so the *strategy* is the interesting part).

| kingdom | vs BM | what self-play found |
|---|---|---|
| Size Distortion | 94.4% (plain BM) | **Gardens rush**: ~7.6 Gardens, Bureaucrat 2, Festival 1.6, Bandit/Workshop; ~62 VP |
| Sleight of Hand | 61.0% (BM+Smithy) | **Gardens + Festival + Militia**: ~7.6 Gardens, 4.5 Festivals (+Buy), 3 Militias |
| Improvements | 93.2% (plain BM) | **Witch Big Money**: 2–3 Witches + 1–2 Moats for defense |
| Silver & Gold | 86.8% (plain BM) | Lab/Harbinger money with Bureaucrat, Merchant, Bandit |

Self-play rediscovered well-known strategies from scratch: Smithy-BM, Militia/Market money,
Witch-BM (with Moat as a counter), Gardens rushes — and, given enough training, a thinning
cantrip engine in the Engine Test kingdom.

## 2026-12-05 — One generalist network for all 7 kingdoms

`gen_all`: a random kingdom each game, pool + λ0.99 + ent 0.03, 200M steps total (~29M per
kingdom), 12.5 min. Compared with each kingdom's specialist (300 games each, vs BM):

| kingdom | generalist | specialist | generalist's strategy |
|---|---|---|---|
| First Game | 57.7% | 59.3% (b3_self_pure) | Militia + Market money (same as specialist) |
| Deck Top | 54.0% | 60.3% (dt_long) | Bureaucrat + Lab + Sentry money |
| Engine Test | 78.0% | 85.0% (et_long) | Lab/Sentry/Moneylender money — **no engine yet** |
| Size Distortion | 98.3% | 94.7% | Gardens + Festival + Bureaucrat |
| Sleight of Hand | 61.7% | 61.0% | Gardens + Militia + Festival |
| Improvements | 94.0% | 93.3% | Witch + Market + Moat |
| Silver & Gold | 84.7% | 87.3% | Lab/Bureaucrat/Merchant/Bandit money |

The card-indexed network works as intended: one set of weights picks the right
kingdom-specific plan (Witch-BM, Gardens, Militia/Market, …) and is within a few points of
the specialists despite ~1/7 of the training per kingdom.

## 2026-12-06 — Fixing the drift: Big Money "anchor" games during self-play

Same recipe as `et_long` (pool + λ0.99 + ent 0.03, 200M steps), but 20% of envs play the
Big Money bot instead of self-play (`--env.selfplay-bm-frac 0.2`). Three seeds, ~38 min.

| run | engine appears | final vs BM | final vs ref. engine | Actions/turn | biggest turn | deck (kingdom) |
|---|---|---|---|---|---|---|
| `et_anchor_s0` | ~78M | 98.8% | 94.7% | 6.3 | 19.3 | Merchant 9.2, Lab 4.8, Market 3.4, Cellar, Sentry |
| `et_anchor_s7` | ~78M | 99.2% | 92.2% | 3.4 | 8.7 | Merchant 3.5, Lab 2.6, Remodel 1.1, Sentry, Cellar |
| `et_anchor_s11` | ~78M | 99.6% | 96.7% | 4.6 | 13.5 | Merchant 5.0, Lab 4.5, Market 1.6, Remodel, Cellar |

**Anchors fix the drift and don't stop the engine.** All three seeds built an engine, earlier
than without anchors (by 78M, vs 78–104M), and none lost ground vs BM.

Head-to-head (1000 games):

| | vs `et_long` | vs `et_long_s2` (drifted) | vs anchor s0 | vs anchor s11 |
|---|---|---|---|---|
| anchor s7 | **59.3%** | **54.9%** | **79.9%** | **68.3%** |
| anchor s11 | 52.4% | 51.7% | 61.4% | — |
| anchor s0 | 35.9% | 41.0% | — | — |

The best bot (`et_anchor_s7`) runs the *leanest* engine: ~3 Actions/turn, almost no Markets,
first Province on turn ~10. Bigger engines (s0, the drifted s2) lose to it.

### When do engines start greening vs BM? (`scripts/timing.py`, 500 games vs BM)

| bot | vs BM | bot's 1st Province | BM's 1st Province | +Buy cards at 1st Province | bot Provinces/game | Provinces bought in 2–3-Province turns | game length |
|---|---|---|---|---|---|---|---|
| `et_long_s2` 131M | 86.0% | turn 12.2 | turn 8.8 | 2.5 | 4.8 | 47% | 17.4 |
| `et_long_s2` final (drifted) | 49.8% | **turn 14.3** | turn 8.7 | 6.6 | **3.3** | 52% | **20.3** |
| `et_anchor_s0` | 98.8% | turn 12.9 | turn 8.7 | 3.3 | 4.8 | 47% | 16.2 |
| `et_anchor_s7` | 97.4% | **turn 10.4** | turn 8.8 | 0.3 | **5.8** | 49% | 14.4 |

- Every engine starts Provinces 2–5 turns after BM. It catches up through **double-Province
  turns** (about half its Provinces), funded by Markets or by **Merchant + Silver** (each
  Merchant gives +$1 on the first Silver; anchor s0 runs 9 Merchants with 2–3 Silvers).
- The drifted bot does buy +Buy (6.6 Markets) and can close. It just **starts 2 turns later**,
  buys **Duchies instead of Provinces** (2.4 Duchies, 3.3 Provinces), and the game drags to
  turn 20. By then BM has 4.5 Provinces and ~38 VP.
- Strategy takeaway for this kingdom: build a lean Lab/Merchant engine, thin with Remodel or
  Moneylender, and start Provinces around turn 10. A bigger engine loses to a faster one.

## 2026-12-06 — Deck Top with BM anchors (3 seeds, 200M steps each)

Same anchored recipe on Deck Top (anchor = BM + Council Room). All three seeds converge to
the same **Bureaucrat + Council Room money** (~1 Council Room, ~1 Bureaucrat, a Lab or Vassal),
57–60% vs BM+Council Room, ≤ 0.45 Actions/turn at every checkpoint. No engine.

That's now 10+ Deck Top runs across every setup we have (pool, λ, entropy, bigger network,
200M steps, anchors), all agreeing. The hand-coded reference engine also loses to BM+CR
there (38%). Likely conclusion: with no strong trasher (only Sentry/Moneylender) and with
Council Room/Bureaucrat money this good, Deck Top is a money board. In Engine Test the same
training finds an engine every time.

## 2026-12-06 — Generalist with anchors, 600M steps (~85M per kingdom)

`gen_anchor`: random kingdom per game, pool + 20% BM anchors + λ0.99 + ent 0.03, 600M steps,
62 min. Final bot (500 games per kingdom, vs BM):

| kingdom | generalist (anchors, 600M) | earlier generalist (200M) | specialist | strategy |
|---|---|---|---|---|
| First Game | **63.4%** | 57.7% | 59.3% | Market + Militia money |
| Deck Top | 57.6% | 54.0% | 60.3% | Bureaucrat + Council Room money |
| Engine Test | 69.7% | 78.0% | **98–99% (anchored engine)** | Lab + Moneylender money, **no engine** |
| Size Distortion | 98.8% | 98.3% | 94.7% | Gardens + Bureaucrat + Chapel + Witch |
| Sleight of Hand | **77.6%** | 61.7% | 61.0% | Gardens + Festival + Militia |
| Improvements | 96.2% | 94.0% | 93.3% | Witch money |
| Silver & Gold | 82.2% | 84.7% | 87.3% | Lab + Bandit money |

**No engine in Engine Test.** Its 23 checkpoints stay at ≤ 0.8 Actions/turn the whole run.
Specialists with the same settings found the engine by 78M steps in 3 of 3 seeds. The
generalist got ~85M Engine Test steps, spread over 600M steps of mostly money boards.
On money boards it matches or beats the specialists.

Hypothesis: the shared network's money habits, reinforced on 6 money boards, keep pulling the
Engine Test policy back. Test: fine-tune it on Engine Test alone (next).

### Fine-tuning the generalist on Engine Test (2 seeds, 150M steps, same anchored recipe)

| run | engine appears | final vs BM | Actions/turn | biggest turn | vs best engine bot (`et_anchor_s7`) |
|---|---|---|---|---|---|
| `gen_ft_s0` | ~78M | 93.6% | 3.4 | 9.2 | 20.5% |
| `gen_ft_s7` | partial (Merchant 1.9) | 85.4% | 1.5 | 4.6 | 9.3% |

Starting from the generalist **didn't help**:
- One seed found the engine at the same time as from-scratch runs (~78M steps).
- The other only got halfway in 150M steps.
- Neither caught up with the from-scratch engine bots head-to-head.

So the generalist's knowledge from the other boards gives no head start toward the engine,
and may slow it slightly (1 of 2 seeds vs 3 of 3). The generalist mostly just needs much more
Engine Test practice than it got.

## 2026-12-06 — First Game with BM anchors (3 seeds, 200M steps each)

All three seeds converge on **Market + Militia money** (~2 Markets, ~1.6 Militias, a Remodel,
Cellar or Moat), 61–66% vs BM+Smithy, ≤ 0.8 Actions/turn throughout. Early on (26M) they play
Smithy-BM and then switch to Market/Militia, same as the earlier pure self-play run.
No Village/Smithy engine.

## Summary so far: where does self-play find engines?

| kingdom | trashing available | what anchored self-play finds | engine? |
|---|---|---|---|
| First Game | Remodel only | Market + Militia money | no (3/3 seeds) |
| Deck Top | Sentry, Moneylender | Bureaucrat + Council Room money | no (3/3 seeds, 10+ runs total) |
| Engine Test | Moneylender, Remodel, Sentry (+Cellar) | lean Lab/Merchant engine, 97–99% vs BM | **yes (3/3 seeds, + 3/3 earlier runs)** |
| Size Distortion / Sleight of Hand | — | Gardens rushes | n/a |
| Improvements | — | Witch money | n/a |
| Silver & Gold | — | Lab/Bandit money | no |

On kingdoms where our hand-coded engine bot loses to BM (First Game, Deck Top), self-play
plays money. On the kingdom where an engine is clearly better (Engine Test), self-play finds
one every time, given ~80–100M steps.

## 2026-12-07 — Outside yardstick: bots from Dominiate

Until now every opponent was a bot we wrote. To check against someone else's, I ported three
strategies from [Dominiate](https://github.com/rspeer/dominiate) (Rob Speer's open-source
simulator; `strategies/*.coffee` at commit edc75b4) into `bots.h`, line by line:
**BigMoney** (WanderingWinder's tuned Big Money, no Action cards), **BigSmithy** and
**DoubleMilitia**. The port also copies Dominiate's buy rules (first affordable card on the list,
else nothing), its refusal to make a game-ending buy that loses, and its Militia discards.
Rules tests cover each list (`test_dominiate_bots`, 260/260 pass). Opponents `dm_bm`,
`dm_smithy`, `dm_militia` in `sim`, `watch.py`, `timing.py`.

Caveat: the port hasn't been run side by side with Dominiate itself (that needs node and an old
npm package; skipped). `scripts/dominiate_check.coffee` does that comparison if anyone wants it.
The bots' buy lists and rules are short and unit-tested, but our *game engine* is not Dominiate's.

Ported bots against each other (C sim, First Game, 20,000 games):

| matchup | P0 wins | P1 wins | ties |
|---|---|---|---|
| DM BigSmithy vs DM BigMoney | 67.1% | 26.6% | 6.3% |
| DM DoubleMilitia vs DM BigMoney | 70.2% | 23.8% | 6.1% |
| DM BigSmithy vs DM DoubleMilitia | 55.7% | 37.1% | 7.2% |
| our BM+Smithy vs DM BigMoney | 69.5% | 26.9% | 3.6% |

Trained bots vs Dominiate's bots, **First Game** (greedy, 2000 games each, ±2.2 points at 95%):

| bot | strategy | vs our BM+Smithy | vs DM BigSmithy | vs DM DoubleMilitia | vs DM BigMoney |
|---|---|---|---|---|---|
| `fg_anchor_s0` | Market/Militia money | 62.6% | 60.7% | 78.0% | 87.0% |
| `fg_anchor_s7` | Market/Militia money | **63.5%** | **63.6%** | 78.2% | **88.0%** |
| `fg_anchor_s11` | Market/Militia money | 60.8% | 60.5% | 77.6% | 86.1% |
| `b3_self_pure` | Militia/Market money | 58.9% | 58.2% | **78.8%** | 86.2% |
| `b2_self` | Smithy-BM | 57.0% | 56.4% | 60.9% | 75.2% |
| `gen_anchor` | generalist | 61.5% | 60.2% | 75.0% | 85.4% |

- **Our yardstick was fair.** Every bot scores within ~1–2 points against our BM+Smithy and
  against Dominiate's BigSmithy. Our hand-coded opponent wasn't a strawman.
- The anchored First Game bots beat the strongest Dominiate bot for this board (BigSmithy)
  **~61–64%**, DoubleMilitia ~78%, tuned Big Money ~87%.
- The Smithy-BM bot (`b2_self`) gains little over DoubleMilitia (61%), while Militia/Market
  bots beat it 78%. Militia plus +Buy is what separates them.

Other boards. Dominiate has no bot for Lab/Market or Council Room boards, so only BigMoney applies:

| bot | kingdom | vs DM BigMoney |
|---|---|---|
| `et_anchor_s0` / `s7` / `s11` | Engine Test | 98.7% / 97.4% / 98.6% |
| `et_long` | Engine Test | 82.5% |
| `et_long_s2` (drifted) | Engine Test | 48.2% |
| `gen_anchor` (no engine) | Engine Test | 72.1% |
| `dt_anchor_s0` / `s7` / `s11` | Deck Top | 78.0% / 79.1% / 77.1% |
| `gen_anchor` | Deck Top | 79.3% |

Engine Test is still measured only against money. The strongest evidence for the engine there
remains the head-to-heads against other engines (hand-tuned and drifted).

## 2026-12-07 — Province timing across every engine run (`scripts/timing.py`, 1000 games)

Engine Test, against plain Big Money. Last two rows: money bots on other boards, against
BM + their kingdom's draw card. "Gap" = bot's first Province turn minus BM's.

| bot | type | vs BM | bot 1st Province | BM 1st Province | gap | bot Provinces/game | Provinces bought in 2–3-Province turns | game length |
|---|---|---|---|---|---|---|---|---|
| `et_pool` | BM + Markets | 64.3% | 9.2 | 8.7 | +0.5 | 4.31 | 0% | 20.3 |
| `gen_anchor` | Lab money | 74.0% | 9.1 | 8.8 | +0.3 | 4.64 | 0% | 19.3 |
| `et_long_nopool` | young engine | 69.4% | 9.9 | 8.7 | +1.2 | 4.76 | 12% | 17.4 |
| `et_plain_long` | engine (default settings) | 86.7% | 11.5 | 8.7 | +2.8 | 4.89 | 25% | 16.7 |
| `et_long` | engine | 85.4% | 11.5 | 8.7 | +2.8 | 4.87 | 30% | 16.9 |
| `et_long` 131M | engine | 88.7% | 12.1 | 8.7 | +3.4 | 4.64 | 34% | 17.5 |
| `et_long_s2` 131M | engine | 85.3% | 12.2 | 8.7 | +3.5 | 4.82 | 48% | 17.3 |
| `et_long_s2` final | **drifted** engine | 49.2% | **14.3** | 8.7 | **+5.6** | **3.35** | 50% | **20.3** |
| `gen_ft_s0` | engine (from generalist) | 91.5% | 10.4 | 8.7 | +1.7 | 5.40 | 36% | 15.2 |
| `et_anchor_s0` | anchored engine | 99.1% | 12.9 | 8.7 | +4.2 | 4.76 | 48% | 16.1 |
| `et_anchor_s11` | anchored engine | 99.2% | 12.5 | 8.7 | +3.8 | 5.22 | **64%** | 15.4 |
| `et_anchor_s7` | anchored engine | 97.9% | 10.4 | 8.8 | +1.6 | **5.76** | 49% | **14.3** |
| `fg_anchor_s7` | First Game money | 64.4% | 9.4 | 8.0 | +1.4 | 4.13 | 0% | 22.0 |
| `dt_anchor_s7` | Deck Top money | 64.4% | 8.1 | 7.2 | +0.9 | 4.09 | 1% | 17.7 |

- **Money bots and engines split cleanly.** Money bots buy their first Province within about
  a turn of BM and almost never buy two in one turn. Every engine starts 1.6–5.6 turns later
  and buys 25–64% of its Provinces in double (or triple) Province turns.
- **Engines win by ending the game faster, not by starting first.** Anchored engines finish
  in 14–16 turns, vs 18–22 for the money bots, despite starting Provinces 2–4 turns after BM.
- **Starting too late is what drift looks like.** The drifted bot starts 5.6 turns after BM and
  buys only 3.35 Provinces. By then BM has most of them.
- The best engine head-to-head (`et_anchor_s7`) starts earliest among the strong engines
  (turn 10.4) and gets the most Provinces per game (5.76).

## 2026-12-07 — Deck Top, 1B steps × 3 seeds (anchored): still money

Same anchored recipe as the 200M runs (`scripts/run_anchor.sh`, anchor = BM + Council Room),
seeds 1/2/3, 1B steps each (~3 h with all three in parallel). Runs `dt1b_anchor_s{1,2,3}`.

- **Training stats are flat from 200M to 1B**: 0.41–0.47 Actions/turn, ~50% vs the pool,
  50–57% vs the anchor, on every seed.
- **Every scored checkpoint is money** (greedy, 1000 games vs BM + Council Room; 33–34 of 39
  checkpoints per seed scored before the scoring was stopped, through 865–891M):

  | seed | win vs BM+CR | Actions/turn | most Actions in a turn |
  |---|---|---|---|
  | s1 | 54.9–61.9% | 0.35–0.45 | 1.1–1.5 |
  | s2 | 53.8–60.9% | 0.34–0.47 | 1.0–1.5 |
  | s3 | 51.4–62.0% | 0.35–0.48 | 1.0–1.8 |

- **Final decks** (500 games vs BM + Council Room, seed 99): 65.2–65.6% wins.

  | engine role | Deck Top bots (1B, 3 seeds) | Engine Test engine `et_anchor_s7` (its own board) |
  |---|---|---|
  | trash | **none**: Moneylender 0.0, Sentry 0–0.1; Coppers 7.5–7.9, Estates 4.3–4.6 | Remodel 1.1, Sentry 0.7; **Coppers 1.4, Estates 0.3** |
  | draw | Council Room 1.1–1.3, Lab 0.3–0.5 | Lab 2.7, Sentry 0.7, Cellar 0.8 |
  | villages | Village 0–0.2, Festival 0.1–0.2 | **none** (Merchant 3.4 instead) |
  | +Buy | only via Council Room | Market 0.2 |
  | win | 65% vs BM + Council Room | 98.6% vs BM |

**Five times longer changed nothing.** The clearest gap: the Deck Top bots never trash.
Our only engine (Engine Test) is "thin hard, then stack non-terminal draw" — no villages and
almost no +Buy — and its first step, thinning, never happens on Deck Top.

Side check: `et_anchor_s7` played on Deck Top (no retraining) wins **4.0%** vs BM + Council
Room. It does thin there (Sentry 2.1, Moneylender 1.5, Coppers 1.9) but buys 5.9 Vassals
and no Council Room/Bureaucrat. Out-of-distribution play; says little about whether a Deck
Top engine exists.

Kamdyn's note on this: Engine Test isn't a well-designed engine board (Cellar and Merchant
are engine cards "only if needed"). Next: a kingdom Kamdyn designed with obviously strong
engine cards — "Kamdyn's Engine".

## 2026-12-07 — Kamdyn's Engine (kingdom 7), anchored, 3 seeds × 200M steps

Kamdyn designed this board to have obviously strong engine cards: **Throne Room, Village,
Cellar, Smithy, Council Room, Laboratory, Festival, Market, Chapel, Sentry.** Their plan:
open Chapel/Silver, Chapel away Estates and Coppers, Labs, pair Village/Festival with
Smithy/Council Room, Throne Room and Market, then double-Province once the deck draws itself.
Cellar and Sentry only if needed.

**Engine criteria (Kamdyn's, fixed before any run):** minimum = it draws its whole deck,
and after that tries to buy double Provinces / other points. Nice to have = all four
components (trash, draw, villages, +Buy). Win rate is reported separately.
Measured with `scripts/engine_check.py` (greedy, batched) from new simulator counters: a
**full-deck turn** = when the Buy phase starts, every card the player owns is in hand or play
(nothing in the draw pile; nothing in the discard pile except cards discarded this turn;
decks of ≤ 5 cards don't count).

Setup: same anchored recipe as Engine Test/Deck Top (`scripts/run_anchor.sh`, KINGDOM=7):
pool of past selves, 20% games vs BM + Smithy (anchor), entropy 0.03, λ 0.99, MLP 2×128,
win/loss reward only. ~36 min for all three in parallel.

**Result: no engine. All three seeds play Smithy/Council Room Big Money.**

| seed | vs BM+Smithy | vs BM+Council Room | vs Dominiate BigSmithy | vs Claude's engine bot | Actions/turn | full-deck turns |
|---|---|---|---|---|---|---|
| s0 | 62.4% | 62.7% | 61.2% | 71.0% | 0.40 | 0 in 4000 games |
| s7 | 63.0% | 63.3% | 61.4% | 68.3% | 0.38 | 0 |
| s11 | 63.0% | 63.8% | 61.9% | 70.1% | 0.41 | 0 |

(4000 games each, final checkpoints.) Every other checkpoint from 26M to 183M: 57–64% vs
BM+Smithy, 0.31–0.46 Actions/turn, no full-deck turns.

Final deck (s0 vs BM+Smithy): Smithy 1.2, Council Room 0.7, Market 0.4, Copper 7.6, Silver 3.7,
Gold 3.7, Estate 4.5. **Chapel 0.0–0.2 per game across seeds**: it never thins.

**Claude's hand-coded version of Kamdyn's plan (`bot_kengine`, evaluation only) is weak:**
best of ~700 grid settings wins ~37–39% vs BM+Smithy (36% vs BM+Council Room). It does draw
its whole deck (61% of games, first around turn 8) but makes too little money to
double-Province (0.1% of turns). So it validates the counters, not the plan; a strong engine
bot is beyond what Claude managed to hand-code (same as on Deck Top and First Game).

### Variations (1 seed each, 200M steps, kingdom 7) — `scripts/run_kamdyn_variants.sh`

Each changes one thing from the anchored recipe above. ~65 min for all four in parallel.

| run | change | vs BM+Smithy | vs BM+Council Room | vs DM BigSmithy | vs engine bot | Actions/turn | full-deck turns |
|---|---|---|---|---|---|---|---|
| ke_noanchor_s0 | no BM anchor games (pure past-self pool) | 62.5% | 63.4% | 62.2% | 68.1% | 0.40 | 0 in 4000 games |
| ke_ent06_s0 | entropy 0.06 (double) | 57.1% | 57.5% | 56.0% | 58.8% | 0.34 | 0 |
| ke_lam095_s0 | GAE λ 0.95 | 62.9% | 63.6% | 61.9% | 72.3% | 0.41 | 0 |
| ke_big_s0 | MLP 3×256 (≈ 4× params) | 63.1% | 63.0% | 61.9% | 69.2% | 0.40 | 0 |

(4000 games each, final checkpoints, greedy.) Every checkpoint of every variant (26M, 52M, …,
183M, final; 1000 games vs BM+Smithy) has **zero full-deck turns**, max Actions in one turn
≤ 1.5 on average, verdict "no". Same deck as the main runs: Smithy ~1.1, Council Room ~0.7,
Market ~0.5, Copper ~7.6, Silver ~3.7, Gold ~3.6; Chapel 0.0–0.1.

**Why: the network never tries Chapel.** Average action probabilities when buying on turns
1–4 (`opening.py`, 1000 games vs BM+Smithy, the network's own sampling distribution, not greedy):

| run | Chapel at $2 | what it does at $2 | opening (4/3 / 5/2) |
|---|---|---|---|
| ke_anchor_s0 | ≤ 0.003 | pass 0.84–0.91, Copper 0.08–0.17 | Silver/Smithy / nothing+Council Room |
| ke_noanchor_s0 | ≤ 0.001 | pass 0.87–0.94 | same |
| ke_lam095_s0 | 0.000 | pass 0.91–0.98 | same |
| ke_big_s0 | ≤ 0.002 | pass 0.81–0.88 | same |
| ke_ent06_s0 | 0.02–0.03 | pass 0.55–0.61, Copper 0.33–0.35 | Silver/Smithy / nothing+Smithy or Council Room |

At $3–$5 Chapel is ≤ 0.004 everywhere. So in training the bot buys a Chapel in well under 1
opening in 100 (and even then it has to *play* it well and follow up with the right cards
before thinning pays off). With win/loss reward only, nothing pulls it toward that. Doubling
entropy made it a bit more likely to try Chapel but mostly made it play worse (57% vs 63%).

## 2026-12-08 — Kamdyn's Engine, 1B steps × 3 seeds (anchored): two seeds learn to thin and draw their deck

Same anchored recipe, `KINGDOM=7 PREFIX=ke1b STEPS=1000000000 SEEDS="1 2 3" scripts/run_anchor.sh`
(~174 min for all three in parallel). Note the learning rate is cosine-annealed to 0 over the
run's total steps (PufferLib default), so a 1B run still has ~90% of its peak LR at 200M, where a
200M run has 0. The 200M runs and 1B runs also use different seeds (0/7/11 vs 1/2/3).

**Final networks** (4000 games each, greedy):

| seed | vs BM+Smithy | vs BM+Council Room | vs DM BigSmithy | vs engine bot | Actions/turn | max in a turn | games with a full-deck turn | 2+ VP buys / turn after full | 2+ Provinces / turn after full | verdict (pre-set thresholds) |
|---|---|---|---|---|---|---|---|---|---|---|
| s1 | 67.1% | 66.6% | 65.2% | 75.0% | 0.67 | 2.1 | 10.2% | 10.1% | 1.2% | no, 2/4 parts |
| s2 | **71.9%** | **72.5%** | **70.5%** | **78.9%** | **1.26** | 3.9 | **38.7%** | **23.5%** | **7.0%** | no (draws deck in < 50% of games), 4/4 parts |
| s3 | 70.1% | 71.9% | 69.5% | 77.0% | 1.26 | 3.8 | 34.1% | 21.4% | 5.5% | no (same), 4/4 parts |

Final decks vs BM+Smithy, s2: Chapel 0.4, Sentry 0.6, Village 0.4, Festival 0.7, Smithy 1.1,
Council Room 0.3, Laboratory 1.0, Market 0.6, Throne Room 0.1, Cellar 0.2, Copper 5.4, Silver 3.2,
Gold 3.3, Estate 3.3, Duchy 2.6, Province 4.3. s3 is similar without Chapel (Sentry 0.6, Lab 1.1,
Market 0.7). s1: Smithy 1.2, Market 1.0, Sentry 0.5, Copper 6.2 — money with a Sentry.

`engine_check.py`'s thresholds (written before any run: full-deck turn in ≥ 50% of games and
≥ 2 per game, plus 2+VP in ≥ 10% or 2+Provinces in ≥ 5% of turns after) are **not met overall**:
the draw side falls short (34–39% of games, 1.1–1.3 per game). The greening side is met.

**It depends on the opening hand.** Per-opening breakdown (3000 games vs BM+Smithy, greedy):

| seed | opening | share | win | games with a full-deck turn | games with a 2+ Province turn |
|---|---|---|---|---|---|
| s2 | 4/3: Silver/Smithy | 84% | 70.5% | 27.2% | 16.7% |
| s2 | **5/2: Chapel/Sentry** | 16% | **87.2%** | **98.2%** | **60.8%** |
| s3 | 4/3: Silver/Smithy | 84% | 67.6% | 24.1% | 11.2% |
| s3 | 5/2: nothing/Sentry | 16% | 75.6% | 91.1% | 39.6% |
| s1 | 4/3: Silver/Smithy | 84% | 66.6% | 3.7% | 0.9% |
| s1 | 5/2: nothing/Sentry | 16% | 69.1% | 40.7% | 4.1% |

On a 5/2 opening s2 plays Kamdyn's plan almost exactly. Example (`results/ke1b_s2_games.txt`,
seed 0 vs BM+Smithy): Chapel turn 1, Sentry turn 2; turn 3 Chapel trashes 3 Coppers + Estate;
Sentry trashes Coppers, both other Estates and finally the Chapel; Silver/Gold, then Market ×2,
Lab ×4; from turn 11 it draws its whole deck every turn (Lab → Sentry → Market → Lab → Lab → Lab
→ Market, $15–18) and buys Province + Gold, then Duchy + Duchy + Province, then Province +
Province to end it. It was behind 0–21 in VP and won 30–28. On 4/3 it plays Smithy Big Money
and only sometimes builds into an engine later.

**When it learned it** (turn-1/2 buy probabilities, `opening` trace per checkpoint, 600 games):

- All three 1B seeds open **Sentry on $5** from ~52M steps (P ≈ 0.97–1.0). All seven 200M runs on
  this board (s0/s7/s11 and the four seed-0 variations) open Council Room there instead.
- s2: P(Chapel | $2 on turn 1–2) is 0.00–0.09 until 419M, **jumps to 0.88 at 445M** and stays
  ≥ 0.84 (0.98 at the end). s1, s3: ~0 throughout.
- s2 and s3's Actions/turn and full-deck turns rise together at **~760–840M** (greedy, vs BM+Smithy):
  s2 0.73 → 1.20 Actions/turn and 18% → 32% of games with a full-deck turn between 734M and 838M;
  s3 0.69 → 1.07 and 11% → 26% between 734M and 838M. Win rate vs BM+Smithy: s2 69.6% → 71.7%
  (73.7% at 891M), s3 67.3% → 69.1% (71.3% at 891M).
  By then the LR is ~10% of peak.
- s1 also improves (63% → 69% vs BM+Smithy) but stays a Smithy/Sentry money deck.

Greedy sweeps: `results/ke1b_sweep_s{1,2,3}.txt`; finals: `results/ke1b_final_s{1,2,3}.txt`.

### Seed or schedule? Seeds 1/2/3 again at 200M steps

To separate "different seeds" from "longer LR schedule", the same three seeds ran at 200M
(`PREFIX=ke200`, ~36 min). Finals (4000 games, greedy):

| run | vs BM+Smithy | vs BM+Council Room | vs DM BigSmithy | vs engine bot | Actions/turn | games with a full-deck turn | 2+VP after full | opens on $5 | P(Chapel \| $2) |
|---|---|---|---|---|---|---|---|---|---|
| ke200_s1 | 62.3% | 63.2% | 61.2% | 72.9% | 0.39 | 0% | — | Council Room | 0.001 |
| ke200_s2 | 63.5% | 63.3% | 62.0% | 68.5% | 0.39 | 0% | — | Council Room | 0.000 |
| ke200_s3 | 68.7% | 69.7% | 66.5% | 76.7% | 0.79 | 18.4% (turn 6.4, deck 7.3) | 15.8% (2+Prov 1.0%) | **Sentry** | **0.785** |

So the seed doesn't fix the outcome: seeds 1 and 2 opened Sentry in the 1B runs but Council
Room in the 200M runs (the LR schedules differ from step 1, so the runs diverge early). ke200_s3
learned Sentry by 52M and Chapel-on-$2 between 131M (0.07) and 157M (0.58), then thins hard (deck
of ~7 cards on its first full-deck turn) but doesn't get to the Lab/Market/double-Province stage
before its LR reaches 0.

**Pattern across all 13 runs on this board:** the $5 opening is settled by 26–52M steps.

| opens on $5 | runs | learned Chapel on $2 | drew its deck in ≥ 18% of games |
|---|---|---|---|
| Council Room | 9 (ke s0/s7/s11, 4 variations, ke200 s1/s2) | 0 | 0 |
| Sentry | 4 (ke1b s1/s2/s3, ke200 s3) | 2 (ke1b s2 at ~445M, ke200 s3 at ~150M) | 3 (ke1b s2/s3, ke200 s3) |

Claude's reading (not tested further): Sentry is the bot's way into thinning. A $5 Sentry gets
bought for its own sake early on, and once the bot is trashing with Sentry, thinner decks get
rewarded and Chapel starts to pay. Runs that commit to Council Room never see a thin deck and
never try Chapel.

### Three more 1B seeds (4/5/6): 4 of 6 seeds now draw their deck

`KINGDOM=7 PREFIX=ke1b STEPS=1000000000 SEEDS="4 5 6"`, ~174 min. Finals (4000 games, greedy):

| seed | vs BM+Smithy | vs BM+Council Room | vs DM BigSmithy | vs engine bot | Actions/turn | games with a full-deck turn | 2+VP after full | 2+Prov after full | opens on $5 | P(Chapel \| $2) |
|---|---|---|---|---|---|---|---|---|---|---|
| s4 | 69.7% | 70.9% | 69.3% | 77.1% | 1.13 | 29.6% | 25.5% | 8.9% | Sentry | 0.04 |
| s5 | 69.0% | 70.2% | 68.5% | 78.6% | 0.88 | 22.0% | 17.3% | 2.3% | Sentry | 0.99 (from ~314–419M) |
| s6 | 63.0% | 64.3% | 62.6% | 67.6% | 0.39 | 0% | — | — | Council Room | 0.000 |

By opening (3000 games vs BM+Smithy):

| seed | 4/3 opening: win / full-deck / 2+Prov turn | 5/2 opening | 5/2: win / full-deck / 2+Prov turn |
|---|---|---|---|
| s4 | 69.2% / 18.9% / 13.8% | nothing/Sentry | 75.6% / 91.9% / 55.3% |
| s5 | 66.8% / 8.5% / 2.3% | Chapel/Sentry | 80.3% / 93.7% / 24.0% |
| s6 | 64.2% / 0% / 1.1% | nothing/Council Room | 61.0% / 0% / 2.2% |

s4 switches in the same window as s2 and s3 (greedy vs BM+Smithy: 13% → 31% of games with a
full-deck turn and 0.72 → 1.22 Actions/turn between 734M and 891M). s5 rises gradually (7% → 23%
over the run). Sweeps: `results/ke1b_sweep_s{4,5}.txt`.

**Head to head vs the money seed (s6), 4000 games:** s2 59.8%, s3 58.5%, s4 57.2%, s5 55.4%,
s1 50.3%. The more a seed draws its deck, the more it beats the money network from the same recipe.

**Updated Sentry-gateway count, all 16 runs on this board:**

| opens on $5 | runs | learned Chapel on $2 | drew its deck in ≥ 18% of games |
|---|---|---|---|
| Council Room | 10 (ke s0/s7/s11, 4 variations, ke200 s1/s2, ke1b s6) | 0 | 0 |
| Sentry | 6 (ke1b s1–s5, ke200 s3) | 3 (ke1b s2, s5; ke200 s3) | 5 (ke1b s2–s5, ke200 s3) |

**1B summary (6 seeds):** 4 draw their whole deck in 22–39% of games (91–98% of 5/2 games) and
then green in multiples; 1 is money with a Sentry; 1 is Council Room money. None reaches the
pre-set "≥ 50% of games" threshold.
