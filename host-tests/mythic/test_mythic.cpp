#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

#include "Mythic.h"

namespace my = mythic;

namespace {
int failures = 0;
#define CHECK(x)                                               \
  do {                                                         \
    if (!(x)) {                                                \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x); \
      ++failures;                                              \
    }                                                          \
  } while (0)

// Dice that come up as told, then ones; `asked` keeps the size of each.
struct Script {
  std::vector<int> faces;
  size_t at = 0;
  std::vector<int> asked;
};
int scripted(void* ctx, const int n) {
  Script& s = *static_cast<Script*>(ctx);
  s.asked.push_back(n);
  const int face = s.at < s.faces.size() ? s.faces[s.at++] : 1;
  return face - 1;
}
int random_(void* ctx, const int n) { return static_cast<int>((*static_cast<std::mt19937*>(ctx))() % n); }

using Say = void (*)(const my::Reading&, char*, int);
std::string text(const Say say, const my::Reading& r) {
  char out[320];
  say(r, out, sizeof(out));
  return out;
}
const my::Reading& last(const my::State& s) { return s.log[s.len - 1]; }

void fate() {
  // The book's own examples: 50/50 at Chaos 5 is 10 50 91.
  const auto said = [](const int odds, const int chaos, const int roll) {
    my::State s;
    s.chaos = static_cast<uint8_t>(chaos);
    Script d{{roll}, 0, {}};
    my::ask(s, {&d, scripted}, odds);
    return text(my::title, last(s));
  };
  CHECK(said(4, 5, 10) == "Exceptional Yes" && said(4, 5, 11) == "Yes" && said(4, 5, 50) == "Yes");
  CHECK(said(4, 5, 51) == "No" && said(4, 5, 90) == "No" && said(4, 5, 91) == "Exceptional No");
  // Likely at Chaos 3 is 35 in the book's worked example.
  CHECK(my::chanceOf(3, 3) == 35);
  // An x is never rolled.
  CHECK(said(8, 1, 1) == "Yes" && said(8, 1, 2) == "No" && said(0, 9, 99) == "Yes" && said(0, 9, 100) == "No");
  CHECK(said(0, 6, 100) == "Exceptional No");
  // Better odds and more chaos never make a yes less likely, and every
  // exceptional band is a fifth of its side, as the book says, give or take one.
  for (int o = 0; o < my::kOdds; ++o)
    for (int c = 1; c <= 9; ++c) {
      if (o) CHECK(my::chanceOf(o, c) <= my::chanceOf(o - 1, c));
      if (c > 1) CHECK(my::chanceOf(o, c) >= my::chanceOf(o, c - 1));
      int count[4] = {};
      for (int roll = 1; roll <= 100; ++roll) {
        const std::string t = said(o, c, roll);
        ++count[t == "Exceptional Yes" ? 0 : t == "Yes" ? 1 : t == "No" ? 2 : 3];
      }
      const int yes = my::chanceOf(o, c);
      CHECK(count[0] + count[1] == yes);
      CHECK(std::abs(count[0] * 5 - yes) <= 5 && std::abs(count[3] * 5 - (100 - yes)) <= 5);
    }
  // Doubles at the Chaos Factor or under, and only those, bring an event.
  for (int c = 1; c <= 9; ++c)
    for (int roll = 1; roll <= 100; ++roll) {
      my::State s;
      s.chaos = static_cast<uint8_t>(c);
      Script d{{roll}, 0, {}};
      my::ask(s, {&d, scripted}, 4);
      const bool want = roll < 100 && roll % 10 == roll / 10 && roll / 10 <= c;
      CHECK((last(s).focus != 0) == want);
    }
}

void scenes() {
  for (int c = 1; c <= 9; ++c)
    for (int roll = 1; roll <= 10; ++roll) {
      my::State s;
      s.chaos = static_cast<uint8_t>(c);
      Script d{{roll, 3}, 0, {}};
      my::scene(s, {&d, scripted});
      CHECK(text(my::title, last(s)) == (roll > c ? "Expected" : roll % 2 ? "Altered" : "Interrupted"));
      CHECK((last(s).focus != 0) == (roll <= c && roll % 2 == 0));
    }
  const auto altered = [](std::vector<int> faces) {
    my::State s;
    Script d{std::move(faces), 0, {}};
    my::scene(s, {&d, scripted});
    return text(my::body, last(s));
  };
  CHECK(altered({3, 6}).find("Stuck? Add An Object.") != std::string::npos);
  CHECK(altered({3, 7, 2, 5}).find("Stuck? Add A Character, and Remove An Object.") != std::string::npos);
  // The second undoes the first: ignored.
  CHECK(altered({3, 10, 1, 2}).find("Stuck? Remove A Character.") != std::string::npos);
}

