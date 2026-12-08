// bots.h — scripted policies. Each returns an action for g->dec_player.
#pragma once
#include "dominion.h"

static inline int pile_ok(const Game* g, int pile) { return pile >= 0 && g->supply[pile] > 0; }

// The draw card BM uses in this kingdom: Smithy, else Council Room, else none (-1).
static inline int bm_draw_card(const Game* g) {
    return g->pile_of[SMITHY] >= 0 ? g->pile_of[SMITHY] : g->pile_of[COUNCIL_ROOM];
}

// Big Money + X (X = Smithy or Council Room), exactly as agreed (see docs/rules.md).
// `smithy` is X's pile (-1 = plain Big Money).
static int bot_bm_x(const Game* g, const int smithy) {
    const int me = g->dec_player;
    const Player* P = &g->p[me];

    switch (g->dec) {
    case DEC_ACTION:
        return (smithy >= 0 && P->hand[smithy]) ? smithy : ACT_PASS;

    case DEC_BUY: {
        const int c = g->coins;
        const int P_left = g->supply[PROVINCE];
        const int my_vp = player_vp(g, me), opp_vp = player_vp(g, me ^ 1);
        // 1. Province at $8, unless it's the last one and wouldn't leave us strictly ahead.
        if (c >= 8 && pile_ok(g, PROVINCE) && !(P_left == 1 && my_vp + 6 <= opp_vp)) return PROVINCE;
        if (c >= 5 && P_left <= 4 && pile_ok(g, DUCHY)) return DUCHY;     // 2
        if (c >= 2 && P_left <= 2 && pile_ok(g, ESTATE)) return ESTATE;   // 3
        if (c >= 6 && pile_ok(g, GOLD)) return GOLD;                      // 4
        if (c >= 5 && P_left <= 5 && pile_ok(g, DUCHY)) return DUCHY;     // 5
        if (smithy >= 0 && c >= g->cost[smithy] && pile_ok(g, smithy)) { // 6
            int owned = P->owned[smithy];
            if (owned == 0 || (owned == 1 && P->owned_n >= 16)) return smithy;
        }
        if (c >= 2 && P_left <= 3 && pile_ok(g, ESTATE)) return ESTATE;   // 7
        if (c >= 3 && pile_ok(g, SILVER)) return SILVER;                  // 8
        return ACT_PASS;                                                  // 9
    }

    case DEC_MILITIA: {
        // Victory/Curse, then Copper or a 2nd Smithy, then Silver, Smithy, Gold.
        static const uint8_t order[] = {CURSE, ESTATE, DUCHY, PROVINCE, COPPER};
        for (unsigned i = 0; i < sizeof(order); i++) if (P->hand[order[i]]) return order[i];
        if (smithy >= 0 && P->hand[smithy] >= 2) return smithy;
        if (P->hand[SILVER]) return SILVER;
        if (smithy >= 0 && P->hand[smithy]) return smithy;
        if (P->hand[GOLD]) return GOLD;
        break;  // holding cards BM never buys: fall through to first legal
    }
    case DEC_BUREAUCRAT: {
        static const uint8_t order[] = {ESTATE, DUCHY, PROVINCE};
        for (unsigned i = 0; i < sizeof(order); i++) if (P->hand[order[i]]) return order[i];
        break;
    }
    default:
        break;
    }
    uint8_t mask[NUM_ACTIONS];
    game_legal(g, mask);
    for (int a = 0; a < NUM_ACTIONS; a++) if (mask[a]) return a;
    return ACT_PASS;
}
static int bot_bm_smithy(const Game* g) { return bot_bm_x(g, bm_draw_card(g)); }
// Big Money + Council Room even where Smithy exists (a second yardstick on Kamdyn's Engine).
static int bot_bm_council(const Game* g) { return bot_bm_x(g, g->pile_of[COUNCIL_ROOM]); }

// Uniform random legal action (fuzzing, baselines).
static int bot_random(const Game* g, uint64_t* rng) {
    uint8_t mask[NUM_ACTIONS];
    int n = game_legal(g, mask);
    int k = (int)rng_below(rng, (uint32_t)n);
    for (int a = 0; a < NUM_ACTIONS; a++) if (mask[a] && k-- == 0) return a;
    return ACT_PASS;
}

