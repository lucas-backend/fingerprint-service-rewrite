#include "LcdText.h"

#include <stdint.h>

namespace {

// Membaca satu karakter UTF-8 dan memajukan `text`.
uint32_t nextCodepoint(const char *&text) {
  const uint8_t first = static_cast<uint8_t>(*text++);
  if (first < 0x80) {
    return first;
  }

  int extra = 0;
  uint32_t codepoint = 0;
  if ((first & 0xE0) == 0xC0) {
    extra = 1;
    codepoint = first & 0x1F;
  } else if ((first & 0xF0) == 0xE0) {
    extra = 2;
    codepoint = first & 0x0F;
  } else if ((first & 0xF8) == 0xF0) {
    extra = 3;
    codepoint = first & 0x07;
  } else {
    return '?';
  }

  for (; extra > 0; extra--) {
    const uint8_t next = static_cast<uint8_t>(*text);
    if ((next & 0xC0) != 0x80) {
      return '?';  // UTF-8 terpotong
    }
    codepoint = (codepoint << 6) | (next & 0x3F);
    text++;
  }
  return codepoint;
}

char toLcdChar(uint32_t codepoint) {
  if (codepoint >= 0x20 && codepoint < 0x7F && codepoint != '\\' && codepoint != '~') {
    return static_cast<char>(codepoint);  // '\' dan '~' beda bentuk di HD44780
  }
  // Huruf beraksen Latin-1, U+00C0 sampai U+00FF.
  static const char kLatin1[] =
      "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
  if (codepoint >= 0xC0 && codepoint <= 0xFF) {
    return kLatin1[codepoint - 0xC0];
  }
  if (codepoint == 0x2018 || codepoint == 0x2019) {
    return '\'';
  }
  return '?';
}

}  // namespace

void formatLcdLine(const char *utf8, char (&out)[kLcdColumns + 1]) {
  size_t column = 0;
  while (utf8 != nullptr && *utf8 != '\0' && column < kLcdColumns) {
    out[column++] = toLcdChar(nextCodepoint(utf8));
  }
  while (column < kLcdColumns) {
    out[column++] = ' ';
  }
  out[kLcdColumns] = '\0';
}
