// Firmware gabungan gerbang + stasiun registrasi, satu perangkat:
//
//   1. Gerbang absensi: gambar sidik jari dari R503 dikirim lewat WiFi
//      ke endpoint identify backend limen, lalu hasil server
//      ditampilkan di LCD dan diputar sebagai suara DFPlayer.
//   2. Stasiun registrasi: saat dicolok USB ke komputer admin,
//      halaman admin frontend (Web Serial, 460800 baud) mengirim
//      perintah CAPTURE lewat serial; firmware membalas satu frame
//      biner berisi gambar sidik jari (lihat lib/StationProtocol),
//      dan frontend yang mengunggahnya ke backend dengan sesi admin.
//      Selama capture stasiun berjalan, identify gerbang dijeda.
//
// Urutan suara gerbang yang dijaga di sini:
//   1. Saat perangkat siap, "tempel jari" (/mp3/0005.mp3) diputar sekali.
//   2. Begitu jari menempel, tidak ada suara baru. Suara yang sedang
//      berjalan dihentikan, dan perangkat diam selama gambar dikirim
//      dan balasan server ditunggu.
//   3. Suara hasil hanya diputar setelah balasan server diterima dan
//      dibaca (lihat GateResult untuk pemetaan file suaranya).
// Capture stasiun tidak memutar suara hasil apa pun: terkirimnya
// gambar ke browser belum berarti registrasi di backend berhasil.

#include <Arduino.h>
#include <GateDisplay.h>
#include <GateResult.h>
#include <IdentifyClient.h>
#include <Log.h>
#include <R503Sensor.h>
#include <StationProtocol.h>
#include <VoicePrompt.h>
#include <WifiLink.h>
#include <string.h>

#include "app_settings.h"
#include "board_pins.h"

// Kredensial dari include/config.h (gitignored) atau build_flags.
#if __has_include("config.h")
#include "config.h"
#endif

#if !defined(WIFI_SSID) || !defined(WIFI_PASSWORD)
#error "WIFI_SSID dan WIFI_PASSWORD harus ada di include/config.h atau build_flags"
#endif
#ifndef SERVER_URL
#error "SERVER_URL harus ada di include/config.h atau build_flags"
#endif
#ifndef DEVICE_KEY
#error "DEVICE_KEY harus ada di include/config.h: salin dari Create Device / Rotate Key di admin (hanya tampil sekali)"
#endif

