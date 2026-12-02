#include "JokerJailActivity.h"

#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>
#include <cstring>

#include "../Shelf.h"
#include "../ui/GameGlow.h"
#include "../ui/Toybox.h"
#include "../ui/ToyboxFonts.h"
#include "../ui/ToyboxSeed.h"
#include "../ui/ToyboxTheme.h"

namespace ui = jjui;

namespace {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
constexpr char kSavePath[] = "/.crosspoint/jokerjail.sav";
#endif
// 52 cards at up to three characters each, and a line per stack.
constexpr int kSaveBytes = 1024;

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

std::unique_ptr<Activity> JokerJailActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<JokerJailActivity>(renderer, mappedInput);
}

void JokerJailActivity::onEnter() {
  Activity::onEnter();
  toybox::ensureFonts(renderer);
  load();
  // A game in progress picks up where it was left; the menu is for starting one.
  screen = hasGame ? ui::Screen::Board : ui::Screen::Menu;
  requestUpdate();
}

void JokerJailActivity::onExit() {
  save();
  Activity::onExit();
}

// File:
//   line 1: V2 level played won hasGame jokerAny (V1 without jokerAny)
//   then the game in JokerJailCore's own format
void JokerJailActivity::load() {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  hasGame = false;
  if (!Storage.exists(kSavePath)) return;
  auto buffer = makeUniqueNoThrow<char[]>(kSaveBytes);
  if (!buffer) return;
  std::memset(buffer.get(), 0, kSaveBytes);
  if (Storage.readFileToBuffer(kSavePath, buffer.get(), kSaveBytes - 1) == 0) return;
  int v[5] = {};
  if (std::sscanf(buffer.get(), "V2 %d %d %d %d %d", &v[0], &v[1], &v[2], &v[3], &v[4]) < 5 &&
      std::sscanf(buffer.get(), "V1 %d %d %d %d", &v[0], &v[1], &v[2], &v[3]) < 4) {
    return;
  }
  jokerAny = v[4] != 0;
  if (v[0] >= 0 && v[0] < static_cast<int>(jj::Level::Count)) level = static_cast<jj::Level>(v[0]);
  played = v[1] < 0 ? 0 : v[1];
  won = v[2] < 0 ? 0 : v[2];
  const char* line = std::strchr(buffer.get(), '\n');
  if (v[3] && line && jj::parse(line + 1, game)) hasGame = game.over == jj::Over::No;
  game.jokerAny = jokerAny;
#endif
}

void JokerJailActivity::save() {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  auto buffer = makeUniqueNoThrow<char[]>(kSaveBytes);
  if (!buffer) {
    LOG_ERR("JJ", "OOM: save buffer");
    return;
  }
  const int used = std::snprintf(buffer.get(), kSaveBytes, "V2 %d %d %d %d %d\n", static_cast<int>(level), played, won,
                                 hasGame ? 1 : 0, jokerAny ? 1 : 0);
  if (hasGame && jj::serialize(game, buffer.get() + used, kSaveBytes - used) < 0) {
    LOG_ERR("JJ", "Game did not fit %d bytes", kSaveBytes);
    buffer[used] = '\0';
  }
  Storage.writeFile(kSavePath, String(buffer.get()));
#endif
}

void JokerJailActivity::goTo(const ui::Screen next) {
  screen = next;
  requestUpdate();
}

void JokerJailActivity::newGame() {
  jj::newGame(game, toybox::seed(), level);
  game.jokerAny = jokerAny;
  hasGame = true;
  nSel = 0;
  note = nullptr;
  showEnd = false;
  save();
  goTo(ui::Screen::Board);
}

// After a match or a card on the joker: count a finished game and show it.
void JokerJailActivity::afterMove() {
  nSel = 0;
  note = nullptr;
  if (game.over != jj::Over::No && hasGame) {
    hasGame = false;
    ++played;
    if (game.over == jj::Over::Win) {
      ++won;
      gameglow::win();
    } else {
      gameglow::lose();
    }
    showEnd = true;
  }
  save();
  requestUpdate();
}

// Tapping an open card selects it, or lets it go again.
void JokerJailActivity::tapPlace(const int place) {
  if (game.over != jj::Over::No || jj::openCard(game, place) < 0) return;
  note = nullptr;
  for (int k = 0; k < nSel; ++k) {
    if (sel[k] != place) continue;
    for (int j = k + 1; j < nSel; ++j) sel[j - 1] = sel[j];
    --nSel;
    requestUpdate();
    return;
  }
  if (nSel < jj::kOpen) sel[nSel++] = static_cast<uint8_t>(place);
  requestUpdate();
}

