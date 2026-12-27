// Firmware gerbang: ambil gambar sidik jari dari R503, kirim ke server.

#include <Arduino.h>
#include <IdentifyClient.h>
#include <Log.h>
#include <R503Sensor.h>
#include <SerialMenu.h>
#include <WebSocketControl.h>
#include <WifiLink.h>

#include "board_pins.h"
#include "app_settings.h"

// Kredensial dari include/config.h (gitignored) atau build_flags.
#if __has_include("config.h")
#include "config.h"
#endif

#if !defined(WIFI_SSID) || !defined(WIFI_PASSWORD)
#error "WIFI_SSID dan WIFI_PASSWORD harus ada di include/config.h atau build_flags"
#endif
#if !defined(SERVER_URL) || !defined(SERVER_ENROLL_URL)
#error "SERVER_URL dan SERVER_ENROLL_URL harus ada di include/config.h atau build_flags"
#endif
#ifndef WEBSOCKET_TOKEN
#error "WEBSOCKET_TOKEN harus ada di include/config.h atau build_flags"
#endif

namespace {

HardwareSerial r503Uart(2);
R503Sensor sensor(r503Uart);
FingerprintImage image;

WifiLink wifi;
IdentifyClient client(SERVER_URL, SERVER_ENROLL_URL);

DeviceMode deviceMode;
SerialMenu serialMenu(deviceMode);
WebSocketControl webSocket(deviceMode, settings::kWebSocketPort, WEBSOCKET_TOKEN);

void sendImage() {
  const bool sent = deviceMode.isEnrolling()
                        ? client.enroll(image, deviceMode.enrollmentUserId())
                        : client.identify(image);
  LOG_INFO(">>> Upload ke server %s <<<", sent ? "BERHASIL" : "GAGAL");
}

// Satu putaran: potret jari, pindahkan gambarnya, lalu kirim.
void scanFinger() {
  LOG_INFO("\nMode aktif: %s. Tempelkan jari...",
           deviceMode.isEnrolling() ? "ENROLLMENT" : "IDENTIFICATION");

  const SensorStatus captured = sensor.captureFinger();
  if (captured != SensorStatus::Ok) {
    LOG_INFO("Gagal mengambil fingerprint: %s", toString(captured));
    delay(settings::kCaptureRetryDelayMs);
    return;
  }
  delay(settings::kImageSettleDelayMs);

  const SensorStatus downloaded = sensor.downloadImage(image);
  if (downloaded != SensorStatus::Ok) {
    LOG_ERROR("UpImage gagal: %s (%u byte). Gambar tidak dikirim.", toString(downloaded),
              static_cast<unsigned>(image.size));
  } else {
    sendImage();
  }
  delay(settings::kScanCooldownMs);
}

}  // namespace

void setup() {
  Serial.begin(settings::kSerialBaud);
  Serial.setTimeout(settings::kSerialTimeoutMs);

  sensor.begin(settings::kR503Baud, pins::kR503Rx, pins::kR503Tx);
  wifi.begin(WIFI_SSID, WIFI_PASSWORD);
  webSocket.begin();
  serialMenu.printHelp();

  delay(1000);
}

void loop() {
  wifi.keepAlive();
  webSocket.loop();
  serialMenu.poll();
  scanFinger();
}
