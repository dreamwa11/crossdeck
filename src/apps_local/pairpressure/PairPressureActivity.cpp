#include "PairPressureActivity.h"

#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>
#include <string>

#include "../../activities/util/KeyboardEntryActivity.h"
#include "../Shelf.h"
#include "../ui/Toybox.h"
#include "../ui/ToyboxFonts.h"
#include "../ui/ToyboxSeed.h"
#include "../ui/ToyboxTheme.h"
#include "fontIds.h"

namespace pp = pairpressure;
namespace ui = pairpressureui;

namespace {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
constexpr char kSavePath[] = "/.crosspoint/pairpressure.sav";
#endif

int faceId(const tabletopui::Face face) {
  switch (face) {
    case tabletopui::Face::Tile:
      return toybox::kTileFontId;
    case tabletopui::Face::Button:
      return toybox::kButtonFontId;
    case tabletopui::Face::Ui:
      return toybox::kUiFontId;
    case tabletopui::Face::Display:
      return toybox::kDisplayFontId;
    case tabletopui::Face::Large:
      return toybox::kLargeFontId;
    case tabletopui::Face::WideTile:
      return SMALL_FONT_ID;
    case tabletopui::Face::WideButton:
      return UI_12_FONT_ID;
    case tabletopui::Face::WideUi:
      return NOTOSANS_18_FONT_ID;
    case tabletopui::Face::Huge:
    default:
      return toybox::kHugeFontId;
  }
}

struct TargetFonts final : tabletopui::FontBinder {
  freeink::ui::GfxRendererTarget& target;
  explicit TargetFonts(freeink::ui::GfxRendererTarget& t) : target(t) {}
  void bind(const freeink::ui::FontId slot, const tabletopui::Face face) override {
    target.setFont(slot, faceId(face));
  }
};
}  // namespace

std::unique_ptr<Activity> PairPressureActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<PairPressureActivity>(renderer, mappedInput);
}

void PairPressureActivity::load() {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  char buffer[pp::kSaveBytes];
  if (Storage.exists(kSavePath)) {
    const size_t n = Storage.readFileToBuffer(kSavePath, buffer, sizeof(buffer));
    buffer[n < sizeof(buffer) ? n : sizeof(buffer) - 1] = '\0';
    if (n && !pp::parse(buffer, table)) LOG_ERR("PAIR", "Save file did not parse; starting fresh");
  }
#endif
}

void PairPressureActivity::save() {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  char buffer[pp::kSaveBytes];
  if (pp::serialize(table, buffer, sizeof(buffer)) < 0) return;
  if (!Storage.writeFile(kSavePath, String(buffer))) LOG_ERR("PAIR", "Could not write the save");
#endif
}

void PairPressureActivity::onEnter() {
  Activity::onEnter();
  toybox::ensureFonts(renderer);
  load();
  // A saved number would roll the same dice again; stirred, it cannot.
  table.rng ^= toybox::seed();
  screen = before = ui::Screen::Menu;
  requestUpdate();
}

void PairPressureActivity::goTo(const ui::Screen to) {
  screen = to;
  requestUpdate();
}

void PairPressureActivity::back() {
  switch (screen) {
    case ui::Screen::Menu:
      shelf::leave(renderer, mappedInput);
      return;
    case ui::Screen::Rules:
    case ui::Screen::Hands:
      goTo(before);
      return;
    default:
      goTo(ui::Screen::Menu);
      return;
  }
}

void PairPressureActivity::start(const pp::Mode mode) {
  pp::start(table, mode);
  save();
  goTo(ui::Screen::Game);
}

void PairPressureActivity::rename(const int who) {
  if (who < 0 || who > 1) return;
  auto keyboard =
      makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, "WHO IS PLAYING?", table.name[who], 12);
  if (!keyboard) {
    LOG_ERR("PAIR", "OOM opening the keyboard");
    return;
  }
  startActivityForResult(std::move(keyboard), [this, who](const ActivityResult& result) {
    if (!result.isCancelled) {
      if (const auto* entered = std::get_if<KeyboardResult>(&result.data)) {
        pp::setName(table, who, entered->text.c_str());
        save();
      }
    }
    requestUpdate();
  });
}

bool PairPressureActivity::play(const freeink::ui::ActionId action, const int value) {
  pp::Game& g = table.game;
  switch (action) {
    case ui::ActionDie:
      return pp::toggle(g, value);
    case ui::ActionRoll:
      return pp::roll(table);
    case ui::ActionReroll:
      return pp::reroll(table);
    case ui::ActionScore:
      return pp::finish(g);
    case ui::ActionBest:
      pp::pickBest(g);
      return true;
    case ui::ActionLock:
      return pp::lock(g);
    case ui::ActionPass:
      return pp::passOn(g);
    case ui::ActionKeepPlaying:
      return pp::keepPlaying(g);
    case ui::ActionReady:
      return pp::takeOver(g);
    case ui::ActionNextRound:
      return pp::nextRound(table);
    case ui::ActionComputerStep:
      if (!brain) brain = makeUniqueNoThrow<pp::Brain>();
      if (!brain) {
        LOG_ERR("PAIR", "OOM: %u bytes for the computer", static_cast<unsigned>(sizeof(pp::Brain)));
        return false;
      }
      return pp::cpuStep(table, *brain);
    default:
      return false;
  }
}

void PairPressureActivity::loop() {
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
    case ui::ActionBack:
      back();
      return;
    case ui::ActionContinue:
      goTo(ui::Screen::Game);
      return;
    case ui::ActionNew:
      if (event.value < 0 || event.value >= pp::kModes) return;
      wanted = static_cast<pp::Mode>(event.value);
      if (pp::live(table.game))
        goTo(ui::Screen::Confirm);
      else
        start(wanted);
      return;
    case ui::ActionConfirm:
      start(wanted);
      return;
    case ui::ActionName:
      if (event.value == 1 && table.cpu) {
        table.cpu = false;
        break;
      }
      rename(event.value);
      return;
    case ui::ActionComputer:
      table.cpu = !table.cpu;
      break;
    case ui::ActionHands:
    case ui::ActionRules:
      if (screen != ui::Screen::Hands && screen != ui::Screen::Rules) before = screen;
      rulesPage = event.value;
      goTo(event.action == ui::ActionHands ? ui::Screen::Hands : ui::Screen::Rules);
      return;
    default:
      if (!play(event.action, event.value)) return;
      break;
  }
  save();
  requestUpdate();
}

void PairPressureActivity::render(RenderLock&&) {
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
    case ui::Screen::Confirm:
      ui::buildConfirm(surface, table, wanted);
      break;
    case ui::Screen::Rules:
      ui::buildRules(surface, rulesPage);
      break;
    case ui::Screen::Hands:
      ui::buildHands(surface);
      break;
    case ui::Screen::Game:
      ui::buildGame(surface, table);
      break;
  }
  ui::useFonts(nullptr);
  interactionsReady = true;
  toybox::reportOverflow(interactions, "PairPressure");
  const auto labels = mappedInput.mapLabels("Back", "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
