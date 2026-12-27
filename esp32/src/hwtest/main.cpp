// Uji hardware satu per satu lewat Serial Monitor (115200). Tidak memakai WiFi.

#include <Arduino.h>
#include <AudioPlayer.h>
#include <FingerprintImage.h>
#include <HardwareTest.h>
#include <LcdDisplay.h>
#include <R503Sensor.h>

#include "app_settings.h"
#include "board_pins.h"

namespace {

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

void run(char command) {
  switch (command) {
    case 'i':
      hwtest::scanI2c(Serial);
      break;
    case 'l':
      hwtest::testLcd(lcd, Serial);
      break;
    case 'a':
      hwtest::testAudio(audio, Serial);
      break;
    case 'r':
      hwtest::testSensor(sensor, image, Serial);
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
