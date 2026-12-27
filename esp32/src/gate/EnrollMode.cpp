#include "EnrollMode.h"

#include <Feedback.h>

namespace {

const char *textFor(station::Prompt prompt) {
  switch (prompt) {
    case station::Prompt::PlaceFinger:
      return "Tempelkan jari";
    case station::Prompt::LiftFinger:
      return "Angkat jari";
    case station::Prompt::Reading:
      return "Tahan sebentar";
    case station::Prompt::Captured:
      return "Mengirim gambar";
    case station::Prompt::Waiting:
      return "Menunggu web";
    case station::Prompt::NoFinger:
      return "Tidak ada jari";
    case station::Prompt::SensorFailed:
      return "Sensor gagal";
  }
  return "";
}

}  // namespace

EnrollMode::EnrollMode(HardwareSerial &serial, R503Sensor &sensor, FingerprintImage &image,
                       LcdDisplay &lcd, AudioPlayer &audio)
    : SerialStationPorts(serial, sensor, image), lcd_(lcd), audio_(audio) {}

void EnrollMode::show(station::Prompt prompt) {
  lcd_.show("Mode registrasi", textFor(prompt));
  if (prompt == station::Prompt::Captured) {
    audio_.play(feedbackFor(GateEvent::Reading).track);  // bunyi pendek: boleh angkat jari
  }
}
