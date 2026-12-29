#include "VoicePrompt.h"

#include <Log.h>

#include "app_settings.h"

// Protokol serial DFPlayer Mini: frame 10 byte pada 9600 baud.
//   7E FF 06 <perintah> <umpan balik> <param tinggi> <param rendah>
//   <checksum tinggi> <checksum rendah> EF
// Checksum adalah negatif jumlah byte ke-1 sampai ke-6.
namespace {

constexpr uint8_t kFrameStart = 0x7E;
constexpr uint8_t kFrameEnd = 0xEF;
constexpr uint8_t kVersion = 0xFF;
constexpr uint8_t kFrameLength = 0x06;
constexpr uint8_t kNoFeedback = 0x00;  // tanpa ACK; pesan selesai tetap dikirim

constexpr uint8_t kCommandSetVolume = 0x06;
constexpr uint8_t kCommandSelectDevice = 0x09;
constexpr uint8_t kCommandPlayMp3Folder = 0x12;  // /mp3/0001.mp3 dan seterusnya
constexpr uint8_t kCommandStop = 0x16;

constexpr uint8_t kDeviceTfCard = 0x02;
constexpr uint8_t kMaxVolume = 30;

// Pesan tak diminta dari DFPlayer.
constexpr uint8_t kMessageCardInserted = 0x3A;
constexpr uint8_t kMessageCardRemoved = 0x3B;
constexpr uint8_t kMessageFinishedUsb = 0x3C;
constexpr uint8_t kMessageFinishedTf = 0x3D;
constexpr uint8_t kMessageFinishedFlash = 0x3E;
constexpr uint8_t kMessageError = 0x40;

bool checksumOk(const uint8_t *frame) {
  uint16_t sum = 0;
  for (size_t i = 1; i <= 6; i++) {
    sum = static_cast<uint16_t>(sum + frame[i]);
  }
  const uint16_t checksum =
      static_cast<uint16_t>((frame[7] << 8) | frame[8]);
  return static_cast<uint16_t>(sum + checksum) == 0;
}

}  // namespace

VoicePrompt::VoicePrompt(HardwareSerial &uart) : uart_(uart) {}

void VoicePrompt::begin(uint32_t baud, int8_t rxPin, int8_t txPin,
                        uint8_t volume) {
  uart_.begin(baud, SERIAL_8N1, rxPin, txPin);
  // DFPlayer butuh waktu setelah daya masuk sebelum menerima perintah;
  // perintah yang dikirim terlalu cepat diabaikan modul.
  delay(settings::kAudioStartupDelayMs);
  sendCommand(kCommandSelectDevice, kDeviceTfCard);
  delay(200);
  const uint8_t clampedVolume = volume > kMaxVolume ? kMaxVolume : volume;
  sendCommand(kCommandSetVolume, clampedVolume);
  LOG_INFO("DFPlayer siap: kartu TF, volume %u", clampedVolume);
}

void VoicePrompt::playTrack(uint16_t track) {
  if (track == 0) {
    return;
  }
  sendCommand(kCommandPlayMp3Folder, track);
  playing_ = true;
  currentTrack_ = track;
  startedMs_ = millis();
  LOG_INFO("Suara: memutar /mp3/%04u.mp3", track);
}

void VoicePrompt::stop() {
  if (!playing_) {
    return;
  }
  sendCommand(kCommandStop, 0);
  playing_ = false;
  currentTrack_ = 0;
}

void VoicePrompt::loop() {
  while (uart_.available()) {
    const uint8_t byte = static_cast<uint8_t>(uart_.read());
    if (frameLength_ == 0 && byte != kFrameStart) {
      continue;  // lewati byte sampah sampai awal frame
    }
    frame_[frameLength_++] = byte;
    if (frameLength_ < sizeof(frame_)) {
      continue;
    }
    frameLength_ = 0;
    if (frame_[1] == kVersion && frame_[2] == kFrameLength &&
        frame_[9] == kFrameEnd && checksumOk(frame_)) {
      handleFrame(frame_);
    }
  }

  // Pengaman bila pesan selesai tidak pernah datang (modul tidak
  // terpasang, file hilang tanpa pesan galat, dan sebagainya):
  // jangan sampai status "sedang memutar" menggantung selamanya.
  if (playing_ && millis() - startedMs_ > settings::kAudioMaxPlayMs) {
    LOG_ERROR(
        "DFPlayer tidak mengirim pesan selesai untuk track %u; "
        "dianggap selesai.",
        currentTrack_);
    playing_ = false;
    currentTrack_ = 0;
  }
}

void VoicePrompt::handleFrame(const uint8_t *frame) {
  const uint8_t message = frame[3];
  const uint16_t parameter =
      static_cast<uint16_t>((frame[5] << 8) | frame[6]);
  switch (message) {
    case kMessageFinishedUsb:
    case kMessageFinishedTf:
    case kMessageFinishedFlash:
      // DFPlayer kadang mengirim pesan selesai dua kali; yang kedua
      // tidak mengubah apa pun karena playing_ sudah false.
      if (playing_) {
        LOG_INFO("Suara: track %u selesai", currentTrack_);
      }
      playing_ = false;
      currentTrack_ = 0;
      break;
    case kMessageError:
      LOG_ERROR("DFPlayer galat %u (track %u)", parameter, currentTrack_);
      playing_ = false;
      currentTrack_ = 0;
      break;
    case kMessageCardInserted:
      LOG_INFO("DFPlayer: kartu TF terpasang");
      break;
    case kMessageCardRemoved:
      LOG_ERROR("DFPlayer: kartu TF dilepas");
      playing_ = false;
      currentTrack_ = 0;
      break;
    default:
      break;
  }
}

void VoicePrompt::sendCommand(uint8_t command, uint16_t parameter) {
  uint8_t frame[10] = {
      kFrameStart,
      kVersion,
      kFrameLength,
      command,
      kNoFeedback,
      static_cast<uint8_t>(parameter >> 8),
      static_cast<uint8_t>(parameter & 0xFF),
      0,
      0,
      kFrameEnd,
  };
  uint16_t sum = 0;
  for (size_t i = 1; i <= 6; i++) {
    sum = static_cast<uint16_t>(sum + frame[i]);
  }
  const uint16_t checksum = static_cast<uint16_t>(0 - sum);
  frame[7] = static_cast<uint8_t>(checksum >> 8);
  frame[8] = static_cast<uint8_t>(checksum & 0xFF);
  uart_.write(frame, sizeof(frame));
  uart_.flush();
}
