// test_rules.c — rules scenarios + randomized invariant fuzzing.
// Each scenario builds an exact hand/deck, plays it out, and checks the result
// against the card text. Read these to verify the rules.
#include <stdlib.h>
#include "dominion.h"
#include "bots.h"

static int failures = 0, checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define END -1

// Supply pile numbers (= what the engine's actions refer to) in each kingdom.
enum { P_CELLAR = NUM_BASE_PILES, P_MARKET, P_MERCHANT, P_MILITIA, P_MINE, P_MOAT, P_REMODEL,
       P_SMITHY, P_VILLAGE, P_WORKSHOP };
enum { D_ARTISAN = NUM_BASE_PILES, D_BUREAUCRAT, D_COUNCIL_ROOM, D_FESTIVAL, D_HARBINGER,
       D_LABORATORY, D_MONEYLENDER, D_SENTRY, D_VASSAL, D_VILLAGE };

// Replace player pl's zones. deck[] is in DRAW order (first listed = drawn first).
static void set_player(Game* g, int pl, const int* hand, const int* deck, const int* discard) {
    Player* P = &g->p[pl];
    memset(P->hand, 0, sizeof P->hand); P->hand_n = 0;
    memset(P->discard, 0, sizeof P->discard); P->discard_n = 0;
    memset(P->play, 0, sizeof P->play);
    memset(P->deck_counts, 0, sizeof P->deck_counts); P->deck_n = 0;
    for (const int* c = hand; *c != END; c++) { P->hand[*c]++; P->hand_n++; }
    for (const int* c = discard; c && *c != END; c++) { P->discard[*c]++; P->discard_n++; }
    int n = 0;
    while (deck && deck[n] != END) n++;
    for (int i = 0; i < n; i++) {  // top of deck = last array slot
        P->deck[i] = (uint8_t)deck[n - 1 - i];
        P->deck_counts[deck[n - 1 - i]]++;
    }
    P->deck_n = (uint16_t)n;
    P->owned_n = 0;
    for (int i = 0; i < NUM_PILES; i++) {
        P->owned[i] = P->hand[i] + P->discard[i] + P->deck_counts[i];
        P->owned_n += P->owned[i];
    }
}

// Fresh game, then make it player `cur`'s turn with the given setup.
static void scenario_k(Game* g, const uint8_t* kingdom, int cur, const int* hand, const int* deck,
                       const int* opp_hand) {
    g->log = getenv("VERBOSE") ? stdout : NULL;
    g->names[0] = "P0"; g->names[1] = "P1";
    game_init(g, kingdom, 1);
    static const int five_coppers[] = {COPPER, COPPER, COPPER, COPPER, COPPER, END};
    set_player(g, cur, hand, deck, NULL);
    set_player(g, cur ^ 1, opp_hand ? opp_hand : five_coppers, NULL, NULL);
    g->cur = (uint8_t)cur;
    g->first = (uint8_t)cur;
    start_turn(g);
    game_autoresolve(g);
}
#define scenario(g, ...) scenario_k(g, KINGDOM_FIRST_GAME, __VA_ARGS__)
#define scenario_dt(g, ...) scenario_k(g, KINGDOM_DECK_TOP, __VA_ARGS__)

// Cards held this turn: hand + in play (treasures move to play automatically).
static int held(const Game* g, int pl) {
    int n = g->p[pl].hand_n;
    for (int i = 0; i < NUM_PILES; i++) n += g->p[pl].play[i];
    return n;
}

static int step(Game* g, int a) {
    int bad = game_step(g, a);
    if (bad) fprintf(stderr, "  illegal action %d in %s\n", a, DECISION_NAMES[g->dec]);
    return bad;
}

// ---------------------------------------------------------------------------
static void test_setup(void) {
    Game g = {0};
    game_init(&g, KINGDOM_FIRST_GAME, 42);
    // Basic cards always sit in piles 0..6; kingdom piles follow the kingdom's order.
    for (int c = 0; c < NUM_BASE_PILES; c++) CHECK(g.pile_of[c] == c);
    for (int k = 0; k < 10; k++) CHECK(g.pile_of[KINGDOM_FIRST_GAME[k]] == P_CELLAR + k);
    Game d = {0};
    game_init(&d, KINGDOM_DECK_TOP, 42);
    for (int k = 0; k < 10; k++) CHECK(d.pile_of[KINGDOM_DECK_TOP[k]] == D_ARTISAN + k);
    CHECK(g.pile_of[LABORATORY] == -1 && d.pile_of[SMITHY] == -1);
    CHECK(g.supply[COPPER] == 46 && g.supply[SILVER] == 40 && g.supply[GOLD] == 30);
    CHECK(g.supply[ESTATE] == 8 && g.supply[DUCHY] == 8 && g.supply[PROVINCE] == 8);
    CHECK(g.supply[CURSE] == 10 && g.supply[g.pile_of[SMITHY]] == 10);
    for (int p = 0; p < 2; p++) {
        CHECK(g.p[p].owned[COPPER] == 7 && g.p[p].owned[ESTATE] == 3);
        CHECK(held(&g, p) == 5 && g.p[p].deck_n == 5);
    }
    CHECK(g.dec == DEC_BUY);  // opening hands have no Actions
}

static void test_smithy(void) {
    Game g = {0};
    int hand[] = {P_SMITHY, COPPER, COPPER, COPPER, ESTATE, END};
    int deck[] = {SILVER, GOLD, COPPER, ESTATE, END};
    scenario(&g, 0, hand, deck, NULL);
    CHECK(g.dec == DEC_ACTION);
    step(&g, g.pile_of[SMITHY]);
    CHECK(held(&g, 0) == 8);            // Smithy in play + 4 left + 3 drawn
    CHECK(g.p[0].deck_n == 1);          // Estate still on deck
    CHECK(g.dec == DEC_BUY);            // no actions left
    CHECK(g.coins == 4 + 2 + 3);        // 4 Copper, Silver, Gold
}

static void test_village_double_smithy(void) {
    Game g = {0};
    int V = P_VILLAGE, S = P_SMITHY;
    int hand[] = {V, S, S, ESTATE, ESTATE, END};
    int deck[] = {COPPER, COPPER, COPPER, COPPER, COPPER, COPPER, COPPER, COPPER, END};
    scenario(&g, 0, hand, deck, NULL);
    step(&g, V);
    CHECK(g.actions == 2 && g.p[0].hand_n == 5);
    step(&g, S);
    CHECK(g.actions == 1);
    step(&g, S);
    CHECK(g.actions == 0 && g.dec == DEC_BUY);
    CHECK(g.coins == 7);                // 1 + 3 + 3 Coppers drawn
    CHECK(g.p[0].stats.turn_actions == 3);
}

static void test_market_multi_buy(void) {
    Game g = {0};
    int M = P_MARKET;
    scenario(&g, 0, (int[]){P_MARKET, P_MARKET, COPPER, COPPER, COPPER, END},
             (int[]){COPPER, COPPER, END}, NULL);
    step(&g, M);
    step(&g, M);
    CHECK(g.buys == 3);
    CHECK(g.coins == 2 + 5);            // +$1 x2, five Coppers
    CHECK(g.dec == DEC_BUY);
    step(&g, SILVER);
    CHECK(g.dec == DEC_BUY && g.buys == 2 && g.coins == 4);
    step(&g, g.pile_of[SMITHY]);
    CHECK(g.dec == DEC_BUY && g.buys == 1 && g.coins == 0);  // Copper/Curse still buyable at $0
    CHECK(g.p[0].owned[SILVER] == 1 && g.p[0].owned[g.pile_of[SMITHY]] == 1);
    step(&g, ACT_PASS);
    CHECK(g.cur == 1);                  // turn passed
}

