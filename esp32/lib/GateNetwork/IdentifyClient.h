#pragma once

#include <Arduino.h>
#include <FingerprintImage.h>

// Balasan server apa adanya. httpCode <= 0 berarti request tidak
// sampai mendapat balasan HTTP (WiFi putus, koneksi gagal, timeout).
struct ServerReply {
  int httpCode;
  String body;
};

// Mengirim gambar sidik jari ke endpoint identify backend limen.
// Registrasi tidak lewat sini: capture registrasi dikirim ke browser
// admin lewat serial USB, lalu frontend yang mengunggahnya.
class IdentifyClient {
 public:
  // rootCaPem boleh nullptr: HTTPS tetap dipakai, tetapi sertifikat
  // server tidak diverifikasi (peringatan dicatat sekali ke log).
  IdentifyClient(const char *identifyUrl, const char *deviceKey,
                 const char *rootCaPem);

  // Menunggu balasan server selesai diterima, lalu mengembalikan kode
  // HTTP dan isi balasannya untuk diputuskan pemanggil (misalnya
  // suara apa yang boleh diputar).
  ServerReply identify(const FingerprintImage &image);

 private:
  const char *identifyUrl_;
  const char *deviceKey_;  // tidak pernah dicetak ke log
  const char *rootCaPem_;
  bool warnedInsecureTls_ = false;
};
