#pragma once

#include <Arduino.h>

#include "DeviceMode.h"

// Menu admin lewat Serial Monitor (115200 baud, line ending Newline).
class SerialMenu {
 public:
  explicit SerialMenu(DeviceMode &mode);

  void printHelp() const;

  // Panggil di setiap loop(); membaca satu perintah bila ada.
  void poll();

 private:
  void startInteractiveEnrollment();
  void enroll(const String &userId);
  void printStatus() const;

  DeviceMode &mode_;
};
