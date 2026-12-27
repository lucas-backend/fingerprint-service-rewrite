#pragma once

// Hasil satu operasi ke sensor. Tidak bergantung pada Arduino supaya alur
// gerbang bisa diuji di komputer.
enum class SensorStatus {
  Ok,
  NoFinger,        // tidak ada jari di sensor
  NoResponse,      // sensor tidak menjawab sampai batas waktu
  BadPacket,       // paket rusak atau tidak sesuai urutan
  Rejected,        // sensor membalas dengan kode galat
  WrongImageSize,  // gambar tidak tepat 18.432 byte
};

const char *toString(SensorStatus status);