// ---------------------------------------------------------------------------
// Reference engine: Village + terminal draw (Smithy / Council Room) + Lab, with
// Market/Festival payload and Moneylender trashing. EVALUATION ONLY — never a
// training opponent, so it can't steer what self-play finds. Parameters were
// grid-searched against BM in the simulator (scripts/tune_engine.sh).
static inline int own(const Game* g, const Player* P, int card) {
    int i = g->pile_of[card];
    return i < 0 ? 0 : P->owned[i];
}
static inline int in_hand(const Game* g, const Player* P, int card) {
    int i = g->pile_of[card];
    return i >= 0 && P->hand[i] ? i : -1;
}
static inline int avail(const Game* g, int card) {
    int i = g->pile_of[card];
    return i >= 0 && g->supply[i] ? i : -1;
}

#ifndef ENG_PROV_SIZE   // best found by scripts/tune_engine.sh on Deck Top (2026-12-05)
#define ENG_PROV_SIZE 4    // start Provinces once the engine has this many draw cards...
#define ENG_PROV_RACE 8    // ...or once this few Provinces are left (8 = always)
#define ENG_GOLD_SIZE 0    // take Gold at $6+ once the engine has this many draw cards
#define ENG_MAX_DRAW 9     // stop adding draw cards after this many
#define ENG_PAYLOAD_EVERY 3// one Market/Festival per this many draw cards
#define ENG_MAX_SILVER 5
#define ENG_KEEP_COPPER 0  // Moneylender stops trashing at this many Coppers
#endif

static int bot_engine(const Game* g) {
    const int me = g->dec_player;
    const Player* P = &g->p[me];
    const int term = g->pile_of[SMITHY] >= 0 ? SMITHY : COUNCIL_ROOM;  // terminal draw
    const int villages = own(g, P, VILLAGE) + own(g, P, FESTIVAL);
    const int terms = own(g, P, term);
    const int draw = own(g, P, LABORATORY) + terms;
    const int payload = own(g, P, MARKET) + own(g, P, FESTIVAL);
    int i;
    switch (g->dec) {
    case DEC_ACTION: {
        // Actions-givers first, then cantrips, then terminal draw, then other terminals.
        static const uint8_t order[] = {VILLAGE, FESTIVAL, LABORATORY, MARKET, MERCHANT, SENTRY,
                                        HARBINGER, CELLAR, SMITHY, COUNCIL_ROOM, MONEYLENDER, MILITIA,
                                        BUREAUCRAT};
        for (unsigned k = 0; k < sizeof(order); k++) {
            if ((i = in_hand(g, P, order[k])) < 0) continue;
            if (order[k] == MONEYLENDER && (!P->hand[COPPER] || P->owned[COPPER] <= ENG_KEEP_COPPER)) continue;
            if (order[k] == CELLAR && !hand_has(g, P, T_VICTORY | T_CURSE)) continue;
            return i;
        }
        return ACT_PASS;
    }
    case DEC_BUY: {
        const int c = g->coins, P_left = g->supply[PROVINCE];
        if (c >= 8 && (draw >= ENG_PROV_SIZE || P_left <= ENG_PROV_RACE) && pile_ok(g, PROVINCE)) return PROVINCE;
        if (c >= 5 && P_left <= 4 && pile_ok(g, DUCHY)) return DUCHY;
        if (c >= 2 && P_left <= 2 && pile_ok(g, ESTATE)) return ESTATE;
        if (c >= 6 && draw >= ENG_GOLD_SIZE && pile_ok(g, GOLD)) return GOLD;
        if (c >= 5) {
            if (payload * ENG_PAYLOAD_EVERY < draw) {
                if ((i = avail(g, FESTIVAL)) >= 0 && terms > villages) return i;
                if ((i = avail(g, MARKET)) >= 0) return i;
                if ((i = avail(g, FESTIVAL)) >= 0) return i;
            }
            if (draw < ENG_MAX_DRAW && (i = avail(g, LABORATORY)) >= 0) return i;
            if (draw < ENG_MAX_DRAW && term == COUNCIL_ROOM && terms <= villages && (i = avail(g, term)) >= 0) return i;
        }
        if (c >= 4 && draw < ENG_MAX_DRAW && term == SMITHY && terms <= villages && (i = avail(g, SMITHY)) >= 0) return i;
        if (c >= 4 && own(g, P, MONEYLENDER) == 0 && (i = avail(g, MONEYLENDER)) >= 0) return i;
        if (c >= 3 && terms > villages - own(g, P, FESTIVAL) && (i = avail(g, VILLAGE)) >= 0) return i;
        if (c >= 3 && pile_ok(g, SILVER) && own(g, P, SILVER) < ENG_MAX_SILVER) return SILVER;
        return ACT_PASS;
    }
    case DEC_MONEYLENDER:
        return P->owned[COPPER] > ENG_KEEP_COPPER ? COPPER : ACT_PASS;
    case DEC_SENTRY_TRASH:
        for (int k = 0; k < g->aside_n; k++) {
            int a = g->aside[k];
            if (g->types[a] & (T_CURSE | T_VICTORY)) return a;
            if (g->pile_card[a] == COPPER && P->owned[COPPER] > ENG_KEEP_COPPER) return a;
        }
        return ACT_PASS;
    case DEC_SENTRY_DISCARD:
        return ACT_PASS;
    case DEC_CELLAR:
        for (i = 0; i < NUM_PILES; i++) if (P->hand[i] && (g->types[i] & (T_VICTORY | T_CURSE))) return i;
        return ACT_PASS;
    case DEC_HARBINGER: {
        static const uint8_t want[] = {LABORATORY, SMITHY, COUNCIL_ROOM, MARKET, FESTIVAL, GOLD};
        for (unsigned k = 0; k < sizeof(want); k++) {
            int p = g->pile_of[want[k]];
            if (p >= 0 && P->discard[p]) return p;
        }
        return ACT_PASS;
    }
    case DEC_VASSAL:
        return g->vassal_card;
    default:
        break;
    }
    return bot_bm_smithy(g);  // other decisions (Militia/Bureaucrat responses, gains): BM's rules
}

