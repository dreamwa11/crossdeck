#include "TurnsActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "../../activities/util/KeyboardEntryActivity.h"
#include "../Shelf.h"
#include "../deck/DeckDraw.h"
#include "../ui/ToyboxFonts.h"
#include "../ui/ToyboxSeed.h"
#include "MappedInputManager.h"
#include "fontIds.h"

namespace {

constexpr char kSavePath[] = "/.crosspoint/turns.sav";
constexpr int kSaveBytes = 64 + turns::kMaxEntries * (turns::kNameBytes + 24);

}  // namespace

std::unique_ptr<Activity> TurnsActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<TurnsActivity>(renderer, mappedInput);
}

void TurnsActivity::status(char* line, const size_t lineSize, char* sub, const size_t subSize) {
  line[0] = '\0';
  sub[0] = '\0';
  auto buffer = makeUniqueNoThrow<char[]>(kSaveBytes);
  auto saved = makeUniqueNoThrow<turns::Turns>();
  if (!buffer || !saved) return;
  const turns::Turns& t = *saved;
  if (!story::readFile(kSavePath, buffer.get(), kSaveBytes) || !turns::parse(buffer.get(), *saved) || t.n == 0) {
    std::snprintf(line, lineSize, "%s", tr(STR_STORY_TURNS_NONE));
    return;
  }
  std::snprintf(line, lineSize, tr(STR_STORY_ROUND_N), t.round);
  if (t.current >= 0) {
    std::snprintf(sub, subSize, "%s", t.e[t.current].name);
  } else {
    std::snprintf(sub, subSize, tr(STR_STORY_N_READY), t.n);
  }
}

void TurnsActivity::onEnter() {
  Activity::onEnter();
  toybox::ensureFonts(renderer);
  auto buffer = makeUniqueNoThrow<char[]>(kSaveBytes);
  if (buffer && story::readFile(kSavePath, buffer.get(), kSaveBytes)) turns::parse(buffer.get(), t);
  selected = -1;
  requestUpdate();
}

void TurnsActivity::save() {
  auto buffer = makeUniqueNoThrow<char[]>(kSaveBytes);
  if (buffer && turns::serialize(t, buffer.get(), kSaveBytes) >= 0) story::writeFile(kSavePath, buffer.get());
}

void TurnsActivity::askName(const int index) {
  const bool adding = index < 0;
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_STORY_NAME_WHO),
                                                           adding ? "" : t.e[index].name, turns::kNameBytes - 1);
  if (!keyboard) {
    LOG_ERR("TURNS", "OOM opening the keyboard");
    return;
  }
  startActivityForResult(std::move(keyboard), [this, index, adding](const ActivityResult& result) {
    const auto* entered = std::get_if<KeyboardResult>(&result.data);
    if (!result.isCancelled && entered) {
      if (adding) {
        char name[turns::kNameBytes];
        if (entered->text.empty()) {
          std::snprintf(name, sizeof(name), tr(STR_STORY_PERSON_N), t.n + 1);
        } else {
          std::snprintf(name, sizeof(name), "%s", entered->text.c_str());
        }
        int at = -1;
        // New people start at 10; the order is set with - and + or a roll.
        if (turns::add(t, name, 10, &at)) selected = at;
      } else {
        turns::rename(t, index, entered->text.c_str());
      }
      save();
    }
    requestUpdate();
  });
}

void TurnsActivity::act(const Act a) {
  const bool has = selected >= 0 && selected < t.n;
  if (a != Clear) clearArmed = false;
  switch (a) {
    case Minus:
    case Plus:
      if (has) selected = turns::setInit(t, selected, t.e[selected].init + (a == Plus ? 1 : -1));
      break;
    case Roll:
      if (has) selected = turns::setInit(t, selected, static_cast<int>(toybox::seed() % 20) + 1);
      break;
    case Rename:
      if (has) askName(selected);
      return;
    case Out:
      if (has) turns::toggleOut(t, selected);
      break;
    case Remove:
      if (has) turns::remove(t, selected);
      selected = -1;
      break;
    case Add:
      if (t.n < turns::kMaxEntries) askName(-1);
      return;
    case NewFight:
      turns::restart(t);
      selected = -1;
      break;
    case Clear:
      if (!clearArmed) {
        clearArmed = true;
        requestUpdate();
        return;
      }
      clearArmed = false;
      turns::clear(t);
      selected = -1;
      break;
    case Prev:
      turns::previous(t);
      break;
    case Next:
      turns::next(t);
      break;
    default:
      return;
  }
  save();
  requestUpdate();
}

