// UFG_MODIFIED_NOTICE: UFG Football 2027 crash breadcrumbs, 2026-12-12.
// 2027.27: the game had no crash report at all, so every phone-only crash ("the app drops to the
// home screen") had to be guessed. The Android crash handler (project/jni/mobile_crash.cpp)
// writes the signal, the native stack and this note - the last thing the game said it was
// doing - into a file that the app offers to send on the next start.
#ifndef _HPP_FOOTBALL_ONTHEPITCH_CRASHNOTE
#define _HPP_FOOTBALL_ONTHEPITCH_CRASHNOTE

#include <cstdio>
#include <cstring>

namespace ufg {
namespace crash {

inline char note[256] = "start";

// Not synchronised on purpose: a torn note is still useful and the crash handler must never
// wait on a lock.
inline void Note(const char* text) {
  std::strncpy(note, text, sizeof(note) - 1);
  note[sizeof(note) - 1] = 0;
}

template <typename... Args>
inline void Notef(const char* format, Args... args) {
  char buffer[sizeof(note)];
  std::snprintf(buffer, sizeof(buffer), format, args...);
  Note(buffer);
}

}  // namespace crash
}  // namespace ufg

#endif
