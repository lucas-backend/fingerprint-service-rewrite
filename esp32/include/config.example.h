#pragma once

// Salin file ini menjadi config.h lalu ganti semua nilai contoh.
// config.h jangan pernah di-commit.

#define WIFI_SSID "your-wifi-ssid"
#define WIFI_PASSWORD "your-wifi-password"

// Pakai alamat yang bisa dijangkau ESP32; "localhost" berarti ESP32 itu sendiri.
// Identifikasi lewat backend limen (APP_PORT di .env limen).
#define SERVER_URL "http://192.168.1.100:8000/api/v1/fingerprint/identify"
// Enroll di limen butuh login admin, jadi ESP32 langsung ke layanan .NET.
// Hanya untuk pengembangan, sampai firmware stasiun registrasi ada.
#define SERVER_ENROLL_URL "http://192.168.1.100:5001/api/v1/fingerprints/enroll/raw"

// Klien WebSocket harus mengirim auth:<token> sebelum memberi perintah.
#define WEBSOCKET_TOKEN "replace-with-a-long-random-token"
