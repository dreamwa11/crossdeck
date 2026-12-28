# CrossDeck tools as Dessen apps

CrossDeck's Tabletop and storytelling tools, ported to [Dessen](https://github.com/Free-Ink/dessen):
small sandboxed apps that run inside CrossPoint's own firmware, launched from
its Plugins menu instead of being built in. One `app.bin` runs on every board.

| App | What it is |
| --- | --- |
| Cards | A deck of playing cards: draw, the last five draws in a strip, shuffle, jokers in or out. Saved between launches. |
| Hit Points | One counter, two or three (you and two foes): -1, -5, +1, +5, a name to rename, a start to cycle, its own Reset, the latest changes. In CrossDeck's number faces. Saved. |
| Dice | A pool of up to twelve dice, rolled together: seven kinds on the first screen, and under More a d66, Fate dice (dF) and any other size from d2 to d1000. It shows the total, the formula, each die's face, the rolls before under them, and a log of the last fifty with every die. Total Off shows each kind of die by itself instead of adding them up. Saved. |
| Tarot | The Rider-Waite-Smith deck in Pamela Colman Smith's drawings, all 78: one card or three (past, present, future), all, majors or minors, reversals on or off, the earlier draws in a strip. Saved. The drawings are in `tarot.dat` beside it. |
| Oracle | Yes-or-no questions at five odds and nine random tables, in Fantasy, Sci-Fi and Mystery (Ironsworn's tables), plus the One Page Solo Engine and Recluse; choose which one is in use and which show at all; Again, and a log of the last fifty. Saved. Its tables' text is in `oracle.dat` beside it. |
| Clocks | Up to four clocks (4, 6 or 8 slices) and progress tracks of 1 to 10 boxes, named from short lists: plain ones that go a box at a time, or Ironsworn's, marked by rank and, at 10 boxes, settled with a progress roll. Either goes a tick at a time too. Edit moves a track by one box and sets its length. Saved. |
| Turns | An initiative order of up to ten: a card for whose turn it is and who comes next, Next Turn and the rounds; each person has a screen of their own for initiative (or a d20), name, and out or in. Saved. |
| Prompts | Decks of prompts from .txt files in `/prompts` on the card (the folder CrossDeck reads), or the app's own folder: dealt in order or shuffled, with sections; where you are in each deck is kept. |
| My Tables | Your own roll tables from .txt files in `/tables` on the card (the folder CrossDeck reads), or the app's own folder: ranges, equal odds and d66, a list of what needs a look in the files, and a log. In CrossDeck this is part of the Oracle; the two together would not fit in 64 KB. The format is in [CrossDeck's README](../README.md#your-own-roll-tables). |
| Mythic | *Mythic Game Master Emulator Second Edition* by Tana Pigeon: the Fate Chart, scenes, random events, the 47 Meaning Tables, the Threads and Characters lists, and a log. In CrossDeck this is part of the Oracle; here it is its own app, for the same reason as My Tables. Unofficial, [CC BY-NC 4.0](../README.md#mythic-is-not-mit), and not to be sold. Its tables' words are in `mythic.dat` beside it. |
| Map Crawl | A dungeon or the wilds, drawn square by square as you explore, each square with its mark and a line. Saved. |

Every app runs in Dessen's default 64 KB, so on the boards without PSRAM (the
original X4 and the X3, both ESP32-C3) as well. On a board with buttons, Previous and Next move between the
controls, Confirm presses and Back leaves, as in Dice; from a screen
pushed on another (a log, the list of oracles, an open Prompts deck, a person in
Turns), Back goes back to it first.

Each app keeps CrossDeck's behaviour and its artwork, and follows Dessen's
screen standards (a bar, the content, one primary button). The art is
CrossDeck's own: `tools/gen_art.py` copies the bitmaps an app draws from
`src/apps_local/tabletop/TabletopArt.h`, and the glyphs of CrossDeck's faces
from `src/apps_local/ui/fonts/`, into `apps/<app>_art.h` (`make art`), and
`make test` fails if a copy falls behind.

Each app's logic is CrossDeck's own. Cards, Hit Points and Dice (in C) are
checked against it: Cards deals what CrossDeck's Cards deals from the same
seed, and Hit Points and Dice end 20,000 random operations in the same state.
The rest are in C++ and compile CrossDeck's code itself, unchanged:
`TabletopCore.cpp` (Tarot, Clocks), `TabletopOracle.cpp` and
`TabletopEngines.cpp` (Oracle), `MyTables.cpp` (My Tables), `Mythic.cpp` (Mythic), and `TurnsCore.cpp`, `PromptsCore.cpp` and
`MapCrawlCore.cpp` from `src/apps_local/story/`. They draw with one shared
`apps/ui.h`, which keeps Dessen's screen standards in one place; Prompts and My
Tables find their files with `apps/folder.h`.

The Oracle's tables hold about 53 KB of text, more than Dessen's 64 KB leaves
room for beside the code, so the text goes in a file of its own,
`oracle.dat`, beside the app on the card. `tools/gen_oracle_file.py` splits
CrossDeck's `OracleTables.h`: the dice ranges stay in the program, the text
goes to the file, and the app reads a row at a time. That brings the app to
about 50 KB of its 64. `tests/test_oracle_file.sh` builds CrossDeck's oracle both ways and
checks that 18,800 readings in every genre come out the same.

Mythic's Meaning Tables go the same way: `tools_local/gen_mythic.py --words`
writes their words to `mythic.dat`, and `tests/test_mythic_file.sh` checks every
one against CrossDeck's. The app takes about 39 KB of its 64.

Tarot's 78 drawings are a megabyte, so they go the same way:
`tools/gen_tarot_file.py` unpacks CrossDeck's `TabletopRws.h` into
`tarot.dat`, and the app reads the one card it draws.

Dessen apps link no C or C++ library; `apps/include/` stands in for the few
headers CrossDeck's code includes, and `apps/libc/dsn_libc.c` for the handful
of functions behind them (`snprintf` for the formats it uses, `strtol`, `strtoul`,
`strchr` and a few more), held to the host's C library by
`tests/test_libc.cpp`.

## Putting them on a device

Which CrossPoint: Dessen is merged into CrossPoint's `develop` branch
([pull request 4559](https://github.com/crosspoint-reader/crosspoint-reader/pull/4559),
2026-12-25), but **it is not in a CrossPoint release yet**. The latest,
2.1.0, does not have it. Until the next one it takes a build of `develop` from
that date or later. No special build flag is needed. CrossDeck's own firmware
does not run these apps; it has the same tools built in.

1. Download `crossdeck-<version>-dessen-plugins.zip` from CrossDeck's
   [releases](https://github.com/dreamwa11/crossdeck/releases) and unzip it.
2. Copy the folders in its `plugins` folder into `/plugins/` on the SD card
   (make that folder if there is none).
3. On the reader, turn on **Settings → Connectivity → Plugins**. It is off
   until you do.
4. **Home → Plugins**, and pick an app.

To update, copy the files inside each app's folder over the old ones. Don't
replace the folders: each app keeps its saves in its own, and on a Mac
"Replace" deletes them. Keep `oracle.dat` in the Oracle's folder, `tarot.dat` in
Tarot's and `mythic.dat` in Mythic's. The zip's `INSTALL.txt` says all this too.

The newest build, between releases, is the `dessen-plugins` artifact of the
latest run of the **Dessen apps** workflow.

## Building and testing

Needs a Dessen checkout with a FreeInk SDK checkout beside it, and an RV32 GCC
(Ubuntu: `apt install gcc-riscv64-unknown-elf`).

```sh
make test     # unit tests, then every screen driven in Dessen's desktop runner
make shots    # pictures of every screen at 480x800, 800x480 and 1448x1072, in build/shots/
make sd       # build/sd/, ready for the card
make zip      # the same as one zip, the one on the releases page
```

`DESSEN=` and `FREEINK_SDK=` point at the checkouts (default `../../dessen`
and the SDK beside it). CI pins both to the commits these apps were tested
against (`.github/workflows/dessen.yml`), the pair CrossPoint's `develop` uses:
Dessen's call list is pre-release.

Every screen has also been driven in a simulator build of CrossPoint's
`develop` (82bb8a3), as an X4 with buttons and as an X4 Pro. Its fonts are wider
than the desktop runner's, so look there too after a change to a layout.
**Nothing here has run on a real device yet.**

## Layout

- `apps/<app>.c` the app; `apps/<app>_core.h` its logic, plain C with no Dessen
  calls; `apps/<app>_art.h` its art, generated; `apps/<app>.json` its manifest.
- `apps/<app>.cpp` the C++ apps (Tarot, Oracle, Clocks, Turns, Prompts, My
  Tables, Mythic, Map Crawl), drawing with `apps/ui.h`, with `apps/include/` and `apps/libc/`
  (above); `apps/oracle_text.h` reads the Oracle's tables from `oracle.dat`.
- `tools/gen_oracle_file.py` and `tools/gen_tarot_file.py` make the two data
  files from CrossDeck's headers, at build time.
- `sd/` the text files that go in the zip; `tools/make_zip.py` packs it.
- `tests/test_<app>.cpp` unit tests for the logic, `tests/drive.sh` the runner
  drive, `tests/shots.sh` the pictures.
