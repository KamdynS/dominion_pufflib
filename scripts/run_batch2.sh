#!/usr/bin/env bash
# Batch 2: curriculum, combined shaping, self-play. Run inside `nix develop`.
# Schedules are in per-env steps: global ~= per_env * 4096. 100M global ~= 24400 per env.
set -euo pipefail
cd "$(dirname "$0")/../third_party/PufferLib"
STEPS=${STEPS:-100000000}
HALF=12200   # ~50M global steps
base="--train.total-timesteps $STEPS --env.vp-coef 0 --env.vp-anneal-steps 0"
cur="--env.opp-random-start 1.0 --env.opp-anneal-steps $HALF"
fade="--env.shape-anneal-steps $HALF"
run() { python ../../scripts/experiment.py "$@" 2>&1 | grep "^\[" ; }

# 1. Curriculum random -> BM, win/loss only
run b2_cur_win        $base $cur
# 2. Curriculum + VP margin fading out
run b2_cur_vp         $base $cur --env.vp-coef 0.3 --env.vp-anneal-steps $HALF
# 3. vs BM, combined shaping held constant (draw + coins + VP margin)
run b2_combo_const    $base --env.shape-draw 0.03 --env.shape-coins 0.03 --env.vp-coef 0.3
# 4. vs BM, combined shaping fading out
run b2_combo_fade     $base --env.shape-draw 0.03 --env.shape-coins 0.03 $fade --env.vp-coef 0.3 --env.vp-anneal-steps $HALF
# 5. Curriculum + combined shaping fading out
run b2_cur_combo_fade $base $cur --env.shape-draw 0.03 --env.shape-coins 0.03 $fade --env.vp-coef 0.3 --env.vp-anneal-steps $HALF
# 6. Self-play, win/loss only (10% of envs vs BM to measure)
run b2_self           $base --env.opponent 2
# 7. Self-play + draw shaping fading out (encourage exploring engines early)
run b2_self_draw      $base --env.opponent 2 --env.shape-draw 0.03 $fade

python ../../scripts/summarize.py b2_cur_win b2_cur_vp b2_combo_const b2_combo_fade b2_cur_combo_fade b2_self b2_self_draw
