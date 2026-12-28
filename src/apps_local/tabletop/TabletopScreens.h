#pragma once

// Tabletop on screen: freestanding builders over the plain Table model.
//
// Seven screens. The menu is four doors. Cards and Tarot share a shape: one
// big card in the middle (or three for a tarot spread), the earlier draws in a
// strip under it, then back, shuffle and draw. Dice is a row of die kinds to
// add, the total, the tray of rolled dice (tap one to take it away), the
// earlier totals, then back, clear and roll. The oracle is the newest reading
// in a card (its genre a chip in the header), a row of odds to ask at, a grid of tables to roll on, the last two
// readings, then back, log and again; its log lists the readings newest first, in full, a page at a time.
// Hit points are one counter, two or three, each a band: its name and reset on
// top, -1, the number and +1 under them, then -5, its start and +5; the menu shows them in a band under the four doors.

#include "../ui/ToyboxScreen.h"
#include "DiceLog.h"
#include "MyTables.h"
#include "Mythic.h"
#include "TabletopCore.h"
#include "TabletopEngines.h"

namespace tabletopui {

namespace fui = freeink::ui;

enum : fui::ActionId {
  ActionOpen = 1,  // value = Screen
  ActionBack = 2,
  ActionDraw = 3,
  ActionShuffle = 4,
  ActionJokers = 5,
  ActionReversals = 6,
  ActionSpread = 7,     // value 0 one card, 1 three
  ActionAddDie = 8,     // value = Die
  ActionRemoveDie = 9,  // value = slot
  ActionRoll = 10,
  ActionClear = 11,
  ActionArcana = 12,   // the tarot deck: all, the majors, the minors, in turn
  ActionAsk = 13,      // value = Odds
  ActionConsult = 14,  // value = Kind
  ActionAgain = 15,    // the last kind again, at the same odds
  ActionLog = 16,
  ActionGenre = 17,    // choose the oracle
  ActionLogPage = 18,  // the log's next page, wrapping to the first
  ActionHp = 19,       // value = counter * 2000 + delta + 1000
  ActionHpStart = 20,  // value = counter: its starting value, in turn
  ActionHpTwo = 21,    // one counter or two
  ActionHpReset = 22,
  ActionTrackTick = 23,    // value = tracker * 2 + (1 more, 0 less)
  ActionTrackSize = 24,    // value = tracker
  ActionTrackName = 25,    // value = tracker
  ActionTrackRemove = 26,  // value = tracker
  ActionTrackRoll = 27,    // value = tracker
  ActionTrackAdd = 28,     // value 0 a clock, 1 a plain track, 2 an Ironsworn one
  ActionTrackEdit = 29,
  ActionHpResetOne = 30,  // value = counter
  ActionHpName = 31,      // value = counter: rename it
  ActionPickOracle = 32,  // value = mytables::Oracle: use it
  ActionShowOracle = 33,  // value = mytables::Oracle: show or hide it
  ActionRollTable = 34,   // value = the table in the library
  ActionTablePage = 35,   // value = the page
  ActionCheckFiles = 36,  // what needs a look in the table files
  ActionTotal = 37,       // the dice added up, or by kind
  ActionDiceLog = 55,
  ActionDiceMore = 57,
  ActionDieSize = 58,      // value = how much larger, or smaller
  ActionTrackAdjust = 56,  // value = tracker * 4 + (0 a box less, 1 more, 2 a tick less, 3 more)
  ActionTrackLength = 59,  // value = tracker * 2 + (1 longer, 0 shorter)
  // Mythic's, 38 to 54.
  ActionMythicAsk = 38,        // value = the odds
  ActionMythicChaos = 39,      // value 1 up, 0 down
  ActionMythicScene = 40,      // test the expected scene
  ActionMythicEvent = 41,      // a random event
  ActionMythicWords = 42,      // the Meaning Tables
  ActionMythicWordsPage = 43,  // value = the page
  ActionMythicTable = 44,      // value = the table: two words from it
  ActionMythicLists = 45,
  ActionMythicTab = 46,       // value = mythic::List
  ActionMythicLine = 47,      // value = the line: pick it, or fill it
  ActionMythicLinePage = 48,  // value = the page
  ActionMythicRename = 49,
  ActionMythicCopy = 50,  // the picked name once more on the list
  ActionMythicRemove = 51,
  ActionMythicRoll = 52,  // a name from the list shown
  ActionMythicAdd = 53,
  ActionMythicClear = 54,  // the list shown, on the second tap
};
constexpr int kHpCode = 2000;

enum class Screen : uint8_t {
  Menu = 0,
  Cards,
  Tarot,
  Dice,
  Oracle,
  OracleLog,
  HitPoints,
  Clocks,
  Oracles,
  CheckFiles,
  MythicWords,
  MythicLists,
  DiceLog,
  DiceMore
};

// The six Rubik cuts, smallest first; then what text with letters outside
// English goes to, as the cuts have none: small, medium and large.
enum class Face : uint8_t { Tile = 0, Button, Ui, Display, Large, Huge, WideTile, WideButton, WideUi };

struct FontBinder {
  virtual ~FontBinder() = default;
  virtual void bind(fui::FontId slot, Face face) = 0;
};
void useFonts(FontBinder* binder);

// What My tables shows. `library` and `log` are null when there was no room
// for them; the other oracles go on without.
struct Mine {
  const mytables::Options& options;
  const mytables::Library* library = nullptr;
  const mytables::Log* log = nullptr;
  const mythic::State* mythic = nullptr;
};

// Where Mythic's lists are open.
constexpr int kLinesAPage = 10;
struct ListsView {
  mythic::List which = mythic::List::Threads;
  int page = 0;
  int picked = -1;                          // a line, from 0
  mythic::Added said = mythic::Added::Yes;  // why the last name was not added
  bool clearing = false;                    // asked whether to clear the list
};

void buildMenu(toybox::Screen& screen, const tabletop::Table& table, const mytables::Options& options);
// What a tool's door says about it: a line, and for some a second one.
void status(const tabletop::Table& table, const mytables::Options& options, Screen tool, char* line, size_t lineSize,
            char* sub, size_t subSize);
void buildCards(toybox::Screen& screen, const tabletop::Table& table);
void buildTarot(toybox::Screen& screen, const tabletop::Table& table);
// The dice, and under them as many of the rolls before as there is room for.
void buildDice(toybox::Screen& screen, const tabletop::Table& table, const mytables::Options& options,
               const dicelog::Log& log);
// The dice that are not on the row: a tap adds one.
void buildDiceMore(toybox::Screen& screen, const tabletop::Table& table);
// Every roll kept, newest first; `page` wraps.
void buildDiceLog(toybox::Screen& screen, const dicelog::Log& log, bool totals, int page);
void buildOracle(toybox::Screen& screen, const tabletop::Table& table);
// The oracle on My tables: the last roll, then every table by its file, a tap
// away. A page below 0 is the one with the table rolled last. Returns the page
// shown.
int buildMyTables(toybox::Screen& screen, const Mine& mine, int page);
// Mythic GME 2e: the newest roll, the Chaos Factor, the Fate Chart's odds at it,
// and the way to its scenes, events, Meaning Tables and lists.
void buildMythic(toybox::Screen& screen, const mythic::State& state);
void buildMythicWords(toybox::Screen& screen, int page);
void buildMythicLists(toybox::Screen& screen, const mythic::State& state, const ListsView& view);
// Which oracle, and which of them show at all.
void buildOracles(toybox::Screen& screen, const tabletop::Table& table, const Mine& mine);
// What needs a look in the table files. `page` counts from 0 and wraps, here
// and in the log.
void buildCheckFiles(toybox::Screen& screen, const Mine& mine, int page);
// Every oracle's readings, My tables' and Mythic's rolls, newest first.
void buildOracleLog(toybox::Screen& screen, const tabletop::Table& table, const Mine& mine, int page);
void buildHitPoints(toybox::Screen& screen, const tabletop::Table& table);
// Up to four clocks and tracks, a band each. `editing` shows each one's name,
// size and remove in place of its moves.
void buildClocks(toybox::Screen& screen, const tabletop::Table& table, bool editing);

}  // namespace tabletopui
