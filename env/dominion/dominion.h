// dominion.h — 2-player Dominion engine (2nd edition rules), single header.
//
// Design:
//  - Zero allocation. A Game is a fixed-size struct; reset is game_init().
//  - Every 2nd-edition base-set card has a global CardId (CARDS[]). Inside a
//    game, cards are identified by their SUPPLY PILE index (0..NUM_PILES-1):
//    piles 0..6 are always Copper..Curse (pile == CardId), piles 7..16 are the
//    kingdom. pile_card[] / pile_of[] translate. The RL env exposes CardIds.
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
#include <stdlib.h>
#include <string.h>

// ---------------------------------------------------------------------------
// Cards
// ---------------------------------------------------------------------------
// 2nd edition base set: 7 basic cards + 26 kingdom cards (alphabetical).
// The order is part of the RL network layout — append only, never reorder.
enum CardId {
    COPPER, SILVER, GOLD, ESTATE, DUCHY, PROVINCE, CURSE,
    ARTISAN, BANDIT, BUREAUCRAT, CELLAR, CHAPEL, COUNCIL_ROOM, FESTIVAL, GARDENS,
    HARBINGER, LABORATORY, LIBRARY, MARKET, MERCHANT, MILITIA, MINE, MOAT,
    MONEYLENDER, POACHER, REMODEL, SENTRY, SMITHY, THRONE_ROOM, VASSAL, VILLAGE,
    WITCH, WORKSHOP,
    NUM_CARDS
};

enum { T_TREASURE = 1, T_VICTORY = 2, T_CURSE = 4, T_ACTION = 8, T_ATTACK = 16, T_REACTION = 32 };

typedef struct {
    const char* name;
    uint8_t cost;
    uint8_t types;
    int8_t coins;  // treasure value
    int8_t vp;
    uint8_t impl;  // rules implemented in this engine
} CardDef;

#define A T_ACTION
static const CardDef CARDS[NUM_CARDS] = {
    [COPPER]       = {"Copper",       0, T_TREASURE, 1, 0, 1},
    [SILVER]       = {"Silver",       3, T_TREASURE, 2, 0, 1},
    [GOLD]         = {"Gold",         6, T_TREASURE, 3, 0, 1},
    [ESTATE]       = {"Estate",       2, T_VICTORY,  0, 1, 1},
    [DUCHY]        = {"Duchy",        5, T_VICTORY,  0, 3, 1},
    [PROVINCE]     = {"Province",     8, T_VICTORY,  0, 6, 1},
    [CURSE]        = {"Curse",        0, T_CURSE,    0, -1, 1},
    [ARTISAN]      = {"Artisan",      6, A, 0, 0, 1},
    [BANDIT]       = {"Bandit",       5, A | T_ATTACK, 0, 0, 1},
    [BUREAUCRAT]   = {"Bureaucrat",   4, A | T_ATTACK, 0, 0, 1},
    [CELLAR]       = {"Cellar",       2, A, 0, 0, 1},
    [CHAPEL]       = {"Chapel",       2, A, 0, 0, 1},
    [COUNCIL_ROOM] = {"Council Room", 5, A, 0, 0, 1},
    [FESTIVAL]     = {"Festival",     5, A, 0, 0, 1},
    [GARDENS]      = {"Gardens",      4, T_VICTORY, 0, 0, 1},
    [HARBINGER]    = {"Harbinger",    3, A, 0, 0, 1},
    [LABORATORY]   = {"Laboratory",   5, A, 0, 0, 1},
    [LIBRARY]      = {"Library",      5, A, 0, 0, 1},
    [MARKET]       = {"Market",       5, A, 0, 0, 1},
    [MERCHANT]     = {"Merchant",     3, A, 0, 0, 1},
    [MILITIA]      = {"Militia",      4, A | T_ATTACK, 0, 0, 1},
    [MINE]         = {"Mine",         5, A, 0, 0, 1},
    [MOAT]         = {"Moat",         2, A | T_REACTION, 0, 0, 1},
    [MONEYLENDER]  = {"Moneylender",  4, A, 0, 0, 1},
    [POACHER]      = {"Poacher",      4, A, 0, 0, 1},
    [REMODEL]      = {"Remodel",      4, A, 0, 0, 1},
    [SENTRY]       = {"Sentry",       5, A, 0, 0, 1},
    [SMITHY]       = {"Smithy",       4, A, 0, 0, 1},
    [THRONE_ROOM]  = {"Throne Room",  4, A, 0, 0, 1},
    [VASSAL]       = {"Vassal",       3, A, 0, 0, 1},
    [VILLAGE]      = {"Village",      3, A, 0, 0, 1},
    [WITCH]        = {"Witch",        5, A | T_ATTACK, 0, 0, 1},
    [WORKSHOP]     = {"Workshop",     3, A, 0, 0, 1},
};
#undef A

