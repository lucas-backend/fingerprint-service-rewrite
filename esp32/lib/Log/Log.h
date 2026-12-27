#pragma once

#include <Arduino.h>

// Pesan debug ke Serial. Set -D LOG_ENABLED=0 untuk mematikan semuanya
// (dibutuhkan firmware stasiun agar aliran biner tidak rusak).
#ifndef LOG_ENABLED
#define LOG_ENABLED 1
#endif

#if LOG_ENABLED
#define LOG_INFO(format, ...) Serial.printf(format "\n", ##__VA_ARGS__)
#define LOG_ERROR(format, ...) Serial.printf("[ERROR] " format "\n", ##__VA_ARGS__)
#else
#define LOG_INFO(format, ...) \
  do {                        \
  } while (0)
#define LOG_ERROR(format, ...) \
  do {                         \
  } while (0)
#endif
