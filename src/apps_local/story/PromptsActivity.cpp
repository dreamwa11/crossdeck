#include "PromptsActivity.h"

#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "../Shelf.h"
#include "../deck/DeckDraw.h"
#include "../ui/ToyboxFonts.h"
#include "../ui/ToyboxSeed.h"
#include "MappedInputManager.h"
#include "fontIds.h"

namespace {

constexpr char kDir[] = "/prompts";
constexpr char kPlacesPath[] = "/.crosspoint/prompts.cfg";
constexpr int kPlacesBytes = prompts::kMaxDecks * (prompts::kNameBytes + 32) + prompts::kNameBytes + 16;

bool endsWithTxt(const char* name) {
  const size_t n = std::strlen(name);
  if (n < 5) return false;
  const char* e = name + n - 4;
  return (e[0] == '.') && (e[1] == 't' || e[1] == 'T') && (e[2] == 'x' || e[2] == 'X') && (e[3] == 't' || e[3] == 'T');
}

// "Getting started.txt" reads "Getting started".
std::string shown(const std::string& file) {
  return endsWithTxt(file.c_str()) ? file.substr(0, file.size() - 4) : file;
}

std::string pathOf(const std::string& file) { return std::string(kDir) + "/" + file; }

}  // namespace

std::unique_ptr<Activity> PromptsActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<PromptsActivity>(renderer, mappedInput);
}

void PromptsActivity::status(char* line, const size_t lineSize, char* sub, const size_t subSize) {
  line[0] = '\0';
  sub[0] = '\0';
  auto buffer = makeUniqueNoThrow<char[]>(kPlacesBytes);
  auto places = makeUniqueNoThrow<prompts::Places>();
  if (!buffer || !places) return;
  if (!story::readFile(kPlacesPath, buffer.get(), kPlacesBytes)) {
    std::snprintf(line, lineSize, "%s", tr(STR_STORY_PROMPTS_NONE));
    return;
  }
  prompts::parsePlaces(buffer.get(), *places);
  if (!places->last[0]) {
    std::snprintf(line, lineSize, "%s", tr(STR_STORY_PROMPTS_NONE));
    return;
  }
  std::snprintf(line, lineSize, "%s", shown(places->last).c_str());
  const prompts::Place* p = prompts::findPlace(*places, places->last);
  if (p && p->pos >= 0) {
    std::snprintf(sub, subSize, tr(STR_STORY_PROMPT_N), p->pos + 1);
  } else {
    std::snprintf(sub, subSize, "%s", tr(STR_STORY_NOT_STARTED));
  }
}

void PromptsActivity::onEnter() {
  Activity::onEnter();
  toybox::ensureFonts(renderer);
  auto buffer = makeUniqueNoThrow<char[]>(kPlacesBytes);
  if (buffer && story::readFile(kPlacesPath, buffer.get(), kPlacesBytes)) prompts::parsePlaces(buffer.get(), places);
  scan();
  // The deck read last opens first; Back goes to the list.
  if (places.last[0] && std::find(files.begin(), files.end(), std::string(places.last)) != files.end()) {
    openDeck(places.last);
  }
  requestUpdate();
}

void PromptsActivity::onExit() {
  closeDeck();
  files.clear();
  files.shrink_to_fit();
  Activity::onExit();
}

// The .txt files in /prompts, A to Z. An empty or missing folder gets the
// example deck, so there is always something to open and the format shows.
void PromptsActivity::scan() {
  files.clear();
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  if (!Storage.exists(kDir)) Storage.mkdir(kDir);
  for (int attempt = 0; attempt < 2; ++attempt) {
    auto dir = Storage.open(kDir);
    if (dir && dir.isDirectory()) {
      char name[prompts::kNameBytes + 8];
      files.reserve(16);
      for (auto entry = dir.openNextFile(); entry && files.size() < 64; entry = dir.openNextFile()) {
        if (entry.isDirectory()) continue;
        entry.getName(name, sizeof(name));
        if (name[0] == '.' || !endsWithTxt(name) || std::strlen(name) >= prompts::kNameBytes) continue;
        files.emplace_back(name);
      }
    }
    if (!files.empty() || attempt > 0) break;
    story::writeFile(pathOf(prompts::kExampleName).c_str(), prompts::kExampleDeck);
  }
#endif
  std::sort(files.begin(), files.end(),
            [](const std::string& a, const std::string& b) { return strcasecmp(a.c_str(), b.c_str()) < 0; });
}

