#include "PatienceKit.h"

#include <FreeInkUIIcon.h>

#include <cstdio>
#include <cstring>

#include "PatienceArt.h"

namespace pk {

namespace {

const fui::Paint kBlack = fui::Paint::solid(fui::Color::Black);
const fui::Paint kWhite = fui::Paint::solid(fui::Color::White);
const fui::Paint kGrey = fui::Paint::dither(fui::Color::DarkGray);
const fui::Paint kLight = fui::Paint::dither(fui::Color::LightGray);
constexpr fui::FontId kTextSlot = 3;
FontBinder* gFonts = nullptr;

const toybox::CutMetrics& cutOf(const Face f) {
  switch (f) {
    case Face::Tile:
      return toybox::kTileCut;
    case Face::Button:
      return toybox::kButtonCut;
    case Face::Ui:
      return toybox::kUiCut;
    case Face::Display:
      return toybox::kDisplayCut;
    case Face::Large:
      return toybox::kLargeCut;
    case Face::Huge:
    default:
      return toybox::kHugeCut;
  }
}

fui::TextStyle face(const Face f, const fui::TextAlign align = fui::TextAlign::Center, const bool paper = false) {
  if (gFonts) gFonts->bind(kTextSlot, f);
  fui::TextStyle t;
  t.font = kTextSlot;
  t.align = align;
  if (paper) t.color = fui::Color::White;
  return t;
}

void icon(toybox::Screen& screen, const fui::Rect& box, const freeink::Icon& art, const bool paper = false) {
  screen.target().bitmap(box, fui::bitmapFromIcon(art), fui::BitmapMode::Center, paper ? kWhite : kBlack);
}

const freeink::Icon& suitArt(const int s, const int px) {
  static const freeink::Icon* const kArt[4][3] = {
      {&icon_pk_spades_20, &icon_pk_spades_28, &icon_pk_spades_44},
      {&icon_pk_hearts_20, &icon_pk_hearts_28, &icon_pk_hearts_44},
      {&icon_pk_diamonds_20, &icon_pk_diamonds_28, &icon_pk_diamonds_44},
      {&icon_pk_clubs_20, &icon_pk_clubs_28, &icon_pk_clubs_44},
  };
  const int k = px >= 44 ? 2 : px >= 28 ? 1 : 0;
  return *kArt[s & 3][k];
}

}  // namespace

void useFonts(FontBinder* binder) { gFonts = binder; }

fui::Rect rect(const int x, const int y, const int w, const int h) {
  return fui::makeRect(static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(w),
                       static_cast<int16_t>(h));
}

void say(toybox::Screen& screen, const fui::Rect& box, const char* text, const Face f, const fui::TextAlign align,
         const bool paper) {
  screen.target().text(toybox::inkCentred(box, cutOf(f)), text, face(f, align, paper));
}

// Grey type: black words with every other pixel knocked back to white.
void sayGrey(toybox::Screen& screen, const fui::Rect& box, const char* text, const Face f,
             const fui::TextAlign align) {
  say(screen, box, text, f, align);
  for (int y = box.y; y < box.y + box.height; ++y)
    for (int x = box.x + (y & 1); x < box.x + box.width; x += 2) screen.target().fill(rect(x, y, 1, 1), kWhite);
}

int widthOf(toybox::Screen& screen, const char* text, const Face f) {
  const fui::TextStyle t = face(f);
  return screen.target().measureText(t.font, text, t).width;
}

Face fit(toybox::Screen& screen, const char* text, const int width, std::initializer_list<Face> faces) {
  Face last = Face::Tile;
  for (const Face f : faces) {
    last = f;
    if (widthOf(screen, text, f) <= width) return f;
  }
  return last;
}

int lines(toybox::Screen& screen, const fui::Rect& box, const char* text, const Face f, const int lineH,
          const int maxLines, const fui::TextAlign align, const bool draw) {
  char line[128];
  int n = 0;
  const char* p = text;
  while (*p && n < maxLines) {
    int len = 0;
    int fitLen = 0;
    while (true) {
      while (p[len] && p[len] != ' ' && p[len] != '\n') ++len;
      if (len >= static_cast<int>(sizeof(line))) break;
      std::memcpy(line, p, len);
      line[len] = '\0';
      if (fitLen && widthOf(screen, line, f) > box.width) break;
      fitLen = len;
      if (!p[len] || p[len] == '\n') break;
      ++len;
    }
    if (fitLen == 0) fitLen = len < static_cast<int>(sizeof(line)) ? len : static_cast<int>(sizeof(line)) - 1;
    std::memcpy(line, p, fitLen);
    line[fitLen] = '\0';
    if (draw) say(screen, rect(box.x, box.y + n * lineH, box.width, lineH), line, f, align);
    ++n;
    p += fitLen;
    if (*p == '\n') ++p;
    while (*p == ' ') ++p;
  }
  return n;
}

void message(toybox::Screen& screen, const fui::Rect& box, const char* text) {
  constexpr int kLineH = 27;
  const int max = box.height / kLineH;
  const int n = lines(screen, box, text, Face::Button, kLineH, max, fui::TextAlign::Left, false);
  lines(screen, rect(box.x, box.y + box.height - n * kLineH, box.width, n * kLineH), text, Face::Button, kLineH, max);
}

// A blank tap target; what it stands for is drawn over it afterwards.
void hotspot(toybox::Screen& screen, const fui::Rect& r, const fui::ActionId action, const int value) {
  fui::ButtonProps b;
  b.label = "";
  b.action = action;
  b.value = static_cast<int16_t>(value);
  b.styles = toybox::rowStyles();
  screen.button(b, r);
  screen.target().fill(r, kWhite);
}

void button(toybox::Screen& screen, const fui::Rect& r, const char* label, const fui::ActionId action,
            const bool solid, const int value) {
  hotspot(screen, r, action, value);
  screen.target().fill(r, solid ? kBlack : kWhite, 6);
  if (!solid) screen.target().stroke(r, kBlack, 2, 6);
  say(screen, r, label, fit(screen, label, r.width - 16, {Face::Ui, Face::Button}), fui::TextAlign::Center, solid);
}

void buttonOff(toybox::Screen& screen, const fui::Rect& r, const char* label) {
  screen.target().stroke(r, kGrey, 2, 6);
  sayGrey(screen, r, label, fit(screen, label, r.width - 16, {Face::Ui, Face::Button}));
}

void dashed(toybox::Screen& screen, const fui::Rect& r, const int t) {
  for (int x = r.x; x < r.x + r.width; x += 10) {
    const int w = x + 6 <= r.x + r.width ? 6 : r.x + r.width - x;
    screen.target().fill(rect(x, r.y, w, t), kBlack);
    screen.target().fill(rect(x, r.y + r.height - t, w, t), kBlack);
  }
  for (int y = r.y; y < r.y + r.height; y += 10) {
    const int h = y + 6 <= r.y + r.height ? 6 : r.y + r.height - y;
    screen.target().fill(rect(r.x, y, t, h), kBlack);
    screen.target().fill(rect(r.x + r.width - t, y, t, h), kBlack);
  }
}

void pill(toybox::Screen& screen, const int cx, const int y, const char* text, const bool solid) {
  const int w = widthOf(screen, text, Face::Button) + 20;
  const fui::Rect r = rect(cx - w / 2, y, w, 26);
  screen.target().fill(r, solid ? kBlack : kWhite, 13);
  screen.target().stroke(r, kBlack, 2, 13);
  say(screen, r, text, Face::Button, fui::TextAlign::Center, solid);
}

void topBar(toybox::Screen& screen, const char* title, const char* byline) {
  auto& t = screen.target();
  const int tw = widthOf(screen, title, Face::Ui);
  say(screen, rect(kM, 4, tw + 4, 34), title, Face::Ui, fui::TextAlign::Left);
  const int room = kW - kM - 38 - 10 - (kM + tw + 10);
  if (byline && widthOf(screen, byline, Face::Tile) <= room) {
    sayGrey(screen, rect(kM + tw + 10, 13, widthOf(screen, byline, Face::Tile) + 6, 22), byline, Face::Tile,
            fui::TextAlign::Left);
  }
  const fui::Rect burger = rect(kW - kM - 38, 2, 38, 37);
  hotspot(screen, rect(kW - 72, 0, 72, kTopH), ActionMenu);
  t.stroke(burger, kBlack, 2, 8);
  for (int k = 0; k < 3; ++k) t.fill(rect(burger.x + 10, burger.y + 11 + k * 7, 18, 2), kBlack);
  t.fill(rect(0, kTopH, kW, 2), kBlack);
}

void suit(toybox::Screen& screen, const fui::Rect& box, const int s, const int px, const bool paper) {
  icon(screen, box, suitArt(s, px), paper);
}

void cardFace(toybox::Screen& screen, const fui::Rect& r, const uint8_t id, const Ink ink, const bool bigSuit) {
  auto& t = screen.target();
  const bool picked = ink == Ink::Picked;
  t.fill(r, picked ? kBlack : kWhite, 6);
  if (ink == Ink::Dimmed) t.fill(rect(r.x + 2, r.y + 2, r.width - 4, r.height - 4), kLight, 5);
  t.stroke(r, kBlack, picked ? 3 : 2, 6);
  // Big cards get the Ui cut and 28px suits; small ones the Button cut and 20.
  const bool wide = r.width >= 90;
  const Face rf = wide ? Face::Ui : Face::Button;
  const int sp = wide ? 28 : 20;
  const int rh = wide ? 30 : 24;
  const char* rank = rankShort(rankOf(id));
  const int rw = widthOf(screen, rank, rf);
  const int pad = wide ? 8 : 5;
  if (ink == Ink::Dimmed) t.fill(rect(r.x + pad - 2, r.y + 4, rw + sp + 8, rh + 2), kWhite, 3);
  say(screen, rect(r.x + pad, r.y + 5, rw + 2, rh), rank, rf, fui::TextAlign::Left, picked);
  icon(screen, rect(r.x + pad + rw + 2, r.y + 5 + (rh - sp) / 2, sp, sp), suitArt(suitOf(id), sp), picked);
  if (!bigSuit) return;
  const int top = r.y + 8 + rh;
  const int room = r.y + r.height - 6 - top;
  const int big = room >= 48 && r.width >= 52 ? 44 : room >= 30 ? 28 : 0;
  if (big) icon(screen, rect(r.x, top, r.width, room), suitArt(suitOf(id), big), picked);
}

void cardBack(toybox::Screen& screen, const fui::Rect& r) {
  auto& t = screen.target();
  t.fill(r, kWhite, 6);
  t.stroke(r, kBlack, 2, 6);
  const fui::Rect inner = rect(r.x + 5, r.y + 5, r.width - 10, r.height - 10);
  t.fill(inner, kGrey, 4);
  t.stroke(inner, kBlack, 1, 4);
}

void cardSlot(toybox::Screen& screen, const fui::Rect& r) { dashed(screen, rect(r.x + 2, r.y + 2, r.width - 4, r.height - 4)); }

void buildMenu(toybox::Screen& screen, const MenuSpec& spec) {
  auto& t = screen.target();
  toybox::absoluteChrome(screen);
  sayGrey(screen, rect(0, 56, kW, 24), spec.kicker, Face::Button);
  const char* nl = std::strchr(spec.title, '\n');
  int y = 86;
  if (nl) {
    char first[32];
    const int n = static_cast<int>(nl - spec.title) < 31 ? static_cast<int>(nl - spec.title) : 31;
    std::memcpy(first, spec.title, n);
    first[n] = '\0';
    say(screen, rect(0, y, kW, 60), first, fit(screen, first, kW - 2 * kM, {Face::Large, Face::Display}));
    y += 60;
    say(screen, rect(0, y, kW, 60), nl + 1, fit(screen, nl + 1, kW - 2 * kM, {Face::Large, Face::Display}));
  } else {
    say(screen, rect(0, y, kW, 60), spec.title, fit(screen, spec.title, kW - 2 * kM, {Face::Large, Face::Display}));
  }
  y += 80;
  t.fill(rect(60, y, kW - 120, 2), kBlack);
  const int rowsTop = kH - kM - spec.nRows * 68 + 10;
  const int artTop = y + 20;
  const int artBottom = rowsTop - (spec.stats ? 50 : 20);
  if (spec.art && artBottom - artTop > 40) spec.art(screen, rect(kM, artTop, kW - 2 * kM, artBottom - artTop));
  if (spec.stats) say(screen, rect(0, artBottom + 8, kW, 24), spec.stats, Face::Button);
  int ry = rowsTop;
  for (int i = 0; i < spec.nRows; ++i) {
    const fui::Rect r = rect(kM, ry, kW - 2 * kM, 58);
    if (i == 0 && !spec.canContinue) {
      buttonOff(screen, r, spec.rows[i]);
    } else {
      const bool loud = i == 0 || (i == 1 && !spec.canContinue);
      button(screen, r, spec.rows[i], ActionMenuRow, loud, i);
    }
    ry += 68;
  }
}

void buildRules(toybox::Screen& screen, const RulesPage* pages, const int n, int page) {
  auto& t = screen.target();
  toybox::absoluteChrome(screen);
  page = page < 0 ? 0 : page >= n ? n - 1 : page;
  const RulesPage& p = pages[page];
  sayGrey(screen, rect(kM, 14, 300, 20), "HOW TO PLAY", Face::Button, fui::TextAlign::Left);
  char num[16];
  std::snprintf(num, sizeof(num), "%d / %d", page + 1, n);
  say(screen, rect(kW - kM - 100, 14, 100, 20), num, Face::Button, fui::TextAlign::Right);
  say(screen, rect(kM, 46, kW - 2 * kM, 44), p.title, Face::Display, fui::TextAlign::Left);
  t.fill(rect(kM, 96, kW - 2 * kM, 2), kBlack);
  char buf[700];
  std::snprintf(buf, sizeof(buf), "%s", p.body);
  int y = 112;
  char* para = buf;
  while (para && *para && y < 700) {
    char* next = std::strstr(para, "\n\n");
    if (next) {
      *next = '\0';
      next += 2;
    }
    const int k = lines(screen, rect(kM, y, kW - 2 * kM, 600), para, Face::Button, 30, 12);
    y += k * 30 + 18;
    para = next;
  }
  const int half = (kW - 2 * kM - 10) / 2;
  button(screen, rect(kM, kButtonsY, half, kButtonH), "BACK", ActionRulesBack, false);
  button(screen, rect(kW - kM - half, kButtonsY, half, kButtonH), page + 1 < n ? "NEXT" : "DONE", ActionRulesNext);
}

void buildEnding(toybox::Screen& screen, const EndSpec& spec) {
  auto& t = screen.target();
  toybox::absoluteChrome(screen);
  sayGrey(screen, rect(0, 60, kW, 24), spec.kicker, Face::Button);
  say(screen, rect(kM, 96, kW - 2 * kM, 64), spec.title, fit(screen, spec.title, kW - 2 * kM, {Face::Display, Face::Ui}));
  t.fill(rect(60, 176, kW - 120, 2), kBlack);
  if (spec.art) spec.art(screen, rect(kM, 200, kW - 2 * kM, 130));
  if (spec.line) say(screen, rect(0, 344, kW, 26), spec.line, Face::Button);
  if (spec.body) lines(screen, rect(kM + 20, 390, kW - 2 * kM - 40, 150), spec.body, Face::Button, 30, 5, fui::TextAlign::Center);
  const int half = (kW - 2 * kM - 10) / 2;
  button(screen, rect(kM, kButtonsY, half, kButtonH), "VIEW TABLE", ActionViewTable, false);
  button(screen, rect(kW - kM - half, kButtonsY, half, kButtonH), "NEW GAME", ActionNewGame);
}

}  // namespace pk
