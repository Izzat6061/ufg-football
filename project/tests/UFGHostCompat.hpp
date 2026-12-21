// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <ctime>
// Only the standalone Windows DB harness needs the POSIX spelling used by
// the engine's non-MSVC compatibility branch. Not part of Android builds.
inline std::tm* localtime_r(const std::time_t* value, std::tm* out) {
  const auto* p = std::localtime(value);
  if (!p)
    return nullptr;
  *out = *p;
  return out;
}