static void test_merchant(void) {
    Game g = {0};
    int Me = P_MERCHANT;
    scenario(&g, 0, (int[]){Me, Me, SILVER, SILVER, COPPER, END}, (int[]){COPPER, COPPER, END}, NULL);
    step(&g, Me);
    step(&g, Me);
    CHECK(g.dec == DEC_BUY);
    CHECK(g.coins == 2 * 2 + 3 + 2);    // 2 Silver, 3 Copper, +$1 per Merchant (first Silver only)

    scenario(&g, 0, (int[]){Me, COPPER, COPPER, COPPER, COPPER, END}, (int[]){GOLD, END}, NULL);
    step(&g, Me);
    CHECK(g.coins == 4 + 3);            // no Silver -> no bonus
}

static void test_militia(void) {
    Game g = {0};
    int Mi = P_MILITIA, Mo = P_MOAT;
    int attacker[] = {Mi, COPPER, COPPER, COPPER, COPPER, END};

    // Victim with 5 cards must discard 2, and chooses which.
    scenario(&g, 0, attacker, NULL, (int[]){COPPER, COPPER, ESTATE, ESTATE, SILVER, END});
    step(&g, Mi);
    CHECK(g.dec == DEC_MILITIA && g.dec_player == 1);
    step(&g, ESTATE);
    CHECK(g.dec == DEC_MILITIA && g.dec_player == 1);
    step(&g, ESTATE);
    CHECK(g.p[1].hand_n == 3 && g.p[1].hand[SILVER] == 1 && g.p[1].hand[COPPER] == 2);
    CHECK(g.dec == DEC_BUY && g.dec_player == 0);
    CHECK(g.coins == 4 + 2);

    // Moat in hand: unaffected, no decision.
    scenario(&g, 0, attacker, NULL, (int[]){Mo, COPPER, COPPER, COPPER, COPPER, END});
    step(&g, Mi);
    CHECK(g.p[1].hand_n == 5 && g.dec == DEC_BUY);

    // Victim already at 3 cards: nothing to do.
    scenario(&g, 0, attacker, NULL, (int[]){COPPER, COPPER, COPPER, END});
    step(&g, Mi);
    CHECK(g.p[1].hand_n == 3 && g.dec == DEC_BUY);

    // All-identical hand: forced, auto-resolved.
    scenario(&g, 0, attacker, NULL, NULL);
    step(&g, Mi);
    CHECK(g.p[1].hand_n == 3 && g.p[1].discard[COPPER] == 2 && g.dec == DEC_BUY);
}

static void test_cellar(void) {
    Game g = {0};
    int Ce = P_CELLAR;
    scenario(&g, 0, (int[]){Ce, ESTATE, ESTATE, COPPER, COPPER, END}, (int[]){SILVER, GOLD, END}, NULL);
    step(&g, Ce);
    CHECK(g.dec == DEC_CELLAR && g.actions == 1);
    step(&g, ESTATE);
    step(&g, ESTATE);
    step(&g, ACT_PASS);
    CHECK(g.p[0].hand[ESTATE] == 0 && g.p[0].play[SILVER] == 1 && g.p[0].play[GOLD] == 1);
    CHECK(g.dec == DEC_BUY && g.coins == 2 + 2 + 3);

    // Empty deck: the discarded cards get reshuffled and can be redrawn.
    scenario(&g, 0, (int[]){Ce, ESTATE, ESTATE, ESTATE, COPPER, END}, NULL, NULL);
    step(&g, Ce);
    step(&g, ESTATE); step(&g, ESTATE); step(&g, ESTATE);
    step(&g, ACT_PASS);
    CHECK(g.p[0].hand[ESTATE] == 3);    // the same 3 Estates came back
    CHECK(g.dec == DEC_BUY && g.coins == 1);

    // Discarding the whole hand ends the choice automatically.
    scenario(&g, 0, (int[]){Ce, ESTATE, END}, (int[]){GOLD, END}, NULL);
    step(&g, Ce);
    step(&g, ESTATE);  // hand now empty -> draw 1
    CHECK(g.dec == DEC_BUY && g.coins == 3);
}

static void test_mine(void) {
    Game g = {0};
    int Mn = P_MINE;
    uint8_t mask[NUM_ACTIONS];
    scenario(&g, 0, (int[]){Mn, COPPER, SILVER, ESTATE, ESTATE, END}, NULL, NULL);
    step(&g, Mn);
    CHECK(g.dec == DEC_MINE_TRASH);
    game_legal(&g, mask);
    CHECK(mask[COPPER] && mask[SILVER] && mask[ACT_PASS] && !mask[ESTATE]);
    step(&g, SILVER);
    CHECK(g.dec == DEC_MINE_GAIN);
    game_legal(&g, mask);
    CHECK(mask[COPPER] && mask[SILVER] && mask[GOLD] && !mask[ESTATE] && !mask[ACT_PASS]);
    step(&g, GOLD);
    CHECK(g.trash[SILVER] == 1 && g.p[0].owned[SILVER] == 0 && g.p[0].owned[GOLD] == 1);
    CHECK(g.dec == DEC_BUY && g.coins == 1 + 3);  // Gold went to hand and was played

    scenario(&g, 0, (int[]){Mn, COPPER, ESTATE, ESTATE, ESTATE, END}, NULL, NULL);
    step(&g, Mn);
    step(&g, COPPER);
    game_legal(&g, mask);
    CHECK(mask[COPPER] && mask[SILVER] && !mask[GOLD]);  // $0 + 3

    scenario(&g, 0, (int[]){Mn, COPPER, ESTATE, ESTATE, ESTATE, END}, NULL, NULL);
    step(&g, Mn);
    step(&g, ACT_PASS);                 // "you may" trash
    CHECK(g.dec == DEC_BUY && g.coins == 1 && g.trash[COPPER] == 0);
}

static void test_remodel(void) {
    Game g = {0};
    int Re = P_REMODEL;
    uint8_t mask[NUM_ACTIONS];
    scenario(&g, 0, (int[]){Re, GOLD, COPPER, COPPER, ESTATE, END}, NULL, NULL);
    step(&g, Re);
    CHECK(g.dec == DEC_REMODEL_TRASH);
    game_legal(&g, mask);
    CHECK(mask[GOLD] && mask[COPPER] && mask[ESTATE] && !mask[ACT_PASS]);  // mandatory
    step(&g, GOLD);
    CHECK(g.dec == DEC_REMODEL_GAIN && g.ctx == 8);
    game_legal(&g, mask);
    CHECK(mask[PROVINCE] && mask[CURSE] && !mask[ACT_PASS]);
    step(&g, PROVINCE);
    CHECK(g.p[0].discard[PROVINCE] == 1 && g.p[0].owned[GOLD] == 0 && g.trash[GOLD] == 1);
    CHECK(g.supply[PROVINCE] == 7);
    CHECK(g.dec == DEC_BUY && g.coins == 2);
}

static void test_workshop(void) {
    Game g = {0};
    int Wo = P_WORKSHOP;
    uint8_t mask[NUM_ACTIONS];
    scenario(&g, 0, (int[]){Wo, COPPER, COPPER, ESTATE, ESTATE, END}, NULL, NULL);
    step(&g, Wo);
    CHECK(g.dec == DEC_WORKSHOP);
    game_legal(&g, mask);
    for (int i = 0; i < NUM_PILES; i++) CHECK(mask[i] == (g.cost[i] <= 4));
    CHECK(!mask[ACT_PASS]);
    step(&g, g.pile_of[SMITHY]);
    CHECK(g.p[0].discard[g.pile_of[SMITHY]] == 1);
}

