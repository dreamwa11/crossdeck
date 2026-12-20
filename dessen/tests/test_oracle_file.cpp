// Prints a long run of oracle readings in every genre. Built twice -- once
// with the tables in the program, once reading their text from oracle.dat --
// and the two outputs must match (tests/test_oracle_file.sh).
#include <cstdio>

#include "../../src/apps_local/tabletop/TabletopCore.h"
#include "../../src/apps_local/tabletop/TabletopEngines.h"

#ifdef TABLETOP_ORACLE_TABLES
static FILE* dat;
int oracle_text_read(uint32_t offset, void* out, int n) {
  if (std::fseek(dat, offset, SEEK_SET) != 0) return -1;
  return static_cast<int>(std::fread(out, 1, n, dat));
}
#endif

using namespace tabletop;

static void show(const Reading& r) {
  char t[128], b[512], m[128], br[256];
  title(r, t, sizeof t);
  body(r, b, sizeof b);
  meta(r, m, sizeof m);
  brief(r, br, sizeof br);
  std::printf("%s|%s|%s|%s\n", t, b, m, br);
}

int main(int argc, char** argv) {
#ifdef TABLETOP_ORACLE_TABLES
  dat = std::fopen(argc > 1 ? argv[1] : "build/oracle.dat", "rb");
  if (!dat) return 2;
#else
  (void)argc, (void)argv;
#endif
  Oracle o;
  Rng rng;
  rng.seed(12345);
  for (int round = 0; round < 400; ++round) {
    for (int g = 0; g < kGenres; ++g) {
      o.genre = static_cast<Genre>(g);
      if (o.genre == Genre::OnePage) {
        for (int k = 0; k < kOpseKinds; ++k) show(consultOpse(o, rng, static_cast<Opse>(k), round % kOpseOdds));
      } else if (o.genre == Genre::Recluse) {
        for (int i = 0; i < kRecluseOdds; ++i) show(consultRecluse(o, rng, i));
      } else {
        for (int k = 0; k < kKinds; ++k) {
          o.odds = static_cast<Odds>(round % kOddsKinds);
          show(consult(o, rng, static_cast<Kind>(k)));
        }
      }
    }
  }
  return 0;
}
