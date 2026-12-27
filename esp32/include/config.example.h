#pragma once

// Salin file ini menjadi config.h lalu ganti semua nilai contoh.
// config.h jangan pernah di-commit. Hanya dipakai firmware gerbang.

#define WIFI_SSID "your-wifi-ssid"
#define WIFI_PASSWORD "your-wifi-password"

// Endpoint identify di backend limen. Produksi wajib https://.
// Uji lokal: http://<IP laptop>:<APP_PORT limen>. "localhost" berarti ESP32 sendiri.
#define SERVER_URL "http://192.168.1.100:8000/api/v1/fingerprint/identify"

// deviceKey dari POST /api/v1/devices (hanya muncul sekali). Dikirim sebagai
// header X-Device-Key. Boleh kosong selama backend belum mewajibkannya.
#define DEVICE_KEY ""

// Password konsol WiFi (port 23) dan upload OTA, 8 sampai 63 karakter tanpa spasi.
// Kosong berarti keduanya mati.
#define REMOTE_PASSWORD ""

// Opsional: root CA sendiri bila server tidak memakai Let's Encrypt atau Google.
// #define SERVER_ROOT_CA "-----BEGIN CERTIFICATE-----\n...\n-----END CERTIFICATE-----\n"
