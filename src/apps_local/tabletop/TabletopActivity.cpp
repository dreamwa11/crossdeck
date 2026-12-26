#include "TabletopActivity.h"

#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "../../activities/util/KeyboardEntryActivity.h"
#include "../Shelf.h"
#include "../ui/Toybox.h"
#include "../ui/ToyboxFonts.h"
#include "../ui/ToyboxSeed.h"
#include "../ui/ToyboxTheme.h"
#include "fontIds.h"

namespace mt = mytables;
namespace my = mythic;
namespace tt = tabletop;
namespace ui = tabletopui;

namespace {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
constexpr char kSavePath[] = "/.crosspoint/tabletop.sav";
// My tables keeps its own files, so tabletop.sav reads the same in versions
// from before it.
constexpr char kOptionsPath[] = "/.crosspoint/tabletop.cfg";
constexpr char kRollsPath[] = "/.crosspoint/mytables.sav";
constexpr char kDiceLogPath[] = "/.crosspoint/dicelog.sav";
constexpr char kMythicPath[] = "/.crosspoint/mythic.sav";
constexpr char kTablesDir[] = "/tables";
#endif
// Two decks of up to 78 cards at four bytes each, the dice, the settings and
// the oracle's log of fifty readings at up to 45 bytes each.
constexpr int kSaveBytes = 4096;

int faceId(const ui::Face face) {
  switch (face) {
    case ui::Face::Tile:
      return toybox::kTileFontId;
    case ui::Face::Button:
      return toybox::kButtonFontId;
    case ui::Face::Ui:
      return toybox::kUiFontId;
    case ui::Face::Display:
      return toybox::kDisplayFontId;
    case ui::Face::Large:
      return toybox::kLargeFontId;
    case ui::Face::WideTile:
      return SMALL_FONT_ID;
    case ui::Face::WideButton:
      return UI_12_FONT_ID;
    case ui::Face::WideUi:
      return NOTOSANS_18_FONT_ID;
    case ui::Face::Huge:
    default:
      return toybox::kHugeFontId;
  }
}

#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
bool endsWithTxt(const char* name) {
  const size_t n = std::strlen(name);
  return n > 4 && strcasecmp(name + n - 4, ".txt") == 0;
}

// A file in /tables, read a piece at a time.
int readPiece(void* ctx, const uint32_t at, char* out, const int size) {
  HalFile& file = *static_cast<HalFile*>(ctx);
  if (!file.seekSet(at)) return at >= file.size() ? 0 : -1;
  return file.read(out, static_cast<size_t>(size));
}

bool openTables(const char* name, HalFile& file) {
  const std::string path = std::string(kTablesDir) + "/" + name;
  return Storage.openFileForRead("TABLETOP", path.c_str(), file);
}
#endif

int below(void* ctx, const int n) { return static_cast<tt::Rng*>(ctx)->below(n); }

struct TargetFonts final : ui::FontBinder {
  freeink::ui::GfxRendererTarget& target;
  explicit TargetFonts(freeink::ui::GfxRendererTarget& t) : target(t) {}
  void bind(const freeink::ui::FontId slot, const ui::Face face) override { target.setFont(slot, faceId(face)); }
};
}  // namespace

std::unique_ptr<Activity> TabletopActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<TabletopActivity>(renderer, mappedInput);
}
std::unique_ptr<Activity> TabletopActivity::createCards(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<TabletopActivity>(renderer, mappedInput, ui::Screen::Cards);
}
std::unique_ptr<Activity> TabletopActivity::createTarot(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<TabletopActivity>(renderer, mappedInput, ui::Screen::Tarot);
}
std::unique_ptr<Activity> TabletopActivity::createDice(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<TabletopActivity>(renderer, mappedInput, ui::Screen::Dice);
}
std::unique_ptr<Activity> TabletopActivity::createOracle(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<TabletopActivity>(renderer, mappedInput, ui::Screen::Oracle);
}
std::unique_ptr<Activity> TabletopActivity::createHitPoints(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<TabletopActivity>(renderer, mappedInput, ui::Screen::HitPoints);
}
std::unique_ptr<Activity> TabletopActivity::createClocks(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<TabletopActivity>(renderer, mappedInput, ui::Screen::Clocks);
}

