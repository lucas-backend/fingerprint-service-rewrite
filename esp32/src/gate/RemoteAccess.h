#pragma once

#include <AudioPlayer.h>
#include <GateController.h>
#include <LcdDisplay.h>
#include <R503Sensor.h>
#include <RemoteConsole.h>
#include <WifiLink.h>

#include "GateHardware.h"

// Konsol WiFi dan upload firmware lewat WiFi (OTA). Keduanya mati bila password
// kosong atau terlalu pendek.
class RemoteAccess {
 public:
  struct Devices {
    R503Sensor &sensor;
    LcdDisplay &lcd;
    AudioPlayer &audio;
    GateHardware &hardware;
    GateController &gate;
    WifiLink &wifi;
  };

  RemoteAccess(const char *password, const Devices &devices);

  // Panggil di setiap loop(). Menyala sendiri begitu WiFi tersambung.
  void poll();

 private:
  void start();
  void run(const char *command);
  void printStatus();

  const char *const password_;
  const bool enabled_;
  Devices devices_;
  RemoteConsole console_;
  bool started_ = false;
};
