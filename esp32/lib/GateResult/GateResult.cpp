#include "GateResult.h"

#include <stddef.h>
#include <stdio.h>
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

// Menyalin teks ke satu baris LCD (maksimal 16 karakter + NUL).
void copyLine(char *out, const char *text) {
  size_t i = 0;
  if (text != nullptr) {
    for (; i < 16 && text[i] != '\0'; i++) {
      out[i] = text[i];
    }
  }
  out[i] = '\0';
}

// Menyalin nilai teks field JSON ke buffer, membuka escape sederhana.
// Mengembalikan false bila field tidak ada / bukan teks / kosong.
bool stringFieldCopy(const char *body, const char *key, char *out,
                     size_t outSize) {
  const char *value = findValue(body, key);
  if (value == nullptr || *value != '"' || outSize == 0) {
    return false;
  }
  value++;
  size_t i = 0;
  while (*value != '\0' && *value != '"') {
    char c = *value++;
    if (c == '\\' && *value != '\0') {
      const char escaped = *value++;
      switch (escaped) {
        case 'n':
        case 'r':
        case 't':
          c = ' ';
          break;
        case 'u':
          // Karakter unicode di luar ASCII tidak bisa ditampilkan LCD;
          // lewati empat digit heksadesimalnya dan beri satu spasi.
          for (int digit = 0; digit < 4 && *value != '\0'; digit++) {
            value++;
          }
          c = ' ';
          break;
        default:
          c = escaped;
          break;
      }
    }
    if (i + 1 < outSize) {
      out[i++] = c;
    }
  }
  out[i] = '\0';
  // Nama yang hanya berisi spasi dianggap tidak ada.
  for (size_t j = 0; j < i; j++) {
    if (!isSpace(out[j])) {
      return true;
    }
  }
  out[0] = '\0';
  return false;
}

// Nama siswa dari respon server, atau teks cadangan bila tidak ada.
void studentName(const char *body, char *out, size_t outSize,
                 const char *fallback) {
  if (!stringFieldCopy(body, "fullName", out, outSize)) {
    copyLine(out, fallback);
  }
}

int intField(const char *body, const char *key) {
  const char *value = findValue(body, key);
  if (value == nullptr) {
    return 0;
  }
  int result = 0;
  bool any = false;
  while (*value >= '0' && *value <= '9') {
    result = result * 10 + (*value - '0');
    value++;
    any = true;
  }
  return any ? result : 0;
}

GateDecision decision(VoiceTrack track, const char *reason,
                      const char *line1, const char *line2) {
  GateDecision result{};
  result.track = track;
  result.reason = reason;
  copyLine(result.displayLine1, line1);
  copyLine(result.displayLine2, line2);
  return result;
}

}  // namespace

GateDecision decideIdentifySound(int httpCode, const char *responseBody) {
  if (!isSuccessCode(httpCode) || responseBody == nullptr ||
      responseBody[0] == '\0') {
    return decision(VoiceTrack::None,
                    "server tidak memberi respon sukses, tidak ada suara",
                    "Gagal tersimpan", "Coba lagi");
  }
  if (!hasField(responseBody, "matched")) {
    return decision(VoiceTrack::None,
                    "respon server tidak memuat matched, tidak ada suara",
                    "Gagal tersimpan", "Coba lagi");
  }
  if (boolFieldIs(responseBody, "matched", false)) {
    return decision(VoiceTrack::UnknownFinger,
                    "server: sidik jari tidak dikenal", "Tidak dikenal",
                    "Coba lagi");
  }
  if (!boolFieldIs(responseBody, "matched", true)) {
    return decision(VoiceTrack::None,
                    "nilai matched tidak dikenal, tidak ada suara",
                    "Gagal tersimpan", "Coba lagi");
  }

  char name[17];
  studentName(responseBody, name, sizeof(name), "Absen berhasil");

  const char *attendance = attendanceObject(responseBody);
  if (attendance == nullptr) {
    return decision(
        VoiceTrack::None,
        "sidik jari dikenali, tetapi respon tidak memuat attendance", name,
        "Tidak dicatat");
  }
  if (boolFieldIs(attendance, "duplicate", true) ||
      stringFieldIs(attendance, "reason", "ALREADY_RECORDED")) {
    return decision(VoiceTrack::AlreadyPresentToday,
                    "server: sudah absen hari ini", name, "Sudah absen");
  }
  if (serverSaysCheckOut(responseBody, attendance)) {
    return decision(VoiceTrack::Goodbye, "server: check_out tercatat", name,
                    "Sampai jumpa");
  }
  if (boolFieldIs(attendance, "recorded", true)) {
    char line2[17];
    const int lateMinutes = intField(attendance, "lateMinutes");
    if (stringFieldIs(attendance, "status", "terlambat") && lateMinutes > 0) {
      snprintf(line2, sizeof(line2), "Terlambat %d mnt", lateMinutes);
    } else if (stringFieldIs(attendance, "status", "hadir")) {
      copyLine(line2, "Hadir");
    } else if (stringFieldIs(attendance, "status", "terlambat")) {
      copyLine(line2, "Terlambat");
    } else {
      copyLine(line2, "Absen berhasil");
    }
    return decision(VoiceTrack::Welcome, "server: absen masuk tercatat",
                    name, line2);
  }
  // AFTER_CUTOFF, NON_SCHOOL_DAY, NOT_STUDENT, USER_INACTIVE,
  // DISABLED, SAVE_FAILED, dan alasan lain: absensi tidak tercatat
  // sebagai masuk maupun pulang, jadi tidak ada file suara yang jujur
  // untuk diputar. LCD tetap memberi tahu siswa hasilnya, dan
  // alasannya terlihat di Serial Monitor dari respon server yang
  // dicetak IdentifyClient.
  if (stringFieldIs(attendance, "reason", "SAVE_FAILED")) {
    return decision(VoiceTrack::None,
                    "server gagal menyimpan absensi, tidak ada suara",
                    "Gagal tersimpan", "Coba lagi");
  }
  return decision(VoiceTrack::None,
                  "server tidak mencatat absensi, tidak ada suara", name,
                  "Tidak dicatat");
}

GateDecision decideEnrollSound(int httpCode, const char *responseBody) {
  if (!isSuccessCode(httpCode)) {
    return decision(VoiceTrack::None,
                    "server menolak registrasi, tidak ada suara",
                    "Registrasi gagal", "Coba lagi");
  }
  if (responseBody != nullptr && boolFieldIs(responseBody, "success", false)) {
    return decision(VoiceTrack::None,
                    "server menyatakan registrasi gagal, tidak ada suara",
                    "Registrasi gagal", "Coba lagi");
  }
  return decision(VoiceTrack::EnrollmentSuccess,
                  "server: registrasi berhasil", "Registrasi", "Berhasil");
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