// ---------------------------------------------------------------------------
// Outside yardsticks: strategies ported line by line from Dominiate
// (github.com/rspeer/dominiate, strategies/*.coffee, commit edc75b4), so the bots aren't ours.
//   DM_BIG_MONEY    BigMoney.coffee    (WanderingWinder's tuned Big Money; no Action cards)
//   DM_BIG_SMITHY   BigSmithy.coffee   (needs Smithy)
//   DM_DBL_MILITIA  DoubleMilitia.coffee (needs Militia)
// Also ported from basicAI / gameState: buy the first affordable card in the priority list,
// else nothing; skip a buy that ends the game in a loss (buyCausesToLose); Militia discards
// Duchy, Province, Curse, Estate, then the cheapest card. scripts/dominiate_check.coffee
// runs the originals for comparison. EVALUATION ONLY.
enum { DM_BIG_MONEY, DM_BIG_SMITHY, DM_DBL_MILITIA };

// Fewest gains an opponent needs to end the game: min(Provinces left, 3 smallest piles).
static int dm_gains_to_end(const Game* g) {
    int a = 255, b = 255, c = 255;  // three smallest supply counts
    for (int i = 0; i < NUM_PILES; i++) {
        int s = g->supply[i];
        if (s < a) { c = b; b = a; a = s; }
        else if (s < b) { c = b; b = s; }
        else if (s < c) c = s;
    }
    int m = a + b + c, pv = g->supply[g->pile_of[PROVINCE]];
    return pv < m ? pv : m;
}

// Treasure coins in the whole deck, plus coins of +Action cards (Market): getTotalMoney().
static int dm_total_money(const Game* g, const Player* P) {
    int t = 0;
    for (int i = 0; i < NUM_PILES; i++) {
        int k = g->pile_card[i];
        if (is_treasure(g, i)) t += P->owned[i] * g->coin_val[i];
        else if (k == MARKET || k == FESTIVAL) t += P->owned[i] * (k == MARKET ? 1 : 2);
    }
    return t;
}

