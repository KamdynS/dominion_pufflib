#!/usr/bin/env bash
# Reward experiments vs Big Money + Smithy. Run inside `nix develop`.
set -euo pipefail
cd "$(dirname "$0")/../third_party/PufferLib"
STEPS=${STEPS:-30000000}
COMMON="--train.total-timesteps $STEPS --env.vp-coef 0.0 --env.vp-anneal-steps 0"
run() { python ../../scripts/experiment.py "$@" 2>&1 | grep "^\[" ; }
run r_coins   $COMMON --env.shape-coins 0.05
run r_actions $COMMON --env.shape-actions 0.05
run r_draw    $COMMON --env.shape-draw 0.05
run r_buys    $COMMON --env.shape-buys 0.05
run r_vp      --train.total-timesteps $STEPS --env.vp-coef 0.5 --env.vp-anneal-steps 0
python ../../scripts/summarize.py r_coins r_actions r_draw r_buys r_vp
