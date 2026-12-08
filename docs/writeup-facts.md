# Dominion RL: facts for the write-up

As of 2026-12-08. This is a fact sheet for Kamdyn to write the blog post from: the setup, every
result worth quoting, the caveats, and an honest account of who drove what (Kamdyn vs. Claude,
the LLM that wrote the code and ran the experiments). Numbers come from `docs/experiments.md`,
the result files in `results/`, and the session transcripts. It is not a draft of the post.

**Done:** three 1-billion-step Deck Top runs (`dt1b_anchor_s1/s2/s3`): still money, no engine
(details under "What didn't work").
**Done (overnight Dec 7–8):** "Kamdyn's Engine", a board Kamdyn designed with strong engine
cards. At 200M steps: money in 9 of 10 runs. At 1B steps: 4 of 6 seeds learn to thin (Sentry,
sometimes then Chapel) and draw their whole deck; on a 5/2 opening the best one plays Kamdyn's plan
almost exactly (Finding 5).

## The story in one paragraph

A fast Dominion simulator in C, and neural-network bots trained with PPO (a standard
reinforcement-learning algorithm) on a desktop CPU. Rewarding the bot for anything other than
winning (coins, actions, cards drawn, buys, VP margin) produced bots that gamed the reward and
lost every game. Rewarding only wins, with the bot playing copies of itself (self-play), it
rediscovered well-known Dominion strategies on its own. On one board, after about 80–100
million training steps, every run suddenly switched from a money strategy to an *engine* (a
deck that chains many Action cards in one turn). Left alone, self-play then drifted into a
rock-paper-scissors trap: it kept beating its own past selves while getting worse against
plain Big Money. Mixing 20% Big Money games into training fixed it. On a board Kamdyn designed
for engines, 200M steps gave only money, but with 1B steps 4 of 6 runs learned to trash (Sentry,
then sometimes Chapel) and draw their whole deck, reliably so after a 5/2 opening.

## Who pushed what

Short version: **Kamdyn set the question, the constraints and most of the direction-changing
ideas; Claude wrote all the code, designed most of the individual experiments, picked the
hyperparameters, ran everything, and wrote the interpretations.** A large share of the
experiments (pool, Engine Test, long runs, ablation, anchors, generalist) were designed and run
by Claude overnight on Dec 5–6, after Kamdyn said "I want you to really loop on this" and left.

### Kamdyn's decisions and pushes (from the transcripts)

| What | Kamdyn's words / role |
|---|---|
| The project itself: RL Dominion bot with PufferLib, for personal strategy + a blog post | Opening message, Dec 5 |
| The article question: "Does RL on dominion find engines from self play?" | Dec 5 |
| Simulator in C, "simple and fast as hell", arenas / no allocation | Opening message |
| Hand-coded Big Money + Smithy as the starting opponent, explicitly "to jump start without hard coding any engines" | Dec 5 |
| Self-play as the later phase | Dec 5 |
| The bot may only see what a human player could see (no hidden info) | Dec 5 |
| Card text: typed in the First Game cards from the box; checked the Deck Top list ("Cards look correct") | Dec 5 |
| 2nd edition, "since that is what I own" | Dec 5 |
| **The reward sweep**: "What if we tried some more rewards? Like money or buys or actions taken? ... let's see if you naturally pair village with smithy" | Dec 5 |
| Pushing for combined rewards and self-play after the sweep failed | Dec 5 |
| Moving to an engine kingdom ("the fifth intro kingdom ... a huge engine kingdom") | Dec 5 |
| **The card-indexed network**: "once a bot knows a card, it can update the weights on that card no matter which kingdom", eventually every base-set card | Dec 5 |
| Short runs, many variations, and "I'm fine if the answer is no!!" | Dec 5 |
| Declining to describe a hand-coded engine for training: wants discovery, not hand-coding | Dec 5 |
| **Rejecting exploring starts** (a training trick that starts some games with random extra cards): "You would never irl start the game with three cards" | Dec 5 |
| Approving Claude's proposals for the past-self pool and the Engine Test kingdom ("1 and 2 sound great") | Dec 5 |
| Asking for an outside review, then for the three pre-write-up experiments from it | Dec 7 |
| Skipping the Dominiate cross-check (no node/npm install on this machine) | Dec 7 |
| Wanting to write the post personally, with honest attribution | Dec 7 |
| **Critiquing Claude's Engine Test board** ("you do not understand what makes a good engine"; Cellar and Merchant are engine cards "only if needed") | Dec 7, late |
| **Designing "Kamdyn's Engine"**: Throne Room, Village, Cellar, Smithy, Council Room, Laboratory, Festival, Market, Chapel, Sentry | Dec 7, late |
| **The engine criteria, fixed before any run**: "it played the entire hand by the end of the game and tried to buy double provinces and other points after it could draw the whole deck"; all four components (trash, draw, villages, +Buy) is a bonus; win rate reported separately | Dec 7, late |
| Asking the simulator to track "played full hand"; approving Claude's plan for the board and its yardsticks ("anchor is good", "Can we do both? Dominiate also good") | Dec 7, late |
| The overnight rules: iterate small before big runs, keep going until there's an answer, no reward shaping / rule changes / training against the hand-coded engine bot / moving the criteria | Dec 7, late |

