// sim.c — command-line driver for the Dominion engine.
//   sim log   <seed> [p0] [p1]   print one full game
//   sim match <games> [p0] [p1]  win rates, game lengths, speed
// Kingdom: KINGDOM=<index> env var (0 First Game, default; 1 Deck Top; 2 Engine Test; ...;
//   7 Kamdyn's Engine).
// Policies: bm (Big Money + Smithy/Council Room), random, engine (reference Lab/Market engine),
//   dm_bm, dm_smithy, dm_militia (Dominiate's BigMoney, BigSmithy, DoubleMilitia; see bots.h),
//   bm_cr (Big Money + Council Room), kengine (Kamdyn's Engine reference engine)
#include <stdlib.h>
#include <time.h>
#include "dominion.h"
#include "bots.h"

typedef enum { POL_BM, POL_RANDOM, POL_ENGINE, POL_DM_BM, POL_DM_SMITHY, POL_DM_MILITIA,
               POL_BM_CR, POL_KENGINE } Policy;

static Policy parse_policy(const char* s) {
    if (!strcmp(s, "bm")) return POL_BM;
    if (!strcmp(s, "random")) return POL_RANDOM;
    if (!strcmp(s, "engine")) return POL_ENGINE;
    if (!strcmp(s, "dm_bm")) return POL_DM_BM;
    if (!strcmp(s, "dm_smithy")) return POL_DM_SMITHY;
    if (!strcmp(s, "dm_militia")) return POL_DM_MILITIA;
    if (!strcmp(s, "bm_cr")) return POL_BM_CR;
    if (!strcmp(s, "kengine")) return POL_KENGINE;
    fprintf(stderr, "unknown policy '%s' (bm, random, engine, dm_bm, dm_smithy, dm_militia, bm_cr, kengine)\n", s);
    exit(1);
}

static int act(const Game* g, Policy p, uint64_t* rng) {
    if (p == POL_BM_CR) return bot_bm_council(g);
    if (p == POL_KENGINE) return bot_kengine(g);
    if (p >= POL_DM_BM) return bot_dominiate(g, p - POL_DM_BM);
    return p == POL_BM ? bot_bm_smithy(g) : p == POL_ENGINE ? bot_engine(g) : bot_random(g, rng);
}

// Plays one game to completion. Returns # of decisions made.
static int kingdom = K_FIRST_GAME;

static long play(Game* g, const Policy pol[2], uint64_t seed) {
    uint64_t rng = rng_seed(seed ^ 0xD0D0D0D0ULL);
    game_init(g, KINGDOMS[kingdom].cards, seed);
    long n = 0;
    while (!g->game_over) {
        int a = act(g, pol[g->dec_player], &rng);
        if (game_step(g, a)) {
            fprintf(stderr, "illegal action %d in decision %s (seed %llu)\n",
                    a, DECISION_NAMES[g->dec], (unsigned long long)seed);
            exit(1);
        }
        n++;
    }
    return n;
}

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}

int main(int argc, char** argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: sim log <seed> [p0] [p1] | sim match <games> [p0] [p1]\n");
        return 1;
    }
    if (getenv("KINGDOM")) kingdom = atoi(getenv("KINGDOM"));
    const char* pn[2] = {argc > 3 ? argv[3] : "bm", argc > 4 ? argv[4] : "bm"};
    Policy pol[2] = {parse_policy(pn[0]), parse_policy(pn[1])};
    static Game g;  // ~1.3 KB; static just to keep it off the stack

    if (!strcmp(argv[1], "log")) {
        char n0[32], n1[32];
        snprintf(n0, sizeof n0, "P0(%s)", pn[0]);
        snprintf(n1, sizeof n1, "P1(%s)", pn[1]);
        g.log = stdout; g.names[0] = n0; g.names[1] = n1;
        play(&g, pol, strtoull(argv[2], NULL, 10));
        return 0;
    }

    if (!strcmp(argv[1], "match")) {
        long games = atol(argv[2]);
        long wins[2] = {0}, ties = 0, first_wins = 0, truncated = 0;
        long decisions = 0, turns = 0, vp[2] = {0}, actions_played[2] = {0};
        // Full-deck-turn stats per player (see PlayerStats in dominion.h).
        long full_games[2] = {0}, first_full[2] = {0}, full_turns[2] = {0}, after[2] = {0};
        long vp_after[2] = {0}, multi_vp_after[2] = {0}, multi_prov_after[2] = {0}, multi_prov[2] = {0};
        double t0 = now();
        for (long i = 0; i < games; i++) {
            long d = play(&g, pol, (uint64_t)i);
            decisions += d;
            turns += g.p[0].turns + g.p[1].turns;
            truncated += g.truncated;
            for (int p = 0; p < 2; p++) {
                vp[p] += player_vp(&g, p);
                actions_played[p] += g.p[p].stats.actions_played;
                const PlayerStats* S = &g.p[p].stats;
                full_games[p] += S->first_full_turn > 0;
                first_full[p] += S->first_full_turn;
                full_turns[p] += S->full_turns;
                after[p] += S->turns_after_full;
                vp_after[p] += S->vp_buys_after_full;
                multi_vp_after[p] += S->multi_vp_after_full;
                multi_prov_after[p] += S->multi_prov_after_full;
                multi_prov[p] += S->multi_prov_turns;
            }
            if (g.winner < 0) ties++;
            else { wins[g.winner]++; first_wins += g.winner == g.first; }
        }
        double dt = now() - t0;
        printf("%ld games  %s vs %s  (%s)\n", games, pn[0], pn[1], KINGDOMS[kingdom].name);
        printf("  P0 wins %.1f%%  P1 wins %.1f%%  ties %.1f%%  first-player wins %.1f%%  turn-capped %ld\n",
               100.0 * wins[0] / games, 100.0 * wins[1] / games, 100.0 * ties / games,
               100.0 * first_wins / games, truncated);
        printf("  avg turns/player %.2f  avg VP %.1f / %.1f  actions played/game %.1f / %.1f\n",
               turns / 2.0 / games, (double)vp[0] / games, (double)vp[1] / games,
               (double)actions_played[0] / games, (double)actions_played[1] / games);
        for (int p = 0; p < 2; p++) {
            double fg = full_games[p] ? full_games[p] : 1, af = after[p] ? after[p] : 1;
            printf("  P%d full-deck turns: in %.1f%% of games, first on turn %.1f, %.2f per game; "
                   "after first: %.2f VP cards/turn, 2+ VP buys %.1f%% of turns, 2+ Provinces %.1f%%; "
                   "2+ Province turns/game %.2f\n",
                   p, 100.0 * full_games[p] / games, first_full[p] / fg, (double)full_turns[p] / games,
                   vp_after[p] / af, 100.0 * multi_vp_after[p] / af, 100.0 * multi_prov_after[p] / af,
                   (double)multi_prov[p] / games);
        }
        printf("  avg decisions/game %.1f\n", (double)decisions / games);
        printf("  speed: %.0f games/s, %.2fM decisions/s (1 thread)\n",
               games / dt, decisions / dt / 1e6);
        return 0;
    }
    fprintf(stderr, "unknown command '%s'\n", argv[1]);
    return 1;
}
