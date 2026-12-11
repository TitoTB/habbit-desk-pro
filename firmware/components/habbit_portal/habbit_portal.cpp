#include "habbit_portal.h"

namespace esphome::habbit_portal {
bool HabbitPortal::canHandle(AsyncWebServerRequest *request) const {
  auto *portal = captive_portal::global_captive_portal;
  if (!portal || !portal->is_active()) return false;
  char buffer[AsyncWebServerRequest::URL_BUF_SIZE];
  auto url = request->url_to(buffer);
  if (request->method() == HTTP_POST) return url == "/wifisave";
  // Keep native network scanning, legacy save links, and firmware upload routes.
  return request->method() == HTTP_GET && url != "/config.json" && url != "/wifisave" && url != "/update";
}

void HabbitPortal::handleRequest(AsyncWebServerRequest *request) {
  if (request->method() == HTTP_POST) {
    const auto ssid = request->arg("ssid");
    const auto password = request->arg("psk");
    if (ssid.empty() || ssid.size() > 32 || password.size() > 64) {
      request->send(400, "text/plain", "Revisa el nombre de red y la contraseña.");
      return;
    }
    captive_portal::global_captive_portal->handle_wifisave(request);
    return;
  }
  auto *response = request->beginResponse(200, "text/html; charset=utf-8", page_, size_);
  response->addHeader("Content-Encoding", "gzip");
  response->addHeader("Cache-Control", "no-store");
  request->send(response);
}
}
