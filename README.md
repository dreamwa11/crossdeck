<h1 align="center">
  <img src="web/icon-crossplay-180.png" width="72" alt=""><br>
  CrossDeck
</h1>

<p align="center">
  <strong>A pocket table for playing alone.</strong><br>
  Cards, dice, an oracle and a handful of solo games, on an e-ink screen that waits for you.
</p>

<p align="center">
  <a href="https://dreamwa11.github.io/crossdeck/">Play the games on your phone</a> &middot;
  <a href="#whats-on-it">What's on it</a> &middot;
  <a href="#install-it">Install it</a> &middot;
  <a href="https://github.com/dreamwa11/crossdeck/releases">Releases</a>
</p>

![CrossDeck on the M5Stack PaperMono: Home, Tabletop, the oracle, clocks and tracks, hit points and Map Crawl](docs/images/crossdeck/screens.png)

![The CrossDeck interface: Home as a hand of books, Home as lead and row, Games & Apps, the Tabletop tab, and Settings in tabs](docs/images/crossdeck/interface.png)

CrossDeck is firmware for the **M5Stack PaperMono**, the **Xteink X4 Pro** and
the **Seeed reTerminal Sticky** (untested on real hardware),
small e-ink devices with a 480 × 800 touch screen. It is a fork of
[CrossPlay](https://github.com/ma-r-s/crossplay), which is itself built on the
[CrossPoint](https://crosspointreader.com/) e-reader, and it keeps both: the
reader, the library and the file transfer all still work.

## The idea

Solo tabletop roleplaying needs very little: a deck of cards, some dice, a
few tables to ask "what happens next?", and somewhere to keep track of how
things stand. It also needs time to think, and an e-ink screen is good at that:
it holds a page without glowing at you and does not interrupt.

CrossDeck collects those tools in one device, together with solo card games
that work as quick standalone sessions or as the moving parts of a bigger
story. The aim is that you can sit down with a notebook and this, and have
everything a solo session needs:

- **randomness you can hold**: a real-feeling deck of cards, tarot, any dice;
- **an oracle** that answers yes/no questions with odds and rolls on tables
  for people, places, twists and danger, in a fantasy, sci-fi or mystery mood;
- **trackers** for what a story keeps count of: hit points, clocks that fill
  towards trouble, progress tracks towards a goal;
- **solo games** short enough for a coffee and deep enough to come back to.

Everything works offline. Nothing needs an account.

## What's on it

### Tabletop: the solo RPG toolkit

| | |
| --- | --- |
| **Cards** | A 52-card deck, with or without jokers. Draw, look back at what came up, reshuffle. |
| **Tarot** | All 78 cards with Pamela Colman Smith's 1909 drawings, upright or reversed, one card or a three-card spread. |
| **Dice** | Any mix of d4, d6, d8, d10, d12, d20 and d100, and under MORE a d66, Fate dice (dF) and any other size from d2 to d1000, rolled together, with the last rolls under them and a log of the last fifty: each total, its dice and what every die came up. The TOTAL switch turns the adding-up off and shows each kind of die by itself, for games that set one kind against another. |
| **Oracle** | Ask a yes/no question at one of five odds, or roll for a spark, a detail, a twist, a person, a place, a clue, danger, chance or a fight. Each result is a readable sentence, and the last 50 are kept in a log. Fantasy and sci-fi draw on the Ironsworn, Delve and Starforged tables (CC BY 4.0); mystery uses tables written for CrossDeck. |
| **Solo engines** | The chip in the Oracle's corner opens a list of oracles: pick the one to use, and turn off the ones you don't want to see. Three of them are complete GM engines. The **One Page Solo Engine** (CC BY-SA 4.0): yes/no on d6, *how much*, scenes and altered scenes, pacing and failure moves, random events, action/detail/topic focus drawn from a deck of cards, and generators for hooks, NPCs, dungeons, hexes and anything else. **Recluse** (CC BY 4.0): a white die against a black die, where equal dice mean the question itself was wrong. The third is Mythic, in the next row. |
| **Mythic GME 2e** | *Mythic Game Master Emulator Second Edition* by Tana Pigeon, as one more oracle: the Fate Chart at all nine odds, each showing its chance at the current Chaos Factor; scenes that go as expected, altered or interrupted; random events with their focus; all 47 Meaning Tables; and the Threads and Characters lists that events draw on. Unofficial, and [under its own license](#mythic-is-not-mit). |
| **My tables** | Roll tables of your own, as one more oracle: plain .txt files in `/tables` on the card, or imported on the web. See [Your own roll tables](#your-own-roll-tables). |
| **Hit points** | One counter, or two or three for you and your foes, each with its own name (tap it to rename) and its own reset: big −1 and +1, −5 and +5, a starting value and the latest changes. |
| **Clocks and tracks** | Up to four at once. Clocks of 4, 6 or 8 slices for the things that will happen if you are not quick; plain tracks that move a box at a time; and Ironsworn-style progress tracks with ranks and a progress roll for vows, journeys and fights. A track is 1 to 10 boxes of 4 ticks, says what a mark adds, and has keys for a single tick; EDIT sets its length. The progress roll is for tracks of 10 boxes with at least one full. |
| **Prompts** | Decks of prompts from plain .txt files in `/prompts` on the card: one prompt a line, `##` for a section, `#` for a note. Dealt in order or shuffled, and your place in every deck is kept. An example deck explains the format, and [examples/prompts](examples/prompts) has a ready-made oracle deck to copy or adapt. |
| **Turns** | An initiative order: highest first, ties in the order added. A card says whose turn it is and who comes next; Next turn passes it on and counts the rounds. Tap a name to set their initiative or roll a d20 for it, rename them, or put them out of the fight. |
| **Map Crawl** | A dungeon or a stretch of wilds drawn as you explore: tap a dark square next to you to see what is there, a room or a terrain with a line about it. Walls and peaks block the way. |

Each tool is an app of its own in the **Tabletop** folder, so any of them, or the
whole folder, can be a Home shortcut.

![The storytelling tools: Prompts, Turns, Map Crawl and named hit points](docs/images/crossdeck/story.png)

#### Your own roll tables

Put plain .txt files in a folder called `tables` on the card, open the Oracle,
tap the chip in its corner and choose **My tables**. On the web version, use
IMPORT on the same screen. One file can hold as many tables as you like:

```text
# A line starting with # is a note, and never shows.

## Weather
01-40 Clear and still
41-80 A thin, steady rain
81-95 Fog. You hear the river before you see it.
96-00 Roll twice, and both are true

## Who is on the road?
A tinker with a squeaking cart
Two sisters who are not speaking
A soldier walking home without boots
```

<<<<<<< ours
- `##` starts a table and names it. Lines before the first one make a table
  named after the file.
- **With numbers in front**, a line covers that number or range, and the die is
  the highest number in the table. `6 Rain`, `6. Rain` and `01-05 Rain` all
  work, and 00 is 100.
- **Without numbers**, every line is as likely as the next.
- A table numbered 11 to 66 in sixes (11-16, 21-26 and so on) is a **d66**: two
  six-sided dice, read one after the other.
- When the words themselves start with a number, put `- ` in front:
  `- 3 wolves`.

Every roll is on its own, so a result can come up again. It shows the number
rolled as well as the result, and goes in the Oracle's log with the rest. If a
file has gaps, overlaps or a line it can't use, the Oracle lists what and where,
and everything else still rolls. [examples/tables](examples/tables) has a file to
start from; the same one is written to an empty `/tables` folder.

There is room for 120 tables in 32 files, 64 KB each. Save them as UTF-8 text.
The device's own fonts have Latin and Cyrillic letters but no Greek.

### Solo games

| | |
| --- | --- |
| **Scoundrel** | The solo dungeon crawl from a deck of cards, by Zach Gage and Kurt Bieg. Fight, equip, drink or flee. |
| **Lobo** | James Ernest's solo game against the Wolf. Clear his hand; every move has a price. |
| **Severance** | *Severance: The Card Game*, a solo game designed for this project (u/DREAMWALL). Refine round against square to reunite every innie with their outie. |
| **Joker Jailbreak** | Roofkat's card game: match black cards against red cards of the same total and break the joker out. |
| **Pyramid** | The classic patience: pair cards that add up to 13 until the pyramid is gone. |
| **Solitaire** | Klondike, turned sideways. |

### For two

| | |
| --- | --- |
| **Pair Pressure** | A dice game made up for this project by Dreamwall. Six dice, first to 30, on one device you pass across the table. In Classic you keep, reroll and score your best hand; in Pass Roll you can also lock a hand and pass it on, and the other player gets one reroll to beat it. The computer can play too. |

CrossPlay's other games stay on too (Hearts, D&Diagrams, Jaipur, Sea Salt,
Murdle, Yahtzee, Knucklebones and Underhand), along with its apps: Instapaper,
Wikipedia, Notes, a calculator and wallpapers. The games and apps you don't
want can be hidden from the lists on the device. Instapaper and Wikipedia go
through servers CrossPlay runs, so they work only while those stay up;
CrossDeck runs no servers of its own and sends no usage or crash reports.

### Made for one hand and a quick look

- **The CrossDeck interface** (the default UI theme): Home shows your open
  books, either fanned like a **hand of books** with the current one in front
  or as a **lead and row** (the current book large, the others in a row), your
  four shortcuts dealt as cards, and three buttons: Library, Games & Apps and
  Settings. **Games & Apps** lays every game, app and tool out as a card with
  its icon, twelve to a page, under Games, Apps, Tabletop and Tools tabs; the
  Tabletop tab's cards also say what each tool holds now (the last roll, the
  hit points, the round). **Settings** puts
  its sections in tabs. Pick the Home layout, and three buttons or a bar of
  suit tabs (Read, Play, Tools, Settings), in Settings > Display.
- **Home themes**: besides CrossPlay's Lyra and Cover Grid (which wears
  CrossDeck's bottom bar), two of CrossDeck's own in Settings > Display >
  UI Theme, after [CrossInk](https://github.com/uxjulia/CrossInk)'s: **Dashboard** (the cover beside the book's progress, reading time and
  sessions, with your streak and week under it) and **Carousel** (your last
  three books side by side). Classic, RoundedRaff and Minimal are no longer
  offered: their Home menus did not fit above the shortcut row. The numbers come from Reading Stats.
- **Home shortcuts**: four games, apps, whole folders (Games, Apps,
  Tabletop), books or folders of books sit under the Home menu, one tap away.
  Pick them in Settings > Display > Home Shortcuts, or hold a book or folder in
  the file browser and choose Add to Home (the Tabletop folder comes first out
  of the box), and choose whether spare spots stay empty or fill with recent
  ones; or switch the whole row to the ones you opened most recently.
- **Everything saves**: leave any game or tool mid-way and it is there when
  you come back, even after the device sleeps.
- **Black and white by design**: hearts and diamonds are drawn as outlines,
  so red and black read at a glance on a 1-bit screen.

## On your phone

The card games and Tabletop also exist as web pages, dealt as cards like the
device's own shelf, at **[dreamwa11.github.io/crossdeck](https://dreamwa11.github.io/crossdeck/)**.
Open one, add it to your home screen, and it plays offline from then on.

The whole firmware also runs in a computer's browser at
[/crossdeck/emulator/](https://dreamwa11.github.io/crossdeck/emulator/)
(Chrome or Edge; it does not start on iPhones, whose browser cannot run it from
GitHub Pages).

## Install it

CrossDeck is for the **M5Stack PaperMono and PaperMono-Lite**, the
**Xteink X4 Pro** and, untested on real hardware, the **Seeed reTerminal
Sticky**. Each push builds all three firmwares on GitHub Actions (the images are attached to each run), and
tagged versions are published as
[releases](https://github.com/dreamwa11/crossdeck/releases):

| File | Use |
| --- | --- |
| `crossdeck-<version>-papermono-full.bin` | First install over USB, written at offset `0x0` |
| `firmware-papermono.bin` | Updating from the SD card or over Wi-Fi |
| `crossdeck-<version>-x4pro-full.bin` | X4 Pro: first install over USB, at offset `0x0` |
| `firmware-x4pro.bin` | X4 Pro: updating from the SD card or over Wi-Fi |
| `crossdeck-<version>-sticky-full.bin` | reTerminal Sticky (untested): first install over USB, at offset `0x0` |
| `firmware-sticky.bin` | reTerminal Sticky (untested): updating from the SD card or over Wi-Fi |

The Sticky's files start with v1.24.1. Each device only accepts
its own update file, so an X4 Pro will refuse the
PaperMono's, for example.

### First install, over USB

1. Download the `-full.bin` for your device from the
   [latest release](https://github.com/dreamwa11/crossdeck/releases/latest).
2. Connect the device to a computer with a USB-C cable that carries data, and
   wake it. A PaperMono needs download mode: hold the power button for about
   two seconds until the red LED flashes, then release it.
3. Flash it, in the browser or with esptool.

   **Browser:** open the flash tools on
   [crosspointreader.com](https://crosspointreader.com), pick the device and
   choose the custom .bin option with the file from step 1. Use Chrome or
   Edge, which can talk to USB devices.

   **esptool:** install [esptool](https://github.com/espressif/esptool) with
   `pip install esptool` (the same on Windows, macOS and Linux), then run the
   line for your device:

   ```bash
   # X4 Pro
   esptool.py --chip esp32s3 --baud 921600 write_flash 0x0 crossdeck-<version>-x4pro-full.bin
   # PaperMono / PaperMono-Lite
   esptool.py --chip esp32s3 --baud 921600 write_flash 0x0 crossdeck-<version>-papermono-full.bin
   # reTerminal Sticky (untested)
   esptool.py --chip esp32s3 --baud 460800 write_flash 0x0 crossdeck-<version>-sticky-full.bin
   ```

The device restarts into CrossDeck when it finishes. If a Sticky does not, see
[docs/install.md](docs/install.md#reterminal-sticky).

### Updating

- **Over Wi-Fi:** **Settings → System → Check for Updates** reads this repository's
  releases and installs your device's file.
- **From the SD card:** copy your device's `firmware-….bin` to the card, then
  pick it under **Settings → System → SD Card Firmware
  Update**.

An X4 Pro bought from a third-party store such as AliExpress may have USB
flashing locked. CrossDeck is too large to install on one of those for now:
[docs/install.md](docs/install.md) explains why,
and [docs/papermono.md](docs/papermono.md) has more on the PaperMono.

Flashing replaces the firmware, not the SD card: books, reading positions and
settings stay where they are.

> CrossDeck has so far only been run in the simulator. If you have a PaperMono,
> an X4 Pro or a Sticky and try it, please [say how it went](https://github.com/dreamwa11/crossdeck/issues),
> whatever happened.
=======
![CrossPlay on the Xteink X4 Pro](site/assets/shots/og.png)

The **Xteink X4 Pro**, **Seeed reTerminal Sticky**, and **M5Stack PaperMono / Lite** are e-ink
devices with an 800x480 panel, capacitive touch and two physical buttons
(three on the Sticky; the design uses the two shared buttons), and
[CrossPoint](https://crosspointreader.com/) already makes them good at reading.
CrossPlay is firmware that keeps all of that and adds the other things a screen
that holds still is good at: **26 games and 14 apps**,
spaced-repetition flashcards, comics, a read-later queue, and two devices that
play together with nothing to set up.

## Try it without a device

[**crossplay.ma-r-s.com**](https://crossplay.ma-r-s.com) runs the real firmware
in the browser: the same `src/` and `lib/` the device build compiles, put
through `em++` instead of `g++`, against an SD card of its own. Click the screen
in the hero, or ask for two devices and watch them find each other.

It is the real thing rather than a video, with three things faked, all listed
in [site/README.md](site/README.md): the network answers from a snapshot,
Study's headword font is a smaller cut standing in for the large one, and sleep
is off. The snapshot is also what put Connections in the browser at all: the
build answers its archive fetch from a 40-puzzle slice of the real thing, so
the import lands a real pack instead of failing on an unreachable host.

## What is on it

### Games

|                  |                                                                              |
| ---------------- | ---------------------------------------------------------------------------- |
| **Chess**        | A full engine on the device, or a board between two of them.                 |
| **Battleship**   | Lay out a fleet, then hunt someone else's.                                   |
| **Connections**  | The daily word grid, with an archive of past boards.                         |
| **Solitaire**    | Klondike, turned sideways because that is the shape of a tableau.            |
| **Hearts**       | Duck the tricks. Every heart costs one and the queen of spades costs 13.     |
| **D&Diagrams**   | A nonogram whose clues are a dungeon. 64 of them.                            |
| **Insider**      | A party game for a table and one device.                                     |
| **Jaipur**       | The two-player trading game, solo or nearby.                                 |
| **Murdle**       | A logic grid built through the solver, so you never have to guess.           |
| **Checkers**     | English draughts, where taking is compulsory and the board says so.          |
| **Connect Four** | Drop a disc, get four in a line. Seven columns, one tap each.                |
| **Yahtzee**      | Thirteen boxes, three rolls a turn, and the Joker rules in full.             |
| **Knucklebones** | Cult of the Lamb's dice game. Matching dice multiply; yours destroy theirs.  |
| **Minesweeper**  | Tap to dig, hold to flag, tap a finished number to chord its neighbours.     |
| **Sudoku**       | Generated on the device and graded by the technique it needs, not the clues. |
| **Picross**     | Fill the grid from the clues and a picture appears. Wrong fills lock in.     |
| **Sea Salt**     | Sea Salt & Paper: collect duos, bet on STOP or LAST CHANCE.                  |
| **Toy Battle**   | Nine boards of bases and paths. Hold regions, take medals, solo or nearby.   |
| **Forehead**     | Screen against your forehead, the room shouts clues, sixty seconds.          |
| **Trivia**       | 50,000 questions off 42 years of Jeopardy. Read them out, or play alone.     |
| **Wavelength**   | A hidden point on a spectrum, one clue, and the whole table arguing.         |
| **Go**           | 9x9, 13x13 or 19x19, against the device or someone next to you. It counts.   |
| **Hex**          | Join your two edges before they join theirs. No captures, and no draws.      |
| **Underhand**    | The 2017 cult card game: bribe, sacrifice, dodge the police, summon a god.   |
| **Wordle**       | Six guesses for the day's word, with every past day in an archive.           |
| **Train Tracks** | Connect the two stations with a single continuous set of train tracks that matches every edge count. |

### Apps

|                 |                                                                          |
| --------------- | ------------------------------------------------------------------------ |
| **Study**       | Anki decks with the FSRS scheduler, offline.                             |
| **Hacker News** | The front page in a reading serif, articles kept on the card.            |
| **xkcd**        | The archive, packed for the card and drawn one to one.                   |
| **Instapaper**  | Your read-later queue, synced both ways: reading position and archiving. |
| **Wallpapers**  | Pick an image on the card as the sleep screen, one tap to set it.        |
| **Wikipedia**   | Fifty thousand articles on the card, read like a book, no internet.      |
| **Calculator**  | A calculator with keys the size of a thumb, and the sums you already did. |
| **Notes**       | Lists you tick with one hand, kept as plain text files on the card.      |
| **RSS**         | The sites you read, newest first, as text. Feeds are added from a phone. |
| **Weather**     | Today and the next six days for your city, read only when you open it.   |
| **Reading Stats** | Minutes read a day, this week's total, your streak, and the books you finished this year. |
| **Pomodoro** | A focus timer: 15, 25 or 60 minutes, or type your own. Counts down inside a ring that empties as time passes, and rings the buzzer where the device has one. |
| **Sign** | A sign for your desk or door: BUSY, MEETING, ON CALL, OPEN TO TALK, AWAY, a BACK AT time, or your own words, full screen, turnable to landscape, and stamped with when you put it up. It stays on the screen while the device sleeps when the sleep screen is Quick Resume. |
| **Sketchpad** | A freehand drawing pad with three pen and eraser sizes, undo and redo, and a thumbnail gallery of 1-bit BMP sketches kept in `/sketches/` on the card. |

Don't want all of them? Tap GAMES or APPS at the top of the list on your device and
untick what you don't play.

And the reader is still CrossPoint's reader: the EPUB engine, sync and the file
browser are theirs and stay theirs.

### Two devices, nothing to type

Eleven of the games play over **PLAY NEARBY**: Chess, Checkers, Connect Four,
Yahtzee, Knucklebones, Battleship, Jaipur, Sea Salt, Toy Battle, Go and Hex. Put
two devices next to each other and they find one another. No pairing screen, no
room code, no account, no router, no internet.

### Why it is shaped like this

The decisions are written down rather than remembered. Each of these is the
short version of one of them:

- [docs/identity.md](docs/identity.md) -- why a screen that holds still is the
  point rather than a limitation. The rest is downstream of it.
- [docs/design-language.md](docs/design-language.md) -- what that means on a
  1-bit panel, and the ink budget that governs it.
- [docs/buttons.md](docs/buttons.md) -- how the two physical buttons are used,
  and why there are only two.
- [docs/games-at-scale.md](docs/games-at-scale.md) -- how a game gets built, and
  the critic agents that tear it apart before it ships.
- [docs/apps/](docs/apps/) -- per-game rules, state machines and the decisions
  behind each one.

## Install it

> **The X4 Pro is not the X4.** CrossPlay is for the Xteink **X4 Pro** and the
> Seeed reTerminal Sticky and M5Stack PaperMono / Lite, all ESP32-S3. The plain **X4** and the **X3** are
> ESP32-C3, and writing an S3 image to one of those used to brick it. Install
> [CrossPoint](https://crosspointreader.com/) on those instead: it is excellent,
> and it is what this is built on.
>
> **You do not have to work out which you have.** The browser installer below
> reads the chip off the device before it writes anything, and stops with
> "Nothing was written" if it is a C3. Between the supported S3 devices every image
> carries its board name and both updaters refuse an image built for the other
> board.

Open [**crossplay.ma-r-s.com/#get**](https://crossplay.ma-r-s.com/#get) in
Chrome or Edge on a computer, plug the device in, wake it, and press **Install**.
The page downloads the current release and writes it over USB itself; there is
nothing to install first and no command to type. Safari and Firefox have no Web
Serial, and no phone or tablet does either, so the button says so rather than
failing when pressed.

You do not need to have installed CrossPoint first. Flashing replaces the
firmware, not the SD card: your library, your reading positions and your fonts
are left alone, and installing stock CrossPoint over the top puts the device
back where it was.

[**docs/install.md**](docs/install.md) covers the rest: installing by hand with
esptool, updating a device you already flashed, a **USB-locked X4 Pro** (the
Xteink Unlocker to CrossPoint, then our `firmware.bin` from the SD card), and
Developer Mode, which reflashes over Wi-Fi with no cable. If a flash goes wrong,
[docs/fix-bricked-xteink.md](docs/fix-bricked-xteink.md) is the way back.

Once it is running, [USER_GUIDE.md](USER_GUIDE.md) is the guide to the device
itself: the controls, the reader, the web server and what to do when something
goes wrong. It is upstream's guide with this fork's hardware folded in, so it
covers several boards at once: where it names Left or Right, that is the older
X4, which had a front button row the X4 Pro dropped. Back here is a swipe and
Confirm exists only on the Sticky, which
[docs/buttons.md](docs/buttons.md) explains.

### BOOX Picco (experimental)

The **BOOX Picco** (BOOX Tiles) is an ESP32-S3 with the same 800x480 panel
class, but it keeps its maker's partition table: one app slot at `0xE0000`
beside a `safeboot` recovery partition. CrossPlay writes that one slot and
nothing else, as CrossPoint does, so each release carries `firmware-picco.bin`
for it and no `-full.bin`. Write it with
[CrossPoint's web flasher](https://crosspointreader.com/) (BOOX Picco, then
Custom .bin), which writes only the app slot, or with esptool once the Picco is
in its ROM bootloader (device off, hold Power and Volume Up together while
connecting USB, for about ten seconds):

    esptool.py --chip esp32s3 --baud 921600 write_flash 0xE0000 firmware-picco.bin

Back up the whole flash first, once, and keep the file:
`esptool.py --chip esp32s3 read_flash 0 0x1000000 picco-stock.bin`. From a
source checkout, `pio run -e gh_release_picco -t upload` makes the same write
and refuses to run if any other offset, an erase or a filesystem would be
written. With one slot the Picco cannot update itself: Check for updates and
the SD-card update are not offered on it, Developer Mode's Wi-Fi flash and
`scripts_local/usb-flash.sh` refuse it, the site's Install button reads its
partition table and stops, and every update is that same write.

Nobody working on CrossPlay owns one. An earlier build ran on one contributor's
Picco for two weeks; this one has not been on a Picco at all. Its side keys
page like the X4 Pro's, Back is the same left-edge swipe, Home is an up-swipe
from the bottom edge (it has no Home key, like the Sticky), and
**Settings > Controls > Slide Switch** binds the slide switch to the
frontlight, night mode or the reader's touch controls.
[docs/picco.md](docs/picco.md) has what is and is not known, and
`CROSSPOINT_SIM_ENV=simulator_picco ./scripts_local/sim-shot.sh` runs the
desktop simulator's Picco profile.

### EEGO Reader A4 and A4 Lite (experimental)

The **EEGO Reader A4** and **A4 Lite** are ESP32-S3 readers with a 552x768
panel, the one CrossPlay board that is not 480x800, so the games lay out at
their own size there. Each release carries `crossplay-<version>-eego_a4-full.bin`
for a first install at `0x0` and `firmware-eego_a4.bin` for updates; the site's
Install button offers it, marked experimental. **Back up the reader's own
firmware first**, because nobody here can give you a copy:

    esptool.py --chip esp32s3 --baud 921600 read_flash 0x0 0x1000000 eego-a4-stock.bin

Nobody working on CrossPlay owns one, so no CrossPlay image has run on a real
unit yet. [docs/eego.md](docs/eego.md) has what is known and what a first owner
should check, and `CROSSPOINT_SIM_ENV=simulator_eego_a4 ./scripts_local/sim-shot.sh`
runs the desktop simulator's EEGO profile.

Every release is flashed to a real X4 Pro and a real Sticky before it ships.
That is still a small field record, so if you install it, please
[say what happened](https://github.com/ma-r-s/crossplay/issues), either way.

## What it does over the network

Most of the shelf never touches the network. Of the parts that do:

- **Reading positions sync to CrossPoint's own server by default.** That is
  upstream's infrastructure rather than this fork's, inherited so that flashing
  CrossPlay over CrossPoint does not orphan an existing sync. The address is a
  setting and can be pointed at any KOSync server.
- **Connections, Wordle, xkcd, Hacker News, Trivia and Instapaper**
  fetch what you ask them for, when you ask. Connections downloads the
  published puzzle archive in one go when you press the button for it, from a
  GitHub mirror rather than from the New York Times, and CrossPlay ships none
  of the puzzles. Wordle does the same from another mirror, and asks the New
  York Times itself only for the day or two that mirror has not caught up with,
  never for a day after today; Trivia's question pack and xkcd's comics are downloaded once onto
  the card.
- **Opening a Hacker News article sends its URL to a third party.** The story
  list comes from the public [Algolia API](https://hn.algolia.com/api), and
  opening an article proxies it through [r.jina.ai](https://r.jina.ai) to get
  readable text back, so that service learns what you read. It is a choice, not
  an accident, which is why it is written here.
- **Developer Mode is off** until you turn it on. While it is on the device
  will not deep-sleep, and the panel says so.
>>>>>>> theirs

## Build it

```bash
git submodule update --init --recursive   # the FreeInk SDK; nothing builds without it
pio run -e papermono                      # the firmware
pio run -e simulator_x4_pro               # the desktop simulator (SDL2)
```

Games and tools live in `src/apps_local/`, one folder each, and are listed on
the device's shelf in `src/apps_local/Shelf.cpp`. The classic solitaires share
a kit in `src/apps_local/patience/`. The web versions are in `web/`, published
by `.github/workflows/pages.yml`; the browser build of the firmware is made by
`.github/workflows/emulator.yml`.

How CrossDeck is built, tested and released is in
[docs/crossdeck.md](docs/crossdeck.md), and setting up to work on it in
[docs/contributing/](docs/contributing/README.md). CrossPlay's guides still
apply to how an app is put together: [docs/building-apps.md](docs/building-apps.md),
[docs/shelf.md](docs/shelf.md) and [LOCAL_SCOPE.md](LOCAL_SCOPE.md).

## Where things come from

CrossDeck stands on [CrossPlay](https://github.com/ma-r-s/crossplay) and on [CrossPoint](https://github.com/crosspoint-reader/crosspoint-reader),
both MIT, and keeps their licence. CrossPlay's own README is kept at
[docs/crossplay-readme-upstream.md](docs/crossplay-readme-upstream.md).

- The One Page Solo Engine is by Karl Hendricks (Inflatable Studios), CC BY-SA
  4.0; its tables are adapted in `src/apps_local/tabletop/TabletopEngines.cpp`,
  shared under the same licence. Recluse is by Graven Utterance, CC BY 4.0.
- Mythic Game Master Emulator Second Edition is by Tana Pigeon, Word Mill Games
  ([www.wordmillgames.com](https://www.wordmillgames.com)), CC BY-NC 4.0. See
  [below](#mythic-is-not-mit).
- The oracle's fantasy and sci-fi tables are adapted from *Ironsworn*,
  *Ironsworn: Delve* and *Ironsworn: Starforged* by Shawn Tomkin, CC BY 4.0, as
  is the progress-track move. Clocks are the idea from *Blades in the Dark* by
  John Harper.
- Tarot drawings are Pamela Colman Smith's (1909), public domain. Suit and
  game icons are from [game-icons.net](https://game-icons.net), CC BY 3.0, and
  [Lucide](https://lucide.dev), ISC.
- Scoundrel is by Zach Gage and Kurt Bieg (2011); Lobo by James Ernest, Crab
  Fragment Labs (2022); Joker Jailbreak by Ramon Huiskamp (roofkat). Their
  versions here are unofficial fan implementations.
- *Severance: The Card Game* is by u/DREAMWALL, CC BY-NC-SA 4.0. It is an
  unofficial fan game, not affiliated with Apple TV+ or the makers of
  *Severance*.
- Pair Pressure is by Dreamwall (2026).
- Pyramid and Klondike are traditional, public domain.

### Mythic is not MIT

The text and numbers of *Mythic Game Master Emulator Second Edition* by Tana
Pigeon, Word Mill Games ([www.wordmillgames.com](https://www.wordmillgames.com)),
are used under [CC BY-NC 4.0](https://creativecommons.org/licenses/by-nc/4.0/).
They are in folders of their own, `src/apps_local/tabletop/mythic/` and
`web/tabletop/mythic/`, each with its license note.

**Those folders are not covered by this repository's MIT license, and may not be
sold.** The firmware files on the releases page contain them, so those may not be
sold either, or put on a device for sale. To build something you can sell, take
Mythic out first.

CrossDeck is unofficial, and is not made or endorsed by Word Mill Games. None of
the book's art, layout or design is used. If you like it, get the book: it
explains how to play with all of this, and has a good deal more in it.

Game names belong to their owners and are used to say what each game is.
Every third-party notice is in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
