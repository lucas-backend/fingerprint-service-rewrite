#include "StationSession.h"

namespace station {

namespace {
constexpr uint8_t kMaxNoResponse = 3;
}  // namespace

Session::Session(Ports &ports, const Timing &timing) : ports_(ports), timing_(timing) {}

bool Session::poll() {
  const bool wasActive = active_;
  bool handled = false;

  for (Command command = ports_.readCommand(); command != Command::None;
       command = ports_.readCommand()) {
    handled = true;
    switch (command) {
      case Command::Ping:
        ports_.sendFrame(Status::Ok, false);
        break;
      case Command::Capture:
        capture();
        break;
      case Command::Abort:  // Batal di antara dua sampel
        active_ = false;
        break;
      case Command::Unknown:
        ports_.sendFrame(Status::UnknownCommand, false);
        break;
      case Command::None:
        break;
    }
    // Dibatalkan saat CAPTURE berjalan: keluar dari mode juga terhitung selesai.
    if (command == Command::Capture && !active_) {
      return true;
    }
  }

  if (active_ && !handled) {
    if (ports_.nowMs() - lastCaptureMs_ >= timing_.idleMs) {
      active_ = false;
    } else {
      watchFingerLift();
    }
  }
  return wasActive && !active_;
}

void Session::capture() {
  active_ = true;

  bool aborted = false;
  Status status = waitForFinger(aborted);
  if (status == Status::Ok) {
    ports_.show(Prompt::Reading);
    ports_.wait(timing_.settleDelayMs);
    if (ports_.downloadImage() != SensorStatus::Ok) {
      status = Status::SensorFailed;
    }
  }

  // Capture yang dibatalkan tidak dibalas sama sekali, juga bila ABORT datang
  // saat gambar sedang dibaca. Kalau dibalas, komputer bisa menganggapnya
  // jawaban untuk capture berikutnya (milik user lain).
  if (aborted || abortRequested()) {
    mustLiftFinger_ = true;
    active_ = false;
    return;
  }

  if (status == Status::Ok) {
    mustLiftFinger_ = true;
    ports_.show(Prompt::Captured);
    ports_.sendFrame(status, true);
    ports_.show(Prompt::LiftFinger);
  } else {
    ports_.show(status == Status::NoFinger ? Prompt::NoFinger : Prompt::SensorFailed);
    ports_.sendFrame(status, false);
  }
  lastCaptureMs_ = ports_.nowMs();
}

// Status::Ok berarti jari siap dibaca; NoFinger berarti waktu tunggu habis.
Status Session::waitForFinger(bool &aborted) {
  const uint32_t startMs = ports_.nowMs();
  uint8_t noResponse = 0;
  ports_.show(mustLiftFinger_ ? Prompt::LiftFinger : Prompt::PlaceFinger);

  while (ports_.nowMs() - startMs < timing_.fingerTimeoutMs) {
    if (abortRequested()) {
      aborted = true;
      return Status::NoFinger;
    }
    const SensorStatus status = ports_.captureFinger();
    if (status == SensorStatus::NoResponse && ++noResponse >= kMaxNoResponse) {
      return Status::SensorFailed;
    }
    if (status == SensorStatus::NoFinger) {
      if (mustLiftFinger_) {
        mustLiftFinger_ = false;
        ports_.show(Prompt::PlaceFinger);
      }
    } else if (status == SensorStatus::Ok && !mustLiftFinger_) {
      return Status::Ok;
    }
    ports_.wait(timing_.pollMs);
  }
  return Status::NoFinger;
}

// Selama sebuah CAPTURE berjalan, hanya ABORT yang diperhatikan.
bool Session::abortRequested() {
  for (Command command = ports_.readCommand(); command != Command::None;
       command = ports_.readCommand()) {
    if (command == Command::Abort) {
      return true;
    }
  }
  return false;
}

void Session::watchFingerLift() {
  // Selisih bertanda tetap benar saat millis() kembali ke nol.
  if (!mustLiftFinger_ || static_cast<int32_t>(ports_.nowMs() - nextPollMs_) < 0) {
    return;
  }
  nextPollMs_ = ports_.nowMs() + timing_.pollMs;
  if (ports_.captureFinger() == SensorStatus::NoFinger) {
    mustLiftFinger_ = false;
    ports_.show(Prompt::Waiting);
  }
}

}  // namespace station
