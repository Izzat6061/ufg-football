// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <cstdlib>
#include <cstring>
namespace ufg {
// 2027.62: whether the chip can take 4 samples a pixel at Full HD and still make 60 pictures a second.
// Every sample has to pass through the small memory of its tiles: the middle class (Adreno 6xx below
// 640, Mali-G5x, G68) then cuts the picture into twice as many tiles, and the frame is late before
// anything is drawn. An unknown name is given the benefit of the doubt.
inline bool CanTakeFourSamples(const char* renderer) {
  if (!renderer)
    return true;
  if (const char* adreno = std::strstr(renderer, "Adreno")) {
    while (*adreno && (*adreno < '0' || *adreno > '9'))
      ++adreno;
    const int model = std::atoi(adreno);
    return !model || model >= 640;
  }
  for (const char* weak : {"Mali-T", "Mali-G31", "Mali-G5", "Mali-G68", "PowerVR"})
    if (std::strstr(renderer, weak))
      return false;
  return true;
}
template <class Attempt>
bool CreateMobileContext(int quality, Attempt attempt) {
  // 2027.59: samples on the usual setting too - the players are drawn with SSAA on top of them.
  for (int samples = quality >= 2 ? 4 : quality == 1 ? 2 : 0; samples; samples = samples == 4 ? 2 : 0)
    if (attempt(samples, true) || attempt(samples, false))
      return true;
  return attempt(0, true) || attempt(0, false);
}
}