bool PromptsActivity::openDeck(const std::string& name) {
  closeDeck();
  text = makeUniqueNoThrow<char[]>(prompts::kFileBytes + 1);
  deck = makeUniqueNoThrow<prompts::Deck>();
  order = makeUniqueNoThrow<uint16_t[]>(prompts::kMaxPrompts);
  if (!text || !deck || !order) {
    LOG_ERR("PROMPTS", "OOM opening a deck");
    closeDeck();
    return false;
  }
  if (!story::readFile(pathOf(name).c_str(), text.get(), prompts::kFileBytes + 1)) {
    LOG_ERR("PROMPTS", "Could not read %s", name.c_str());
    closeDeck();
    return false;
  }
  prompts::parse(text.get(), *deck);
  openName = name;
  std::snprintf(places.last, sizeof(places.last), "%s", name.c_str());
  prompts::Place& p = place();
  if (p.pos >= deck->count) p.pos = static_cast<int16_t>(deck->count);  // the file got shorter
  prompts::dealOrder(p, deck->count, order.get());
  savePlaces();
  return true;
}

void PromptsActivity::closeDeck() {
  text.reset();
  deck.reset();
  order.reset();
  openName.clear();
}

prompts::Place& PromptsActivity::place() { return prompts::placeFor(places, openName.c_str()); }

void PromptsActivity::savePlaces() {
  auto buffer = makeUniqueNoThrow<char[]>(kPlacesBytes);
  if (!buffer) return;
  if (prompts::serialize(places, buffer.get(), kPlacesBytes) >= 0) story::writeFile(kPlacesPath, buffer.get());
}

// Next or back one. Past the last prompt is the end of the deck (pos ==
// count); before the first is the cover (pos == -1).
void PromptsActivity::step(const int delta) {
  if (!deck) return;
  prompts::Place& p = place();
  const int next = std::clamp(p.pos + delta, -1, deck->count);
  if (next == p.pos) return;
  p.pos = static_cast<int16_t>(next);
  savePlaces();
  requestUpdate();
}

void PromptsActivity::toggleShuffle() {
  if (!deck) return;
  prompts::Place& p = place();
  p.shuffled = !p.shuffled;
  p.seed = toybox::seed() | 1u;
  p.pos = -1;
  prompts::dealOrder(p, deck->count, order.get());
  savePlaces();
  requestUpdate();
}

void PromptsActivity::restart() {
  if (!deck) return;
  prompts::Place& p = place();
  if (p.shuffled) {
    p.seed = toybox::seed() | 1u;
    prompts::dealOrder(p, deck->count, order.get());
  }
  p.pos = -1;
  savePlaces();
  requestUpdate();
}

void PromptsActivity::loop() {
  using Button = MappedInputManager::Button;
  const bool onDeck = static_cast<bool>(deck);

  if (mappedInput.wasReleased(Button::Back)) {
    if (onDeck) {
      closeDeck();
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
      if (onDeck) {
        closeDeck();
        requestUpdate();
      } else {
        shelf::leave(renderer, mappedInput);
      }
      return;
    }
    if (onDeck) {
      if (nextButton.has(x, y) || card.has(x, y)) {
        step(1);
      } else if (prevButton.has(x, y)) {
        step(-1);
      } else if (shuffleButton.has(x, y)) {
        toggleShuffle();
      } else if (restartButton.has(x, y)) {
        restart();
      }
      return;
    }
    for (int i = 0; i < kRowsPerPage; ++i) {
      if (rows[i].has(x, y)) {
        const int index = listPage * kRowsPerPage + i;
        if (index < static_cast<int>(files.size()) && openDeck(files[index])) requestUpdate();
        return;
      }
    }
    if (pageButton.has(x, y)) {
      const int pages = std::max(1, (static_cast<int>(files.size()) + kRowsPerPage - 1) / kRowsPerPage);
      listPage = (listPage + 1) % pages;
      requestUpdate();
    }
    return;
  }

  if (onDeck) {
    const auto swipe = mappedInput.wasSwipe();
    if (mappedInput.wasReleased(Button::Down) || mappedInput.wasReleased(Button::Right) ||
        mappedInput.wasReleased(Button::Confirm) || swipe == MappedInputManager::SwipeDir::Left) {
      step(1);
    } else if (mappedInput.wasReleased(Button::Up) || mappedInput.wasReleased(Button::Left) ||
               swipe == MappedInputManager::SwipeDir::Right) {
      step(-1);
    }
    return;
  }
  const int pages = std::max(1, (static_cast<int>(files.size()) + kRowsPerPage - 1) / kRowsPerPage);
  if (mappedInput.wasReleased(Button::Down)) {
    listPage = (listPage + 1) % pages;
    requestUpdate();
  } else if (mappedInput.wasReleased(Button::Up)) {
    listPage = (listPage + pages - 1) % pages;
    requestUpdate();
  } else if (mappedInput.wasReleased(Button::Confirm) && listPage * kRowsPerPage < static_cast<int>(files.size())) {
    if (openDeck(files[listPage * kRowsPerPage])) requestUpdate();
  }
}

