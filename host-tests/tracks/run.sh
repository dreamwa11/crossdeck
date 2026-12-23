#!/bin/sh
# Clocks and tracks, checked without a panel: what each press does, and older saves.
set -e
cd "$(dirname "$0")"
BUILD_DIR="${TMPDIR:-/tmp}/$(basename "${CXX:-c++}")-tracks-tests-$(cd ../.. && pwd | cksum | cut -d" " -f1)"
mkdir -p "$BUILD_DIR"
SRC=../../src/apps_local/tabletop
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -I$SRC test_tracks.cpp \
  $SRC/Tabletop[CEO]*.cpp -o "$BUILD_DIR/test_tracks"
"$BUILD_DIR/test_tracks"
