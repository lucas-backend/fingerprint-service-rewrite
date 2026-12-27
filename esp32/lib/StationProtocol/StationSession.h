#pragma once

#include <SensorStatus.h>
#include <stdint.h>

#include "StationProtocol.h"

namespace station {

// Apa yang sebaiknya dilakukan orang di depan sensor.
enum class Prompt {
  PlaceFinger,
  LiftFinger,
  Reading,
  Captured,  // gambar utuh, sedang dikirim
  Waiting,   // menunggu perintah berikutnya dari komputer
  NoFinger,
  SensorFailed,
};

// Semua yang dibutuhkan sesi registrasi dari luar.
class Ports {
 public:
  virtual uint32_t nowMs() = 0;
  virtual void wait(uint32_t ms) = 0;
  // Perintah berikutnya yang sudah diterima, atau None. Tidak menunggu.
  virtual Command readCommand() = 0;
  virtual SensorStatus captureFinger() = 0;
  virtual SensorStatus downloadImage() = 0;
  // withImage: payload berisi gambar terakhir.
  virtual void sendFrame(Status status, bool withImage) = 0;
  virtual void show(Prompt prompt) { (void)prompt; }

 protected:
  ~Ports() {}
};

struct Timing {
  uint32_t fingerTimeoutMs;
  uint32_t pollMs;
  uint32_t settleDelayMs;
  uint32_t idleMs;  // tanpa perintah selama ini, mode registrasi selesai
};

// Melayani perintah komputer. Mode registrasi mulai saat CAPTURE pertama, dan
// selesai karena ABORT atau karena lama tidak ada perintah.
class Session {
 public:
  Session(Ports &ports, const Timing &timing);

  // Panggil terus-menerus dari loop(). CAPTURE menahan panggilan sampai ada jari
  // atau waktunya habis. Mengembalikan true bila mode registrasi baru selesai.
  bool poll();

  bool active() const { return active_; }

 private:
  void capture();
  Status waitForFinger(bool &aborted);
  bool abortRequested();
  void watchFingerLift();

  Ports &ports_;
  const Timing timing_;

  bool active_ = false;
  bool mustLiftFinger_ = false;  // supaya 3 sampel tidak berasal dari satu tempelan
  uint32_t lastCaptureMs_ = 0;
  uint32_t nextPollMs_ = 0;
};

}  // namespace station
