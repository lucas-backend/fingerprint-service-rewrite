// Firmware gerbang: ambil gambar sidik jari dari R503, kirim ke server,
// lalu tampilkan hasil di LCD dan putar suara berdasarkan balasan server.
//
// Urutan suara yang dijaga di sini:
//   1. Saat perangkat siap, "tempel jari" (/mp3/0005.mp3) diputar sekali.
//   2. Begitu jari menempel, tidak ada suara baru. Suara yang sedang
//      berjalan dihentikan, dan perangkat diam selama gambar dikirim
//      dan balasan server ditunggu.
//   3. Suara hasil hanya diputar setelah balasan server diterima dan
//      dibaca (lihat GateResult untuk pemetaan file suaranya).

#include <Arduino.h>
#include <GateDisplay.h>
#include <GateResult.h>
#include <IdentifyClient.h>
#include <Log.h>
#include <R503Sensor.h>
#include <SerialMenu.h>
#include <VoicePrompt.h>
#include <WebSocketControl.h>
#include <WifiLink.h>

#include "board_pins.h"
#include "app_settings.h"

// Kredensial dari include/config.h (gitignored) atau build_flags.
#if __has_include("config.h")
#include "config.h"
#endif

#if !defined(WIFI_SSID) || !defined(WIFI_PASSWORD)
#error "WIFI_SSID dan WIFI_PASSWORD harus ada di include/config.h atau build_flags"
#endif
#if !defined(SERVER_URL) || !defined(SERVER_ENROLL_URL)
#error "SERVER_URL dan SERVER_ENROLL_URL harus ada di include/config.h atau build_flags"
#endif
#ifndef WEBSOCKET_TOKEN
#error "WEBSOCKET_TOKEN harus ada di include/config.h atau build_flags"
#endif

namespace {

HardwareSerial r503Uart(2);
R503Sensor sensor(r503Uart);
FingerprintImage image;

// UART1 untuk DFPlayer; UART2 dipakai sensor, UART0 Serial Monitor.
HardwareSerial audioUart(1);
VoicePrompt voice(audioUart);

// LCD I2C 16x2 di GPIO21/22. Tulisannya mengikuti tahap alat:
// menyiapkan alat -> menghubungkan WiFi -> tempel jari -> memproses
// -> hasil dari server. Tanpa kode ini LCD akan menampilkan teks
// terakhir dari firmware sebelumnya selamanya.
GateDisplay display;

WifiLink wifi;
IdentifyClient client(SERVER_URL, SERVER_ENROLL_URL);

DeviceMode deviceMode;
SerialMenu serialMenu(deviceMode);
WebSocketControl webSocket(deviceMode, settings::kWebSocketPort, WEBSOCKET_TOKEN);

// "Tempel jari" hanya diumumkan sekali untuk satu giliran siap.
// Diatur ulang setelah satu scan selesai atau mode berganti.
bool promptAnnounced = false;
bool lastEnrolling = false;

void announceReadyIfNeeded() {
  if (deviceMode.isEnrolling() != lastEnrolling) {
    lastEnrolling = deviceMode.isEnrolling();
    promptAnnounced = false;
  }
  if (promptAnnounced || voice.isPlaying()) {
    return;
  }
  LOG_INFO("\nMode aktif: %s. Tempelkan jari...",
           deviceMode.isEnrolling() ? "ENROLLMENT" : "IDENTIFICATION");
  display.show("Tempel jari",
               deviceMode.isEnrolling() ? "Registrasi" : "Siap absen");
  voice.playTrack(static_cast<uint16_t>(VoiceTrack::PlaceFinger));
  promptAnnounced = true;
}

void sendImage() {
  const bool enrolling = deviceMode.isEnrolling();
  const ServerReply reply =
      enrolling ? client.enroll(image, deviceMode.enrollmentUserId())
                : client.identify(image);
  const bool sent = reply.httpCode >= 200 && reply.httpCode < 300;
  LOG_INFO(">>> Upload ke server %s <<<", sent ? "BERHASIL" : "GAGAL");

  // Titik ini balasan server sudah diterima utuh. Baru sekarang suara
  // hasil boleh diputar; sebelum ini perangkat sengaja diam.
  const GateDecision decision =
      enrolling ? decideEnrollSound(reply.httpCode, reply.body.c_str())
                : decideIdentifySound(reply.httpCode, reply.body.c_str());
  LOG_INFO("Keputusan suara: %s (%s)", toString(decision.track),
           decision.reason);
  display.show(decision.displayLine1, decision.displayLine2);
  if (decision.track != VoiceTrack::None) {
    voice.playTrack(static_cast<uint16_t>(decision.track));
  }
}

// Satu putaran: umumkan siap, potret jari, pindahkan gambarnya, kirim.
void scanFinger() {
  announceReadyIfNeeded();

  const SensorStatus captured = sensor.captureFinger();
  if (captured != SensorStatus::Ok) {
    if (captured == SensorStatus::NoFinger) {
      // Masih menunggu jari yang sama; suara "tempel jari" tidak diulang.
      delay(settings::kNoFingerRetryDelayMs);
    } else {
      LOG_INFO("Gagal mengambil fingerprint: %s", toString(captured));
      delay(settings::kCaptureRetryDelayMs);
    }
    return;
  }

  // Jari sudah menempel: hentikan suara apa pun yang sedang berjalan
  // dan diam sampai balasan server diterima di sendImage().
  // LCD boleh berubah sekarang; yang ditunda hanya suaranya.
  voice.stop();
  display.show("Memproses...", "Mohon tunggu");
  promptAnnounced = false;
  delay(settings::kImageSettleDelayMs);

  const SensorStatus downloaded = sensor.downloadImage(image);
  if (downloaded != SensorStatus::Ok) {
    LOG_ERROR("UpImage gagal: %s (%u byte). Gambar tidak dikirim.", toString(downloaded),
              static_cast<unsigned>(image.size));
    display.show("Coba lagi", "Tempel ulang jari");
  } else {
    sendImage();
  }
  delay(settings::kScanCooldownMs);
}

}  // namespace

void setup() {
  Serial.begin(settings::kSerialBaud);
  Serial.setTimeout(settings::kSerialTimeoutMs);

  // LCD dinyalakan paling dulu supaya tahap booting terlihat di layar,
  // bukan tertinggal di tulisan firmware sebelumnya.
  display.begin(pins::kLcdSda, pins::kLcdScl);
  display.show("Menyiapkan alat", "Mohon tunggu...");
  sensor.begin(settings::kR503Baud, pins::kR503Rx, pins::kR503Tx);
  voice.begin(settings::kAudioBaud, pins::kAudioRx, pins::kAudioTx,
              settings::kAudioVolume);
  display.show("Menghubungkan", "WiFi...");
  wifi.begin(WIFI_SSID, WIFI_PASSWORD);
  webSocket.begin();
  serialMenu.printHelp();

  delay(1000);
}

void loop() {
  wifi.keepAlive();
  webSocket.loop();
  serialMenu.poll();
  voice.loop();
  scanFinger();
}