void PromptsActivity::render(RenderLock&&) {
  renderer.clearScreen();
  if (deck) {
    renderDeck();
  } else {
    renderList();
  }
  renderer.displayBuffer();
}

void PromptsActivity::renderList() {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const int s = story::side();
  int y = story::drawTitle(renderer, tr(STR_STORY_PROMPTS), back);
  for (auto& r : rows) r = {};
  pageButton = {};

  const int pages = std::max(1, (static_cast<int>(files.size()) + kRowsPerPage - 1) / kRowsPerPage);
  listPage = std::min(listPage, pages - 1);
  const int rowH = 84;
  const int nameH = renderer.getLineHeight(UI_12_FONT_ID);
  const int subH = renderer.getLineHeight(UI_10_FONT_ID);
  if (files.empty()) {
    story::drawWrapped(renderer, UI_12_FONT_ID, s, y + 40, width - 2 * s, 200, tr(STR_STORY_PROMPTS_EMPTY), 5);
  }
  for (int i = 0; i < kRowsPerPage; ++i) {
    const int index = listPage * kRowsPerPage + i;
    if (index >= static_cast<int>(files.size())) break;
    const std::string& f = files[index];
    const bool last = f == places.last;
    deck::drawCard(renderer, Rect{s, y, width - 2 * s, rowH - 10}, nullptr, false);
    const int ty = y + (rowH - 10 - nameH - subH) / 2;
    story::drawFitted(renderer, UI_12_FONT_ID, s + 18, ty, width - 2 * s - 36, shown(f).c_str(), true, true);
    char sub[48];
    const prompts::Place* p = prompts::findPlace(places, f.c_str());
    if (p && p->pos >= 0) {
      std::snprintf(sub, sizeof(sub), tr(STR_STORY_PROMPT_N), p->pos + 1);
    } else {
      std::snprintf(sub, sizeof(sub), "%s", tr(STR_STORY_NOT_STARTED));
    }
    if (p && p->shuffled) {
      const size_t used = std::strlen(sub);
      std::snprintf(sub + used, sizeof(sub) - used, "  \xC2\xB7  %s", tr(STR_STORY_SHUFFLED));
    }
    renderer.drawText(UI_10_FONT_ID, s + 18, ty + nameH, sub);
    if (last) renderer.fillRect(s + 6, y + 14, 4, rowH - 38, true);  // the one read last
    rows[i] = {s, y, width - 2 * s, rowH - 10};
    y += rowH;
  }

  // The folder, and paging when there is more than one page.
  const int footY = height - 76;
  story::drawWrapped(renderer, SMALL_FONT_ID, s, footY, width - 2 * s - (pages > 1 ? 110 : 0), 44,
                     tr(STR_STORY_PROMPTS_HINT), 2);
  if (pages > 1) {
    char label[16];
    std::snprintf(label, sizeof(label), "%d / %d", listPage + 1, pages);
    pageButton = story::drawButton(renderer, width - s - 100, footY, 100, 44, label);
  }
}

