#include "RemoteConsole.h"

#include <Log.h>

namespace {
constexpr uint16_t kPort = 23;
constexpr uint32_t kLoginTimeoutMs = 30000;  // satu-satunya slot tidak boleh ditahan
constexpr uint32_t kLockoutMs = 30000;
}  // namespace

RemoteConsole::RemoteConsole(const char *password) : server_(kPort), session_(password) {}

void RemoteConsole::begin() {
  server_.begin();
  server_.setNoDelay(true);
}

bool RemoteConsole::poll() {
  acceptClient();
  if (!open_) {
    return false;
  }
  if (!client_.connected()) {
    close();
    return false;
  }
  if (!session_.authenticated() && millis() - openedMs_ >= kLoginTimeoutMs) {
    close();
    return false;
  }

  while (open_ && client_.available() > 0) {
    const ConsoleSession::Event event = session_.feed(static_cast<uint8_t>(client_.read()));
    if (event == ConsoleSession::Event::Command) {
      return true;
    }
    handle(event);
  }
  return false;
}

void RemoteConsole::acceptClient() {
  WiFiClient incoming = server_.available();
  if (!incoming) {
    return;
  }
  if (locked_ && static_cast<int32_t>(millis() - lockedUntilMs_) >= 0) {
    locked_ = false;
  }
  if (locked_ || (open_ && client_.connected())) {
    incoming.print(locked_ ? "Terkunci sebentar, coba lagi.\r\n" : "Konsol sedang dipakai.\r\n");
    incoming.stop();
    return;
  }

  close();
  client_ = incoming;
  session_.reset();
  open_ = true;
  openedMs_ = millis();
  client_.print("Password: ");
}

void RemoteConsole::handle(ConsoleSession::Event event) {
  switch (event) {
    case ConsoleSession::Event::Accepted:
      logOutput.mirrorTo(this);
      print("Masuk. Ketik help.\n> ");
      LOG_INFO("Konsol WiFi tersambung.");
      break;
    case ConsoleSession::Event::Rejected:
      client_.print("Salah.\r\nPassword: ");
      break;
    case ConsoleSession::Event::Locked:
      locked_ = true;
      lockedUntilMs_ = millis() + kLockoutMs;
      client_.print("Terlalu sering salah.\r\n");
      close();
      LOG_ERROR("Konsol WiFi dikunci 30 detik: password salah 3 kali.");
      break;
    default:
      break;
  }
}

void RemoteConsole::close() {
  if (!open_) {
    return;
  }
  open_ = false;
  logOutput.mirrorTo(nullptr);
  // Sisa ketikan dibuang dulu; kalau tidak, pesan terakhir bisa hilang saat ditutup.
  while (client_.available() > 0) {
    client_.read();
  }
  client_.stop();
  session_.reset();
}

size_t RemoteConsole::write(uint8_t byte) { return write(&byte, 1); }

// Baris baru dikirim sebagai CR LF supaya rapi di PuTTY.
size_t RemoteConsole::write(const uint8_t *data, size_t length) {
  if (!open_ || !session_.authenticated()) {
    return length;
  }
  size_t start = 0;
  for (size_t i = 0; i < length; i++) {
    if (data[i] == '\n' && lastByte_ != '\r') {
      client_.write(data + start, i - start);
      client_.write(reinterpret_cast<const uint8_t *>("\r\n"), 2);
      start = i + 1;
    }
    lastByte_ = data[i];
  }
  if (length > start) {
    client_.write(data + start, length - start);
  }
  return length;
}
