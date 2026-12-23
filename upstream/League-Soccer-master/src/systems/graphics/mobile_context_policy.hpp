// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
namespace ufg {
template <class Attempt>
bool CreateMobileContext(int quality, Attempt attempt) {
  // 2027.59: samples on the usual setting too - the players are drawn with SSAA on top of them.
  const int samples = quality >= 2 ? 4 : quality == 1 ? 2 : 0;
  if (samples && (attempt(samples, true) || attempt(samples, false)))
    return true;
  return attempt(0, true) || attempt(0, false);
}
}
