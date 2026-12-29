#include "GateResult.h"

#include <stddef.h>
#include <string.h>

// Pembacaan JSON di sini sengaja sempit: hanya field-field kontrak
// identify/enroll yang dicari, tanpa library JSON tambahan di firmware.
// Nilai yang dibandingkan semuanya sederhana (boolean, null, dan kode
// teks seperti "ALREADY_RECORDED"), jadi tidak perlu parser JSON penuh.
namespace {

bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

// Mencari "key" lalu mengembalikan penunjuk ke awal nilainya
// (setelah titik dua dan spasi), atau nullptr bila tidak ada.
const char *findValue(const char *body, const char *key) {
  if (body == nullptr) {
    return nullptr;
  }
  const size_t keyLength = strlen(key);
  for (const char *p = body; *p != '\0'; p++) {
    if (*p != '"' || strncmp(p + 1, key, keyLength) != 0 ||
        p[1 + keyLength] != '"') {
      continue;
    }
    const char *value = p + keyLength + 2;
    while (isSpace(*value)) {
      value++;
    }
    if (*value != ':') {
      continue;
    }
    value++;
    while (isSpace(*value)) {
      value++;
    }
    return value;
  }
  return nullptr;
}

// true bila field ada dan bernilai boolean yang dicari.
bool boolFieldIs(const char *body, const char *key, bool expected) {
  const char *value = findValue(body, key);
  if (value == nullptr) {
    return false;
  }
  return expected ? strncmp(value, "true", 4) == 0
                  : strncmp(value, "false", 5) == 0;
}

bool hasField(const char *body, const char *key) {
  return findValue(body, key) != nullptr;
}

// true bila field ada dan nilainya bukan null.
bool fieldIsNotNull(const char *body, const char *key) {
  const char *value = findValue(body, key);
  return value != nullptr && strncmp(value, "null", 4) != 0;
}

char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

// Membandingkan nilai teks field dengan teks yang dicari,
// tanpa membedakan huruf besar/kecil.
bool stringFieldIs(const char *body, const char *key, const char *expected) {
  const char *value = findValue(body, key);
  if (value == nullptr || *value != '"') {
    return false;
  }
  value++;
  size_t i = 0;
  while (expected[i] != '\0') {
    if (lower(value[i]) != lower(expected[i])) {
      return false;
    }
    i++;
  }
  return value[i] == '"';
}

bool stringFieldIsAny(const char *body, const char *key,
                      const char *const *expected, size_t count) {
  for (size_t i = 0; i < count; i++) {
    if (stringFieldIs(body, key, expected[i])) {
      return true;
    }
  }
  return false;
}

// Awal objek "attendance" di dalam respon, atau nullptr bila
// attendance tidak ada / bernilai null. Field recorded, duplicate,
// dan reason dicari dari sini supaya tidak tertukar dengan field
// sejenis di bagian lain respon.
const char *attendanceObject(const char *body) {
  const char *value = findValue(body, "attendance");
  if (value == nullptr || *value != '{') {
    return nullptr;
  }
  return value;
}

// Server menyatakan scan ini check_out (absen pulang), lewat salah
// satu bentuk field yang masuk akal untuk kontrak itu. Backend limen
// saat ini belum mengirimnya; begitu backend menambah check_out,
// suara Goodbye langsung bekerja tanpa mengubah firmware lagi.
bool serverSaysCheckOut(const char *body, const char *attendance) {
  static const char *const kCheckOutValues[] = {
      "check_out", "checkout", "check-out", "out", "pulang",
  };
  const size_t count = sizeof(kCheckOutValues) / sizeof(kCheckOutValues[0]);
  if (stringFieldIsAny(body, "eventType", kCheckOutValues, count) ||
      stringFieldIsAny(body, "attendanceEvent", kCheckOutValues, count) ||
      stringFieldIsAny(body, "direction", kCheckOutValues, count)) {
    return true;
  }
  if (boolFieldIs(body, "checkedOut", true) ||
      boolFieldIs(body, "checkOut", true)) {
    return true;
  }
  // checkOutAt yang terisi pada catatan yang baru tersimpan juga
  // berarti server mencatat kepulangan siswa ini.
  return attendance != nullptr && boolFieldIs(attendance, "recorded", true) &&
         fieldIsNotNull(attendance, "checkOutAt");
}

bool isSuccessCode(int httpCode) { return httpCode >= 200 && httpCode < 300; }

GateDecision decision(VoiceTrack track, const char *reason) {
  return GateDecision{track, reason};
}

}  // namespace

