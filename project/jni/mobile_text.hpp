// UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-21; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <cstddef>
#include <string>
// 2027.53: text that leaves native code. Pure functions, tested on the PC.
namespace ufg {
// JNI NewStringUTF takes "modified UTF-8": no byte 0, and characters above U+FFFF (emoji in a
// player's name) as two three-byte surrogates. Anything else is undefined there - CheckJNI aborts
// the app on it. Damaged bytes (a name cut in the middle of a letter) become '?'.
inline std::string ModifiedUtf8(const std::string& text) {
  std::string out;
  out.reserve(text.size() + 8);
  auto three = [&](unsigned c) {
    out += char(0xE0 | (c >> 12));
    out += char(0x80 | ((c >> 6) & 0x3F));
    out += char(0x80 | (c & 0x3F));
  };
  for (std::size_t i = 0; i < text.size();) {
    const unsigned char lead = static_cast<unsigned char>(text[i]);
    if (lead == 0) {
      out += "\xC0\x80";
      ++i;
      continue;
    }
    if (lead < 0x80) {
      out += char(lead);
      ++i;
      continue;
    }
    const int length = lead >= 0xC2 && lead <= 0xDF   ? 2
                       : lead >= 0xE0 && lead <= 0xEF ? 3
                       : lead >= 0xF0 && lead <= 0xF4 ? 4
                                                      : 0;
    unsigned code = length == 2 ? lead & 0x1F : length == 3 ? lead & 0x0F : lead & 0x07;
    bool valid = length != 0 && i + length <= text.size();
    for (int k = 1; valid && k < length; ++k) {
      const unsigned char next = static_cast<unsigned char>(text[i + k]);
      valid = (next & 0xC0) == 0x80;
      code = (code << 6) | (next & 0x3F);
    }
    // Overlong forms and codes beyond Unicode. Lone surrogates are legal in modified UTF-8.
    if (valid && ((length == 3 && code < 0x800) || (length == 4 && (code < 0x10000 || code > 0x10FFFF))))
      valid = false;
    if (!valid) {
      out += '?';
      ++i;
      while (i < text.size() && (static_cast<unsigned char>(text[i]) & 0xC0) == 0x80)
        ++i;
      continue;
    }
    if (length == 4) {
      code -= 0x10000;
      three(0xD800 + (code >> 10));
      three(0xDC00 + (code & 0x3FF));
    } else {
      out.append(text, i, length);
    }
    i += length;
  }
  return out;
}

// A decimal number for the crash report, without the C library (called from a signal handler).
// Writes the text at the end of the buffer and returns its beginning. -value is undefined for
// LONG_MIN, so the magnitude is taken in unsigned arithmetic.
constexpr int kIntTextSize = 24;
inline const char* IntText(long value, char (&buffer)[kIntTextSize]) {
  int at = kIntTextSize - 1;
  buffer[at] = 0;
  const bool negative = value < 0;
  unsigned long v = negative ? (0ul - static_cast<unsigned long>(value))
                             : static_cast<unsigned long>(value);
  do {
    buffer[--at] = char('0' + v % 10);
    v /= 10;
  } while (v && at > 1);
  if (negative)
    buffer[--at] = '-';
  return buffer + at;
}

// Copies a path and clears the rest, so a shorter second path keeps nothing of the first.
template <std::size_t N>
inline void CopyPath(char (&target)[N], const char* text) {
  std::size_t i = 0;
  for (; text && text[i] && i + 1 < N; ++i)
    target[i] = text[i];
  for (; i < N; ++i)
    target[i] = 0;
}
}  // namespace ufg