namespace {

HardwareSerial r503Uart(2);
R503Sensor sensor(r503Uart);
FingerprintImage image;

// UART1 untuk DFPlayer; UART2 dipakai sensor, UART0 serial USB untuk
// Serial Monitor sekaligus stasiun registrasi Web Serial.
HardwareSerial audioUart(1);
VoicePrompt voice(audioUart);

// LCD I2C 16x2 di GPIO21/22. Tulisannya mengikuti tahap alat:
// menyiapkan alat -> menghubungkan WiFi -> tempel jari -> memproses
// -> hasil dari server. Tanpa kode ini LCD akan menampilkan teks
// terakhir dari firmware sebelumnya selamanya.
GateDisplay display;

WifiLink wifi;
#ifdef LIMEN_ROOT_CA
IdentifyClient client(SERVER_URL, DEVICE_KEY, LIMEN_ROOT_CA);
#else
IdentifyClient client(SERVER_URL, DEVICE_KEY, nullptr);
#endif

// "Tempel jari" hanya diumumkan sekali untuk satu giliran siap.
// Diatur ulang setelah satu scan selesai atau capture stasiun selesai.
bool promptAnnounced = false;

// Jeda antar scan gerbang dibuat non-blocking (bukan delay) supaya
// perintah CAPTURE dari frontend tetap terbaca responsif selama
// cooldown. Perbandingan memakai selisih bertanda agar aman saat
// millis() meluap.
uint32_t nextScanMs = 0;
// LCD hasil capture stasiun ditahan sebentar sebelum tulisan siap
// gerbang mengambil alih lagi.
uint32_t displayHoldUntilMs = 0;

bool timeReached(uint32_t targetMs) {
  return static_cast<int32_t>(millis() - targetMs) >= 0;
}

// --- Stasiun registrasi (serial USB) ---

// Baris perintah yang sedang diterima dari serial. Perintah frontend
// pendek ("CAPTURE", "ABORT"); baris yang lebih panjang dari buffer
// dianggap perintah tidak dikenal.
char serialLine[64];
size_t serialLineLength = 0;
bool serialLineOverflow = false;

// Diisi saat ABORT diterima di tengah capture stasiun.
bool stationAbortRequested = false;

void sendStationFrame(station::FrameStatus status, const uint8_t *payload,
                      size_t payloadLength) {
  uint8_t header[station::kHeaderSize];
  station::buildHeader(status, static_cast<uint16_t>(payloadLength), header);
  uint8_t trailer[station::kCrcSize];
  station::buildTrailer(station::frameCrc(status, payload, payloadLength),
                        trailer);
  // Log teks sudah ditekan pemanggil selama capture; frame ini harus
  // keluar utuh tanpa disela apa pun.
  Serial.write(header, sizeof(header));
  if (payloadLength > 0) {
    Serial.write(payload, payloadLength);
  }
  Serial.write(trailer, sizeof(trailer));
  Serial.flush();
}

void readAvailableSerial(bool duringStationCapture);
void runStationCapture();

void handleSerialCommand(station::Command command,
                         bool duringStationCapture) {
  if (duringStationCapture) {
    // Di tengah capture hanya ABORT yang berarti. Perintah lain
    // diabaikan agar tidak ada frame lain yang mengacaukan frontend
    // yang sedang menunggu frame capture ini.
    if (command == station::Command::Abort) {
      stationAbortRequested = true;
    }
    return;
  }
  switch (command) {
    case station::Command::Capture:
      runStationCapture();
      break;
    case station::Command::Abort:
    case station::Command::None:
      // ABORT di luar capture dan baris kosong tidak dibalas apa pun.
      break;
    case station::Command::Unknown: {
      setLogSuppressed(true);
      sendStationFrame(station::FrameStatus::UnknownCommand, nullptr, 0);
      setLogSuppressed(false);
      break;
    }
  }
}

// Membaca byte serial yang tersedia tanpa menunggu; setiap baris yang
// lengkap langsung diproses. Dipanggil di loop utama dan selama
// capture stasiun menunggu jari (untuk menangkap ABORT).
void readAvailableSerial(bool duringStationCapture) {
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\n') {
      serialLine[serialLineLength] = '\0';
      const station::Command command =
          serialLineOverflow ? station::Command::Unknown
                             : station::parseCommand(serialLine);
      serialLineLength = 0;
      serialLineOverflow = false;
      handleSerialCommand(command, duringStationCapture);
      if (stationAbortRequested) {
        return;
      }
    } else if (c != '\r') {
      if (serialLineLength < sizeof(serialLine) - 1) {
        serialLine[serialLineLength++] = c;
      } else {
        serialLineOverflow = true;
      }
    }
  }
}

// Menunggu sebentar sambil tetap membaca perintah serial, supaya
// ABORT terasa seketika. Mengembalikan false bila ABORT diterima.
bool waitStationPollInterval() {
  const uint32_t startMs = millis();
  while (millis() - startMs < settings::kStationPollIntervalMs) {
    readAvailableSerial(true);
    if (stationAbortRequested) {
      return false;
    }
    delay(5);
  }
  return true;
}

void finishStationCapture(const char *lcdLine2, const char *logMessage) {
  display.show("Registrasi", lcdLine2);
  displayHoldUntilMs = millis() + 2000;
  // Jari mungkin masih menempel; beri jeda sebelum gerbang memindai
  // lagi. Perintah CAPTURE berikutnya tetap terbaca selama jeda ini
  // karena cooldown-nya non-blocking.
  nextScanMs = millis() + settings::kScanCooldownMs;
  promptAnnounced = false;
  setLogSuppressed(false);
  LOG_INFO("Stasiun registrasi: %s", logMessage);
}