void TabletopActivity::onEnter() {
  Activity::onEnter();
  toybox::ensureFonts(renderer);
  load();
  screen = home;
  tablePage = -1;
  // The one in use may be hidden, or My tables may have had no room.
  if (!cards) options.mine = false;
  const auto now = mt::inUse(options, static_cast<int>(table.oracle.genre));
  useOracle(mt::visible(options, now));
  requestUpdate();
}

void TabletopActivity::onExit() {
  save();
  cards.reset();
  Activity::onExit();
}

bool TabletopActivity::loadSaved(tt::Table& out) {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  if (!Storage.exists(kSavePath)) return false;
  auto buffer = makeUniqueNoThrow<char[]>(kSaveBytes);
  if (!buffer) {
    LOG_ERR("TABLETOP", "OOM: %d bytes for the save", kSaveBytes);
    return false;
  }
  std::memset(buffer.get(), 0, kSaveBytes);
  if (Storage.readFileToBuffer(kSavePath, buffer.get(), kSaveBytes - 1) == 0) return false;
  return tt::parse(buffer.get(), out);
#else
  (void)out;
  return false;
#endif
}

void TabletopActivity::loadOptions(mt::Options& out) {
  out = mt::Options{};
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  if (!Storage.exists(kOptionsPath)) return;
  auto buffer = makeUniqueNoThrow<char[]>(mt::kOptionsBytes);
  if (!buffer) {
    LOG_ERR("TABLETOP", "OOM: %d bytes for the settings", mt::kOptionsBytes);
    return;
  }
  std::memset(buffer.get(), 0, mt::kOptionsBytes);
  if (Storage.readFileToBuffer(kOptionsPath, buffer.get(), mt::kOptionsBytes - 1) == 0) return;
  mt::parse(buffer.get(), out);
#endif
}

void TabletopActivity::saveOptions() {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  auto buffer = makeUniqueNoThrow<char[]>(mt::kOptionsBytes);
  if (!buffer || mt::serialize(options, buffer.get(), mt::kOptionsBytes) < 0) {
    LOG_ERR("TABLETOP", "Settings not saved");
    return;
  }
  Storage.writeFile(kOptionsPath, String(buffer.get()));
#endif
}

void TabletopActivity::saveRolls() {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  if (!cards) return;
  auto buffer = makeUniqueNoThrow<char[]>(mt::kLogBytes);
  if (!buffer || mt::serialize(cards->log, buffer.get(), mt::kLogBytes) < 0) {
    LOG_ERR("TABLETOP", "Rolls not saved");
    return;
  }
  Storage.writeFile(kRollsPath, String(buffer.get()));
#endif
}

void TabletopActivity::readTables() {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  if (!cards || cards->read) return;
  cards->read = true;
  if (!Storage.exists(kTablesDir)) Storage.mkdir(kTablesDir);
  std::vector<std::string> files;
  for (int attempt = 0; attempt < 2; ++attempt) {
    auto dir = Storage.open(kTablesDir);
    if (dir && dir.isDirectory()) {
      char name[128];
      files.reserve(16);
      // One more than fit, so the library can say that there are too many.
      for (auto entry = dir.openNextFile(); entry && files.size() <= mt::kMaxFiles; entry = dir.openNextFile()) {
        if (entry.isDirectory()) continue;
        entry.getName(name, sizeof(name));
        if (name[0] == '.' || !endsWithTxt(name)) continue;
        files.emplace_back(name);
      }
    }
    if (!files.empty() || attempt > 0) break;
    Storage.writeFile((std::string(kTablesDir) + "/" + mt::kExampleName).c_str(), String(mt::kExampleFile));
  }
  std::sort(files.begin(), files.end(),
            [](const std::string& a, const std::string& b) { return strcasecmp(a.c_str(), b.c_str()) < 0; });
  mt::clear(cards->library);
  for (const std::string& name : files) {
    HalFile file;
    mt::Source source;
    if (openTables(name.c_str(), file)) {
      source = {&file, readPiece};
    } else {
      source = {nullptr, [](void*, uint32_t, char*, int) { return -1; }};
    }
    cards->reader.scan(source, name.c_str(), cards->library);
  }
#endif
}

