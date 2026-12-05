// dominion.h — 2-player Dominion engine (2nd edition rules), single header.
//
// Design:
//  - Zero allocation. A Game is a fixed-size struct; reset is game_init().
//  - Cards are identified in-game by their SUPPLY PILE index (0..NUM_PILES-1).
//    pile_card[] maps a pile to its global CardId (for rules/names), so other
//    kingdoms only need new CardIds + card functions.
//  - Order only matters for the draw pile, so hand/play/discard are counts.
//  - The game is a decision state machine. g->dec says what kind of choice is
//    pending and g->dec_player says who makes it. Every choice (agent OR bot)
//    goes through game_step(g, action). Choices with exactly one legal option
//    are auto-resolved.
//  - Action space (all decisions): 0..NUM_PILES-1 = "this card / this pile",
//    ACT_PASS = "pass / done". game_legal() fills the mask.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// ---------------------------------------------------------------------------
// Cards
// ---------------------------------------------------------------------------
enum CardId {
    COPPER, SILVER, GOLD, ESTATE, DUCHY, PROVINCE, CURSE,
    CELLAR, MARKET, MERCHANT, MILITIA, MINE, MOAT, REMODEL, SMITHY, VILLAGE, WORKSHOP,
    NUM_CARDS
};

enum { T_TREASURE = 1, T_VICTORY = 2, T_CURSE = 4, T_ACTION = 8, T_ATTACK = 16, T_REACTION = 32 };

typedef struct {
    const char* name;
    uint8_t cost;
    uint8_t types;
    int8_t coins;  // treasure value
    int8_t vp;
} CardDef;

static const CardDef CARDS[NUM_CARDS] = {
    [COPPER]   = {"Copper",   0, T_TREASURE, 1, 0},
    [SILVER]   = {"Silver",   3, T_TREASURE, 2, 0},
    [GOLD]     = {"Gold",     6, T_TREASURE, 3, 0},
    [ESTATE]   = {"Estate",   2, T_VICTORY,  0, 1},
    [DUCHY]    = {"Duchy",    5, T_VICTORY,  0, 3},
    [PROVINCE] = {"Province", 8, T_VICTORY,  0, 6},
    [CURSE]    = {"Curse",    0, T_CURSE,    0, -1},
    [CELLAR]   = {"Cellar",   2, T_ACTION, 0, 0},
    [MARKET]   = {"Market",   5, T_ACTION, 0, 0},
    [MERCHANT] = {"Merchant", 3, T_ACTION, 0, 0},
    [MILITIA]  = {"Militia",  4, T_ACTION | T_ATTACK, 0, 0},
    [MINE]     = {"Mine",     5, T_ACTION, 0, 0},
    [MOAT]     = {"Moat",     2, T_ACTION | T_REACTION, 0, 0},
    [REMODEL]  = {"Remodel",  4, T_ACTION, 0, 0},
    [SMITHY]   = {"Smithy",   4, T_ACTION, 0, 0},
    [VILLAGE]  = {"Village",  3, T_ACTION, 0, 0},
    [WORKSHOP] = {"Workshop", 3, T_ACTION, 0, 0},
};

// 2nd edition "First Game" kingdom.
static const uint8_t KINGDOM_FIRST_GAME[10] = {
    CELLAR, MARKET, MERCHANT, MILITIA, MINE, MOAT, REMODEL, SMITHY, VILLAGE, WORKSHOP,
};

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------
#define NUM_BASE_PILES 7  // piles 0..6 are always COPPER..CURSE, in CardId order
#define NUM_PILES 17
#define ACT_PASS NUM_PILES
#define NUM_ACTIONS (NUM_PILES + 1)
#define MAX_CARDS 288     // more than every card in a 2p game
#define MAX_TURNS 100     // per player; safety cap for random/untrained play
#define HAND_SIZE 5