Kamdyn read the C simulator code but didn't formally review it (no line-by-line sign-off).

### Claude's contributions

- **All code**: the C engine, all 33 base-set cards, rules tests and fuzzing, the PufferLib
  binding, the masked policy, the past-self pool, the evaluation and analysis scripts, the Nix setup.
- **Choosing CPU training** over Colab/GPU (PufferLib's CPU path), after checking the hardware.
- **Reward details**: win/loss only, γ = 1 after a stalling bug, fitting PufferLib's reward clamp.
- **Designing the six "engine hunt" variations** on Deck Top (entropy, GAE λ, bigger network,
  exploring starts, fading draw reward).
- **Proposing the Engine Test kingdom** (a custom board with no terminal draw, picked so Big
  Money would be weak there) as a positive control, and choosing its 10 cards.
- **Proposing and building the past-self pool.**
- **The reference engine bot** (hand-coded, grid-searched, evaluation only).
- **The 200M-step long runs, the ablation, the anchor fix for the drift, the timing analysis,
  the generalist and fine-tuning runs**, all while Kamdyn was away overnight.
- **Implementing the last 7 cards and 4 more recommended kingdoms from memory** (not yet checked
  against the box).
- **All hyperparameter values** (entropy 0.03, λ 0.99, 20% anchors, pool size 12, etc.).
- **The interpretations** in `docs/experiments.md`, including "Deck Top is a money board".
- **Dec 7**: porting three Dominiate bots as an outside yardstick, the Province-timing table,
  and launching the 1B-step Deck Top runs.
- **Dec 7–8 (Kamdyn's Engine)**: the plan for the board that Kamdyn approved (open Chapel/Silver,
  thin, Labs, villages + terminal draw, Throne Room, Market, double-Province); the full-deck-turn
  counters and `scripts/engine_check.py`; the hand-coded version of the plan (weak, see below); and
  choosing and running the overnight experiments (3 seeds × 200M, four variations, 3 seeds × 1B).

### Ideas that came from an LLM review (Dec 7)

Kamdyn pasted an outside review of the repo into the Dec 7 session; it was written by an LLM in a
separate chat. It suggested:
- the 1B-step Deck Top runs
- testing against an outside opponent
- the Province-timing table
- the write-up order
- the main criticisms in the Caveats section below

It also pushed back on Claude's "Deck Top is a money board" conclusion.

### Mistakes Claude made along the way (worth a line in the post)

- The first rewards silently hit PufferLib's [-1, 1] clamp; a log-overflow bug also cost runs.
  Kamdyn asked for faster diagnostics instead of repeated 5-minute trainings.
- With γ < 1, a losing bot learned to **stall** (Cellar loops, 430+ decisions a game) to push
  the loss further away. Fixed with γ = 1.
- The first hand-coded engine bot won 8% vs Big Money because of a Province-timing bug.
- A "tell me when the runs finish" watcher never fired, which cost about an hour of idle time.
- Exploring starts made the bot worse (40% vs 57%), on top of Kamdyn's objection.
- **Claude's Engine Test board "is actually not as good as it could've been"** (Kamdyn): Claude
  treated Cellar and Merchant as core engine cards, but they are engine cards "only if needed".
  Kamdyn knows engines better than Claude, so Kamdyn designed the next board.
- **Claude couldn't hand-code a strong engine for Kamdyn's board**: the best of ~700 tuned settings
  wins ~37% vs BM+Smithy. It draws its whole deck in 61% of games but never builds the
  money to double-Province. So there is no in-repo proof that the engine beats money *in this
  simulator*; that rests on Kamdyn's (and the community's) experience.

## Timeline