void lists() {
  my::State s;
  const auto T = my::List::Threads;
  const auto C = my::List::Characters;
  // NPC Action with no characters is the Current Context.
  Script d{{33, 37, 78}, 0, {}};
  my::event(s, {&d, scripted});
  CHECK(text(my::title, last(s)) == "Current Context");
  CHECK(text(my::who, last(s)) == "NPC Action, but that list is empty");
  CHECK(text(my::meaning, last(s)) == "Divide / Project");

  CHECK(my::add(s, C, "  Tocky McAdams \n") == my::Added::Yes && std::strcmp(s.list[1][0], "Tocky McAdams") == 0);
  CHECK(my::add(s, C, "   ") == my::Added::Blank);
  for (const char* n : {"Bertha", "Jungle", "Dinosaurs", "Volcano", "Minga", "Survivor"}) my::add(s, C, n);
  // The book's example: seven names, so a d4 of 3 and a d10 of 1 is Minga.
  d = Script{{33, 3, 1, 1, 1}, 0, {}};
  my::event(s, {&d, scripted});
  CHECK((d.asked == std::vector<int>{100, 4, 10, 100, 100}));
  CHECK(text(my::who, last(s)) == "Minga" && last(s).line == 6);
  CHECK(text(my::detail, last(s)) == "Minga. Abandon / Advantage.");
  // An empty line in a section in use.
  d = Script{{33, 4, 9, 1, 1}, 0, {}};
  my::event(s, {&d, scripted});
  CHECK(last(s).line == 10 && text(my::who, last(s)) == "Line 10 is empty: choose, or roll again");
  // Threads roll on theirs, and one section takes no die.
  my::add(s, T, "Get off the island");
  d = Script{{70, 2, 1, 1}, 0, {}};
  my::event(s, {&d, scripted});
  CHECK((d.asked == std::vector<int>{100, 10, 100, 100}));
  CHECK(text(my::title, last(s)) == "Close A Thread" && text(my::who, last(s)) == "Get off the island");

  // A name comes up every time from the LISTS screen.
  std::mt19937 rng(1);
  for (int i = 0; i < 200; ++i) {
    CHECK(my::pickLine(s, {&rng, random_}, C));
    CHECK(last(s).who[0]);
  }
  // A gap is filled first; three copies and no more; a full list says so.
  my::remove(s, C, 1);
  CHECK(my::count(s, C) == 6 && my::add(s, C, "Minga") == my::Added::Yes && std::strcmp(s.list[1][1], "Minga") == 0);
  CHECK(my::add(s, C, "Minga") == my::Added::Yes && my::add(s, C, "Minga") == my::Added::Thrice);
  my::rename(s, C, 1, "Minga the lizard man");
  int renamed = 0;
  for (const auto& n : s.list[1]) renamed += std::strcmp(n, "Minga the lizard man") == 0;
  CHECK(renamed == 3);
  for (int i = 0; my::count(s, C) < my::kLines; ++i) CHECK(my::add(s, C, std::to_string(i).c_str()) == my::Added::Yes);
  CHECK(my::add(s, C, "one more") == my::Added::Full);
  d = Script{{33, 10, 10, 1, 1}, 0, {}};
  my::event(s, {&d, scripted});
  CHECK(d.asked[1] == 10 && last(s).line == 25);
  my::clearList(s, C);
  CHECK(my::count(s, C) == 0 && my::count(s, T) == 1 && !my::pickLine(s, {&rng, random_}, C));
  // A long name is cut between letters, not inside one.
  std::string odd(38, 'a');
  my::add(s, C, (odd + "\xC3\xA5rsta").c_str());
  CHECK(odd == s.list[1][0]);
}

void chaosAndLog() {
  my::State s;
  std::mt19937 rng(2);
  const my::Dice d{&rng, random_};
  for (int i = 0; i < 20; ++i) my::stepChaos(s, true);
  CHECK(s.chaos == 9 && s.len == 1 && text(my::title, last(s)) == "5 to 9");
  for (int i = 0; i < 4; ++i) my::stepChaos(s, false);
  CHECK(s.chaos == 5 && s.len == 0);
  my::stepChaos(s, false);
  my::readingLogged(s);
  my::stepChaos(s, false);
  CHECK(s.len == 2 && s.log[0].readings == 1 && s.log[1].readings == 0);
  for (int i = 0; i < 20; ++i) my::stepChaos(s, false);
  CHECK(s.chaos == 1 && !my::newest(s));
  my::again(s, d);
  CHECK(!my::newest(s));
  my::words(s, d, 17);
  my::stepChaos(s, true);
  CHECK(my::newest(s)->what == 17 && text(my::heading, *my::newest(s)) == "CHARACTER MOTIVATIONS");
  my::again(s, d);
  CHECK(last(s).kind == static_cast<uint8_t>(my::Kind::Words) && last(s).what == 17);
  for (int i = 0; i < 100; ++i) my::ask(s, d, i % 9);
  CHECK(s.len == my::kLog);
}