// Can `me` buy `card` now: affordable, in stock, and not a game-ending buy that loses?
static int dm_buyable(const Game* g, int me, int card) {
    int i = g->pile_of[card];
    if (i < 0 || !g->supply[i] || g->cost[i] > g->coins) return 0;
    int ends = g->supply[i] == 1 && (card == PROVINCE || empty_piles(g) >= 2);
    if (!ends) return 1;
    int mine = player_vp(g, me) + g->vp_val[i], theirs = player_vp(g, me ^ 1);
    // Dominiate's tie-break: VP minus turns/100. Mid-turn, the first player has taken one
    // more turn, so it loses a tie; the second player shares it.
    return mine > theirs || (mine == theirs && g->first != me);
}

static int bot_dominiate(const Game* g, int which) {
    const int me = g->dec_player;
    const Player* P = &g->p[me];
    int i;
    switch (g->dec) {
    case DEC_ACTION: {  // these bots own at most one kind of Action: play it
        static const uint8_t order[] = {MILITIA, SMITHY};
        for (unsigned k = 0; k < sizeof(order); k++) if ((i = in_hand(g, P, order[k])) >= 0) return i;
        return ACT_PASS;
    }
    case DEC_BUY: {
        const int gte = dm_gains_to_end(g);
        int list[12], n = 0;
#define WANT(card, cond) do { if (cond) list[n++] = (card); } while (0)
        if (which == DM_BIG_MONEY) {
            WANT(PROVINCE, dm_total_money(g, P) > 18);
            WANT(DUCHY, gte <= 4);
            WANT(ESTATE, gte <= 2);
            WANT(GOLD, 1);
            WANT(DUCHY, gte <= 6);
            WANT(SILVER, 1);
        } else if (which == DM_BIG_SMITHY) {
            WANT(PROVINCE, 1);  // "if countInSupply('Colony') <= 6": always true without Colonies
            WANT(DUCHY, 0 < gte && gte <= 5);
            WANT(ESTATE, 0 < gte && gte <= 2);
            WANT(GOLD, 1);
            WANT(SMITHY, own(g, P, SMITHY) < 2 && P->owned_n >= 16);
            WANT(SMITHY, own(g, P, SMITHY) < 1);
            WANT(SILVER, 1);
            WANT(COPPER, gte <= 3);
        } else {  // DM_DBL_MILITIA
            WANT(PROVINCE, 1);
            WANT(DUCHY, 0 < gte && gte <= 5);
            WANT(MILITIA, own(g, P, MILITIA) < 2);
            WANT(ESTATE, 0 < gte && gte <= 2);
            WANT(GOLD, 1);
            WANT(SILVER, 1);
            WANT(COPPER, gte <= 3);
        }
#undef WANT
        for (int k = 0; k < n; k++) if (dm_buyable(g, me, list[k])) return g->pile_of[list[k]];
        return ACT_PASS;
    }
    case DEC_MILITIA: {
        static const uint8_t order[] = {DUCHY, PROVINCE, CURSE, ESTATE};
        for (unsigned k = 0; k < sizeof(order); k++) if ((i = in_hand(g, P, order[k])) >= 0) return i;
        int best = -1;
        for (i = 0; i < NUM_PILES; i++)
            if (P->hand[i] && (best < 0 || g->cost[i] < g->cost[best])) best = i;
        if (best >= 0) return best;
        break;
    }
    default:
        break;
    }
    return bot_bm_smithy(g);  // other forced choices (Bureaucrat victim): put back the cheapest Victory
}