| When (local time) | What |
|---|---|
| Dec 5, ~3pm | Project starts. Nix shell, PufferLib 4.0, C engine + BM+Smithy bot (first commits 15:21–15:51) |
| Dec 5, 4–4:30pm | Reward clamp fix; reward sweep run and written up |
| Dec 5, 4:30–6pm | Self-play, curriculum, batch 2 and 3; Militia/Market money found |
| Dec 5, 6:15pm | Card-indexed redesign; Deck Top kingdom |
| Dec 5, 6:30–7pm | Deck Top runs; six-variation engine hunt: no engine |
| Dec 5, 7:30–8pm | Past-self pool, Engine Test kingdom, reference engine bot; Kamdyn leaves |
| Dec 5, 8:12pm | Rest of the base set + 4 recommended kingdoms |
| **Dec 5, 8:53pm** | **First engine: `et_long` switches from money to a Lab/Merchant engine** |
| Dec 5, 9pm–Dec 6, 12am | Ablation (seed, no pool, default settings): engine replicates; drift found |
| Dec 6, ~1am | Anchors fix the drift; Province timing |
| Dec 6, 1:40–4am | Deck Top with anchors (money), generalist 600M (no engine), fine-tune, First Game with anchors (money) |
| Dec 7, evening | Outside review pasted in; Dominiate bots, timing table, 1B Deck Top runs started |
| Dec 7, late | 1B Deck Top: still money. Kamdyn designs "Kamdyn's Engine" and the engine criteria; overnight runs |
| Dec 7–8, overnight | Kamdyn's Engine: 200M × 3 + 4 variations, all money (Chapel ~never bought) |
| **Dec 8, ~3am** | **1B × 3 done: s2 opens Chapel/Sentry on 5/2 and draws its whole deck; s3 thins with Sentry** |
| Dec 8, 3:30–4am | Seeds 1–3 at 200M (Sentry is the gateway); seeds 4–6 at 1B started |
| Dec 8, ~6:45am | Seeds 4–6 done: s4, s5 draw their deck (Sentry openers), s6 money (Council Room opener) |

Most of the work happened in about 13 hours, from the afternoon of Dec 5 to about 4am on Dec 6.

## Setup facts

- **Game**: Dominion base set, 2nd edition, 2 players. All 26 kingdom cards + 7 basic cards are
  implemented, including the 2nd-edition tie-break (equal VP: fewer turns wins, else shared).
- **Simulator**: C, no memory allocation during play. ~145,000 games/s on one thread
  (7.7M decisions/s), measured while training was also running. 260 rules checks pass under
  address/undefined-behaviour sanitizers, plus 300k+ random fuzz games across all kingdoms.
- **Training**: PufferLib 4.0, PPO, CPU only (Ryzen 7 7700X, 16 threads, no GPU).
  A 200M-step run takes ~20–22 min alone, ~39 min when three run in parallel.
- **Network**: small MLP, 2 layers × 128 units. 555 inputs, 34 outputs (one per card + pass).
  **Card-indexed**: each base-set card always has the same input/output slot, so what the
  network learns about a card carries across kingdoms. Illegal moves are masked out.
- **What the bot sees**: what a human could see. Its own hand, its own draw pile *contents*
  (players can track that), both players' owned cards and cards in play, supply, trash. Never
  the opponent's hand.
- **Reward**: +1 win, −1 loss, 0 tie, at game end only. γ = 1 (no discounting).
- **Self-play**: the bot plays itself. Options used: a past-self pool (half the games against
  one of 12 frozen older snapshots), and "anchors" (20% of games against the Big Money bot).
- **Defaults**: 4096 parallel games, entropy 0.01, GAE λ 0.95. Engine-friendly runs used
  entropy 0.03 and λ 0.99.
- **Yardsticks** (never trained against unless stated): Big Money + Smithy (First Game), Big
  Money + Council Room (Deck Top), plain Big Money (Engine Test, which has no draw card), a
  hand-tuned engine bot, and three bots ported from Dominiate.

### Kingdoms

| Kingdom | Cards | Status |
|---|---|---|
| First Game | Cellar, Market, Merchant, Militia, Mine, Moat, Remodel, Smithy, Village, Workshop | official; card text from Kamdyn |
| Deck Top | Artisan, Bureaucrat, Council Room, Festival, Harbinger, Laboratory, Moneylender, Sentry, Vassal, Village | official; checked by Kamdyn |
| Engine Test | Cellar, Festival, Harbinger, Laboratory, Market, Merchant, Moneylender, Remodel, Sentry, Village | **custom**, made by Claude so engines would be strong |
| Kamdyn's Engine | Cellar, Chapel, Council Room, Festival, Laboratory, Market, Sentry, Smithy, Throne Room, Village | **custom**, designed by Kamdyn with obviously strong engine cards (Dec 7) |
| Size Distortion, Sleight of Hand, Improvements, Silver & Gold | (lists in `env/dominion/dominion.h`) | official names; **card lists and 7 cards written from memory, not checked** |