bool same(const my::State& a, const my::State& b) {
  std::vector<char> x(my::kSaveBytes);
  std::vector<char> y(my::kSaveBytes);
  return my::serialize(a, x.data(), my::kSaveBytes) > 0 && my::serialize(b, y.data(), my::kSaveBytes) > 0 &&
         std::strcmp(x.data(), y.data()) == 0;
}

void file() {
  std::mt19937 rng(3);
  const my::Dice d{&rng, random_};
  std::vector<char> save(my::kSaveBytes);
  for (int run = 0; run < 400; ++run) {
    my::State s;
    for (int i = 0; i < 120; ++i) switch (rng() % 9) {
        case 0:
        case 1:
          my::ask(s, d, static_cast<int>(rng() % 9));
          break;
        case 2:
          my::scene(s, d);
          break;
        case 3:
          my::event(s, d);
          break;
        case 4:
          my::words(s, d, static_cast<int>(rng() % my::kTables));
          break;
        case 5:
          my::stepChaos(s, rng() % 2);
          break;
        case 6:
          my::add(s, static_cast<my::List>(rng() % 2),
                  (std::string(rng() % 50, 'w') + std::to_string(rng() % 60)).c_str());
          break;
        case 7:
          my::pickLine(s, d, static_cast<my::List>(rng() % 2));
          break;
        default:
          rng() % 2 ? my::readingLogged(s) : my::rollLogged(s);
      }
    // Every word of every roll fits where the screens put it.
    for (int i = 0; i < s.len; ++i) {
      const my::Reading& r = s.log[i];
      CHECK(!text(my::heading, r).empty() && text(my::heading, r).size() < 48);
      CHECK(!text(my::title, r).empty() && text(my::title, r).size() < 64);
      CHECK(text(my::detail, r).size() < 300 && text(my::brief, r).size() < 100);
    }
    const int n = my::serialize(s, save.data(), my::kSaveBytes);
    CHECK(n > 0 && n == static_cast<int>(std::strlen(save.data())));
    my::State back;
    my::parse(save.data(), back);
    CHECK(same(s, back));
    // Damage: nothing it says may reach past a table (the sanitizer watches).
    for (int hit = 0; hit < 12; ++hit) save[rng() % n] = static_cast<char>(rng() % 255 + 1);
    save[rng() % n] = "0123456789\n "[rng() % 12];
    my::parse(save.data(), back);
    for (int i = 0; i < back.len; ++i)
      for (const Say say : {my::heading, my::title, my::detail, my::meta, my::brief}) text(say, back.log[i]);
  }
  // The fullest there can be still fits.
  my::State s;
  for (auto& list : s.list)
    for (auto& name : list) std::memset(name, 'W', my::kNameBytes - 1);
  for (int i = 0; i < my::kLog; ++i) my::pickLine(s, d, my::List::Characters);
  for (auto& r : s.log) r.readings = r.rolls = 255;
  CHECK(my::serialize(s, save.data(), my::kSaveBytes) > 0);
  my::State none;
  my::parse("", none);
  CHECK(none.chaos == 5 && none.len == 0);
}

void odds() {
  // The scenes and events over many rolls, against the book's own odds.
  my::State s;
  s.chaos = 6;
  std::mt19937 rng(4);
  int kinds[3] = {};
  int focus = 0;
  constexpr int kN = 200000;
  for (int i = 0; i < kN; ++i) {
    my::scene(s, {&rng, random_});
    const std::string t = text(my::title, last(s));
    ++kinds[t == "Expected" ? 0 : t == "Altered" ? 1 : 2];
    my::event(s, {&rng, random_});
    focus += last(s).focus >= 21 && last(s).focus <= 40;
  }
  const auto near = [](const int n, const double p) { return std::abs(n / double(kN) - p) < 0.006; };
  CHECK(near(kinds[0], 0.4) && near(kinds[1], 0.3) && near(kinds[2], 0.3) && near(focus, 0.2));
}
}  // namespace

int main() {
  fate();
  scenes();
  lists();
  chaosAndLog();
  file();
  odds();
  if (failures) return 1;
  std::printf("mythic: all checks passed\n");
  return 0;
}
