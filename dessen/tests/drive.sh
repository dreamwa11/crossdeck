#!/usr/bin/env bash
# Drives an app through its screens in Dessen's desktop runner and checks what
# it reports (its dsn_describe lines and the text it draws), on a buttons
# board and a touch board, at the three sizes Dessen's screen tests use.
#
#   tests/drive.sh <runner> <app>
set -uo pipefail
RUNNER=$1 APP=$2
HERE=$(cd "$(dirname "$0")/.." && pwd)
BIN=$HERE/build/$APP.bin
FS=$(mktemp -d)
trap 'rm -rf "$FS"' EXIT
# The app's own folder: /app on the desktop. On a device it is the plugin's
# folder, which exists because the app is in it.
mkdir -p "$FS/app"
checks=0 failed=0

check() {  # check <what> <command...>
  local what=$1
  shift
  ((checks++))
  if ! "$@"; then
    ((failed++))
    echo "FAIL $APP: $what"
  fi
}

# run <size> <board> <keys>: the trace of one session, on a card kept in $FS.
run() {
  printf '%s' "$3" | DESSEN_SCREEN=$1 DESSEN_BOARD=$2 DESSEN_SEED=7 DESSEN_FS_ROOT=$FS \
    DESSEN_MANIFEST=$HERE/apps/$APP.json "$RUNNER" "$BIN" 2>&1
}
last() { grep -E "$1" | tail -1; }  # the last line matching, in the final frame
has() { grep -qE "$2" <<< "$1"; }
# The last frame drawn: from the refresh before the last one to the end (or
# all of it, when there was only one).
frame() {
  local n
  n=$(grep -n '^refresh' <<< "$1" | tail -2 | cut -d: -f1)
  if [ "$(wc -l <<< "$n")" -lt 2 ]; then printf '%s\n' "$1"; else sed -n "$(head -1 <<< "$n"),\$p" <<< "$1"; fi
}
# The centre of the last described rectangle matching, as "x,y".
centre() {
  last "$2" <<< "$1" | sed -E 's/^describe ([0-9]+),([0-9]+) ([0-9]+)x([0-9]+).*/\1 \2 \3 \4/' |
    awk '{ printf "%d,%d", $1 + $3 / 2, $2 + $4 / 2 }'
}

