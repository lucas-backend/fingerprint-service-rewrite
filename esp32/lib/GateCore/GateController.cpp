#include "GateController.h"

namespace {

constexpr uint8_t kMaxBadPackets = 3;
constexpr uint8_t kReadsToConfirmRemoval = 2;  // supaya jari bergeser tidak dipindai dua kali

GateEvent eventFor(ScanResult::Outcome outcome) {
  switch (outcome) {
    case ScanResult::Outcome::Matched:
      return GateEvent::Matched;
    case ScanResult::Outcome::NotMatched:
      return GateEvent::NotMatched;
    case ScanResult::Outcome::NetworkDown:
      return GateEvent::NetworkDown;
    case ScanResult::Outcome::DeviceRejected:
      return GateEvent::DeviceRejected;
    case ScanResult::Outcome::ServerError:
      break;
  }
  return GateEvent::ServerError;
}

}  // namespace

GateController::GateController(GatePorts &ports, const GateTiming &timing)
    : ports_(ports), timing_(timing) {}

void GateController::tick() {
  // Selisih bertanda tetap benar saat millis() kembali ke nol.
  if (static_cast<int32_t>(ports_.nowMs() - nextPollMs_) < 0) {
    return;
  }

  const SensorStatus status = ports_.captureFinger();
  switch (state_) {
    case State::Idle:
      waitForFinger(status);
      break;
    case State::ShowingResult:
      afterResult(status);
      break;
    case State::SensorDown:
      recoverSensor(status);
      break;
  }

  const uint32_t interval =
      state_ == State::SensorDown ? timing_.sensorRetryMs : timing_.fingerPollMs;
  nextPollMs_ = ports_.nowMs() + interval;
}

void GateController::redraw() {
  shown_ = GateEvent::Booting;
  if (state_ != State::SensorDown) {
    state_ = State::ShowingResult;
    emptyReads_ = 0;
    resultShownMs_ = ports_.nowMs() - timing_.resultHoldMs;
  } else {
    show(GateEvent::SensorFailed);
  }
}

void GateController::waitForFinger(SensorStatus status) {
  switch (status) {
    case SensorStatus::Ok:
      badPackets_ = 0;
      scan();
      break;
    case SensorStatus::NoFinger:
      badPackets_ = 0;
      goIdle();
      break;
    case SensorStatus::NoResponse:
      fail();
      break;
    case SensorStatus::BadPacket:
      if (++badPackets_ >= kMaxBadPackets) {
        fail();
      }
      break;
    default:
      finish(GateEvent::ReadFailed, "");
      break;
  }
}

void GateController::afterResult(SensorStatus status) {
  if (status == SensorStatus::NoResponse) {
    fail();
    return;
  }

  if (status == SensorStatus::NoFinger) {
    if (emptyReads_ < kReadsToConfirmRemoval) {
      emptyReads_++;
    }
  } else if (status == SensorStatus::Ok && emptyReads_ >= kReadsToConfirmRemoval) {
    scan();  // jari sudah diangkat lalu ada jari baru: antrean tidak perlu menunggu
    return;
  } else {
    emptyReads_ = 0;
  }

  if (ports_.nowMs() - resultShownMs_ < timing_.resultHoldMs) {
    return;
  }
  if (emptyReads_ >= kReadsToConfirmRemoval) {
    state_ = State::Idle;
    goIdle();
  } else if (status == SensorStatus::Ok) {
    show(GateEvent::LiftFinger);  // sekaligus menghapus nama dari layar
  }
}

void GateController::recoverSensor(SensorStatus status) {
  if (status == SensorStatus::NoFinger) {
    badPackets_ = 0;
    state_ = State::Idle;
    goIdle();
  } else if (status == SensorStatus::Ok) {
    // Jari sedang menempel saat sensor pulih: minta diangkat dulu.
    badPackets_ = 0;
    state_ = State::ShowingResult;
    emptyReads_ = 0;
    resultShownMs_ = ports_.nowMs() - timing_.resultHoldMs;
    show(GateEvent::LiftFinger);
  }
}

void GateController::scan() {
  if (!ports_.online()) {
    finish(GateEvent::NetworkDown, "");
    return;
  }

  show(GateEvent::Reading);
  ports_.wait(timing_.settleDelayMs);

  const SensorStatus downloaded = ports_.downloadImage();
  if (downloaded == SensorStatus::NoResponse) {
    fail();
    return;
  }
  if (downloaded != SensorStatus::Ok) {
    finish(GateEvent::ReadFailed, "");  // gambar tidak utuh tidak pernah dikirim
    return;
  }

  show(GateEvent::Checking);
  const ScanResult result = ports_.identify();
  finish(eventFor(result.outcome), result.fullName);
}

void GateController::finish(GateEvent event, const char *detail) {
  // Selalu tampilkan, walau kejadiannya sama dengan scan sebelumnya.
  shown_ = event;
  ports_.show(event, detail, true);
  state_ = State::ShowingResult;
  resultShownMs_ = ports_.nowMs();
  emptyReads_ = 0;
}

void GateController::fail() {
  state_ = State::SensorDown;
  show(GateEvent::SensorFailed);
}

void GateController::goIdle() {
  if (ports_.online()) {
    show(GateEvent::Ready);
  } else if (shown_ != GateEvent::NetworkDown) {
    shown_ = GateEvent::NetworkDown;
    ports_.show(GateEvent::NetworkDown, "", false);  // tanpa suara saat tidak ada jari
  }
}

// Hanya memanggil perangkat saat kejadiannya berubah, supaya suara tidak berulang.
void GateController::show(GateEvent event, const char *detail) {
  if (event == shown_) {
    return;
  }
  shown_ = event;
  ports_.show(event, detail, true);
}
