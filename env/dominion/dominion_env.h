// dominion_env.h — PufferLib environment wrapper around the engine.
//
// Modes (per env):
//  - scripted: one learning agent (seat 0) vs a scripted bot (seat 1). The bot
//    is BM+Smithy or random; a curriculum can start with mostly-random
//    opponents and shift to BM.
//  - selfplay: two agent slots, one per seat, both driven by the same policy.
//    Every step, only the seat that must decide matters; the waiting seat sees
//    a "wait" observation whose only legal action is PASS. Zero-sum rewards.
//    In selfplay configs, a fraction of envs are "anchor" envs that play BM
//    (2 slots; slot 1 is a dummy) so we can track strength against BM.
// Who goes first is random per game (decided by the engine).
//
// Card-indexed layout: observations and actions are laid out over ALL base-set
// cards (CardId), not over this game's supply piles. Village is always the same
// input/output in every kingdom, so what the network learns about a card
// carries across kingdoms. Cards not in the current kingdom are zeros/masked.
//
// Observation = only what a human player could know (see docs/rules.md),
// followed by the legal-action mask (last DOM_NUM_ACTIONS floats), which the
// policy uses to zero out illegal actions.
#pragma once
#include <math.h>
#include <stdlib.h>
#include "dominion.h"
#include "bots.h"

enum Opponent { OPP_BM_SMITHY = 0, OPP_RANDOM = 1, OPP_SELFPLAY = 2, OPP_ENGINE = 3,
                // Dominiate ports (bots.h), evaluation only:
                OPP_DM_BIG_MONEY = 4, OPP_DM_BIG_SMITHY = 5, OPP_DM_DBL_MILITIA = 6,
                // Kamdyn's Engine yardsticks (bots.h), evaluation only:
                OPP_BM_COUNCIL = 7, OPP_KENGINE = 8 };
enum { KINGDOM_RANDOM = -1 };  // pick a kingdom uniformly per game

// RL action space: 0..NUM_CARDS-1 = "this card", DOM_PASS = pass/done.
#define DOM_PASS NUM_CARDS
#define DOM_NUM_ACTIONS (NUM_CARDS + 1)

// Observation layout (all floats). Fixed for the whole base set: adding a card
// to the engine never changes it. Append-only.
#define OBS_RESERVED_SCALARS 8
enum {
    OBS_DECISION = 0,                              // one-hot, MAX_DECISIONS-1 (all 0 = waiting)
    OBS_CTX = OBS_DECISION + MAX_DECISIONS - 1,    // gain cost cap / Cellar count
    OBS_ACTIONS, OBS_BUYS, OBS_COINS,
    OBS_MY_VP, OBS_OPP_VP, OBS_VP_DIFF,
    OBS_MY_TURNS, OBS_OPP_TURNS, OBS_WENT_FIRST, OBS_IS_MY_TURN,
    OBS_MY_DECK_SIZE, OBS_MY_DRAW_SIZE, OBS_MY_DISCARD_SIZE, OBS_OPP_HAND_SIZE,
    OBS_EMPTY_PILES,
    OBS_OPP_DECK_SIZE, OBS_OPP_DRAW_SIZE, OBS_MY_KNOWN_TOP, OBS_OPP_PUBLIC_TOP,
    OBS_HAND = OBS_OPP_PUBLIC_TOP + 1 + OBS_RESERVED_SCALARS,  // per-card blocks of NUM_CARDS
    OBS_PLAY = OBS_HAND + NUM_CARDS,
    OBS_DRAW = OBS_PLAY + NUM_CARDS,               // my draw pile composition
    OBS_DISCARD = OBS_DRAW + NUM_CARDS,
    OBS_OWNED = OBS_DISCARD + NUM_CARDS,
    OBS_OPP_OWNED = OBS_OWNED + NUM_CARDS,
    OBS_SUPPLY = OBS_OPP_OWNED + NUM_CARDS,        // fraction of starting pile left
    OBS_TRASH = OBS_SUPPLY + NUM_CARDS,
    OBS_IN_KINGDOM = OBS_TRASH + NUM_CARDS,        // 1 = this card is in the game
    OBS_ASIDE = OBS_IN_KINGDOM + NUM_CARDS,        // cards being looked at (Sentry)
    OBS_MY_TOP1 = OBS_ASIDE + NUM_CARDS,           // known top card of my deck (one-hot)
    OBS_MY_TOP2 = OBS_MY_TOP1 + NUM_CARDS,         // known 2nd card
    OBS_OPP_TOP1 = OBS_MY_TOP2 + NUM_CARDS,        // opponent's top card, if public
    OBS_OPP_PLAY = OBS_OPP_TOP1 + NUM_CARDS,       // opponent's cards in play
    OBS_MASK = OBS_OPP_PLAY + NUM_CARDS,
    DOM_OBS_SIZE = OBS_MASK + DOM_NUM_ACTIONS,
};

