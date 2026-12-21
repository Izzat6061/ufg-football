// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-19.
// 2027.46: players without their own model wear one of the three squad bodies; Marcus (dark
// skin) only for about one in ten (the owner: "use him rarely"). The fixed IDs below are also
// asserted for the Java twin UFGRevealView.genericModel (transfer-market stage) by
// UFGRevealModelTest.java, so match and market show the same body.
#include "onthepitch/squadbody.hpp"

#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

static void check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    std::exit(1);
  }
}

int main() {
  std::map<std::string, int> count;
  const int n = 20000;
  for (int id = 1; id <= n; id++) count[ufg::SquadBodyFor(id)]++;
  check(count.size() == 3, "all three bodies are used");
  const double marcus = double(count["squad_marcus"]) / n;
  check(marcus > .08 && marcus < .12, "Marcus for about one player in ten");
  for (const char* other : {"squad_luka", "squad_amir"}) {
    const double share = double(count[other]) / n;
    check(share > .42 && share < .48, "Luka and Amir about 45 in a hundred each");
  }
  const std::pair<int, const char*> fixed[] = {{0, "squad_marcus"}, {1, "squad_luka"},
                                               {3, "squad_amir"},   {12345, "squad_luka"},
                                               {-5, "squad_amir"},  {2000000, "squad_luka"}};
  for (const auto& f : fixed) check(std::string(ufg::SquadBodyFor(f.first)) == f.second, "fixed IDs (Java twin)");
  for (int i = -3; i < 30; i++) {
    const std::string official = ufg::OfficialBodyFor(i);
    check(official != "squad_marcus" && official.rfind("squad_", 0) == 0, "officials on a squad body");
  }
  std::printf("PASS squad bodies: marcus %.1f%%, luka %d, amir %d of %d\n", marcus * 100,
              count["squad_luka"], count["squad_amir"], n);
  return 0;
}
