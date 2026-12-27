#pragma once

#include <LcdText.h>
#include <Wire.h>
#include <hd44780.h>
#include <hd44780ioClass/hd44780_I2Cexp.h>

// LCD 16x2 I2C. Semua perintah diabaikan bila LCD tidak terpasang saat boot.
class LcdDisplay {
 public:
  bool begin(int8_t sdaPin, int8_t sclPin);

  // Menulis ulang baris hanya bila isinya berubah, supaya tidak berkedip.
  void show(const char *line1, const char *line2);

 private:
  void writeLine(uint8_t row, const char *text);

  hd44780_I2Cexp lcd_;
  bool present_ = false;
  char lines_[2][kLcdColumns + 1] = {};
};