// Every field is averaged over finished games by PufferLib. Stats are from
// seat 0's point of view.
typedef struct {
    float perf;               // win rate (all games)
    float score;              // mean total reward
    float episode_return;
    float episode_length;     // decisions per game (both seats in selfplay)
    float win, truncated;
    float bm_game, bm_win;    // games vs BM+Smithy, and wins in them
    float turns;
    float vp, opp_vp, provinces;
    float actions_per_turn;   // engine-ness: Actions played per turn
    float max_actions_turn;
    float draw_per_turn;      // cards drawn by Action effects per turn
    float max_coins_turn;
    float illegal;            // should stay 0 with masking
    float shaped;             // shaping reward per game
    float full_turns;         // full-deck turns per game (see PlayerStats)
    float dbl_prov;           // turns with 2+ Provinces bought, per game
    float silver, gold;       // final deck composition: Silver, Gold, and
    float kingdom[10];        // ... each kingdom pile in the kingdom's order
    float n;                  // required last
} Log;

typedef struct {
    Log log;
    float* observations;
    float* actions;
    float* rewards;
    float* terminals;
    unsigned char* action_mask;
    int num_agents;
    unsigned int rng;         // env index, set by PufferLib before my_init

    Game game;
    uint64_t seed_state;
    uint64_t bot_rng;
    int kingdom_cfg;          // kingdom index, or KINGDOM_RANDOM
    int selfplay;             // 1 = both seats are agents
    int base_opp;             // scripted mode: OPP_BM_SMITHY or OPP_RANDOM
    int game_opp;             // scripted opponent for the current game

    // Curriculum (scripted mode): P(random opponent) =
    //   opp_random_start * max(0, 1 - steps / opp_anneal_steps)   (constant if anneal = 0)
    float opp_random_start, opp_anneal_steps;

    // All schedules count THIS env's steps (global steps ~= steps * num envs).
    float steps;
    // Terminal reward = (1 - c) * result + c * tanh(VP margin / 60), c decays from vp_coef.
    float vp_coef, vp_anneal_steps;
    // Per-turn shaping, paid when a seat finishes a turn:
    //   coins * (coins/8) + actions * (actions played/3) + draw * (cards drawn/5) + buys * (buys/2)
    float shape_coins, shape_actions, shape_draw, shape_buys;
    float shape_anneal_steps;
    // Exploring starts (training only): with this probability per agent seat, add
    // explore_cards random kingdom cards to that player's discard pile at game start
    // (as if bought on turns 1-2). Lets the agent experience decks it wouldn't build yet.
    float explore_prob;
    int explore_cards;

    int last_turns[2];
    float shaped[2];          // shaping paid this game, per seat
    int episode_len;
    int illegal;
} Dominion;

static inline int seat_is_agent(const Dominion* env, int seat) {
    return seat == 0 || env->selfplay;
}

static inline float decay(float coef, float steps, float anneal) {
    if (anneal <= 0) return coef;
    float frac = 1.0f - steps / anneal;
    return frac > 0 ? coef * frac : 0;
}

static inline float pile_start(const Game* g, int pile) {
    static const float base[NUM_BASE_PILES] = {46, 40, 30, 8, 8, 8, 10};
    return pile < NUM_BASE_PILES ? base[pile] : ((g->types[pile] & T_VICTORY) ? 8 : 10);
}

