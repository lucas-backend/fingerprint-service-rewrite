// Firmware stasiun registrasi: menunggu perintah dari komputer lewat USB, lalu
// mengirim gambar sidik jari sebagai frame biner. Format di StationProtocol.h.
// Tidak memakai WiFi, dan tidak boleh mencetak teks ke Serial.

#include <Arduino.h>
#include <FingerprintImage.h>
#include <R503Sensor.h>
#include <StationProtocol.h>

#include "app_settings.h"
#include "board_pins.h"

namespace {

constexpr uint8_t kMaxNoResponse = 3;

HardwareSerial r503Uart(2);
R503Sensor sensor(r503Uart);
FingerprintImage image;
station::CommandReader reader;
bool mustLiftFinger = false;  // supaya 3 sampel tidak berasal dari satu tempelan

void sendFrame(station::Status status, const uint8_t *payload = nullptr, size_t size = 0) {
  uint8_t header[station::kHeaderSize];
  uint8_t trailer[station::kCrcSize];
  station::buildHeader(status, static_cast<uint16_t>(size), header);
  station::buildTrailer(header, payload, size, trailer);

  Serial.write(header, sizeof(header));
  if (size > 0) {
    Serial.write(payload, size);
  }
  Serial.write(trailer, sizeof(trailer));
  Serial.flush();
}

// Selama menunggu jari, hanya ABORT yang diperhatikan.
bool abortRequested() {
  while (Serial.available()) {
    if (reader.feed(static_cast<char>(Serial.read())) == station::Command::Abort) {
      return true;
    }
  }
  return false;
}

// Status::Ok berarti jari siap dibaca; NoFinger berarti waktu tunggu habis.
station::Status waitForFinger(bool &aborted) {
  const uint32_t startMs = millis();
  uint8_t noResponse = 0;

  while (millis() - startMs < settings::kStationFingerTimeoutMs) {
    if (abortRequested()) {
      aborted = true;
      return station::Status::NoFinger;
    }
    const SensorStatus status = sensor.captureFinger();
    if (status == SensorStatus::NoResponse && ++noResponse >= kMaxNoResponse) {
      return station::Status::SensorFailed;
    }
    if (status == SensorStatus::NoFinger) {
      mustLiftFinger = false;
    } else if (status == SensorStatus::Ok && !mustLiftFinger) {
      return station::Status::Ok;
    }
    delay(settings::kStationPollMs);
  }
  return station::Status::NoFinger;
}

void capture() {
  bool aborted = false;
  station::Status status = waitForFinger(aborted);
  if (status == station::Status::Ok) {
    delay(settings::kImageSettleDelayMs);
    if (sensor.downloadImage(image) != SensorStatus::Ok) {
      status = station::Status::SensorFailed;
    }
  }

  // Capture yang dibatalkan tidak dibalas sama sekali, juga bila ABORT datang
  // saat gambar sedang dibaca. Kalau dibalas, komputer bisa menganggapnya
  // jawaban untuk capture berikutnya (milik user lain).
  if (aborted || abortRequested()) {
    mustLiftFinger = true;
    return;
  }

  if (status != station::Status::Ok) {
    sendFrame(status);
    return;
  }
  mustLiftFinger = true;
  sendFrame(status, image.data, image.size);
}

void handle(station::Command command) {
  switch (command) {
    case station::Command::Ping:
      sendFrame(station::Status::Ok);
      break;
    case station::Command::Capture:
      capture();
      break;
    case station::Command::Unknown:
      sendFrame(station::Status::UnknownCommand);
      break;
    case station::Command::Abort:  // tidak ada capture yang berjalan
    case station::Command::None:
      break;
  }
}

}  // namespace

void setup() {
  Serial.setTxBufferSize(2048);
  Serial.begin(settings::kStationBaud);
  sensor.begin(settings::kR503Baud, pins::kR503Rx, pins::kR503Tx);

  // Perintah yang masuk selama boot dibuang, supaya PING yang diulang komputer
  // tidak dijawab berkali-kali.
  while (Serial.available()) {
    Serial.read();
  }
}

void loop() {
  while (Serial.available()) {
    handle(reader.feed(static_cast<char>(Serial.read())));
  }
  delay(1);
}