GateDecision decideIdentifySound(int httpCode, const char *responseBody) {
  if (!isSuccessCode(httpCode) || responseBody == nullptr ||
      responseBody[0] == '\0') {
    return decision(VoiceTrack::None,
                    "server tidak memberi respon sukses, tidak ada suara");
  }
  if (!hasField(responseBody, "matched")) {
    return decision(VoiceTrack::None,
                    "respon server tidak memuat matched, tidak ada suara");
  }
  if (boolFieldIs(responseBody, "matched", false)) {
    return decision(VoiceTrack::UnknownFinger,
                    "server: sidik jari tidak dikenal");
  }
  if (!boolFieldIs(responseBody, "matched", true)) {
    return decision(VoiceTrack::None,
                    "nilai matched tidak dikenal, tidak ada suara");
  }

  const char *attendance = attendanceObject(responseBody);
  if (attendance == nullptr) {
    return decision(
        VoiceTrack::None,
        "sidik jari dikenali, tetapi respon tidak memuat attendance");
  }
  if (boolFieldIs(attendance, "duplicate", true) ||
      stringFieldIs(attendance, "reason", "ALREADY_RECORDED")) {
    return decision(VoiceTrack::AlreadyPresentToday,
                    "server: sudah absen hari ini");
  }
  if (serverSaysCheckOut(responseBody, attendance)) {
    return decision(VoiceTrack::Goodbye, "server: check_out tercatat");
  }
  if (boolFieldIs(attendance, "recorded", true)) {
    return decision(VoiceTrack::Welcome, "server: absen masuk tercatat");
  }
  // AFTER_CUTOFF, NON_SCHOOL_DAY, NOT_STUDENT, USER_INACTIVE,
  // DISABLED, SAVE_FAILED, dan alasan lain: absensi tidak tercatat
  // sebagai masuk maupun pulang, jadi tidak ada file suara yang jujur
  // untuk diputar. Alasannya tetap terlihat di Serial Monitor dari
  // respon server yang dicetak IdentifyClient.
  return decision(VoiceTrack::None,
                  "server tidak mencatat absensi, tidak ada suara");
}

GateDecision decideEnrollSound(int httpCode, const char *responseBody) {
  if (!isSuccessCode(httpCode)) {
    return decision(VoiceTrack::None,
                    "server menolak registrasi, tidak ada suara");
  }
  if (responseBody != nullptr && boolFieldIs(responseBody, "success", false)) {
    return decision(VoiceTrack::None,
                    "server menyatakan registrasi gagal, tidak ada suara");
  }
  return decision(VoiceTrack::EnrollmentSuccess,
                  "server: registrasi berhasil");
}

const char *toString(VoiceTrack track) {
  switch (track) {
    case VoiceTrack::None:
      return "tidak ada suara";
    case VoiceTrack::Welcome:
      return "/mp3/0001.mp3 absen berhasil, selamat datang";
    case VoiceTrack::Goodbye:
      return "/mp3/0002.mp3 absen berhasil, sampai jumpa";
    case VoiceTrack::UnknownFinger:
      return "/mp3/0003.mp3 gagal, sidik jari tidak dikenal";
    case VoiceTrack::AlreadyPresentToday:
      return "/mp3/0004.mp3 anda sudah absen hari ini";
    case VoiceTrack::PlaceFinger:
      return "/mp3/0005.mp3 tempel jari";
    case VoiceTrack::EnrollmentSuccess:
      return "/mp3/0006.mp3 registrasi berhasil";
  }
  return "tidak dikenal";
}