enum Decision {
    DEC_NONE,          // game over
    DEC_ACTION,        // play an Action from hand, or PASS to go to buy phase
    DEC_BUY,           // buy a card, or PASS to end turn
    DEC_CELLAR,        // discard a card, or PASS to stop and draw that many
    DEC_MILITIA,       // (victim) discard a card; repeats until hand is 3
    DEC_MINE_TRASH,    // trash a Treasure from hand, or PASS
    DEC_MINE_GAIN,     // gain a Treasure costing <= ctx to hand
    DEC_REMODEL_TRASH, // trash a card from hand (mandatory)
    DEC_REMODEL_GAIN,  // gain a card costing <= ctx
    DEC_WORKSHOP,      // gain a card costing <= 4
    NUM_DECISIONS
};

static const char* DECISION_NAMES[NUM_DECISIONS] = {
    "none", "action", "buy", "cellar", "militia",
    "mine_trash", "mine_gain", "remodel_trash", "remodel_gain", "workshop",
};

typedef struct {
    // Engine-tracked stats, useful for "is this an engine?" analysis.
    uint16_t actions_played;    // total Action cards played this game
    uint16_t max_actions_turn;  // most Actions played in a single turn
    uint16_t max_coins_turn;
    uint16_t cards_drawn_actions; // cards drawn by Action effects
    uint16_t turn_actions;      // scratch: Actions played this turn
    uint16_t turn_drawn, turn_buys, turn_coins;  // scratch: this turn
    // Totals for the player's most recently completed turn (for reward shaping).
    uint16_t last_actions, last_drawn, last_buys, last_coins;
} PlayerStats;

typedef struct {
    uint8_t deck[MAX_CARDS];         // draw pile, top = deck[deck_n - 1]
    uint16_t deck_n;
    uint8_t deck_counts[NUM_PILES];  // draw pile composition (public-ish info)
    uint8_t hand[NUM_PILES];
    uint16_t hand_n;
    uint8_t discard[NUM_PILES];
    uint16_t discard_n;
    uint8_t play[NUM_PILES];         // in play this turn
    uint8_t owned[NUM_PILES];        // all cards this player owns
    uint16_t owned_n;
    uint16_t turns;                  // completed turns
    PlayerStats stats;
} Player;

typedef struct {
    Player p[2];
    uint8_t supply[NUM_PILES];
    uint8_t trash[NUM_PILES];
    uint8_t pile_card[NUM_PILES];    // pile -> CardId
    int8_t pile_of[NUM_CARDS];       // CardId -> pile (-1 if not in this game)
    // Per-pile card properties, copied from CARDS[] for locality.
    uint8_t cost[NUM_PILES];
    uint8_t types[NUM_PILES];
    int8_t coin_val[NUM_PILES];
    int8_t vp_val[NUM_PILES];

    // Turn state
    uint8_t cur;          // whose turn
    uint8_t first;        // who went first
    uint8_t dec;          // enum Decision
    uint8_t dec_player;   // who must choose
    uint8_t ctx;          // decision context: max gain cost, or Cellar count
    int16_t actions, buys, coins;
    uint8_t merchants;    // Merchants played this turn

    // Result
    uint8_t game_over;
    uint8_t truncated;    // hit MAX_TURNS
    int8_t winner;        // 0, 1, or -1 for a shared victory

    uint64_t rng;
    FILE* log;            // NULL = no logging (training)
    uint8_t log_hide;     // bitmask of seats whose hand/draws are hidden in the log (human play)
    const char* names[2];
} Game;

#define LOG(g, ...) do { if ((g)->log) fprintf((g)->log, __VA_ARGS__); } while (0)

