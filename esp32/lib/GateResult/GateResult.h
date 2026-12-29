#pragma once

#include <stdint.h>

// Keputusan suara dan tampilan LCD gerbang berdasarkan respon server.
//
// File ini tidak bergantung pada Arduino, jadi bisa diuji di komputer.
// Nomor track adalah nomor file di folder /mp3 pada kartu TF DFPlayer:
// track 1 berarti /mp3/0001.mp3, dan seterusnya.
enum class VoiceTrack : uint16_t {
  None = 0,                // tidak ada suara
  Welcome = 1,             // "absen berhasil, selamat datang"
  Goodbye = 2,             // "absen berhasil, sampai jumpa" (check_out)
  UnknownFinger = 3,       // "gagal, sidik jari tidak dikenal"
  AlreadyPresentToday = 4, // "anda sudah absen hari ini"
  PlaceFinger = 5,         // "tempel jari"
  EnrollmentSuccess = 6,   // "registrasi berhasil"
};

struct GateDecision {
  VoiceTrack track;
  // Alasan keputusan untuk Serial Monitor. Selalu menunjuk ke teks tetap.
  const char *reason;
  // Dua baris LCD 16x2 untuk hasil ini (maksimal 16 karakter + NUL).
  // Baris pertama nama siswa bila server mengirimnya.
  char displayLine1[17];
  char displayLine2[17];
};

// Memutuskan suara setelah respon identify dari server diterima.
// Suara hasil tidak pernah diputuskan sebelum fungsi ini dipanggil,
// jadi menempelkan jari saja tidak mengeluarkan suara apa pun.
//
// Aturan utamanya mengikuti kontrak backend limen:
//   matched=false                              -> UnknownFinger
//   attendance.duplicate / ALREADY_RECORDED    -> AlreadyPresentToday
//   check_out dari server                      -> Goodbye
//   attendance.recorded=true                   -> Welcome
//   selain itu (termasuk AFTER_CUTOFF, SAVE_FAILED, server error)
//                                              -> None
// AFTER_CUTOFF sengaja tidak dianggap pulang: server belum mencatat
// check_out, jadi firmware tidak boleh mengklaim absen pulang berhasil.
GateDecision decideIdentifySound(int httpCode, const char *responseBody);

// Memutuskan suara setelah respon enroll dari server diterima.
// Hanya respon 2xx yang tidak menyatakan success=false yang berbunyi.
GateDecision decideEnrollSound(int httpCode, const char *responseBody);

const char *toString(VoiceTrack track);
