#pragma once

#include <Arduino.h>
#include <R503Packet.h>

#include "FingerprintImage.h"

enum class SensorStatus {
  Ok,
  NoFinger,        // tidak ada jari di sensor
  NoResponse,      // sensor tidak menjawab sampai batas waktu
  BadPacket,       // paket rusak atau tidak sesuai urutan
  Rejected,        // sensor membalas dengan kode galat
  WrongImageSize,  // gambar tidak tepat 18.432 byte
};

const char *toString(SensorStatus status);

class R503Sensor {
 public:
  explicit R503Sensor(HardwareSerial &uart);

  void begin(uint32_t baud, int8_t rxPin, int8_t txPin);

  // Menyuruh sensor memotret jari ke buffer internalnya.
  SensorStatus captureFinger();

  // Memindahkan gambar dari sensor ke ESP32. Hanya Ok bila gambarnya utuh.
  SensorStatus downloadImage(FingerprintImage &image);

 private:
  void sendCommand(r503::Command command);

  HardwareSerial &uart_;
};
