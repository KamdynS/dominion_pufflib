#!/usr/bin/env bash
# Can self-play discover engines on Deck Top? Six variations, 50M steps each, two at a time.
# Run inside `nix develop`. All: pure self-play from scratch, win/loss reward.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT/third_party/PufferLib"
STEPS=${STEPS:-50000000}
HALF=6100   # per-env steps ~= 25M global
base="--train.total-timesteps $STEPS --env.kingdom 1 --env.opponent 2 --env.selfplay-bm-frac 0 --env.vp-coef 0 --env.vp-anneal-steps 0"
run() { OMP_NUM_THREADS=4 SAVE_EVERY=40 python ../../scripts/experiment.py "$@" 2>&1 | grep --line-buffered "^\[" ; }
(
  run dt_ent       $base --train.ent-coef 0.03
  run dt_lam_ent   $base --train.ent-coef 0.03 --train.gae-lambda 0.99
  run dt_explore   $base --env.explore-prob 0.5 --env.explore-cards 3
) &
(
  run dt_lam       $base --train.gae-lambda 0.99
  run dt_big       $base --train.gae-lambda 0.99 --policy.hidden-size 256 --policy.num-layers 3
  run dt_draw_fade $base --train.gae-lambda 0.99 --env.shape-draw 0.03 --env.shape-anneal-steps $HALF
) &
wait
