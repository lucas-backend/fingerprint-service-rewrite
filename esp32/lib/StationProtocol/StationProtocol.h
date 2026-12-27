#pragma once

#include <stddef.h>
#include <stdint.h>

// Protokol serial stasiun registrasi.
//
// Komputer -> ESP32 : teks "PING", "CAPTURE", atau "ABORT", diakhiri LF.
// ESP32 -> komputer : satu frame biner
//
//   A5 5A | STATUS (1) | LEN (2) | PAYLOAD (LEN) | CRC32 (4)
//
//   LEN dan CRC32 little-endian. CRC32 (sama dengan zlib) menghitung STATUS
//   sampai akhir PAYLOAD. LEN = 18432 untuk gambar, 0 untuk yang lain.
namespace station {

enum class Status : uint8_t {
  Ok = 0x00,
  NoFinger = 0x01,  // tidak ada jari sampai batas waktu, atau dibatalkan
  SensorFailed = 0x02,
  UnknownCommand = 0x03,
};

enum class Command { None, Ping, Capture, Abort, Unknown };

constexpr size_t kHeaderSize = 5;
constexpr size_t kCrcSize = 4;

// Untuk data bertahap, masukkan hasil sebelumnya sebagai `previous`.
uint32_t crc32(const uint8_t *data, size_t size, uint32_t previous = 0);

void buildHeader(Status status, uint16_t payloadSize, uint8_t (&out)[kHeaderSize]);

// Menulis 4 byte CRC untuk frame dengan header dan payload tersebut.
void buildTrailer(const uint8_t (&header)[kHeaderSize], const uint8_t *payload, size_t size,
                  uint8_t (&out)[kCrcSize]);

// Merakit perintah dari byte serial satu per satu.
class CommandReader {
 public:
  // Mengembalikan None sampai satu baris utuh diterima.
  Command feed(char c);

 private:
  Command finishLine();

  char line_[8] = {};
  size_t length_ = 0;
  bool tooLong_ = false;
};

}  // namespace station
