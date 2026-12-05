// dominion_env.h — PufferLib environment wrapper around the engine.
//
// One learning agent (seat 0) vs a scripted opponent (seat 1). Who goes first
// is random per game (decided by the engine). Each env step = one agent
// decision; opponent decisions are played inside the step.
//
// Observation = only what a human player could know (see docs/rules.md),
// followed by the legal-action mask (last NUM_ACTIONS floats), which the
// policy uses to zero out illegal actions.
#pragma once
#include <math.h>
#include <stdlib.h>
#include "dominion.h"
#include "bots.h"

enum Opponent { OPP_BM_SMITHY = 0, OPP_RANDOM = 1 };

// Observation layout (all floats)
enum {
    OBS_DECISION = 0,                              // one-hot, NUM_DECISIONS-1 (no "none")
    OBS_CTX = OBS_DECISION + NUM_DECISIONS - 1,    // gain cost cap / Cellar count
    OBS_ACTIONS, OBS_BUYS, OBS_COINS,
    OBS_MY_VP, OBS_OPP_VP, OBS_VP_DIFF,
    OBS_MY_TURNS, OBS_OPP_TURNS, OBS_WENT_FIRST, OBS_IS_MY_TURN,
    OBS_MY_DECK_SIZE, OBS_MY_DRAW_SIZE, OBS_MY_DISCARD_SIZE, OBS_OPP_HAND_SIZE,
    OBS_EMPTY_PILES,
    OBS_HAND,                                      // per-pile blocks of NUM_PILES
    OBS_PLAY = OBS_HAND + NUM_PILES,
    OBS_DRAW = OBS_PLAY + NUM_PILES,               // my draw pile composition
    OBS_DISCARD = OBS_DRAW + NUM_PILES,
    OBS_OWNED = OBS_DISCARD + NUM_PILES,
    OBS_OPP_OWNED = OBS_OWNED + NUM_PILES,
    OBS_SUPPLY = OBS_OPP_OWNED + NUM_PILES,        // fraction of starting pile left
    OBS_TRASH = OBS_SUPPLY + NUM_PILES,
    OBS_MASK = OBS_TRASH + NUM_PILES,
    DOM_OBS_SIZE = OBS_MASK + NUM_ACTIONS,
};

// Every field is averaged over finished episodes by PufferLib.
typedef struct {
    float perf;               // win rate
    float score;              // mean terminal reward
    float episode_return;
    float episode_length;     // agent decisions per game
    float win, tie, loss, truncated, went_first, won_first, won_second;
    float turns;              // agent turns per game
    float vp, opp_vp, vp_diff, provinces;
    float actions_per_turn;   // engine-ness: Actions played per turn
    float max_actions_turn;
    float draw_per_turn;      // cards drawn by Action effects per turn
    float max_coins_turn;
    float illegal;            // should stay 0 with masking
    float shaped;             // shaping reward per game
    float owned[NUM_PILES];   // final deck composition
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
    unsigned int rng;         // set by PufferLib before my_init

    Game game;
    uint64_t seed_state;
    uint64_t bot_rng;
    int opponent;
    float vp_coef;            // VP-margin shaping at game end (0 = win/loss only)...
    float vp_anneal_steps;    // ...decayed linearly to 0 over this many of THIS env's
                              // steps (global steps ~= this * total_agents). 0 = no decay.
    float steps;
    // Per-turn shaping, paid when the agent finishes a turn:
    //   coins * (coins/8) + actions * (actions played/3) + draw * (cards drawn/5) + buys * (buys/2)
    float shape_coins, shape_actions, shape_draw, shape_buys;
    float shape_anneal_steps;  // like vp_anneal_steps; 0 = constant
    int last_turns;
    float shaped;              // shaping reward accumulated this game (for logging)
    int episode_len;
    int illegal;
} Dominion;

static void write_obs(Dominion* env) {
    const Game* g = &env->game;
    float* o = env->observations;
    const int me = 0, opp = 1;
    const Player* P = &g->p[me];
    const Player* Q = &g->p[opp];
    memset(o, 0, DOM_OBS_SIZE * sizeof(float));

    if (g->dec > DEC_NONE) o[OBS_DECISION + g->dec - 1] = 1.0f;
    o[OBS_CTX] = g->ctx / 8.0f;
    o[OBS_ACTIONS] = g->actions / 4.0f;
    o[OBS_BUYS] = g->buys / 4.0f;
    o[OBS_COINS] = g->coins / 8.0f;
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

    static const float pile_start[NUM_PILES] = {46, 40, 30, 8, 8, 8, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10};
    for (int i = 0; i < NUM_PILES; i++) {
        o[OBS_HAND + i] = P->hand[i] / 5.0f;
        o[OBS_PLAY + i] = P->play[i] / 5.0f;
        o[OBS_DRAW + i] = P->deck_counts[i] / 10.0f;
        o[OBS_DISCARD + i] = P->discard[i] / 10.0f;
        o[OBS_OWNED + i] = P->owned[i] / 10.0f;
        o[OBS_OPP_OWNED + i] = Q->owned[i] / 10.0f;
        o[OBS_SUPPLY + i] = g->supply[i] / pile_start[i];
        o[OBS_TRASH + i] = g->trash[i] / 5.0f;
    }

    uint8_t mask[NUM_ACTIONS];
    game_legal(g, mask);
    for (int a = 0; a < NUM_ACTIONS; a++) {
        o[OBS_MASK + a] = mask[a];
        if (env->action_mask) env->action_mask[a] = mask[a];
    }
}

