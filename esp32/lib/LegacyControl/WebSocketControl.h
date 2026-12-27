#pragma once

#include <Arduino.h>
#include <WebSocketsServer.h>

#include "DeviceMode.h"

// Server WebSocket untuk mengganti mode. Perintah teks:
//   auth:<token>, identify, cancel, status, enroll:<uuid>
class WebSocketControl {
 public:
  WebSocketControl(DeviceMode &mode, uint16_t port, const char *token);

  void begin();
  void loop() { server_.loop(); }

 private:
  void onEvent(uint8_t clientId, WStype_t type, uint8_t *payload, size_t length);
  void authenticate(uint8_t clientId, String token);
  void handleCommand(uint8_t clientId, const String &command);
  void startEnrollment(uint8_t clientId, const String &userId);
  void sendStatus(uint8_t clientId);
  void sendError(uint8_t clientId, const char *message);
  void broadcastIdentifyMode();

  DeviceMode &mode_;
  const uint16_t port_;
  const char *token_;
  WebSocketsServer server_;
  bool authenticated_[WEBSOCKETS_SERVER_CLIENT_MAX] = {};
};
