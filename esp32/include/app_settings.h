#pragma once

#include <stddef.h>
#include <stdint.h>

// Semua baud rate dan batas waktu ada di sini. Satuan waktu: milidetik.
namespace settings {

// Serial USB (UART0) dipakai bersama oleh Serial Monitor dan stasiun
// registrasi Web Serial frontend, jadi baud-nya mengikuti frontend.
constexpr uint32_t kSerialBaud = 460800;
constexpr uint32_t kSerialTimeoutMs = 1000;

// Stasiun registrasi: browser admin menunggu frame paling lama 25
// detik, jadi firmware menyerah menunggu jari sebelum itu.
constexpr uint32_t kStationFingerWaitMs = 15000;
constexpr uint32_t kStationPollIntervalMs = 50;

// Sensor R503
constexpr uint32_t kR503Baud = 57600;
constexpr uint32_t kR503ReplyTimeoutMs = 1000;
constexpr uint32_t kR503ImageTimeoutMs = 15000;

// Jaringan
constexpr uint32_t kWifiConnectTimeoutMs = 30000;
constexpr uint32_t kWifiRetryIntervalMs = 10000;
constexpr uint16_t kHttpTimeoutMs = 15000;

// Suara DFPlayer Mini
constexpr uint32_t kAudioBaud = 9600;
constexpr uint8_t kAudioVolume = 24;  // 0-30
constexpr uint32_t kAudioStartupDelayMs = 1000;
// Batas anggapan satu file suara selesai bila DFPlayer tidak mengirim
// pesan selesai. File suara gerbang hanya beberapa detik.
constexpr uint32_t kAudioMaxPlayMs = 6000;

// Layar LCD I2C 16x2
constexpr size_t kLcdColumns = 16;
constexpr uint32_t kLcdI2cClockHz = 100000;

// Jeda antar langkah scan
constexpr uint32_t kCaptureRetryDelayMs = 2000;
// Belum ada jari bukan galat: periksa lagi cepat supaya tempelan jari
// segera terasa, tanpa mengulang suara "tempel jari".
constexpr uint32_t kNoFingerRetryDelayMs = 200;
constexpr uint32_t kImageSettleDelayMs = 100;
constexpr uint32_t kScanCooldownMs = 3000;

}  // namespace settings
