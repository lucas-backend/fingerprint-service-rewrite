#include "IdentifyClient.h"

#include <HTTPClient.h>
#include <IdentifyResult.h>
#include <Log.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <string.h>

#include "app_settings.h"

IdentifyClient::IdentifyClient(const char *url, const char *deviceKey, const char *rootCa)
    : url_(url), deviceKey_(deviceKey), rootCa_(rootCa) {}

ScanResult IdentifyClient::identify(const FingerprintImage &image) {
  String body;
  int status = post(image, body);

  // Kirim ulang hanya bila koneksi gagal dibuka. Bila server terlambat menjawab,
  // scan mungkin sudah tercatat, jadi tidak dikirim lagi.
  for (uint8_t retry = 1;
       retry <= settings::kHttpMaxRetries && status == HTTPC_ERROR_CONNECTION_REFUSED; retry++) {
    delay(settings::kHttpRetryDelayMs * retry);
    LOG_INFO("Kirim ulang ke-%u", retry);
    status = post(image, body);
  }

  const ScanResult result = parseIdentifyResult(status, body.c_str());
  LOG_INFO("HTTP %d, heap bebas %u byte", status, ESP.getFreeHeap());
  if (status < 200 || status >= 300) {
    // Balasan galat tidak berisi data siswa, jadi aman dicetak untuk diagnosis.
    LOG_ERROR("%s", status < 0 ? HTTPClient::errorToString(status).c_str() : body.c_str());
  }
  return result;
}

int IdentifyClient::post(const FingerprintImage &image, String &body) {
  body = "";
  if (WiFi.status() != WL_CONNECTED) {
    return HTTPC_ERROR_NOT_CONNECTED;
  }

  WiFiClient plain;
  WiFiClientSecure secure;
  const bool useTls = strncmp(url_, "https://", 8) == 0;
  if (useTls) {
    secure.setCACert(rootCa_);
    secure.setHandshakeTimeout(settings::kTlsHandshakeTimeoutSec);
  }

  HTTPClient http;
  if (!http.begin(useTls ? secure : plain, url_)) {
    LOG_ERROR("SERVER_URL tidak valid: %s", url_);
    return HTTPC_ERROR_CONNECTION_REFUSED;
  }
  http.setConnectTimeout(settings::kHttpConnectTimeoutMs);
  http.setTimeout(settings::kHttpTimeoutMs);
  http.addHeader("Content-Type", "application/octet-stream");
  if (deviceKey_[0] != '\0') {
    http.addHeader("X-Device-Key", deviceKey_);
  }

  // HTTPClient meminta pointer non-const walau tidak mengubah isinya.
  const int status = http.POST(const_cast<uint8_t *>(image.data), image.size);
  if (status > 0) {
    body = http.getString();
  }
  http.end();
  return status;
}
