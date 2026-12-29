#pragma once

#include <stdint.h>

// Semua nomor GPIO ada di sini (ESP32-WROOM-32D).
namespace pins {

constexpr int8_t kR503Rx = 16;  // dari TX sensor
constexpr int8_t kR503Tx = 17;  // ke RX sensor

constexpr int8_t kAudioRx = 25;  // dari TX DFPlayer
constexpr int8_t kAudioTx = 26;  // ke RX DFPlayer, lewat resistor 1 kOhm

// Dipakai mulai tahap LCD.
constexpr int8_t kLcdSda = 21;   // lewat level shifter
constexpr int8_t kLcdScl = 22;   // lewat level shifter

}  // namespace pins
