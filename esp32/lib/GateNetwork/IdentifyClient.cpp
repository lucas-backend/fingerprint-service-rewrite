#include "IdentifyClient.h"

#include <HTTPClient.h>
#include <Log.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <string.h>

#include "app_settings.h"

namespace {

bool isHttpsUrl(const char *url) {
  return url != nullptr && strncmp(url, "https://", 8) == 0;
}

}  // namespace

IdentifyClient::IdentifyClient(const char *identifyUrl,
                               const char *deviceKey, const char *rootCaPem)
    : identifyUrl_(identifyUrl), deviceKey_(deviceKey), rootCaPem_(rootCaPem) {}

ServerReply IdentifyClient::identify(const FingerprintImage &image) {
  if (WiFi.status() != WL_CONNECTED) {
    LOG_ERROR("WiFi tidak terhubung.");
    return ServerReply{0, String()};
  }

  LOG_INFO("POST %s", identifyUrl_);

  // Klien harus hidup selama request berjalan. HTTPS memakai
  // WiFiClientSecure; HTTP biasa tetap didukung untuk tes di LAN
  // (misalnya http://192.168.1.100:8000/...).
  WiFiClient plainClient;
  WiFiClientSecure secureClient;
  const bool https = isHttpsUrl(identifyUrl_);
  if (https) {
    secureClient.setHandshakeTimeout(settings::kHttpTimeoutMs / 1000);
    if (rootCaPem_ != nullptr) {
      secureClient.setCACert(rootCaPem_);
    } else {
      secureClient.setInsecure();
      if (!warnedInsecureTls_) {
        warnedInsecureTls_ = true;
        LOG_ERROR(
            "HTTPS tanpa verifikasi sertifikat: isi LIMEN_ROOT_CA di "
            "config.h agar server bisa diverifikasi.");
      }
    }
  }

  HTTPClient http;
  const bool begun = https ? http.begin(secureClient, identifyUrl_)
                           : http.begin(plainClient, identifyUrl_);
  if (!begun) {
    LOG_ERROR("Gagal membuka koneksi HTTP.");
    return ServerReply{0, String()};
  }
  http.addHeader("Content-Type", "application/octet-stream");
  // Backend menolak identify tanpa kunci perangkat ini (401).
  http.addHeader("X-Device-Key", deviceKey_);
  http.setTimeout(settings::kHttpTimeoutMs);

  // HTTPClient meminta pointer non-const walau tidak mengubah isinya.
  const int httpCode =
      http.POST(const_cast<uint8_t *>(image.data), image.size);
  LOG_INFO("HTTP Status: %d", httpCode);

  String body;
  if (httpCode > 0) {
    body = http.getString();
    LOG_INFO("Response server: %s", body.c_str());
  }
  http.end();

  return ServerReply{httpCode, body};
}