// Rolls on a table of the library and keeps the roll.
void TabletopActivity::rollOn(const int index) {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  if (!cards || index < 0 || index >= cards->library.tables) return;
  const mt::TableInfo& t = cards->library.table[index];
  const char* name = cards->library.file[t.file];
  HalFile file;
  auto roll = makeUniqueNoThrow<mt::Roll>();
  if (!roll || !openTables(name, file) ||
      !cards->reader.look({&file, readPiece}, t, mt::rollNumber(t, below, &table.rng), *roll)) {
    LOG_ERR("TABLETOP", "Could not roll on %s", name);
    return;
  }
  mt::add(cards->log, *roll);
  if (mythicState.len) {
    my::rollLogged(mythicState);
    saveMythic();
  }
  std::snprintf(options.file, sizeof(options.file), "%s", name);
  std::snprintf(options.table, sizeof(options.table), "%s", t.name);
  saveRolls();
  saveOptions();
#else
  (void)index;
#endif
}

void TabletopActivity::useOracle(const mt::Oracle which) {
  options.mine = which == mt::Oracle::Mine;
  options.mythic = which == mt::Oracle::Mythic;
  if (options.mine) {
    tablePage = -1;
    readTables();
  } else if (!options.mythic) {
    table.oracle.genre = static_cast<tt::Genre>(which);
  }
}

void TabletopActivity::load() {
  tt::start(table, toybox::seed());
  loadOptions(options);
  cards = makeUniqueNoThrow<Cards>();
  if (!cards) LOG_ERR("TABLETOP", "OOM: %d bytes for My tables", static_cast<int>(sizeof(Cards)));
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  if (cards && Storage.exists(kRollsPath)) {
    auto rolls = makeUniqueNoThrow<char[]>(mt::kLogBytes);
    if (rolls) {
      std::memset(rolls.get(), 0, mt::kLogBytes);
      if (Storage.readFileToBuffer(kRollsPath, rolls.get(), mt::kLogBytes - 1)) mt::parse(rolls.get(), cards->log);
    }
  }
  if (Storage.exists(kDiceLogPath)) {
    auto saved = makeUniqueNoThrow<char[]>(dicelog::kBytes);
    if (saved) {
      std::memset(saved.get(), 0, dicelog::kBytes);
      if (Storage.readFileToBuffer(kDiceLogPath, saved.get(), dicelog::kBytes - 1)) {
        dicelog::parse(saved.get(), diceLog);
      }
    }
  }
  if (Storage.exists(kMythicPath)) {
    auto saved = makeUniqueNoThrow<char[]>(my::kSaveBytes);
    if (saved) {
      std::memset(saved.get(), 0, my::kSaveBytes);
      if (Storage.readFileToBuffer(kMythicPath, saved.get(), my::kSaveBytes - 1)) my::parse(saved.get(), mythicState);
    }
  }
  if (!Storage.exists(kSavePath)) return;
  // On the heap: 4 KB is too much for the loop task's stack.
  auto buffer = makeUniqueNoThrow<char[]>(kSaveBytes);
  if (!buffer) {
    LOG_ERR("TABLETOP", "OOM: %d bytes for the save", kSaveBytes);
    return;
  }
  std::memset(buffer.get(), 0, kSaveBytes);
  if (Storage.readFileToBuffer(kSavePath, buffer.get(), kSaveBytes - 1) == 0) return;
  tt::Table saved;
  if (tt::parse(buffer.get(), saved)) {
    table = saved;
    // A fresh seed each visit, so a saved table does not replay the same luck.
    table.rng.seed(table.rng.s ^ toybox::seed());
  } else {
    LOG_ERR("TABLETOP", "Save file did not parse; starting fresh");
  }
#endif
}

