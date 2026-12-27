#include "ConsoleSession.h"

#include <string.h>

namespace {

constexpr uint8_t kBackspace = 8;
constexpr uint8_t kDelete = 127;

// Kode protokol Telnet (RFC 854).
constexpr uint8_t kSubEnd = 240;
constexpr uint8_t kSubBegin = 250;
constexpr uint8_t kWill = 251;
constexpr uint8_t kDont = 254;
constexpr uint8_t kIac = 255;

}  // namespace

void ConsoleSession::reset() {
  length_ = 0;
  overflow_ = false;
  authenticated_ = false;
  telnet_ = Telnet::Data;
}

ConsoleSession::Event ConsoleSession::feed(uint8_t byte) {
  if (consumeTelnet(byte)) {
    return Event::None;
  }
  if (byte == '\r' || byte == '\n') {
    return endLine();
  }
  if (byte == kBackspace || byte == kDelete) {
    if (length_ > 0) {
      length_--;
    }
  } else if (byte >= ' ') {
    if (length_ < kMaxLine) {
      line_[length_++] = static_cast<char>(byte);
    } else {
      overflow_ = true;
    }
  }
  return Event::None;
}

bool ConsoleSession::consumeTelnet(uint8_t byte) {
  switch (telnet_) {
    case Telnet::Data:
      if (byte != kIac) {
        return false;
      }
      telnet_ = Telnet::Command;
      break;
    case Telnet::Command:
      if (byte >= kWill && byte <= kDont) {
        telnet_ = Telnet::Option;
      } else if (byte == kSubBegin) {
        telnet_ = Telnet::Sub;
      } else {
        telnet_ = Telnet::Data;
      }
      break;
    case Telnet::Option:
      telnet_ = Telnet::Data;
      break;
    case Telnet::Sub:
      if (byte == kIac) {
        telnet_ = Telnet::SubCommand;
      }
      break;
    case Telnet::SubCommand:
      telnet_ = byte == kSubEnd ? Telnet::Data : Telnet::Sub;
      break;
  }
  return true;
}

ConsoleSession::Event ConsoleSession::endLine() {
  if (length_ == 0 && !overflow_) {
    return Event::None;  // CR LF tidak dihitung dua baris
  }
  line_[length_] = '\0';
  const bool tooLong = overflow_;
  length_ = 0;
  overflow_ = false;

  if (authenticated_) {
    return tooLong ? Event::None : Event::Command;
  }

  const bool correct = !tooLong && strcmp(line_, password_) == 0;
  memset(line_, 0, sizeof(line_));
  if (correct) {
    authenticated_ = true;
    failures_ = 0;
    return Event::Accepted;
  }
  if (++failures_ >= kMaxAttempts) {
    failures_ = 0;
    return Event::Locked;
  }
  return Event::Rejected;
}
