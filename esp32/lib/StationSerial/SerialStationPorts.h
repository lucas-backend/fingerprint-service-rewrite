#pragma once

#include <Arduino.h>
#include <FingerprintImage.h>
#include <R503Sensor.h>
#include <StationSession.h>

// Menyambungkan sesi registrasi ke serial USB dan sensor. Dipakai firmware
// stasiun; firmware gerbang menambahkan layar dan suara lewat show().
class SerialStationPorts : public station::Ports {
 public:
  SerialStationPorts(HardwareSerial &serial, R503Sensor &sensor, FingerprintImage &image);

  uint32_t nowMs() override;
  void wait(uint32_t ms) override;
  station::Command readCommand() override;
  SensorStatus captureFinger() override;
  SensorStatus downloadImage() override;
  void sendFrame(station::Status status, bool withImage) override;

 private:
  HardwareSerial &serial_;
  R503Sensor &sensor_;
  FingerprintImage &image_;
  station::CommandReader reader_;
};
