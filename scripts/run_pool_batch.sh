#!/usr/bin/env bash
# Positive control (Engine Test kingdom) and past-self pool. 50M steps each, two at a time.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT/third_party/PufferLib"
STEPS=${STEPS:-50000000}
base="--train.total-timesteps $STEPS --env.opponent 2 --env.selfplay-bm-frac 0 --env.vp-coef 0 --env.vp-anneal-steps 0"
run() { OMP_NUM_THREADS=4 SAVE_EVERY=40 python ../../scripts/experiment.py "$@" 2>&1 | grep --line-buffered "^\[" ; }
pool() { POOL_FRAC=0.5 run "$@"; }
(
  run  et_self          $base --env.kingdom 2
  pool et_pool          $base --env.kingdom 2
) &
(
  pool dt_pool          $base --env.kingdom 1
  pool dt_pool_lam_ent  $base --env.kingdom 1 --train.ent-coef 0.03 --train.gae-lambda 0.99
) &
wait