void TurnsActivity::loop() {
  using Button = MappedInputManager::Button;
  if (mappedInput.wasReleased(Button::Back)) {
    if (selected >= 0) {
      selected = -1;
      requestUpdate();
    } else {
      shelf::leave(renderer, mappedInput);
    }
    return;
  }
  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    if (back.has(x, y)) {
      shelf::leave(renderer, mappedInput);
      return;
    }
    for (int i = 0; i < ActCount; ++i) {
      if (buttons[i].has(x, y)) {
        act(static_cast<Act>(i));
        return;
      }
    }
    for (int i = 0; i < t.n; ++i) {
      if (rows[i].has(x, y)) {
        selected = selected == i ? -1 : i;
        clearArmed = false;
        requestUpdate();
        return;
      }
    }
    if (selected >= 0 || clearArmed) {
      selected = -1;
      clearArmed = false;
      requestUpdate();
    }
    return;
  }
  if (mappedInput.wasReleased(Button::Down) || mappedInput.wasReleased(Button::Right) ||
      mappedInput.wasReleased(Button::Confirm)) {
    act(Next);
  } else if (mappedInput.wasReleased(Button::Up) || mappedInput.wasReleased(Button::Left)) {
    act(Prev);
  }
}

void TurnsActivity::render(RenderLock&&) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const int s = story::side();
  renderer.clearScreen();
  int y = story::drawTitle(renderer, tr(STR_STORY_TURNS), back);
  for (auto& r : rows) r = {};
  for (auto& b : buttons) b = {};

  // The round, and whose turn it is.
  char round[32];
  std::snprintf(round, sizeof(round), tr(STR_STORY_ROUND_N), t.round);
  renderer.drawText(UI_12_FONT_ID, s, y, round, true, EpdFontFamily::BOLD);
  const char* who = t.current >= 0 ? t.e[t.current].name : (t.n ? tr(STR_STORY_TAP_NEXT) : "");
  const int roundW = renderer.getTextWidth(UI_12_FONT_ID, round, EpdFontFamily::BOLD);
  const std::string cut = renderer.truncatedText(UI_12_FONT_ID, who, width - 2 * s - roundW - 24);
  renderer.drawText(UI_12_FONT_ID, width - s - renderer.getTextWidth(UI_12_FONT_ID, cut.c_str()), y, cut.c_str());
  y += renderer.getLineHeight(UI_12_FONT_ID) + 12;

  // The bottom: the selected one's controls, or the list's; then the turn keys.
  const int turnTop = height - 24 - 60;
  const int actTop = turnTop - 12 - 52;
  const int listBottom = actTop - 14;

  if (t.n == 0) {
    story::drawWrapped(renderer, UI_12_FONT_ID, s + 10, y + 40, width - 2 * s - 20, 160, tr(STR_STORY_TURNS_EMPTY), 5);
  }
  const int rowH = t.n ? std::min(56, (listBottom - y) / t.n) : 56;
  const int boxW = 64;
  const int nameFont = rowH >= 48 ? UI_12_FONT_ID : UI_10_FONT_ID;
  for (int i = 0; i < t.n; ++i) {
    const turns::Entry& e = t.e[i];
    const int ry = y + i * rowH;
    const int h = rowH - 6;
    const bool now = i == t.current;
    // Whose turn it is: the row in black.
    if (now) {
      renderer.fillRoundedRect(s, ry, width - 2 * s, h, 8, Color::Black);
    } else {
      renderer.drawRoundedRect(s, ry, width - 2 * s, h, 2, 8, true);
    }
    // The initiative, in a box of its own.
    char init[12];
    std::snprintf(init, sizeof(init), "%d", e.init);
    renderer.drawLine(s + boxW, ry + 6, s + boxW, ry + h - 6, 2, !now);
    const int iw = renderer.getTextWidth(UI_12_FONT_ID, init, EpdFontFamily::BOLD);
    const int lh = renderer.getLineHeight(nameFont);
    renderer.drawText(UI_12_FONT_ID, s + (boxW - iw) / 2, ry + (h - renderer.getLineHeight(UI_12_FONT_ID)) / 2, init,
                      !now, EpdFontFamily::BOLD);
    const int nx = s + boxW + 14;
    const int outW = e.out ? renderer.getTextWidth(SMALL_FONT_ID, tr(STR_STORY_OUT_TAG)) + 16 : 0;
    const std::string name = renderer.truncatedText(nameFont, e.name, width - s - nx - 16 - outW);
    renderer.drawText(nameFont, nx, ry + (h - lh) / 2, name.c_str(), !now);
    if (e.out) {
      // Down: struck through, and said.
      const int nw = renderer.getTextWidth(nameFont, name.c_str());
      renderer.fillRect(nx, ry + h / 2, nw, 2, !now);
      renderer.drawText(SMALL_FONT_ID, width - s - outW, ry + (h - renderer.getLineHeight(SMALL_FONT_ID)) / 2,
                        tr(STR_STORY_OUT_TAG), !now);
    }
    if (i == selected) deck::drawSelection(renderer, Rect{s, ry, width - 2 * s, h}, 8);
    rows[i] = {s, ry, width - 2 * s, h};
  }

  // Controls for the one selected, or for the list.
  const bool has = selected >= 0 && selected < t.n;
  if (has) {
    const Act acts[] = {Minus, Plus, Roll, Rename, Out, Remove};
    const char* labels[] = {"-",
                            "+",
                            "d20",
                            tr(STR_STORY_NAME),
                            t.e[selected].out ? tr(STR_STORY_IN) : tr(STR_STORY_OUT),
                            tr(STR_STORY_REMOVE)};
    const int widths[] = {50, 50, 60, 0, 0, 0};
    const int fixed = 50 + 50 + 60 + 5 * 6;
    const int flex = (width - 2 * s - fixed) / 3;
    int bx = s;
    for (int i = 0; i < 6; ++i) {
      const int w = widths[i] ? widths[i] : flex;
      buttons[acts[i]] = story::drawButton(renderer, bx, actTop, w, 52, labels[i], false,
                                           i < 2 ? toybox::kDisplayFontId : UI_10_FONT_ID);
      bx += w + 6;
    }
  } else {
    const int bw = (width - 2 * s - 16) / 3;
    if (t.n < turns::kMaxEntries) buttons[Add] = story::drawButton(renderer, s, actTop, bw, 52, tr(STR_STORY_ADD));
    if (t.n > 0) {
      buttons[NewFight] = story::drawButton(renderer, s + bw + 8, actTop, bw, 52, tr(STR_STORY_NEW_FIGHT));
      buttons[Clear] = story::drawButton(renderer, s + 2 * (bw + 8), actTop, bw, 52,
                                         clearArmed ? tr(STR_STORY_CLEAR_SURE) : tr(STR_STORY_CLEAR), clearArmed);
    }
  }

  // Back a turn, and the next turn.
  if (t.n > 0) {
    buttons[Prev] = story::drawButton(renderer, s, turnTop, 110, 60, tr(STR_STORY_BACK_TURN));
    buttons[Next] = story::drawButton(renderer, s + 122, turnTop, width - 2 * s - 122, 60, tr(STR_STORY_NEXT_TURN),
                                      true, UI_12_FONT_ID);
  }
  renderer.displayBuffer();
}