// ---------------------------------------------------------------------------
// Reference engine for Kamdyn's Engine, written to Kamdyn's plan (2026-12-07):
//   open Chapel/Silver (Lab/Chapel on 5/2); Chapel away Estates and most Coppers;
//   Labs first, then pair Village/Festival with Smithy/Council Room; Throne Room once
//   the deck is thin; Market for +Buy; once the deck draws itself, double-Province.
//   Cellar and Sentry only if needed (this bot never buys them).
// EVALUATION ONLY: never a training opponent. Its job is to check that the board and
// the full-deck counters work, and to be a yardstick. Losing says more about this bot
// than about the board.
#ifndef KE_KEEP_MONEY      // best of a grid search vs BM+Smithy (2026-12-07): only ~37% wins
#define KE_KEEP_MONEY 6     // Chapel keeps Coppers while the deck's total money would drop below this
#define KE_PROV_TURN 10     // Province at $8 from this turn on, or earlier once the deck draws itself
#define KE_RACE 4           // ...or once this few Provinces are left
#define KE_TR 1             // buy one Throne Room once the deck draws itself (0 = never)
#define KE_GOLD_MONEY 18    // Gold over engine parts at $6+ while the deck makes less than this
#define KE_READY_MONEY 12   // a deck that draws itself starts Provinces once it makes this much
#define KE_DRAW_SLACK 0     // "draws itself" = net draw >= deck size - 5 + this
#endif

// Total coins the whole deck can make: treasures, Festival +$2, Market +$1.
static int ke_money(const Game* g, const Player* P) {
    return P->owned[COPPER] + 2 * P->owned[SILVER] + 3 * P->owned[GOLD] +
           2 * own(g, P, FESTIVAL) + own(g, P, MARKET);
}
static int ke_trash_copper(const Game* g, const Player* P) {
    return P->owned[COPPER] > 0 && ke_money(g, P) - 1 >= KE_KEEP_MONEY;
}
static int ke_trash_estate(const Game* g) { return g->supply[PROVINCE] >= 5; }

