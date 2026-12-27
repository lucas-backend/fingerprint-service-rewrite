#pragma once

#include <AudioPlayer.h>
#include <LcdDisplay.h>
#include <SerialStationPorts.h>

// Mode registrasi di gerbang: protokol stasiun lewat USB, ditambah petunjuk di
// layar dan bunyi saat satu sampel terbaca.
class EnrollMode : public SerialStationPorts {
 public:
  EnrollMode(HardwareSerial &serial, R503Sensor &sensor, FingerprintImage &image,
             LcdDisplay &lcd, AudioPlayer &audio);

  void show(station::Prompt prompt) override;

 private:
  LcdDisplay &lcd_;
  AudioPlayer &audio_;
};
