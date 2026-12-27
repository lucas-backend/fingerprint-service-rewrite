#pragma once

#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>

// DFPlayer Mini. Perintah dikirim tanpa menunggu balasan, jadi gerbang tetap
// berjalan walau modulnya rusak atau dicabut.
class AudioPlayer {
 public:
  explicit AudioPlayer(HardwareSerial &uart);

  void begin(int8_t rxPin, int8_t txPin, uint8_t volume);

  // Memutar /mp3/000<track>.mp3 dan langsung kembali.
  void play(uint8_t track);

 private:
  HardwareSerial &uart_;
  DFRobotDFPlayerMini player_;
};
