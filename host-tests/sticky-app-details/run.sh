#!/bin/sh
set -eu
cd "$(dirname "$0")"
OUT="${TMPDIR:-/tmp}/sticky-app-details-tests"
mkdir -p "$OUT"
"${CXX:-c++}" -std=c++17 -O1 -UNDEBUG -Wall -Wextra -Werror -Wno-missing-field-initializers \
  -fsanitize=address,undefined test_details.cpp -o "$OUT/test"
"$OUT/test"