static void test_game_end(void) {
    Game g = {0};
    int eight[] = {GOLD, GOLD, COPPER, COPPER, ESTATE, END};
    scenario(&g, 0, eight, NULL, NULL);
    g.supply[PROVINCE] = 1;
    step(&g, PROVINCE);
    CHECK(g.game_over && g.winner == 0 && g.dec == DEC_NONE);

    // Three empty piles end the game.
    scenario(&g, 0, eight, NULL, NULL);
    g.supply[CURSE] = 0;
    g.supply[g.pile_of[CELLAR]] = 0;
    g.supply[g.pile_of[MOAT]] = 1;
    step(&g, g.pile_of[MOAT]);
    CHECK(g.game_over);

    // Two empty piles do not.
    scenario(&g, 0, eight, NULL, NULL);
    g.supply[CURSE] = 0;
    g.supply[g.pile_of[MOAT]] = 1;
    step(&g, g.pile_of[MOAT]);
    CHECK(!g.game_over && g.cur == 1);

    // Tie on VP: the player who took fewer turns wins.
    scenario(&g, 0, eight, NULL, NULL);
    set_player(&g, 1, (int[]){COPPER, COPPER, COPPER, COPPER, COPPER, END}, NULL,
               (int[]){PROVINCE, ESTATE, ESTATE, ESTATE, END});
    g.p[0].owned[ESTATE] = 3; g.p[0].owned_n += 3;  // equalize starting Estates
    g.p[0].turns = 5; g.p[1].turns = 5;
    g.supply[PROVINCE] = 1;
    step(&g, PROVINCE);                 // P0: 3+6, P1: 3+6; P0 has 6 turns, P1 has 5
    CHECK(g.game_over && player_vp(&g, 0) == player_vp(&g, 1));
    CHECK(g.winner == 1);
}

static void test_bm_bot(void) {
    Game g = {0};
    int S = P_SMITHY;
    scenario(&g, 0, (int[]){COPPER, END}, NULL, NULL);
    g.dec = DEC_BUY;
    struct { int coins, provinces, smithies, deck_size, vp_gap, want; } cases[] = {
        {8, 8, 1, 20, 0, PROVINCE},
        {8, 1, 1, 20, 6, DUCHY},     // last Province would only tie: skip it
        {8, 1, 1, 20, 5, PROVINCE},  // last Province wins
        {7, 8, 1, 20, 0, GOLD},
        {6, 4, 1, 20, 0, DUCHY},
        {5, 6, 0, 10, 0, -2},        // -2 = Smithy (first one)
        {5, 5, 0, 10, 0, DUCHY},
        {4, 8, 1, 12, 0, SILVER},    // 2nd Smithy needs 16+ cards
        {4, 8, 1, 16, 0, -2},
        {4, 8, 2, 30, 0, SILVER},    // never a 3rd
        {3, 8, 1, 20, 0, SILVER},
        {2, 3, 1, 20, 0, ESTATE},
        {2, 8, 1, 20, 0, ACT_PASS},
        {0, 2, 1, 20, 0, ACT_PASS},
    };
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        g.coins = (int16_t)cases[i].coins;
        g.supply[PROVINCE] = (uint8_t)cases[i].provinces;
        g.p[0].owned[S] = (uint8_t)cases[i].smithies;
        g.p[0].owned_n = (uint16_t)cases[i].deck_size;
        g.p[0].owned[PROVINCE] = 0;
        g.p[1].owned[PROVINCE] = 0;
        g.p[1].owned[DUCHY] = (uint8_t)(cases[i].vp_gap / 3);
        g.p[1].owned[ESTATE] = (uint8_t)(cases[i].vp_gap % 3);
        g.p[0].owned[ESTATE] = 0; g.p[0].owned[DUCHY] = 0;
        int want = cases[i].want == -2 ? S : cases[i].want;
        int got = bot_bm_smithy(&g);
        if (got != want) fprintf(stderr, "  bm case %u: got %d want %d\n", i, got, want);
        CHECK(got == want);
    }

    // Discarding to Militia: Victory, then Copper, then extra Smithy, then Silver...
    scenario(&g, 0, (int[]){P_MILITIA, COPPER, COPPER, COPPER, COPPER, END}, NULL,
             (int[]){GOLD, SILVER, S, COPPER, ESTATE, END});
    step(&g, P_MILITIA);
    CHECK(g.dec == DEC_MILITIA && bot_bm_smithy(&g) == ESTATE);
    step(&g, ESTATE);
    CHECK(bot_bm_smithy(&g) == COPPER);

    scenario(&g, 0, (int[]){P_MILITIA, COPPER, COPPER, COPPER, COPPER, END}, NULL,
             (int[]){GOLD, SILVER, S, S, SILVER, END});
    step(&g, P_MILITIA);
    CHECK(bot_bm_smithy(&g) == S);      // second Smithy goes first
    step(&g, S);
    CHECK(bot_bm_smithy(&g) == SILVER);
}


// ---------------------------------------------------------------------------
// Deck Top kingdom
static int top(const Game* g, int pl, int depth) {  // card `depth` from the top (0 = top)
    const Player* P = &g->p[pl];
    return depth < P->deck_n ? P->deck[P->deck_n - 1 - depth] : -1;
}

static void test_laboratory_festival(void) {
    Game g = {0};
    scenario_dt(&g, 0, (int[]){D_LABORATORY, COPPER, COPPER, COPPER, ESTATE, END},
                (int[]){SILVER, GOLD, COPPER, END}, NULL);
    step(&g, D_LABORATORY);
    CHECK(g.dec == DEC_BUY && g.coins == 3 + 2 + 3);  // drew Silver + Gold
    CHECK(g.p[0].deck_n == 1);

    scenario_dt(&g, 0, (int[]){D_FESTIVAL, D_FESTIVAL, COPPER, COPPER, ESTATE, END}, NULL, NULL);
    step(&g, D_FESTIVAL);
    CHECK(g.actions == 2 && g.buys == 2 && g.coins == 2);
    step(&g, D_FESTIVAL);
    CHECK(g.dec == DEC_BUY && g.buys == 3 && g.coins == 2 + 2 + 2);  // no cards drawn
}

static void test_council_room(void) {
    Game g = {0};
    scenario_dt(&g, 0, (int[]){D_COUNCIL_ROOM, COPPER, COPPER, COPPER, ESTATE, END},
                (int[]){COPPER, COPPER, COPPER, COPPER, GOLD, END}, NULL);
    set_player(&g, 1, (int[]){COPPER, COPPER, COPPER, COPPER, COPPER, END}, (int[]){SILVER, END}, NULL);
    step(&g, D_COUNCIL_ROOM);
    CHECK(g.dec == DEC_BUY && g.buys == 2 && g.coins == 3 + 4);  // drew 4 Coppers
    CHECK(g.p[1].hand_n == 6 && g.p[1].hand[SILVER] == 1);       // opponent drew 1
}

static void test_moneylender(void) {
    Game g = {0};
    uint8_t mask[NUM_ACTIONS];
    int hand[] = {D_MONEYLENDER, COPPER, COPPER, ESTATE, ESTATE, END};
    scenario_dt(&g, 0, hand, NULL, NULL);
    step(&g, D_MONEYLENDER);
    CHECK(g.dec == DEC_MONEYLENDER);
    game_legal(&g, mask);
    CHECK(mask[COPPER] && mask[ACT_PASS] && !mask[ESTATE]);
    step(&g, COPPER);
    CHECK(g.trash[COPPER] == 1 && g.p[0].owned[COPPER] == 1);
    CHECK(g.dec == DEC_BUY && g.coins == 3 + 1);

    scenario_dt(&g, 0, hand, NULL, NULL);
    step(&g, D_MONEYLENDER);
    step(&g, ACT_PASS);                 // "you may"
    CHECK(g.dec == DEC_BUY && g.coins == 2 && g.trash[COPPER] == 0);

    scenario_dt(&g, 0, (int[]){D_MONEYLENDER, SILVER, ESTATE, ESTATE, ESTATE, END}, NULL, NULL);
    step(&g, D_MONEYLENDER);             // no Copper: nothing to decide
    CHECK(g.dec == DEC_BUY && g.coins == 2);
}

