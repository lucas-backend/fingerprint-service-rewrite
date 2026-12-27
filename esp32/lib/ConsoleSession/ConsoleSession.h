#pragma once

#include <stddef.h>
#include <stdint.h>

// Membaca ketikan dari konsol WiFi: menyusun baris dan memeriksa password.
// Tanpa Arduino, supaya bisa diuji di komputer.
class ConsoleSession {
 public:
  enum class Event {
    None,      // baris belum lengkap
    Accepted,  // password benar
    Rejected,  // password salah, boleh mencoba lagi
    Locked,    // terlalu sering salah: tutup sambungan
    Command,   // satu perintah siap dibaca lewat line()
  };

  static constexpr uint8_t kMaxAttempts = 3;
  static constexpr size_t kMaxLine = 63;

  explicit ConsoleSession(const char *password) : password_(password) {}

  // Panggil untuk setiap sambungan baru. Hitungan password salah tidak dihapus,
  // supaya menyambung ulang tidak memberi percobaan tambahan.
  void reset();

  Event feed(uint8_t byte);

  bool authenticated() const { return authenticated_; }
  const char *line() const { return line_; }

 private:
  // PuTTY dalam mode Telnet menyisipkan kode negosiasi yang harus dibuang.
  enum class Telnet { Data, Command, Option, Sub, SubCommand };

  bool consumeTelnet(uint8_t byte);
  Event endLine();

  const char *const password_;
  char line_[kMaxLine + 1] = {};
  size_t length_ = 0;
  bool overflow_ = false;
  bool authenticated_ = false;
  uint8_t failures_ = 0;
  Telnet telnet_ = Telnet::Data;
};
