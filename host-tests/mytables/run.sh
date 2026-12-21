#!/bin/sh
# My tables, checked without a panel: the file format, the odds, what is said
# about a mistake, and the log and settings; and that the Tabletop save is the
# file it was before My tables came. All freestanding C++17.
set -e
cd "$(dirname "$0")"
BUILD_DIR="${TMPDIR:-/tmp}/$(basename "${CXX:-c++}")-mytables-tests-$(cd ../.. && pwd | cksum | cut -d" " -f1)"
mkdir -p "$BUILD_DIR"
SRC=../../src/apps_local/tabletop
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -I$SRC test_mytables.cpp \
  $SRC/MyTables.cpp $SRC/TabletopCore.cpp $SRC/TabletopOracle.cpp $SRC/TabletopEngines.cpp -o "$BUILD_DIR/test_mytables"
"$BUILD_DIR/test_mytables" "../../examples/tables/Example tables.txt"

# The web version carries the same example.
python3 - <<'PY'
import pathlib, sys
root = pathlib.Path("../..")
example = (root / "examples/tables/Example tables.txt").read_text(encoding="utf-8")
page = (root / "web/tabletop/index.html").read_text(encoding="utf-8")
if "const EXAMPLE_TABLES = `" + example + "`;" not in page:
    sys.exit("mytables: web/tabletop/index.html has another example than examples/tables")
PY
