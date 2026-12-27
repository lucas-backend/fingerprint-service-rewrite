#include "SerialStationPorts.h"

SerialStationPorts::SerialStationPorts(HardwareSerial &serial, R503Sensor &sensor,
                                       FingerprintImage &image)
    : serial_(serial), sensor_(sensor), image_(image) {}

uint32_t SerialStationPorts::nowMs() { return millis(); }

void SerialStationPorts::wait(uint32_t ms) { delay(ms); }

station::Command SerialStationPorts::readCommand() {
  while (serial_.available()) {
    const station::Command command = reader_.feed(static_cast<char>(serial_.read()));
    if (command != station::Command::None) {
      return command;
    }
  }
  return station::Command::None;
}

SensorStatus SerialStationPorts::captureFinger() { return sensor_.captureFinger(); }

SensorStatus SerialStationPorts::downloadImage() { return sensor_.downloadImage(image_); }

void SerialStationPorts::sendFrame(station::Status status, bool withImage) {
  const uint8_t *payload = withImage ? image_.data : nullptr;
  const size_t size = withImage ? image_.size : 0;

  uint8_t header[station::kHeaderSize];
  uint8_t trailer[station::kCrcSize];
  station::buildHeader(status, static_cast<uint16_t>(size), header);
  station::buildTrailer(header, payload, size, trailer);

  serial_.write(header, sizeof(header));
  if (size > 0) {
    serial_.write(payload, size);
  }
  serial_.write(trailer, sizeof(trailer));
  serial_.flush();
}