static void test_harbinger(void) {
    Game g = {0};
    uint8_t mask[NUM_ACTIONS];
    scenario_dt(&g, 0, (int[]){D_HARBINGER, COPPER, COPPER, COPPER, ESTATE, END},
                (int[]){ESTATE, END}, NULL);
    set_player(&g, 0, (int[]){D_HARBINGER, COPPER, COPPER, COPPER, ESTATE, END},
               (int[]){ESTATE, END}, (int[]){GOLD, SILVER, END});
    start_turn(&g);
    step(&g, D_HARBINGER);
    CHECK(g.dec == DEC_HARBINGER && g.actions == 1 && g.p[0].hand[ESTATE] == 2);
    game_legal(&g, mask);
    CHECK(mask[GOLD] && mask[SILVER] && mask[ACT_PASS] && !mask[ESTATE]);
    step(&g, GOLD);
    CHECK(top(&g, 0, 0) == GOLD && g.p[0].discard[GOLD] == 0 && g.p[0].known_top == 1);
    CHECK(g.p[1].public_top == 0 && g.p[0].public_top == 0);  // opponent didn't see it
    CHECK(g.dec == DEC_BUY && g.coins == 3);
}

static void test_vassal(void) {
    Game g = {0};
    scenario_dt(&g, 0, (int[]){D_VASSAL, COPPER, COPPER, ESTATE, ESTATE, END},
                (int[]){D_LABORATORY, COPPER, COPPER, END}, NULL);
    step(&g, D_VASSAL);
    CHECK(g.dec == DEC_VASSAL && g.p[0].discard[D_LABORATORY] == 1);
    step(&g, D_LABORATORY);              // play it from the discard pile
    CHECK(g.p[0].play[D_LABORATORY] == 1 && g.p[0].discard[D_LABORATORY] == 0);
    CHECK(g.dec == DEC_BUY && g.coins == 2 + 4);  // Vassal +$2, Lab drew 2 Coppers
    CHECK(g.p[0].stats.turn_actions == 2);

    scenario_dt(&g, 0, (int[]){D_VASSAL, COPPER, COPPER, ESTATE, ESTATE, END},
                (int[]){D_LABORATORY, COPPER, COPPER, END}, NULL);
    step(&g, D_VASSAL);
    step(&g, ACT_PASS);                 // may decline
    CHECK(g.dec == DEC_BUY && g.coins == 4 && g.p[0].discard[D_LABORATORY] == 1);

    scenario_dt(&g, 0, (int[]){D_VASSAL, COPPER, COPPER, ESTATE, ESTATE, END}, (int[]){GOLD, END}, NULL);
    step(&g, D_VASSAL);                  // non-Action: just discarded
    CHECK(g.dec == DEC_BUY && g.coins == 4 && g.p[0].discard[GOLD] == 1);
}

// Dominiate ports (bots.h): priority lists, gainsToEndGame, and the "don't buy a loss" rule.
static void test_dominiate_bots(void) {
    Game g = {0};
    scenario(&g, 0, (int[]){COPPER, END}, NULL, NULL);
    g.dec = DEC_BUY;
    CHECK(dm_gains_to_end(&g) == 8);              // 8 Provinces; smallest 3 piles = 8+8+8
    g.supply[P_MOAT] = 1; g.supply[P_CELLAR] = 0; g.supply[P_MINE] = 2;
    CHECK(dm_gains_to_end(&g) == 3);              // 0 + 1 + 2
    scenario(&g, 0, (int[]){COPPER, END}, NULL, NULL);
    g.dec = DEC_BUY;
    // Big Money: Province only once total money > 18.
    g.coins = 8; g.p[0].owned[COPPER] = 7;
    CHECK(bot_dominiate(&g, DM_BIG_MONEY) == GOLD);
    g.p[0].owned[GOLD] = 4;                       // 7 + 12 = 19
    CHECK(bot_dominiate(&g, DM_BIG_MONEY) == PROVINCE);
    g.coins = 5;
    CHECK(bot_dominiate(&g, DM_BIG_MONEY) == SILVER);
    g.supply[PROVINCE] = 6;
    CHECK(bot_dominiate(&g, DM_BIG_MONEY) == DUCHY);  // Duchy over Silver at <= 6 gains left
    // BigSmithy: first Smithy at once, a second at 16+ cards; Copper late.
    scenario(&g, 0, (int[]){COPPER, END}, NULL, NULL);
    g.dec = DEC_BUY; g.coins = 4;
    CHECK(bot_dominiate(&g, DM_BIG_SMITHY) == P_SMITHY);
    g.p[0].owned[P_SMITHY] = 1;
    CHECK(bot_dominiate(&g, DM_BIG_SMITHY) == SILVER);  // 11 cards
    g.p[0].owned_n = 16;
    CHECK(bot_dominiate(&g, DM_BIG_SMITHY) == P_SMITHY);
    g.coins = 1; g.supply[PROVINCE] = 3;
    CHECK(bot_dominiate(&g, DM_BIG_SMITHY) == COPPER);
    // DoubleMilitia: Militia over Gold until it has two.
    scenario(&g, 0, (int[]){COPPER, END}, NULL, NULL);
    g.dec = DEC_BUY; g.coins = 6;
    CHECK(bot_dominiate(&g, DM_DBL_MILITIA) == P_MILITIA);
    g.p[0].owned[P_MILITIA] = 2;
    CHECK(bot_dominiate(&g, DM_DBL_MILITIA) == GOLD);
    // Last Province: skip it if that loses or (moving first) ties; second player may tie.
    g.coins = 8; g.supply[PROVINCE] = 1;
    g.p[1].owned[DUCHY] = 2;                      // P1 leads by 6
    CHECK(bot_dominiate(&g, DM_DBL_MILITIA) == DUCHY);  // tie as first player = loss
    g.first = 1;
    CHECK(bot_dominiate(&g, DM_DBL_MILITIA) == PROVINCE);
    g.p[1].owned[DUCHY] = 3;                      // P1 leads by 9
    CHECK(bot_dominiate(&g, DM_DBL_MILITIA) == DUCHY);
    // Militia discards: Victory first, then the cheapest card.
    scenario(&g, 0, (int[]){P_MILITIA, COPPER, COPPER, COPPER, COPPER, END}, NULL,
             (int[]){GOLD, SILVER, P_SMITHY, COPPER, ESTATE, END});
    step(&g, P_MILITIA);
    CHECK(g.dec == DEC_MILITIA && bot_dominiate(&g, DM_BIG_SMITHY) == ESTATE);
    step(&g, ESTATE);
    CHECK(bot_dominiate(&g, DM_BIG_SMITHY) == COPPER);
    scenario(&g, 0, (int[]){P_MILITIA, COPPER, COPPER, COPPER, COPPER, END}, NULL,
             (int[]){GOLD, SILVER, P_SMITHY, GOLD, SILVER, END});
    step(&g, P_MILITIA);
    CHECK(bot_dominiate(&g, DM_BIG_SMITHY) == SILVER);
    step(&g, SILVER);
    CHECK(bot_dominiate(&g, DM_BIG_SMITHY) == SILVER);
}

