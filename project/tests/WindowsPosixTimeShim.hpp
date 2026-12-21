#pragma once
// Host-test compatibility for MinGW/libc++; Android uses its real POSIX CRT.
#if defined(_WIN32) && !defined(_MSC_VER)
#include <ctime>
inline std::tm* localtime_r(const std::time_t* timestamp, std::tm* result) {
  return localtime_s(result, timestamp) == 0 ? result : nullptr;
}
#endif
