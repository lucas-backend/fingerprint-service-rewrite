#include "R503Sensor.h"

#include <Log.h>
#include <string.h>

#include "app_settings.h"

namespace {

constexpr uint32_t kKnownBauds[] = {57600, 115200};
constexpr uint32_t kBaudUnit = 9600;            // register baud = baud / 9600
constexpr uint8_t kBaudRegister = 4;            // nomor parameter SetSysPara
constexpr size_t kUartRxBuffer = 1024;

// Membaca byte UART dengan satu batas waktu untuk seluruh balasan.
class UartByteSource : public r503::ByteSource {
 public:
  UartByteSource(HardwareSerial &uart, uint32_t timeoutMs)
      : uart_(uart), startMs_(millis()), timeoutMs_(timeoutMs) {}

  bool read(uint8_t &byte) override {
    // Selisih waktu tetap benar saat millis() kembali ke nol (sekitar 49 hari).
    while (millis() - startMs_ < timeoutMs_) {
      if (uart_.available()) {
        byte = static_cast<uint8_t>(uart_.read());
        return true;
      }
      delay(1);
    }
    return false;
  }

 private:
  HardwareSerial &uart_;
  const uint32_t startMs_;
  const uint32_t timeoutMs_;
};

// Membaca satu paket dan menerjemahkan galatnya menjadi SensorStatus.
SensorStatus receive(r503::ByteSource &source, r503::Packet &packet) {
  switch (r503::readPacket(source, packet)) {
    case r503::ReadStatus::Ok:
      return SensorStatus::Ok;
    case r503::ReadStatus::Timeout:
      return SensorStatus::NoResponse;
    default:
      return SensorStatus::BadPacket;
  }
}

// Membaca balasan ACK untuk sebuah perintah.
SensorStatus receiveAck(r503::ByteSource &source, r503::Packet &packet) {
  const SensorStatus status = receive(source, packet);
  if (status != SensorStatus::Ok) {
    return status;
  }
  if (packet.id != r503::PacketId::Ack || packet.length < 1) {
    return SensorStatus::BadPacket;
  }

  const uint8_t code = packet.payload[0];
  if (code == r503::kConfirmOk) {
    return SensorStatus::Ok;
  }
  if (code == r503::kConfirmNoFinger) {
    return SensorStatus::NoFinger;
  }
  LOG_ERROR("R503 membalas kode 0x%02X", code);
  return SensorStatus::Rejected;
}

}  // namespace

R503Sensor::R503Sensor(HardwareSerial &uart) : uart_(uart) {}

uint32_t R503Sensor::begin(uint32_t targetBaud, int8_t rxPin, int8_t txPin) {
  rxPin_ = rxPin;
  txPin_ = txPin;
  uart_.setRxBufferSize(kUartRxBuffer);
  delay(settings::kR503BootMs);

  openUart(targetBaud);
  if (answers()) {
    return targetBaud;
  }
  for (const uint32_t baud : kKnownBauds) {
    if (baud == targetBaud) {
      continue;
    }
    openUart(baud);
    if (!answers()) {
      continue;
    }
    if (setBaud(targetBaud) != SensorStatus::Ok) {
      return baud;  // sensor menolak; tetap pakai baud lama
    }
    openUart(targetBaud);
    delay(100);
    return answers() ? targetBaud : 0;
  }
  openUart(targetBaud);
  return 0;
}

void R503Sensor::openUart(uint32_t baud) {
  uart_.end();
  uart_.begin(baud, SERIAL_8N1, rxPin_, txPin_);
}

bool R503Sensor::answers() {
  const uint8_t password[4] = {0, 0, 0, 0};  // sandi bawaan R503
  sendCommand(r503::Command::VerifyPassword, password, sizeof(password));

  UartByteSource source(uart_, settings::kR503ProbeTimeoutMs);
  r503::Packet packet;
  return receiveAck(source, packet) == SensorStatus::Ok;
}

SensorStatus R503Sensor::setBaud(uint32_t baud) {
  const uint8_t params[2] = {kBaudRegister, static_cast<uint8_t>(baud / kBaudUnit)};
  sendCommand(r503::Command::SetSysPara, params, sizeof(params));

  UartByteSource source(uart_, settings::kR503ReplyTimeoutMs);
  r503::Packet packet;
  return receiveAck(source, packet);
}

void R503Sensor::sendCommand(r503::Command command, const uint8_t *params, size_t paramCount) {
  // Buang sisa balasan lama sebelum mengirim perintah baru.
  while (uart_.available()) {
    uart_.read();
  }

  uint8_t packet[r503::kMaxCommandPacketSize];
  const size_t size = r503::buildCommandPacket(command, params, paramCount, packet);
  uart_.write(packet, size);
  uart_.flush();
}

SensorStatus R503Sensor::captureFinger() {
  sendCommand(r503::Command::GetImage);

  UartByteSource source(uart_, settings::kR503ReplyTimeoutMs);
  r503::Packet packet;
  return receiveAck(source, packet);
}

SensorStatus R503Sensor::downloadImage(FingerprintImage &image) {
  image.size = 0;
  sendCommand(r503::Command::UpImage);

  UartByteSource source(uart_, settings::kR503ImageTimeoutMs);
  r503::Packet packet;

  SensorStatus status = receiveAck(source, packet);
  if (status != SensorStatus::Ok) {
    return status;
  }

  // Setelah ACK: paket Data berulang, ditutup satu paket End.
  while (true) {
    status = receive(source, packet);
    if (status != SensorStatus::Ok) {
      return status;
    }
    if (packet.id != r503::PacketId::Data && packet.id != r503::PacketId::End) {
      continue;
    }
    if (image.size + packet.length > kFingerprintImageSize) {
      return SensorStatus::WrongImageSize;
    }

    memcpy(image.data + image.size, packet.payload, packet.length);
    image.size += packet.length;

    if (packet.id == r503::PacketId::End) {
      return image.size == kFingerprintImageSize ? SensorStatus::Ok
                                                 : SensorStatus::WrongImageSize;
    }
  }
}