// Recommended kingdoms (2nd edition). Pile order within a kingdom is fixed.
typedef struct { const char* name; uint8_t cards[10]; } KingdomDef;
enum { K_FIRST_GAME, K_DECK_TOP, K_ENGINE_TEST, K_SIZE_DISTORTION, K_SLEIGHT_OF_HAND,
       K_IMPROVEMENTS, K_SILVER_GOLD, K_KAMDYN, NUM_KINGDOMS };  // append only (config uses indices)
static const KingdomDef KINGDOMS[NUM_KINGDOMS] = {
    [K_FIRST_GAME] = {"First Game", {CELLAR, MARKET, MERCHANT, MILITIA, MINE, MOAT, REMODEL, SMITHY, VILLAGE, WORKSHOP}},
    [K_DECK_TOP]   = {"Deck Top", {ARTISAN, BUREAUCRAT, COUNCIL_ROOM, FESTIVAL, HARBINGER, LABORATORY,
                                   MONEYLENDER, SENTRY, VASSAL, VILLAGE}},
    // Custom positive control (not a recommended set): no terminal draw, so Big Money
    // is weak; Lab/Market/Festival + Copper trashing should win.
    [K_ENGINE_TEST] = {"Engine Test", {CELLAR, FESTIVAL, HARBINGER, LABORATORY, MARKET, MERCHANT,
                                       MONEYLENDER, REMODEL, SENTRY, VILLAGE}},
    // The other 2nd-edition recommended sets (TODO: verify lists against the rulebook).
    [K_SIZE_DISTORTION] = {"Size Distortion", {ARTISAN, BANDIT, BUREAUCRAT, CHAPEL, FESTIVAL, GARDENS,
                                               SENTRY, THRONE_ROOM, WITCH, WORKSHOP}},
    [K_SLEIGHT_OF_HAND] = {"Sleight of Hand", {CELLAR, COUNCIL_ROOM, FESTIVAL, GARDENS, LIBRARY, HARBINGER,
                                               MILITIA, POACHER, SMITHY, THRONE_ROOM}},
    [K_IMPROVEMENTS]    = {"Improvements", {ARTISAN, CELLAR, MARKET, MERCHANT, MINE, MOAT, MONEYLENDER,
                                            POACHER, REMODEL, WITCH}},
    [K_SILVER_GOLD]     = {"Silver & Gold", {BANDIT, BUREAUCRAT, CHAPEL, HARBINGER, LABORATORY, MERCHANT,
                                             MINE, MONEYLENDER, THRONE_ROOM, VASSAL}},
    // Designed by Kamdyn (2026-12-07) to have obviously strong engine cards: Chapel to thin,
    // Village/Festival + Smithy/Council Room, Throne Room, Lab, Market for +Buy.
    [K_KAMDYN]          = {"Kamdyn's Engine", {CELLAR, CHAPEL, COUNCIL_ROOM, FESTIVAL, LABORATORY, MARKET,
                                               SENTRY, SMITHY, THRONE_ROOM, VILLAGE}},
};
#define KINGDOM_FIRST_GAME (KINGDOMS[K_FIRST_GAME].cards)
#define KINGDOM_DECK_TOP (KINGDOMS[K_DECK_TOP].cards)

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
    DEC_ARTISAN_GAIN,  // gain a card costing <= 5 to hand
    DEC_ARTISAN_TOPDECK, // put a card from hand onto your deck (mandatory)
    DEC_BUREAUCRAT,    // (victim) put a Victory card from hand onto your deck
    DEC_HARBINGER,     // put a card from your discard onto your deck, or PASS
    DEC_MONEYLENDER,   // trash a Copper for +$3, or PASS
    DEC_SENTRY_TRASH,  // trash a looked-at card, or PASS (-> discard step)
    DEC_SENTRY_DISCARD,// discard a looked-at card, or PASS (-> put back)
    DEC_SENTRY_ORDER,  // choose which looked-at card goes on top
    DEC_VASSAL,        // play the discarded Action card, or PASS
    DEC_CHAPEL,        // trash a card from hand (up to 4 total), or PASS
    DEC_THRONE,        // choose an Action in hand to play twice, or PASS
    DEC_LIBRARY,       // set aside the drawn Action card, or PASS (keep it)
    DEC_POACHER,       // discard a card (ctx = how many still to discard)
    DEC_BANDIT,        // (victim) choose which revealed non-Copper Treasure to trash
    NUM_DECISIONS
};
#define MAX_DECISIONS 32  // reserved size of the decision one-hot in the RL observation

