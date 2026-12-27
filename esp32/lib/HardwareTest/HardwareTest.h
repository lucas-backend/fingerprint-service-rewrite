#pragma once

#include <Arduino.h>
#include <AudioPlayer.h>
#include <FingerprintImage.h>
#include <LcdDisplay.h>
#include <R503Sensor.h>

// Uji hardware satu per satu. Hasilnya ditulis ke `out` (Serial atau konsol WiFi).
// Semua fungsi menunggu sampai ujinya selesai.
namespace hwtest {

void scanI2c(Print &out);
void testLcd(LcdDisplay &lcd, Print &out);
void testAudio(AudioPlayer &audio, Print &out);
void testSensor(R503Sensor &sensor, FingerprintImage &image, Print &out);

}  // namespace hwtest
