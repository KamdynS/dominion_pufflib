#!/usr/bin/env bash
# Does the generalist's money habit stop it finding the Engine Test engine?
# Fine-tune gen_anchor on Engine Test only (same anchored recipe), 2 seeds. Run inside `nix develop`.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT/third_party/PufferLib"
STEPS=${STEPS:-150000000}
common="--train.total-timesteps $STEPS --env.kingdom 2 --env.opponent 2 --env.selfplay-bm-frac 0.2 --env.vp-coef 0 --env.vp-anneal-steps 0 --train.ent-coef 0.03 --train.gae-lambda 0.99 --load-model-path $ROOT/results/gen_anchor.pt"
run() { OMP_NUM_THREADS=7 SAVE_EVERY=100 POOL_FRAC=0.5 python ../../scripts/experiment.py "$@" 2>&1 | grep --line-buffered "^\[" ; }
run gen_ft_s0 $common --train.seed 0 --env.seed 0 &
run gen_ft_s7 $common --train.seed 7 --env.seed 7 &
wait
echo "ALL DONE"
