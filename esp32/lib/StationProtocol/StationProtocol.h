#pragma once

#include <stddef.h>
#include <stdint.h>

// Protokol serial stasiun registrasi antara firmware ini dan halaman
// admin frontend (Web Serial, baud 460800). Definisinya harus sama
// dengan serialProtocol.ts di repo limen-frontend:
//
//   Browser -> ESP32 : perintah teks diakhiri LF ("CAPTURE", "ABORT")
//   ESP32 -> Browser : A5 5A | STATUS (1) | LEN (2, little-endian)
//                      | PAYLOAD (LEN) | CRC32 (4, little-endian)
//
// CRC32 adalah CRC-32 IEEE (polinomial terbalik 0xEDB88320, nilai awal
// dan akhir di-XOR 0xFFFFFFFF), dihitung atas STATUS sampai PAYLOAD,
// tidak termasuk magic A5 5A. Payload sukses tepat 18.432 byte gambar
// R503; frame galat boleh tanpa payload.
//
// File ini tidak bergantung pada Arduino, jadi bisa diuji di komputer.
namespace station {

constexpr uint8_t kMagic0 = 0xA5;
constexpr uint8_t kMagic1 = 0x5A;
constexpr size_t kHeaderSize = 5;  // magic (2) + status (1) + panjang (2)
constexpr size_t kCrcSize = 4;

enum class FrameStatus : uint8_t {
  Ok = 0x00,              // payload berisi gambar sidik jari utuh
  NoFinger = 0x01,        // tidak ada jari sampai batas waktu
  SensorError = 0x02,     // sensor gagal memotret/mengirim gambar
  UnknownCommand = 0x03,  // perintah teks tidak dikenal
};

enum class Command {
  None,     // baris kosong, abaikan
  Capture,  // "CAPTURE": ambil satu gambar sidik jari
  Abort,    // "ABORT": batalkan capture yang sedang menunggu jari
  Unknown,  // perintah lain
};

// Membaca satu baris perintah. Spasi dan CR/LF di tepi diabaikan dan
// huruf besar/kecil tidak dibedakan, supaya perintah manual dari
// Serial Monitor tetap bekerja.
Command parseCommand(const char *line);

// CRC-32 IEEE atas data. Nilai pemeriksa yang dikenal:
// crc32("123456789", 9) == 0xCBF43926.
uint32_t crc32(const uint8_t *data, size_t length);

// Menyusun header frame (magic, status, panjang payload little-endian).
void buildHeader(FrameStatus status, uint16_t payloadLength,
                 uint8_t (&out)[kHeaderSize]);

// CRC frame: dihitung atas status, panjang little-endian, lalu payload.
uint32_t frameCrc(FrameStatus status, const uint8_t *payload,
                  size_t payloadLength);

// Menyusun trailer frame (CRC little-endian).
void buildTrailer(uint32_t crc, uint8_t (&out)[kCrcSize]);

// Menyusun frame utuh ke out. Mengembalikan total byte frame, atau 0
// bila out tidak cukup besar. Firmware memakai buildHeader/buildTrailer
// agar payload gambar tidak perlu disalin ke buffer kedua; fungsi ini
// terutama untuk pengujian.
size_t buildFrame(FrameStatus status, const uint8_t *payload,
                  size_t payloadLength, uint8_t *out, size_t outCapacity);

}  // namespace station
