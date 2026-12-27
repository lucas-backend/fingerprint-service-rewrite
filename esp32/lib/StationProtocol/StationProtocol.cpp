#include "StationProtocol.h"

#include <string.h>

namespace station {

uint32_t crc32(const uint8_t *data, size_t size, uint32_t previous) {
  uint32_t crc = ~previous;
  for (size_t i = 0; i < size; i++) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; bit++) {
      crc = (crc >> 1) ^ (0xEDB88320u & (~(crc & 1u) + 1u));
    }
  }
  return ~crc;
}

void buildHeader(Status status, uint16_t payloadSize, uint8_t (&out)[kHeaderSize]) {
  out[0] = 0xA5;
  out[1] = 0x5A;
  out[2] = static_cast<uint8_t>(status);
  out[3] = static_cast<uint8_t>(payloadSize & 0xFF);
  out[4] = static_cast<uint8_t>(payloadSize >> 8);
}

void buildTrailer(const uint8_t (&header)[kHeaderSize], const uint8_t *payload, size_t size,
                  uint8_t (&out)[kCrcSize]) {
  // Magic (2 byte pertama) tidak ikut dihitung.
  const uint32_t crc = crc32(payload, size, crc32(header + 2, kHeaderSize - 2));
  for (size_t i = 0; i < kCrcSize; i++) {
    out[i] = static_cast<uint8_t>(crc >> (8 * i));
  }
}

Command CommandReader::feed(char c) {
  if (c == '\n') {
    return finishLine();
  }
  if (c == '\r') {
    return Command::None;
  }
  if (length_ < sizeof(line_) - 1) {
    line_[length_++] = c;
  } else {
    tooLong_ = true;
  }
  return Command::None;
}

Command CommandReader::finishLine() {
  line_[length_] = '\0';
  Command command = Command::Unknown;
  if (!tooLong_) {
    if (length_ == 0) {
      command = Command::None;
    } else if (strcmp(line_, "PING") == 0) {
      command = Command::Ping;
    } else if (strcmp(line_, "CAPTURE") == 0) {
      command = Command::Capture;
    } else if (strcmp(line_, "ABORT") == 0) {
      command = Command::Abort;
    }
  }
  length_ = 0;
  tooLong_ = false;
  return command;
}

}  // namespace station
