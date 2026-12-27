#pragma once

#include <Arduino.h>
#include <FingerprintImage.h>

// Mengirim gambar sidik jari ke server lewat HTTP POST.
class IdentifyClient {
 public:
  IdentifyClient(const char *identifyUrl, const char *enrollUrl);

  // Keduanya mengembalikan true bila server membalas 2xx.
  bool identify(const FingerprintImage &image);

  // Sementara: dihapus di tahap 3 saat registrasi pindah ke stasiun.
  bool enroll(const FingerprintImage &image, const String &externalUserId);

 private:
  bool post(const String &url, const FingerprintImage &image);

  const char *identifyUrl_;
  const char *enrollUrl_;
};
