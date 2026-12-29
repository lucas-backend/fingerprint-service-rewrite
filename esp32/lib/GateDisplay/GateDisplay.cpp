#include "GateDisplay.h"

#include <Arduino.h>
#include <Log.h>
#include <Wire.h>
#include <string.h>

#include "app_settings.h"

// Pemetaan pin backpack PCF8574 yang umum dipakai LCD I2C:
//   P0 = RS, P1 = RW (selalu 0, menulis), P2 = EN, P3 = backlight,
//   P4-P7 = D4-D7 (mode 4 bit).
namespace {

constexpr uint8_t kRsBit = 0x01;
constexpr uint8_t kEnableBit = 0x04;
constexpr uint8_t kBacklightBit = 0x08;

constexpr uint8_t kCommandClear = 0x01;
constexpr uint8_t kCommandEntryMode = 0x06;   // kursor maju, layar diam
constexpr uint8_t kCommandDisplayOn = 0x0C;   // layar nyala, kursor mati
constexpr uint8_t kCommandFunctionSet = 0x28; // 4 bit, 2 baris, font 5x8
constexpr uint8_t kCommandSetCursor = 0x80;

bool probe(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

// Menyalin teks menjadi tepat satu baris LCD (16 karakter + NUL).
void fitLine(const char *text, char *out) {
  size_t i = 0;
  if (text != nullptr) {
    for (; i < settings::kLcdColumns && text[i] != '\0'; i++) {
      const unsigned char c = static_cast<unsigned char>(text[i]);
      out[i] = c >= 32 && c <= 126 ? static_cast<char>(c) : ' ';
    }
  }
  for (; i < settings::kLcdColumns; i++) {
    out[i] = ' ';
  }
  out[settings::kLcdColumns] = '\0';
}

}  // namespace

bool GateDisplay::begin(int8_t sdaPin, int8_t sclPin) {
  Wire.begin(sdaPin, sclPin);
  Wire.setClock(settings::kLcdI2cClockHz);

  // Cari backpack LCD: PCF8574 di 0x20-0x27, PCF8574A di 0x38-0x3F.
  // Alamat yang paling umum (0x27, lalu 0x3F) dicoba lebih dulu.
  const uint8_t preferred[] = {0x27, 0x3F};
  for (uint8_t candidate : preferred) {
    if (probe(candidate)) {
      address_ = candidate;
      break;
    }
  }
  if (address_ == 0) {
    for (uint8_t candidate = 0x20; candidate <= 0x27 && address_ == 0;
         candidate++) {
      if (probe(candidate)) {
        address_ = candidate;
      }
    }
    for (uint8_t candidate = 0x38; candidate <= 0x3F && address_ == 0;
         candidate++) {
      if (probe(candidate)) {
        address_ = candidate;
      }
    }
  }
  if (address_ == 0) {
    LOG_ERROR(
        "LCD I2C tidak ditemukan di SDA GPIO%d / SCL GPIO%d; "
        "firmware lanjut tanpa layar.",
        sdaPin, sclPin);
    present_ = false;
    return false;
  }
  present_ = true;

  // Urutan inisialisasi HD44780 mode 4 bit.
  delay(50);
  writeNibble(0x3, false);
  delay(5);
  writeNibble(0x3, false);
  delayMicroseconds(150);
  writeNibble(0x3, false);
  delayMicroseconds(150);
  writeNibble(0x2, false);
  command(kCommandFunctionSet);
  command(0x08);  // layar mati selama disiapkan
  command(kCommandClear);
  delay(2);
  command(kCommandEntryMode);
  command(kCommandDisplayOn);

  lastLine1_[0] = '\0';
  lastLine2_[0] = '\0';
  LOG_INFO("LCD I2C siap di alamat 0x%02X", address_);
  return true;
}

void GateDisplay::show(const char *line1, const char *line2) {
  if (!present_) {
    return;
  }
  char fitted1[17];
  char fitted2[17];
  fitLine(line1, fitted1);
  fitLine(line2, fitted2);
  if (strcmp(fitted1, lastLine1_) == 0 && strcmp(fitted2, lastLine2_) == 0) {
    return;
  }
  writeLine(0, fitted1);
  writeLine(1, fitted2);
  strcpy(lastLine1_, fitted1);
  strcpy(lastLine2_, fitted2);
}

void GateDisplay::writeLine(uint8_t row, const char *text) {
  command(static_cast<uint8_t>(kCommandSetCursor | (row == 0 ? 0x00 : 0x40)));
  for (size_t i = 0; i < settings::kLcdColumns; i++) {
    writeByte(static_cast<uint8_t>(text[i]), true);
  }
}

void GateDisplay::command(uint8_t value) { writeByte(value, false); }

void GateDisplay::writeByte(uint8_t value, bool isData) {
  writeNibble(static_cast<uint8_t>(value >> 4), isData);
  writeNibble(static_cast<uint8_t>(value & 0x0F), isData);
}

void GateDisplay::writeNibble(uint8_t nibble, bool isData) {
  const uint8_t base = static_cast<uint8_t>(
      (nibble << 4) | kBacklightBit | (isData ? kRsBit : 0));
  Wire.beginTransmission(address_);
  Wire.write(static_cast<uint8_t>(base | kEnableBit));
  Wire.endTransmission();
  delayMicroseconds(1);
  Wire.beginTransmission(address_);
  Wire.write(base);
  Wire.endTransmission();
  delayMicroseconds(50);
}
