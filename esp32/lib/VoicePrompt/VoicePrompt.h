#pragma once

#include <Arduino.h>
#include <stdint.h>

// Pemutar suara DFPlayer Mini lewat UART.
//
// File suara ada di folder /mp3 pada kartu TF, bernama 0001.mp3,
// 0002.mp3, dan seterusnya. playTrack(1) memutar /mp3/0001.mp3
// (perintah DFPlayer 0x12, khusus folder mp3).
class VoicePrompt {
 public:
  explicit VoicePrompt(HardwareSerial &uart);

  // Menyiapkan UART, memilih kartu TF, dan mengatur volume (0-30).
  void begin(uint32_t baud, int8_t rxPin, int8_t txPin, uint8_t volume);

  // Membaca pesan selesai/galat dari DFPlayer. Panggil tiap putaran loop.
  void loop();

  void playTrack(uint16_t track);
  void stop();

  bool isPlaying() const { return playing_; }
  uint16_t playingTrack() const { return playing_ ? currentTrack_ : 0; }

 private:
  void sendCommand(uint8_t command, uint16_t parameter);
  void handleFrame(const uint8_t *frame);

  HardwareSerial &uart_;
  bool playing_ = false;
  uint16_t currentTrack_ = 0;
  uint32_t startedMs_ = 0;

  // Penampung satu frame balasan DFPlayer (selalu 10 byte).
  uint8_t frame_[10];
  size_t frameLength_ = 0;
};
