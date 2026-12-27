#pragma once

// Salin file ini menjadi config.h lalu ganti semua nilai contoh.
// config.h jangan pernah di-commit.

#define WIFI_SSID "your-wifi-ssid"
#define WIFI_PASSWORD "your-wifi-password"

// Pakai alamat yang bisa dijangkau ESP32; "localhost" berarti ESP32 itu sendiri.
#define SERVER_URL "http://192.168.1.100:3000/api/fingerprint/identify"
#define SERVER_ENROLL_URL "http://192.168.1.100:3000/api/fingerprint/enroll/raw"

// Klien WebSocket harus mengirim auth:<token> sebelum memberi perintah.
#define WEBSOCKET_TOKEN "replace-with-a-long-random-token"
