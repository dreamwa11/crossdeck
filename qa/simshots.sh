#!/bin/bash
# Screenshots taken by .github/workflows/simshots.yml on a push to a qa/*
# branch: the X4 Pro simulator on an SD card seeded from qa/seed/<name>, PNGs
# to qa-out/. This set is the README's: four demo books opened and partly
# read (tools_local/make_demo_books.py), then each screen the README shows.
set -u
cd "$(dirname "$0")/.."
BIN=.pio/build/simulator_x4_pro/program
OUT="$PWD/qa-out"
SD=/tmp/sd-readme
mkdir -p "$OUT"

# run NAME AUTOSTART INPUT SHOTS   (on the one card in $SD; SHOTS relative to qa-out)
run() {
  local name="$1" auto="$2" input="$3" shots="$4" abs
  abs=$(printf '%s' "$shots" | sed "s#:\([^;:]*\.bmp\)#:$OUT/\1#g")
  SDL_RENDER_DRIVER=software CROSSPOINT_SIM_SD="$SD" CROSSPOINT_SIM_HIDDEN=1 CROSSPLAY_AUTOSTART="$auto" \
    CROSSPOINT_SIM_INPUT_SCRIPT="$input" CROSSPOINT_SIM_SCREENSHOTS="$abs" \
    timeout 240 xvfb-run -a "$BIN" > "$OUT/$name.log" 2>&1
  echo "$name: exit $?"
}

rm -rf "$SD"; mkdir -p "$SD/.crosspoint"
cp -r qa/seed/books/. "$SD/"
cp -r qa/seed/table/. "$SD/"

# Open each book where the reader resumes it, turn a few pages, go Home.
# Alice last, so it leads.
read_book() {
  local slug="$1" pages="$2" t=9000 input=""
  printf '{"openEpubPath":"/books/%s.epub","lastSleepFromReader":true,"readerActivityLoadCount":0}' "$slug" \
    > "$SD/.crosspoint/state.json"
  for _ in $(seq 1 "$pages"); do input="$input$t:DOWN;"; t=$((t + 1500)); done
  run "read-$slug" "" "${input}$((t + 1000)):BACK;$((t + 5000)):QUIT" "$((t - 500)):reading-$slug.bmp"
}
read_book middlemarch 5
read_book kim 3
read_book dracula 2
read_book alice 6
rm -f "$SD/.crosspoint/state.json"

run home "" "4000:TAP:240,770;7000:TAP:265,155;10000:TAP:400,770;13000:QUIT" \
  "3500:home-hand.bmp;6500:games.bmp;9500:tabletop-tab.bmp;12500:settings.bmp"
run apps "" "4000:TAP:240,770;7000:TAP:170,155;10000:QUIT" "9500:apps.bmp"
echo "row buttons" > "$SD/.crosspoint/deck.cfg"
run row "" "5000:QUIT" "4500:home-lead-and-row.bmp"
rm -f "$SD/.crosspoint/deck.cfg"

run oracle "ORACLE" "4000:TAP:133,551;7000:QUIT" "3500:oracle-0.bmp;6500:oracle.bmp"
run clocks "CLOCKS" "4000:QUIT" "3500:clocks.bmp"
run hp "HIT POINTS" "4000:QUIT" "3500:hit-points.bmp"
run pyramid "PYRAMID" "5000:QUIT" "4500:pyramid.bmp"
run prompts "PROMPTS" "3000:TAP:240,150;5000:TAP:240,400;7000:TAP:240,400;9000:TAP:240,400;11000:QUIT" "10500:prompts.bmp"
run turns "TURNS" "4000:QUIT" "3500:turns.bmp"
run map "MAP CRAWL" "3000:UP;3600:UP;4200:RIGHT;4800:UP;5400:LEFT;6000:LEFT;6600:UP;7200:UP;7800:RIGHT;8400:RIGHT;9000:UP;9800:QUIT" \
  "9500:map-crawl.bmp"

python3 - "$OUT" <<'PY'
import pathlib, sys
from PIL import Image
for bmp in sorted(pathlib.Path(sys.argv[1]).glob("*.bmp")):
    im = Image.open(bmp).convert("RGB")
    if im.size == (960, 1600):
        im = im.resize((480, 800), Image.LANCZOS)
    im.save(bmp.with_suffix(".png"))
    bmp.unlink()
PY
ls "$OUT"