static void test_bureaucrat(void) {
    Game g = {0};
    uint8_t mask[NUM_ACTIONS];
    int attacker[] = {D_BUREAUCRAT, COPPER, COPPER, COPPER, COPPER, END};
    scenario_dt(&g, 0, attacker, NULL, (int[]){ESTATE, DUCHY, COPPER, COPPER, COPPER, END});
    step(&g, D_BUREAUCRAT);
    CHECK(top(&g, 0, 0) == SILVER && g.p[0].owned[SILVER] == 1 && g.supply[SILVER] == 39);
    CHECK(g.p[0].public_top == 1);      // gained onto deck in public
    CHECK(g.dec == DEC_BUREAUCRAT && g.dec_player == 1);
    game_legal(&g, mask);
    CHECK(mask[ESTATE] && mask[DUCHY] && !mask[COPPER] && !mask[ACT_PASS]);
    step(&g, DUCHY);
    CHECK(top(&g, 1, 0) == DUCHY && g.p[1].hand_n == 4 && g.p[1].public_top == 1);
    CHECK(g.dec == DEC_BUY && g.dec_player == 0 && g.coins == 4);

    // One kind of Victory card: no choice.
    scenario_dt(&g, 0, attacker, NULL, (int[]){ESTATE, ESTATE, COPPER, COPPER, COPPER, END});
    step(&g, D_BUREAUCRAT);
    CHECK(top(&g, 1, 0) == ESTATE && g.p[1].hand[ESTATE] == 1 && g.dec == DEC_BUY);

    // No Victory cards: nothing happens to the victim.
    scenario_dt(&g, 0, attacker, NULL, NULL);
    step(&g, D_BUREAUCRAT);
    CHECK(g.p[1].hand_n == 5 && g.p[1].deck_n == 0 && g.dec == DEC_BUY);
}

static void test_artisan(void) {
    Game g = {0};
    uint8_t mask[NUM_ACTIONS];
    scenario_dt(&g, 0, (int[]){D_ARTISAN, COPPER, COPPER, ESTATE, ESTATE, END}, NULL, NULL);
    step(&g, D_ARTISAN);
    CHECK(g.dec == DEC_ARTISAN_GAIN && g.ctx == 5);
    game_legal(&g, mask);
    CHECK(mask[D_LABORATORY] && mask[D_FESTIVAL] && mask[DUCHY] && mask[SILVER]);
    CHECK(!mask[GOLD] && !mask[D_ARTISAN] && !mask[PROVINCE] && !mask[ACT_PASS]);
    step(&g, D_LABORATORY);
    CHECK(g.p[0].hand[D_LABORATORY] == 1 && g.dec == DEC_ARTISAN_TOPDECK);
    game_legal(&g, mask);
    CHECK(mask[COPPER] && mask[ESTATE] && mask[D_LABORATORY] && !mask[ACT_PASS]);
    step(&g, ESTATE);
    CHECK(top(&g, 0, 0) == ESTATE && g.p[0].known_top == 1 && g.p[0].hand[ESTATE] == 1);
    CHECK(g.dec == DEC_BUY && g.coins == 2);  // Lab in hand, but no Actions left
}

static void test_sentry(void) {
    Game g = {0};
    uint8_t mask[NUM_ACTIONS];
    int hand[] = {D_SENTRY, COPPER, COPPER, COPPER, COPPER, END};
    // Draw Silver, look at Estate (top) + Copper; trash Estate, keep Copper.
    scenario_dt(&g, 0, hand, (int[]){SILVER, ESTATE, COPPER, GOLD, END}, NULL);
    step(&g, D_SENTRY);
    CHECK(g.p[0].hand[SILVER] == 1 && g.dec == DEC_SENTRY_TRASH && g.aside_n == 2);
    game_legal(&g, mask);
    CHECK(mask[ESTATE] && mask[COPPER] && mask[ACT_PASS] && !mask[GOLD]);
    step(&g, ESTATE);
    CHECK(g.trash[ESTATE] == 1 && g.p[0].owned[ESTATE] == 0 && g.dec == DEC_SENTRY_TRASH);
    step(&g, ACT_PASS);
    CHECK(g.dec == DEC_SENTRY_DISCARD);
    step(&g, ACT_PASS);                 // put the Copper back
    CHECK(top(&g, 0, 0) == COPPER && top(&g, 0, 1) == GOLD && g.p[0].known_top == 1);
    CHECK(g.dec == DEC_BUY && g.coins == 4 + 2);

    // Keep both, different kinds: choose the order.
    scenario_dt(&g, 0, hand, (int[]){SILVER, ESTATE, GOLD, END}, NULL);
    step(&g, D_SENTRY);
    step(&g, ACT_PASS);
    step(&g, ACT_PASS);
    CHECK(g.dec == DEC_SENTRY_ORDER);
    step(&g, GOLD);                     // Gold on top
    CHECK(top(&g, 0, 0) == GOLD && top(&g, 0, 1) == ESTATE && g.p[0].known_top == 2);

    // Discard both.
    scenario_dt(&g, 0, hand, (int[]){SILVER, ESTATE, ESTATE, END}, NULL);
    step(&g, D_SENTRY);
    step(&g, ACT_PASS);
    step(&g, ESTATE);
    step(&g, ESTATE);
    CHECK(g.p[0].discard[ESTATE] == 2 && g.p[0].deck_n == 0 && g.dec == DEC_BUY);

    // Deck runs out: shuffle the discard to look.
    scenario_dt(&g, 0, hand, (int[]){SILVER, END}, NULL);
    set_player(&g, 0, hand, (int[]){SILVER, END}, (int[]){CURSE, END});
    start_turn(&g);
    step(&g, D_SENTRY);
    CHECK(g.aside_n == 1 && g.aside[0] == CURSE && g.dec == DEC_SENTRY_TRASH);
}

static void test_bm_council_room(void) {
    Game g = {0};
    scenario_dt(&g, 0, (int[]){COPPER, END}, NULL, NULL);
    g.dec = DEC_BUY;
    g.coins = 5; g.buys = 1;
    CHECK(bot_bm_smithy(&g) == D_COUNCIL_ROOM);  // its draw card here
    g.p[0].owned[D_COUNCIL_ROOM] = 1; g.p[0].owned_n = 12;
    CHECK(bot_bm_smithy(&g) == SILVER);
    // With Council Room's +Buy: Province, then Silver with the leftover $3.
    scenario_dt(&g, 0, (int[]){D_COUNCIL_ROOM, GOLD, GOLD, GOLD, ESTATE, END},
                (int[]){SILVER, ESTATE, ESTATE, ESTATE, END}, NULL);
    step(&g, D_COUNCIL_ROOM);
    CHECK(g.dec == DEC_BUY && g.coins == 11 && g.buys == 2);
    step(&g, bot_bm_smithy(&g));
    CHECK(g.p[0].owned[PROVINCE] == 1 && g.coins == 3 && g.buys == 1);
    CHECK(bot_bm_smithy(&g) == SILVER);
}

// ---------------------------------------------------------------------------
// Rest of the base set. These scenarios use CardIds (converted to piles), so
// they work in any kingdom: scenario_c() / stepc() / H() below.
#define T_PASS (-2)
static int conv_buf[3][32];
static const int* conv(Game* g, int which, const int* cards) {
    if (!cards) return NULL;
    int n = 0;
    for (; cards[n] != END; n++) conv_buf[which][n] = g->pile_of[cards[n]];
    conv_buf[which][n] = END;
    return conv_buf[which];
}
static void scenario_c(Game* g, int kingdom, const int* hand, const int* deck, const int* opp_hand) {
    Game tmp = {0};
    game_init(&tmp, KINGDOMS[kingdom].cards, 1);  // just for the card -> pile mapping
    scenario_k(g, KINGDOMS[kingdom].cards, 0, conv(&tmp, 0, hand), conv(&tmp, 1, deck), conv(&tmp, 2, opp_hand));
}
static int stepc(Game* g, int card) { return step(g, card == T_PASS ? ACT_PASS : g->pile_of[card]); }
static int H(const Game* g, int pl, int card) { return g->p[pl].hand[g->pile_of[card]]; }  // count in hand
#define C(...) ((int[]){__VA_ARGS__, END})

