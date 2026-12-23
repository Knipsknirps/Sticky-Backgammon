#!/usr/bin/env sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
OUT=$(mktemp)
trap 'rm -f "$OUT"' EXIT
c++ -std=c++17 -Wall -Wextra -Werror -I"$ROOT/include" "$ROOT/tests/core_test.cpp" -o "$OUT"
"$OUT"
echo "Backgammon core and CrossPlay packet tests passed."