void PromptsActivity::renderDeck() {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const int s = story::side();
  int y = story::drawTitle(renderer, shown(openName).c_str(), back);
  const prompts::Place& p = place();
  const int count = deck->count;

  // Where you are: the section on the left, the count on the right.
  char where[32];
  if (p.pos >= 0 && p.pos < count) {
    std::snprintf(where, sizeof(where), "%d / %d", p.pos + 1, count);
  } else {
    std::snprintf(where, sizeof(where), tr(STR_STORY_N_PROMPTS), count);
  }
  const int whereW = renderer.getTextWidth(UI_10_FONT_ID, where);
  renderer.drawText(UI_10_FONT_ID, width - s - whereW, y + 4, where);
  const int shownPrompt = p.pos >= 0 && p.pos < count ? order[p.pos] : -1;
  if (shownPrompt >= 0 && deck->section[shownPrompt] >= 0) {
    char upper[48];
    std::snprintf(upper, sizeof(upper), "%s", deck->sections[deck->section[shownPrompt]]);
    for (char* c = upper; *c; ++c)
      if (*c >= 'a' && *c <= 'z') *c = static_cast<char>(*c - 'a' + 'A');
    const std::string cut = renderer.truncatedText(SMALL_FONT_ID, upper, width - 2 * s - whereW - 16);
    deck::drawLabel(renderer, s, y + 8, cut.c_str());
  } else if (p.shuffled) {
    deck::drawLabel(renderer, s, y + 8, tr(STR_STORY_SHUFFLED_CAPS));
  }
  y += 40;

  // The card.
  const int buttonsTop = height - 2 * 60 - 24;
  const Rect c{s, y, width - 2 * s, buttonsTop - 16 - y};
  deck::drawCard(renderer, c, nullptr, false);
  card = {c.x, c.y, c.width, c.height};
  const int pad = 34;
  if (count == 0) {
    story::drawWrapped(renderer, UI_12_FONT_ID, c.x + pad, c.y + pad, c.width - 2 * pad, c.height - 2 * pad,
                       tr(STR_STORY_DECK_EMPTY), 8);
  } else if (shownPrompt >= 0) {
    // The reading face, stepping down when a long prompt will not fit.
    const int fonts[] = {toybox::kReadingFontId, toybox::kReadingSmallFontId, UI_12_FONT_ID};
    const char* textNow = deck->prompt[shownPrompt];
    int font = fonts[2];
    for (const int f : fonts) {
      const int lh = renderer.getLineHeight(f);
      const int maxLines = std::max(1, (c.height - 2 * pad) / lh);
      const auto lines = renderer.wrappedText(f, textNow, c.width - 2 * pad, maxLines + 1);
      if (static_cast<int>(lines.size()) <= maxLines) {
        font = f;
        break;
      }
    }
    story::drawWrapped(renderer, font, c.x + pad, c.y + pad, c.width - 2 * pad, c.height - 2 * pad, textNow, 20);
  } else {
    // The cover, before the first prompt; the end, after the last.
    const bool end = p.pos >= count;
    const int titleFont = toybox::kDisplayFontId;
    const int th = renderer.getLineHeight(titleFont);
    story::drawWrapped(renderer, titleFont, c.x + pad, c.y + c.height / 2 - 2 * th - 10, c.width - 2 * pad, 2 * th,
                       end ? tr(STR_STORY_DECK_END) : shown(openName).c_str(), 2);
    story::drawWrapped(renderer, UI_12_FONT_ID, c.x + pad, c.y + c.height / 2 + 6, c.width - 2 * pad, 80,
                       end ? tr(STR_STORY_DECK_END_HINT) : tr(STR_STORY_DECK_TAP), 3);
  }

  // Back one, next; then shuffle and start over.
  const int bw = (width - 2 * s - 12) / 2;
  prevButton = story::drawButton(renderer, s, buttonsTop, bw, 56, tr(STR_STORY_PREVIOUS));
  nextButton = story::drawButton(renderer, s + bw + 12, buttonsTop, bw, 56, tr(STR_STORY_NEXT), true);
  shuffleButton = story::drawButton(renderer, s, buttonsTop + 68, bw, 52,
                                    p.shuffled ? tr(STR_STORY_IN_ORDER) : tr(STR_STORY_SHUFFLE));
  restartButton = story::drawButton(renderer, s + bw + 12, buttonsTop + 68, bw, 52, tr(STR_STORY_START_OVER));
}