void TabletopActivity::save() {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  auto buffer = makeUniqueNoThrow<char[]>(kSaveBytes);
  if (!buffer) {
    LOG_ERR("TABLETOP", "OOM: %d bytes for the save", kSaveBytes);
    return;
  }
  if (tt::serialize(table, buffer.get(), kSaveBytes) < 0) {
    LOG_ERR("TABLETOP", "Table did not fit %d bytes", kSaveBytes);
    return;
  }
  Storage.writeFile(kSavePath, String(buffer.get()));
#endif
}

// A log goes back to its oracle or dice; the screen it opened on leaves the app;
// anything else goes back to the menu.
void TabletopActivity::back() {
  save();
  if (screen == ui::Screen::OracleLog || screen == ui::Screen::Oracles || screen == ui::Screen::CheckFiles ||
      screen == ui::Screen::MythicWords || screen == ui::Screen::MythicLists) {
    goTo(ui::Screen::Oracle);
  } else if (screen == ui::Screen::DiceLog || screen == ui::Screen::DiceMore) {
    goTo(ui::Screen::Dice);
  } else if (screen == home) {
    shelf::leave(renderer, mappedInput);
  } else {
    goTo(ui::Screen::Menu);
  }
}

// The keyboard, for a counter's name; an empty name goes back to the default.
void TabletopActivity::renameCounter(const int which) {
  if (which < 0 || which >= tt::kCounters) return;
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, "NAME THIS COUNTER",
                                                           table.hp.name[which], tt::kHpNameBytes - 1);
  if (!keyboard) {
    LOG_ERR("TABLETOP", "OOM opening the keyboard");
    return;
  }
  startActivityForResult(std::move(keyboard), [this, which](const ActivityResult& result) {
    if (!result.isCancelled) {
      if (const auto* entered = std::get_if<KeyboardResult>(&result.data)) {
        tt::hpName(table.hp, which, entered->text.c_str());
        save();
      }
    }
    requestUpdate();
  });
}

void TabletopActivity::saveDiceLog() {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  auto buffer = makeUniqueNoThrow<char[]>(dicelog::kBytes);
  if (!buffer || dicelog::serialize(diceLog, buffer.get(), dicelog::kBytes) < 0) {
    LOG_ERR("TABLETOP", "Dice log not saved");
    return;
  }
  Storage.writeFile(kDiceLogPath, String(buffer.get()));
#endif
}

void TabletopActivity::saveMythic() {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  auto buffer = makeUniqueNoThrow<char[]>(my::kSaveBytes);
  if (!buffer || my::serialize(mythicState, buffer.get(), my::kSaveBytes) < 0) {
    LOG_ERR("TABLETOP", "Mythic not saved");
    return;
  }
  Storage.writeFile(kMythicPath, String(buffer.get()));
#endif
}

void TabletopActivity::nameLine(const bool fresh) {
  if (!fresh && (lists.picked < 0 || lists.picked >= my::kLines)) return;
  const bool threads = lists.which == my::List::Threads;
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(
      renderer, mappedInput, fresh ? (threads ? "NEW THREAD" : "NEW CHARACTER") : "RENAME",
      fresh ? "" : mythicState.list[static_cast<int>(lists.which)][lists.picked], my::kNameBytes - 1);
  if (!keyboard) {
    LOG_ERR("TABLETOP", "OOM opening the keyboard");
    return;
  }
  startActivityForResult(std::move(keyboard), [this, fresh](const ActivityResult& result) {
    if (!result.isCancelled) {
      if (const auto* entered = std::get_if<KeyboardResult>(&result.data)) {
        if (fresh) {
          int line = 0;
          while (line < my::kLines - 1 && mythicState.list[static_cast<int>(lists.which)][line][0]) ++line;
          lists.said = my::add(mythicState, lists.which, entered->text.c_str());
          if (lists.said == my::Added::Yes) lists.page = line / ui::kLinesAPage;
        } else {
          my::rename(mythicState, lists.which, lists.picked, entered->text.c_str());
        }
        saveMythic();
      }
    }
    requestUpdate();
  });
}

