#!/bin/sh
# Pair Pressure: every hand over all 46,656 rolls, both modes, the computer and the save.
set -e
cd "$(dirname "$0")"
BUILD_DIR="${TMPDIR:-/tmp}/$(basename "${CXX:-c++}")-pairpressure-tests-$(cd ../.. && pwd | cksum | cut -d" " -f1)"
mkdir -p "$BUILD_DIR"
SRC=../../src/apps_local/pairpressure
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -I$SRC test_pairpressure.cpp \
  $SRC/PairPressureCore.cpp -o "$BUILD_DIR/test_pairpressure"
"$BUILD_DIR/test_pairpressure"
