#pragma once

#include <stddef.h>

constexpr size_t kLcdColumns = 16;

// Mengubah teks UTF-8 menjadi tepat 16 karakter ASCII: dipotong bila kepanjangan,
// ditambah spasi bila kependekan, huruf beraksen diganti huruf dasarnya, dan
// karakter lain yang tidak bisa ditampilkan diganti '?'.
void formatLcdLine(const char *utf8, char (&out)[kLcdColumns + 1]);