static const char* DECISION_NAMES[NUM_DECISIONS] = {
    "none", "action", "buy", "cellar", "militia",
    "mine_trash", "mine_gain", "remodel_trash", "remodel_gain", "workshop",
    "artisan_gain", "artisan_topdeck", "bureaucrat", "harbinger", "moneylender",
    "sentry_trash", "sentry_discard", "sentry_order", "vassal",
    "chapel", "throne", "library", "poacher", "bandit",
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
    // "Does it draw its whole deck?" A full-deck turn: when the Buy phase starts, every
    // card the player owns is in hand or in play (draw pile empty, and nothing in the
    // discard pile except cards discarded this turn). Decks of 5 or fewer cards don't count.
    uint16_t full_turns;            // full-deck turns this game
    uint16_t first_full_turn;       // 1-based turn of the first one (0 = never)
    uint16_t first_full_owned;      // deck size at that turn
    uint16_t turns_after_full;      // turns from the first full-deck turn on (inclusive)
    uint16_t vp_buys_after_full;    // Victory cards bought in those turns
    uint16_t prov_buys_after_full;  // Provinces bought in those turns
    uint16_t multi_vp_after_full;   // ... those turns with 2+ Victory cards bought
    uint16_t multi_prov_after_full; // ... those turns with 2+ Provinces bought
    uint16_t multi_prov_turns;      // turns with 2+ Provinces bought (whole game)
    uint16_t turn_old_discard;      // scratch: discard-pile cards from before this turn
    uint8_t turn_full, turn_vp_buys, turn_prov_buys;  // scratch: this turn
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
    uint16_t known_top;              // top cards of the draw pile this player knows
    uint16_t public_top;             // top cards the OPPONENT knows (e.g. Bureaucrat)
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
    uint8_t aside[2];     // cards being looked at / revealed (aside[0] was on top):
    uint8_t aside_n;      //   Sentry (private), Bandit (public, victim's), Library (drawn Action)
    uint8_t aside_owner;  // whose cards are in aside[]
    uint8_t aside_public; // 1 = both players can see them
    uint8_t setaside[NUM_PILES];  // Library: skipped Actions, discarded at the end
    uint8_t replay[16];   // Throne Room: cards to resolve again (stack)
    uint8_t replay_n;
    uint8_t vassal_card;  // Vassal: the discarded Action card that may be played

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
    const Player* P = &g->p[pl];
    int vp = 0;
    for (int i = 0; i < NUM_PILES; i++) vp += P->owned[i] * g->vp_val[i];
    int gardens = g->pile_of[GARDENS];
    if (gardens >= 0) vp += P->owned[gardens] * (P->owned_n / 10);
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
    P->stats.turn_old_discard = 0;  // the old discard pile is now in the draw pile
    P->known_top = P->public_top = 0;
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
        if (P->known_top) P->known_top--;
        if (P->public_top) P->public_top--;
        P->hand[c]++;
        P->hand_n++;
        if (!(g->log_hide >> pl & 1)) LOG(g, " %s", pile_name(g, c));
    }
    if (g->log_hide >> pl & 1) LOG(g, " (%d card%s)", drawn, drawn == 1 ? "" : "s");
    return drawn;
}

// Put card c on top of pl's draw pile. The owner always knows it; the
// opponent knows it only if `public` (otherwise their knowledge is covered up).
static inline void push_top(Player* P, int c, int public) {
    P->deck[P->deck_n++] = (uint8_t)c;
    P->deck_counts[c]++;
    P->known_top++;
    P->public_top = public ? P->public_top + 1 : 0;
}

// Take the top card of pl's draw pile (shuffling if needed). -1 if none.
static int take_top(Game* g, int pl) {
    Player* P = &g->p[pl];
    if (P->deck_n == 0) {
        if (P->discard_n == 0) return -1;
        shuffle_discard(g, P);
        LOG(g, " [shuffle]");
    }
    uint8_t c = P->deck[--P->deck_n];
    P->deck_counts[c]--;
    if (P->known_top) P->known_top--;
    if (P->public_top) P->public_top--;
    return c;
}

