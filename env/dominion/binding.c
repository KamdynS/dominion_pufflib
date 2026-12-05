// binding.c — PufferLib 4.0 glue. Built by third_party/PufferLib/build.sh.
#include "dominion_env.h"

#define OBS_SIZE DOM_OBS_SIZE
#define NUM_ATNS 1
#define ACT_SIZES {NUM_ACTIONS}
#define OBS_TENSOR_T FloatTensor
#define MY_ACTION_MASK NUM_ACTIONS  // used natively by the CUDA trainer

#define Env Dominion
#include "vecenv.h"

void my_init(Env* env, Dict* kwargs) {
    env->num_agents = 1;
    env->opponent = (int)dict_get(kwargs, "opponent")->value;
    env->vp_coef = (float)dict_get(kwargs, "vp_coef")->value;
    env->vp_anneal_steps = (float)dict_get(kwargs, "vp_anneal_steps")->value;
    env->shape_coins = (float)dict_get(kwargs, "shape_coins")->value;
    env->shape_actions = (float)dict_get(kwargs, "shape_actions")->value;
    env->shape_draw = (float)dict_get(kwargs, "shape_draw")->value;
    env->shape_buys = (float)dict_get(kwargs, "shape_buys")->value;
    env->shape_anneal_steps = (float)dict_get(kwargs, "shape_anneal_steps")->value;
    uint64_t seed = (uint64_t)dict_get(kwargs, "seed")->value;
    env->seed_state = rng_seed(seed * 1000003ULL + env->rng);
    env->bot_rng = rng_seed(env->seed_state ^ 0xB07B07ULL);
}

// PufferLib's CPU logger holds at most 31 keys (+ "n"), unchecked in release
// builds. Keep the total under that. Copper/Estate/Duchy/Province/Curse are
// left out here (provinces is logged above; full decks come from eval).
static const char* OWNED_KEYS[NUM_PILES] = {
    NULL, "own_silver", "own_gold", NULL, NULL, NULL, NULL,
    "own_cellar", "own_market", "own_merchant", "own_militia", "own_mine", "own_moat",
    "own_remodel", "own_smithy", "own_village", "own_workshop",
};

void my_log(Log* log, Dict* out) {
    dict_set(out, "perf", log->perf);
    dict_set(out, "score", log->score);
    dict_set(out, "episode_return", log->episode_return);
    dict_set(out, "episode_length", log->episode_length);
    dict_set(out, "win", log->win);
    dict_set(out, "truncated", log->truncated);
    // won_first / went_first etc. are averaged over all games; ratio gives per-seat win rate
    dict_set(out, "win_when_first", log->went_first > 0 ? log->won_first / log->went_first : 0);
    dict_set(out, "win_when_second", log->went_first < 1 ? log->won_second / (1 - log->went_first) : 0);
    dict_set(out, "turns", log->turns);
    dict_set(out, "vp", log->vp);
    dict_set(out, "opp_vp", log->opp_vp);
    dict_set(out, "provinces", log->provinces);
    dict_set(out, "actions_per_turn", log->actions_per_turn);
    dict_set(out, "max_actions_turn", log->max_actions_turn);
    dict_set(out, "draw_per_turn", log->draw_per_turn);
    dict_set(out, "max_coins_turn", log->max_coins_turn);
    dict_set(out, "illegal", log->illegal);
    dict_set(out, "shaped", log->shaped);
    for (int i = 0; i < NUM_PILES; i++)
        if (OWNED_KEYS[i]) dict_set(out, OWNED_KEYS[i], log->owned[i]);
}