// Satu capture untuk frontend: tunggu jari, potret, kirim frame.
// Identify gerbang dijeda selama fungsi ini berjalan.
void runStationCapture() {
  stationAbortRequested = false;
  // Serial yang sama membawa frame biner; log teks ditekan dari sini
  // sampai capture selesai, termasuk log galat sensor dan DFPlayer.
  setLogSuppressed(true);
  voice.stop();
  display.show("Registrasi", "Tempel jari");
  promptAnnounced = false;

  const uint32_t startMs = millis();
  SensorStatus captured = SensorStatus::NoFinger;
  while (millis() - startMs < settings::kStationFingerWaitMs) {
    readAvailableSerial(true);
    if (stationAbortRequested) {
      break;
    }
    captured = sensor.captureFinger();
    if (captured == SensorStatus::Ok) {
      break;
    }
    if (captured != SensorStatus::NoFinger) {
      break;
    }
    if (!waitStationPollInterval()) {
      break;
    }
  }

  if (stationAbortRequested) {
    // Frontend berhenti menunggu setelah ABORT, jadi jangan kirim
    // frame apa pun; langsung kembali ke mode gerbang.
    finishStationCapture("Batal", "capture dibatalkan admin (ABORT)");
    return;
  }
  if (captured == SensorStatus::NoFinger) {
    sendStationFrame(station::FrameStatus::NoFinger, nullptr, 0);
    finishStationCapture("Tidak ada jari",
                         "tidak ada jari sampai batas waktu");
    return;
  }
  if (captured != SensorStatus::Ok) {
    sendStationFrame(station::FrameStatus::SensorError, nullptr, 0);
    finishStationCapture("Gagal", "sensor gagal memotret jari");
    return;
  }

  delay(settings::kImageSettleDelayMs);
  const SensorStatus downloaded = sensor.downloadImage(image);
  // ABORT bisa tiba selama gambar dipindahkan dari sensor; periksa
  // sekali lagi sebelum frame dikirim.
  readAvailableSerial(true);
  if (stationAbortRequested) {
    finishStationCapture("Batal", "capture dibatalkan admin (ABORT)");
    return;
  }
  if (downloaded != SensorStatus::Ok || image.size != kFingerprintImageSize) {
    sendStationFrame(station::FrameStatus::SensorError, nullptr, 0);
    finishStationCapture("Gagal", "gambar dari sensor tidak utuh");
    return;
  }

  sendStationFrame(station::FrameStatus::Ok, image.data, image.size);
  finishStationCapture("Terkirim", "gambar terkirim ke browser admin");
}

// --- Gerbang absensi (WiFi) ---

void announceReadyIfNeeded() {
  if (promptAnnounced || voice.isPlaying()) {
    return;
  }
  LOG_INFO("\nMode gerbang aktif. Tempelkan jari...");
  display.show("Tempel jari", "Siap absen");
  voice.playTrack(static_cast<uint16_t>(VoiceTrack::PlaceFinger));
  promptAnnounced = true;
}

void sendImage() {
  const ServerReply reply = client.identify(image);
  const bool sent = reply.httpCode >= 200 && reply.httpCode < 300;
  LOG_INFO(">>> Upload ke server %s <<<", sent ? "BERHASIL" : "GAGAL");

  // Titik ini balasan server sudah diterima utuh. Baru sekarang suara
  // hasil boleh diputar; sebelum ini perangkat sengaja diam.
  const GateDecision decision =
      decideIdentifySound(reply.httpCode, reply.body.c_str());
  LOG_INFO("Keputusan suara: %s (%s)", toString(decision.track),
           decision.reason);
  display.show(decision.displayLine1, decision.displayLine2);
  if (decision.track != VoiceTrack::None) {
    voice.playTrack(static_cast<uint16_t>(decision.track));
  }
}

// Satu putaran gerbang: umumkan siap, potret jari, pindahkan
// gambarnya, kirim. Jeda antar putaran diatur lewat nextScanMs.
void scanFinger() {
  if (!timeReached(nextScanMs) || !timeReached(displayHoldUntilMs)) {
    return;
  }
  announceReadyIfNeeded();

  const SensorStatus captured = sensor.captureFinger();
  if (captured != SensorStatus::Ok) {
    if (captured == SensorStatus::NoFinger) {
      // Belum ada jari bukan galat: periksa lagi cepat, tanpa
      // mengulang suara "tempel jari".
      nextScanMs = millis() + settings::kNoFingerRetryDelayMs;
    } else {
      LOG_INFO("Gagal mengambil fingerprint: %s", toString(captured));
      nextScanMs = millis() + settings::kCaptureRetryDelayMs;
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
    LOG_ERROR("UpImage gagal: %s (%u byte). Gambar tidak dikirim.",
              toString(downloaded), static_cast<unsigned>(image.size));
    display.show("Coba lagi", "Tempel ulang jari");
  } else {
    sendImage();
  }
  nextScanMs = millis() + settings::kScanCooldownMs;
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

  LOG_INFO(
      "Firmware gerbang + stasiun registrasi siap. Identify lewat "
      "WiFi; registrasi lewat halaman admin frontend (USB, perintah "
      "CAPTURE di serial ini).");

  delay(1000);
}

void loop() {
  wifi.keepAlive();
  voice.loop();
  // Perintah stasiun dibaca sebelum scan gerbang supaya CAPTURE tidak
  // menunggu cooldown; identify yang sedang berjalan boleh selesai
  // dulu karena perintahnya tersimpan di buffer serial.
  readAvailableSerial(false);
  scanFinger();
}
