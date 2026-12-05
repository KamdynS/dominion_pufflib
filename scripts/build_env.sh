#!/usr/bin/env bash
# Link our env + config into the PufferLib checkout and build the CPU backend.
# Usage (inside `nix develop`): scripts/build_env.sh [--cu]   (default: --cpu)
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PL="$ROOT/third_party/PufferLib"
ln -sfn "$ROOT/env/dominion" "$PL/ocean/dominion"
ln -sfn "$ROOT/config/dominion.ini" "$PL/config/dominion.ini"
MODE="${1:---cpu}"
[ "$MODE" = "--cu" ] && MODE=""
cd "$PL" && bash build.sh dominion $MODE 2>&1 | grep -v '^which: no nvcc'
