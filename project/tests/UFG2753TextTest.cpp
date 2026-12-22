// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-21; see MODIFICATIONS.md and NOTICE-UFG.md.
// 2027.53 text that leaves native code (project/jni/mobile_text.hpp).
#undef NDEBUG
#include "mobile_text.hpp"
#include <cassert>
#include <climits>
#include <cstdio>
#include <cstring>
int main() {
  char buffer[ufg::kIntTextSize];
  for (long v : {0L, 7L, -7L, 1234567890L, -1234567890L, LONG_MAX, LONG_MAX - 1, LONG_MIN,
                 LONG_MIN + 1, 4611686018427387904L, -4611686018427387904L}) {
    std::memset(buffer, 'x', sizeof(buffer));
    assert(std::string(ufg::IntText(v, buffer)) == std::to_string(v));
  }
  char path[16];
  std::memset(path, 'x', sizeof(path));
  ufg::CopyPath(path, "/data/long/path/that/does/not/fit");
  assert(std::strlen(path) == 15);
  ufg::CopyPath(path, "/a");
  assert(std::string(path) == "/a");
  for (size_t i = 2; i < sizeof(path); i++)
    assert(path[i] == 0);
  ufg::CopyPath(path, nullptr);
  assert(path[0] == 0);

  using ufg::ModifiedUtf8;
  assert(ModifiedUtf8("Izzatjon 10") == "Izzatjon 10" && ModifiedUtf8("").empty());
  assert(ModifiedUtf8("Гол! Ўзбекистон €") == "Гол! Ўзбекистон €");
  assert(ModifiedUtf8(std::string("a\0b", 3)) == "a\xC0\x80" "b");
  assert(ModifiedUtf8("\xF0\x9F\x98\x80") == "\xED\xA0\xBD\xED\xB8\x80");  // U+1F600
  assert(ModifiedUtf8("ab\xD0") == "ab?");              // a letter cut in half
  assert(ModifiedUtf8("\xFF" "a\x80" "b") == "?a?b");
  assert(ModifiedUtf8("\xC0\xAF") == "?" && ModifiedUtf8("\xF5\x80\x80\x80z") == "?z");
  assert(ModifiedUtf8("\xE2\x82") == "?" && ModifiedUtf8("\xE0\x80\x80") == "?");
  std::puts("PASS native text: LONG_MIN, repeated crash path, modified UTF-8");
}
