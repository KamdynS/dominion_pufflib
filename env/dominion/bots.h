// bots.h — scripted policies. Each returns an action for g->dec_player.
#pragma once
#include "dominion.h"

static inline int pile_ok(const Game* g, int pile) { return pile >= 0 && g->supply[pile] > 0; }

// The draw card BM uses in this kingdom: Smithy, else Council Room, else none (-1).
static inline int bm_draw_card(const Game* g) {
    return g->pile_of[SMITHY] >= 0 ? g->pile_of[SMITHY] : g->pile_of[COUNCIL_ROOM];
}

// Big Money + X (X = Smithy or Council Room), exactly as agreed (see docs/rules.md).
static int bot_bm_smithy(const Game* g) {
    const int me = g->dec_player;
    const Player* P = &g->p[me];
    const int smithy = bm_draw_card(g);  // "smithy" below means the draw card X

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
