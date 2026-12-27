// Firmware gerbang: identifikasi sidik jari lewat WiFi, dan registrasi lewat USB
// bila halaman web admin memintanya.

#include <Arduino.h>
#include <AudioPlayer.h>
#include <GateController.h>
#include <IdentifyClient.h>
#include <LcdDisplay.h>
#include <Log.h>
#include <R503Sensor.h>
#include <WifiLink.h>

#include "EnrollMode.h"
#include "GateHardware.h"
#include "RemoteAccess.h"
#include "app_settings.h"
#include "board_pins.h"
#include "root_ca.h"

// Kredensial dari include/config.h (gitignored) atau build_flags.
#if __has_include("config.h")
#include "config.h"
#endif

#if !defined(WIFI_SSID) || !defined(WIFI_PASSWORD) || !defined(SERVER_URL)
#error "WIFI_SSID, WIFI_PASSWORD, dan SERVER_URL harus ada di include/config.h atau build_flags"
#endif
#ifndef DEVICE_KEY
#define DEVICE_KEY ""
#endif
#ifndef REMOTE_PASSWORD
#define REMOTE_PASSWORD ""
#endif
#ifndef SERVER_ROOT_CA
#define SERVER_ROOT_CA kDefaultRootCa
#endif

namespace {

HardwareSerial r503Uart(2);
HardwareSerial audioUart(1);

R503Sensor sensor(r503Uart);
LcdDisplay lcd;
AudioPlayer audio(audioUart);
WifiLink wifi;
IdentifyClient client(SERVER_URL, DEVICE_KEY, SERVER_ROOT_CA);

GateHardware hardware(sensor, client, wifi, lcd, audio);
GateController gate(hardware, {settings::kFingerPollMs, settings::kSensorRetryMs,
                               settings::kImageSettleDelayMs, settings::kResultHoldMs});

RemoteAccess remote(REMOTE_PASSWORD, {sensor, lcd, audio, hardware, gate, wifi});

EnrollMode enrollMode(Serial, sensor, hardware.image(), lcd, audio);
station::Session enrollment(enrollMode,
                            {settings::kStationFingerTimeoutMs, settings::kStationPollMs,
                             settings::kImageSettleDelayMs, settings::kStationIdleMs});

// Untuk uji tahan: heap terendah tidak boleh terus turun.
void reportHeap() {
  static uint32_t lastReportMs = 0;
  if (millis() - lastReportMs < settings::kHeapReportMs) {
    return;
  }
  lastReportMs = millis();
  LOG_INFO("Uptime %lu menit, heap bebas %u, terendah %u", millis() / 60000UL,
           ESP.getFreeHeap(), ESP.getMinFreeHeap());
}

}  // namespace

void setup() {
  // Kecepatan stasiun registrasi, karena port ini juga dipakai halaman web.
  Serial.setTxBufferSize(2048);
  Serial.begin(settings::kStationBaud);

  lcd.begin(pins::kLcdSda, pins::kLcdScl);
  hardware.show(GateEvent::Booting, "", false);
  audio.begin(pins::kAudioRx, pins::kAudioTx, settings::kAudioVolume);

  const uint32_t baud = sensor.begin(settings::kR503Baud, pins::kR503Rx, pins::kR503Tx);
  if (baud == 0) {
    LOG_ERROR("R503 tidak menjawab.");
  } else {
    LOG_INFO("R503 siap pada %u baud.", baud);
  }

  if (strlen(DEVICE_KEY) == 0) {
    LOG_INFO("DEVICE_KEY kosong: backend yang mewajibkannya akan menolak alat ini.");
  }
  if (strlen(REMOTE_PASSWORD) == 0) {
    LOG_INFO("REMOTE_PASSWORD kosong: konsol WiFi dan OTA mati.");
  }
  wifi.begin(WIFI_SSID, WIFI_PASSWORD);
}

void loop() {
  wifi.keepAlive();

  // Selama registrasi, pemindaian dan konsol WiFi berhenti.
  if (enrollment.poll()) {
    gate.redraw();
  }
  if (enrollment.active()) {
    delay(1);
    return;
  }

  remote.poll();
  gate.tick();
  reportHeap();
  delay(5);
}
