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
  # The oracle needs PSRAM (it asks for 128 KB): without it the runner refuses.
  printf 'b' | DESSEN_FS_ROOT=$FS DESSEN_MANIFEST=$HERE/apps/$APP.json "$RUNNER" "$BIN" > /dev/null 2>&1
  check "a board without PSRAM does not start it" test $? -eq 103
  export DESSEN_PSRAM=1
  frame() {
    local n
    n=$(grep -n '^refresh' <<< "$1" | tail -2 | cut -d: -f1)
    if [ "$(wc -l <<< "$n")" -lt 2 ]; then printf '%s\n' "$1"; else sed -n "$(head -1 <<< "$n"),\$p" <<< "$1"; fi
  }
  for size in 480x800 800x480 1448x1072; do
    rm -rf "${FS:?}"/* && mkdir -p "$FS/app"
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
    rm -rf "${FS:?}"/* && mkdir -p "$FS/app"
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
  rm -rf "${FS:?}"/* && mkdir -p "$FS/app"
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

"$APP"
echo "$APP (runner): $checks checks, $failed failed"
[ "$failed" -eq 0 ]
