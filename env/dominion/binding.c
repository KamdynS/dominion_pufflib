// binding.c — PufferLib 4.0 glue. Built by third_party/PufferLib/build.sh.
#include "dominion_env.h"

#define OBS_SIZE DOM_OBS_SIZE
#define NUM_ATNS 1
#define ACT_SIZES {DOM_NUM_ACTIONS}
#define OBS_TENSOR_T FloatTensor
#define MY_ACTION_MASK DOM_NUM_ACTIONS  // used natively by the CUDA trainer

#define Env Dominion
#include "vecenv.h"

void my_init(Env* env, Dict* kwargs) {
    int opponent = (int)dict_get(kwargs, "opponent")->value;
    env->kingdom_cfg = (int)dict_get(kwargs, "kingdom")->value;
    float anchor_frac = (float)dict_get(kwargs, "selfplay_bm_frac")->value;
    env->selfplay = opponent == OPP_SELFPLAY;
    env->base_opp = env->selfplay ? OPP_BM_SMITHY : opponent;
    // Selfplay configs: every env has 2 slots (keeps total_agents exact). A
    // fraction are "anchor" envs: agent (seat 0) vs BM, slot 1 a dummy.
    env->num_agents = env->selfplay ? 2 : 1;
    if (env->selfplay && (env->rng % 1000) < (unsigned)(anchor_frac * 1000)) env->selfplay = 0;
    env->opp_random_start = (float)dict_get(kwargs, "opp_random_start")->value;
    env->opp_anneal_steps = (float)dict_get(kwargs, "opp_anneal_steps")->value;
    env->vp_coef = (float)dict_get(kwargs, "vp_coef")->value;
    env->vp_anneal_steps = (float)dict_get(kwargs, "vp_anneal_steps")->value;
    env->shape_coins = (float)dict_get(kwargs, "shape_coins")->value;
    env->shape_actions = (float)dict_get(kwargs, "shape_actions")->value;
    env->shape_draw = (float)dict_get(kwargs, "shape_draw")->value;
    env->shape_buys = (float)dict_get(kwargs, "shape_buys")->value;
    env->shape_anneal_steps = (float)dict_get(kwargs, "shape_anneal_steps")->value;
    env->explore_prob = (float)dict_get(kwargs, "explore_prob")->value;
    env->explore_cards = (int)dict_get(kwargs, "explore_cards")->value;
    uint64_t seed = (uint64_t)dict_get(kwargs, "seed")->value;
    env->seed_state = rng_seed(seed * 1000003ULL + env->rng);
    env->bot_rng = rng_seed(env->seed_state ^ 0xB07B07ULL);
}

// PufferLib's CPU logger holds at most 31 keys (+ "n"), unchecked in release
// builds. Keep the total under that. Kingdom piles are logged by position
// (own_k0..own_k9 = the kingdom's cards in KINGDOMS[] order).
static const char* KINGDOM_KEYS[10] = {
    "own_k0", "own_k1", "own_k2", "own_k3", "own_k4", "own_k5", "own_k6", "own_k7", "own_k8", "own_k9",
};

void my_log(Log* log, Dict* out) {
    dict_set(out, "perf", log->perf);
    dict_set(out, "score", log->score);
    dict_set(out, "episode_return", log->episode_return);
    dict_set(out, "episode_length", log->episode_length);
    dict_set(out, "win", log->win);
    dict_set(out, "truncated", log->truncated);
    // Fields are averages over all games, so the ratio is the win rate vs BM.
    dict_set(out, "win_vs_bm", log->bm_game > 0 ? log->bm_win / log->bm_game : 0);
    dict_set(out, "bm_frac", log->bm_game);
    dict_set(out, "turns", log->turns);
    dict_set(out, "vp", log->vp);
    dict_set(out, "opp_vp", log->opp_vp);
    dict_set(out, "provinces", log->provinces);
    dict_set(out, "actions_per_turn", log->actions_per_turn);
    dict_set(out, "max_actions_turn", log->max_actions_turn);
    dict_set(out, "draw_per_turn", log->draw_per_turn);
    dict_set(out, "max_coins_turn", log->max_coins_turn);
    dict_set(out, "illegal", log->illegal);
    // "shaped" (reward shaping) is no longer logged: the logger is at its 31-key limit.
    dict_set(out, "full_turns", log->full_turns);
    dict_set(out, "dbl_prov", log->dbl_prov);
    dict_set(out, "own_silver", log->silver);
    dict_set(out, "own_gold", log->gold);
    for (int k = 0; k < 10; k++) dict_set(out, KINGDOM_KEYS[k], log->kingdom[k]);
}
