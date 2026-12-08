// capi.c — tiny C API over the env for Python (ctypes): watch / evaluate / play.
// Cards and actions are global CardIds (same layout as the RL env).
// Build: make libdominion.so
#include "dominion_env.h"

typedef struct {
    Dominion env;
    float obs[2 * DOM_OBS_SIZE];      // one per seat
    float action[2], reward[2], terminal[2];
    FILE* log;
} Handle;

// opponent: OPP_BM_SMITHY, OPP_RANDOM, or OPP_SELFPLAY (both seats driven by
// the caller; act for seat dom_decider()). kingdom: index or -1 (random).
Handle* dom_create(int opponent, int kingdom, unsigned long long seed) {
    Handle* h = calloc(1, sizeof(Handle));
    h->env.observations = h->obs;
    h->env.actions = h->action;
    h->env.rewards = h->reward;
    h->env.terminals = h->terminal;
    h->env.selfplay = opponent == OPP_SELFPLAY;
    h->env.num_agents = h->env.selfplay ? 2 : 1;
    h->env.base_opp = h->env.selfplay ? OPP_BM_SMITHY : opponent;
    h->env.game_opp = h->env.base_opp;
    h->env.kingdom_cfg = kingdom;
    h->env.seed_state = rng_seed(seed);
    h->env.bot_rng = rng_seed(seed ^ 0xB07B07ULL);
    return h;
}

int dom_obs_size(void) { return DOM_OBS_SIZE; }
int dom_obs_offset(const char* name) {  // for tools that remap networks (scripts/transplant.py)
    static const struct { const char* n; int v; } T[] = {
        {"decision", OBS_DECISION}, {"ctx", OBS_CTX}, {"empty_piles", OBS_EMPTY_PILES},
        {"hand", OBS_HAND}, {"play", OBS_PLAY}, {"draw", OBS_DRAW}, {"discard", OBS_DISCARD},
        {"owned", OBS_OWNED}, {"opp_owned", OBS_OPP_OWNED}, {"supply", OBS_SUPPLY},
        {"trash", OBS_TRASH}, {"mask", OBS_MASK},
    };
    for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) if (!strcmp(T[i].n, name)) return T[i].v;
    return -1;
}
int dom_num_actions(void) { return DOM_NUM_ACTIONS; }
int dom_num_cards(void) { return NUM_CARDS; }
int dom_num_kingdoms(void) { return NUM_KINGDOMS; }
const char* dom_card_name(int card) { return CARDS[card].name; }
int dom_card_impl(int card) { return CARDS[card].impl; }
const char* dom_kingdom_name(int k) { return KINGDOMS[k].name; }
int dom_kingdom_card(int k, int slot) { return KINGDOMS[k].cards[slot]; }

// Start a game. log_path: append a readable log there, or NULL for none.
void dom_new_game(Handle* h, const char* log_path, const char* name0, const char* name1) {
    if (h->log) { fclose(h->log); h->log = NULL; }
    if (log_path) h->log = fopen(log_path, "a");
    Game* g = &h->env.game;
    g->log = h->log;
    g->names[0] = name0;
    g->names[1] = name1;
    int k = h->env.kingdom_cfg;
    if (k == KINGDOM_RANDOM) k = (int)rng_below(&h->env.bot_rng, NUM_KINGDOMS);
    game_init(g, KINGDOMS[k].cards, rng_next(&h->env.seed_state));
    run_opponent(&h->env);
    write_obs(&h->env, 0);
    if (h->env.selfplay) write_obs(&h->env, 1);
    if (h->log) fflush(h->log);
}

// Observation from `seat`'s point of view.
const float* dom_obs(Handle* h, int seat) { return h->obs + seat * DOM_OBS_SIZE; }
int dom_decider(Handle* h) { return h->env.game.dec_player; }

// a: CardId or DOM_PASS. Returns 1 if the game is over, 0 if not, -1 if illegal.
int dom_step(Handle* h, int a) {
    Game* g = &h->env.game;
    int e = to_engine_action(g, a);
    if (e < 0 || game_step(g, e)) return -1;
    run_opponent(&h->env);
    write_obs(&h->env, 0);
    if (h->env.selfplay) write_obs(&h->env, 1);
    if (h->log) fflush(h->log);
    return g->game_over;
}

