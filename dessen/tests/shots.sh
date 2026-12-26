#!/usr/bin/env bash
# Pictures of an app's screens in the desktop runner, with FreeInk's own
# framebuffer and fonts, at the three sizes Dessen's screen tests use:
# build/shots/<app>-<state>-<size>.png. Look at them after a change.
#
#   tests/shots.sh <runner> <app>
set -euo pipefail
RUNNER=$1 APP=$2
HERE=$(cd "$(dirname "$0")/.." && pwd)
OUT=$HERE/build/shots
mkdir -p "$OUT"
FS=$(mktemp -d)
trap 'rm -rf "$FS"' EXIT
# The app's own folder: /app on the desktop. On a device it is the plugin's
# folder, which exists because the app is in it.
mkdir -p "$FS/app"

# state name, seed, keys on stdin (c confirm, n next, p prev, t<x>,<y>; tap;
# | ends a line of text typed into a text-input prompt).
case $APP in
  cards)
    STATES=(
      "back 3 "
      "drawn 3 cccccc"
      "joker 78 nncnccc"
      "empty 3 $(printf 'c%.0s' $(seq 1 52))"
    ) ;;
  hp)
    # Focus order: per counter -1, +1, -5, +5, name, start (and its own Reset
    # with several); then the bar's counters button and Reset.
    STATES=(
      "fresh 1 "
      "hits 1 ccnncnc"
      "two 1 ppc"
      "three 1 ppcnnnnnnnnc"
      "renamed 1 nnnncGoblin Chieftain|"
    ) ;;
  dice)
    # Focus starts on Roll; before it come the kinds and More, then the dice in the
    # tray, then Log (once there is a roll), Total and Clear.
    STATES=(
      "fresh 4 "
      "rolled 4 cc"
      "pool 4 nnnnncnccnnnnnnc"
      "empty 4 pc"
      "full 4 nnccccccccccppc"
      "apart 4 nnnnccpppppppppcnnc"
      "log 4 ccccccccpppc"
      "seven 4 ccccccccc"
      "more 4 nnnnnnnncnnnnnnnc"
      "mixed 4 nnnnnnnncnnnnnnncpccbcc"
      "every 4 pcncncncncncncncnccncnnnnncncbcc"
      "everyapart 4 pcncncncncncncncnccncnnnnncncbccppc"
    ) ;;
  oracle)
    # Focus starts on the 50/50 question; before it come Genre (which opens the
    # list of oracles), Log and (once there is a reading) Again, after it the
    # other odds and the tables. On the list each name is followed by its On.
    STATES=(
      "fresh 5 "
      "asked 5 c"
      "spark 5 nnnc"
      "before 5 cnnnnnncc"
      "oracles 5 ppppcncnnnnc"
      "onepage 5 ppppcnnnnnncnnnnc"
      "recluse 5 ppppcnnnnnnnncc"
      "log 5 cnnnnnnccppppppppppc"
      "pages 5 $(printf 'c%.0s' $(seq 1 30))ppppcc"
    ) ;;
  clocks)
    # Every state but the first starts from four set up (PRELOAD): a vow of
    # ten boxes, a quest of four, a journey not begun and a clock. Focus starts
    # on the vow's Mark; Edit is three before it, Roll the one after.
    PRELOAD_NAME=clocks.txt
    PRELOAD=$'DSN-CLOCKS 1 7 4\n1 1 18 0 0 0 0\n1 5 6 4 0 0 0\n1 2 0 1 0 0 0\n0 6 2 1 0 0 0\nL 10 0 4 4 10 1 10 1\n'
    STATES=(
      "fresh 5 "
      "four 5 "
      "rolled 5 nc"
      "editing 5 pppc"
    ) ;;
  turns)
    # Every state but the first starts from a fight already set up (PRELOAD).
    # Focus starts on Start; Previous from there reaches Remove All, Add and
    # then the rows from the last one up.
    PRELOAD_NAME=turns.txt
    PRELOAD=$'T 1 -1 5 5\n17 0 0 Kael\n14 0 1 Bandit\n12 1 2 Wolf\n10 0 3 Brand\n7 0 4 Bandit 2\n'
    STATES=(
      "fresh 5 "
      "ready 5 "
      "turn 5 c"
      "last 5 cccc"
      "sure 5 ccccccpp|c"
      "person 5 ppppppc"
    ) ;;
  tables)
    # Focus starts on the first table, then on Again.
    PRELOAD_NAME=../tables/Valley.txt
    PRELOAD=$'## Weather\n1-40 Fog off the river. It lifts by noon, or it does not lift at all.\n41-95 Clear\n## Who is on the road?\nA tinker\nTwo sisters who are not speaking to each other\nA child who says her goose knows the way\n## Tavern names\n11-36 The Patient Eel\n41-66 The Second Bell\n## Rumours\n1-3 One\n2-5 Two\nWet cat\n8 Eight\n'
    STATES=(
      "fresh 5 "
      "list 5 "
      "rolled 5 nc"
      "check 5 pc"
      "log 5 ncpcppc"
    ) ;;
  mythic)
    # Focus starts on 50/50; after it come the other odds, then Scene, Event,
    # Words and Lists. On the lists it starts on Add, the lines before it.
    PRELOAD_NAME=mythic.txt
    PRELOAD=$'mythic 1\nchaos 6\nthread 1 Find the ancient tomb\nthread 2 Get home before winter\ncharacter 1 The Marlowe Gang\ncharacter 2 Dr. Okafor\ncharacter 3 The pharmacy\ncharacter 4 The Marlowe Gang\ncharacter 5 Stray dog\ncharacter 6 \xc3\x85ke Sj\xc3\xb6berg\nroll 5 0 5 6 0 0 0 0 0 0 0 0 \nroll 1 0 6 3 0 0 0 0 3 6 0 0 \nroll 0 4 6 44 33 4 37 78 0 0 0 0 The Marlowe Gang\n'
    STATES=(
      "fresh 5 "
      "event 5 "
      "scene 5 nnnnnc"
      "words 5 nnnnnnnc"
      "lists 5 nnnnnnnnc"
      "line 5 nnnnnnnncnnnc"
      "log 5 pppppppc"
    ) ;;
  prompts)
    # The example deck, written on first open. In a deck the focus starts on
    # Next, with Shuffle after it.
    STATES=(
      "list 5 "
      "cover 5 c"
      "first 5 cc"
      "later 5 cccccc"
      "end 5 c$(printf 'c%.0s' $(seq 1 14))"
      "shuffled 5 cncpc"
    ) ;;
  mapcrawl)
    # The focus starts on a dark square next to you; Confirm explores it.
    STATES=(
      "fresh 5 "
      "explored 5 cccccccc"
      "far 5 $(printf 'c%.0s' $(seq 1 20))"
      "armed 5 ppc"
      "wilds 5 pcc"
    ) ;;
  tarot)
    # Focus starts on Draw; before it Shuffle and the four settings.
    STATES=(
      "fresh 5 "
      "one 4 c"
      "reversed 7 c"
      "history 5 cccc"
      "three 5 ppppcnnnnc"
      "three-later 5 ppppcnnnncc"
    ) ;;
  *) echo "shots.sh: no states for $APP"; exit 1 ;;
esac

for size in 480x800 800x480 1448x1072; do
  for state in "${STATES[@]}"; do
    read -r name seed keys <<< "$state"
    rm -rf "${FS:?}"/* && mkdir -p "$FS/app"
    [ "$APP" = tables ] && [ "$name" != fresh ] && mkdir -p "$FS/tables"
    [ "$APP" = oracle ] && cp "$HERE/build/oracle.dat" "$FS/app/"
    [ "$APP" = mythic ] && cp "$HERE/build/mythic.dat" "$FS/app/"
    [ "$APP" = tarot ] && cp "$HERE/build/tarot.dat" "$FS/app/"
    if [ -n "${PRELOAD:-}" ] && [ "$name" != fresh ]; then printf '%s' "$PRELOAD" > "$FS/app/$PRELOAD_NAME"; fi
    printf '%s' "${keys:-}" | tr '|' '\n' | DESSEN_SCREEN=$size DESSEN_SEED=$seed DESSEN_FS_ROOT=$FS \
      DESSEN_SNAPSHOT="$OUT/$APP-$name-$size.png" "$RUNNER" "$HERE/build/$APP.bin" > /dev/null
  done
done
echo "shots: $(ls "$OUT"/$APP-*.png | wc -l) pictures in build/shots/"
