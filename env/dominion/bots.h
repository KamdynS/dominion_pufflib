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
