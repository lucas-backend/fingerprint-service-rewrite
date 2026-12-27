// Firmware stasiun registrasi: menunggu perintah dari komputer lewat USB, lalu
// mengirim gambar sidik jari sebagai frame biner. Format di StationProtocol.h.
// Tidak memakai WiFi, dan tidak boleh mencetak teks ke Serial.

#include <Arduino.h>
#include <SerialStationPorts.h>

#include "app_settings.h"
#include "board_pins.h"

namespace {

HardwareSerial r503Uart(2);
R503Sensor sensor(r503Uart);
FingerprintImage image;
SerialStationPorts ports(Serial, sensor, image);
station::Session session(ports, {settings::kStationFingerTimeoutMs, settings::kStationPollMs,
                                 settings::kImageSettleDelayMs, settings::kStationIdleMs});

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
  session.poll();
  delay(1);
}
