#include "R503Sensor.h"

#include <Log.h>
#include <string.h>

#include "app_settings.h"

namespace {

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

const char *toString(SensorStatus status) {
  switch (status) {
    case SensorStatus::Ok:
      return "ok";
    case SensorStatus::NoFinger:
      return "jari tidak terdeteksi";
    case SensorStatus::NoResponse:
      return "sensor tidak menjawab";
    case SensorStatus::BadPacket:
      return "paket sensor rusak";
    case SensorStatus::Rejected:
      return "perintah ditolak sensor";
    case SensorStatus::WrongImageSize:
      return "ukuran gambar tidak sesuai";
  }
  return "tidak diketahui";
}

R503Sensor::R503Sensor(HardwareSerial &uart) : uart_(uart) {}

void R503Sensor::begin(uint32_t baud, int8_t rxPin, int8_t txPin) {
  uart_.begin(baud, SERIAL_8N1, rxPin, txPin);
}

void R503Sensor::sendCommand(r503::Command command) {
  // Buang sisa balasan lama sebelum mengirim perintah baru.
  while (uart_.available()) {
    uart_.read();
  }

  uint8_t packet[r503::kCommandPacketSize];
  r503::buildCommandPacket(command, packet);
  uart_.write(packet, sizeof(packet));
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
