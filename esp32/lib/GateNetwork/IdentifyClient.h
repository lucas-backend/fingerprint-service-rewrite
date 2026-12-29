#pragma once

#include <Arduino.h>
#include <FingerprintImage.h>

// Balasan server apa adanya. httpCode <= 0 berarti request tidak
// sampai mendapat balasan HTTP (WiFi putus, koneksi gagal, timeout).
struct ServerReply {
  int httpCode;
  String body;
};

// Mengirim gambar sidik jari ke server lewat HTTP POST.
class IdentifyClient {
 public:
  IdentifyClient(const char *identifyUrl, const char *enrollUrl);

  // Keduanya menunggu balasan server selesai diterima, lalu
  // mengembalikan kode HTTP dan isi balasannya untuk diputuskan
  // pemanggil (misalnya suara apa yang boleh diputar).
  ServerReply identify(const FingerprintImage &image);

  // Sementara: dihapus di tahap 3 saat registrasi pindah ke stasiun.
  ServerReply enroll(const FingerprintImage &image,
                     const String &externalUserId);

 private:
  ServerReply post(const String &url, const FingerprintImage &image);

  const char *identifyUrl_;
  const char *enrollUrl_;
};
