#!/usr/bin/env bash
# Long pool runs (best exploration settings) on Engine Test and Deck Top, in parallel.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT/third_party/PufferLib"
STEPS=${STEPS:-200000000}
base="--train.total-timesteps $STEPS --env.opponent 2 --env.selfplay-bm-frac 0 --env.vp-coef 0 --env.vp-anneal-steps 0 --train.ent-coef 0.03 --train.gae-lambda 0.99"
run() { OMP_NUM_THREADS=4 POOL_FRAC=0.5 SAVE_EVERY=100 python ../../scripts/experiment.py "$@" 2>&1 | grep --line-buffered "^\[" ; }
run et_long $base --env.kingdom 2 &
run dt_long $base --env.kingdom 1 &
wait
