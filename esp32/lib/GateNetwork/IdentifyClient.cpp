#include "IdentifyClient.h"

#include <HTTPClient.h>
#include <Log.h>
#include <WiFi.h>

#include "app_settings.h"

IdentifyClient::IdentifyClient(const char *identifyUrl, const char *enrollUrl)
    : identifyUrl_(identifyUrl), enrollUrl_(enrollUrl) {}

ServerReply IdentifyClient::identify(const FingerprintImage &image) {
  return post(identifyUrl_, image);
}

ServerReply IdentifyClient::enroll(const FingerprintImage &image,
                                   const String &externalUserId) {
  return post(String(enrollUrl_) + "?externalUserId=" + externalUserId, image);
}

ServerReply IdentifyClient::post(const String &url,
                                 const FingerprintImage &image) {
  if (WiFi.status() != WL_CONNECTED) {
    LOG_ERROR("WiFi tidak terhubung.");
    return ServerReply{0, String()};
  }

  LOG_INFO("POST %s", url.c_str());

  HTTPClient http;
  if (!http.begin(url)) {
    LOG_ERROR("Gagal membuka koneksi HTTP.");
    return ServerReply{0, String()};
  }
  http.addHeader("Content-Type", "application/octet-stream");
  http.setTimeout(settings::kHttpTimeoutMs);

  // HTTPClient meminta pointer non-const walau tidak mengubah isinya.
  const int httpCode = http.POST(const_cast<uint8_t *>(image.data), image.size);
  LOG_INFO("HTTP Status: %d", httpCode);

  String body;
  if (httpCode > 0) {
    body = http.getString();
    LOG_INFO("Response server: %s", body.c_str());
  }
  http.end();

  return ServerReply{httpCode, body};
}
