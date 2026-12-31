#include "StationProtocol.h"

#include <string.h>

namespace station {
namespace {

// CRC diperbarui byte demi byte tanpa tabel, supaya tidak perlu
// menyimpan tabel 1 KB di firmware. Payload terbesar 18.432 byte,
// jadi hitungan bit demi bit masih jauh lebih cepat dari transfer
// serialnya sendiri.
uint32_t crc32Update(uint32_t crc, const uint8_t *data, size_t length) {
  for (size_t i = 0; i < length; i++) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; bit++) {
      crc = (crc & 1) ? (crc >> 1) ^ 0xEDB88320u : crc >> 1;
    }
  }
  return crc;
}

bool isSpace(char c) {
  return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

char lower(char c) {
  return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

bool equalsIgnoreCase(const char *begin, const char *end, const char *word) {
  const size_t length = static_cast<size_t>(end - begin);
  if (strlen(word) != length) {
    return false;
  }
  for (size_t i = 0; i < length; i++) {
    if (lower(begin[i]) != lower(word[i])) {
      return false;
    }
  }
  return true;
}

}  // namespace

Command parseCommand(const char *line) {
  if (line == nullptr) {
    return Command::None;
  }
  const char *begin = line;
  while (*begin != '\0' && isSpace(*begin)) {
    begin++;
  }
  const char *end = begin + strlen(begin);
  while (end > begin && isSpace(end[-1])) {
    end--;
  }
  if (end == begin) {
    return Command::None;
  }
  if (equalsIgnoreCase(begin, end, "CAPTURE")) {
    return Command::Capture;
  }
  if (equalsIgnoreCase(begin, end, "ABORT")) {
    return Command::Abort;
  }
  return Command::Unknown;
}

uint32_t crc32(const uint8_t *data, size_t length) {
  return crc32Update(0xFFFFFFFFu, data, length) ^ 0xFFFFFFFFu;
}

void buildHeader(FrameStatus status, uint16_t payloadLength,
                 uint8_t (&out)[kHeaderSize]) {
  out[0] = kMagic0;
  out[1] = kMagic1;
  out[2] = static_cast<uint8_t>(status);
  out[3] = static_cast<uint8_t>(payloadLength & 0xFF);
  out[4] = static_cast<uint8_t>((payloadLength >> 8) & 0xFF);
}

uint32_t frameCrc(FrameStatus status, const uint8_t *payload,
                  size_t payloadLength) {
  // CRC dihitung atas status sampai payload, tanpa magic. Tiga byte
  // pertama itu sama dengan header[2..4].
  uint8_t header[kHeaderSize];
  buildHeader(status, static_cast<uint16_t>(payloadLength), header);
  uint32_t crc = crc32Update(0xFFFFFFFFu, header + 2, 3);
  crc = crc32Update(crc, payload, payloadLength);
  return crc ^ 0xFFFFFFFFu;
}

void buildTrailer(uint32_t crc, uint8_t (&out)[kCrcSize]) {
  out[0] = static_cast<uint8_t>(crc & 0xFF);
  out[1] = static_cast<uint8_t>((crc >> 8) & 0xFF);
  out[2] = static_cast<uint8_t>((crc >> 16) & 0xFF);
  out[3] = static_cast<uint8_t>((crc >> 24) & 0xFF);
}

size_t buildFrame(FrameStatus status, const uint8_t *payload,
                  size_t payloadLength, uint8_t *out, size_t outCapacity) {
  const size_t total = kHeaderSize + payloadLength + kCrcSize;
  if (out == nullptr || outCapacity < total || payloadLength > 0xFFFF) {
    return 0;
  }
  uint8_t header[kHeaderSize];
  buildHeader(status, static_cast<uint16_t>(payloadLength), header);
  memcpy(out, header, kHeaderSize);
  if (payloadLength > 0) {
    memcpy(out + kHeaderSize, payload, payloadLength);
  }
  uint8_t trailer[kCrcSize];
  buildTrailer(frameCrc(status, payload, payloadLength), trailer);
  memcpy(out + kHeaderSize + payloadLength, trailer, kCrcSize);
  return total;
}

}  // namespace station
