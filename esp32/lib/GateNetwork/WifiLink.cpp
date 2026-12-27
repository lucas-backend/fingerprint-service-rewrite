#include "WifiLink.h"

#include <Log.h>
#include <WiFi.h>

#include "app_settings.h"

void WifiLink::begin(const char *ssid, const char *password) {
  WiFi.begin(ssid, password);
  WiFi.setAutoReconnect(true);

  LOG_INFO("Menghubungkan WiFi...");
  const uint32_t startMs = millis();
  while (WiFi.status() != WL_CONNECTED &&
         millis() - startMs < settings::kWifiConnectTimeoutMs) {
    delay(500);
  }

  if (WiFi.status() == WL_CONNECTED) {
    LOG_INFO("WiFi terhubung. IP ESP32: %s", WiFi.localIP().toString().c_str());
  } else {
    LOG_INFO("WiFi belum terhubung; akan mencoba kembali.");
  }
}

void WifiLink::keepAlive() {
  if (WiFi.status() == WL_CONNECTED ||
      millis() - lastRetryMs_ < settings::kWifiRetryIntervalMs) {
    return;
  }
  lastRetryMs_ = millis();
  WiFi.reconnect();
}

bool WifiLink::connected() const { return WiFi.status() == WL_CONNECTED; }
