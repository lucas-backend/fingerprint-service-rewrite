#pragma once

#include <SensorStatus.h>
#include <stdint.h>

#include "Feedback.h"
#include "ScanResult.h"

// Semua yang dibutuhkan alur gerbang dari luar. Di ESP32 diisi perangkat asli,
// di uji komputer diisi tiruan.
class GatePorts {
 public:
  virtual uint32_t nowMs() = 0;
  virtual void wait(uint32_t ms) = 0;
  virtual SensorStatus captureFinger() = 0;
  virtual SensorStatus downloadImage() = 0;
  virtual bool online() = 0;
  virtual ScanResult identify() = 0;
  virtual void show(GateEvent event, const char *detail, bool withSound) = 0;

 protected:
  ~GatePorts() {}
};

struct GateTiming {
  uint32_t fingerPollMs;
  uint32_t sensorRetryMs;
  uint32_t settleDelayMs;
  uint32_t resultHoldMs;
};

// State machine gerbang: tunggu jari, baca, kirim, tampilkan hasil, lalu tunggu
// jari diangkat sebelum scan berikutnya.
class GateController {
 public:
  GateController(GatePorts &ports, const GateTiming &timing);

  // Panggil terus-menerus dari loop(). Tidak melakukan apa-apa sampai waktunya.
  void tick();

  // Dipanggil setelah layar dipakai untuk hal lain: teks gerbang ditulis ulang,
  // dan jari yang menempel harus diangkat dulu sebelum dipindai.
  void redraw();

 private:
  enum class State { Idle, ShowingResult, SensorDown };

  void waitForFinger(SensorStatus status);
  void afterResult(SensorStatus status);
  void recoverSensor(SensorStatus status);
  void scan();
  void finish(GateEvent event, const char *detail);
  void fail();
  void goIdle();
  void show(GateEvent event, const char *detail = "");

  GatePorts &ports_;
  const GateTiming timing_;

  State state_ = State::Idle;
  GateEvent shown_ = GateEvent::Booting;
  uint32_t nextPollMs_ = 0;
  uint32_t resultShownMs_ = 0;
  uint8_t badPackets_ = 0;
  uint8_t emptyReads_ = 0;  // berapa kali berturut-turut jari tidak ada
};
