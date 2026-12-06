#!/usr/bin/env bash
# Generalist (random kingdom per game) with pool + BM anchors, long enough (~85M steps per
# kingdom) for the Engine Test engine to appear. Run inside `nix develop`.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT/third_party/PufferLib"
STEPS=${STEPS:-600000000}
OMP_NUM_THREADS=14 POOL_FRAC=0.5 SAVE_EVERY=100 python ../../scripts/experiment.py gen_anchor \
  --env.opponent 2 --env.selfplay-bm-frac 0.2 --env.vp-coef 0 --env.vp-anneal-steps 0 \
  --train.ent-coef 0.03 --train.gae-lambda 0.99 --train.total-timesteps $STEPS --env.kingdom -1 \
  2>&1 | grep --line-buffered "^\["
echo "ALL DONE"
