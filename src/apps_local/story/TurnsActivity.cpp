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
  if (a != armed) armed = ActCount;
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
    case Done:
      selected = -1;
      break;
    case Restart:
    case Clear:
      if (armed != a) {
        armed = a;
        requestUpdate();
        return;
      }
      armed = ActCount;
      if (a == Restart) {
        turns::restart(t);
      } else {
        turns::clear(t);
      }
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
  const auto leave = [this] {
    if (selected >= 0) {
      act(Done);
    } else {
      shelf::leave(renderer, mappedInput);
    }
  };
  if (mappedInput.wasReleased(Button::Back)) {
    leave();
    return;
  }
  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    if (back.has(x, y)) {
      leave();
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
        selected = i;
        armed = ActCount;
        requestUpdate();
        return;
      }
    }
    if (armed != ActCount) {
      armed = ActCount;
      requestUpdate();
    }
    return;
  }
  // The keys pass the turn on the list, and set the number on a person.
  const bool person = selected >= 0;
  if (mappedInput.wasReleased(Button::Confirm)) {
    act(person ? Done : Next);
  } else if (mappedInput.wasReleased(Button::Down) || mappedInput.wasReleased(Button::Right)) {
    act(person ? (mappedInput.wasReleased(Button::Down) ? Minus : Plus) : Next);
  } else if (mappedInput.wasReleased(Button::Up) || mappedInput.wasReleased(Button::Left)) {
    act(person ? (mappedInput.wasReleased(Button::Up) ? Plus : Minus) : Prev);
  }
}

void TurnsActivity::render(RenderLock&&) {
  renderer.clearScreen();
  for (auto& r : rows) r = {};
  for (auto& b : buttons) b = {};
  if (selected >= t.n) selected = -1;
  const int y = story::drawTitle(renderer, selected >= 0 ? t.e[selected].name : tr(STR_STORY_TURNS), back);
  if (selected >= 0) {
    renderPerson(y);
  } else if (t.n == 0) {
    renderEmpty(y);
  } else {
    renderList(y);
  }
  renderer.displayBuffer();
}

// Nobody yet: what to do, in three steps.
void TurnsActivity::renderEmpty(int y) {
  const int width = renderer.getScreenWidth();
  const int s = story::side();
  constexpr int kDisc = 48;
  constexpr int kStep = 108;
  const char* const steps[] = {tr(STR_STORY_TURNS_STEP_1), tr(STR_STORY_TURNS_STEP_2), tr(STR_STORY_TURNS_STEP_3)};
  const int tx = s + kDisc + 18;
  const int lh = renderer.getLineHeight(UI_12_FONT_ID);
  y += 36;
  for (int i = 0; i < 3; ++i) {
    renderer.fillRoundedRect(s, y, kDisc, kDisc, kDisc / 2, Color::Black);
    char n[12];
    std::snprintf(n, sizeof(n), "%d", i + 1);
    const int nw = renderer.getTextWidth(UI_12_FONT_ID, n, EpdFontFamily::BOLD);
    renderer.drawText(UI_12_FONT_ID, s + (kDisc - nw) / 2, y + (kDisc - lh) / 2, n, false, EpdFontFamily::BOLD);
    const auto lines = renderer.wrappedText(UI_12_FONT_ID, steps[i], width - s - tx, 3);
    int ly = y + (kDisc - static_cast<int>(lines.size()) * lh) / 2;
    for (const auto& line : lines) {
      renderer.drawText(UI_12_FONT_ID, tx, ly, line.c_str());
      ly += lh;
    }
    y += kStep;
  }
  buttons[Add] = story::drawButton(renderer, s, renderer.getScreenHeight() - 24 - 60, width - 2 * s, 60,
                                   tr(STR_STORY_ADD_SOMEONE), true);
}

