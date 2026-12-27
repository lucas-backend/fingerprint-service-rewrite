#pragma once

#include <Arduino.h>

// Folder LegacyControl berisi mode enroll, menu serial, dan WebSocket lama.
// Semuanya dipertahankan di tahap 1 dan dihapus atau dipindah di tahap 3.

// Mode kerja perangkat: identifikasi (bawaan) atau pendaftaran untuk satu user.
class DeviceMode {
 public:
  bool isEnrolling() const { return enrolling_; }
  const String &enrollmentUserId() const { return userId_; }

  // Mengembalikan false bila userId bukan UUID.
  bool startEnrollment(String userId);

  void startIdentify() { enrolling_ = false; }

 private:
  bool enrolling_ = false;
  String userId_;
};
