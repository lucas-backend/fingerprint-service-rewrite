#pragma once

#include <Arduino.h>

// Pesan debug ke Serial. Set -D LOG_ENABLED=0 untuk mematikan semuanya
// saat build, atau panggil setLogSuppressed(true) saat runtime.
//
// Penekanan runtime dipakai selama capture stasiun registrasi: serial
// yang sama membawa frame biner ke browser admin, jadi log teks tidak
// boleh menyela di tengahnya. Di luar capture, log tetap menyala untuk
// Serial Monitor (460800 baud, sama dengan Web Serial frontend).
#ifndef LOG_ENABLED
#define LOG_ENABLED 1
#endif

inline bool &logSuppressedFlag() {
  static bool suppressed = false;
  return suppressed;
}

inline void setLogSuppressed(bool suppressed) {
  logSuppressedFlag() = suppressed;
}

inline bool logSuppressed() { return logSuppressedFlag(); }

#if LOG_ENABLED
#define LOG_INFO(format, ...)                                        \
  do {                                                               \
    if (!logSuppressed()) Serial.printf(format "\n", ##__VA_ARGS__); \
  } while (0)
#define LOG_ERROR(format, ...)                                         \
  do {                                                                 \
    if (!logSuppressed())                                              \
      Serial.printf("[ERROR] " format "\n", ##__VA_ARGS__);             \
  } while (0)
#else
#define LOG_INFO(format, ...) \
  do {                        \
  } while (0)
#define LOG_ERROR(format, ...) \
  do {                         \
  } while (0)
#endif
