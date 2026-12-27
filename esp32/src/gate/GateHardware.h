#pragma once

#include <AudioPlayer.h>
#include <FingerprintImage.h>
#include <GateController.h>
#include <IdentifyClient.h>
#include <LcdDisplay.h>
#include <R503Sensor.h>
#include <WifiLink.h>

// Menyambungkan alur gerbang (GateController) ke perangkat asli.
class GateHardware : public GatePorts {
 public:
  GateHardware(R503Sensor &sensor, IdentifyClient &client, WifiLink &wifi, LcdDisplay &lcd,
               AudioPlayer &audio);

  uint32_t nowMs() override;
  void wait(uint32_t ms) override;
  SensorStatus captureFinger() override;
  SensorStatus downloadImage() override;
  bool online() override;
  ScanResult identify() override;
  void show(GateEvent event, const char *detail, bool withSound) override;

  // Buffer gambar yang sama dipakai uji sensor, supaya RAM tidak dipakai dua kali.
  FingerprintImage &image() { return image_; }

 private:
  R503Sensor &sensor_;
  IdentifyClient &client_;
  WifiLink &wifi_;
  LcdDisplay &lcd_;
  AudioPlayer &audio_;
  FingerprintImage image_;  // hanya di RAM
};