// Legal actions for the deciding seat, in CardId space.
int dom_legal(Handle* h, unsigned char* mask) {
    const Game* g = &h->env.game;
    uint8_t pm[NUM_ACTIONS];
    int n = game_legal(g, pm);
    memset(mask, 0, DOM_NUM_ACTIONS);
    for (int i = 0; i < NUM_PILES; i++) if (pm[i]) mask[g->pile_card[i]] = 1;
    mask[DOM_PASS] = pm[ACT_PASS];
    return n;
}

static inline int P_(Handle* h, int card) { return h->env.game.pile_of[card]; }
#define PER_CARD(name, expr) \
    int name(Handle* h, int p, int card) { int i = P_(h, card); return i < 0 ? 0 : (expr); }
PER_CARD(dom_owned, h->env.game.p[p].owned[i])
PER_CARD(dom_hand, h->env.game.p[p].hand[i])
PER_CARD(dom_play, h->env.game.p[p].play[i])
PER_CARD(dom_deck_count, h->env.game.p[p].deck_counts[i])
PER_CARD(dom_discard, h->env.game.p[p].discard[i])
int dom_in_kingdom(Handle* h, int card) { return P_(h, card) >= 0; }
int dom_supply(Handle* h, int card) { int i = P_(h, card); return i < 0 ? -1 : h->env.game.supply[i]; }
int dom_cost(Handle* h, int card) { (void)h; return CARDS[card].cost; }

int dom_decision(Handle* h) { return h->env.game.dec; }
const char* dom_decision_name(Handle* h) { return DECISION_NAMES[h->env.game.dec]; }
int dom_winner(Handle* h) { return h->env.game.winner; }
int dom_went_first(Handle* h) { return h->env.game.first == 0; }
int dom_vp(Handle* h, int p) { return player_vp(&h->env.game, p); }
int dom_turns(Handle* h, int p) { return h->env.game.p[p].turns; }
int dom_actions_played(Handle* h, int p) { return h->env.game.p[p].stats.actions_played; }
int dom_max_actions_turn(Handle* h, int p) { return h->env.game.p[p].stats.max_actions_turn; }
int dom_cards_drawn(Handle* h, int p) { return h->env.game.p[p].stats.cards_drawn_actions; }
// Full-deck-turn stats (PlayerStats in dominion.h), by name.
int dom_stat(Handle* h, int p, const char* name) {
    const PlayerStats* S = &h->env.game.p[p].stats;
#define F(f) if (!strcmp(name, #f)) return S->f;
    F(full_turns) F(first_full_turn) F(first_full_owned) F(turns_after_full) F(vp_buys_after_full)
    F(prov_buys_after_full) F(multi_vp_after_full) F(multi_prov_after_full) F(multi_prov_turns)
    F(max_actions_turn) F(max_coins_turn)
#undef F
    return -1;
}
int dom_coins(Handle* h) { return h->env.game.coins; }
int dom_actions(Handle* h) { return h->env.game.actions; }
int dom_buys(Handle* h) { return h->env.game.buys; }
int dom_ctx(Handle* h) { return h->env.game.ctx; }
int dom_current(Handle* h) { return h->env.game.cur; }
int dom_known_top(Handle* h, int p, int depth) {  // CardId of a known top card, or -1
    const Game* g = &h->env.game;
    const Player* P = &g->p[p];
    return depth < P->known_top ? g->pile_card[P->deck[P->deck_n - 1 - depth]] : -1;
}
int dom_aside(Handle* h, int k) {  // Sentry's looked-at cards, or -1
    const Game* g = &h->env.game;
    return k < g->aside_n ? g->pile_card[g->aside[k]] : -1;
}
int dom_vassal_card(Handle* h) { return h->env.game.pile_card[h->env.game.vassal_card]; }

void dom_set_log_hide(Handle* h, int mask) { h->env.game.log_hide = (uint8_t)mask; }
void dom_set_log_file(Handle* h, const char* path) {
    if (h->log) fclose(h->log);
    h->log = path ? fopen(path, "a") : NULL;
    h->env.game.log = h->log;
}

void dom_destroy(Handle* h) {
    if (h->log) fclose(h->log);
    free(h);
}