void JokerJailActivity::loop() {
  namespace fui = freeink::ui;

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    switch (screen) {
      case ui::Screen::Menu:
        save();
        shelf::leave(renderer, mappedInput);
        return;
      case ui::Screen::Rules:
        if (rulesPage > 0) {
          --rulesPage;
          requestUpdate();
        } else {
          goTo(rulesReturn);
        }
        return;
      case ui::Screen::Board:
        if (nSel) {
          nSel = 0;
          note = nullptr;
          requestUpdate();
          return;
        }
        save();
        goTo(ui::Screen::Menu);
        return;
    }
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
  // A tap on nothing in particular lets the selection go.
  if (event.action == fui::NO_ACTION) {
    if (screen == ui::Screen::Board && (nSel || note)) {
      nSel = 0;
      note = nullptr;
      requestUpdate();
    }
    return;
  }
  switch (event.action) {
    case ui::ActionMenu:
      save();
      goTo(ui::Screen::Menu);
      return;
    case ui::ActionPlace:
      tapPlace(event.value);
      return;
    case ui::ActionDeck:
      if (jj::putOnJoker(game)) afterMove();
      return;
    case ui::ActionMatch:
      if (jj::match(game, sel, nSel)) afterMove();
      return;
    case ui::ActionHint: {
      uint8_t places[jj::kOpen];
      nSel = jj::findMatch(game, places);
      std::memcpy(sel, places, static_cast<size_t>(nSel));
      note = nSel ? nullptr
             : !jj::canPutOnJoker(game)            ? "No match left."
             : game.nJoker == jj::kJokerMax - 1 ? "No match on the table. Put the remainder's top card on the joker: "
                                                  "its last place."
                                                : "No match on the table. Put the remainder's top card on the joker.";
      requestUpdate();
      return;
    }
    case ui::ActionMenuRow:
      switch (static_cast<ui::MenuRow>(event.value)) {
        case ui::MenuRow::Continue:
          if (hasGame) goTo(ui::Screen::Board);
          return;
        case ui::MenuRow::NewGame:
          newGame();
          return;
        case ui::MenuRow::Rules:
          rulesPage = 0;
          rulesReturn = ui::Screen::Menu;
          goTo(ui::Screen::Rules);
          return;
        case ui::MenuRow::Level:
          // For the next game; the one in play keeps its corners.
          level = static_cast<jj::Level>((static_cast<int>(level) + 1) % static_cast<int>(jj::Level::Count));
          save();
          requestUpdate();
          return;
        case ui::MenuRow::JokerCards:
          jokerAny = !jokerAny;
          game.jokerAny = jokerAny;
          nSel = 0;
          if (hasGame) {
            jj::resettle(game);
            if (game.over != jj::Over::No) afterMove();
          }
          save();
          requestUpdate();
          return;
        case ui::MenuRow::Count:
          return;
      }
      return;
    case ui::ActionRulesNext:
      if (rulesPage + 1 < ui::rulesPages()) {
        ++rulesPage;
        requestUpdate();
      } else {
        goTo(rulesReturn);
      }
      return;
    case ui::ActionRulesBack:
      if (rulesPage > 0) {
        --rulesPage;
        requestUpdate();
      } else {
        goTo(rulesReturn);
      }
      return;
    case ui::ActionNewGame:
      newGame();
      return;
    case ui::ActionViewTable:
      showEnd = false;
      requestUpdate();
      return;
    default:
      return;
  }
}

void JokerJailActivity::render(RenderLock&&) {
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
    case ui::Screen::Menu: {
      ui::MenuModel model;
      model.canContinue = hasGame;
      model.level = level;
      model.jokerAny = jokerAny;
      model.played = played;
      model.won = won;
      ui::buildMenu(surface, model);
      break;
    }
    case ui::Screen::Board: {
      ui::BoardModel model;
      model.game = &game;
      model.sel = sel;
      model.nSel = nSel;
      model.note = note;
      model.showEnd = showEnd;
      ui::buildBoard(surface, model);
      break;
    }
    case ui::Screen::Rules:
      ui::buildRules(surface, rulesPage);
      break;
  }

  ui::useFonts(nullptr);
  interactionsReady = true;
  toybox::reportOverflow(interactions, "JokerJailbreak");

  const auto labels = mappedInput.mapLabels("Back", "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
