#include "GateHardware.h"

#include <Arduino.h>
#include <Log.h>

GateHardware::GateHardware(R503Sensor &sensor, IdentifyClient &client, WifiLink &wifi,
                           LcdDisplay &lcd, AudioPlayer &audio)
    : sensor_(sensor), client_(client), wifi_(wifi), lcd_(lcd), audio_(audio) {}

uint32_t GateHardware::nowMs() { return millis(); }

void GateHardware::wait(uint32_t ms) { delay(ms); }

SensorStatus GateHardware::captureFinger() { return sensor_.captureFinger(); }

SensorStatus GateHardware::downloadImage() {
  const SensorStatus status = sensor_.downloadImage(image_);
  if (status != SensorStatus::Ok) {
    LOG_ERROR("UpImage gagal: %s (%u byte)", toString(status),
              static_cast<unsigned>(image_.size));
  }
  return status;
}

bool GateHardware::online() { return wifi_.connected(); }

ScanResult GateHardware::identify() { return client_.identify(image_); }

void GateHardware::show(GateEvent event, const char *detail, bool withSound) {
  const Feedback feedback = feedbackFor(event);
  const char *line2 = feedback.line2 != nullptr ? feedback.line2 : detail;
  lcd_.show(feedback.line1, line2);
  if (withSound) {
    audio_.play(feedback.track);
  }
  // Nama siswa sengaja tidak dicetak ke serial.
  LOG_INFO("[%s] %s", feedback.line1, feedback.line2 != nullptr ? feedback.line2 : "");
}
