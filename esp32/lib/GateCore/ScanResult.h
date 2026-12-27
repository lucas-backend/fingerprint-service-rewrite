#pragma once

// Hasil satu percobaan identifikasi ke server.
struct ScanResult {
  enum class Outcome {
    Matched,
    NotMatched,
    NetworkDown,     // server tidak terjangkau
    DeviceRejected,  // X-Device-Key ditolak (401/403)
    ServerError,     // server menjawab, tetapi gagal
  };

  Outcome outcome = Outcome::ServerError;
  char fullName[64] = "";  // hanya terisi bila Matched
};
