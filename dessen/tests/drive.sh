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

"$APP"
echo "$APP (runner): $checks checks, $failed failed"
[ "$failed" -eq 0 ]
