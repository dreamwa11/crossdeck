// Every word of the Meaning Tables, and a few thousand of Mythic's readings,
// written out: once from the tables compiled into CrossDeck, once from
// mythic.dat as the Dessen app reads it. test_mythic_file.sh compares the two.
#include <cstdio>

#include "../../src/apps_local/tabletop/Mythic.h"

namespace my = mythic;

#ifdef MYTHIC_WORDS_IN_FILE
namespace {
FILE* dat;
}
namespace mythic::text {
const char* word(int list, int roll) {
  static char ring[4][24];
  static int next;
  char* out = ring[next];
  next = (next + 1) % 4;
  unsigned char at[2];
  std::fseek(dat, (list * 100 + roll - 1) * 2, SEEK_SET);
  if (std::fread(at, 1, 2, dat) != 2) return "?";
  std::fseek(dat, 49 * 100 * 2 + at[0] + at[1] * 256, SEEK_SET);
  out[std::fread(out, 1, sizeof ring[0] - 1, dat)] = 0;
  return out;
}
}  // namespace mythic::text
#endif

namespace {
unsigned seed = 7;
int die(void*, int n) {
  seed = seed * 1103515245u + 12345u;
  return static_cast<int>((seed >> 8 & 0x3fffff) % static_cast<unsigned>(n));
}
// Both words of a pair the same number, 1 to 100 in turn.
int turn;
int in_turn(void*, int) { return turn; }
}  // namespace

int main(int argc, char** argv) {
#ifdef MYTHIC_WORDS_IN_FILE
  if (argc < 2 || !(dat = std::fopen(argv[1], "rb"))) return 2;
#endif
  (void)argc, (void)argv;
  static my::State s;
  const auto show = [] {
    char t[64], d[320];
    my::title(s.log[s.len - 1], t, sizeof t);
    my::detail(s.log[s.len - 1], d, sizeof d);
    std::printf("%s|%s\n", t, d);
  };
  for (int table = 0; table < my::kTables; ++table)
    for (turn = 0; turn < 100; ++turn) my::words(s, {nullptr, in_turn}, table), show();
  my::add(s, my::List::Characters, "The Marlowe Gang");
  for (int i = 0; i < 5000; ++i) my::event(s, {nullptr, die}), show();
}
