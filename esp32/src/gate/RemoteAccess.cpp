#include "RemoteAccess.h"

#include <ArduinoOTA.h>
#include <HardwareTest.h>
#include <Log.h>
#include <WiFi.h>
#include <string.h>

namespace {
constexpr char kHostname[] = "gerbang-sidikjari";
constexpr size_t kMinPasswordLength = 8;
constexpr uint32_t kShowIpMs = 3000;
}  // namespace

RemoteAccess::RemoteAccess(const char *password, const Devices &devices)
    : password_(password),
      enabled_(strlen(password) >= kMinPasswordLength &&
               strlen(password) <= ConsoleSession::kMaxLine),
      devices_(devices),
      console_(password) {}

void RemoteAccess::poll() {
  if (!enabled_ || !devices_.wifi.connected()) {
    return;
  }
  if (!started_) {
    start();
  }
  ArduinoOTA.handle();
  if (console_.poll()) {
    run(console_.command());
  }
}

void RemoteAccess::start() {
  started_ = true;

  ArduinoOTA.setHostname(kHostname);
  ArduinoOTA.setPassword(password_);
  ArduinoOTA.onStart([this]() {
    devices_.lcd.show("Update firmware", "Jangan dicabut");
    LOG_INFO("OTA mulai.");
  });
  // Bila berhasil, ESP32 restart sendiri.
  ArduinoOTA.onError([this](ota_error_t error) {
    LOG_ERROR("OTA gagal (kode %u).", static_cast<unsigned>(error));
    devices_.gate.redraw();
  });
  ArduinoOTA.begin();
  console_.begin();

  // Tanpa kabel USB, layar adalah cara mengetahui alamat alat.
  const String ip = WiFi.localIP().toString();
  devices_.lcd.show("IP alat:", ip.c_str());
  LOG_INFO("Konsol WiFi dan OTA aktif di %s.", ip.c_str());
  delay(kShowIpMs);
  devices_.gate.redraw();
}

void RemoteAccess::run(const char *command) {
  if (strcmp(command, "status") == 0) {
    printStatus();
  } else if (strcmp(command, "i") == 0) {
    hwtest::scanI2c(console_);
  } else if (strcmp(command, "l") == 0) {
    hwtest::testLcd(devices_.lcd, console_);
    delay(kShowIpMs);
    devices_.gate.redraw();
  } else if (strcmp(command, "a") == 0) {
    hwtest::testAudio(devices_.audio, console_);
  } else if (strcmp(command, "r") == 0) {
    hwtest::testSensor(devices_.sensor, devices_.hardware.image(), console_);
    devices_.gate.redraw();
  } else if (strcmp(command, "restart") == 0) {
    console_.println("Restart...");
    console_.close();
    delay(200);
    ESP.restart();
  } else if (strcmp(command, "exit") == 0) {
    console_.close();
    return;
  } else {
    console_.println("status, i (I2C), l (LCD), a (suara), r (sensor), restart, exit");
  }
  console_.print("> ");
}

void RemoteAccess::printStatus() {
  console_.printf("IP %s, WiFi %d dBm\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
  console_.printf("Uptime %lu menit, heap bebas %u, terendah %u\n", millis() / 60000UL,
                  ESP.getFreeHeap(), ESP.getMinFreeHeap());
  const SensorStatus sensor = devices_.sensor.captureFinger();
  console_.printf("Sensor: %s\n",
                  sensor == SensorStatus::Ok || sensor == SensorStatus::NoFinger
                      ? "siap"
                      : toString(sensor));
}
