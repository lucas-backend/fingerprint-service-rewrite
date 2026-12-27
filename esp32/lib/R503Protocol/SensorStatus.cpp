#include "SensorStatus.h"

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