## Finding 1: you get what you reward

First Game, against Big Money + Smithy, 30M steps (~2 min) each. The bot got its win/loss reward
plus one extra "shaping" reward. 1000 evaluation games each.

| Reward added | Wins vs BM | What it learned |
|---|---|---|
| coins per turn | 0.0% | 17 Golds, almost never a Province: Provinces lower next turn's coins |
| actions played per turn | 0.0% | Remodels away its Coppers, chains Village/Market/Merchant: 19 Actions a turn, zero VP |
| cards drawn per turn | 0.0% | **8 Villages + 7 Smithies** + Cellars: draws its whole deck every turn, never buys a Province |
| buys per turn | 0.0% | Market and Cellar spam |
| VP margin at game end | 0.1% | **A three-pile rush**: empties Cellar/Remodel/Duchy to end the game on turn 19 and cap BM's lead (41 VP instead of ~70) |

- This answered Kamdyn's question directly: rewarded for drawing, it *does* pair Village with Smithy.
- Engine *parts* appear readily when paid for, but nothing taught it to turn an engine into Provinces.
- Fading the shaping reward out later didn't help: habits from the shaping survived (batch 2: 0% vs BM).
- A curriculum against random opponents first failed too (0%): it learned to beat random play
  in ways that don't transfer, then got no win signal against BM.

## Finding 2: win/loss self-play rediscovers known strategies

| Board | What self-play found | vs yardstick |
|---|---|---|
| First Game (10% BM games) | Smithy-Big Money | 57% vs BM+Smithy |
| First Game (pure self-play) | Militia + Market money; beats the Smithy-BM bot 55% head to head | 59% |
| First Game (anchored, 3 seeds, 200M) | Market + Militia money | 61–66% vs BM+Smithy |
| Deck Top | Bureaucrat + Council Room money | 57–61% vs BM+Council Room |
| Improvements* | Witch Big Money, with 1–2 Moats as defence | 93% vs plain BM |
| Size Distortion*, Sleight of Hand* | Gardens rushes | 94% / 61% |
| Engine Test | Lab/Merchant engine (Finding 3) | 97–99% vs plain BM |

\* unverified kingdom lists; plain BM is a weak yardstick there, so quote the strategy, not the number.

Details worth quoting:
- The pure self-play First Game bot opens Militia/Silver 84% of the time and starts "Duchy
  dancing" with about 4 Provinces left.
- Interpretation: with 10% fixed BM games it learned the counter-BM strategy (Smithy-BM); in pure
  self-play the opponent is itself, so the attack (Militia) became valuable.
- Transfer works: a Deck Top bot started from the First Game bot reached 52% vs BM after 10M
  steps (from scratch: 8%), and ended stronger (61% vs 57%).

### Outside yardstick: bots from Dominiate

