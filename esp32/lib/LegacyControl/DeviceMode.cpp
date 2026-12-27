#include "DeviceMode.h"

#include <ctype.h>

namespace {

// Bentuk UUID: 8-4-4-4-12 digit heksadesimal.
bool isUuid(const String &value) {
  if (value.length() != 36) {
    return false;
  }
  for (size_t i = 0; i < value.length(); i++) {
    const char c = value.charAt(i);
    const bool hyphenExpected = i == 8 || i == 13 || i == 18 || i == 23;
    if (hyphenExpected ? c != '-' : !isxdigit(static_cast<unsigned char>(c))) {
      return false;
    }
  }
  return true;
}

}  // namespace

bool DeviceMode::startEnrollment(String userId) {
  userId.trim();
  if (!isUuid(userId)) {
    return false;
  }
  userId_ = userId;
  enrolling_ = true;
  return true;
}
