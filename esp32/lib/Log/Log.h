#pragma once

// Pesan debug ke Serial, ditambah ke konsol WiFi bila sedang tersambung.
// Set -D LOG_ENABLED=0 untuk mematikan semuanya (dibutuhkan firmware stasiun
// agar aliran biner tidak rusak).
#ifndef LOG_ENABLED
#define LOG_ENABLED 1
#endif

#if LOG_ENABLED
#include "LogOutput.h"

#define LOG_INFO(format, ...) logOutput.printf(format "\n", ##__VA_ARGS__)
#define LOG_ERROR(format, ...) logOutput.printf("[ERROR] " format "\n", ##__VA_ARGS__)
#else
#define LOG_INFO(format, ...) \
  do {                        \
  } while (0)
#define LOG_ERROR(format, ...) \
  do {                         \
  } while (0)
#endif
