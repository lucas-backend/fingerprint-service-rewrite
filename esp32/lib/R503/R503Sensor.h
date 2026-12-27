#pragma once

#include <Arduino.h>
#include <R503Packet.h>
#include <SensorStatus.h>

#include "FingerprintImage.h"

class R503Sensor {
 public:
  explicit R503Sensor(HardwareSerial &uart);

  // Mencari baud sensor (57600 atau 115200), lalu menyetelnya ke targetBaud bila
  // berbeda. Setelan baud tersimpan permanen di sensor.
  // Mengembalikan baud yang dipakai, atau 0 bila sensor tidak menjawab; dalam
  // hal itu UART dibiarkan di targetBaud.
  uint32_t begin(uint32_t targetBaud, int8_t rxPin, int8_t txPin);

  // Menyuruh sensor memotret jari ke buffer internalnya.
  SensorStatus captureFinger();

  // Memindahkan gambar dari sensor ke ESP32. Hanya Ok bila gambarnya utuh.
  SensorStatus downloadImage(FingerprintImage &image);

 private:
  void openUart(uint32_t baud);
  bool answers();
  SensorStatus setBaud(uint32_t baud);
  void sendCommand(r503::Command command, const uint8_t *params = nullptr,
                   size_t paramCount = 0);

  HardwareSerial &uart_;
  int8_t rxPin_ = -1;
  int8_t txPin_ = -1;
};
