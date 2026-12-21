// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
namespace ufg {
template <class Attempt>
bool CreateMobileContext(int quality, Attempt attempt) {
  if (quality >= 2) {
    if (attempt(4, true) || attempt(4, false))
      return true;
  }
  return attempt(0, true) || attempt(0, false);
}
}