Claude copied three bots from [Dominiate](https://github.com/rspeer/dominiate), Rob Speer's
open-source simulator, line by line: BigMoney (WanderingWinder's tuned version), BigSmithy and
DoubleMilitia. First Game, 2000 games each (±2.2 points):

| Bot | vs our BM+Smithy | vs Dominiate BigSmithy | vs DoubleMilitia | vs Dominiate BigMoney |
|---|---|---|---|---|
| `fg_anchor_s7` (best) | 63.5% | **63.6%** | 78.2% | 88.0% |
| `fg_anchor_s0` / `s11` | 62.6% / 60.8% | 60.7% / 60.5% | 78.0% / 77.6% | 87.0% / 86.1% |
| `b3_self_pure` (Militia/Market) | 58.9% | 58.2% | 78.8% | 86.2% |
| `b2_self` (Smithy-BM) | 57.0% | 56.4% | 60.9% | 75.2% |

- Every bot scores within 1–2 points against our BM+Smithy and Dominiate's BigSmithy, so our
  own yardstick was not a strawman.
- Caveat: these are ports running in our engine, not Dominiate itself; the cross-check was
  skipped. Dominiate has no bots for the Engine Test or Deck Top cards beyond Big Money.

## Finding 3: the engine appears suddenly

Engine Test, self-play + past-self pool + λ 0.99 + entropy 0.03, 200M steps (~22 min), win/loss only.

| Snapshot | vs plain BM | Actions/turn | Most Actions in one turn | Kingdom cards owned |
|---|---|---|---|---|
| 26M | 69.0% | 0.79 | 2.6 | Lab 1.8, Moneylender 1 |
| 52M | 73.2% | 0.85 | 2.7 | Lab 1.6, Moneylender 0.9 |
| 78M | 83.2% | 1.22 | 3.5 | Remodel 2.1, Lab 1.8, Merchant 1 |
| **104M** | **88.9%** | **3.58** | **9.7** | **Lab 5, Merchant 2.5, Cellar 1.2, Remodel 1.1** |
| 131M | 88.7% | 4.66 | 12.9 | Lab 5.2, Merchant 4.2, Cellar 2.6, Market 1.7 |

- **The switch from "Lab money" (≤ 1 Action/turn) to a thinning engine (4–5 Actions/turn,
  10–13 in its biggest turn) happens between 78M and 104M steps.**
- How it plays: opens Moneylender/Silver (83%). Thins with Remodel (Estates → Merchants, Coppers
  → Cellars) and Moneylender. Buys Labs even at $8–10 early. Greens in bursts with Market's +Buy.
- Head to head, the final bot beats plain BM 90.3%, the hand-tuned engine 90.3%, and the
  50M-step pool bot 85.8%.

**It replicates, and needs nothing special, just time:**

| Run | Change | Engine appears | Peak vs BM | Final vs BM |
|---|---|---|---|---|
| `et_long` | recipe above, seed 0 | 78–104M | 88.9% | 81.6% |
| `et_long_s2` | different seed | 78–104M | 87.8% | 45.6% (drift, Finding 4) |
| `et_long_nopool` | no past-self pool | ~104–131M | 84.2% | 69.0% |
| `et_plain_long` | **default settings, plain self-play** | ~183M | 87.8% | 87.8% |
| `et_anchor_s0/s7/s11` | + 20% BM games | ~78M (all 3) | — | 98.8–99.6% |

Every 200M-step run found the same family: Lab/Merchant/Cellar/Remodel, sometimes Markets.
That's 7 of 7 (the two earlier 50M-step runs stopped before 78M and stayed money). The pool and
λ/entropy settings speed it up; they don't cause it.

### Province timing: what makes an engine an engine (1000 games each)

| Bot | Type | vs BM | 1st Province (bot / BM) | Gap | Provinces/game | Bought in 2–3-Province turns | Game length |
|---|---|---|---|---|---|---|---|
| `et_pool` | BM + Markets | 64.3% | 9.2 / 8.7 | +0.5 | 4.31 | 0% | 20.3 |
| `gen_anchor` | Lab money | 74.0% | 9.1 / 8.8 | +0.3 | 4.64 | 0% | 19.3 |
| `et_plain_long` | engine | 86.7% | 11.5 / 8.7 | +2.8 | 4.89 | 25% | 16.7 |
| `et_long` | engine | 85.4% | 11.5 / 8.7 | +2.8 | 4.87 | 30% | 16.9 |
| `et_long_s2` 131M | engine | 85.3% | 12.2 / 8.7 | +3.5 | 4.82 | 48% | 17.3 |
| `et_long_s2` final | **drifted** | 49.2% | **14.3** / 8.7 | **+5.6** | **3.35** | 50% | 20.3 |
| `et_anchor_s0` | anchored engine | 99.1% | 12.9 / 8.7 | +4.2 | 4.76 | 48% | 16.1 |
| `et_anchor_s11` | anchored engine | 99.2% | 12.5 / 8.7 | +3.8 | 5.22 | **64%** | 15.4 |
| `et_anchor_s7` | anchored engine (best) | 97.9% | 10.4 / 8.8 | +1.6 | **5.76** | 49% | **14.3** |
| `fg_anchor_s7` | First Game money | 64.4% | 9.4 / 8.0 | +1.4 | 4.13 | 0% | 22.0 |
| `dt_anchor_s7` | Deck Top money | 64.4% | 8.1 / 7.2 | +0.9 | 4.09 | 1% | 17.7 |

- Money bots buy their first Province within about a turn of BM and almost never buy two in a turn.
- Every engine starts 1.6–5.6 turns later and buys 25–64% of its Provinces in multi-Province turns.
- Engines win by *finishing* faster (14–16 turns vs 18–22), not by starting first.
- The extra coin comes from Markets or from Merchant + Silver (Merchant gives +$1 on the first
  Silver; one bot runs 9 Merchants with 2–3 Silvers).
- Strategy takeaway for that board: a lean Lab/Merchant engine, thinned with Remodel or
  Moneylender, starting Provinces around turn 10. A bigger engine loses to a faster one.

## Finding 4: self-play drifts; anchors fix it

After finding its engine, `et_long_s2` kept optimizing for engine-vs-engine games:
- **Beats engines more:** its own 131M snapshot 60%, `et_long` 54.5%, the hand-tuned engine 91.8%.
- **Beats plain Big Money less:** ~46–50%, down from 88%.
- **Why:** bigger decks (18.8 Actions in its biggest turn, 6–7 Markets) and greening later.
  Against another engine that's right. Against BM, BM takes 4.5 Provinces first.

This is rock-paper-scissors (non-transitive) drift. The past-self pool didn't stop it: by 157M
every snapshot in the pool was an engine too.

**Fix:** 20% of training games against the Big Money bot ("anchors"). Three seeds, 200M steps each:
- All three still built an engine, a bit earlier (by 78M).
- None lost ground vs BM (98.8–99.6% final).
- Head to head, the best (`et_anchor_s7`) beats `et_long` 59.3% and the drifted `et_long_s2` 54.9%.
- The best engine is the *leanest*: ~3 Actions/turn, almost no Markets, first Province ~turn 10.

## Finding 5: on Kamdyn's board, a 1B-step bot learns thinning and draws its deck

Kamdyn designed the board (Throne Room, Village, Cellar, Smithy, Council Room, Laboratory,
Festival, Market, Chapel, Sentry) and fixed the engine criteria before any run: **"played the
entire hand by the end of the game and tried to buy double provinces and other points after it
could draw the whole deck"**; all four parts (trash, draw, villages, +Buy) a bonus. The simulator
now counts **full-deck turns**: when the Buy phase starts, every card the player owns is in hand
or in play. Same anchored recipe as before, win/loss reward only. Yardsticks: BM+Smithy (the
anchor), BM+Council Room, Dominiate BigSmithy.

- **200M steps: no engine.** 3 seeds + 4 variations (no anchors, double entropy, λ 0.95, bigger
  network) + 3 more seeds: 9 of 10 play Smithy/Council Room money (57–64% vs BM+Smithy, 0 full-deck
  turns in 4000 games). Their probability of buying Chapel with $2 is ≤ 0.003 (0.03 with double
  entropy); at $2 they pass. The 10th (seed 3, second batch) learned Sentry + Chapel thinning and
  draws its deck in 18% of games, but almost never double-Provinces (69% vs BM+Smithy).
- **1B steps × 6 seeds: four seeds learn thinning and draw their deck.** Finals vs BM+Smithy:
  - s2: **72% wins**, 1.26 Actions/turn (3.9 in its biggest turn, averaged over games), full-deck turn in **39% of games**,
    and after that 23% of turns buy 2+ VP cards, 7% buy 2+ Provinces. Owns Chapel, Sentry,
    Village/Festival, Smithy, Lab, Market: all four parts. 70.5% vs Dominiate BigSmithy.
  - s3, s4: 70%, same shape mostly without Chapel (Sentry does the trashing); full-deck turn in
    34% / 30% of games. s5: 69%, Chapel/Sentry, 22%, rarely double-Provinces.
  - s1: 67%, money with a Sentry. s6: 63%, Council Room money, never draws its deck.
  - Head to head vs s6 (the money network from the same recipe): s2 60%, s3 58.5%, s4 57%,
    s5 55%, s1 50%. More deck-drawing, more wins.
- **It depends on the opening.** On a 5/2 split (16% of games) s2 opens **Chapel/Sentry** and
  then: **87% wins, draws its whole deck in 98% of games, double-Provinces in 61%.** On 4/3 it
  plays Smithy Big Money (70.5% wins) and only sometimes builds up later. s3–s5 on 5/2: draw
  their deck in 91–94% of games, double-Province in 24–55%.
- **A game worth quoting** (`results/ke1b_s2_games.txt`, seed 0): Chapel turn 1, Sentry turn 2,
  Chapel trashes 3 Coppers + Estate, Sentry trashes the rest of the Estates, more Coppers, and
  finally the Chapel; Market ×2, Lab ×4; from turn 11 it draws its whole deck every turn and buys
  Province + Gold, Duchy + Duchy + Province, then Province + Province to end it. Behind 0–21 in
  VP, wins 30–28.
- **When:** P(Chapel | $2) in s2 jumps from 0.09 to 0.88 between 419M and 445M steps (s5: from
  0.19 to 0.91 between 314M and 419M). Full-deck turns and Actions/turn take off around 760–890M
  in s2, s3 and s4 alike (another sudden switch, like Finding 3), when the learning rate has
  annealed to ~10% of its peak. s5 rises gradually.
- **Sentry is the gateway** (16 runs on this board): the $5 opening is settled by ~50M steps.
  All 10 runs that open Council Room never learn Chapel or draw their deck; of the 6 that open
  Sentry, 3 learn Chapel and 5 draw their deck in ≥ 18% of games. Claude's reading, not tested:
  Sentry is bought for its own sake, trashing with it makes thin decks pay off, and only then
  does Chapel look good.
- **Why only 5/2? It never learned to open Chapel on 4/3.** Kamdyn's plan opens Chapel/Silver on
  4/3, but the bots buy Chapel only with exactly $2 (P ≈ 0.98–0.999 in s2/s5); with $3 or $4 it's
  0.000–0.002, always Silver or Smithy instead. On 5/2 the $5 buys Sentry, the card that taught
  it to trash (s3/s4 open nothing/Sentry and never need Chapel). So it learned "Chapel is the best
  $2 buy", not "open Chapel". On 4/3 it can still build up from Smithy-BM later (s2: full-deck
  turn in 27% of 4/3 games, a double-Province turn in 17%), just not reliably. Kamdyn (Dec 8):
  "Crazy that it can only build an engine on a 5/2 start!!!"
- **Open question, not run:** force the 4/3 opening to Chapel/Silver (evaluation only, no
  training) and let the s2 network play the rest. If it wins and draws its deck, it can play a
  Chapel deck but never discovered the opening; if it flounders, its engine skill is tied to the
  5/2 path.
- **Against Kamdyn's criteria:** the minimum is visibly met in the 5/2 games (whole deck drawn,
  then double Provinces and Duchies). Claude's pre-set numeric thresholds for the whole bot
  (full-deck turn in ≥ 50% of games) are **not** met by any seed: 22–39%. Kamdyn's call whether
  that counts.

