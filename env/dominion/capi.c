// capi.c — tiny C API over the env for Python (ctypes): watch / evaluate trained bots.
// Build: make libdominion.so
#include "dominion_env.h"

typedef struct {
    Dominion env;
    float obs[DOM_OBS_SIZE];
    float action, reward, terminal;
    FILE* log;
} Handle;

Handle* dom_create(int opponent, unsigned long long seed) {
    Handle* h = calloc(1, sizeof(Handle));
    h->env.observations = h->obs;
    h->env.actions = &h->action;
    h->env.rewards = &h->reward;
    h->env.terminals = &h->terminal;
    h->env.num_agents = 1;
    h->env.base_opp = opponent;
    h->env.game_opp = opponent;
    h->env.seed_state = rng_seed(seed);
    h->env.bot_rng = rng_seed(seed ^ 0xB07B07ULL);
    return h;
}

int dom_obs_size(void) { return DOM_OBS_SIZE; }
int dom_num_actions(void) { return NUM_ACTIONS; }
const char* dom_pile_name(int pile) {
    int card = pile < NUM_BASE_PILES ? pile : KINGDOM_FIRST_GAME[pile - NUM_BASE_PILES];
    return CARDS[card].name;
}

// Start a game. log_path: append a readable log there, or NULL for none.
void dom_new_game(Handle* h, const char* log_path) {
    if (h->log) { fclose(h->log); h->log = NULL; }
    if (log_path) h->log = fopen(log_path, "a");
    Game* g = &h->env.game;
    g->log = h->log;
    g->names[0] = "Bot";
    g->names[1] = h->env.base_opp == OPP_RANDOM ? "Random" : "BigMoney";
    game_init(g, KINGDOM_FIRST_GAME, rng_next(&h->env.seed_state));
    run_opponent(&h->env);
    write_obs(&h->env, 0);
}

const float* dom_obs(Handle* h) { return h->obs; }

// Returns 1 if the game is over, 0 if not, -1 if the action was illegal.
int dom_step(Handle* h, int a) {
    Game* g = &h->env.game;
    if (game_step(g, a)) return -1;
    run_opponent(&h->env);
    write_obs(&h->env, 0);
    if (g->game_over && h->log) fflush(h->log);
    return g->game_over;
}

int dom_decision(Handle* h) { return h->env.game.dec; }
int dom_winner(Handle* h) { return h->env.game.winner; }
int dom_went_first(Handle* h) { return h->env.game.first == 0; }
int dom_vp(Handle* h, int p) { return player_vp(&h->env.game, p); }
int dom_turns(Handle* h, int p) { return h->env.game.p[p].turns; }
int dom_owned(Handle* h, int p, int pile) { return h->env.game.p[p].owned[pile]; }
int dom_actions_played(Handle* h, int p) { return h->env.game.p[p].stats.actions_played; }
int dom_max_actions_turn(Handle* h, int p) { return h->env.game.p[p].stats.max_actions_turn; }
int dom_cards_drawn(Handle* h, int p) { return h->env.game.p[p].stats.cards_drawn_actions; }

void dom_destroy(Handle* h) {
    if (h->log) fclose(h->log);
    free(h);
}