static void test_chapel(void) {
    Game g = {0};
    scenario_c(&g, K_SIZE_DISTORTION, C(CHAPEL, COPPER, COPPER, ESTATE, ESTATE), NULL, NULL);
    stepc(&g, CHAPEL);
    CHECK(g.dec == DEC_CHAPEL);
    stepc(&g, ESTATE); stepc(&g, ESTATE); stepc(&g, COPPER);
    CHECK(g.dec == DEC_CHAPEL && g.trash[ESTATE] == 2 && g.trash[COPPER] == 1);
    stepc(&g, COPPER);                       // 4th card: Chapel is done
    CHECK(g.dec == DEC_BUY && g.p[0].hand_n == 0 && g.p[0].owned_n == 1 && g.coins == 0);  // Chapel left

    scenario_c(&g, K_SIZE_DISTORTION, C(CHAPEL, COPPER, COPPER, ESTATE, ESTATE), NULL, NULL);
    stepc(&g, CHAPEL);
    stepc(&g, ESTATE);
    stepc(&g, T_PASS);                       // "up to" 4
    CHECK(g.dec == DEC_BUY && g.trash[ESTATE] == 1 && g.coins == 2);
}

static void test_witch(void) {
    Game g = {0};
    scenario_c(&g, K_SIZE_DISTORTION, C(WITCH, COPPER, COPPER, COPPER, ESTATE), C(COPPER, SILVER), NULL);
    stepc(&g, WITCH);
    CHECK(g.p[1].owned[CURSE] == 1 && g.p[1].discard[CURSE] == 1 && g.supply[CURSE] == 9);
    CHECK(player_vp(&g, 1) == -1);
    CHECK(g.dec == DEC_BUY && g.coins == 3 + 1 + 2);

    // Moat blocks it (Improvements has Witch + Moat).
    scenario_c(&g, K_IMPROVEMENTS, C(WITCH, COPPER, COPPER, COPPER, ESTATE), NULL,
               C(MOAT, COPPER, COPPER, COPPER, COPPER));
    stepc(&g, WITCH);
    CHECK(g.p[1].owned[CURSE] == 0);

    // No Curses left: nothing to gain.
    scenario_c(&g, K_SIZE_DISTORTION, C(WITCH, COPPER, COPPER, COPPER, ESTATE), NULL, NULL);
    g.supply[CURSE] = 0;
    stepc(&g, WITCH);
    CHECK(g.p[1].owned[CURSE] == 0);
}

static void test_gardens(void) {
    Game g = {0};
    scenario_c(&g, K_SIZE_DISTORTION, C(COPPER), NULL, NULL);
    CHECK(g.supply[g.pile_of[GARDENS]] == 8);  // Victory kingdom pile: 8 in 2 players
    Player* P = &g.p[0];
    int gp = g.pile_of[GARDENS];
    P->owned[gp] = 2; P->owned_n = 29;        // 2 Gardens x floor(29/10)
    P->owned[ESTATE] = 0;
    CHECK(player_vp(&g, 0) == 2 * 2);
    P->owned_n = 30;
    CHECK(player_vp(&g, 0) == 2 * 3);
}

static void test_poacher(void) {
    Game g = {0};
    scenario_c(&g, K_IMPROVEMENTS, C(POACHER, COPPER, COPPER, ESTATE, ESTATE), C(SILVER), NULL);
    stepc(&g, POACHER);                      // no empty piles: no discard
    CHECK(g.dec == DEC_BUY && g.coins == 1 + 2 + 2);

    scenario_c(&g, K_IMPROVEMENTS, C(POACHER, COPPER, COPPER, ESTATE, ESTATE), C(SILVER), NULL);
    g.supply[g.pile_of[MOAT]] = 0;
    g.supply[CURSE] = 0;                     // 2 empty piles -> discard 2
    stepc(&g, POACHER);
    CHECK(g.dec == DEC_POACHER && g.ctx == 2 && g.actions == 1);
    stepc(&g, ESTATE);
    CHECK(g.dec == DEC_POACHER && g.ctx == 1);
    stepc(&g, ESTATE);
    CHECK(g.dec == DEC_BUY && g.p[0].discard[ESTATE] == 2 && g.coins == 1 + 2 + 2);
}

static void test_bandit(void) {
    Game g = {0};
    uint8_t mask[NUM_ACTIONS];
    scenario_c(&g, K_SILVER_GOLD, C(BANDIT, COPPER, COPPER, COPPER, ESTATE), NULL, NULL);
    set_player(&g, 1, (int[]){COPPER, COPPER, COPPER, COPPER, COPPER, END},
               (int[]){GOLD, SILVER, COPPER, END}, NULL);
    stepc(&g, BANDIT);
    CHECK(g.p[0].owned[GOLD] == 1 && g.supply[GOLD] == 29);
    CHECK(g.dec == DEC_BANDIT && g.dec_player == 1 && g.aside_public);
    game_legal(&g, mask);
    CHECK(mask[GOLD] && mask[SILVER] && !mask[COPPER] && !mask[ACT_PASS]);
    stepc(&g, SILVER);                       // victim picks which one to lose
    CHECK(g.trash[SILVER] == 1 && g.p[1].owned[SILVER] == 0 && g.p[1].discard[GOLD] == 1);
    CHECK(g.p[1].deck_n == 1 && g.dec == DEC_BUY && g.dec_player == 0);

    // Only Coppers revealed: both discarded, nothing trashed.
    scenario_c(&g, K_SILVER_GOLD, C(BANDIT, COPPER, COPPER, COPPER, ESTATE), NULL, NULL);
    set_player(&g, 1, (int[]){COPPER, COPPER, COPPER, COPPER, COPPER, END},
               (int[]){COPPER, ESTATE, END}, NULL);
    stepc(&g, BANDIT);
    CHECK(g.trash[COPPER] == 0 && g.p[1].discard[COPPER] == 1 && g.p[1].discard[ESTATE] == 1);
    CHECK(g.dec == DEC_BUY);
}

static void test_library(void) {
    Game g = {0};
    // Hand of 4 after playing Library: draw to 7, skipping the Smithy, keeping the Festival.
    scenario_c(&g, K_SLEIGHT_OF_HAND, C(LIBRARY, COPPER, COPPER, ESTATE, ESTATE),
               C(SILVER, SMITHY, FESTIVAL, GOLD, COPPER), NULL);
    stepc(&g, LIBRARY);
    CHECK(H(&g, 0, SILVER) == 1 && g.dec == DEC_LIBRARY && g.aside[0] == g.pile_of[SMITHY]);
    stepc(&g, SMITHY);                       // set it aside
    CHECK(g.dec == DEC_LIBRARY && g.aside[0] == g.pile_of[FESTIVAL]);
    stepc(&g, T_PASS);                       // keep the Festival
    // Hand reached 7 (C C E E + Silver, Festival, Gold); Library is terminal, so straight to Buy.
    CHECK(g.dec == DEC_BUY && g.coins == 1 + 1 + 2 + 3);
    CHECK(H(&g, 0, FESTIVAL) == 1 && H(&g, 0, ESTATE) == 2);
    CHECK(g.p[0].discard[g.pile_of[SMITHY]] == 1);          // skipped card discarded at the end
    CHECK(g.p[0].deck_n == 1);                               // the last Copper stays on the deck
}

