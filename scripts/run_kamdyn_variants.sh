#!/usr/bin/env bash
# Kamdyn's Engine: does the result depend on the settings? One seed each, 200M steps,
# all four in parallel. Baseline = scripts/run_anchor.sh (pool, 20% BM anchors, entropy 0.03,
# λ 0.99, MLP 2x128). Each variant changes one thing. Run inside `nix develop`.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT/third_party/PufferLib"
STEPS=${STEPS:-200000000}
S=${SEED:-0}
base="--train.total-timesteps $STEPS --env.kingdom 7 --env.opponent 2 --env.vp-coef 0 --env.vp-anneal-steps 0 --train.seed $S --env.seed $S"
run() { OMP_NUM_THREADS=4 SAVE_EVERY=100 POOL_FRAC=0.5 python ../../scripts/experiment.py "$@" 2>&1 | grep --line-buffered "^\[" ; }
run ke_noanchor_s$S $base --env.selfplay-bm-frac 0   --train.ent-coef 0.03 --train.gae-lambda 0.99 &
run ke_ent06_s$S    $base --env.selfplay-bm-frac 0.2 --train.ent-coef 0.06 --train.gae-lambda 0.99 &
run ke_lam095_s$S   $base --env.selfplay-bm-frac 0.2 --train.ent-coef 0.03 --train.gae-lambda 0.95 &
run ke_big_s$S      $base --env.selfplay-bm-frac 0.2 --train.ent-coef 0.03 --train.gae-lambda 0.99 \
                    --policy.hidden-size 256 --policy.num-layers 3 &
wait
echo "ALL DONE"