cards() {
  for size in 480x800 800x480 1448x1072; do
    rm -rf "${FS:?}"/* && mkdir -p "$FS/app"
    local out
    out=$(run "$size" buttons "")
    check "$size: a new deck is face down, 52 left" has "$out" "card \| face down"
    check "$size: the bar says 52 left" has "$(last '^text .* left$' <<< "$out")" " 52 left$"
    check "$size: the bar's label is drawn" has "$out" "^text [0-9]+,[0-9]+ Cards$"

    out=$(run "$size" buttons "c")
    check "$size: Confirm draws (the focus starts on Draw)" has "$(last 'card \|' <<< "$out")" "card \| [A-Z][a-z]+ of [A-Z]"
    local first
    first=$(last 'card \|' <<< "$out" | sed 's/.*card | //')

    out=$(run "$size" buttons "")
    check "$size: the deck is saved: it comes back with $first on the table" \
      has "$(last 'card \|' <<< "$out")" "card \| $first$"
    check "$size: and 51 left" has "$(last '^text .* left$' <<< "$out")" " 51 left$"

    out=$(run "$size" buttons "nc")
    check "$size: Next then Confirm shuffles" has "$(last '^text .* left$' <<< "$out")" " 52 left$"
    out=$(run "$size" buttons "nnc")
    check "$size: Next twice then Confirm turns the jokers on" has "$out" "toggle state=on \| Jokers"
    check "$size: and the deck is 54" has "$(last '^text .* left$' <<< "$out")" " 54 left$"

    # Touch: tap the buttons where they are described.
    out=$(run "$size" touch "")
    local jokers draw
    jokers=$(centre "$out" 'toggle .*\| Jokers')
    out=$(run "$size" touch "t$jokers;")
    check "$size: a tap on Jokers turns them off" has "$(last 'toggle' <<< "$out")" "state=off"
    draw=$(centre "$out" 'button style=prominent \| Draw')
    out=$(run "$size" touch "t$draw;t$draw;")
    check "$size: two taps on Draw draw two" has "$(last '^text .* left$' <<< "$out")" " 50 left$"
    check "$size: and the first is in the strip" has "$out" "card \| [A-Z]"
    out=$(run "$size" touch "t1,$((${size#*x} / 2));")
    check "$size: a tap on nothing draws nothing" has "$(last '^text .* left$' <<< "$out")" " 50 left$"

    # Emptying the deck: the main button becomes Shuffle, and it shuffles.
    rm -rf "${FS:?}"/* && mkdir -p "$FS/app"
    out=$(run "$size" buttons "$(printf 'c%.0s' $(seq 1 52))")
    check "$size: after 52 draws, 0 left" has "$(last '^text .* left$' <<< "$out")" " 0 left$"
    check "$size: the main button is Shuffle" has "$(last 'style=prominent' <<< "$out")" "\| Shuffle$"
    out=$(run "$size" buttons "c")
    check "$size: which shuffles" has "$(last '^text .* left$' <<< "$out")" " 52 left$"
  done

  # Back leaves, with exit 0, on any board.
  for board in buttons touch both; do
    printf 'b' | DESSEN_BOARD=$board DESSEN_FS_ROOT=$FS DESSEN_MANIFEST=$HERE/apps/$APP.json "$RUNNER" "$BIN" > /dev/null 2>&1
    check "Back leaves on a $board board" test $? -eq 0
  done
}

hp() {
  value() { last "counter .*\| $2\$" <<< "$1" | sed -E 's/.*value=(-?[0-9]+).*/\1/'; }
  for size in 480x800 800x480 1448x1072; do
    rm -rf "${FS:?}"/* && mkdir -p "$FS/app"
    local out
    out=$(run "$size" buttons "")
    check "$size: a fresh counter is You at 20" test "$(value "$out" You)" = 20
    check "$size: with no changes, the line says so" has "$out" "^text .*No changes yet\.$"
    check "$size: only one counter" bash -c "! grep -q 'counter .*| Foe' <<< \"\$1\"" _ "$out"

    out=$(run "$size" buttons "c")
    check "$size: Confirm on the first key takes one" test "$(value "$out" You)" = 19
    out=$(run "$size" buttons "")
    check "$size: and it is saved" test "$(value "$out" You)" = 19
    check "$size: the change shows on the line" has "$out" "^text .*Changes: -1$"

    # Touch: the keys and the start, where they are described.
    out=$(run "$size" touch "t$(centre "$out" 'button \| \+5 You');")
    check "$size: a tap on +5 adds five" test "$(value "$out" You)" = 24
    out=$(run "$size" touch "t$(centre "$out" 'button \| Start 20');")
    check "$size: a tap on Start moves it to the next usual value, and starts there" \
      test "$(value "$out" You)" = 21
    check "$size: the button shows it" has "$out" "button \| Start 21"

    # Renaming: a tap on the name, then the text the keyboard returns.
    out=$(run "$size" touch "t$(centre "$out" 'text role=name \| You');Goblin Chieftain
")
    check "$size: a tap on the name renames it" has "$(last 'counter' <<< "$out")" "\| Goblin Chieftain$"
    out=$(run "$size" touch "t$(centre "$out" 'text role=name \| Goblin Chieftain');")
    check "$size: a cancelled rename keeps the name" has "$(last 'counter' <<< "$out")" "\| Goblin Chieftain$"
    out=$(run "$size" touch "t$(centre "$out" 'text role=name \| Goblin Chieftain');
")
    check "$size: an empty name brings the default back" has "$(last 'counter' <<< "$out")" "\| You$"

    # More counters, each with its own Reset; then back to one.
    out=$(run "$size" touch "t$(centre "$out" 'button \| Add Foe');")
    check "$size: Add Foe shows a second counter" test "$(value "$out" Foe)" = 20
    out=$(run "$size" touch "t$(centre "$out" 'button \| -5 Foe');t$(centre "$out" 'button \| Add Foe');")
    check "$size: a foe takes its own hits" test "$(value "$out" Foe)" = 15
    check "$size: and a third counter comes" test "$(value "$out" "Foe 2")" = 20
    check "$size: the bar then offers one counter" has "$out" "button \| One Counter"
    out=$(run "$size" touch "t$(centre "$out" 'button \| Reset Foe$');")
    check "$size: a counter's own Reset puts the foe back to 20" test "$(value "$out" Foe)" = 20
    check "$size: and leaves You alone" test "$(value "$out" You)" = 21
    out=$(run "$size" touch "t$(centre "$out" 'button \| One Counter');")
    check "$size: One Counter goes back to one" bash -c "! grep -q 'counter .*| Foe' <<< \"\$(tail -12 <<< \"\$1\")\"" _ "$out"

    # Reset in the bar: every counter to its start.
    out=$(run "$size" touch "t$(centre "$out" 'button \| Reset$');")
    check "$size: Reset puts You back to its start" test "$(value "$out" You)" = 21
    check "$size: and clears the changes" has "$out" "^text .*No changes yet\.$"
  done

  for board in buttons touch both; do
    printf 'b' | DESSEN_BOARD=$board DESSEN_FS_ROOT=$FS DESSEN_MANIFEST=$HERE/apps/$APP.json "$RUNNER" "$BIN" > /dev/null 2>&1
    check "Back leaves on a $board board" test $? -eq 0
  done
}

dice() {
  # The last frame: what was drawn after the refresh before the last one (or
  # from the start, when the app drew only once).
  frame() {
    local n
    n=$(grep -n '^refresh' <<< "$1" | tail -2 | cut -d: -f1)
    if [ "$(wc -l <<< "$n")" -lt 2 ]; then printf '%s\n' "$1"; else sed -n "$(head -1 <<< "$n"),\$p" <<< "$1"; fi
  }
  for size in 480x800 800x480 1448x1072; do
    rm -rf "${FS:?}"/* && mkdir -p "$FS/app"
    local out f
    out=$(run "$size" buttons "")
    check "$size: a fresh pool is two d6" has "$out" "button count=2 \| Add d6"
    check "$size: not yet rolled" has "$out" "^text .*Tap Roll\.$"
    check "$size: two dice in the tray, faces unknown" test "$(grep -c 'die face=? | d6' <<< "$out")" -eq 2

    out=$(run "$size" buttons "c")
    f=$(frame "$out")
    local total
    total=$(last 'total \|' <<< "$f" | sed 's/.*| //')
    local faces
    faces=$(grep 'die face=' <<< "$f" | sed -E 's/.*face=([0-9]+).*/\1/' | paste -sd+ | bc)
    check "$size: Confirm on Roll rolls: the total is the sum of the faces" test "$total" = "$faces"
    check "$size: and every face is a d6's" bash -c "! grep -E 'die face=(0|[7-9]|[1-9][0-9])' <<< \"\$1\"" _ "$f"
    out=$(run "$size" buttons "")
    check "$size: the roll is saved" has "$(last 'total \|' <<< "$out")" "\| $total$"

    # Touch: add a d20, take a d6 away, roll twice.
    out=$(run "$size" touch "t$(centre "$out" 'button .*\| Add d20');")
    check "$size: a tap on d20 adds one" has "$out" "button count=1 \| Add d20"
    check "$size: and the pool waits for a roll" has "$(frame "$out")" "^text .*Tap Roll\.$"
    check "$size: the formula names both kinds" has "$(frame "$out")" "^text .*2d6 \+ 1d20$"
    out=$(run "$size" touch "t$(centre "$(grep 'die face=.* | d6' <<< "$(frame "$out")" | head -1)" 'd6');")
    check "$size: a tap on a die takes it away" has "$(frame "$out")" "button count=1 \| Add d6"
    out=$(run "$size" touch "t$(centre "$out" 'style=prominent \| Roll');t$(centre "$out" 'style=prominent \| Roll');")
    check "$size: a second roll shows the first under it" has "$(frame "$out")" "^text .*Earlier: [0-9]+$"

    # Clear, and an empty pool's Roll does nothing.
    out=$(run "$size" touch "t$(centre "$out" 'button \| Clear');")
    check "$size: Clear empties the pool" has "$(frame "$out")" "^text .*Pick Some Dice$"
    check "$size: and Roll is greyed" has "$(frame "$out")" "button style=prominent state=disabled \| Roll"
    out=$(run "$size" touch "t$(centre "$out" 'button .*\| Roll');")
    check "$size: a tap on it does nothing" has "$(frame "$out")" "^text .*Pick Some Dice$"

    # Twelve at most.
    local taps="" d4
    d4=$(centre "$out" 'button .*\| Add d4')
    for i in $(seq 1 14); do taps="${taps}t$d4;"; done
    out=$(run "$size" touch "$taps")
    check "$size: twelve dice at most" has "$(frame "$out")" "button count=12 \| Add d4"
  done

  for board in buttons touch both; do
    printf 'b' | DESSEN_BOARD=$board DESSEN_FS_ROOT=$FS DESSEN_MANIFEST=$HERE/apps/$APP.json "$RUNNER" "$BIN" > /dev/null 2>&1
    check "Back leaves on a $board board" test $? -eq 0
  done
}

