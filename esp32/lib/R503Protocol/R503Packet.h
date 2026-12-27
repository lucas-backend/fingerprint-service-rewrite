#pragma once

#include <stddef.h>
#include <stdint.h>

// Format paket R503 (angka multi-byte memakai big-endian):
//
//   EF 01 | alamat (4) | PID (1) | panjang (2) | payload | checksum (2)
//
//   panjang  = ukuran payload + 2
//   checksum = jumlah byte PID + panjang + payload
//
// File ini tidak bergantung pada Arduino, jadi bisa diuji di komputer.
namespace r503 {

enum class PacketId : uint8_t { Command = 0x01, Data = 0x02, Ack = 0x07, End = 0x08 };
enum class Command : uint8_t {
  GetImage = 0x01,
  UpImage = 0x0A,
  SetSysPara = 0x0E,
  VerifyPassword = 0x13,
};

// Kode konfirmasi (byte pertama payload paket ACK).
constexpr uint8_t kConfirmOk = 0x00;
constexpr uint8_t kConfirmNoFinger = 0x02;

constexpr size_t kCommandPacketSize = 12;  // perintah tanpa parameter
constexpr size_t kMaxCommandParams = 8;
constexpr size_t kMaxCommandPacketSize = kCommandPacketSize + kMaxCommandParams;
constexpr size_t kMaxPayload = 256;  // ukuran paket data terbesar di R503

struct Packet {
  PacketId id;
  uint8_t payload[kMaxPayload];
  size_t length;
};

// Sumber byte untuk readPacket(): UART di ESP32, array di uji komputer.
class ByteSource {
 public:
  // Mengembalikan false bila tidak ada byte sampai batas waktu.
  virtual bool read(uint8_t &byte) = 0;

 protected:
  ~ByteSource() {}
};

enum class ReadStatus { Ok, Timeout, BadAddress, BadLength, BadChecksum };

void buildCommandPacket(Command command, uint8_t (&out)[kCommandPacketSize]);

// Perintah dengan parameter. Mengembalikan jumlah byte yang ditulis ke `out`,
// atau 0 bila parameternya lebih dari kMaxCommandParams.
size_t buildCommandPacket(Command command, const uint8_t *params, size_t paramCount,
                          uint8_t (&out)[kMaxCommandPacketSize]);

// Melewati byte sampah sampai header EF 01, lalu membaca satu paket utuh.
ReadStatus readPacket(ByteSource &source, Packet &packet);

}  // namespace r503