static void test_throne_room(void) {
    Game g = {0};
    // Throne Room a Smithy: draw 6.
    scenario_c(&g, K_SLEIGHT_OF_HAND, C(THRONE_ROOM, SMITHY, ESTATE, ESTATE, ESTATE),
               C(COPPER, COPPER, COPPER, COPPER, COPPER, COPPER, GOLD), NULL);
    stepc(&g, THRONE_ROOM);
    CHECK(g.dec == DEC_THRONE);
    stepc(&g, SMITHY);
    CHECK(g.dec == DEC_BUY && g.coins == 6 && g.p[0].deck_n == 1);
    CHECK(g.p[0].stats.turn_actions == 3);   // Throne Room + Smithy twice

    // Throne Room a Festival: +4 Actions, +2 Buys, +$4.
    scenario_c(&g, K_SLEIGHT_OF_HAND, C(THRONE_ROOM, FESTIVAL, ESTATE, ESTATE, ESTATE), NULL, NULL);
    stepc(&g, THRONE_ROOM);
    stepc(&g, FESTIVAL);
    CHECK(g.dec == DEC_BUY && g.buys == 3 && g.coins == 4);

    // Throne Room a Throne Room: play two more Actions twice each.
    scenario_c(&g, K_SLEIGHT_OF_HAND, C(THRONE_ROOM, THRONE_ROOM, FESTIVAL, POACHER, ESTATE),
               C(COPPER, COPPER, COPPER), NULL);
    stepc(&g, THRONE_ROOM);
    stepc(&g, THRONE_ROOM);                  // 2nd Throne Room, played twice
    CHECK(g.dec == DEC_THRONE);
    stepc(&g, FESTIVAL);                     // Festival x2
    CHECK(g.dec == DEC_THRONE && g.coins == 4);  // 2nd TR play: choose again
    stepc(&g, POACHER);                      // Poacher x2: +2 Cards, +2 Actions, +$2
    CHECK(g.coins >= 6 && g.p[0].stats.turn_actions == 7);
    CHECK(g.dec == DEC_BUY && g.coins == 6 + 2 && g.buys == 3);  // + 2 Coppers drawn

    // "You may": pass.
    scenario_c(&g, K_SLEIGHT_OF_HAND, C(THRONE_ROOM, SMITHY, ESTATE, ESTATE, ESTATE), NULL, NULL);
    stepc(&g, THRONE_ROOM);
    stepc(&g, T_PASS);
    CHECK(g.dec == DEC_BUY && H(&g, 0, SMITHY) == 1);

    // Throne Room a Militia: opponent discards once (already at 3 the second time), +$4.
    scenario_c(&g, K_SLEIGHT_OF_HAND, C(THRONE_ROOM, MILITIA, ESTATE, ESTATE, ESTATE), NULL, NULL);
    stepc(&g, THRONE_ROOM);
    stepc(&g, MILITIA);                      // victim: 5 Coppers -> forced, auto-resolved
    CHECK(g.p[1].hand_n == 3 && g.dec == DEC_BUY && g.coins == 4);
}

// Kamdyn's Engine: Throne Room on each of the board's Actions, and the full-deck counters.
static void test_kamdyn_engine(void) {
    Game g = {0};
    const int K = K_KAMDYN;
    // Throne Room a Chapel: two separate "trash up to 4".
    scenario_c(&g, K, C(THRONE_ROOM, CHAPEL, ESTATE, COPPER, COPPER), C(COPPER, COPPER, COPPER), NULL);
    stepc(&g, THRONE_ROOM); stepc(&g, CHAPEL);
    CHECK(g.dec == DEC_CHAPEL);
    stepc(&g, ESTATE); stepc(&g, T_PASS);    // first play: trash 1
    CHECK(g.dec == DEC_CHAPEL);               // second play
    stepc(&g, COPPER); stepc(&g, COPPER);
    CHECK(g.dec == DEC_BUY && g.trash[ESTATE] == 1 && g.trash[COPPER] == 2 && g.p[0].hand_n == 0);

    // Throne Room a Council Room: +8 Cards, +2 Buys, opponent draws 2.
    scenario_c(&g, K, C(THRONE_ROOM, COUNCIL_ROOM, ESTATE, ESTATE, ESTATE),
               C(COPPER, COPPER, COPPER, COPPER, COPPER, COPPER, COPPER, COPPER, SILVER), NULL);
    set_player(&g, 1, C(COPPER, COPPER, COPPER, COPPER, COPPER), C(ESTATE, ESTATE, ESTATE), NULL);  // base piles: pile == card
    stepc(&g, THRONE_ROOM); stepc(&g, COUNCIL_ROOM);
    CHECK(g.dec == DEC_BUY && g.buys == 3 && g.coins == 8 && g.p[1].hand_n == 7 && g.p[0].deck_n == 1);

    // Throne Room a Laboratory: +4 Cards, +2 Actions (TR used the only one).
    scenario_c(&g, K, C(THRONE_ROOM, LABORATORY, SMITHY, ESTATE, ESTATE), C(COPPER, COPPER, COPPER, COPPER), NULL);
    stepc(&g, THRONE_ROOM); stepc(&g, LABORATORY);
    CHECK(g.dec == DEC_ACTION && g.actions == 2 && H(&g, 0, COPPER) == 4);

    // Throne Room a Market: +2 Cards, +2 Actions, +2 Buys, +$2.
    scenario_c(&g, K, C(THRONE_ROOM, MARKET, ESTATE, ESTATE, ESTATE), C(COPPER, COPPER), NULL);
    stepc(&g, THRONE_ROOM); stepc(&g, MARKET);
    CHECK(g.dec == DEC_BUY && g.buys == 3 && g.coins == 2 + 2);

    // Throne Room a Village: +2 Cards, +4 Actions.
    scenario_c(&g, K, C(THRONE_ROOM, VILLAGE, SMITHY, ESTATE, ESTATE), C(COPPER, COPPER, COPPER, COPPER, COPPER), NULL);
    stepc(&g, THRONE_ROOM); stepc(&g, VILLAGE);
    CHECK(g.dec == DEC_ACTION && g.actions == 4 && H(&g, 0, COPPER) == 2);
    stepc(&g, SMITHY);                           // no Actions left in hand: Buy phase
    CHECK(g.dec == DEC_BUY && g.actions == 3 && g.coins == 5);

    // Throne Room a Sentry: two separate looks at the top 2.
    scenario_c(&g, K, C(THRONE_ROOM, SENTRY, ESTATE, ESTATE, ESTATE), C(SILVER, ESTATE, COPPER, GOLD, GOLD, GOLD), NULL);
    stepc(&g, THRONE_ROOM); stepc(&g, SENTRY);   // draws Silver, looks at Estate, Copper
    CHECK(g.dec == DEC_SENTRY_TRASH && g.aside_n == 2);
    stepc(&g, ESTATE); stepc(&g, COPPER);        // trash both
    CHECK(g.dec == DEC_SENTRY_TRASH && g.aside_n == 2);  // second play: draws Gold, looks at Gold, Gold
    stepc(&g, T_PASS); stepc(&g, T_PASS);        // keep both on top
    CHECK(g.dec == DEC_BUY && g.trash[ESTATE] == 1 && g.trash[COPPER] == 1 && g.coins == 2 + 3 && g.p[0].deck_n == 2);

    // Throne Room with no other Action in hand: nothing to choose.
    scenario_c(&g, K, C(THRONE_ROOM, ESTATE, ESTATE, COPPER, COPPER), NULL, NULL);
    stepc(&g, THRONE_ROOM);
    CHECK(g.dec == DEC_BUY && g.coins == 2);

    // --- Full-deck turns ---
    // Two Labs draw the last 4 cards: full deck.
    scenario_c(&g, K, C(LABORATORY, LABORATORY, COPPER, COPPER, COPPER), C(COPPER, COPPER, COPPER, COPPER), NULL);
    stepc(&g, LABORATORY); stepc(&g, LABORATORY);
    CHECK(g.dec == DEC_BUY && g.p[0].stats.turn_full == 1 && g.p[0].stats.full_turns == 1);
    CHECK(g.p[0].stats.first_full_turn == 1 && g.p[0].stats.first_full_owned == 9);

    // One card left in the draw pile: not full.
    scenario_c(&g, K, C(LABORATORY, COPPER, COPPER, COPPER, COPPER), C(COPPER, COPPER, COPPER), NULL);
    stepc(&g, LABORATORY);
    CHECK(g.dec == DEC_BUY && g.p[0].stats.full_turns == 0);

    // Cards discarded THIS turn (Cellar) don't stop a full deck.
    scenario_c(&g, K, C(CELLAR, ESTATE, COPPER, COPPER, COPPER), C(COPPER), NULL);
    stepc(&g, CELLAR); stepc(&g, ESTATE); stepc(&g, T_PASS);
    CHECK(g.dec == DEC_BUY && g.p[0].deck_n == 0 && g.p[0].discard_n == 1 && g.p[0].stats.full_turns == 1);

    // A card in the discard pile from an earlier turn does.
    scenario_c(&g, K, C(LABORATORY, COPPER, COPPER, COPPER, COPPER), C(COPPER, COPPER), NULL);
    g.p[0].discard[ESTATE]++; g.p[0].discard_n++; g.p[0].owned[ESTATE]++; g.p[0].owned_n++;
    g.p[0].stats.turn_old_discard = 1;
    stepc(&g, LABORATORY);
    CHECK(g.dec == DEC_BUY && g.p[0].deck_n == 0 && g.p[0].stats.full_turns == 0);

    // ...unless a reshuffle moves it into the draw pile and it gets drawn.
    scenario_c(&g, K, C(LABORATORY, COPPER, COPPER, COPPER, COPPER), NULL, NULL);
    g.p[0].discard[ESTATE] += 2; g.p[0].discard_n += 2; g.p[0].owned[ESTATE] += 2; g.p[0].owned_n += 2;
    g.p[0].stats.turn_old_discard = 2;
    stepc(&g, LABORATORY);                       // shuffles, draws both Estates
    CHECK(g.dec == DEC_BUY && H(&g, 0, ESTATE) == 2 && g.p[0].stats.full_turns == 1);

    // A deck of 5 cards is always "fully drawn": doesn't count.
    scenario_c(&g, K, C(COPPER, COPPER, COPPER, COPPER, COPPER), NULL, NULL);
    CHECK(g.dec == DEC_BUY && g.p[0].stats.full_turns == 0);

    // Full deck, then a double Province: counted as a 2+ Province turn after the first full turn.
    scenario_c(&g, K, C(LABORATORY, FESTIVAL, GOLD, GOLD, GOLD), C(GOLD, GOLD), NULL);
    stepc(&g, LABORATORY); stepc(&g, FESTIVAL);
    CHECK(g.dec == DEC_BUY && g.coins == 17 && g.buys == 2 && g.p[0].stats.turn_full);
    stepc(&g, PROVINCE); stepc(&g, PROVINCE);    // second buy ends the turn
    const PlayerStats* S = &g.p[0].stats;
    CHECK(g.cur == 1 && S->multi_prov_turns == 1 && S->multi_prov_after_full == 1 && S->turns_after_full == 1);
    CHECK(S->vp_buys_after_full == 2 && S->prov_buys_after_full == 2 && S->multi_vp_after_full == 1);
    CHECK(S->turn_full == 0 && S->turn_prov_buys == 0);  // scratch reset

    // Reference engine bot: opening buys and Chapel choices.
    scenario_c(&g, K, C(COPPER, COPPER, COPPER, COPPER, ESTATE), NULL, NULL);
    CHECK(bot_kengine(&g) == SILVER);            // turn 1, $4: Silver (Chapel next turn)
    scenario_c(&g, K, C(COPPER, COPPER, COPPER, ESTATE, ESTATE), NULL, NULL);
    CHECK(bot_kengine(&g) == g.pile_of[CHAPEL]); // turn 1, $3: Chapel
    scenario_c(&g, K, C(CHAPEL, ESTATE, COPPER, COPPER, COPPER), C(SILVER, COPPER, COPPER, COPPER, ESTATE), NULL);
    g.p[0].turns = 3;
    stepc(&g, CHAPEL);
    CHECK(g.dec == DEC_CHAPEL && bot_kengine(&g) == ESTATE);
}