// Observation for `seat`, written to agent slot `seat`.
static void write_obs(Dominion* env, int seat) {
    const Game* g = &env->game;
    float* o = env->observations + seat * DOM_OBS_SIZE;
    const int me = seat, opp = seat ^ 1;
    const Player* P = &g->p[me];
    const Player* Q = &g->p[opp];
    const int deciding = !g->game_over && g->dec_player == me;
    memset(o, 0, DOM_OBS_SIZE * sizeof(float));

    if (deciding) o[OBS_DECISION + g->dec - 1] = 1.0f;
    if (g->cur == me) {
        o[OBS_ACTIONS] = g->actions / 4.0f;
        o[OBS_BUYS] = g->buys / 4.0f;
        o[OBS_COINS] = g->coins / 8.0f;
    }
    if (deciding) o[OBS_CTX] = g->ctx / 8.0f;
    int my_vp = player_vp(g, me), opp_vp = player_vp(g, opp);
    o[OBS_MY_VP] = my_vp / 30.0f;
    o[OBS_OPP_VP] = opp_vp / 30.0f;
    o[OBS_VP_DIFF] = (my_vp - opp_vp) / 30.0f;
    o[OBS_MY_TURNS] = P->turns / 30.0f;
    o[OBS_OPP_TURNS] = Q->turns / 30.0f;
    o[OBS_WENT_FIRST] = g->first == me;
    o[OBS_IS_MY_TURN] = g->cur == me;
    o[OBS_MY_DECK_SIZE] = P->owned_n / 40.0f;
    o[OBS_MY_DRAW_SIZE] = P->deck_n / 20.0f;
    o[OBS_MY_DISCARD_SIZE] = P->discard_n / 20.0f;
    o[OBS_OPP_HAND_SIZE] = Q->hand_n / 5.0f;
    o[OBS_EMPTY_PILES] = empty_piles(g) / 3.0f;
    o[OBS_OPP_DECK_SIZE] = Q->owned_n / 40.0f;
    o[OBS_OPP_DRAW_SIZE] = Q->deck_n / 20.0f;
    o[OBS_MY_KNOWN_TOP] = P->known_top / 2.0f;
    o[OBS_OPP_PUBLIC_TOP] = Q->public_top / 2.0f;

    for (int i = 0; i < NUM_PILES; i++) {
        const int c = g->pile_card[i];
        o[OBS_HAND + c] = P->hand[i] / 5.0f;
        o[OBS_PLAY + c] = P->play[i] / 5.0f;
        o[OBS_DRAW + c] = P->deck_counts[i] / 10.0f;
        o[OBS_DISCARD + c] = P->discard[i] / 10.0f;
        o[OBS_OWNED + c] = P->owned[i] / 10.0f;
        o[OBS_OPP_OWNED + c] = Q->owned[i] / 10.0f;
        o[OBS_SUPPLY + c] = g->supply[i] / pile_start(g, i);
        o[OBS_TRASH + c] = g->trash[i] / 5.0f;
        o[OBS_IN_KINGDOM + c] = 1.0f;
        o[OBS_OPP_PLAY + c] = Q->play[i] / 5.0f;
    }
    if (g->aside_owner == me || g->aside_public)  // Sentry/Library: private; Bandit: public
        for (int k = 0; k < g->aside_n; k++) o[OBS_ASIDE + g->pile_card[g->aside[k]]] += 1.0f;
    if (P->known_top >= 1) o[OBS_MY_TOP1 + g->pile_card[P->deck[P->deck_n - 1]]] = 1.0f;
    if (P->known_top >= 2) o[OBS_MY_TOP2 + g->pile_card[P->deck[P->deck_n - 2]]] = 1.0f;
    if (Q->public_top >= 1) o[OBS_OPP_TOP1 + g->pile_card[Q->deck[Q->deck_n - 1]]] = 1.0f;

    uint8_t pmask[NUM_ACTIONS], mask[DOM_NUM_ACTIONS];
    memset(mask, 0, DOM_NUM_ACTIONS);
    if (deciding) {
        game_legal(g, pmask);
        for (int i = 0; i < NUM_PILES; i++) if (pmask[i]) mask[g->pile_card[i]] = 1;
        mask[DOM_PASS] = pmask[ACT_PASS];
    } else {
        mask[DOM_PASS] = 1;  // waiting: only PASS
    }
    unsigned char* am = env->action_mask ? env->action_mask + seat * DOM_NUM_ACTIONS : NULL;
    for (int a = 0; a < DOM_NUM_ACTIONS; a++) {
        o[OBS_MASK + a] = mask[a];
        if (am) am[a] = mask[a];
    }
}