## What didn't work, or is weak

- **Deck Top never produced an engine.** That's 10+ runs: entropy, λ, bigger network, exploring
  starts, fading draw reward, pool, 200M steps, anchors, and finally **1B steps × 3 seeds**
  (flat: 0.35–0.48 Actions/turn at every checkpoint, 51–62% vs BM+Council Room). The hand-tuned
  engine also loses there (38% vs BM+Council Room).
  - **What's missing is trashing.** At game end the 1B bots own 0 Moneylenders, ~0 Sentries,
    7.5–7.9 Coppers and 4.3–4.6 Estates. The Engine Test engine thins to 1.4 Coppers and 0.3
    Estates, then stacks Labs.
  - **The one engine we have is not a textbook engine**: no villages, almost no +Buy. It's
    "thin hard, then stack non-terminal draw".
  - Claude's reading: Deck Top is a money board. Still not proven: we can't tell "no engine
    exists" from "the bot can't find it". Kamdyn's view: Engine Test was not a good engine
    board either (Cellar and Merchant are engine cards "only if needed"), which led to the
    "Kamdyn's Engine" test.
- **First Game never produced an engine** (3/3 anchored seeds, Market/Militia money).
- **Exploring starts** (some training games start with 3 random kingdom cards): worse (40% vs 57%),
  learned "Festival money". Dropped at Kamdyn's objection.
