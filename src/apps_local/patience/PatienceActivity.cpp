#include "PatienceActivity.h"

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

namespace {

int faceId(const pk::Face face) {
  switch (face) {
    case pk::Face::Tile:
      return toybox::kTileFontId;
    case pk::Face::Button:
      return toybox::kButtonFontId;
    case pk::Face::Ui:
      return toybox::kUiFontId;
    case pk::Face::Display:
      return toybox::kDisplayFontId;
    case pk::Face::Large:
      return toybox::kLargeFontId;
    case pk::Face::Huge:
    default:
      return toybox::kHugeFontId;
  }
}

struct TargetFonts final : pk::FontBinder {
  freeink::ui::GfxRendererTarget& target;
  explicit TargetFonts(freeink::ui::GfxRendererTarget& t) : target(t) {}
  void bind(const freeink::ui::FontId slot, const pk::Face face) override { target.setFont(slot, faceId(face)); }
};

}  // namespace

void PatienceActivity::onEnter() {
  Activity::onEnter();
  toybox::ensureFonts(renderer);
  load();
  // A game in progress picks up where it was left; the menu is for starting one.
  screen = hasGame ? Screen::Board : Screen::Menu;
  requestUpdate();
}

void PatienceActivity::onExit() {
  save();
  Activity::onExit();
}

void PatienceActivity::load() {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  hasGame = false;
  if (!Storage.exists(savePath())) return;
  const int size = saveBytes();
  auto buffer = makeUniqueNoThrow<char[]>(size);
  if (!buffer) return;
  std::memset(buffer.get(), 0, size);
  if (Storage.readFileToBuffer(savePath(), buffer.get(), size - 1) == 0) return;
  int v[3 + kSettings] = {};
  if (std::sscanf(buffer.get(), "P1 %d %d %d %d %d %d %d", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6]) < 7) {
    return;
  }
  played = v[0] < 0 ? 0 : v[0];
  won = v[1] < 0 ? 0 : v[1];
  for (int i = 0; i < kSettings; ++i) settings[i] = v[3 + i];
  const char* line = std::strchr(buffer.get(), '\n');
  if (v[2] && line && parseGame(line + 1)) hasGame = over() == Over::No;
#endif
}

void PatienceActivity::save() {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  const int size = saveBytes();
  auto buffer = makeUniqueNoThrow<char[]>(size);
  if (!buffer) {
    LOG_ERR("PATIENCE", "OOM: save buffer");
    return;
  }
  const int used = std::snprintf(buffer.get(), size, "P1 %d %d %d %d %d %d %d\n", played, won, hasGame ? 1 : 0,
                                 settings[0], settings[1], settings[2], settings[3]);
  if (hasGame && serializeGame(buffer.get() + used, size - used) < 0) {
    LOG_ERR("PATIENCE", "Game did not fit %d bytes", size);
    buffer[used] = '\0';
  }
  Storage.writeFile(savePath(), String(buffer.get()));
#endif
}

void PatienceActivity::goTo(const Screen next) {
  screen = next;
  requestUpdate();
}

void PatienceActivity::newGame() {
  startGame(toybox::seed());
  clearSelection();
  hasGame = true;
  showEnd = false;
  save();
  goTo(Screen::Board);
}

// After a move: count a finished game and show its ending.
void PatienceActivity::afterMove() {
  if (over() != Over::No && hasGame) {
    hasGame = false;
    ++played;
    if (over() == Over::Win) {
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

void PatienceActivity::loop() {
  namespace fui = freeink::ui;

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    switch (screen) {
      case Screen::Menu:
        save();
        shelf::leave(renderer, mappedInput);
        return;
      case Screen::Rules:
        if (rulesPage > 0) {
          --rulesPage;
          requestUpdate();
        } else {
          goTo(Screen::Menu);
        }
        return;
      case Screen::Board:
        if (!showEnd && clearSelection()) {
          requestUpdate();
          return;
        }
        save();
        goTo(Screen::Menu);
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
  if (event.action == fui::NO_ACTION) {
    // A tap on nothing in particular lets the selection go.
    if (screen == Screen::Board && !showEnd && clearSelection()) requestUpdate();
    return;
  }
  int nRules = 0;
  rules(nRules);
  switch (event.action) {
    case pk::ActionMenu:
      save();
      goTo(Screen::Menu);
      return;
    case pk::ActionMenuRow:
      if (event.value == 0) {
        if (hasGame) goTo(Screen::Board);
      } else if (event.value == 1) {
        newGame();
      } else if (event.value == 2) {
        rulesPage = 0;
        goTo(Screen::Rules);
      } else if (event.value - 3 < settingRows()) {
        onSetting(event.value - 3);
        save();
        requestUpdate();
      }
      return;
    case pk::ActionRulesNext:
      if (rulesPage + 1 < nRules) {
        ++rulesPage;
        requestUpdate();
      } else {
        goTo(Screen::Menu);
      }
      return;
    case pk::ActionRulesBack:
      if (rulesPage > 0) {
        --rulesPage;
        requestUpdate();
      } else {
        goTo(Screen::Menu);
      }
      return;
    case pk::ActionNewGame:
      newGame();
      return;
    case pk::ActionViewTable:
      showEnd = false;
      requestUpdate();
      return;
    default:
      if (event.action >= pk::ActionGame && screen == Screen::Board && !showEnd) onAction(event.action, event.value);
      return;
  }
}

void PatienceActivity::render(RenderLock&&) {
  namespace fui = freeink::ui;

  renderer.clearScreen();
  fui::GfxRendererTarget target = toybox::makeTarget(renderer);
  TargetFonts fonts(target);
  pk::useFonts(&fonts);
  const fui::DeviceContext device = target.deviceContext();
  const fui::InputSnapshot noInput{};
  interactionsReady = false;
  toybox::Frame frame(target, device, noInput, interactions);
  toybox::Screen surface(frame);

  switch (screen) {
    case Screen::Menu: {
      pk::MenuSpec spec = menu();
      // CONTINUE, NEW GAME, RULES, then the game's settings.
      static char labels[3][40];
      const char* rows[6] = {"CONTINUE", "NEW GAME", "RULES"};
      const int n = settingRows() < 3 ? settingRows() : 3;
      for (int i = 0; i < n; ++i) {
        settingLabel(i, labels[i], sizeof(labels[i]));
        rows[3 + i] = labels[i];
      }
      char stats[48];
      if (played) {
        std::snprintf(stats, sizeof(stats), "%d GAME%s  %d WON", played, played == 1 ? "" : "S", won);
        spec.stats = stats;
      }
      spec.rows = rows;
      spec.nRows = 3 + n;
      spec.canContinue = hasGame;
      pk::buildMenu(surface, spec);
      break;
    }
    case Screen::Board:
      toybox::absoluteChrome(surface);
      if (showEnd) {
        pk::buildEnding(surface, ending());
      } else {
        buildBoard(surface);
      }
      break;
    case Screen::Rules: {
      int n = 0;
      const pk::RulesPage* pages = rules(n);
      pk::buildRules(surface, pages, n, rulesPage);
      break;
    }
  }

  pk::useFonts(nullptr);
  interactionsReady = true;
  toybox::reportOverflow(interactions, "Patience");

  const auto labels = mappedInput.mapLabels("Back", "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