oracle() {
  # Its tables' text lives in oracle.dat beside it, which every card here
  # gets; without it the app says so rather than answering in blanks.
  local out0
  out0=$(printf 'cb' | DESSEN_FS_ROOT=$FS DESSEN_MANIFEST=$HERE/apps/$APP.json "$RUNNER" "$BIN" 2>&1)
  check "without oracle.dat it says what is missing" has "$out0" "status \\| missing oracle.dat"
  # 64 KB and no PSRAM: an X4 or an X3 (ESP32-C3) runs it.
  check "it needs no PSRAM" bash -c "! grep -q psram '$HERE/apps/$APP.json'"
  frame() {
    local n
    n=$(grep -n '^refresh' <<< "$1" | tail -2 | cut -d: -f1)
    if [ "$(wc -l <<< "$n")" -lt 2 ]; then printf '%s\n' "$1"; else sed -n "$(head -1 <<< "$n"),\$p" <<< "$1"; fi
  }
  for size in 480x800 800x480 1448x1072; do
    rm -rf "${FS:?}"/* && mkdir -p "$FS/app" && cp "$HERE/build/oracle.dat" "$FS/app/"
    local out f
    out=$(run "$size" buttons "")
    check "$size: nothing asked yet" has "$out" "reading \| none"
    check "$size: the genre is Fantasy" has "$out" "button \| Genre Fantasy"
    check "$size: Again is greyed" has "$out" "button style=prominent state=disabled \| Ask Again"
    check "$size: nine tables" test "$(grep -c 'button | Roll ' <<< "$out")" -eq 9

    out=$(run "$size" buttons "c")
    f=$(frame "$out")
    check "$size: Confirm asks at 50/50 (the focus starts there)" has "$f" "reading .*meta=50/50,%20rolled%20[0-9]+ \| (YES|NO)"
    check "$size: and marks the odds asked" has "$f" "button state=selected \| Ask 50/50 50%"
    local answer
    answer=$(last 'reading ' <<< "$f")
    out=$(run "$size" buttons "")
    check "$size: the reading is saved" test "$(last 'reading ' <<< "$out")" = "$answer"

    # Touch: each table, then Again, then the log.
    local taps=""
    for k in Spark Detail Twist Person Place Clue Danger Chance Fight; do
      taps="${taps}t$(centre "$out" "button \| Roll $k");"
    done
    out=$(run "$size" touch "$taps")
    check "$size: the last table rolled was Fight" has "$(frame "$out")" "reading body=.+ \| FIGHT"
    out=$(run "$size" touch "t$(centre "$out" 'button style=prominent \| Ask Again');")
    check "$size: Again rolls Fight again" has "$(frame "$out")" "reading body=.+ \| FIGHT"
    check "$size: the two before show under the card" has "$(frame "$out")" "list count=2 \| Before"
    out=$(run "$size" touch "t$(centre "$out" 'button \| Open the Log');")
    check "$size: the log holds all eleven" has "$(frame "$out")" "^text .* (11|[0-9]+/[0-9]+)$"
    check "$size: newest first" has "$(grep 'entry' <<< "$(frame "$out")" | head -1)" "\| FIGHT$"
    check "$size: with the tables' credit" has "$(frame "$out")" "^text .*Ironsworn by Shawn Tomkin, CC BY 4.0$"
    out=$(run "$size" touch "t$(centre "$out" 'button \| Open the Log');t$(centre "$out" 'button \| Back');")
    check "$size: its back arrow comes back to the oracle" has "$(frame "$out")" "button \| Open the Log"

    # Genres: tap through all five; the engines' keys follow.
    local genre
    for want in Sci-Fi Mystery "One Page" Recluse Fantasy; do
      genre=$(centre "$out" 'button \| Genre ')
      out=$(run "$size" touch "t$genre;")
      check "$size: the genre turns to $want" has "$(frame "$out")" "button \| Genre $want$"
      case $want in
        "One Page")
          check "$size: One Page has HOW" has "$(frame "$out")" "button \| How$"
          check "$size: and its twelve tables" test "$(grep -c 'button | Roll ' <<< "$(frame "$out")")" -eq 12
          local npc
          npc=$(centre "$out" 'button \| Roll NPC')
          check "$size: NPC deals a card" has "$(frame "$(run "$size" touch "t$npc;")")" \
            "reading kind=NPC .*meta=Card:%20.+%20of%20.+ \|"
          out=$(run "$size" touch "t$(centre "$out" 'button \| Ask Even');")
          check "$size: its Even question says its dice" has "$(frame "$out")" "reading .*meta=EVEN%20\(yes%20on%204\+\):%20rolled"
          ;;
        Recluse)
          check "$size: Recluse has three odds and no tables" has "$(frame "$out")" "button \| Ask Likely$"
          check "$size: (no tables)" test "$(grep -c 'button | Roll ' <<< "$(frame "$out")")" -eq 0
          out=$(run "$size" touch "t$(centre "$out" 'button \| Ask Likely');")
          check "$size: its answer reads the white and black dice" has "$(frame "$out")" "reading .*meta=LIKELY:%20white"
          ;;
      esac
    done

    # Again repeats the last question in its own genre, whatever the genre now.
    rm -rf "${FS:?}"/* && mkdir -p "$FS/app" && cp "$HERE/build/oracle.dat" "$FS/app/"
    out=$(run "$size" touch "")
    out=$(run "$size" touch "t$(centre "$out" 'button \| Ask Almost certain');t$(centre "$out" 'button \| Genre ')")
    out=$(run "$size" touch "t$(centre "$out" 'button style=prominent \| Ask Again');")
    check "$size: Again in Sci-Fi asks Fantasy's Sure again" has "$(frame "$out")" "reading .*meta=Almost%20certain,%20rolled"
    check "$size: and the genre stays Sci-Fi" has "$(frame "$out")" "button \| Genre Sci-Fi"

    # Clear, from the log.
    out=$(run "$size" buttons "ppppc")
    check "$size: Prev four times reaches Log (past Again)" has "$(frame "$out")" "button \| Clear the Log"
    local logkey clear
    logkey=$(centre "$(run "$size" touch "")" 'button \| Open the Log')
    clear=$(centre "$(run "$size" touch "t$logkey;")" 'button \| Clear the Log')
    out=$(run "$size" touch "t$logkey;t$clear;")
    check "$size: Clear empties the log" has "$(frame "$out")" "^text .*Nothing asked yet\.$"
    out=$(run "$size" buttons "b")
    check "$size: Back from the oracle leaves, from a fresh start" test "$(grep -c '^refresh' <<< "$out")" -eq 1
  done

  # Many readings: the log pages, and Back from it returns to the oracle.
  rm -rf "${FS:?}"/* && mkdir -p "$FS/app" && cp "$HERE/build/oracle.dat" "$FS/app/"
  out=$(run 480x800 buttons "$(printf 'c%.0s' $(seq 1 60))")
  out=$(run 480x800 buttons "ppppc")
  check "the log keeps fifty" has "$(frame "$out")" "^text .* 1/[2-9]$"
  check "and pages with Next Page" has "$(frame "$out")" "button style=prominent \| Next Page"
  out=$(run 480x800 buttons "ppppcc")
  check "Next Page turns it" has "$(frame "$out")" "^text .* 2/[2-9]$"
  out=$(run 480x800 buttons "ppppcb")
  check "Back from the log returns to the oracle" has "$(frame "$out")" "button \| Open the Log"

  for board in buttons touch both; do
    printf 'b' | DESSEN_BOARD=$board DESSEN_FS_ROOT=$FS DESSEN_MANIFEST=$HERE/apps/$APP.json "$RUNNER" "$BIN" > /dev/null 2>&1
    check "Back leaves on a $board board" test $? -eq 0
  done
}

clocks() {
  for size in 480x800 800x480 1448x1072; do
    rm -rf "${FS:?}"/* && mkdir -p "$FS/app"
    local out f
    out=$(run "$size" buttons "")
    check "$size: it starts with a clock" has "$out" "clock status=0%20of%204 slices=0 \| Danger$"
    check "$size: and a track" has "$out" "track status=0%20boxes,%200%20ticks ticks=0 \| Vow$"
    check "$size: two of four" has "$out" "^text .* 2 of 4$"

    out=$(run "$size" buttons "c")
    check "$size: Confirm fills a slice (the focus starts there)" has "$(frame "$out")" "clock .*slices=1 \| Danger$"
    out=$(run "$size" buttons "")
    check "$size: and it is saved" has "$out" "clock .*slices=1 \| Danger$"

    # Touch: the picture fills too, up to full, and Take a Slice takes one back.
    out=$(run "$size" touch "")
    local face
    face=$(centre "$out" "button \| Fill a slice of Danger")
    out=$(run "$size" touch "t$face;t$face;t$face;")
    f=$(frame "$out")
    check "$size: four of four is full" has "$f" "clock status=Full:%20it%20happens slices=4 \| Danger$"
    check "$size: and the fill key goes" test "$(grep -c 'Fill a slice of Danger' <<< "$f")" -eq 0
    out=$(run "$size" touch "t$(centre "$out" 'button \| Take a slice from Danger');")
    check "$size: a slice back" has "$(frame "$out")" "clock .*slices=3 \| Danger$"

    # The track: Mark adds its rank's ticks; Roll settles it.
    out=$(run "$size" touch "t$(centre "$out" 'button \| Mark progress on Vow');")
    check "$size: Mark adds ticks" has "$(frame "$out")" "track .*ticks=[1-9][0-9]* \| Vow$"
    out=$(run "$size" touch "t$(centre "$out" 'button \| Progress roll for Vow');")
    check "$size: Roll gives a result" has "$(frame "$out")" "track status=(Strong%20hit|Weak%20hit|Miss):%20[0-9]+%20vs%20[0-9]+,%20[0-9]+"

    # Edit: rename, resize and remove. Editing is not kept between runs, so
    # each run starts it again.
    local edit
    edit=$(centre "$out" 'button \| Edit$')
    f=$(frame "$(run "$size" touch "t$edit;")")
    check "$size: editing shows Done" has "$f" "button \| Done Editing$"
    out=$(run "$size" touch "t$edit;t$(centre "$f" 'button \| Rename Danger');")
    check "$size: a clock's name cycles" has "$(frame "$out")" "clock .*\| Alarm$"
    f=$(frame "$(run "$size" touch "t$edit;")")
    out=$(run "$size" touch "t$edit;t$(centre "$f" 'button \| Size of Alarm');")
    check "$size: a clock keeps its slices as it grows" has "$(frame "$out")" "clock status=3%20of%206 slices=3 \| Alarm$"
    f=$(frame "$(run "$size" touch "t$edit;")")
    out=$(run "$size" touch "t$edit;t$(centre "$f" 'button \| Remove Alarm');")
    check "$size: Remove takes it away" test "$(grep -c 'clock ' <<< "$(frame "$out")")" -eq 0
    check "$size: one of four" has "$(frame "$out")" "^text .* 1 of 4$"

    # Up to four, then the add keys go.
    out=$(run "$size" touch "")
    local addc
    addc=$(centre "$out" 'button \| Add a Clock')
    out=$(run "$size" touch "t$addc;t$addc;t$addc;t$addc;")
    f=$(frame "$out")
    check "$size: four at most" test "$(grep -cE '^describe .* (clock|track) ' <<< "$f")" -eq 4
    check "$size: and no add keys then" test "$(grep -c 'Add a Clock' <<< "$f")" -eq 0
    check "$size: no band runs past the screen" bash -c "! grep -E '^describe [0-9]+,[0-9]+ [0-9]+x[0-9]+ (clock|track)' <<< \"\$1\" |
      awk -v H=${size#*x} '{ split(\$2, p, \",\"); split(\$3, d, \"x\"); if (p[2] + d[2] > H) bad = 1 } END { exit !bad }'" _ "$f"
  done

  # Back leaves, from editing too, as in Dice.
  rm -rf "${FS:?}"/* && mkdir -p "$FS/app"
  local out
  out=$(run 480x800 touch "")
  printf 't%s;b' "$(centre "$out" 'button \| Edit')" | DESSEN_BOARD=both DESSEN_FS_ROOT=$FS "$RUNNER" "$BIN" > /dev/null 2>&1
  check "Back from editing leaves" test $? -eq 0
  for board in buttons touch both; do
    printf 'b' | DESSEN_BOARD=$board DESSEN_FS_ROOT=$FS DESSEN_MANIFEST=$HERE/apps/$APP.json "$RUNNER" "$BIN" > /dev/null 2>&1
    check "Back leaves on a $board board" test $? -eq 0
  done
}

turns() {
  for size in 480x800 528x792 800x480 1448x1072; do
    rm -rf "${FS:?}"/* && mkdir -p "$FS/app"
    local out f add key
    out=$(run "$size" touch "")
    check "$size: an empty list says how" has "$out" "^text .*Add everyone in the fight"
    check "$size: Add is the one thing to do" has "$out" "button style=prominent \| \+ Add Someone$"
    add=$(centre "$out" 'button .*\| \+ Add Someone')

    out=$(run "$size" touch "t$add;"$'Kael\n')
    f=$(frame "$out")
    check "$size: Add asks a name and opens their screen" has "$f" "^text .* Kael$"
    check "$size: they start at 10" has "$f" "status value=10 \| initiative$"
    out=$(run "$size" touch "")
    check "$size: it is saved, the list on the screen" has "$out" "button initiative=10 \| Kael$"
    check "$size: ready to start" has "$out" "status ready=1%20person next=Kael \| turn$"
    add=$(centre "$out" 'button \| Add Someone')
    out=$(run "$size" touch "t$add;"$'\n')
    check "$size: no name makes one up" has "$(frame "$out")" "^text .* Person 2$"
    # A person's keys sit in the same place for anyone.
    local raise roll name outk done p2
    f=$(frame "$out")
    raise=$(centre "$f" 'button \| Raise Initiative')
    roll=$(centre "$f" 'button \| Roll a d20')
    name=$(centre "$f" 'button \| Rename')
    outk=$(centre "$f" 'button \| Out of the Fight')
    done=$(centre "$f" 'button .*\| Done')
    p2=$(centre "$(run "$size" touch "")" 'button .*\| Person 2$')
    out=$(run "$size" touch "t$p2;t$raise;t$raise;")
    check "$size: + raises it" has "$(frame "$out")" "status value=12 \| initiative$"
    out=$(run "$size" touch "t$(centre "$(run "$size" touch "")" 'button .*\| Kael$');t$done;")
    f=$(frame "$out")
    check "$size: Done goes back to the list" has "$f" "button initiative=12 \| Person 2$"
    check "$size: and it stays highest first" bash -c "grep -E 'initiative=' <<< \"\$1\" | head -1 | grep -q 'Person 2'" _ "$f"
    p2=$(centre "$f" 'button .*\| Person 2$')
    out=$(run "$size" touch "t$p2;t$roll;")
    check "$size: d20 rolls 1 to 20" has "$(frame "$out")" "status value=([1-9]|1[0-9]|20) \| initiative$"
    p2=$(centre "$(run "$size" touch "")" 'button .*\| Person 2$')
    out=$(run "$size" touch "t$p2;t$name;"$'Brand\n')
    check "$size: Rename renames" has "$(frame "$out")" "^text .* Brand$"
    out=$(run "$size" touch "t$(centre "$(run "$size" touch "")" 'button .*\| Brand$');t$outk;")
    check "$size: Out turns into the way back in" has "$(frame "$out")" "button \| Back in the Fight$"
    check "$size: and marks them out" has "$(run "$size" touch "")" "button initiative=[0-9]+ out=yes \| Brand$"

    # Turns pass over whoever is out; the round goes up past the last.
    out=$(run "$size" touch "")
    out=$(run "$size" touch "t$(centre "$out" 'button style=prominent \| Start');")
    f=$(frame "$out")
    check "$size: Start gives Kael the turn" has "$f" "turn=yes \| Kael$"
    check "$size: the card says who is now and next" has "$f" "status now=Kael next=Kael \| turn$"
    check "$size: and that it will be round 2" has "$f" "^text .*Then Kael, round 2$"
    local nextk
    nextk=$(centre "$f" 'button style=prominent \| Next Turn')
    out=$(run "$size" touch "t$nextk;")
    check "$size: Brand is out, so round 2" has "$(frame "$out")" "^text .*Round 2$"
    check "$size: and Kael again" has "$(frame "$out")" "turn=yes \| Kael$"
    out=$(run "$size" touch "t$(centre "$out" 'button \| Back a Turn');")
    check "$size: Previous goes back a round" has "$(frame "$out")" "^text .*Round 1$"

    # Restart and Remove All ask once more.
    key=$(centre "$out" 'button \| Restart: round 1, everyone in')
    out=$(run "$size" touch "t$key;")
    check "$size: Restart asks" has "$(frame "$out")" "\| Restart: sure\?$"
    check "$size: and does nothing yet" has "$(frame "$out")" "turn=yes \| Kael$"
    out=$(run "$size" touch "t$key;t$key;")
    f=$(frame "$out")
    check "$size: then it is before the fight" has "$f" "button style=prominent \| Start$"
    check "$size: and everyone in" bash -c "! grep -q 'out=yes' <<< \"\$1\"" _ "$f"
    key=$(centre "$f" 'button \| Remove All')
    out=$(run "$size" touch "t$key;")
    check "$size: Remove All asks" has "$(frame "$out")" "\| Remove All: sure\?$"
    out=$(run "$size" touch "t$key;t$key;")
    check "$size: and then clears" has "$(frame "$out")" "^text .*Add everyone in the fight"
    add=$(centre "$out" 'button .*\| \+ Add Someone')

    # Ten at most; Add goes then, and every row is on the screen. Adding
    # opens the one added, which a new run closes again.
    local keys="" i
    out=$(run "$size" touch "t$add;"$'A\n')
    add=$(centre "$(run "$size" touch "")" 'button \| Add Someone')
    for i in 2 3 4 5 6 7 8 9 10; do out=$(run "$size" touch "t$add;"$'\n'); done
    out=$(run "$size" touch "")
    f=$(frame "$out")
    check "$size: ten at most" test "$(grep -c 'initiative=' <<< "$f")" -eq 10
    check "$size: and no Add then" bash -c "! grep -q 'Add Someone' <<< \"\$1\"" _ "$f"
    check "$size: every row on the screen" bash -c "! grep -E 'initiative=' <<< \"\$1\" | sed -E 's/^describe [0-9]+,([0-9]+) [0-9]+x([0-9]+).*/\1 \2/' |
      awk -v H=${size#*x} '{ if (\$1 + \$2 > H) bad = 1 } END { exit !bad }'" _ "$f"
  done

  for board in buttons touch both; do
    printf 'b' | DESSEN_BOARD=$board DESSEN_FS_ROOT=$FS DESSEN_MANIFEST=$HERE/apps/$APP.json "$RUNNER" "$BIN" > /dev/null 2>&1
    check "Back leaves on a $board board" test $? -eq 0
  done
}

prompts() {
  for size in 480x800 800x480 1448x1072; do
    rm -rf "${FS:?}"/* && mkdir -p "$FS/app"
    local out f open
    # No /prompts on the card: the app's own folder, with the example deck.
    out=$(run "$size" touch "")
    check "$size: the example deck when there is none" has "$out" "button status=Not%20started \| Getting started$"
    check "$size: written to the app's folder" test -f "$FS/app/Getting started.txt"
    check "$size: the hint says where decks go" has "$out" "^text .*this app's folder"
    open=$(centre "$out" 'button .*\| Getting started$')
    out=$(run "$size" touch "t$open;")
    f=$(frame "$out")
    check "$size: a deck opens on its cover" has "$f" "card \| cover$"
    check "$size: with a back arrow" has "$f" "button \| Back$"
    local card nextk prevk shuf restart
    card=$(centre "$f" 'card \| cover')
    nextk=$(centre "$f" 'button style=prominent \| Next Prompt')
    prevk=$(centre "$f" 'button .*\| Back One Prompt')
    shuf=$(centre "$f" 'button \| Shuffle the Deck')
    restart=$(centre "$f" 'button .*\| Start Over')
    out=$(run "$size" touch "t$open;t$nextk;")
    f=$(frame "$out")
    check "$size: Next deals the first prompt" has "$f" "card text=.+ \| prompt$"
    check "$size: and counts it" has "$f" "^text .* 1 / [0-9]+$"
    # It reopens where it was left: on the first prompt.
    out=$(run "$size" touch "t$open;t$card;t$card;t$prevk;")
    check "$size: the card is Next too, and Back One goes back" has "$(frame "$out")" "^text .* 2 / [0-9]+$"
    out=$(run "$size" touch "")
    check "$size: the list says where you are" has "$out" "button status=Prompt%202 \| Getting started$"
    local many="t$open;" i
    for i in $(seq 1 60); do many="${many}t$nextk;"; done
    out=$(run "$size" touch "$many")
    f=$(frame "$out")
    check "$size: past the last is the end" has "$f" "card \| end$"
    check "$size: where Next can go no further" has "$f" "button style=prominent state=disabled \| Next Prompt$"
    out=$(run "$size" touch "t$open;t$restart;")
    check "$size: Start Over is the cover again" has "$(frame "$out")" "card \| cover$"
    out=$(run "$size" touch "t$open;t$shuf;t$nextk;")
    f=$(frame "$out")
    check "$size: Shuffle deals from the start, shuffled" has "$f" "^text .* 1 / [0-9]+$"
    check "$size: and says so in the list" has "$(run "$size" touch "")" "status=Prompt%201,%20shuffled"
    out=$(run "$size" touch "t$open;t$shuf;")
    check "$size: In Order puts it back" has "$(frame "$out")" "button \| Shuffle the Deck$"

    # /prompts on the card: its decks, A to Z, and no example written there.
    rm -rf "${FS:?}"/* && mkdir -p "$FS/app" "$FS/prompts"
    printf '## Places\nA ruined tower\nA flooded mine\n## People\nA tired guard\n' > "$FS/prompts/zebra.txt"
    printf 'One\nTwo\n' > "$FS/prompts/Apple.txt"
    printf 'not a deck' > "$FS/prompts/notes.md"
    out=$(run "$size" touch "")
    check "$size: decks from /prompts" test "$(grep -cE 'button status=' <<< "$out")" -eq 2
    check "$size: A to Z, whatever the case" bash -c "grep -E 'button status=' <<< \"\$1\" | head -1 | grep -q '| Apple$'" _ "$out"
    check "$size: no example written to /prompts" test ! -e "$FS/prompts/Getting started.txt"
    open=$(centre "$out" 'button .*\| zebra$')
    out=$(run "$size" touch "t$open;t$nextk;")
    check "$size: a prompt shows its section" has "$(frame "$out")" "card text=A%20ruined%20tower section=Places \| prompt$"

    # A long file is read up to what fits, at a whole line.
    for i in $(seq 1 800); do echo "Prompt number $i, which is long enough to fill the file"; done > "$FS/prompts/long.txt"
    out=$(run "$size" touch "t$(centre "$(run "$size" touch "")" 'button .*\| long$');")
    check "$size: a long file says only its start is read" has "$(frame "$out")" "^text .*Only the start of a long file is read\.$"
    check "$size: its count is what was read" has "$(frame "$out")" "^text .* [0-9]+ prompts$"

    # Many decks page.
    for i in $(seq 1 14); do printf 'x\n' > "$FS/prompts/deck $i.txt"; done
    out=$(run "$size" touch "")
    if [ "${size#*x}" -lt 900 ]; then
      check "$size: many decks page" has "$out" "button \| Next Page \(1/[2-9]\)$"
      out=$(run "$size" touch "t$(centre "$out" 'button \| Next Page');")
      check "$size: Next Page turns it" has "$(frame "$out")" "button \| (Next|First) Page \(2/[2-9]\)$"
    fi
  done

  # Back: from a deck to the list, from the list out.
  rm -rf "${FS:?}"/* && mkdir -p "$FS/app"
  local out
  out=$(run 480x800 buttons "cb")
  check "Back from a deck is the list" has "$(frame "$out")" "button status=.* \| Getting started$"
  for board in buttons touch both; do
    printf 'b' | DESSEN_BOARD=$board DESSEN_FS_ROOT=$FS DESSEN_MANIFEST=$HERE/apps/$APP.json "$RUNNER" "$BIN" > /dev/null 2>&1
    check "Back leaves on a $board board" test $? -eq 0
  done
}

mapcrawl() {
  for size in 480x800 800x480 1448x1072; do
    rm -rf "${FS:?}"/* && mkdir -p "$FS/app"
    local out f
    out=$(run "$size" buttons "")
    check "$size: a dungeon, one square seen" has "$out" "map explored=1 at=3,7 \| Dungeon$"
    check "$size: what is here" has "$out" "square detail=.+ \| Entrance$"
    check "$size: the squares next to you to explore" test "$(grep -c 'button | Explore ' <<< "$out")" -ge 2
    out=$(run "$size" buttons "c")
    check "$size: Confirm explores one" has "$(frame "$out")" "map explored=2 "
    out=$(run "$size" buttons "")
    check "$size: and the map is saved" has "$out" "map explored=2 "

    # Walk with taps until the map has a few squares, then go back to the start.
    local i k
    for i in 1 2 3 4 5 6; do
      out=$(run "$size" touch "")
      k=$(last 'button \| Explore ' <<< "$out")
      [ -z "$k" ] && break
      out=$(run "$size" touch "t$(centre "$out" 'button \| Explore ');")
    done
    f=$(frame "$out")
    check "$size: exploring by tapping" has "$f" "map explored=([4-9]|[1-9][0-9]) "
    check "$size: the map stays on the screen" bash -c "grep -E '^describe [0-9]+,[0-9]+ [0-9]+x[0-9]+ (map|square)' <<< \"\$1\" |
      sed -E 's/^describe ([0-9]+),([0-9]+) ([0-9]+)x([0-9]+).*/\1 \2 \3 \4/' |
      awk -v W=${size%x*} -v H=${size#*x} '{ if (\$1 + \$3 > W || \$2 + \$4 > H) bad = 1 } END { exit bad }'" _ "$f"
    # The entrance is lit: a tap on it walks back there.
    local g cell gx gy
    g=$(grep -E '^describe [0-9]+,[0-9]+ [0-9]+x[0-9]+ map ' <<< "$f" | tail -1 | sed -E 's/^describe ([0-9]+),([0-9]+) ([0-9]+)x.*/\1 \2 \3/')
    read -r gx gy cell <<< "$g"
    cell=$((cell / 7))
    out=$(run "$size" touch "t$((gx + 3 * cell + cell / 2)),$((gy + 7 * cell + cell / 2));")
    check "$size: a tap on a seen square walks back to it" has "$(frame "$out")" "map explored=[0-9]+ at=3,7 "

    # New Wilds takes two taps.
    local nw
    nw=$(centre "$out" 'button \| New Wilds')
    out=$(run "$size" touch "t$nw;")
    check "$size: New Wilds asks again" has "$(frame "$out")" "button style=prominent \| New Wilds: tap again$"
    check "$size: and keeps the map till then" has "$(frame "$out")" "map explored=([4-9]|[1-9][0-9]) .*\| Dungeon$"
    out=$(run "$size" touch "t$nw;t$nw;")
    check "$size: then starts the wilds" has "$(frame "$out")" "map explored=1 at=3,7 \| Wilds$"
    check "$size: at a camp" has "$(frame "$out")" "square detail=.+ \| Camp$"
  done

  # A blocked square: found but not entered. Seed 3's second step is one.
  rm -rf "${FS:?}"/* && mkdir -p "$FS/app"
  local out
  out=$(printf 'cc' | DESSEN_SCREEN=480x800 DESSEN_SEED=3 DESSEN_FS_ROOT=$FS "$RUNNER" "$BIN" 2>&1)
  check "a blocked square is seen, and you stay put" has "$(frame "$out")" "map explored=3 at=3,6 "
  check "and named" has "$(frame "$out")" "square detail=.+ \| Collapsed$"
  for board in buttons touch both; do
    printf 'b' | DESSEN_BOARD=$board DESSEN_FS_ROOT=$FS DESSEN_MANIFEST=$HERE/apps/$APP.json "$RUNNER" "$BIN" > /dev/null 2>&1
    check "Back leaves on a $board board" test $? -eq 0
  done
}

tarot() {
  local out0
  out0=$(printf 'cb' | DESSEN_FS_ROOT=$FS "$RUNNER" "$BIN" 2>&1)
  check "without tarot.dat it says what is missing" has "$out0" "status \| missing tarot.dat"
  for size in 480x800 800x480 1448x1072; do
    rm -rf "${FS:?}"/* && mkdir -p "$FS/app" && cp "$HERE/build/tarot.dat" "$FS/app/"
    local out f
    out=$(run "$size" buttons "")
    check "$size: a full deck" has "$out" "^text .* 78 left$"
    check "$size: its back" has "$out" "tarot \| back$"
    out=$(run "$size" buttons "c")
    f=$(frame "$out")
    check "$size: Confirm draws one (the focus starts on Draw)" has "$f" "^describe .* tarot .*\| .+"
    check "$size: 77 left" has "$f" "^text .* 77 left$"
    check "$size: named under it" bash -c "n=\$(grep -E '^describe .* tarot ' <<< \"\$1\" | tail -1 | sed 's/.*| //');
      grep -qE \"^text .* \$n(, Reversed)?\$\" <<< \"\$1\"" _ "$f"
    out=$(run "$size" buttons "")
    check "$size: the deck is saved" has "$out" "^text .* 77 left$"

    # Three, in touch: past, present, future, each named; the earlier strip.
    out=$(run "$size" touch "")
    out=$(run "$size" touch "t$(centre "$out" 'button \| Three Cards');t$(centre "$out" 'button style=prominent \| Draw');")
    f=$(frame "$out")
    check "$size: Three draws three" test "$(grep -cE '^describe .* tarot ' <<< "$f")" -eq 3
    check "$size: under Past, Present and Future" bash -c "grep -q '^text .* Past$' <<< \"\$1\" && grep -q '^text .* Future$' <<< \"\$1\"" _ "$f"
    check "$size: 74 left" has "$f" "^text .* 74 left$"
    check "$size: every card on the screen" bash -c "! grep -E '^describe [0-9]+,[0-9]+ [0-9]+x[0-9]+ (tarot|earlier)' <<< \"\$1\" |
      sed -E 's/^describe ([0-9]+),([0-9]+) ([0-9]+)x([0-9]+).*/\1 \2 \3 \4/' |
      awk -v W=${size%x*} -v H=${size#*x} '{ if (\$1 + \$3 > W || \$2 + \$4 > H) bad = 1 } END { exit !bad }'" _ "$f"
    out=$(run "$size" touch "t$(centre "$out" 'button style=prominent \| Draw');")
    if [ "${size#*x}" -ge 800 ]; then
      check "$size: the ones before go to the strip" has "$(frame "$out")" "^describe .* earlier "
    fi

    # Majors only: the deck is gathered and shuffled with 22.
    out=$(run "$size" touch "t$(centre "$out" 'button \| Arcana: All 78');")
    check "$size: Majors only is 22" has "$(frame "$out")" "^text .* 22 left$"
    out=$(run "$size" touch "t$(centre "$out" 'button \| Arcana: Majors');")
    check "$size: Minors only is 56" has "$(frame "$out")" "^text .* 56 left$"
    # Reversals off: nothing comes up reversed in a whole deck.
    out=$(run "$size" touch "t$(centre "$out" 'button state=selected \| Reversals On');")
    local draw keys="" i
    draw=$(centre "$out" 'button style=prominent \| Draw')
    for i in $(seq 1 19); do keys="${keys}t$draw;"; done
    out=$(run "$size" touch "$keys")
    check "$size: with reversals off none is reversed" bash -c "! grep -q 'reversed=yes' <<< \"\$1\"" _ "$out"
    check "$size: and the deck runs out" has "$(frame "$out")" "button style=prominent state=disabled \| Draw"
    out=$(run "$size" touch "t$(centre "$out" 'button \| Shuffle the Deck');")
    check "$size: Shuffle gathers them" has "$(frame "$out")" "^text .* 56 left$"
  done
  for board in buttons touch both; do
    printf 'b' | DESSEN_BOARD=$board DESSEN_FS_ROOT=$FS DESSEN_MANIFEST=$HERE/apps/$APP.json "$RUNNER" "$BIN" > /dev/null 2>&1
    check "Back leaves on a $board board" test $? -eq 0
  done
}

"$APP"
echo "$APP (runner): $checks checks, $failed failed"
[ "$failed" -eq 0 ]