// RL action (CardId or DOM_PASS) -> engine action (pile or ACT_PASS); -1 if invalid.
static inline int to_engine_action(const Game* g, int a) {
    if (a == DOM_PASS) return ACT_PASS;
    if (a < 0 || a >= NUM_CARDS) return -1;
    return g->pile_of[a];
}

static void write_all_obs(Dominion* env) {
    write_obs(env, 0);
    if (env->num_agents == 2) {
        if (env->selfplay) write_obs(env, 1);
        else {  // anchor env dummy slot: blank "wait" observation
            float* o = env->observations + DOM_OBS_SIZE;
            memset(o, 0, DOM_OBS_SIZE * sizeof(float));
            o[OBS_MASK + DOM_PASS] = 1;
            if (env->action_mask) {
                memset(env->action_mask + DOM_NUM_ACTIONS, 0, DOM_NUM_ACTIONS);
                env->action_mask[DOM_NUM_ACTIONS + DOM_PASS] = 1;
            }
        }
    }
}

// Scripted mode: play the bot's decisions until an agent must act or the game ends.
static void run_opponent(Dominion* env) {
    Game* g = &env->game;
    while (!g->game_over && !seat_is_agent(env, g->dec_player)) {
        int o = env->game_opp;
        int a = o == OPP_RANDOM ? bot_random(g, &env->bot_rng)
              : o == OPP_ENGINE ? bot_engine(g)
              : o == OPP_BM_COUNCIL ? bot_bm_council(g)
              : o == OPP_KENGINE ? bot_kengine(g)
              : o >= OPP_DM_BIG_MONEY ? bot_dominiate(g, o - OPP_DM_BIG_MONEY) : bot_bm_smithy(g);
        game_step(g, a);
    }
}

static void new_game(Dominion* env) {
    if (!env->selfplay) {
        float p = decay(env->opp_random_start, env->steps, env->opp_anneal_steps);
        float u = (rng_next(&env->bot_rng) >> 40) / (float)(1 << 24);
        env->game_opp = (env->base_opp == OPP_RANDOM || u < p) ? OPP_RANDOM : OPP_BM_SMITHY;
    }
    env->game.log = NULL;
    int k = env->kingdom_cfg;
    if (k == KINGDOM_RANDOM) k = (int)rng_below(&env->bot_rng, NUM_KINGDOMS);
    game_init(&env->game, KINGDOMS[k].cards, rng_next(&env->seed_state));
    for (int s = 0; s < 2 && env->explore_prob > 0; s++) {
        if (!seat_is_agent(env, s)) continue;
        float u = (rng_next(&env->bot_rng) >> 40) / (float)(1 << 24);
        if (u >= env->explore_prob) continue;
        for (int n = 0; n < env->explore_cards; n++) {
            int pile = NUM_BASE_PILES + (int)rng_below(&env->bot_rng, NUM_PILES - NUM_BASE_PILES);
            if (env->game.supply[pile]) gain(&env->game, s, pile, TO_DISCARD);
        }
    }
    env->episode_len = 0;
    env->illegal = 0;
    env->last_turns[0] = env->last_turns[1] = 0;
    env->shaped[0] = env->shaped[1] = 0;
    run_opponent(env);
}

