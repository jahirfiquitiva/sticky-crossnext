#!/bin/sh
set -eu
cd "$(dirname "$0")"
BUILD_DIR="${TMPDIR:-/tmp}/homeassistant-tests-$(cd ../.. && pwd | cksum | cut -d' ' -f1)"
mkdir -p "$BUILD_DIR"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -O2 test_homeassistant.cpp \
  ../../src/apps_local/homeassistant/HaCore.cpp -o "$BUILD_DIR/test_homeassistant"
"$BUILD_DIR/test_homeassistant"
