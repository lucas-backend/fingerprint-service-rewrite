#include "LcdDisplay.h"

#include <Log.h>
#include <string.h>

namespace {
constexpr uint16_t kI2cTimeoutMs = 50;  // kabel dicabut tidak boleh menahan gerbang
}

bool LcdDisplay::begin(int8_t sdaPin, int8_t sclPin) {
  Wire.begin(sdaPin, sclPin);
  Wire.setTimeOut(kI2cTimeoutMs);

  const int status = lcd_.begin(kLcdColumns, 2);  // alamat I2C dicari otomatis
  present_ = status == 0;
  memset(lines_, 0, sizeof(lines_));
  if (!present_) {
    LOG_ERROR("LCD tidak terdeteksi (kode %d); gerbang tetap berjalan.", status);
  }
  return present_;
}

void LcdDisplay::show(const char *line1, const char *line2) {
  writeLine(0, line1);
  writeLine(1, line2);
}

void LcdDisplay::writeLine(uint8_t row, const char *text) {
  char formatted[kLcdColumns + 1];
  formatLcdLine(text, formatted);
  if (!present_ || strcmp(formatted, lines_[row]) == 0) {
    return;
  }
  memcpy(lines_[row], formatted, sizeof(formatted));
  lcd_.setCursor(0, row);
  lcd_.print(formatted);
}
