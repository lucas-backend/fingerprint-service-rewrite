#include "AudioPlayer.h"

namespace {
constexpr uint32_t kDfPlayerBaud = 9600;
// DFPlayer belum siap menerima perintah sesaat setelah dinyalakan.
constexpr uint32_t kPowerUpMs = 2000;
constexpr uint32_t kCardMountMs = 500;
}  // namespace

AudioPlayer::AudioPlayer(HardwareSerial &uart) : uart_(uart) {}

void AudioPlayer::begin(int8_t rxPin, int8_t txPin, uint8_t volume) {
  delay(kPowerUpMs);
  uart_.begin(kDfPlayerBaud, SERIAL_8N1, rxPin, txPin);
  player_.begin(uart_, /*isACK=*/false, /*doReset=*/true);
  delay(kCardMountMs);
  player_.volume(volume);
}

void AudioPlayer::play(uint8_t track) {
  if (track != 0) {
    player_.playMp3Folder(track);
  }
}
