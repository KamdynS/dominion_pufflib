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
static void scenario(Game* g, int cur, const int* hand, const int* deck, const int* opp_hand) {
    g->log = getenv("VERBOSE") ? stdout : NULL;
    g->names[0] = "P0"; g->names[1] = "P1";
    game_init(g, KINGDOM_FIRST_GAME, 1);
    static const int five_coppers[] = {COPPER, COPPER, COPPER, COPPER, COPPER, END};
    set_player(g, cur, hand, deck, NULL);
    set_player(g, cur ^ 1, opp_hand ? opp_hand : five_coppers, NULL, NULL);
    g->cur = (uint8_t)cur;
    g->first = (uint8_t)cur;
    start_turn(g);
    game_autoresolve(g);
}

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
    // In the First Game kingdom, pile index == CardId; the tests rely on that.
    for (int c = 0; c < NUM_CARDS; c++) CHECK(g.pile_of[c] == c);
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
    int hand[] = {SMITHY, COPPER, COPPER, COPPER, ESTATE, END};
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
    int V = VILLAGE, S = SMITHY;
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
    int M = MARKET;
    scenario(&g, 0, (int[]){MARKET, MARKET, COPPER, COPPER, COPPER, END},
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
    int Me = MERCHANT;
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
    int Mi = MILITIA, Mo = MOAT;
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
    int Ce = CELLAR;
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
    int Mn = MINE;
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
    int Re = REMODEL;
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
    int Wo = WORKSHOP;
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
    int S = SMITHY;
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
    scenario(&g, 0, (int[]){MILITIA, COPPER, COPPER, COPPER, COPPER, END}, NULL,
             (int[]){GOLD, SILVER, S, COPPER, ESTATE, END});
    step(&g, MILITIA);
    CHECK(g.dec == DEC_MILITIA && bot_bm_smithy(&g) == ESTATE);
    step(&g, ESTATE);
    CHECK(bot_bm_smithy(&g) == COPPER);

    scenario(&g, 0, (int[]){MILITIA, COPPER, COPPER, COPPER, COPPER, END}, NULL,
             (int[]){GOLD, SILVER, S, S, SILVER, END});
    step(&g, MILITIA);
    CHECK(bot_bm_smithy(&g) == S);      // second Smithy goes first
    step(&g, S);
    CHECK(bot_bm_smithy(&g) == SILVER);
}

// ---------------------------------------------------------------------------
// Fuzzing: card conservation and bookkeeping after every single step.
static int invariants_ok(const Game* g, const int* totals) {
    for (int i = 0; i < NUM_PILES; i++) {
        int n = g->supply[i] + g->trash[i];
        for (int p = 0; p < 2; p++) {
            const Player* P = &g->p[p];
            int zones = P->deck_counts[i] + P->hand[i] + P->discard[i] + P->play[i];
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
    }
    return 1;
}

static void fuzz(int games, int p0_bm, int p1_bm) {
    Game g = {0};
    int bad = 0, capped = 0;
    long steps = 0;
    for (int s = 0; s < games && bad < 5; s++) {
        uint64_t rng = rng_seed((uint64_t)s * 7919 + 13);
        game_init(&g, KINGDOM_FIRST_GAME, (uint64_t)s);
        int totals[NUM_PILES];
        for (int i = 0; i < NUM_PILES; i++) totals[i] = g.supply[i] + g.p[0].owned[i] + g.p[1].owned[i];
        uint8_t mask[NUM_ACTIONS];
        while (!g.game_over) {
            if (game_legal(&g, mask) < 1) { bad++; fprintf(stderr, "  no legal action, seed %d\n", s); break; }
            int bm = g.dec_player == 0 ? p0_bm : p1_bm;
            int a = bm ? bot_bm_smithy(&g) : bot_random(&g, &rng);
            if (game_step(&g, a)) { bad++; fprintf(stderr, "  illegal %d, seed %d\n", a, s); break; }
            steps++;
            if (!invariants_ok(&g, totals)) { bad++; fprintf(stderr, "  invariant broken, seed %d\n", s); break; }
        }
        capped += g.truncated;
    }
    printf("  fuzz %s vs %s: %d games, %ld steps, %d turn-capped\n",
           p0_bm ? "bm" : "random", p1_bm ? "bm" : "random", games, steps, capped);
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
    fuzz(20000, 0, 0);
    fuzz(20000, 0, 1);
    fuzz(5000, 1, 1);
    printf("%d/%d checks passed\n", checks - failures, checks);
    return failures != 0;
}
