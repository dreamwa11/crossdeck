#!/bin/sh
# Mythic GME 2e, checked without a panel: the Fate Chart and its events against
# every roll, scenes, lists, the log and the save file; and that the tables in
# the firmware and the web version are the ones in mythic.txt.
set -e
cd "$(dirname "$0")"
python3 ../../tools_local/gen_mythic.py --check
BUILD_DIR="${TMPDIR:-/tmp}/$(basename "${CXX:-c++}")-mythic-tests-$(cd ../.. && pwd | cksum | cut -d" " -f1)"
mkdir -p "$BUILD_DIR"
SRC=../../src/apps_local/tabletop
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -I$SRC test_mythic.cpp \
  $SRC/Mythic.cpp -o "$BUILD_DIR/test_mythic"
"$BUILD_DIR/test_mythic"
