# Pair Pressure

A dice game for two by Dreamwall, on one device they pass across the
table. Rules in `PairPressureCore`, pixels in `PairPressureScreens`, and a web
copy of both in `web/pairpressure/index.html`: change one, change the other.

Six dice, first to 30.

| Hand | Points | One roll of all six |
| --- | --- | --- |
| Six of a kind | 15 | 0.01% |
| Five of a kind | 10 | 0.4% |
| Straight 1-6 | 8 | 1.5% |
| Two triples | 7 | 0.6% |
| Four of a kind | 6 | 5% |
| Three pairs | 5 | 4% |
| Full house (3+2) | 4 | 15% |
| Three of a kind | 3 | 15% |
| Two pairs | 2 | 35% |
| One pair | 1 | 23% |

Strongest first, and only the best hand counts: four of a kind plus a pair is
four of a kind. Every roll makes something, because six dice with no two alike
are a straight. `host-tests/pairpressure` counts all 46,656 rolls against this
table.

**Classic.** Roll all six, keep any and reroll the rest, up to twice. Kept dice
can go back into play. Score the final hand.

**Pass Roll.** A turn as in Classic, which can also end by passing a hand on:
after any roll, lock the dice of a hand. The other player keeps those and rerolls
the rest once. A stronger type of hand beats it and scores the points of the hand
that was locked; if not, a tie included, the locked hand scores double. Then the
other player has a turn of their own.

## What the printed rules left open

Dreamwall's answers, 2026-12-25 and 26:

- **Two modes.** Pass Roll began as a game of nothing but passing, one roll and
  lock each round. Choosing when to pass turned out better, and replaced it.
- **One reroll to beat a hand, not two.** With one, two pairs are beaten two times
  in three. With two they are beaten 89% of the time.
- **A hand of all six dice cannot be passed:** there is nothing left to reroll, so
  it would be a free double every time.
- **Beating a hand scores the points of the hand that was locked,** not the
  stronger one's: otherwise passing is a bad deal with anything short of five of
  a kind. As it is, a full house is an even choice and four of a kind slightly
  better passed.
- **Any hand can be locked,** not only the best. BEST picks the best for you. It
  is never worse on average.
- **The second player always gets a last turn,** unless they are already there and
  ahead by beating the first's hand. If both are at 30 or more the higher score
  wins, and a tie is another turn each.
- The players take turns starting a new game. You can stop before using every
  reroll, but against a locked hand only once it is beaten.

## The computer

It plays as player 2, in both modes. Each choice is worked out over every way the
dice can fall (`plan`), so it keeps what scores best on average; near the end it
plays to win rather than for points. It moves one step per press of NEXT, so you
can see what it keeps.
