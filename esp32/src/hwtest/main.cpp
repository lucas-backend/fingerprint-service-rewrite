// Uji hardware satu per satu lewat Serial Monitor (115200). Tidak memakai WiFi.

#include <Arduino.h>
#include <AudioPlayer.h>
#include <Feedback.h>
#include <FingerprintImage.h>
#include <LcdDisplay.h>
#include <R503Sensor.h>
#include <Wire.h>

#include "app_settings.h"
#include "board_pins.h"

namespace {

constexpr uint32_t kFingerWaitMs = 15000;
constexpr uint32_t kTrackGapMs = 3000;
constexpr uint8_t kLastTrack = 6;

HardwareSerial r503Uart(2);
HardwareSerial audioUart(1);
R503Sensor sensor(r503Uart);
LcdDisplay lcd;
AudioPlayer audio(audioUart);
FingerprintImage image;

void printMenu() {
  Serial.println("\n=== UJI HARDWARE ===");
  Serial.println("i  cari perangkat I2C");
  Serial.println("l  uji LCD");
  Serial.println("a  putar 0001.mp3 sampai 0006.mp3");
  Serial.println("r  uji sensor R503");
}

void scanI2c() {
  Wire.begin(pins::kLcdSda, pins::kLcdScl);
  int found = 0;
  for (uint8_t address = 1; address < 127; address++) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission() == 0) {
      Serial.printf("Perangkat di 0x%02X\n", address);
      found++;
    }
  }
  Serial.printf("%d perangkat ditemukan.\n", found);
}

void testLcd() {
  if (lcd.begin(pins::kLcdSda, pins::kLcdScl)) {
    lcd.show("Uji LCD berhasil", "0123456789ABCDEF");
    Serial.println("LCD terdeteksi. Periksa dua baris teks di layar.");
  }
}

void testAudio() {
  for (uint8_t track = 1; track <= kLastTrack; track++) {
    Serial.printf("Memutar /mp3/%04u.mp3\n", track);
    audio.play(track);
    delay(kTrackGapMs);
  }
  Serial.println("Selesai. Bila tidak ada suara, cek kartu microSD, kabel, dan speaker.");
}

void testSensor() {
  const uint32_t baud = sensor.begin(settings::kR503Baud, pins::kR503Rx, pins::kR503Tx);
  if (baud == 0) {
    Serial.println("R503 tidak menjawab. Cek catu 3.3V dan kabel TX/RX.");
    return;
  }
  Serial.printf("R503 menjawab pada %u baud. Tempelkan jari...\n", baud);

  const uint32_t startMs = millis();
  SensorStatus status = sensor.captureFinger();
  while (status != SensorStatus::Ok && millis() - startMs < kFingerWaitMs) {
    delay(200);
    status = sensor.captureFinger();
  }
  if (status != SensorStatus::Ok) {
    Serial.printf("Gagal: %s\n", toString(status));
    return;
  }

  const uint32_t downloadStartMs = millis();
  status = sensor.downloadImage(image);
  Serial.printf("Gambar: %s, %u byte, %lu ms\n", toString(status),
                static_cast<unsigned>(image.size), millis() - downloadStartMs);
}

void run(char command) {
  switch (command) {
    case 'i':
      scanI2c();
      break;
    case 'l':
      testLcd();
      break;
    case 'a':
      testAudio();
      break;
    case 'r':
      testSensor();
      break;
    case '\r':
    case '\n':
      return;
    default:
      break;
  }
  printMenu();
}

}  // namespace

void setup() {
  Serial.begin(settings::kSerialBaud);
  delay(500);
  audio.begin(pins::kAudioRx, pins::kAudioTx, settings::kAudioVolume);
  printMenu();
}

void loop() {
  if (Serial.available()) {
    run(static_cast<char>(Serial.read()));
  }
}
