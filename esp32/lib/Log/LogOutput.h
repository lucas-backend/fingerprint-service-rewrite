#pragma once

#include <Arduino.h>

// Menulis ke Serial dan, bila ada, ke satu tujuan tambahan.
class LogOutput : public Print {
 public:
  // nullptr menghentikan salinan.
  void mirrorTo(Print *mirror) { mirror_ = mirror; }

  size_t write(uint8_t byte) override;
  size_t write(const uint8_t *data, size_t length) override;

 private:
  Print *mirror_ = nullptr;
};

extern LogOutput logOutput;