- **The generalist** (one network, random kingdom each game, 600M steps ≈ 85M per kingdom)
  **never found the Engine Test engine** (70% vs BM, 23 checkpoints all ≤ 0.8 Actions/turn).
  On the money boards it matched or beat the specialists (First Game 63% vs 59%).
- **Fine-tuning the generalist on Engine Test gave no head start.** One seed found the engine
  at the usual ~78M; the other got halfway in 150M. Only 2 seeds: one paragraph, not a section.
- **The hand-coded engine bot** was never strong. Claude could not hand-build a chaining engine
  that beats BM on First Game (28.7%) or Deck Top (38.0%). On Engine Test its best tuning was
  really "Lab/Market money" (64.4% vs BM).

## Caveats: what you can and can't claim

**Safe to claim:**
- Win/loss self-play rediscovered Smithy-BM, Militia/Market money, Witch with Moat, Gardens rushes.
- On Engine Test, an engine appeared in 7/7 runs of 200M steps, suddenly, at ~80–100M steps
  (with default settings later, ~183M).
- Pure self-play drifted in at least one seed; 20% BM anchors kept 3/3 seeds strong vs BM.
- First Game bots beat a ported outside bot (Dominiate BigSmithy) 61–64%.

**Claim carefully:**
- **Engine Test favours engines by design.** Claude picked cards with no terminal draw so Big Money
  would be weak, and "97–99% vs plain BM" is against a weak opponent. The stronger evidence is
  head to head: 90% vs the hand-tuned engine, and anchored engines beating drifted ones.
