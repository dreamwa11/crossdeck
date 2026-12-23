#!/bin/sh
# The dice log, checked without a panel: what it keeps, its file, and a damaged one.
set -e
cd "$(dirname "$0")"
BUILD_DIR="${TMPDIR:-/tmp}/$(basename "${CXX:-c++}")-dicelog-tests-$(cd ../.. && pwd | cksum | cut -d" " -f1)"
mkdir -p "$BUILD_DIR"
SRC=../../src/apps_local/tabletop
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -I$SRC test_dicelog.cpp \
  $SRC/DiceLog.cpp $SRC/Tabletop[CEO]*.cpp -o "$BUILD_DIR/test_dicelog"
"$BUILD_DIR/test_dicelog"
