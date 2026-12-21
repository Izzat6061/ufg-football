// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-19.
// 2027.46: which of the owner's three squad bodies (tools/models/prepare_squad.py, the
// "Distinct3" set) a player without a model of his own wears - Marcus (dark skin) for about one
// in ten, Luka and Amir for about 45 in a hundred each. Stable per database ID;
// UFGRevealView.genericModel (Java, transfer-market stage) must give the same answer
// (UFGSquadBodyTest and UFGRevealModelTest check both against the same fixed IDs).
#pragma once

namespace ufg {
inline const char* SquadBodyFor(int databaseID) {
  unsigned h = unsigned(databaseID) * 2246822519u;
  h ^= h >> 15;
  const unsigned roll = h % 100;
  return roll < 10 ? "squad_marcus" : roll < 55 ? "squad_luka" : "squad_amir";
}
// The referee and the linesmen, by instance ID.
inline const char* OfficialBodyFor(int index) {
  return unsigned(index) % 2 ? "squad_amir" : "squad_luka";
}
}  // namespace ufg
