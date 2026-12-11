#include "TabletopActivity.h"

#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <cstring>

#include "../../activities/util/KeyboardEntryActivity.h"
#include "../Shelf.h"
#include "../ui/Toybox.h"
#include "../ui/ToyboxFonts.h"
#include "../ui/ToyboxSeed.h"
#include "../ui/ToyboxTheme.h"

namespace tt = tabletop;
namespace ui = tabletopui;

namespace {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
constexpr char kSavePath[] = "/.crosspoint/tabletop.sav";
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
    case ui::Face::Huge:
    default:
      return toybox::kHugeFontId;
  }
}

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
  requestUpdate();
}

void TabletopActivity::onExit() {
  save();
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

void TabletopActivity::load() {
  tt::start(table, toybox::seed());
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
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

// The log goes back to the oracle; the screen it opened on leaves the app;
// anything else goes back to the menu.
void TabletopActivity::back() {
  save();
  if (screen == ui::Screen::OracleLog) {
    goTo(ui::Screen::Oracle);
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
        break;
      }
      if (table.oracle.genre == tt::Genre::Recluse) {
        if (event.value < 0 || event.value >= tt::kRecluseOdds) return;
        tt::consultRecluse(table.oracle, table.rng, event.value);
        break;
      }
      if (event.value < 0 || event.value >= tt::kOddsKinds) return;
      table.oracle.odds = static_cast<tt::Odds>(event.value);
      tt::consult(table.oracle, table.rng, tt::Kind::Ask);
      break;
    case ui::ActionConsult:
      if (table.oracle.genre == tt::Genre::OnePage) {
        if (event.value < 0 || event.value >= tt::kOpseKinds) return;
        tt::consultOpse(table.oracle, table.rng, static_cast<tt::Opse>(event.value), 1);
        break;
      }
      if (tt::isEngine(table.oracle.genre) || event.value < 0 || event.value >= tt::kKinds) return;
      tt::consult(table.oracle, table.rng, static_cast<tt::Kind>(event.value));
      break;
    case ui::ActionAgain: {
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
      break;
    }
    case ui::ActionGenre:
      table.oracle.genre = static_cast<tt::Genre>((static_cast<int>(table.oracle.genre) + 1) % tt::kGenres);
      break;
    case ui::ActionLog:
      logPage = 0;
      goTo(ui::Screen::OracleLog);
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
      if (event.value >= 0 && event.value < tt::kDieKinds) tt::addDie(table.dice, static_cast<tt::Die>(event.value));
      break;
    case ui::ActionRemoveDie:
      tt::removeDie(table.dice, event.value);
      break;
    case ui::ActionClear:
      if (screen == ui::Screen::OracleLog) {
        table.oracle.len = 0;
        logPage = 0;
      } else {
        tt::clearDice(table.dice);
      }
      break;
    case ui::ActionRoll:
      tt::roll(table);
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
      tt::addTracker(table.trackers, event.value == 1 ? tt::TrackKind::Track : tt::TrackKind::Clock);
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

  switch (screen) {
    case ui::Screen::Menu:
      ui::buildMenu(surface, table);
      break;
    case ui::Screen::Cards:
      ui::buildCards(surface, table);
      break;
    case ui::Screen::Tarot:
      ui::buildTarot(surface, table);
      break;
    case ui::Screen::Dice:
      ui::buildDice(surface, table);
      break;
    case ui::Screen::Oracle:
      ui::buildOracle(surface, table);
      break;
    case ui::Screen::OracleLog:
      ui::buildOracleLog(surface, table, logPage);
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
