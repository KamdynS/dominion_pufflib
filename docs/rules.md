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

## Kingdom: "Deck Top"

| Card | Cost | Type | Text |
|---|---|---|---|
| Harbinger | $3 | Action | +1 Card, +1 Action. Look through your discard pile. You may put a card from it onto your deck. |
| Vassal | $3 | Action | +$2. Discard the top card of your deck. If it's an Action card, you may play it. |
| Village | $3 | Action | +1 Card, +2 Actions. |
| Bureaucrat | $4 | Action–Attack | Gain a Silver onto your deck. Each other player reveals a Victory card from their hand and puts it onto their deck (or reveals a hand with no Victory cards). |
| Moneylender | $4 | Action | You may trash a Copper from your hand for +$3. |
| Council Room | $5 | Action | +4 Cards, +1 Buy. Each other player draws a card. |
| Festival | $5 | Action | +2 Actions, +1 Buy, +$2. |
| Laboratory | $5 | Action | +2 Cards, +1 Action. |
| Sentry | $5 | Action | +1 Card, +1 Action. Look at the top 2 cards of your deck. Trash and/or discard any number of them. Put the rest back on top in any order. |
| Artisan | $6 | Action | Gain a card to your hand costing up to $5. Put a card from your hand onto your deck. |

Clarifications:
- Vassal: playing the discarded Action doesn't use an Action. If the deck is empty, shuffle first.
- Sentry: decisions are made one card at a time — trash any, then discard any, then (if two
  different cards remain) choose which goes on top. Looking shuffles if needed.
- Artisan: if nothing costs ≤ $5, still put a card onto your deck.
- Knowledge: you know any card you put on your deck (Artisan, Harbinger, Sentry). Cards put
  on a deck by Bureaucrat (the Silver, the victim's Victory card) are public.

## Rest of the base set — ⚠️ text written from memory, NOT yet verified by Kamdyn

| Card | Cost | Type | Text |
|---|---|---|---|
| Chapel | $2 | Action | Trash up to 4 cards from your hand. |
| Gardens | $4 | Victory | Worth 1 VP per 10 cards you have (round down). |
| Poacher | $4 | Action | +1 Card, +1 Action, +$1. Discard a card per empty Supply pile. |
| Throne Room | $4 | Action | You may play an Action card from your hand twice. |
| Bandit | $5 | Action–Attack | Gain a Gold. Each other player reveals the top 2 cards of their deck, trashes a revealed Treasure other than Copper, and discards the rest. |
| Library | $5 | Action | Draw until you have 7 cards in hand, skipping any Action cards you choose to; set those aside, discarding them afterwards. |
| Witch | $5 | Action–Attack | +2 Cards. Each other player gains a Curse. |

Clarifications: Chapel is one decision per card (pass to stop). Throne Room on Throne Room
plays two more Actions twice each. Bandit's victim chooses which non-Copper Treasure to trash
if there are two different ones. Library offers each Action drawn, one at a time. Gardens
pile has 8 cards in 2 players.

## Other kingdoms — ⚠️ recommended-set lists written from memory, NOT yet verified

| # | Kingdom | Cards |
|---|---|---|
| 2 | Engine Test (custom positive control) | Cellar, Festival, Harbinger, Laboratory, Market, Merchant, Moneylender, Remodel, Sentry, Village |
| 3 | Size Distortion | Artisan, Bandit, Bureaucrat, Chapel, Festival, Gardens, Sentry, Throne Room, Witch, Workshop |
| 4 | Sleight of Hand | Cellar, Council Room, Festival, Gardens, Library, Harbinger, Militia, Poacher, Smithy, Throne Room |
| 5 | Improvements | Artisan, Cellar, Market, Merchant, Mine, Moat, Moneylender, Poacher, Remodel, Witch |
| 6 | Silver & Gold | Bandit, Bureaucrat, Chapel, Harbinger, Laboratory, Merchant, Mine, Moneylender, Throne Room, Vassal |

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
- **Bureaucrat (as victim):** puts back Estate, else Duchy, else Province.

**In kingdoms without Smithy** (Deck Top) the same bot uses **Council Room** as its draw card:
rule 6 becomes "Council Room if $ ≥ 5 and (0 owned, or 1 owned and ≥ 16 cards)". With
Council Room's +Buy it applies the rules again with the leftover $.

## Decisions (RL action space)

Every choice is one step. Actions are laid out over **every 2nd-edition base card**
(`0..32` = that card, `33` = pass/done), the same in every kingdom; cards not in the game
are masked. The engine internally uses Supply pile numbers.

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
| artisan_gain | current | pile costing ≤ 5 (to hand) |
| artisan_topdeck | current | card in hand (onto deck) |
| bureaucrat | victim | Victory card in hand (onto deck) |
| harbinger | current | card in discard (onto deck), or pass |
| moneylender | current | Copper, or pass |
| sentry_trash / sentry_discard | current | a looked-at card, or pass |
| sentry_order | current | which looked-at card goes on top |
| vassal | current | play the discarded Action, or pass |
| chapel | current | card in hand to trash (up to 4), or pass |
| throne | current | Action in hand to play twice, or pass |
| library | current | the drawn Action: set it aside, or pass (keep) |
| poacher | current | card in hand to discard (repeats per empty pile) |
| bandit | victim | which revealed non-Copper Treasure to trash |
