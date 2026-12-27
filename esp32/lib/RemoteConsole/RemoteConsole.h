#pragma once

#include <Arduino.h>
#include <ConsoleSession.h>
#include <WiFi.h>

// Konsol lewat WiFi (port 23) untuk satu klien, dilindungi password. Selama
// tersambung, semua pesan log ikut tampil di sana. Lalu lintasnya tidak
// dienkripsi: pakai hanya di jaringan yang dipercaya.
class RemoteConsole : public Print {
 public:
  explicit RemoteConsole(const char *password);

  // Panggil sekali, setelah WiFi tersambung.
  void begin();

  // Panggil di setiap loop(). Mengembalikan true bila ada perintah di command().
  bool poll();
  const char *command() const { return session_.line(); }
  void close();

  // Keluaran perintah. Diabaikan bila belum ada yang login.
  size_t write(uint8_t byte) override;
  size_t write(const uint8_t *data, size_t length) override;

 private:
  void acceptClient();
  void handle(ConsoleSession::Event event);

  WiFiServer server_;
  WiFiClient client_;
  ConsoleSession session_;
  bool open_ = false;
  uint32_t openedMs_ = 0;
  uint32_t lockedUntilMs_ = 0;
  bool locked_ = false;
  uint8_t lastByte_ = 0;
};
