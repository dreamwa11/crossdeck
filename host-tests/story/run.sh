#!/bin/sh
# Builds and runs the storytelling tools' rule tests: Prompts' file format and
# dealing, Turns' order and rounds, Map Crawl's grid. All three cores are
# freestanding C++17.
set -e
cd "$(dirname "$0")"
BUILD_DIR="${TMPDIR:-/tmp}/$(basename "${CXX:-c++}")-story-tests-$(cd ../.. && pwd | cksum | cut -d" " -f1)"
mkdir -p "$BUILD_DIR"
SRC=../../src/apps_local/story
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -O2 -I$SRC test_story.cpp $SRC/PromptsCore.cpp $SRC/TurnsCore.cpp \
  $SRC/MapCrawlCore.cpp -o "$BUILD_DIR/test_story"
"$BUILD_DIR/test_story"
