#!/usr/bin/env bash
# The Mythic app reads its Meaning Tables' words from mythic.dat; this holds
# that to the words compiled into CrossDeck.
set -euo pipefail
cd "$(dirname "$0")/.."
SRC=../src/apps_local/tabletop/Mythic.cpp
CXX=${CXX:-c++}
$CXX -std=c++20 -O1 -o build/mythic_dump_mem tests/test_mythic_file.cpp $SRC
$CXX -std=c++20 -O1 -DMYTHIC_WORDS_IN_FILE -o build/mythic_dump_file tests/test_mythic_file.cpp $SRC
build/mythic_dump_mem > build/mythic_mem.txt
build/mythic_dump_file build/mythic.dat > build/mythic_file.txt
n=$(wc -l < build/mythic_mem.txt)
if cmp -s build/mythic_mem.txt build/mythic_file.txt && [ "$n" -eq 9700 ]; then
  echo "mythic file: $n readings, the same from the file as from the program"
else
  diff build/mythic_mem.txt build/mythic_file.txt | head -5
  echo "mythic file: FAILED"
  exit 1
fi
