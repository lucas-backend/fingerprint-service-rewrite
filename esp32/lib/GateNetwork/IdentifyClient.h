#pragma once

#include <Arduino.h>
#include <FingerprintImage.h>
#include <ScanResult.h>

// Mengirim gambar sidik jari ke endpoint identify milik backend.
// URL https:// diverifikasi dengan root CA; http:// hanya untuk uji di jaringan lokal.
class IdentifyClient {
 public:
  IdentifyClient(const char *url, const char *deviceKey, const char *rootCa);

  ScanResult identify(const FingerprintImage &image);

 private:
  // Satu percobaan. Mengembalikan kode HTTP (negatif bila gagal) dan isi balasan.
  int post(const FingerprintImage &image, String &body);

  const char *url_;
  const char *deviceKey_;
  const char *rootCa_;
};