bool TabletopActivity::mythicAction(const int action, const int value) {
  const my::Dice dice{&table.rng, below};
  // Anything but the second tap takes back the question before clearing.
  const bool sure = lists.clearing;
  lists.clearing = false;
  lists.said = my::Added::Yes;
  bool rolled = true;
  switch (action) {
    case ui::ActionMythicAsk:
      my::ask(mythicState, dice, value);
      break;
    case ui::ActionMythicScene:
      my::scene(mythicState, dice);
      break;
    case ui::ActionMythicEvent:
      my::event(mythicState, dice);
      break;
    case ui::ActionMythicTable:
      my::words(mythicState, dice, value);
      break;
    case ui::ActionMythicRoll:
      if (!my::pickLine(mythicState, dice, lists.which)) return true;
      break;
    case ui::ActionAgain:
      my::again(mythicState, dice);
      break;
    case ui::ActionMythicChaos:
      my::stepChaos(mythicState, value == 1);
      break;
    case ui::ActionMythicWords:
      goTo(ui::Screen::MythicWords);
      return true;
    case ui::ActionMythicWordsPage:
      wordsPage = value;
      rolled = false;
      break;
    case ui::ActionMythicLists:
      lists.picked = -1;
      goTo(ui::Screen::MythicLists);
      return true;
    case ui::ActionMythicTab:
      lists.which = value == 1 ? my::List::Characters : my::List::Threads;
      lists.page = 0;
      lists.picked = -1;
      rolled = false;
      break;
    case ui::ActionMythicLinePage:
      lists.page = value;
      lists.picked = -1;
      rolled = false;
      break;
    case ui::ActionMythicLine:
      if (value < 0 || value >= my::kLines) return true;
      if (!mythicState.list[static_cast<int>(lists.which)][value][0]) {
        nameLine(true);
        return true;
      }
      lists.picked = lists.picked == value ? -1 : value;
      rolled = false;
      break;
    case ui::ActionMythicAdd:
      lists.picked = -1;
      nameLine(true);
      return true;
    case ui::ActionMythicRename:
      nameLine(false);
      return true;
    case ui::ActionMythicCopy:
      if (lists.picked < 0) return true;
      lists.said = my::add(mythicState, lists.which, mythicState.list[static_cast<int>(lists.which)][lists.picked]);
      break;
    case ui::ActionMythicRemove:
      my::remove(mythicState, lists.which, lists.picked);
      lists.picked = -1;
      break;
    case ui::ActionMythicClear:
      lists.picked = -1;
      if (sure) {
        my::clearList(mythicState, lists.which);
        lists.page = 0;
      } else {
        lists.clearing = true;
      }
      break;
    default:
      return false;
  }
  if (rolled) {
    saveMythic();
    // The dice moved on.
    save();
  }
  // What was rolled shows on the oracle.
  if (action == ui::ActionMythicTable || action == ui::ActionMythicRoll) screen = ui::Screen::Oracle;
  requestUpdate();
  return true;
}

void TabletopActivity::goTo(const ui::Screen next) {
  screen = next;
  requestUpdate();
}