// Play opponent decisions until the agent must act or the game ends.
static void run_opponent(Dominion* env) {
    Game* g = &env->game;
    while (!g->game_over && g->dec_player != 0) {
        int a = env->opponent == OPP_RANDOM ? bot_random(g, &env->bot_rng) : bot_bm_smithy(g);
        game_step(g, a);
    }
}

static void new_game(Dominion* env) {
    env->game.log = NULL;
    game_init(&env->game, KINGDOM_FIRST_GAME, rng_next(&env->seed_state));
    env->episode_len = 0;
    env->illegal = 0;
    env->last_turns = 0;
    env->shaped = 0;
    run_opponent(env);
}

static void add_log(Dominion* env, float reward) {
    const Game* g = &env->game;
    const Player* P = &g->p[0];
    Log* l = &env->log;
    int won = g->winner == 0, tied = g->winner < 0;
    float turns = P->turns > 0 ? P->turns : 1;
    l->perf += won;
    l->score += reward;
    l->episode_return += reward;
    l->episode_length += env->episode_len;
    l->win += won;
    l->tie += tied;
    l->loss += !won && !tied;
    l->truncated += g->truncated;
    l->went_first += g->first == 0;
    l->won_first += won && g->first == 0;
    l->won_second += won && g->first == 1;
    l->turns += P->turns;
    l->vp += player_vp(g, 0);
    l->opp_vp += player_vp(g, 1);
    l->vp_diff += player_vp(g, 0) - player_vp(g, 1);
    l->provinces += P->owned[PROVINCE];
    l->actions_per_turn += P->stats.actions_played / turns;
    l->max_actions_turn += P->stats.max_actions_turn;
    l->draw_per_turn += P->stats.cards_drawn_actions / turns;
    l->max_coins_turn += P->stats.max_coins_turn;
    l->illegal += env->illegal;
    l->shaped += env->shaped;
    for (int i = 0; i < NUM_PILES; i++) l->owned[i] += P->owned[i];
    l->n += 1;
}

void c_reset(Dominion* env) {
    new_game(env);
    write_obs(env);
}

void c_step(Dominion* env) {
    Game* g = &env->game;
    int a = (int)env->actions[0];
    env->rewards[0] = 0;
    env->terminals[0] = 0;

    if (game_step(g, a)) {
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
    const Player* P = &g->p[0];
    if (P->turns != env->last_turns) {
        env->last_turns = P->turns;
        const PlayerStats* S = &P->stats;
        float sh = env->shape_coins * S->last_coins / 8.0f
                 + env->shape_actions * S->last_actions / 3.0f
                 + env->shape_draw * S->last_drawn / 5.0f
                 + env->shape_buys * S->last_buys / 2.0f;
        if (env->shape_anneal_steps > 0) {
            float frac = 1.0f - env->steps / env->shape_anneal_steps;
            sh *= frac > 0 ? frac : 0;
        }
        env->rewards[0] += sh;
        env->shaped += sh;
    }

    if (g->game_over) {
        float r = g->winner == 0 ? 1.0f : (g->winner < 0 ? 0.0f : -1.0f);
        if (g->truncated) r = -1.0f;
        float coef = env->vp_coef;
        if (env->vp_anneal_steps > 0) {
            float frac = 1.0f - env->steps / env->vp_anneal_steps;
            coef *= frac > 0 ? frac : 0;
        }
        if (coef != 0.0f) {
            // Blend so r stays in [-1, 1]: PufferLib clamps rewards to [-1, 1],
            // so anything added on top of a -1 loss would be erased. tanh keeps
            // a gradient even in blowouts (a hard clamp would not).
            float margin = tanhf((player_vp(g, 0) - player_vp(g, 1)) / 60.0f);
            r = (1.0f - coef) * r + coef * margin;
        }
        env->rewards[0] += r;
        env->terminals[0] = 1;
        add_log(env, env->shaped + r);
        new_game(env);
    }
    write_obs(env);
}

void c_render(Dominion* env) {
    const Game* g = &env->game;
    printf("turn %d/%d  VP %d-%d  decision=%s  coins=%d\n", g->p[0].turns, g->p[1].turns,
           player_vp(g, 0), player_vp(g, 1), DECISION_NAMES[g->dec], g->coins);
}

void c_close(Dominion* env) { (void)env; }
