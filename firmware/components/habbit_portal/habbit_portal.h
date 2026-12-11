#pragma once
#include "esphome/core/component.h"
#include "esphome/components/captive_portal/captive_portal.h"
#include "esphome/components/web_server_base/web_server_base.h"

namespace esphome::habbit_portal {
class HabbitPortal : public Component, public AsyncWebHandler {
 public:
  explicit HabbitPortal(web_server_base::WebServerBase *base) : base_(base) {}
  // Register before Wi-Fi can start the stock captive portal's catch-all handler.
  float get_setup_priority() const override { return setup_priority::WIFI + 2.0f; }
  void setup() override { base_->add_handler_without_auth(this); }
  void set_page(const uint8_t *page, size_t size) { page_ = page; size_ = size; }
  bool canHandle(AsyncWebServerRequest *request) const override;
  void handleRequest(AsyncWebServerRequest *request) override;
 protected:
  web_server_base::WebServerBase *base_;
  const uint8_t *page_{nullptr};
  size_t size_{0};
};
}
