#include "SerialMenu.h"

#include <WiFi.h>

#include "app_settings.h"

// Menu ini adalah antarmuka admin, bukan pesan debug, jadi memakai Serial langsung.

SerialMenu::SerialMenu(DeviceMode &mode) : mode_(mode) {}

void SerialMenu::printHelp() const {
  Serial.println();
  Serial.println("======================================");
  Serial.println("        MENU ADMIN SERIAL MONITOR");
  Serial.println("======================================");
  Serial.println("i / identify       - Mode identification");
  Serial.println("e / enroll         - Enrollment interaktif");
  Serial.println("enroll <id>        - Enrollment langsung");
  Serial.println("status             - Lihat status device");
  Serial.println("cancel             - Batalkan enrollment");
  Serial.println("menu / help        - Tampilkan menu ini");
  Serial.println("--------------------------------------");
  Serial.println("Default: IDENTIFICATION");
  Serial.println("Baud rate: 115200, line ending: Newline");
  Serial.println("======================================");
}

void SerialMenu::poll() {
  if (!Serial.available()) {
    return;
  }

  String command = Serial.readStringUntil('\n');
  command.trim();
  String name = command;
  name.toLowerCase();

  if (name == "i" || name == "identify" || name == "identification" || name == "cancel") {
    mode_.startIdentify();
    Serial.println("Mode IDENTIFICATION aktif. Tempelkan jari untuk mencari kecocokan.");
  } else if (name == "menu" || name == "help") {
    printHelp();
  } else if (name == "e" || name == "enroll" || name == "enrollment") {
    startInteractiveEnrollment();
  } else if (name.startsWith("enroll ")) {
    enroll(command.substring(7));
  } else if (name == "status") {
    printStatus();
  } else {
    Serial.println("Perintah tidak dikenal. Ketik menu untuk bantuan.");
  }
}

void SerialMenu::startInteractiveEnrollment() {
  Serial.println();
  Serial.println("=== PENDAFTARAN FINGERPRINT ===");
  Serial.println("Masukkan externalUserId lalu tekan Enter.");
  Serial.println("Contoh: 550e8400-e29b-41d4-a716-446655440000");

  Serial.setTimeout(settings::kSerialInputTimeoutMs);
  const String userId = Serial.readStringUntil('\n');
  Serial.setTimeout(settings::kSerialTimeoutMs);

  enroll(userId);
}

void SerialMenu::enroll(const String &userId) {
  if (!mode_.startEnrollment(userId)) {
    Serial.println("Enrollment dibatalkan: externalUserId tidak valid.");
    return;
  }
  Serial.print("Mode ENROLLMENT aktif untuk ID: ");
  Serial.println(mode_.enrollmentUserId());
  Serial.println("Tempelkan jari sekarang. Ketik cancel untuk kembali ke identification.");
}

void SerialMenu::printStatus() const {
  Serial.println();
  Serial.println("=== STATUS DEVICE ===");
  Serial.print("Mode: ");
  Serial.println(mode_.isEnrolling() ? "ENROLLMENT" : "IDENTIFICATION");
  Serial.print("Enrollment ID: ");
  Serial.println(mode_.enrollmentUserId());
  Serial.print("WiFi: ");
  Serial.println(WiFi.status() == WL_CONNECTED ? "TERHUBUNG" : "TERPUTUS");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
}
