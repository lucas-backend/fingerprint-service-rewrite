#pragma once

#include <stdint.h>

// Satu teks LCD dan satu suara untuk setiap kejadian di gerbang.
enum class GateEvent {
  Booting,
  Ready,
  Reading,
  Checking,
  Matched,
  NotMatched,
  ReadFailed,
  NetworkDown,
  DeviceRejected,
  ServerError,
  SensorFailed,
  LiftFinger,
};

struct Feedback {
  const char *line1;
  const char *line2;  // nullptr: diisi detail (nama siswa)
  uint8_t track;      // nomor file di /mp3; 0 berarti tanpa suara
};

Feedback feedbackFor(GateEvent event);
