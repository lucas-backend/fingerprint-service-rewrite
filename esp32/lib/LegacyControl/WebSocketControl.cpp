#include "WebSocketControl.h"

#include <Log.h>
#include <WiFi.h>

WebSocketControl::WebSocketControl(DeviceMode &mode, uint16_t port, const char *token)
    : mode_(mode), port_(port), token_(token), server_(port) {}

void WebSocketControl::begin() {
  server_.begin();
  server_.onEvent([this](uint8_t clientId, WStype_t type, uint8_t *payload, size_t length) {
    onEvent(clientId, type, payload, length);
  });
  LOG_INFO("WebSocket server aktif: ws://%s:%u", WiFi.localIP().toString().c_str(), port_);
}

void WebSocketControl::onEvent(uint8_t clientId, WStype_t type, uint8_t *payload,
                               size_t length) {
  if (clientId >= WEBSOCKETS_SERVER_CLIENT_MAX) {
    return;
  }

  if (type == WStype_CONNECTED) {
    LOG_INFO("WebSocket client %u terhubung", clientId);
    authenticated_[clientId] = false;
    server_.sendTXT(clientId, "{\"type\":\"auth_required\"}");
    return;
  }
  if (type == WStype_DISCONNECTED) {
    authenticated_[clientId] = false;
    return;
  }
  if (type != WStype_TEXT) {
    return;
  }

  String message;
  message.reserve(length);
  for (size_t i = 0; i < length; i++) {
    message += static_cast<char>(payload[i]);
  }
  message.trim();

  // Token tidak boleh ikut tercetak di Serial.
  if (message.startsWith("auth:")) {
    authenticate(clientId, message.substring(5));
    return;
  }

  LOG_INFO("WebSocket command: %s", message.c_str());
  if (!authenticated_[clientId]) {
    sendError(clientId, "Autentikasi diperlukan");
    return;
  }
  handleCommand(clientId, message);
}

void WebSocketControl::authenticate(uint8_t clientId, String token) {
  token.trim();
  if (token != token_) {
    sendError(clientId, "Autentikasi gagal");
    return;
  }
  authenticated_[clientId] = true;
  sendStatus(clientId);
}

void WebSocketControl::handleCommand(uint8_t clientId, const String &command) {
  if (command == "identify") {
    mode_.startIdentify();
    LOG_INFO("Mode IDENTIFICATION aktif.");
    broadcastIdentifyMode();
  } else if (command == "cancel") {
    mode_.startIdentify();
    LOG_INFO("Enrollment dibatalkan; mode identify aktif.");
    broadcastIdentifyMode();
  } else if (command == "status") {
    sendStatus(clientId);
  } else if (command.startsWith("enroll:")) {
    startEnrollment(clientId, command.substring(7));
  } else {
    sendError(clientId, "Perintah tidak dikenal");
  }
}

void WebSocketControl::startEnrollment(uint8_t clientId, const String &userId) {
  if (!mode_.startEnrollment(userId)) {
    sendError(clientId, "externalUserId tidak valid");
    return;
  }
  LOG_INFO("Mode ENROLLMENT aktif. ID: %s", mode_.enrollmentUserId().c_str());

  String json = "{\"type\":\"mode\",\"mode\":\"enroll\",\"externalUserId\":\"";
  json += mode_.enrollmentUserId();
  json += "\",\"ok\":true}";
  server_.broadcastTXT(json);
}

void WebSocketControl::sendStatus(uint8_t clientId) {
  String json = "{\"type\":\"status\",\"mode\":\"";
  json += mode_.isEnrolling() ? "enroll" : "identify";
  json += "\",\"externalUserId\":\"";
  json += mode_.enrollmentUserId();
  json += "\"}";
  server_.sendTXT(clientId, json);
}

void WebSocketControl::sendError(uint8_t clientId, const char *message) {
  String json = "{\"type\":\"error\",\"message\":\"";
  json += message;
  json += "\"}";
  server_.sendTXT(clientId, json);
}

void WebSocketControl::broadcastIdentifyMode() {
  server_.broadcastTXT("{\"type\":\"mode\",\"mode\":\"identify\",\"ok\":true}");
}
