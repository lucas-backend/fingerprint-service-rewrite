#pragma once

#include <stdint.h>

// Sambungan WiFi: menyambung saat boot dan mencoba lagi bila terputus.
class WifiLink {
 public:
  void begin(const char *ssid, const char *password);

  // Panggil di setiap loop().
  void keepAlive();

  bool connected() const;

 private:
  uint32_t lastRetryMs_ = 0;
};