static inline void hand_to_top(Player* P, int c, int public) {
    P->hand[c]--; P->hand_n--;
    push_top(P, c, public);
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

enum { TO_DISCARD, TO_HAND, TO_DECK };
// Gain from supply to discard / hand / top of deck (publicly).
static inline void gain(Game* g, int pl, int c, int where) {
    Player* P = &g->p[pl];
    g->supply[c]--;
    P->owned[c]++; P->owned_n++;
    if (where == TO_HAND) { P->hand[c]++; P->hand_n++; }
    else if (where == TO_DECK) push_top(P, c, 1);
    else { P->discard[c]++; P->discard_n++; }
}

static inline int attack_blocked(Game* g, int v) {
    int moat = g->pile_of[MOAT];
    if (moat >= 0 && g->p[v].hand[moat]) {
        LOG(g, "  %s reveals Moat\n", g->names[v]);
        return 1;
    }
    return 0;
}

static inline int hand_has(const Game* g, const Player* P, int type) {
    for (int i = 0; i < NUM_PILES; i++) if (P->hand[i] && (g->types[i] & type)) return 1;
    return 0;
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

static void resolve_card(Game* g, int c);

static void goto_action_phase(Game* g) {
    g->dec_player = g->cur;
    if (g->replay_n) {  // Throne Room: resolve the card a second time
        int c = g->replay[--g->replay_n];
        Player* P = &g->p[g->cur];
        P->stats.actions_played++;
        P->stats.turn_actions++;
        LOG(g, "  %s plays %s again", g->names[g->cur], pile_name(g, c));
        resolve_card(g, c);
        return;
    }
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
    PlayerStats* S = &P->stats;
    if (!S->turn_full && P->deck_n == 0 && S->turn_old_discard == 0 && P->owned_n > HAND_SIZE) {
        S->turn_full = 1;
        S->full_turns++;
        if (!S->first_full_turn) { S->first_full_turn = P->turns + 1; S->first_full_owned = P->owned_n; }
    }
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
    if (S->turn_prov_buys >= 2) S->multi_prov_turns++;
    if (S->first_full_turn) {
        S->turns_after_full++;
        S->vp_buys_after_full += S->turn_vp_buys;
        S->prov_buys_after_full += S->turn_prov_buys;
        S->multi_vp_after_full += S->turn_vp_buys >= 2;
        S->multi_prov_after_full += S->turn_prov_buys >= 2;
    }
    S->turn_full = S->turn_vp_buys = S->turn_prov_buys = 0;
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
    g->replay_n = 0;
    Player* P = &g->p[g->cur];
    P->stats.turn_old_discard = P->discard_n;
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

static inline void set_dec(Game* g, int dec, int player) {
    g->dec = (uint8_t)dec;
    g->dec_player = (uint8_t)player;
}

static void sentry_put_back(Game* g);
static void artisan_topdeck(Game* g);
static void library_continue(Game* g);
static void bandit_finish(Game* g);

// Resolve the effect of Action card c (already moved into play).
static void resolve_card(Game* g, int c) {
    Player* P = &g->p[g->cur];
    const int me = g->cur, opp = g->cur ^ 1;
    int drawn = 0;
    switch (g->pile_card[c]) {
    case CELLAR:
        g->actions += 1;
        LOG(g, "\n");
        g->ctx = 0;
        if (P->hand_n > 0) { set_dec(g, DEC_CELLAR, me); return; }
        break;
    case MARKET:
        LOG(g, ", draws:"); drawn = draw(g, me, 1); LOG(g, "\n");
        g->actions += 1; g->buys += 1; g->coins += 1;
        break;
    case MERCHANT:
        LOG(g, ", draws:"); drawn = draw(g, me, 1); LOG(g, "\n");
        g->actions += 1; g->merchants++;
        break;
    case MILITIA:
        g->coins += 2;
        LOG(g, "\n");
        if (!attack_blocked(g, opp) && g->p[opp].hand_n > 3) { set_dec(g, DEC_MILITIA, opp); return; }
        break;
    case MINE:
        LOG(g, "\n");
        if (hand_has(g, P, T_TREASURE)) { set_dec(g, DEC_MINE_TRASH, me); return; }
        break;
    case MOAT:
        LOG(g, ", draws:"); drawn = draw(g, me, 2); LOG(g, "\n");
        break;
    case REMODEL:
        LOG(g, "\n");
        if (P->hand_n > 0) { set_dec(g, DEC_REMODEL_TRASH, me); return; }
        break;
    case SMITHY:
        LOG(g, ", draws:"); drawn = draw(g, me, 3); LOG(g, "\n");
        break;
    case VILLAGE:
        LOG(g, ", draws:"); drawn = draw(g, me, 1); LOG(g, "\n");
        g->actions += 2;
        break;
    case WORKSHOP:
        LOG(g, "\n");
        g->ctx = 4;
        if (any_gainable(g, 4, 0)) { set_dec(g, DEC_WORKSHOP, me); return; }
        break;

    // --- Deck Top ---
    case ARTISAN:
        LOG(g, "\n");
        g->ctx = 5;
        if (any_gainable(g, 5, 0)) { set_dec(g, DEC_ARTISAN_GAIN, me); return; }
        artisan_topdeck(g);
        return;
    case BUREAUCRAT: {
        LOG(g, "\n");
        int silver = g->pile_of[SILVER];
        if (g->supply[silver]) {
            gain(g, me, silver, TO_DECK);
            LOG(g, "  %s gains Silver onto their deck\n", g->names[me]);
        }
        if (!attack_blocked(g, opp)) {
            if (hand_has(g, &g->p[opp], T_VICTORY)) { set_dec(g, DEC_BUREAUCRAT, opp); return; }
            LOG(g, "  %s reveals a hand with no Victory cards\n", g->names[opp]);
        }
        break;
    }
    case COUNCIL_ROOM:
        LOG(g, ", draws:"); drawn = draw(g, me, 4); LOG(g, "\n");
        g->buys += 1;
        LOG(g, "  %s draws:", g->names[opp]); draw(g, opp, 1); LOG(g, "\n");
        break;
    case FESTIVAL:
        LOG(g, "\n");
        g->actions += 2; g->buys += 1; g->coins += 2;
        break;
    case HARBINGER:
        LOG(g, ", draws:"); drawn = draw(g, me, 1); LOG(g, "\n");
        g->actions += 1;
        if (P->discard_n > 0) {
            P->stats.cards_drawn_actions += drawn;
            P->stats.turn_drawn += drawn;
            set_dec(g, DEC_HARBINGER, me);
            return;
        }
        break;
    case LABORATORY:
        LOG(g, ", draws:"); drawn = draw(g, me, 2); LOG(g, "\n");
        g->actions += 1;
        break;
    case MONEYLENDER:
        LOG(g, "\n");
        if (P->hand[COPPER]) { set_dec(g, DEC_MONEYLENDER, me); return; }
        break;
    case SENTRY: {
        LOG(g, ", draws:"); drawn = draw(g, me, 1); LOG(g, "\n");
        g->actions += 1;
        P->stats.cards_drawn_actions += drawn;
        P->stats.turn_drawn += drawn;
        g->aside_n = 0;
        g->aside_owner = (uint8_t)me;
        g->aside_public = 0;
        for (int k = 0; k < 2; k++) {
            int t = take_top(g, me);
            if (t < 0) break;
            g->aside[g->aside_n++] = (uint8_t)t;
        }
        if (g->log) {
            fprintf(g->log, "  %s looks at", g->names[me]);
            if (g->log_hide >> me & 1) fprintf(g->log, " %d card(s)", g->aside_n);
            else for (int k = 0; k < g->aside_n; k++) fprintf(g->log, " %s", pile_name(g, g->aside[k]));
            fprintf(g->log, "\n");
        }
        if (g->aside_n) { set_dec(g, DEC_SENTRY_TRASH, me); return; }
        goto_action_phase(g);
        return;
    }
    // --- rest of the base set ---
    case CHAPEL:
        LOG(g, "\n");
        g->ctx = 0;
        if (P->hand_n > 0) { set_dec(g, DEC_CHAPEL, me); return; }
        break;
    case WITCH: {
        LOG(g, ", draws:"); drawn = draw(g, me, 2); LOG(g, "\n");
        int curse = g->pile_of[CURSE];
        if (!attack_blocked(g, opp) && g->supply[curse]) {
            gain(g, opp, curse, TO_DISCARD);
            LOG(g, "  %s gains a Curse\n", g->names[opp]);
        }
        break;
    }
    case THRONE_ROOM:
        LOG(g, "\n");
        if (hand_has(g, P, T_ACTION)) { set_dec(g, DEC_THRONE, me); return; }
        break;
    case POACHER: {
        LOG(g, ", draws:"); drawn = draw(g, me, 1); LOG(g, "\n");
        g->actions += 1; g->coins += 1;
        int n = empty_piles(g);
        if (n > P->hand_n) n = P->hand_n;
        if (n > 0) {
            P->stats.cards_drawn_actions += drawn;
            P->stats.turn_drawn += drawn;
            g->ctx = (uint8_t)n;
            set_dec(g, DEC_POACHER, me);
            return;
        }
        break;
    }
    case LIBRARY:
        LOG(g, "\n");
        library_continue(g);
        return;
    case BANDIT: {
        LOG(g, "\n");
        int gold = g->pile_of[GOLD];
        if (g->supply[gold]) { gain(g, me, gold, TO_DISCARD); LOG(g, "  %s gains a Gold\n", g->names[me]); }
        if (attack_blocked(g, opp)) break;
        g->aside_n = 0;
        g->aside_owner = (uint8_t)opp;
        g->aside_public = 1;
        for (int k = 0; k < 2; k++) {
            int t = take_top(g, opp);
            if (t < 0) break;
            g->aside[g->aside_n++] = (uint8_t)t;
        }
        if (g->log) {
            fprintf(g->log, "  %s reveals", g->names[opp]);
            for (int k = 0; k < g->aside_n; k++) fprintf(g->log, " %s", pile_name(g, g->aside[k]));
            fprintf(g->log, "\n");
        }
        for (int k = 0; k < g->aside_n; k++) {
            int t = g->aside[k];
            if (is_treasure(g, t) && g->pile_card[t] != COPPER) { set_dec(g, DEC_BANDIT, opp); return; }
        }
        bandit_finish(g);
        return;
    }
    case GARDENS:
        break;
    case VASSAL: {
        g->coins += 2;
        LOG(g, ", discards top card:");
        int t = take_top(g, me);
        if (t < 0) { LOG(g, " (none)\n"); break; }
        P->discard[t]++; P->discard_n++;
        LOG(g, " %s\n", pile_name(g, t));
        if (is_action(g, t)) {
            g->vassal_card = (uint8_t)t;
            set_dec(g, DEC_VASSAL, me);
            return;
        }
        break;
    }
    default:
        LOG(g, " (no effect)\n");
        break;
    }
    P->stats.cards_drawn_actions += drawn;
    P->stats.turn_drawn += drawn;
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
    resolve_card(g, c);
}

// Vassal: play card c from the discard pile without using an Action.
static void play_from_discard(Game* g, int c) {
    Player* P = &g->p[g->cur];
    P->discard[c]--; P->discard_n--;
    P->play[c]++;
    P->stats.actions_played++;
    P->stats.turn_actions++;
    LOG(g, "  %s plays %s (Vassal)", g->names[g->cur], pile_name(g, c));
    resolve_card(g, c);
}

// Library: draw until 7 in hand, offering to skip each Action card drawn.
static void library_continue(Game* g) {
    Player* P = &g->p[g->cur];
    while (P->hand_n < 7) {
        int c = take_top(g, g->cur);
        if (c < 0) break;
        if (is_action(g, c)) {
            g->aside[0] = (uint8_t)c;
            g->aside_n = 1;
            g->aside_owner = g->cur;
            g->aside_public = 0;
            set_dec(g, DEC_LIBRARY, g->cur);
            return;
        }
        P->hand[c]++; P->hand_n++;
        P->stats.cards_drawn_actions++;
        P->stats.turn_drawn++;
        if (g->log_hide >> g->cur & 1) LOG(g, "  %s draws a card\n", g->names[g->cur]);
        else LOG(g, "  %s draws %s\n", g->names[g->cur], pile_name(g, c));
    }
    for (int i = 0; i < NUM_PILES; i++) {
        P->discard[i] += g->setaside[i];
        P->discard_n += g->setaside[i];
        g->setaside[i] = 0;
    }
    goto_action_phase(g);
}

// Bandit: victim discards whatever is left of the revealed cards.
static void bandit_finish(Game* g) {
    Player* V = &g->p[g->aside_owner];
    for (int k = 0; k < g->aside_n; k++) { V->discard[g->aside[k]]++; V->discard_n++; }
    g->aside_n = 0;
    goto_action_phase(g);
}

static void artisan_topdeck(Game* g) {
    if (g->p[g->cur].hand_n > 0) set_dec(g, DEC_ARTISAN_TOPDECK, g->cur);
    else goto_action_phase(g);
}

static void aside_remove(Game* g, int c) {
    int k = g->aside[0] == c ? 0 : 1;
    if (k == 0 && g->aside_n == 2) g->aside[0] = g->aside[1];
    g->aside_n--;
}

// Sentry: put the remaining looked-at cards back (asking for order if it matters).
static void sentry_put_back(Game* g) {
    Player* P = &g->p[g->cur];
    if (g->aside_n == 2 && g->aside[0] != g->aside[1]) { set_dec(g, DEC_SENTRY_ORDER, g->cur); return; }
    for (int k = g->aside_n - 1; k >= 0; k--) push_top(P, g->aside[k], 0);
    if (g->aside_n) LOG(g, "  %s puts %d card(s) back\n", g->names[g->cur], g->aside_n);
    g->aside_n = 0;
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
    case DEC_ARTISAN_GAIN:
        for (int i = 0; i < NUM_PILES; i++)
            if (g->supply[i] && g->cost[i] <= g->ctx) { mask[i] = 1; n++; }
        break;
    case DEC_ARTISAN_TOPDECK:
        for (int i = 0; i < NUM_PILES; i++) if (P->hand[i]) { mask[i] = 1; n++; }
        break;
    case DEC_BUREAUCRAT:
        for (int i = 0; i < NUM_PILES; i++)
            if (P->hand[i] && (g->types[i] & T_VICTORY)) { mask[i] = 1; n++; }
        break;
    case DEC_HARBINGER:
        mask[ACT_PASS] = 1; n = 1;
        for (int i = 0; i < NUM_PILES; i++) if (P->discard[i]) { mask[i] = 1; n++; }
        break;
    case DEC_MONEYLENDER:
        mask[ACT_PASS] = 1; n = 1;
        if (P->hand[COPPER]) { mask[COPPER] = 1; n++; }
        break;
    case DEC_SENTRY_TRASH:
    case DEC_SENTRY_DISCARD:
        mask[ACT_PASS] = 1; n = 1;
        for (int k = 0; k < g->aside_n; k++)
            if (!mask[g->aside[k]]) { mask[g->aside[k]] = 1; n++; }
        break;
    case DEC_SENTRY_ORDER:  // choose the card that ends up on top
        for (int k = 0; k < g->aside_n; k++)
            if (!mask[g->aside[k]]) { mask[g->aside[k]] = 1; n++; }
        break;
    case DEC_VASSAL:
        mask[ACT_PASS] = 1; n = 1;
        if (P->discard[g->vassal_card]) { mask[g->vassal_card] = 1; n++; }
        break;
    case DEC_CHAPEL:
        mask[ACT_PASS] = 1; n = 1;
        for (int i = 0; i < NUM_PILES; i++) if (P->hand[i]) { mask[i] = 1; n++; }
        break;
    case DEC_THRONE:
        mask[ACT_PASS] = 1; n = 1;
        for (int i = 0; i < NUM_PILES; i++) if (P->hand[i] && is_action(g, i)) { mask[i] = 1; n++; }
        break;
    case DEC_LIBRARY:
        mask[ACT_PASS] = 1; mask[g->aside[0]] = 1; n = 2;
        break;
    case DEC_POACHER:
        for (int i = 0; i < NUM_PILES; i++) if (P->hand[i]) { mask[i] = 1; n++; }
        break;
    case DEC_BANDIT:
        for (int k = 0; k < g->aside_n; k++) {
            int t = g->aside[k];
            if (is_treasure(g, t) && g->pile_card[t] != COPPER && !mask[t]) { mask[t] = 1; n++; }
        }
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
        if (g->types[a] & T_VICTORY) g->p[g->cur].stats.turn_vp_buys++;
        if (g->pile_card[a] == PROVINCE) g->p[g->cur].stats.turn_prov_buys++;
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
        gain(g, g->cur, a, TO_HAND);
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
        gain(g, g->cur, a, TO_DISCARD);
        LOG(g, "  %s gains %s\n", who, pile_name(g, a));
        goto_action_phase(g);
        break;
    case DEC_ARTISAN_GAIN:
        gain(g, g->cur, a, TO_HAND);
        LOG(g, "  %s gains %s to hand\n", who, pile_name(g, a));
        artisan_topdeck(g);
        break;
    case DEC_ARTISAN_TOPDECK:
        hand_to_top(P, a, 0);
        if (g->log_hide >> g->dec_player & 1) LOG(g, "  %s puts a card onto their deck\n", who);
        else LOG(g, "  %s puts %s onto their deck\n", who, pile_name(g, a));
        goto_action_phase(g);
        break;
    case DEC_BUREAUCRAT:
        hand_to_top(P, a, 1);  // revealed: public
        LOG(g, "  %s puts %s onto their deck\n", who, pile_name(g, a));
        goto_action_phase(g);  // back to attacker
        break;
    case DEC_HARBINGER:
        if (a != ACT_PASS) {
            P->discard[a]--; P->discard_n--;
            push_top(P, a, 0);
            LOG(g, "  %s puts %s from discard onto their deck\n", who, pile_name(g, a));
        }
        goto_action_phase(g);
        break;
    case DEC_MONEYLENDER:
        if (a != ACT_PASS) {
            trash_from_hand(g, P, a);
            g->coins += 3;
            LOG(g, "  %s trashes Copper for +$3\n", who);
        }
        goto_action_phase(g);
        break;
    case DEC_SENTRY_TRASH:
        if (a == ACT_PASS) { g->dec = DEC_SENTRY_DISCARD; break; }
        aside_remove(g, a);
        P->owned[a]--; P->owned_n--;
        g->trash[a]++;
        LOG(g, "  %s trashes %s\n", who, pile_name(g, a));
        if (!g->aside_n) goto_action_phase(g);
        break;
    case DEC_SENTRY_DISCARD:
        if (a == ACT_PASS) { sentry_put_back(g); break; }
        aside_remove(g, a);
        P->discard[a]++; P->discard_n++;
        LOG(g, "  %s discards %s\n", who, pile_name(g, a));
        if (!g->aside_n) goto_action_phase(g);
        break;
    case DEC_SENTRY_ORDER: {
        int other = g->aside[0] == a ? g->aside[1] : g->aside[0];
        push_top(P, other, 0);
        push_top(P, a, 0);
        g->aside_n = 0;
        LOG(g, "  %s puts 2 cards back\n", who);
        goto_action_phase(g);
        break;
    }
    case DEC_VASSAL:
        if (a == ACT_PASS) goto_action_phase(g);
        else play_from_discard(g, a);
        break;
    case DEC_CHAPEL:
        if (a == ACT_PASS) { goto_action_phase(g); break; }
        trash_from_hand(g, P, a);
        LOG(g, "  %s trashes %s\n", who, pile_name(g, a));
        if (++g->ctx >= 4 || P->hand_n == 0) goto_action_phase(g);
        break;
    case DEC_THRONE:
        if (a == ACT_PASS) { goto_action_phase(g); break; }
        P->hand[a]--; P->hand_n--;
        P->play[a]++;
        P->stats.actions_played++;
        P->stats.turn_actions++;
        g->replay[g->replay_n++] = (uint8_t)a;
        LOG(g, "  %s plays %s (Throne Room)", who, pile_name(g, a));
        resolve_card(g, a);
        break;
    case DEC_LIBRARY: {
        int c = g->aside[0];
        g->aside_n = 0;
        if (a == ACT_PASS) {
            P->hand[c]++; P->hand_n++;
            P->stats.cards_drawn_actions++;
            P->stats.turn_drawn++;
            LOG(g, "  %s keeps %s\n", who, pile_name(g, c));
        } else {
            g->setaside[c]++;
            LOG(g, "  %s sets aside %s\n", who, pile_name(g, c));
        }
        library_continue(g);
        break;
    }
    case DEC_POACHER:
        hand_to_discard(P, a);
        LOG(g, "  %s discards %s\n", who, pile_name(g, a));
        if (--g->ctx == 0 || P->hand_n == 0) { g->ctx = 0; goto_action_phase(g); }
        break;
    case DEC_BANDIT:
        aside_remove(g, a);
        P->owned[a]--; P->owned_n--;
        g->trash[a]++;
        LOG(g, "  %s trashes %s\n", who, pile_name(g, a));
        bandit_finish(g);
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
        g->supply[i] = (d->types & T_VICTORY) ? 8 : 10;  // 2p: Victory kingdom piles have 8
        if (!d->impl) {
            fprintf(stderr, "dominion: card %s is not implemented yet\n", d->name);
            abort();
        }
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
