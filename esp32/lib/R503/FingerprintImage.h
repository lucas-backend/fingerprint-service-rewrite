#pragma once

#include <stddef.h>
#include <stdint.h>

// 192 x 192 piksel, 4 bit per piksel.
constexpr size_t kFingerprintImageSize = 18432;

// Gambar mentah dari R503. Hanya disimpan di RAM.
struct FingerprintImage {
  uint8_t data[kFingerprintImageSize];
  size_t size = 0;
};