void TabletopActivity::loop() {
  namespace fui = freeink::ui;

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    back();
    return;
  }

  int tapX = 0;
  int tapY = 0;
  if (!mappedInput.wasScreenTapped(tapX, tapY)) return;
  if (!interactionsReady) return;
  fui::InputSnapshot input;
  input.touchReleased = true;
  input.touchX = static_cast<int16_t>(tapX);
  input.touchY = static_cast<int16_t>(tapY);
  const fui::ActionEvent event = interactions.route(input);
  bool read = false;  // a built-in oracle answered
  const bool mythicAgain = event.action == ui::ActionAgain && options.mythic;
  if ((event.action >= ui::ActionMythicAsk || mythicAgain) && mythicAction(event.action, event.value)) return;
  switch (event.action) {
    case ui::ActionOpen:
      if ((event.value >= 1 && event.value <= 4) || event.value == static_cast<int>(ui::Screen::HitPoints) ||
          event.value == static_cast<int>(ui::Screen::Clocks)) {
        trackEditing = false;
        goTo(static_cast<ui::Screen>(event.value));
      }
      return;
    case ui::ActionBack:
      back();
      return;
    case ui::ActionAsk:
      // The odds row means each engine's own odds; the One Page Solo
      // Engine's fourth chip is HOW.
      if (table.oracle.genre == tt::Genre::OnePage) {
        if (event.value < 0 || event.value > tt::kOpseOdds) return;
        tt::consultOpse(table.oracle, table.rng, event.value == tt::kOpseOdds ? tt::Opse::How : tt::Opse::Ask,
                        event.value);
        read = true;
        break;
      }
      if (table.oracle.genre == tt::Genre::Recluse) {
        if (event.value < 0 || event.value >= tt::kRecluseOdds) return;
        tt::consultRecluse(table.oracle, table.rng, event.value);
        read = true;
        break;
      }
      if (event.value < 0 || event.value >= tt::kOddsKinds) return;
      table.oracle.odds = static_cast<tt::Odds>(event.value);
      tt::consult(table.oracle, table.rng, tt::Kind::Ask);
      read = true;
      break;
    case ui::ActionConsult:
      if (table.oracle.genre == tt::Genre::OnePage) {
        if (event.value < 0 || event.value >= tt::kOpseKinds) return;
        tt::consultOpse(table.oracle, table.rng, static_cast<tt::Opse>(event.value), 1);
        read = true;
        break;
      }
      if (tt::isEngine(table.oracle.genre) || event.value < 0 || event.value >= tt::kKinds) return;
      tt::consult(table.oracle, table.rng, static_cast<tt::Kind>(event.value));
      read = true;
      break;
    case ui::ActionAgain: {
      if (options.mine) {
        // The last table again, wherever it is in the list now.
        if (cards) rollOn(mt::find(cards->library, options.file, options.table));
        tablePage = -1;
        break;
      }
      // The last reading again, from its own engine and genre.
      if (table.oracle.len == 0) return;
      const tt::Reading last = table.oracle.log[table.oracle.len - 1];
      const tt::Genre lastGenre = static_cast<tt::Genre>(last.genre);
      if (lastGenre == tt::Genre::OnePage) {
        tt::consultOpse(table.oracle, table.rng, static_cast<tt::Opse>(last.kind), last.odds);
      } else if (lastGenre == tt::Genre::Recluse) {
        tt::consultRecluse(table.oracle, table.rng, last.odds);
      } else {
        const tt::Genre now = table.oracle.genre;
        table.oracle.genre = lastGenre;
        tt::consult(table.oracle, table.rng, static_cast<tt::Kind>(last.kind));
        table.oracle.genre = now;
      }
      read = true;
      break;
    }
    case ui::ActionGenre:
      // For how many tables there are.
      readTables();
      goTo(ui::Screen::Oracles);
      return;
    case ui::ActionPickOracle: {
      if (event.value < 0 || event.value >= mt::kOracles) return;
      const auto which = static_cast<mt::Oracle>(event.value);
      if (!mt::shows(options, which)) mt::toggle(options, which);
      useOracle(which);
      saveOptions();
      save();
      goTo(ui::Screen::Oracle);
      return;
    }
    case ui::ActionShowOracle: {
      if (event.value < 0 || event.value >= mt::kOracles) return;
      if (!mt::toggle(options, static_cast<mt::Oracle>(event.value))) return;
      const auto now = mt::inUse(options, static_cast<int>(table.oracle.genre));
      if (mt::visible(options, now) != now) useOracle(mt::visible(options, now));
      saveOptions();
      break;
    }
    case ui::ActionRollTable:
      rollOn(event.value);
      break;
    case ui::ActionTablePage:
      tablePage = event.value;
      requestUpdate();
      return;
    case ui::ActionCheckFiles:
      logPage = 0;
      goTo(ui::Screen::CheckFiles);
      return;
    case ui::ActionTotal:
      options.total = !options.total;
      saveOptions();
      requestUpdate();
      return;
    case ui::ActionLog:
      logPage = 0;
      goTo(ui::Screen::OracleLog);
      return;
    case ui::ActionDiceLog:
      logPage = 0;
      goTo(ui::Screen::DiceLog);
      return;
    case ui::ActionLogPage:
      ++logPage;
      requestUpdate();
      return;
    case ui::ActionDraw:
      if (screen == ui::Screen::Cards) {
        tt::draw(table, table.cards, 1, false);
      } else if (screen == ui::Screen::Tarot) {
        tt::draw(table, table.tarot, table.spread ? tt::kSpread : 1, true);
      }
      break;
    case ui::ActionShuffle:
      if (screen == ui::Screen::Cards) {
        tt::shuffle(table, table.cards, false);
      } else if (screen == ui::Screen::Tarot) {
        tt::shuffle(table, table.tarot, true);
      }
      break;
    case ui::ActionJokers:
      table.jokers = !table.jokers;
      // The deck changes size, so it is gathered and shuffled.
      tt::shuffle(table, table.cards, false);
      break;
    case ui::ActionArcana:
      table.arcana =
          static_cast<tt::Arcana>((static_cast<int>(table.arcana) + 1) % static_cast<int>(tt::Arcana::Count));
      // The deck changes, so it is gathered and shuffled.
      tt::shuffle(table, table.tarot, true);
      break;
    case ui::ActionReversals:
      table.reversals = !table.reversals;
      break;
    case ui::ActionSpread:
      table.spread = event.value == 1;
      break;
    case ui::ActionAddDie:
      if (tt::isDie(event.value)) tt::addDie(table.dice, static_cast<tt::Die>(event.value));
      break;
    case ui::ActionDiceMore:
      goTo(ui::Screen::DiceMore);
      return;
    case ui::ActionDieSize:
      tt::resizeDie(table, event.value);
      break;
    case ui::ActionRemoveDie:
      tt::removeDie(table.dice, event.value);
      break;
    case ui::ActionClear:
      if (screen == ui::Screen::OracleLog) {
        table.oracle.len = 0;
        logPage = 0;
        if (cards && cards->log.len) {
          cards->log.len = 0;
          saveRolls();
        }
        if (mythicState.len) {
          mythicState.len = 0;
          saveMythic();
        }
      } else if (screen == ui::Screen::DiceLog) {
        diceLog.len = 0;
        logPage = 0;
        saveDiceLog();
      } else {
        tt::clearDice(table.dice);
      }
      break;
    case ui::ActionRoll:
      tt::roll(table);
      dicelog::add(diceLog, table.dice);
      saveDiceLog();
      break;
    case ui::ActionHp:
      tt::hpAdd(table.hp, event.value / ui::kHpCode, event.value % ui::kHpCode - 1000);
      break;
    case ui::ActionHpStart: {
      // The usual starting values, in turn.
      constexpr int16_t kStarts[] = {10, 15, 20, 21, 25, 30, 40, 50};
      constexpr int kN = static_cast<int>(sizeof(kStarts) / sizeof(kStarts[0]));
      const int which = event.value >= 0 && event.value < tt::kCounters ? event.value : 0;
      int next = 0;
      for (int i = 0; i < kN; ++i)
        if (kStarts[i] == table.hp.start[which]) next = (i + 1) % kN;
      tt::hpStart(table.hp, which, kStarts[next]);
      break;
    }
    case ui::ActionTrackTick:
      tt::tickTracker(table.trackers, event.value / 2, event.value % 2 ? 1 : -1);
      break;
    case ui::ActionTrackSize:
      tt::cycleSize(table.trackers, event.value);
      break;
    case ui::ActionTrackName:
      tt::cycleName(table.trackers, event.value);
      break;
    case ui::ActionTrackRemove:
      tt::removeTracker(table.trackers, event.value);
      if (table.trackers.n == 0) trackEditing = false;
      break;
    case ui::ActionTrackRoll:
      tt::progressRoll(table.trackers, table.rng, event.value);
      break;
    case ui::ActionTrackAdd:
      tt::addTracker(table.trackers, event.value == 0 ? tt::TrackKind::Clock : tt::TrackKind::Track,
                     event.value == 2 ? tt::Rank::Dangerous : tt::Rank::Plain);
      break;
    case ui::ActionTrackAdjust: {
      constexpr int kBy[4] = {-4, 4, -1, 1};
      tt::adjustTrack(table.trackers, event.value / 4, kBy[event.value % 4]);
      break;
    }
    case ui::ActionTrackLength:
      tt::stretchTrack(table.trackers, event.value / 2, event.value % 2 ? 1 : -1);
      break;
    case ui::ActionTrackEdit:
      trackEditing = !trackEditing && table.trackers.n > 0;
      requestUpdate();
      return;
    case ui::ActionHpTwo:
      table.hp.shown = static_cast<uint8_t>(table.hp.shown % tt::kCounters + 1);
      break;
    case ui::ActionHpName:
      renameCounter(event.value);
      return;
    case ui::ActionHpResetOne:
      tt::hpResetOne(table.hp, event.value);
      break;
    case ui::ActionHpReset:
      tt::hpReset(table.hp);
      break;
    default:
      return;
  }
  // My tables' rolls know how many readings came after them.
  if (read && cards && cards->log.len) {
    mt::readingLogged(cards->log);
    saveRolls();
  }
  if (read && mythicState.len) {
    my::readingLogged(mythicState);
    saveMythic();
  }
  save();
  requestUpdate();
}

