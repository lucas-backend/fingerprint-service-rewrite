#pragma once

// Salin file ini menjadi config.h lalu ganti semua nilai contoh.
// config.h jangan pernah di-commit.
//
// Firmware ini satu perangkat dengan dua peran:
//   1. Gerbang absensi: identify lewat WiFi ke backend limen.
//   2. Stasiun registrasi: saat dicolok USB ke komputer admin, halaman
//      admin frontend (Web Serial) meminta capture sidik jari lewat
//      serial, lalu frontend yang mengunggahnya ke backend dengan
//      sesi admin. Registrasi tidak diatur dari config ini dan ESP32
//      tidak menyimpan kredensial admin.

#define WIFI_SSID "your-wifi-ssid"
#define WIFI_PASSWORD "your-wifi-password"

// Endpoint identify backend limen. Pakai alamat yang bisa dijangkau
// ESP32; "localhost" berarti ESP32 itu sendiri.
// Produksi memakai HTTPS. Untuk tes di jaringan lokal boleh HTTP ke
// IP server backend, misalnya:
//   "http://192.168.1.100:8000/api/v1/fingerprint/identify"
#define SERVER_URL "https://api.limen.id/api/v1/fingerprint/identify"

// Kunci perangkat gerbang, dikirim sebagai header X-Device-Key.
// Didapat dari menu perangkat di admin (Create Device / Rotate Key)
// dan hanya ditampilkan sekali saat dibuat, jadi salin saat itu juga.
// Jangan pernah mencetak nilai ini ke log.
#define DEVICE_KEY "replace-with-device-key-from-admin"

// Opsional tapi dianjurkan untuk HTTPS: sertifikat root CA (PEM) yang
// menandatangani sertifikat SERVER_URL, supaya ESP32 bisa memverifikasi
// servernya. Bila tidak diisi, firmware tetap memakai HTTPS tetapi
// tanpa verifikasi sertifikat dan mencatat peringatan di Serial
// Monitor. Isi dengan PEM root CA-nya, contoh bentuknya:
//
// #define LIMEN_ROOT_CA \
//   "-----BEGIN CERTIFICATE-----\n" \
//   "...isi base64 sertifikat root CA...\n" \
//   "-----END CERTIFICATE-----\n"
