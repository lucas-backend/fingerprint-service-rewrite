#include "Feedback.h"

Feedback feedbackFor(GateEvent event) {
  switch (event) {
    case GateEvent::Booting:
      return {"Menyiapkan alat", "", 0};
    case GateEvent::Ready:
      return {"Tempelkan jari", "", 0};
    case GateEvent::Reading:
      return {"Membaca jari", "Tahan sebentar", 1};
    case GateEvent::Checking:
      return {"Memeriksa", "Mohon tunggu", 0};
    case GateEvent::Matched:
      return {"Dikenali", nullptr, 2};
    case GateEvent::NotMatched:
      return {"Tidak dikenali", "Coba jari lain", 3};
    case GateEvent::ReadFailed:
      return {"Gagal membaca", "Tempel ulang", 4};
    case GateEvent::NetworkDown:
      return {"Jaringan putus", "Coba lagi", 5};
    case GateEvent::DeviceRejected:
      return {"Alat ditolak", "Hubungi petugas", 6};
    case GateEvent::ServerError:
      return {"Layanan gagal", "Coba lagi", 5};
    case GateEvent::SensorFailed:
      return {"Sensor gagal", "Cek kabel", 6};
    case GateEvent::LiftFinger:
      return {"Angkat jari", "", 0};
  }
  return {"", "", 0};
}
