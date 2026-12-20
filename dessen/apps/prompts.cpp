// Prompts: decks of writing or play prompts, CrossDeck's storytelling tool.
// A deck is a .txt file, one prompt a line ("## A heading" starts a section,
// "# a note" is never shown); they are dealt one at a time, in order or
// shuffled, and where you are in each deck is kept. The rules are CrossDeck's
// own PromptsCore.cpp, compiled in unchanged.
//
// The decks are the .txt files in /prompts on the card, the same folder
// CrossDeck's Prompts reads; where there is no such folder, the app's own.
// Either way, an empty one gets an example deck that explains the format.
//
// Touch: tap a deck to open it, the card for the next prompt. Buttons, as in
// Dice: Prev/Next move between the controls, Confirm presses; Back leaves,
// from a deck back to the list first (it is a screen pushed on the list).
#include <cstdio>
#include <cstring>

#include "ui.h"
// clang-format off
#include "../../src/apps_local/story/PromptsCore.h"
// clang-format on

namespace {

enum Kind : uint8_t { T_DECK, T_PAGE, T_PREV, T_NEXT, T_SHUFFLE, T_RESTART, T_CARD, T_KINDS };

// A deck file is read up to this much: the most this app has room for beside
// its code in Dessen's 64 KB (CrossDeck reads 48 KB). Longer files are cut at
// the last whole line.
constexpr int kTextBytes = 20 * 1024;
constexpr int kMaxFiles = prompts::kMaxDecks;

char dir[160];  // the deck folder, no trailing slash
int dir_len;
char app_dir[160];
int app_len;

char files[kMaxFiles][prompts::kNameBytes];
int nfiles;
int list_page;

prompts::Places places;
prompts::Deck deck;
char text[kTextBytes + 1];
uint16_t order[prompts::kMaxPrompts];
bool open;  // a deck is open (the reading screen)
char open_name[prompts::kNameBytes];
bool cut;  // the open deck's file was longer than kTextBytes

// ---- files ------------------------------------------------------------------------

int path_of(const char* folder, int folder_len, const char* name, char* out, int size) {
  return std::snprintf(out, size, "%.*s/%s", folder_len, folder, name);
}

bool ends_txt(const char* s, int n) {
  if (n < 5) return false;
  const char* e = s + n - 4;
  return e[0] == '.' && (e[1] | 0x20) == 't' && (e[2] | 0x20) == 'x' && (e[3] | 0x20) == 't';
}

int casecmp(const char* a, const char* b) {
  for (;; ++a, ++b) {
    const int ca = std::tolower(static_cast<unsigned char>(*a)), cb = std::tolower(static_cast<unsigned char>(*b));
    if (ca != cb || !ca) return ca - cb;
  }
}

// The .txt files of `folder`, A to Z. False when the folder cannot be read.
bool list(const char* folder, int folder_len) {
  static char names[4096];
  const int got = dsn_fs_list(folder, folder_len, names, sizeof names - 1);
  if (got < 0) return false;
  names[got] = 0;
  nfiles = 0;
  for (char* line = names; *line && nfiles < kMaxFiles;) {
    char* nl = std::strchr(line, '\n');
    const int n = nl ? static_cast<int>(nl - line) : static_cast<int>(std::strlen(line));
    if (n > 0 && line[0] != '.' && line[n - 1] != '/' && n < prompts::kNameBytes && ends_txt(line, n)) {
      std::memcpy(files[nfiles], line, n);
      files[nfiles][n] = 0;
      ++nfiles;
    }
    if (!nl) break;
    line = nl + 1;
  }
  for (int i = 1; i < nfiles; ++i)
    for (int j = i; j > 0 && casecmp(files[j - 1], files[j]) > 0; --j) {
      char t[prompts::kNameBytes];
      std::memcpy(t, files[j], sizeof t);
      std::memcpy(files[j], files[j - 1], sizeof t);
      std::memcpy(files[j - 1], t, sizeof t);
    }
  return true;
}

// /prompts if the card has it, else the app's own folder; the example deck
// when the folder has none.
void scan() {
  if (list("/prompts", 8)) {
    std::memcpy(dir, "/prompts", 9);
    dir_len = 8;
  } else {
    std::memcpy(dir, app_dir, app_len + 1);
    dir_len = app_len;
    list(dir, dir_len);
  }
  if (nfiles) return;
  char path[256];
  const int n = path_of(dir, dir_len, prompts::kExampleName, path, sizeof path);
  dsn_fs_write(path, n, prompts::kExampleDeck, static_cast<int>(std::strlen(prompts::kExampleDeck)));
  list(dir, dir_len);
}

char places_path[200];
int places_len;
char places_buf[prompts::kMaxDecks * (prompts::kNameBytes + 32) + prompts::kNameBytes + 16];

void save_places() {
  if (!places_len) return;
  const int n = prompts::serialize(places, places_buf, sizeof places_buf);
  if (n > 0) dsn_fs_write(places_path, places_len, places_buf, n);
}

void load_places() {
  app_len = dsn_fs_app_dir(app_dir, sizeof app_dir - 1);
  if (app_len <= 0) {
    app_len = 0;
    return;
  }
  app_dir[app_len] = 0;
  places_len = std::snprintf(places_path, sizeof places_path, "%s/places.cfg", app_dir);
  const int got = dsn_fs_read(places_path, places_len, places_buf, sizeof places_buf - 1);
  if (got <= 0) return;
  places_buf[got] = 0;
  prompts::parsePlaces(places_buf, places);
}

// "Getting started.txt" reads "Getting started".
void shown(const char* file, char* out, int size) {
  int n = static_cast<int>(std::strlen(file));
  if (ends_txt(file, n)) n -= 4;
  std::snprintf(out, size, "%.*s", n, file);
}

bool open_deck(const char* name) {
  char path[256];
  const int pn = path_of(dir, dir_len, name, path, sizeof path);
  const int got = dsn_fs_read_at(path, pn, 0, text, kTextBytes + 1);
  if (got < 0) return false;
  cut = got > kTextBytes;
  int n = got > kTextBytes ? kTextBytes : got;
  if (cut)
    while (n > 0 && text[n - 1] != '\n') --n;  // the last whole line
  text[n] = 0;
  deck = prompts::Deck{};
  prompts::parse(text, deck);
  std::snprintf(open_name, sizeof open_name, "%s", name);
  std::snprintf(places.last, sizeof places.last, "%s", name);
  prompts::Place& p = prompts::placeFor(places, open_name);
  if (p.pos > deck.count) p.pos = static_cast<int16_t>(deck.count);  // the file got shorter
  prompts::dealOrder(p, deck.count, order);
  save_places();
  open = true;
  return true;
}

prompts::Place& place() { return prompts::placeFor(places, open_name); }

// ---- the list ------------------------------------------------------------------------

void deck_status(const char* name, char* out, int size) {
  const prompts::Place* p = prompts::findPlace(places, name);
  int n = 0;
  if (p && p->pos >= 0)
    n = std::snprintf(out, size, "Prompt %d", p->pos + 1);
  else
    n = std::snprintf(out, size, "Not started");
  if (p && p->shuffled && n < size) std::snprintf(out + n, size - n, ", shuffled");
}

void paint_list() {
  ui::bar("Prompts");
  const int left = ui::GUTTER, width = ui::w - 2 * ui::GUTTER;
  const int top = ui::content_top();
  const char* hint = dir_len == 8 && !std::strncmp(dir, "/prompts", 8)
                         ? "Decks are .txt files in /prompts: one prompt a line, ## for a section, # for a note."
                         : "Decks are .txt files in this app's folder: one prompt a line, ## for a section, # for a "
                           "note.";
  const int hint_lines = ui::lines_for(hint, DSN_FONT_SMALL, 0, width);
  const int hint_h = (hint_lines < 3 ? hint_lines : 3) * ui::lh_small;
  const int rh = ui::lh_body + ui::lh_small + 16;
  // Pages, when the list is longer than the screen.
  int bottom = ui::h - ui::hint_h - ui::GUTTER - hint_h - ui::GUTTER;
  int per = (bottom - top + ui::GAP) / (rh + ui::GAP);
  if (per < 1) per = 1;
  const bool paged = nfiles > per;
  if (paged) {
    bottom = ui::line_y() - ui::GUTTER - hint_h - ui::GUTTER;
    per = (bottom - top + ui::GAP) / (rh + ui::GAP);
    if (per < 1) per = 1;
  }
  const int pages = (nfiles + per - 1) / per;
  if (list_page >= pages) list_page = 0;
  if (!nfiles)
    ui::paragraph(left, top + ui::lh_body, width, "No decks, and no room to write the example one.", DSN_FONT_BODY,
                  0, 3, DSN_ALIGN_CENTER);
  for (int k = 0; k < per; ++k) {
    const int i = list_page * per + k;
    if (i >= nfiles) break;
    const int y = top + k * (rh + ui::GAP);
    char name[prompts::kNameBytes], status[40];
    shown(files[i], name, sizeof name);
    deck_status(files[i], status, sizeof status);
    dsn_fill_round(left, y, width, rh, DSN_WHITE, 12, DSN_CORNERS_ALL);
    dsn_stroke(left, y, width, rh, DSN_BLACK, 2, 12, DSN_CORNERS_ALL);
    ui::text(left + ui::GUTTER, y + 8, width - 2 * ui::GUTTER, ui::lh_body, name, DSN_FONT_BODY, DSN_ALIGN_LEFT,
             DSN_TEXT_BOLD);
    ui::text(left + ui::GUTTER, y + 8 + ui::lh_body, width - 2 * ui::GUTTER, ui::lh_small, status, DSN_FONT_SMALL,
             DSN_ALIGN_LEFT, 0);
    ui::add_target(left, y, width, rh, T_DECK, i);
    ui::ring_if_focused(12);
    char report[160];
    int n = std::snprintf(report, sizeof report, "button\n%s", name);
    ui::add_prop(report, n, sizeof report, "status", status);
    ui::describe(left, y, width, rh, report);
  }
  ui::paragraph(left, bottom + ui::GUTTER, width, hint, DSN_FONT_SMALL, 0, 3);
  if (paged) {
    char label[24];
    std::snprintf(label, sizeof label, list_page + 1 < pages ? "Next Page (%d/%d)" : "First Page (%d/%d)",
                  list_page + 1, pages);
    const int pw = width > 360 ? 360 : width;
    ui::capsule((ui::w - pw) / 2, ui::line_y(), pw, ui::bar_h, label, T_PAGE, 0, false);
  }
}

// ---- a deck ------------------------------------------------------------------------

// The prompt in the biggest face it fits in, else cut.
void card_text(int x, int y, int cw, int chh, const char* s, int align) {
  static const int faces[] = {DSN_FONT_TITLE, DSN_FONT_BODY, DSN_FONT_SMALL};
  for (const int f : faces) {
    const int lh = dsn_line_height(f);
    const int max = chh / lh;
    if (max < 1) continue;
    if (ui::lines_for(s, f, 0, cw) <= max || f == DSN_FONT_SMALL) {
      const int lines = ui::lines_for(s, f, 0, cw);
      const int shown_h = (lines < max ? lines : max) * lh;
      ui::paragraph(x, y + (chh - shown_h) / 2, cw, s, f, 0, max, align);
      return;
    }
  }
}

void paint_deck() {
  const prompts::Place& p = place();
  const int count = deck.count;
  char name[prompts::kNameBytes], where[24];
  shown(open_name, name, sizeof name);
  if (p.pos >= 0 && p.pos < count)
    std::snprintf(where, sizeof where, "%d / %d", p.pos + 1, count);
  else
    std::snprintf(where, sizeof where, "%d prompts", count);
  ui::bar(name, nullptr, true);
  const int ww = ui::text_w(where, DSN_FONT_BODY, 0);
  ui::text(ui::bar_right() - ww, 8 + (ui::bar_h - ui::lh_body) / 2, ww, ui::lh_body, where, DSN_FONT_BODY,
           DSN_ALIGN_RIGHT, 0);

  const int left = ui::GUTTER, width = ui::w - 2 * ui::GUTTER;
  int y = ui::content_top();
  const int shown_prompt = p.pos >= 0 && p.pos < count ? order[p.pos] : -1;
  // The section over the card, or that the deck is shuffled.
  const char* label = shown_prompt >= 0 && deck.section[shown_prompt] >= 0 ? deck.sections[deck.section[shown_prompt]]
                      : p.shuffled                                         ? "Shuffled"
                                                                           : "";
  ui::text(left, y, width, ui::lh_small, label, DSN_FONT_SMALL, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
  y += ui::lh_small + ui::GAP;

  // Two rows of keys under the card: back one and next; shuffle and start over.
  const int row2 = ui::h - ui::hint_h - ui::GUTTER - ui::bar_h;
  const int row1 = row2 - ui::GAP - ui::bar_h;
  const int card_bottom = row1 - ui::GUTTER;
  const int ch = card_bottom - y;
  dsn_fill_round(left, y, width, ch, DSN_WHITE, 16, DSN_CORNERS_ALL);
  dsn_stroke(left, y, width, ch, DSN_BLACK, 2, 16, DSN_CORNERS_ALL);
  const int pad = ui::GUTTER + 12;
  const bool end = p.pos >= count;
  char report[220];
  if (count == 0) {
    card_text(left + pad, y + pad, width - 2 * pad, ch - 2 * pad,
              "This deck has no prompts yet. Each line of its file is one.", DSN_ALIGN_CENTER);
    std::snprintf(report, sizeof report, "card\nempty");
  } else if (shown_prompt >= 0) {
    card_text(left + pad, y + pad, width - 2 * pad, ch - 2 * pad, deck.prompt[shown_prompt], DSN_ALIGN_LEFT);
    int n = std::snprintf(report, sizeof report, "card\nprompt");
    n = ui::add_prop(report, n, sizeof report, "text", deck.prompt[shown_prompt]);
    if (deck.section[shown_prompt] >= 0)
      ui::add_prop(report, n, sizeof report, "section", deck.sections[deck.section[shown_prompt]]);
  } else {
    // The cover, before the first prompt; the end, after the last.
    const int th = 2 * ui::lh_title;
    ui::paragraph(left + pad, y + ch / 2 - th - 6, width - 2 * pad, end ? "The end" : name, DSN_FONT_TITLE,
                  DSN_TEXT_BOLD, 2, DSN_ALIGN_CENTER);
    ui::paragraph(left + pad, y + ch / 2 + 6, width - 2 * pad,
                  end ? "Every prompt has been dealt. Start over to deal again." : "Tap the card for the first prompt.",
                  DSN_FONT_BODY, 0, 3, DSN_ALIGN_CENTER);
    std::snprintf(report, sizeof report, "card\n%s", end ? "end" : "cover");
  }
  if (cut && shown_prompt < 0)
    ui::text(left + pad, y + ch - pad, width - 2 * pad, ui::lh_small, "Only the start of a long file is read.",
             DSN_FONT_SMALL, DSN_ALIGN_CENTER, 0);
  ui::describe(left, y, width, ch, report);
  if (count > 0 && !end) ui::add_target(left, y, width, ch, T_CARD, 0, false);

  const int bw = (width - ui::GAP) / 2;
  ui::capsule(left, row1, bw, ui::bar_h, "Back One", T_PREV, 0, false, p.pos >= 0, "Back One Prompt");
  ui::capsule(left + bw + ui::GAP, row1, bw, ui::bar_h, "Next", T_NEXT, 0, true, count > 0 && !end, "Next Prompt");
  ui::capsule(left, row2, bw, ui::bar_h, p.shuffled ? "In Order" : "Shuffle", T_SHUFFLE, 0, false, count > 0,
              p.shuffled ? "Deal in Order" : "Shuffle the Deck");
  ui::capsule(left + bw + ui::GAP, row2, bw, ui::bar_h, "Start Over", T_RESTART, 0, false, count > 0 && p.pos >= 0);
}

// ---- moves and the loop ------------------------------------------------------------------

void step(int delta) {
  prompts::Place& p = place();
  int next = p.pos + delta;
  if (next < -1) next = -1;
  if (next > deck.count) next = deck.count;
  if (next == p.pos) return;
  p.pos = static_cast<int16_t>(next);
  save_places();
}

void paint() { open ? paint_deck() : paint_list(); }

void start(int& kind, int& index) {
  if (open) {
    kind = T_NEXT, index = 0;
    return;
  }
  // The deck read last, else the first.
  kind = T_DECK, index = 0;
  for (int i = 0; i < nfiles; ++i)
    if (!std::strcmp(files[i], places.last)) index = i;
}

const char* confirm(int kind) {
  static const char* const kSay[T_KINDS] = {"Open", "Page", "Back One", "Next", "Shuffle", "Start Over", "Next"};
  return kind < T_KINDS ? kSay[kind] : kind == ui::BACK ? "Back" : "";
}

void press(const ui::Target& t) {
  switch (t.kind) {
    case T_DECK:
      if (open_deck(files[t.index])) ui::refocus();
      return;
    case T_PAGE:
      ++list_page;
      return;
    case ui::BACK:
      open = false;
      ui::refocus();
      return;
    case T_PREV:
      step(-1);
      return;
    case T_NEXT:
    case T_CARD:
      step(1);
      return;
    case T_SHUFFLE: {
      prompts::Place& p = place();
      p.shuffled = !p.shuffled;
      p.seed = dsn_random() | 1u;
      p.pos = -1;
      prompts::dealOrder(p, deck.count, order);
      save_places();
      return;
    }
    case T_RESTART: {
      prompts::Place& p = place();
      if (p.shuffled) {
        p.seed = dsn_random() | 1u;
        prompts::dealOrder(p, deck.count, order);
      }
      p.pos = -1;
      save_places();
      ui::refocus();
      return;
    }
  }
}

}  // namespace

int main() {
  ui::init();
  load_places();
  scan();
  ui::Screen screen = {paint, start, confirm, "Exit"};
  ui::frame(screen);
  for (;;) {
    ui::Input in;
    ui::Target t;
    const ui::Got got = ui::next_input(in, t);
    if (got == ui::Got::Nothing) continue;
    if (got == ui::Got::Input) {
      if (in == ui::Input::Back) {
        if (!open) return 0;
        open = false;  // a deck is pushed on the list: Back returns to it
        ui::refocus();
      } else {
        press(t);
      }
    }
    screen.back = open ? "Back" : "Exit";
    ui::frame(screen);
  }
}
