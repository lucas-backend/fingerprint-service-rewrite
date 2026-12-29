#pragma once

#include <stdint.h>

// Layar LCD karakter 16x2 dengan backpack I2C PCF8574.
//
// Alamat I2C dicari otomatis di rentang PCF8574 (0x20-0x27) dan
// PCF8574A (0x38-0x3F), jadi tidak perlu tahu alamat backpack-nya
// (umumnya 0x27 atau 0x3F). Bila LCD tidak ditemukan, semua panggilan
// menjadi no-op dan firmware tetap berjalan tanpa layar.
class GateDisplay {
 public:
  // Mengembalikan true bila LCD ditemukan dan siap dipakai.
  bool begin(int8_t sdaPin, int8_t sclPin);

  // Menampilkan dua baris teks. Tiap baris dipotong/diisi spasi
  // menjadi tepat 16 karakter; karakter non-ASCII menjadi spasi.
  void show(const char *line1, const char *line2);

  bool isPresent() const { return present_; }
  uint8_t address() const { return address_; }

 private:
  void writeNibble(uint8_t nibble, bool isData);
  void writeByte(uint8_t value, bool isData);
  void command(uint8_t value);
  void writeLine(uint8_t row, const char *text);

  uint8_t address_ = 0;
  bool present_ = false;
  // Baris terakhir yang ditampilkan, supaya show() yang sama
  // tidak menulis ulang ke LCD lewat I2C.
  char lastLine1_[17] = "";
  char lastLine2_[17] = "";
};