// ---------------------------------------------------------------------------
// RNG: xorshift64*, Lemire bounded draw
// ---------------------------------------------------------------------------
static inline uint64_t rng_next(uint64_t* s) {
    uint64_t x = *s;
    x ^= x >> 12; x ^= x << 25; x ^= x >> 27;
    *s = x;
    return x * 0x2545F4914F6CDD1DULL;
}
static inline uint32_t rng_below(uint64_t* s, uint32_t n) {
    return (uint32_t)(((rng_next(s) >> 32) * (uint64_t)n) >> 32);
}
static inline uint64_t rng_seed(uint64_t seed) {
    // splitmix64 so nearby seeds give unrelated streams; never 0
    uint64_t z = seed + 0x9E3779B97F4A7C15ULL;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    z ^= z >> 31;
    return z ? z : 1;
}

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------
static inline const char* pile_name(const Game* g, int pile) {
    return CARDS[g->pile_card[pile]].name;
}
static inline int is_action(const Game* g, int pile) { return g->types[pile] & T_ACTION; }
static inline int is_treasure(const Game* g, int pile) { return g->types[pile] & T_TREASURE; }

static inline int player_vp(const Game* g, int pl) {
    int vp = 0;
    for (int i = 0; i < NUM_PILES; i++) vp += g->p[pl].owned[i] * g->vp_val[i];
    return vp;
}

static inline int empty_piles(const Game* g) {
    int n = 0;
    for (int i = 0; i < NUM_PILES; i++) n += g->supply[i] == 0;
    return n;
}

static void log_counts(const Game* g, const uint8_t* counts) {
    if (!g->log) return;
    int any = 0;
    for (int i = 0; i < NUM_PILES; i++) {
        if (!counts[i]) continue;
        fprintf(g->log, "%s%s", any ? ", " : "", pile_name(g, i));
        if (counts[i] > 1) fprintf(g->log, " x%d", counts[i]);
        any = 1;
    }
    if (!any) fprintf(g->log, "(nothing)");
}

// Move the discard pile into the (empty) draw pile and shuffle.
static void shuffle_discard(Game* g, Player* P) {
    uint16_t n = 0;
    for (int i = 0; i < NUM_PILES; i++) {
        for (int k = 0; k < P->discard[i]; k++) P->deck[n++] = (uint8_t)i;
        P->deck_counts[i] += P->discard[i];
        P->discard[i] = 0;
    }
    P->deck_n = n;
    P->discard_n = 0;
    for (uint16_t i = n; i > 1; i--) {  // Fisher-Yates
        uint32_t j = rng_below(&g->rng, i);
        uint8_t t = P->deck[i - 1]; P->deck[i - 1] = P->deck[j]; P->deck[j] = t;
    }
}

// Draw up to n cards. Returns how many were actually drawn.
static int draw(Game* g, int pl, int n) {
    Player* P = &g->p[pl];
    int drawn = 0;
    for (; drawn < n; drawn++) {
        if (P->deck_n == 0) {
            if (P->discard_n == 0) break;
            shuffle_discard(g, P);
            LOG(g, " [shuffle]");
        }
        uint8_t c = P->deck[--P->deck_n];
        P->deck_counts[c]--;
        P->hand[c]++;
        P->hand_n++;
        if (!(g->log_hide >> pl & 1)) LOG(g, " %s", pile_name(g, c));
    }
    if (g->log_hide >> pl & 1) LOG(g, " (%d card%s)", drawn, drawn == 1 ? "" : "s");
    return drawn;
}

static inline void hand_to_discard(Player* P, int c) {
    P->hand[c]--; P->hand_n--;
    P->discard[c]++; P->discard_n++;
}

static inline void trash_from_hand(Game* g, Player* P, int c) {
    P->hand[c]--; P->hand_n--;
    P->owned[c]--; P->owned_n--;
    g->trash[c]++;
}

// Gain from supply. to_hand: 1 = hand (Mine), 0 = discard.
static inline void gain(Game* g, int pl, int c, int to_hand) {
    Player* P = &g->p[pl];
    g->supply[c]--;
    P->owned[c]++; P->owned_n++;
    if (to_hand) { P->hand[c]++; P->hand_n++; }
    else { P->discard[c]++; P->discard_n++; }
}

