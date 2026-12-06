#!/usr/bin/env bash
# Self-play (+ past-self pool) on the other recommended kingdoms, then one generalist
# network trained on a random kingdom per game. Run inside `nix develop`.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
"$ROOT/scripts/build_env.sh" | tail -1
cd "$ROOT/third_party/PufferLib"
STEPS=${STEPS:-50000000}
base="--env.opponent 2 --env.selfplay-bm-frac 0 --env.vp-coef 0 --env.vp-anneal-steps 0 --train.ent-coef 0.03 --train.gae-lambda 0.99"
run() { OMP_NUM_THREADS=4 POOL_FRAC=0.5 SAVE_EVERY=40 python ../../scripts/experiment.py "$@" 2>&1 | grep --line-buffered "^\[" ; }
(
  run sd_pool  $base --train.total-timesteps $STEPS --env.kingdom 3
  run soh_pool $base --train.total-timesteps $STEPS --env.kingdom 4
) &
(
  run imp_pool $base --train.total-timesteps $STEPS --env.kingdom 5
  run sg_pool  $base --train.total-timesteps $STEPS --env.kingdom 6
) &
wait
OMP_NUM_THREADS=8 POOL_FRAC=0.5 SAVE_EVERY=100 python ../../scripts/experiment.py gen_all $base \
  --train.total-timesteps 200000000 --env.kingdom -1 2>&1 | grep --line-buffered "^\["
