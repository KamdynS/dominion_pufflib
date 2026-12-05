# Rules as implemented

Source of truth for the simulator (`env/dominion/dominion.h`). Agreed 2026-12-05.

## Game

- 2 players, Dominion 2nd edition. Random first player each game.
- Supply: 46 Copper, 40 Silver, 30 Gold, 8 Estate / Duchy / Province, 10 Curse, 10 of each kingdom card.
- Starting deck: 7 Copper, 3 Estate.
- Game ends at the end of a turn when the Provinces are gone or any 3 Supply piles are empty.
- Winner: most VP. On a VP tie, the player with fewer turns wins; otherwise a shared victory.
- Safety cap: 100 turns per player (only reachable by untrained/random play). Training treats it as a loss.

## Simplifications (no strategic effect in this kingdom)

- All Treasures are played automatically at the start of the Buy phase.
- Moat is always revealed against an Attack.
- Any choice with exactly one legal option is made automatically.

## Kingdom: "First Game"

| Card | Cost | Type | Text |
|---|---|---|---|
| Cellar | $2 | Action | +1 Action. Discard any number of cards, then draw that many. |
| Moat | $2 | Action–Reaction | +2 Cards. When another player plays an Attack, you may first reveal this from your hand, to be unaffected by it. |
| Merchant | $3 | Action | +1 Card, +1 Action. The first time you play a Silver this turn, +$1. |
| Village | $3 | Action | +1 Card, +2 Actions. |
| Workshop | $3 | Action | Gain a card costing up to $4. |
| Militia | $4 | Action–Attack | +$2. Each other player discards down to 3 cards in hand. |
| Remodel | $4 | Action | Trash a card from your hand. Gain a card costing up to $2 more than it. |
| Smithy | $4 | Action | +3 Cards. |
| Market | $5 | Action | +1 Card, +1 Action, +1 Buy, +$1. |
| Mine | $5 | Action | You may trash a Treasure from your hand. Gain a Treasure to your hand costing up to $3 more than it. |

Clarifications:
- Merchant: each Merchant played gives +$1 on your first Silver (2 Merchants → +$2).
- Cellar: if the deck runs out while drawing, reshuffle — which can include the cards just discarded.
- Remodel: trashing is mandatory if you have cards in hand; the gain is mandatory if any pile qualifies (may cost less, even a Curse).
- Mine: trashing is optional; the gained Treasure goes to hand and is played this turn.

## Opponent: Big Money + Smithy

`$` = coins after playing all Treasures. `P` = Provinces left in the Supply.

- **Action phase:** play Smithy if in hand.
- **Buy phase** (one buy, first matching rule; a rule is skipped if its pile is empty):
  1. Province if $ ≥ 8 — unless P = 1 and taking it would not leave it strictly ahead in VP.
  2. Duchy if $ ≥ 5 and P ≤ 4
  3. Estate if $ ≥ 2 and P ≤ 2
  4. Gold if $ ≥ 6
  5. Duchy if $ ≥ 5 and P ≤ 5
  6. Smithy if $ ≥ 4 and it owns 0 Smithies, or owns exactly 1 and ≥ 16 cards total
  7. Estate if $ ≥ 2 and P ≤ 3
  8. Silver if $ ≥ 3
  9. nothing
- **Discarding to Militia:** Curse/Victory → Copper → a 2nd Smithy → Silver → Smithy → Gold.

## Decisions (RL action space)

Every choice is one step. Action `0..16` = a card/pile (in-game card ids are Supply pile indices), `17` = pass/done.

| Decision | Who | Legal actions |
|---|---|---|
| action | current | Action card in hand, or pass (→ Buy phase) |
| buy | current | affordable non-empty pile, or pass (→ end turn) |
| cellar | current | card in hand to discard, or pass (→ draw that many) |
| militia | victim | card in hand to discard (repeats until 3 left) |
| mine_trash | current | Treasure in hand, or pass |
| mine_gain | current | Treasure pile costing ≤ trashed + 3 |
| remodel_trash | current | any card in hand |
| remodel_gain | current | pile costing ≤ trashed + 2 |
| workshop | current | pile costing ≤ 4 |
