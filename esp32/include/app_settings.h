#pragma once

#include <stdint.h>

// Semua baud rate dan batas waktu ada di sini. Satuan waktu: milidetik.
namespace settings {

// Serial Monitor hwtest
constexpr uint32_t kSerialBaud = 115200;

// Stasiun registrasi dan gerbang: harus sama dengan di program komputer.
constexpr uint32_t kStationBaud = 460800;
constexpr uint32_t kStationFingerTimeoutMs = 15000;
constexpr uint32_t kStationPollMs = 100;
// Tanpa perintah selama ini setelah sebuah capture, gerbang kembali memindai.
constexpr uint32_t kStationIdleMs = 10000;

// Sensor R503.
// 57600 adalah bawaan pabrik. Ganti ke 115200 untuk memangkas waktu kirim gambar
// dari sekitar 3,5 menjadi 1,7 detik; firmware lama (57600 tetap) lalu tidak
// bisa memakai sensor itu sampai nilai ini dikembalikan dan di-flash sekali.
constexpr uint32_t kR503Baud = 57600;
constexpr uint32_t kR503BootMs = 500;  // sensor belum menjawab sesaat setelah dinyalakan
constexpr uint32_t kR503ProbeTimeoutMs = 300;
constexpr uint32_t kR503ReplyTimeoutMs = 1000;
constexpr uint32_t kR503ImageTimeoutMs = 15000;

// Audio
constexpr uint8_t kAudioVolume = 20;  // 0 sampai 30

// Jaringan
constexpr uint32_t kWifiConnectTimeoutMs = 15000;
constexpr uint32_t kWifiRetryIntervalMs = 10000;
constexpr uint32_t kHttpConnectTimeoutMs = 8000;
constexpr uint32_t kTlsHandshakeTimeoutSec = 10;
constexpr uint16_t kHttpTimeoutMs = 15000;
constexpr uint8_t kHttpMaxRetries = 2;  // hanya bila koneksi gagal dibuka
constexpr uint32_t kHttpRetryDelayMs = 500;

// Alur gerbang
constexpr uint32_t kFingerPollMs = 200;
constexpr uint32_t kSensorRetryMs = 2000;
constexpr uint32_t kImageSettleDelayMs = 100;
constexpr uint32_t kResultHoldMs = 3000;  // lama nama tampil di layar
constexpr uint32_t kHeapReportMs = 10UL * 60UL * 1000UL;

}  // namespace settings
