#pragma once

#include <stdint.h>

// Semua baud rate dan batas waktu ada di sini. Satuan waktu: milidetik.
namespace settings {

// Serial Monitor
constexpr uint32_t kSerialBaud = 115200;
constexpr uint32_t kSerialTimeoutMs = 1000;
constexpr uint32_t kSerialInputTimeoutMs = 30000;  // menunggu admin mengetik ID

// Sensor R503
constexpr uint32_t kR503Baud = 57600;
constexpr uint32_t kR503ReplyTimeoutMs = 1000;
constexpr uint32_t kR503ImageTimeoutMs = 15000;

// Jaringan
constexpr uint32_t kWifiConnectTimeoutMs = 30000;
constexpr uint32_t kWifiRetryIntervalMs = 10000;
constexpr uint16_t kHttpTimeoutMs = 15000;
constexpr uint16_t kWebSocketPort = 81;

// Jeda antar langkah scan
constexpr uint32_t kCaptureRetryDelayMs = 2000;
constexpr uint32_t kImageSettleDelayMs = 100;
constexpr uint32_t kScanCooldownMs = 3000;

}  // namespace settings