static void add_log(Dominion* env, float reward) {
    const Game* g = &env->game;
    const Player* P = &g->p[0];
    Log* l = &env->log;
    int won = g->winner == 0;
    int vs_bm = !env->selfplay && env->game_opp == OPP_BM_SMITHY;
    float turns = P->turns > 0 ? P->turns : 1;
    l->perf += won;
    l->score += reward;
    l->episode_return += reward;
    l->episode_length += env->episode_len;
    l->win += won;
    l->truncated += g->truncated;
    l->bm_game += vs_bm;
    l->bm_win += vs_bm && won;
    l->turns += P->turns;
    l->vp += player_vp(g, 0);
    l->opp_vp += player_vp(g, 1);
    l->provinces += P->owned[PROVINCE];
    l->actions_per_turn += P->stats.actions_played / turns;
    l->max_actions_turn += P->stats.max_actions_turn;
    l->draw_per_turn += P->stats.cards_drawn_actions / turns;
    l->max_coins_turn += P->stats.max_coins_turn;
    l->illegal += env->illegal;
    l->shaped += env->shaped[0];
    l->full_turns += P->stats.full_turns;
    l->dbl_prov += P->stats.multi_prov_turns;
    l->silver += P->owned[SILVER];
    l->gold += P->owned[GOLD];
    for (int k = 0; k < 10; k++) l->kingdom[k] += P->owned[NUM_BASE_PILES + k];
    l->n += 1;
}

// Terminal reward for `seat`.
static float final_reward(Dominion* env, int seat) {
    const Game* g = &env->game;
    float r = g->winner == seat ? 1.0f : (g->winner < 0 ? 0.0f : -1.0f);
    if (g->truncated) r = -1.0f;
    float c = decay(env->vp_coef, env->steps, env->vp_anneal_steps);
    if (c != 0.0f) {
        // Blend so r stays in [-1, 1]: PufferLib clamps rewards to [-1, 1],
        // so anything added on top of a -1 loss would be erased. tanh keeps
        // a gradient even in blowouts (a hard clamp would not).
        float margin = tanhf((player_vp(g, seat) - player_vp(g, seat ^ 1)) / 60.0f);
        r = (1.0f - c) * r + c * margin;
    }
    return r;
}

void c_reset(Dominion* env) {
    new_game(env);
    write_all_obs(env);
}

void c_step(Dominion* env) {
    Game* g = &env->game;
    for (int k = 0; k < env->num_agents; k++) {
        env->rewards[k] = 0;
        env->terminals[k] = 0;
    }
    int seat = g->dec_player;  // always an agent seat here
    int a = to_engine_action(g, (int)env->actions[env->selfplay ? seat : 0]);

    if (a < 0 || game_step(g, a)) {
        // Illegal (should not happen with masking): take the first legal action.
        env->illegal++;
        uint8_t mask[NUM_ACTIONS];
        game_legal(g, mask);
        int b = mask[ACT_PASS] ? ACT_PASS : 0;
        while (!mask[b]) b++;
        game_step(g, b);
    }
    env->episode_len++;
    env->steps++;
    run_opponent(env);

    // Shaping for each agent turn completed during this step.
    float sc = decay(1.0f, env->steps, env->shape_anneal_steps);
    for (int s = 0; s < 2; s++) {
        if (!seat_is_agent(env, s)) continue;
        const Player* P = &g->p[s];
        if (P->turns == env->last_turns[s]) continue;
        env->last_turns[s] = P->turns;
        const PlayerStats* S = &P->stats;
        float sh = sc * (env->shape_coins * S->last_coins / 8.0f
                       + env->shape_actions * S->last_actions / 3.0f
                       + env->shape_draw * S->last_drawn / 5.0f
                       + env->shape_buys * S->last_buys / 2.0f);
        env->rewards[s] += sh;
        env->shaped[s] += sh;
    }

    if (g->game_over) {
        float r0 = final_reward(env, 0);
        env->rewards[0] += r0;
        env->terminals[0] = 1;
        if (env->selfplay) {
            env->rewards[1] += final_reward(env, 1);
            env->terminals[1] = 1;
        }
        add_log(env, env->shaped[0] + r0);
        new_game(env);
    }
    write_all_obs(env);
}

void c_render(Dominion* env) {
    const Game* g = &env->game;
    printf("turn %d/%d  VP %d-%d  decision=%s  coins=%d\n", g->p[0].turns, g->p[1].turns,
           player_vp(g, 0), player_vp(g, 1), DECISION_NAMES[g->dec], g->coins);
}

void c_close(Dominion* env) { (void)env; }
