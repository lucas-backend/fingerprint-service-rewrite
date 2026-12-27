#include "IdentifyResult.h"

#include <ArduinoJson.h>
#include <string.h>

namespace {

// Nilai HTTPClient: balasan tidak datang sampai batas waktu.
constexpr int kReadTimeout = -11;

// Menyalin nama tanpa memotong di tengah karakter UTF-8.
void copyName(const char *name, char (&out)[sizeof(ScanResult::fullName)]) {
  size_t length = strlen(name);
  if (length >= sizeof(out)) {
    length = sizeof(out) - 1;
    while (length > 0 && (static_cast<unsigned char>(name[length]) & 0xC0) == 0x80) {
      length--;
    }
  }
  memcpy(out, name, length);
  out[length] = '\0';
}

}  // namespace

ScanResult parseIdentifyResult(int httpStatus, const char *body) {
  ScanResult result;

  if (httpStatus <= 0) {
    result.outcome = httpStatus == kReadTimeout ? ScanResult::Outcome::ServerError
                                                : ScanResult::Outcome::NetworkDown;
    return result;
  }
  if (httpStatus == 401 || httpStatus == 403) {
    result.outcome = ScanResult::Outcome::DeviceRejected;
    return result;
  }
  if (httpStatus < 200 || httpStatus >= 300) {
    return result;
  }

  JsonDocument document;
  if (deserializeJson(document, body) != DeserializationError::Ok) {
    return result;
  }
  const JsonVariantConst matched = document["data"]["matched"];
  if (!matched.is<bool>()) {
    return result;
  }
  if (!matched.as<bool>()) {
    result.outcome = ScanResult::Outcome::NotMatched;
    return result;
  }

  result.outcome = ScanResult::Outcome::Matched;
  copyName(document["data"]["fullName"] | "", result.fullName);
  return result;
}
