#!/bin/bash
# Screenshots of the storytelling tools, taken by .github/workflows/simshots.yml
# on a push to a qa/* branch. Each shot runs the X4 Pro simulator on a fresh SD
# card (seeded from qa/seed/<name> when that folder exists) and writes PNGs to
# qa-out/.
set -u
cd "$(dirname "$0")/.."
BIN=.pio/build/simulator_x4_pro/program
OUT="$PWD/qa-out"
mkdir -p "$OUT"

# shot NAME SEED AUTOSTART INPUT SHOTS   (SHOTS: "ms:file.bmp;..." relative to qa-out)
shot() {
  local name="$1" seed="$2" auto="$3" input="$4" shots="$5"
  local sd="/tmp/sd-$name"
  rm -rf "$sd"
  mkdir -p "$sd/books" "$sd/.crosspoint"
  [ -n "$seed" ] && [ -d "qa/seed/$seed" ] && cp -r "qa/seed/$seed/." "$sd/"
  local abs
  abs=$(printf '%s' "$shots" | sed "s#:\([^;:]*\.bmp\)#:$OUT/\1#g")
  SDL_RENDER_DRIVER=software CROSSPOINT_SIM_SD="$sd" CROSSPOINT_SIM_HIDDEN=1 CROSSPLAY_AUTOSTART="$auto" \
    CROSSPOINT_SIM_INPUT_SCRIPT="$input" CROSSPOINT_SIM_SCREENSHOTS="$abs" \
    timeout 180 xvfb-run -a "$BIN" > "$OUT/$name.log" 2>&1
  echo "$name: exit $?"
}

shot tabtab "" "" "3000:TAP:240,770;5000:TAP:265,155;8000:QUIT" "7500:tabletop-tab.bmp"
shot prompts "" "PROMPTS" "3000:TAP:240,150;5000:TAP:240,400;7000:TAP:240,400;9000:BACK;11000:QUIT" \
  "2800:prompts-1.bmp;4800:prompts-2.bmp;8800:prompts-3.bmp;10800:prompts-4.bmp"
shot turns turns "TURNS" "3000:TAP:240,380;5000:QUIT" "2800:turns-1.bmp;4800:turns-2.bmp"
shot turnsnew "" "TURNS" "3000:QUIT" "2800:turns-empty.bmp"
shot map "" "MAP CRAWL" "3000:UP;3600:UP;4200:RIGHT;4800:UP;5400:LEFT;6000:LEFT;6600:UP;7200:UP;8400:QUIT" \
  "2800:map-1.bmp;8200:map-2.bmp"
shot hp hp "HIT POINTS" "3000:TAP:175,125;5000:QUIT" "2800:hp-1.bmp;4800:hp-2.bmp"
shot hpone "" "HIT POINTS" "3000:TAP:240,125;5000:QUIT" "2800:hp-one.bmp;4800:hp-one-kb.bmp"
shot turnsadd turns "TURNS" "3000:TAP:80,680;5000:QUIT" "4800:turns-kb.bmp"
shot mytables tables "ORACLE" "3000:TAP:240,390;5000:TAP:240,305;7000:BACK;9000:TAP:400,38;11000:QUIT" \
  "2800:mytables-1.bmp;4800:mytables-2.bmp;6800:mytables-3.bmp;10800:mytables-4.bmp"
shot mythic mythic "ORACLE" "3000:TAP:290,624;5000:TAP:120,140;7000:TAP:400,624;9000:TAP:350,116;11000:BACK;13000:TAP:150,756;15000:QUIT" \
  "2800:mythic-1.bmp;4800:mythic-2.bmp;6800:mythic-3.bmp;10800:mythic-4.bmp;14800:mythic-5.bmp"
shot dice "" "DICE" "3000:TAP:400,38;4000:TAP:240,140;5000:TAP:240,140;6000:TAP:350,758;8000:QUIT" "7800:dice-apart.bmp"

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