void TurnsActivity::renderList(int y) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const int s = story::side();
  const int inner = width - 2 * s;
  const bool started = t.current >= 0;
  const int smallH = renderer.getLineHeight(SMALL_FONT_ID);

  // The round, level with the title.
  if (started) {
    char round[24];
    std::snprintf(round, sizeof(round), tr(STR_STORY_ROUND_N), t.round);
    const int titleH = renderer.getLineHeight(toybox::kDisplayFontId);
    renderer.drawText(UI_12_FONT_ID, width - s - renderer.getTextWidth(UI_12_FONT_ID, round, EpdFontFamily::BOLD),
                      y - 12 - titleH + (titleH - renderer.getLineHeight(UI_12_FONT_ID)) / 2, round, true,
                      EpdFontFamily::BOLD);
  }

  // The card: whose turn it is and who comes after, or who will start.
  constexpr int kCardH = 124;
  char big[32];
  char then[56];
  bool newRound = false;
  const int after = turns::upNext(t, &newRound);
  if (started) {
    std::snprintf(big, sizeof(big), "%s", t.e[t.current].name);
  } else if (t.n == 1) {
    std::snprintf(big, sizeof(big), "%s", tr(STR_STORY_ONE_PERSON));
  } else {
    std::snprintf(big, sizeof(big), tr(STR_STORY_N_PEOPLE), t.n);
  }
  if (after < 0) {
    std::snprintf(then, sizeof(then), "%s", tr(STR_STORY_ALL_OUT));
  } else if (!started) {
    std::snprintf(then, sizeof(then), tr(STR_STORY_GOES_FIRST), t.e[after].name);
  } else if (newRound) {
    std::snprintf(then, sizeof(then), tr(STR_STORY_THEN_ROUND), t.e[after].name, t.round + 1);
  } else {
    std::snprintf(then, sizeof(then), tr(STR_STORY_THEN), t.e[after].name);
  }
  renderer.drawRoundedRect(s, y, inner, kCardH, 2, 12, true);
  const int cx = s + 16;
  const int cw = inner - 32;
  renderer.drawText(SMALL_FONT_ID, cx, y + 10, started ? tr(STR_STORY_TURNS_NOW) : tr(STR_STORY_TURNS_READY));
  const int bigFont =
      renderer.getTextWidth(toybox::kDisplayFontId, big) <= cw ? toybox::kDisplayFontId : toybox::kUiFontId;
  const int bigTop = y + 14 + smallH;
  const int thenTop = y + kCardH - 10 - renderer.getLineHeight(UI_12_FONT_ID);
  story::drawFitted(renderer, bigFont, cx, bigTop + (thenTop - bigTop - renderer.getLineHeight(bigFont)) / 2, cw, big);
  story::drawFitted(renderer, UI_12_FONT_ID, cx, thenTop, cw, then);
  y += kCardH + 12;

  // What the numbers are, and that a name is a button.
  renderer.drawText(SMALL_FONT_ID, s, y, tr(STR_STORY_INITIATIVE));
  const char* hint = tr(STR_STORY_TAP_NAME);
  renderer.drawText(SMALL_FONT_ID, width - s - renderer.getTextWidth(SMALL_FONT_ID, hint), y, hint);
  y += smallH + 6;

  const int turnTop = height - 24 - 60;
  const int actTop = turnTop - 12 - 48;
  const int rowH = std::min(56, (actTop - 10 - y) / t.n);
  const int gap = rowH >= 48 ? 6 : 4;
  const int boxW = 64;
  const int nameFont = rowH >= 48 ? UI_12_FONT_ID : UI_10_FONT_ID;
  for (int i = 0; i < t.n; ++i) {
    const turns::Entry& e = t.e[i];
    const int ry = y + i * rowH;
    const int h = rowH - gap;
    const bool now = i == t.current;
    // Whose turn it is: the row in black, and tagged.
    if (now) {
      renderer.fillRoundedRect(s, ry, inner, h, 8, Color::Black);
    } else {
      renderer.drawRoundedRect(s, ry, inner, h, 2, 8, true);
    }
    char init[12];
    std::snprintf(init, sizeof(init), "%d", e.init);
    renderer.drawLine(s + boxW, ry + 6, s + boxW, ry + h - 6, 2, !now);
    const int iw = renderer.getTextWidth(nameFont, init, EpdFontFamily::BOLD);
    const int lh = renderer.getLineHeight(nameFont);
    renderer.drawText(nameFont, s + (boxW - iw) / 2, ry + (h - lh) / 2, init, !now, EpdFontFamily::BOLD);
    const char* tag = e.out ? tr(STR_STORY_OUT_TAG) : now ? tr(STR_STORY_TURNS_NOW) : "";
    const int tagW = tag[0] ? renderer.getTextWidth(SMALL_FONT_ID, tag) : 0;
    const int nx = s + boxW + 14;
    const std::string name = renderer.truncatedText(nameFont, e.name, width - s - nx - 14 - (tagW ? tagW + 26 : 0));
    renderer.drawText(nameFont, nx, ry + (h - lh) / 2, name.c_str(), !now);
    if (now) {
      const int th = smallH + 4;
      renderer.fillRoundedRect(width - s - tagW - 26, ry + (h - th) / 2, tagW + 16, th, 5, Color::White);
      renderer.drawText(SMALL_FONT_ID, width - s - tagW - 18, ry + (h - smallH) / 2, tag);
    } else if (e.out) {
      // Out: struck through, and said.
      renderer.fillRect(nx, ry + h / 2, renderer.getTextWidth(nameFont, name.c_str()), 2, true);
      renderer.drawText(SMALL_FONT_ID, width - s - tagW - 18, ry + (h - smallH) / 2, tag);
    }
    rows[i] = {s, ry, inner, h};
  }

  // The list's own keys; Restart only once there is a fight to restart. Each is
  // as wide as its words ask, with the same room around them.
  Act acts[3];
  const char* labels[3];
  int n = 0;
  if (t.n < turns::kMaxEntries) acts[n] = Add, labels[n++] = tr(STR_STORY_ADD);
  if (started) acts[n] = Restart, labels[n++] = tr(STR_STORY_RESTART);
  acts[n] = Clear, labels[n++] = tr(STR_STORY_REMOVE_ALL);
  int widths[3];
  int pad = inner - (n - 1) * 8;
  for (int i = 0; i < n; ++i) pad -= widths[i] = renderer.getTextWidth(UI_10_FONT_ID, labels[i], EpdFontFamily::BOLD);
  int kx = s;
  for (int i = 0; i < n; ++i) {
    const int kw = i == n - 1 ? s + inner - kx : widths[i] + pad / n;
    const bool sure = armed == acts[i];
    buttons[acts[i]] =
        story::drawButton(renderer, kx, actTop, kw, 48, sure ? tr(STR_STORY_SURE) : labels[i], sure, UI_10_FONT_ID);
    kx += kw + 8;
  }

  // The turn: one big key to start, then the turn before and the next.
  if (!started) {
    buttons[Next] = story::drawButton(renderer, s, turnTop, inner, 60, tr(STR_STORY_START_FIGHT), true);
  } else {
    const int pw = 128;
    buttons[Prev] = story::drawButton(renderer, s, turnTop, pw, 60, tr(STR_STORY_PREVIOUS_TURN), false, UI_10_FONT_ID);
    buttons[Next] =
        story::drawButton(renderer, s + pw + 12, turnTop, inner - pw - 12, 60, tr(STR_STORY_NEXT_TURN), true);
  }
}

