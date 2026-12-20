# CrossDeck tools as Dessen apps

CrossDeck's Tabletop tools, ported to [Dessen](https://github.com/Free-Ink/dessen):
small sandboxed apps that run inside a CrossPoint firmware built with Dessen
support, launched from its Plugins menu instead of being built into the
firmware. One `app.bin` runs on every board.

| App | What it is |
| --- | --- |
| Cards | A deck of playing cards: draw, the last five draws in a strip, shuffle, jokers in or out. Saved between launches. |
| Hit Points | One counter, two or three (you and two foes): -1, -5, +1, +5, a name to rename, a start to cycle, its own Reset, the latest changes. In CrossDeck's number faces. Saved. |
| Dice | A pool of up to twelve dice of seven kinds, rolled together: the total, the formula, each die's face, the six totals before. Saved. |
| Oracle | Yes-or-no questions at five odds and nine random tables, in Fantasy, Sci-Fi and Mystery (Ironsworn's tables), plus the One Page Solo Engine and Recluse; Again, and a log of the last fifty. Saved. Runs without PSRAM: its tables' text is in `oracle.dat` beside it. |

Each app keeps CrossDeck's behaviour and its artwork, and follows Dessen's
screen standards (a bar, the content, one primary button). The art is
CrossDeck's own: `tools/gen_art.py` copies the bitmaps an app draws from
`src/apps_local/tabletop/TabletopArt.h`, and the glyphs of CrossDeck's faces
from `src/apps_local/ui/fonts/`, into `apps/<app>_art.h` (`make art`), and
`make test` fails if a copy falls behind.

Each app's logic is checked against CrossDeck's own code: Cards deals what
CrossDeck's Cards deals from the same seed, and Hit Points and Dice end 20,000
random operations in the same state as CrossDeck's. The Oracle goes further:
it is CrossDeck's own `TabletopOracle.cpp` and `TabletopEngines.cpp`, compiled
into the app unchanged, so its tables cannot drift from CrossDeck's.

The Oracle's tables hold about 53 KB of text, more than Dessen's 64 KB leaves
room for beside the code, so the text goes in a file of its own,
`oracle.dat`, beside the app on the card. `tools/gen_oracle_file.py` splits
CrossDeck's `OracleTables.h`: the dice ranges stay in the program, the text
goes to the file, and the app reads a row at a time. That brings the app to
about 48 KB of its 64, so it runs on boards without PSRAM (the X3 and X4C) as
well. `tests/test_oracle_file.sh` builds CrossDeck's oracle both ways and
checks that 18,800 readings in every genre come out the same.

Dessen apps link no C or C++ library; `apps/include/` stands in for the few
headers CrossDeck's code includes, and `apps/libc/dsn_libc.c` for the handful
of functions behind them (`snprintf` for the formats it uses, `strtol`,
`strchr` and a few more), held to the host's C library by
`tests/test_libc.cpp`.

## Putting one on a device

Download `dessen-plugins` from the latest run of the **Dessen apps** workflow
(or `make sd` here), and copy its folders into `/plugins/` on the SD card. The
firmware must be built with `-DCROSSPOINT_DESSEN_APPS` (crosspoint-reader's
`feat/dessen-apps` branch); CrossDeck's own firmware is not. CrossPoint's
maintainers plan to merge Dessen once 2.1 is released; until then it takes a
build of that branch. Keep `oracle.dat` in the Oracle's folder. Then
**Settings → Connectivity → Plugins**, and **Home → Plugins → Cards**.

## Building and testing

Needs a Dessen checkout with a FreeInk SDK checkout beside it, and an RV32 GCC
(Ubuntu: `apt install gcc-riscv64-unknown-elf`).

```sh
make test     # unit tests, then every screen driven in Dessen's desktop runner
make shots    # pictures of every screen at 480x800, 800x480 and 1448x1072, in build/shots/
make sd       # build/sd/plugins/<app>/, ready for the card
```

`DESSEN=` and `FREEINK_SDK=` point at the checkouts (default `../../dessen`
and the SDK beside it). CI pins both to the commits these apps were tested
against (`.github/workflows/dessen.yml`): Dessen's call list is pre-release.

Nothing here has run on a device yet.

## Layout

- `apps/<app>.c` the app; `apps/<app>_core.h` its logic, plain C with no Dessen
  calls; `apps/<app>_art.h` its art, generated; `apps/<app>.json` its manifest.
- `apps/oracle.cpp` the Oracle, with `apps/include/` and `apps/libc/` (above).
- `tests/test_<app>.cpp` unit tests for the logic, `tests/drive.sh` the runner
  drive, `tests/shots.sh` the pictures.
