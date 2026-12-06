#!/usr/bin/env bash
# What made the Engine Test engine appear? Replicate with a new seed, then remove pieces.
# 200M steps each, three in parallel. Run inside `nix develop`.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT/third_party/PufferLib"
STEPS=${STEPS:-200000000}
common="--train.total-timesteps $STEPS --env.kingdom 2 --env.opponent 2 --env.selfplay-bm-frac 0 --env.vp-coef 0 --env.vp-anneal-steps 0"
explore="--train.ent-coef 0.03 --train.gae-lambda 0.99"
run() { OMP_NUM_THREADS=5 SAVE_EVERY=100 python ../../scripts/experiment.py "$@" 2>&1 | grep --line-buffered "^\[" ; }
POOL_FRAC=0.5 run et_long_s2  $common $explore --train.seed 7 --env.seed 7 &
run et_long_nopool            $common $explore &
run et_plain_long             $common &
wait