static int bot_kengine(const Game* g) {
    const int me = g->dec_player;
    const Player* P = &g->p[me];
    const int labs = own(g, P, LABORATORY), smithies = own(g, P, SMITHY), crs = own(g, P, COUNCIL_ROOM);
    const int villages = own(g, P, VILLAGE) + own(g, P, FESTIVAL);
    const int terms = smithies + crs;
    const int buys = own(g, P, FESTIVAL) + own(g, P, MARKET) + crs;
    const int money = ke_money(g, P);
    const int P_left = g->supply[PROVINCE];
    // Cards drawn beyond replacing themselves vs cards needed to see the whole deck
    // (ignores terminal collision; villages are capped by the buy rules instead).
    const int net_draw = labs + 2 * smithies + 3 * crs;
    const int draws_deck = net_draw >= P->owned_n - HAND_SIZE + KE_DRAW_SLACK;
    const int ready = (draws_deck && money >= KE_READY_MONEY) || P->turns + 1 >= KE_PROV_TURN || P_left <= KE_RACE;
    int i;
    switch (g->dec) {
    case DEC_ACTION: {
        const int junk = P->hand[CURSE] || (P->hand[ESTATE] && ke_trash_estate(g)) ||
                         (P->hand[COPPER] && ke_trash_copper(g, P));
        if ((i = in_hand(g, P, VILLAGE)) >= 0) return i;
        if ((i = in_hand(g, P, FESTIVAL)) >= 0) return i;
        if ((i = in_hand(g, P, THRONE_ROOM)) >= 0 && P->hand_n >= 2) {
            for (int k = NUM_BASE_PILES; k < NUM_PILES; k++)
                if (P->hand[k] && is_action(g, k) && g->pile_card[k] != THRONE_ROOM) return i;
        }
        if ((i = in_hand(g, P, LABORATORY)) >= 0) return i;
        if ((i = in_hand(g, P, MARKET)) >= 0) return i;
        if ((i = in_hand(g, P, SENTRY)) >= 0) return i;
        if ((i = in_hand(g, P, CHAPEL)) >= 0 && junk && !ready) return i;
        if ((i = in_hand(g, P, COUNCIL_ROOM)) >= 0) return i;
        if ((i = in_hand(g, P, SMITHY)) >= 0) return i;
        if ((i = in_hand(g, P, CHAPEL)) >= 0 && junk) return i;
        if ((i = in_hand(g, P, CELLAR)) >= 0 && hand_has(g, P, T_VICTORY | T_CURSE)) return i;
        return ACT_PASS;
    }
    case DEC_THRONE: {
        // Double the biggest effect: terminal draw, then Lab, Market, Festival, Village.
        static const uint8_t order[] = {COUNCIL_ROOM, SMITHY, LABORATORY, MARKET, FESTIVAL, VILLAGE,
                                        SENTRY, CHAPEL, CELLAR};
        for (unsigned k = 0; k < sizeof(order); k++) if ((i = in_hand(g, P, order[k])) >= 0) return i;
        return ACT_PASS;
    }
    case DEC_CHAPEL:
        if (P->hand[CURSE]) return CURSE;
        if (P->hand[ESTATE] && ke_trash_estate(g)) return ESTATE;
        if (P->hand[COPPER] && ke_trash_copper(g, P)) return COPPER;
        return ACT_PASS;
    case DEC_SENTRY_TRASH:
        for (int k = 0; k < g->aside_n; k++) {
            int a = g->aside[k];
            if (a == CURSE || (a == ESTATE && ke_trash_estate(g)) || (a == COPPER && ke_trash_copper(g, P))) return a;
        }
        return ACT_PASS;
    case DEC_SENTRY_DISCARD:
        for (int k = 0; k < g->aside_n; k++) if (g->types[g->aside[k]] & T_VICTORY) return g->aside[k];
        return ACT_PASS;
    case DEC_CELLAR:
        for (i = 0; i < NUM_PILES; i++) if (P->hand[i] && (g->types[i] & (T_VICTORY | T_CURSE))) return i;
        return ACT_PASS;
    case DEC_BUY: {
        const int c = g->coins, turn = P->turns + 1;
        const int my_vp = player_vp(g, me), opp_vp = player_vp(g, me ^ 1);
        if (own(g, P, CHAPEL) == 0 && turn <= 2) {  // opening: get Chapel in
            if (turn == 1 && c >= 5 && (i = avail(g, LABORATORY)) >= 0) return i;
            if (turn == 1 && c == 4 && pile_ok(g, SILVER)) return SILVER;
            if ((i = avail(g, CHAPEL)) >= 0) return i;
        }
        if (turn <= 2) {
            if (c >= 5 && (i = avail(g, LABORATORY)) >= 0) return i;
            if (c >= 3 && pile_ok(g, SILVER)) return SILVER;
            return ACT_PASS;
        }
        if (c >= 8 && ready && pile_ok(g, PROVINCE) && !(P_left == 1 && my_vp + 6 <= opp_vp)) return PROVINCE;
        if (c >= 5 && P_left <= 4 && pile_ok(g, DUCHY)) return DUCHY;
        if (c >= 2 && P_left <= 2 && pile_ok(g, ESTATE)) return ESTATE;
        if (c >= 5) {
            if (terms > villages && (i = avail(g, FESTIVAL)) >= 0) return i;
            if (c >= 6 && money < KE_GOLD_MONEY && pile_ok(g, GOLD)) return GOLD;
            if (!draws_deck) {
                if (crs == 0 && villages > terms && (i = avail(g, COUNCIL_ROOM)) >= 0) return i;
                if ((i = avail(g, LABORATORY)) >= 0) return i;
            }
            if (buys < 2 && (i = avail(g, MARKET)) >= 0) return i;
            if (c >= 6 && pile_ok(g, GOLD)) return GOLD;
            if ((i = avail(g, FESTIVAL)) >= 0) return i;
            if ((i = avail(g, MARKET)) >= 0) return i;
        }
        if (c >= 4) {
            if (!draws_deck && villages > terms && smithies < 2 && (i = avail(g, SMITHY)) >= 0) return i;
            if (KE_TR && draws_deck && own(g, P, THRONE_ROOM) == 0 && (i = avail(g, THRONE_ROOM)) >= 0) return i;
        }
        if (c >= 3) {
            if (terms > villages && (i = avail(g, VILLAGE)) >= 0) return i;
            if (pile_ok(g, SILVER)) return SILVER;
        }
        return ACT_PASS;
    }
    default:
        break;
    }
    return bot_bm_smithy(g);  // anything else (e.g. Sentry put-back order): first legal
}
