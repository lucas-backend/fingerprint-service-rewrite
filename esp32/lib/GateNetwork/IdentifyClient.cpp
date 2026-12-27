#include "IdentifyClient.h"

#include <HTTPClient.h>
#include <Log.h>
#include <WiFi.h>

#include "app_settings.h"

IdentifyClient::IdentifyClient(const char *identifyUrl, const char *enrollUrl)
    : identifyUrl_(identifyUrl), enrollUrl_(enrollUrl) {}

bool IdentifyClient::identify(const FingerprintImage &image) {
  return post(identifyUrl_, image);
}

bool IdentifyClient::enroll(const FingerprintImage &image, const String &externalUserId) {
  return post(String(enrollUrl_) + "?externalUserId=" + externalUserId, image);
}

bool IdentifyClient::post(const String &url, const FingerprintImage &image) {
  if (WiFi.status() != WL_CONNECTED) {
    LOG_ERROR("WiFi tidak terhubung.");
    return false;
  }

  LOG_INFO("POST %s", url.c_str());

  HTTPClient http;
  if (!http.begin(url)) {
    LOG_ERROR("Gagal membuka koneksi HTTP.");
    return false;
  }
  http.addHeader("Content-Type", "application/octet-stream");
  http.setTimeout(settings::kHttpTimeoutMs);

  // HTTPClient meminta pointer non-const walau tidak mengubah isinya.
  const int httpCode = http.POST(const_cast<uint8_t *>(image.data), image.size);
  LOG_INFO("HTTP Status: %d", httpCode);

  if (httpCode > 0) {
    LOG_INFO("Response server: %s", http.getString().c_str());
  }
  http.end();

  return httpCode >= 200 && httpCode < 300;
}
