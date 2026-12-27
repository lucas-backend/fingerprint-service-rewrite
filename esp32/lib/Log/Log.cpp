#include "LogOutput.h"

LogOutput logOutput;

size_t LogOutput::write(uint8_t byte) { return write(&byte, 1); }

size_t LogOutput::write(const uint8_t *data, size_t length) {
  Serial.write(data, length);
  if (mirror_ != nullptr) {
    mirror_->write(data, length);
  }
  return length;
}
