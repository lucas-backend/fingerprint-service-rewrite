#include "HardwareTest.h"

#include <Wire.h>

#include "app_settings.h"
#include "board_pins.h"

namespace {
constexpr uint32_t kFingerWaitMs = 15000;
constexpr uint32_t kTrackGapMs = 3000;
constexpr uint8_t kLastTrack = 6;
}  // namespace

namespace hwtest {

void scanI2c(Print &out) {
  Wire.begin(pins::kLcdSda, pins::kLcdScl);
  int found = 0;
  for (uint8_t address = 1; address < 127; address++) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission() == 0) {
      out.printf("Perangkat di 0x%02X\n", address);
      found++;
    }
  }
  out.printf("%d perangkat ditemukan.\n", found);
}

void testLcd(LcdDisplay &lcd, Print &out) {
  if (!lcd.begin(pins::kLcdSda, pins::kLcdScl)) {
    out.println("LCD tidak terdeteksi.");
    return;
  }
  lcd.show("Uji LCD berhasil", "0123456789ABCDEF");
  out.println("LCD terdeteksi. Periksa dua baris teks di layar.");
}

void testAudio(AudioPlayer &audio, Print &out) {
  for (uint8_t track = 1; track <= kLastTrack; track++) {
    out.printf("Memutar /mp3/%04u.mp3\n", track);
    audio.play(track);
    delay(kTrackGapMs);
  }
  out.println("Selesai. Bila tidak ada suara, cek kartu microSD, kabel, dan speaker.");
}

void testSensor(R503Sensor &sensor, FingerprintImage &image, Print &out) {
  const uint32_t baud = sensor.begin(settings::kR503Baud, pins::kR503Rx, pins::kR503Tx);
  if (baud == 0) {
    out.println("R503 tidak menjawab. Cek catu 3.3V dan kabel TX/RX.");
    return;
  }
  out.printf("R503 menjawab pada %u baud. Tempelkan jari...\n", baud);

  const uint32_t startMs = millis();
  SensorStatus status = sensor.captureFinger();
  while (status != SensorStatus::Ok && millis() - startMs < kFingerWaitMs) {
    delay(200);
    status = sensor.captureFinger();
  }
  if (status != SensorStatus::Ok) {
    out.printf("Gagal: %s\n", toString(status));
    return;
  }

  const uint32_t downloadStartMs = millis();
  status = sensor.downloadImage(image);
  out.printf("Gambar: %s, %u byte, %lu ms\n", toString(status),
             static_cast<unsigned>(image.size), millis() - downloadStartMs);
}

}  // namespace hwtest
