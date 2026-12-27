#include "R503Packet.h"

namespace r503 {
namespace {

constexpr uint8_t kHeaderHigh = 0xEF;
constexpr uint8_t kHeaderLow = 0x01;
constexpr uint8_t kAddressByte = 0xFF;  // alamat bawaan FF FF FF FF
constexpr size_t kChecksumSize = 2;

bool findHeader(ByteSource &source) {
  bool sawHeaderHigh = false;
  uint8_t byte;
  while (source.read(byte)) {
    if (sawHeaderHigh && byte == kHeaderLow) {
      return true;
    }
    sawHeaderHigh = (byte == kHeaderHigh);
  }
  return false;
}

bool readWord(ByteSource &source, uint16_t &word) {
  uint8_t high;
  uint8_t low;
  if (!source.read(high) || !source.read(low)) {
    return false;
  }
  word = static_cast<uint16_t>((high << 8) | low);
  return true;
}

uint16_t sumOfBytes(uint16_t word) {
  return static_cast<uint16_t>((word >> 8) + (word & 0xFF));
}

}  // namespace

namespace {

size_t writeCommand(Command command, const uint8_t *params, size_t paramCount, uint8_t *out) {
  const uint8_t pid = static_cast<uint8_t>(PacketId::Command);
  const uint8_t instruction = static_cast<uint8_t>(command);
  const uint16_t length = static_cast<uint16_t>(1 + paramCount + kChecksumSize);
  uint16_t checksum = static_cast<uint16_t>(pid + sumOfBytes(length) + instruction);

  out[0] = kHeaderHigh;
  out[1] = kHeaderLow;
  for (size_t i = 2; i < 6; i++) {
    out[i] = kAddressByte;
  }
  out[6] = pid;
  out[7] = static_cast<uint8_t>(length >> 8);
  out[8] = static_cast<uint8_t>(length & 0xFF);
  out[9] = instruction;

  size_t position = 10;
  for (size_t i = 0; i < paramCount; i++) {
    out[position++] = params[i];
    checksum = static_cast<uint16_t>(checksum + params[i]);
  }
  out[position++] = static_cast<uint8_t>(checksum >> 8);
  out[position++] = static_cast<uint8_t>(checksum & 0xFF);
  return position;
}

}  // namespace

void buildCommandPacket(Command command, uint8_t (&out)[kCommandPacketSize]) {
  writeCommand(command, nullptr, 0, out);
}

size_t buildCommandPacket(Command command, const uint8_t *params, size_t paramCount,
                          uint8_t (&out)[kMaxCommandPacketSize]) {
  if (paramCount > kMaxCommandParams) {
    return 0;
  }
  return writeCommand(command, params, paramCount, out);
}

ReadStatus readPacket(ByteSource &source, Packet &packet) {
  packet.length = 0;

  if (!findHeader(source)) {
    return ReadStatus::Timeout;
  }

  for (int i = 0; i < 4; i++) {
    uint8_t address;
    if (!source.read(address)) {
      return ReadStatus::Timeout;
    }
    if (address != kAddressByte) {
      return ReadStatus::BadAddress;
    }
  }

  uint8_t pid;
  uint16_t length;
  if (!source.read(pid) || !readWord(source, length)) {
    return ReadStatus::Timeout;
  }
  if (length < kChecksumSize || length - kChecksumSize > kMaxPayload) {
    return ReadStatus::BadLength;
  }

  const size_t payloadLength = length - kChecksumSize;
  uint16_t computed = static_cast<uint16_t>(pid + sumOfBytes(length));
  for (size_t i = 0; i < payloadLength; i++) {
    if (!source.read(packet.payload[i])) {
      return ReadStatus::Timeout;
    }
    computed = static_cast<uint16_t>(computed + packet.payload[i]);
  }

  uint16_t received;
  if (!readWord(source, received)) {
    return ReadStatus::Timeout;
  }
  if (computed != received) {
    return ReadStatus::BadChecksum;
  }

  packet.id = static_cast<PacketId>(pid);
  packet.length = payloadLength;
  return ReadStatus::Ok;
}

}  // namespace r503