void TabletopActivity::render(RenderLock&&) {
  namespace fui = freeink::ui;

  renderer.clearScreen();
  fui::GfxRendererTarget target = toybox::makeTarget(renderer);
  TargetFonts fonts(target);
  ui::useFonts(&fonts);
  const fui::DeviceContext device = target.deviceContext();
  const fui::InputSnapshot noInput{};
  interactionsReady = false;
  toybox::Frame frame(target, device, noInput, interactions);
  toybox::Screen surface(frame);

  const ui::Mine mine{options, cards ? &cards->library : nullptr, cards ? &cards->log : nullptr, &mythicState};
  switch (screen) {
    case ui::Screen::Menu:
      ui::buildMenu(surface, table, options);
      break;
    case ui::Screen::Cards:
      ui::buildCards(surface, table);
      break;
    case ui::Screen::Tarot:
      ui::buildTarot(surface, table);
      break;
    case ui::Screen::Dice:
      ui::buildDice(surface, table, options, diceLog);
      break;
    case ui::Screen::DiceMore:
      ui::buildDiceMore(surface, table);
      break;
    case ui::Screen::DiceLog:
      ui::buildDiceLog(surface, diceLog, options.total, logPage);
      break;
    case ui::Screen::Oracle:
      if (options.mine) {
        tablePage = ui::buildMyTables(surface, mine, tablePage);
      } else if (options.mythic) {
        ui::buildMythic(surface, mythicState);
      } else {
        ui::buildOracle(surface, table);
      }
      break;
    case ui::Screen::OracleLog:
      ui::buildOracleLog(surface, table, mine, logPage);
      break;
    case ui::Screen::Oracles:
      ui::buildOracles(surface, table, mine);
      break;
    case ui::Screen::CheckFiles:
      ui::buildCheckFiles(surface, mine, logPage);
      break;
    case ui::Screen::MythicWords:
      ui::buildMythicWords(surface, wordsPage);
      break;
    case ui::Screen::MythicLists:
      ui::buildMythicLists(surface, mythicState, lists);
      break;
    case ui::Screen::HitPoints:
      ui::buildHitPoints(surface, table);
      break;
    case ui::Screen::Clocks:
      ui::buildClocks(surface, table, trackEditing);
      break;
  }

  ui::useFonts(nullptr);
  interactionsReady = true;
  toybox::reportOverflow(interactions, "Tabletop");

  const auto labels = mappedInput.mapLabels("Back", "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
