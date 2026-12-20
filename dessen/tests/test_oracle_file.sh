#!/usr/bin/env bash
# The Oracle app reads its tables' text from oracle.dat; this holds that to
# the tables compiled into CrossDeck, reading for reading.
set -euo pipefail
cd "$(dirname "$0")/.."
T=../src/apps_local/tabletop
SRC="$T/TabletopOracle.cpp $T/TabletopEngines.cpp $T/TabletopCore.cpp"
CXX=${CXX:-c++}
$CXX -std=c++20 -O1 -o build/oracle_dump_mem tests/test_oracle_file.cpp $SRC
$CXX -std=c++20 -O1 -Iapps -Ibuild -DTABLETOP_ORACLE_TABLES='"oracle_text.h"' -o build/oracle_dump_file \
  tests/test_oracle_file.cpp $SRC
build/oracle_dump_mem > build/oracle_mem.txt
build/oracle_dump_file build/oracle.dat > build/oracle_file.txt
n=$(wc -l < build/oracle_mem.txt)
if cmp -s build/oracle_mem.txt build/oracle_file.txt && [ "$n" -gt 10000 ]; then
  echo "oracle file: $n readings, the same from the file as from the program"
else
  diff build/oracle_mem.txt build/oracle_file.txt | head -5
  echo "oracle file: FAILED"
  exit 1
fi
