#!/usr/bin/env bash
# Fix the self-play drift? Same as et_long (pool + λ0.99 + ent 0.03, 200M steps) but 20% of
# envs play the Big Money bot instead of self. Three seeds. Run inside `nix develop`.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT/third_party/PufferLib"
STEPS=${STEPS:-200000000}
common="--train.total-timesteps $STEPS --env.kingdom ${KINGDOM:-2} --env.opponent 2 --env.selfplay-bm-frac 0.2 --env.vp-coef 0 --env.vp-anneal-steps 0 --train.ent-coef 0.03 --train.gae-lambda 0.99"
run() { OMP_NUM_THREADS=5 SAVE_EVERY=100 POOL_FRAC=0.5 python ../../scripts/experiment.py "$@" 2>&1 | grep --line-buffered "^\[" ; }
run ${PREFIX:-et}_anchor_s0  $common --train.seed 0  --env.seed 0 &
run ${PREFIX:-et}_anchor_s7  $common --train.seed 7  --env.seed 7 &
run ${PREFIX:-et}_anchor_s11 $common --train.seed 11 --env.seed 11 &
wait
echo "ALL DONE"
