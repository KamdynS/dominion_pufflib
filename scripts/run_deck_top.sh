#!/usr/bin/env bash
# Deck Top: self-play from scratch vs warm-started from the First Game bot. Run inside `nix develop`.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT/third_party/PufferLib"
STEPS=${STEPS:-60000000}
common="--train.total-timesteps $STEPS --env.kingdom 1 --env.opponent 2 --env.selfplay-bm-frac 0 --env.vp-coef 0 --env.vp-anneal-steps 0"
run() { SAVE_EVERY=40 python ../../scripts/experiment.py "$@" 2>&1 | grep --line-buffered "^\[" ; }
run dt_self      $common
run dt_self_warm $common --load-model-path "$ROOT/results/b3_self_pure.pt"