// ---------------------------------------------------------------------------
// Fuzzing: card conservation and bookkeeping after every single step.
static int invariants_ok(const Game* g, const int* totals) {
    for (int i = 0; i < NUM_PILES; i++) {
        int n = g->supply[i] + g->trash[i];
        for (int p = 0; p < 2; p++) {
            const Player* P = &g->p[p];
            int zones = P->deck_counts[i] + P->hand[i] + P->discard[i] + P->play[i];
            for (int k = 0; k < g->aside_n; k++) zones += p == g->aside_owner && g->aside[k] == i;
            if (p == g->cur) zones += g->setaside[i];
            if (zones != P->owned[i]) return 0;
            n += zones;
        }
        if (n != totals[i]) return 0;
    }
    for (int p = 0; p < 2; p++) {
        const Player* P = &g->p[p];
        int h = 0, d = 0, k = 0, o = 0;
        uint8_t dc[NUM_PILES] = {0};
        for (int i = 0; i < NUM_PILES; i++) { h += P->hand[i]; d += P->discard[i]; k += P->deck_counts[i]; o += P->owned[i]; }
        for (int i = 0; i < P->deck_n; i++) dc[P->deck[i]]++;
        if (h != P->hand_n || d != P->discard_n || k != P->deck_n || o != P->owned_n) return 0;
        if (memcmp(dc, P->deck_counts, NUM_PILES)) return 0;
        if (P->known_top > P->deck_n || P->public_top > P->known_top) return 0;
    }
    return 1;
}

static void fuzz(int kingdom, int games, int p0_bm, int p1_bm) {
    Game g = {0};
    int bad = 0, capped = 0;
    long steps = 0;
    for (int s = 0; s < games && bad < 5; s++) {
        uint64_t rng = rng_seed((uint64_t)s * 7919 + 13);
        game_init(&g, KINGDOMS[kingdom].cards, (uint64_t)s);
        int totals[NUM_PILES];
        for (int i = 0; i < NUM_PILES; i++) totals[i] = g.supply[i] + g.p[0].owned[i] + g.p[1].owned[i];
        uint8_t mask[NUM_ACTIONS];
        while (!g.game_over) {
            if (game_legal(&g, mask) < 1) { bad++; fprintf(stderr, "  no legal action, seed %d\n", s); break; }
            int bm = g.dec_player == 0 ? p0_bm : p1_bm;  // 0 random, 1 BM, 2 Kamdyn's engine bot
            int a = bm == 2 ? bot_kengine(&g) : bm ? bot_bm_smithy(&g) : bot_random(&g, &rng);
            if (game_step(&g, a)) { bad++; fprintf(stderr, "  illegal %d, seed %d\n", a, s); break; }
            steps++;
            if (!invariants_ok(&g, totals)) { bad++; fprintf(stderr, "  invariant broken, seed %d\n", s); break; }
        }
        capped += g.truncated;
    }
    static const char* names[] = {"random", "bm", "kengine"};
    printf("  fuzz %-10s %s vs %s: %d games, %ld steps, %d turn-capped\n", KINGDOMS[kingdom].name,
           names[p0_bm], names[p1_bm], games, steps, capped);
    CHECK(bad == 0);
}

int main(void) {
    test_setup();
    test_smithy();
    test_village_double_smithy();
    test_market_multi_buy();
    test_merchant();
    test_militia();
    test_cellar();
    test_mine();
    test_remodel();
    test_workshop();
    test_game_end();
    test_bm_bot();
    test_laboratory_festival();
    test_council_room();
    test_moneylender();
    test_harbinger();
    test_vassal();
    test_bureaucrat();
    test_artisan();
    test_sentry();
    test_bm_council_room();
    test_chapel();
    test_witch();
    test_gardens();
    test_poacher();
    test_bandit();
    test_library();
    test_throne_room();
    test_dominiate_bots();
    test_kamdyn_engine();
    fuzz(K_KAMDYN, 5000, 2, 1);
    fuzz(K_KAMDYN, 5000, 2, 0);
    fuzz(K_KAMDYN, 2000, 2, 2);
    for (int k = 0; k < NUM_KINGDOMS; k++) {
        fuzz(k, 20000, 0, 0);
        fuzz(k, 20000, 0, 1);
        fuzz(k, 5000, 1, 1);
    }
    printf("%d/%d checks passed\n", checks - failures, checks);
    return failures != 0;
}
