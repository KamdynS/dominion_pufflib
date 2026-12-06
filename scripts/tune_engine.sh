#!/usr/bin/env bash
# Grid-search the reference engine bot vs BM in the simulator. Usage: scripts/tune_engine.sh KINGDOM [games]
set -euo pipefail
cd "$(dirname "$0")/../env/dominion"
K=${1:-1}; N=${2:-3000}
T=$(mktemp -d)
for ps in 1 2 3 4 6; do for pr in 4 6 8; do for gs in 0 2 4; do for md in 5 9; do for pe in 1 2 3; do for ms in 1 3 5; do for kc in 0 3; do
  clang -O2 -march=native -std=gnu11 -w -DENG_PROV_SIZE=$ps -DENG_PROV_RACE=$pr -DENG_GOLD_SIZE=$gs -DENG_MAX_DRAW=$md \
    -DENG_PAYLOAD_EVERY=$pe -DENG_MAX_SILVER=$ms -DENG_KEEP_COPPER=$kc sim.c -o "$T/sim" 2>/dev/null
  r=$(KINGDOM=$K "$T/sim" match "$N" engine bm | sed -n 2p | awk '{print $3}')
  echo "$r ENG_PROV_SIZE=$ps ENG_PROV_RACE=$pr ENG_GOLD_SIZE=$gs ENG_MAX_DRAW=$md ENG_PAYLOAD_EVERY=$pe ENG_MAX_SILVER=$ms ENG_KEEP_COPPER=$kc"
done; done; done; done; done; done; done | sort -rn | head -10
rm -rf "$T"
