#!/usr/bin/env sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"
OUT=$(mktemp)
trap 'rm -f "$OUT"' EXIT
c++ -std=c++17 -Wall -Wextra -Werror -I"$ROOT/include" "$ROOT/tests/core_test.cpp" -o "$OUT"
"$OUT"
echo "Backgammon core tests passed."
c++ -std=c++17 -Wall -Wextra -Werror -Wno-missing-field-initializers -I"$ROOT/tests/sim" -I"$ROOT/include" \
  "$ROOT/tests/sticky_sim_test.cpp" "$ROOT/src/orb.S" -o "$OUT"
"$OUT"