static int any_gainable(const Game* g, int max_cost, int treasure_only) {
    for (int i = 0; i < NUM_PILES; i++) {
        if (g->supply[i] && g->cost[i] <= max_cost && (!treasure_only || is_treasure(g, i)))
            return 1;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// Turn flow
// ---------------------------------------------------------------------------
static void start_turn(Game* g);

static void goto_action_phase(Game* g) {
    g->dec_player = g->cur;
    if (g->actions > 0) {
        const Player* P = &g->p[g->cur];
        for (int i = NUM_BASE_PILES; i < NUM_PILES; i++) {
            if (P->hand[i] && is_action(g, i)) { g->dec = DEC_ACTION; return; }
        }
    }
    // Buy phase: play all Treasures automatically.
    Player* P = &g->p[g->cur];
    int silvers = 0, played = 0;
    for (int i = 0; i < NUM_PILES; i++) {
        if (!P->hand[i] || !is_treasure(g, i)) continue;
        g->coins += P->hand[i] * g->coin_val[i];
        if (g->pile_card[i] == SILVER) silvers = P->hand[i];
        played += P->hand[i];
        P->play[i] += P->hand[i];
        P->hand_n -= P->hand[i];
        P->hand[i] = 0;
    }
    if (silvers) g->coins += g->merchants;  // each Merchant: +$1 on first Silver
    if (g->coins > P->stats.max_coins_turn) P->stats.max_coins_turn = (uint16_t)g->coins;
    P->stats.turn_coins = (uint16_t)g->coins;
    if (played || g->merchants) {
        LOG(g, "  %s plays treasures -> $%d\n", g->names[g->cur], g->coins);
    }
    g->dec = DEC_BUY;
}

static void end_game(Game* g) {
    int v0 = player_vp(g, 0), v1 = player_vp(g, 1);
    if (v0 != v1) g->winner = v0 > v1 ? 0 : 1;
    else if (g->p[0].turns != g->p[1].turns) g->winner = g->p[0].turns < g->p[1].turns ? 0 : 1;
    else g->winner = -1;
    g->game_over = 1;
    g->dec = DEC_NONE;
    LOG(g, "\n=== Game over%s: %s %d VP (%d turns), %s %d VP (%d turns). ",
        g->truncated ? " (turn cap)" : "",
        g->names[0], v0, g->p[0].turns, g->names[1], v1, g->p[1].turns);
    if (g->winner < 0) LOG(g, "Tie. ===\n");
    else LOG(g, "%s wins. ===\n", g->names[g->winner]);
}

static void cleanup(Game* g) {
    Player* P = &g->p[g->cur];
    for (int i = 0; i < NUM_PILES; i++) {
        uint8_t n = P->hand[i] + P->play[i];
        P->discard[i] += n;
        P->discard_n += n;
        P->hand[i] = 0;
        P->play[i] = 0;
    }
    P->hand_n = 0;
    PlayerStats* S = &P->stats;
    if (S->turn_actions > S->max_actions_turn) S->max_actions_turn = S->turn_actions;
    S->last_actions = S->turn_actions; S->last_drawn = S->turn_drawn;
    S->last_buys = S->turn_buys; S->last_coins = S->turn_coins;
    S->turn_actions = S->turn_drawn = S->turn_buys = S->turn_coins = 0;
    LOG(g, "  %s draws:", g->names[g->cur]);
    draw(g, g->cur, HAND_SIZE);
    LOG(g, "\n");
    P->turns++;

    int pv = g->pile_of[PROVINCE];
    if (g->supply[pv] == 0 || empty_piles(g) >= 3) { end_game(g); return; }
    if (g->p[0].turns >= MAX_TURNS && g->p[1].turns >= MAX_TURNS) {
        g->truncated = 1;
        end_game(g);
        return;
    }
    g->cur ^= 1;
    start_turn(g);
}

static void start_turn(Game* g) {
    g->actions = 1;
    g->buys = 1;
    g->coins = 0;
    g->merchants = 0;
    g->ctx = 0;
    const Player* P = &g->p[g->cur];
    if (g->log) {
        fprintf(g->log, "\n--- %s turn %d  [VP %d-%d, Provinces left %d] ---\n  hand: ",
                g->names[g->cur], P->turns + 1, player_vp(g, 0), player_vp(g, 1),
                g->supply[g->pile_of[PROVINCE]]);
        if (g->log_hide >> g->cur & 1) fprintf(g->log, "%d cards", P->hand_n);
        else log_counts(g, P->hand);
        fprintf(g->log, "\n");
    }
    goto_action_phase(g);
}

static void play_action(Game* g, int c) {
    Player* P = &g->p[g->cur];
    P->hand[c]--; P->hand_n--;
    P->play[c]++;
    g->actions--;
    P->stats.actions_played++;
    P->stats.turn_actions++;
    LOG(g, "  %s plays %s", g->names[g->cur], pile_name(g, c));

    int drawn = 0;
    switch (g->pile_card[c]) {
    case CELLAR:
        g->actions += 1;
        LOG(g, "\n");
        g->ctx = 0;
        if (P->hand_n > 0) { g->dec = DEC_CELLAR; g->dec_player = g->cur; return; }
        break;
    case MARKET:
        LOG(g, ", draws:"); drawn = draw(g, g->cur, 1); LOG(g, "\n");
        g->actions += 1; g->buys += 1; g->coins += 1;
        break;
    case MERCHANT:
        LOG(g, ", draws:"); drawn = draw(g, g->cur, 1); LOG(g, "\n");
        g->actions += 1; g->merchants++;
        break;
    case MILITIA: {
        g->coins += 2;
        LOG(g, "\n");
        int v = g->cur ^ 1;
        Player* V = &g->p[v];
        int moat = g->pile_of[MOAT];
        if (moat >= 0 && V->hand[moat]) {
            LOG(g, "  %s reveals Moat\n", g->names[v]);
        } else if (V->hand_n > 3) {
            g->dec = DEC_MILITIA; g->dec_player = (uint8_t)v;
            return;
        }
        break;
    }
    case MINE:
        LOG(g, "\n");
        for (int i = 0; i < NUM_PILES; i++) {
            if (P->hand[i] && is_treasure(g, i)) { g->dec = DEC_MINE_TRASH; g->dec_player = g->cur; return; }
        }
        break;
    case MOAT:
        LOG(g, ", draws:"); drawn = draw(g, g->cur, 2); LOG(g, "\n");
        break;
    case REMODEL:
        LOG(g, "\n");
        if (P->hand_n > 0) { g->dec = DEC_REMODEL_TRASH; g->dec_player = g->cur; return; }
        break;
    case SMITHY:
        LOG(g, ", draws:"); drawn = draw(g, g->cur, 3); LOG(g, "\n");
        break;
    case VILLAGE:
        LOG(g, ", draws:"); drawn = draw(g, g->cur, 1); LOG(g, "\n");
        g->actions += 2;
        break;
    case WORKSHOP:
        LOG(g, "\n");
        g->ctx = 4;
        if (any_gainable(g, 4, 0)) { g->dec = DEC_WORKSHOP; g->dec_player = g->cur; return; }
        break;
    default:
        LOG(g, " (no effect)\n");
        break;
    }
    P->stats.cards_drawn_actions += drawn;
    P->stats.turn_drawn += drawn;
    goto_action_phase(g);
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

// Fills mask[NUM_ACTIONS] for the pending decision. Returns # of legal actions.
static int game_legal(const Game* g, uint8_t* mask) {
    memset(mask, 0, NUM_ACTIONS);
    const Player* P = &g->p[g->dec_player];
    int n = 0;
    switch (g->dec) {
    case DEC_ACTION:
        mask[ACT_PASS] = 1; n = 1;
        for (int i = NUM_BASE_PILES; i < NUM_PILES; i++)
            if (P->hand[i] && is_action(g, i)) { mask[i] = 1; n++; }
        break;
    case DEC_BUY:
        mask[ACT_PASS] = 1; n = 1;
        for (int i = 0; i < NUM_PILES; i++)
            if (g->supply[i] && g->cost[i] <= g->coins) { mask[i] = 1; n++; }
        break;
    case DEC_CELLAR:
        mask[ACT_PASS] = 1; n = 1;
        for (int i = 0; i < NUM_PILES; i++) if (P->hand[i]) { mask[i] = 1; n++; }
        break;
    case DEC_MILITIA:
    case DEC_REMODEL_TRASH:
        for (int i = 0; i < NUM_PILES; i++) if (P->hand[i]) { mask[i] = 1; n++; }
        break;
    case DEC_MINE_TRASH:
        mask[ACT_PASS] = 1; n = 1;
        for (int i = 0; i < NUM_PILES; i++) if (P->hand[i] && is_treasure(g, i)) { mask[i] = 1; n++; }
        break;
    case DEC_MINE_GAIN:
        for (int i = 0; i < NUM_PILES; i++)
            if (g->supply[i] && g->cost[i] <= g->ctx && is_treasure(g, i)) { mask[i] = 1; n++; }
        break;
    case DEC_REMODEL_GAIN:
    case DEC_WORKSHOP:
        for (int i = 0; i < NUM_PILES; i++)
            if (g->supply[i] && g->cost[i] <= g->ctx) { mask[i] = 1; n++; }
        break;
    default:
        break;
    }
    return n;
}

// Apply one (legal) action for g->dec_player. Does not auto-resolve.
static void game_apply(Game* g, int a) {
    Player* P = &g->p[g->dec_player];
    const char* who = g->names[g->dec_player];
    switch (g->dec) {
    case DEC_ACTION:
        if (a == ACT_PASS) {
            // Skip any remaining actions; go straight to buy phase.
            g->actions = 0;
            goto_action_phase(g);
        } else {
            play_action(g, a);
        }
        break;
    case DEC_BUY:
        if (a == ACT_PASS) { cleanup(g); break; }
        gain(g, g->cur, a, 0);
        g->coins -= g->cost[a];
        g->buys--;
        g->p[g->cur].stats.turn_buys++;
        LOG(g, "  %s buys %s\n", who, pile_name(g, a));
        if (g->buys == 0) cleanup(g);
        break;
    case DEC_CELLAR:
        if (a != ACT_PASS) {
            hand_to_discard(P, a);
            g->ctx++;
            LOG(g, "  %s discards %s\n", who, pile_name(g, a));
        }
        if (a == ACT_PASS || P->hand_n == 0) {
            LOG(g, "  %s draws %d:", who, g->ctx);
            int drawn = draw(g, g->cur, g->ctx);
            P->stats.cards_drawn_actions += drawn;
            P->stats.turn_drawn += drawn;
            LOG(g, "\n");
            g->ctx = 0;
            goto_action_phase(g);
        }
        break;
    case DEC_MILITIA:
        hand_to_discard(P, a);
        LOG(g, "  %s discards %s\n", who, pile_name(g, a));
        if (P->hand_n <= 3) goto_action_phase(g);  // back to attacker
        break;
    case DEC_MINE_TRASH:
        if (a == ACT_PASS) { goto_action_phase(g); break; }
        trash_from_hand(g, P, a);
        LOG(g, "  %s trashes %s\n", who, pile_name(g, a));
        g->ctx = g->cost[a] + 3;
        if (any_gainable(g, g->ctx, 1)) g->dec = DEC_MINE_GAIN;
        else goto_action_phase(g);
        break;
    case DEC_MINE_GAIN:
        gain(g, g->cur, a, 1);
        LOG(g, "  %s gains %s to hand\n", who, pile_name(g, a));
        goto_action_phase(g);
        break;
    case DEC_REMODEL_TRASH:
        trash_from_hand(g, P, a);
        LOG(g, "  %s trashes %s\n", who, pile_name(g, a));
        g->ctx = g->cost[a] + 2;
        if (any_gainable(g, g->ctx, 0)) g->dec = DEC_REMODEL_GAIN;
        else goto_action_phase(g);
        break;
    case DEC_REMODEL_GAIN:
    case DEC_WORKSHOP:
        gain(g, g->cur, a, 0);
        LOG(g, "  %s gains %s\n", who, pile_name(g, a));
        goto_action_phase(g);
        break;
    default:
        break;
    }
}

// Auto-resolve every pending decision that has exactly one legal option.
static void game_autoresolve(Game* g) {
    uint8_t mask[NUM_ACTIONS];
    while (g->dec != DEC_NONE) {
        if (game_legal(g, mask) != 1) return;
        int a = 0;
        while (!mask[a]) a++;
        game_apply(g, a);
    }
}

// Apply an action, then advance to the next real decision.
// Returns 0 if the action was legal, 1 if it was illegal (and ignored).
static int game_step(Game* g, int a) {
    uint8_t mask[NUM_ACTIONS];
    if (g->dec == DEC_NONE) return 1;
    if (a < 0 || a >= NUM_ACTIONS) return 1;
    game_legal(g, mask);
    if (!mask[a]) return 1;
    game_apply(g, a);
    game_autoresolve(g);
    return 0;
}

static void game_init(Game* g, const uint8_t kingdom[10], uint64_t seed) {
    FILE* log = g->log;
    uint8_t log_hide = g->log_hide;
    const char* n0 = g->names[0] ? g->names[0] : "P0";
    const char* n1 = g->names[1] ? g->names[1] : "P1";
    memset(g, 0, sizeof(*g));
    g->log = log;
    g->log_hide = log_hide;
    g->names[0] = n0;
    g->names[1] = n1;
    g->rng = rng_seed(seed);

    memset(g->pile_of, -1, sizeof(g->pile_of));
    for (int i = 0; i < NUM_BASE_PILES; i++) g->pile_card[i] = (uint8_t)i;
    for (int i = 0; i < 10; i++) g->pile_card[NUM_BASE_PILES + i] = kingdom[i];
    for (int i = 0; i < NUM_PILES; i++) {
        const CardDef* d = &CARDS[g->pile_card[i]];
        g->pile_of[g->pile_card[i]] = (int8_t)i;
        g->cost[i] = d->cost;
        g->types[i] = d->types;
        g->coin_val[i] = d->coins;
        g->vp_val[i] = d->vp;
        g->supply[i] = 10;  // kingdom piles (no Victory kingdom cards here)
    }
    // 2-player supply sizes
    g->supply[COPPER] = 60 - 7 * 2;
    g->supply[SILVER] = 40;
    g->supply[GOLD] = 30;
    g->supply[ESTATE] = 8;
    g->supply[DUCHY] = 8;
    g->supply[PROVINCE] = 8;
    g->supply[CURSE] = 10;

    for (int pl = 0; pl < 2; pl++) {
        Player* P = &g->p[pl];
        P->owned[COPPER] = 7; P->owned[ESTATE] = 3; P->owned_n = 10;
        P->discard[COPPER] = 7; P->discard[ESTATE] = 3; P->discard_n = 10;
        shuffle_discard(g, P);
        FILE* saved = g->log; g->log = NULL;  // don't log opening draws
        draw(g, pl, HAND_SIZE);
        g->log = saved;
    }
    g->first = (uint8_t)rng_below(&g->rng, 2);
    g->cur = g->first;
    g->winner = -1;
    LOG(g, "=== New game (seed %llu): %s goes first ===\n",
        (unsigned long long)seed, g->names[g->cur]);
    start_turn(g);
    game_autoresolve(g);
}