// One person: their initiative, large, and everything that can change.
void TurnsActivity::renderPerson(int y) {
  const int width = renderer.getScreenWidth();
  const int s = story::side();
  const int inner = width - 2 * s;
  const turns::Entry& e = t.e[selected];
  const int smallH = renderer.getLineHeight(SMALL_FONT_ID);
  y += 8;
  renderer.drawText(SMALL_FONT_ID, s, y, tr(STR_STORY_INITIATIVE));
  y += smallH + 8;
  constexpr int kStepper = 100;
  buttons[Minus] = story::drawButton(renderer, s, y, kStepper, kStepper, "-", false, toybox::kDisplayFontId);
  buttons[Plus] =
      story::drawButton(renderer, width - s - kStepper, y, kStepper, kStepper, "+", false, toybox::kDisplayFontId);
  char init[12];
  std::snprintf(init, sizeof(init), "%d", e.init);
  const int iw = renderer.getTextWidth(toybox::kHugeFontId, init);
  renderer.drawText(toybox::kHugeFontId, (width - iw) / 2,
                    y + (kStepper - renderer.getLineHeight(toybox::kHugeFontId)) / 2, init);
  y += kStepper + 12;
  constexpr int kKeyH = 56;
  buttons[Roll] = story::drawButton(renderer, s, y, inner, kKeyH, tr(STR_STORY_ROLL_D20));
  y += kKeyH + 34;
  buttons[Rename] = story::drawButton(renderer, s, y, inner, kKeyH, tr(STR_STORY_RENAME));
  y += kKeyH + 10;
  buttons[Out] =
      story::drawButton(renderer, s, y, inner, kKeyH, e.out ? tr(STR_STORY_BRING_IN) : tr(STR_STORY_PUT_OUT));
  y += kKeyH + 4;
  if (!e.out) {
    const char* hint = tr(STR_STORY_OUT_HINT);
    renderer.drawText(SMALL_FONT_ID, (width - renderer.getTextWidth(SMALL_FONT_ID, hint)) / 2, y, hint);
  }
  y += smallH + 10;
  buttons[Remove] = story::drawButton(renderer, s, y, inner, kKeyH, tr(STR_STORY_REMOVE_ONE));
  buttons[Done] =
      story::drawButton(renderer, s, renderer.getScreenHeight() - 24 - 60, inner, 60, tr(STR_STORY_PERSON_DONE), true);
}