- **"Deck Top is a money board"**: 1B steps × 3 seeds stayed money, but that shows self-play
  doesn't find an engine there, not that none exists.
- **Noise**: 300–500 games gives about ±4–5 points; 1000 games ±3; 2000 games ±2.2. Several
  generalist-vs-specialist gaps are 1–2 points, i.e. noise.
- **Seeds are few**: 3 for anchors, 2 for fine-tuning, 1 for each ablation variant.
- **Unchecked rules**: Chapel, Witch, Throne Room, Library, Poacher, Bandit, Gardens and the
  Size Distortion / Sleight of Hand / Improvements / Silver & Gold lists were written from
  Claude's memory. Check them against the box before quoting those results.
- **Dominiate bots are ports**, not runs of Dominiate itself.
- **Greedy evaluation**: evaluations mostly pick the network's top move rather than sampling.
- **Kamdyn's Engine uses Chapel and Throne Room**, both written from Claude's memory: Chapel =
  trash up to 4 cards from your hand; Throne Room = you may play an Action card from your hand
  twice. Check against the box. (Throne Room is almost never bought, so it barely matters.)
- **200M vs 1B is not just "more steps"**: the learning rate is cosine-annealed to 0 over each
  run's length, so a 200M run cools off early. Seeds 1–3 at 200M diverged from their 1B runs.
- **"Engine" thresholds**: `engine_check.py`'s numbers (≥ 50% of games with a full-deck turn,
  ≥ 2 per game) are Claude's translation of Kamdyn's words, written before the runs.
- **No strong engine bot to compare with**: Claude's hand-coded version of Kamdyn's plan wins
  only ~37% vs BM+Smithy, so the bots' 87% on 5/2 openings has no hand-coded reference.

## Prior work (from the Dec 7 review; open and check these before citing)

- **Halawi et al. (2024)**: proposed Dominion as an AI benchmark, released a ~2M-game dataset and
  an RL bot reported competitive with Provincial (a strong earlier Dominion bot). No public code
  was found for it on Dec 7.
- **Gerigk & Engels (2023)**: argued that learning combo strategies needs an algorithm that can
  find and execute a precise strategy while ignoring simpler suboptimal ones. The Engine Test
  results are a direct data point: plain PPO got there with enough training on a board that
  rewards it.
- **Opponent leagues** in large game-playing AI projects (e.g. AlphaStar) address the same
  non-transitivity that the anchors fix here.
- **Dominiate** (Rob Speer): https://github.com/rspeer/dominiate, used for the outside bots.

Claude has not opened the two papers; these summaries come from the pasted review. Verify
titles, venues and claims before quoting.

## Reproduce it

All commands run inside `nix develop` from the repo root (training scripts `cd` into PufferLib).

| What | Command / file |
|---|---|
| Rules tests | `cd env/dominion && make test` (or `make SAN= test`) |
| Bot-vs-bot in C | `env/dominion/sim match 20000 dm_smithy bm` |
| Train anchored engine runs | `bash scripts/run_anchor.sh` (`KINGDOM=`, `PREFIX=`, `STEPS=`, `SEEDS=`) |
| Ablation / long runs | `scripts/run_ablation.sh`, `scripts/run_long.sh` |
| Evaluate a bot | `python scripts/watch.py results/X.pt --kingdom 2 --opponent bm` (`engine`, `dm_bm`, `dm_smithy`, `dm_militia`, `--vs results/Y.pt`) |
| Checkpoint curves | `python scripts/evalrun.py ...` |
| Province timing | `python scripts/timing.py results/X.pt --kingdom 2 --games 1000` |
| Strategy tables | `python scripts/strategy.py ...` |
| Play against a bot | `python scripts/play.py results/et_anchor_s7.pt` |
| Full experiment log | `docs/experiments.md` |
| Best bots | `results/et_anchor_s7.pt` (Engine Test), `results/fg_anchor_s7.pt` (First Game) |

`results/` is gitignored, so trained models aren't on GitHub. Readers who want to reproduce need
to train, or you could publish a few `.pt` files (each is small, ~400 KB).
