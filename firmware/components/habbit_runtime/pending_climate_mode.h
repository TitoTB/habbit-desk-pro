#pragma once
#include <cstdint>
#include <string>

namespace esphome::habbit_runtime {
// Provisional feedback only: never replace Home Assistant's actual state.
struct PendingClimateMode {
  static constexpr uint32_t TIMEOUT_MS=8000;
  std::string mode;
  uint32_t requested_at{0};
  bool active{false};
  bool request(const std::string &value,uint32_t now){
    if(active && mode==value)return false;
    mode=value;requested_at=now;active=true;return true;
  }
  bool confirm(const std::string &actual){
    if(!active || actual!=mode)return false;
    active=false;return true;
  }
  bool waiting(bool available,uint32_t now){
    if(!available || static_cast<uint32_t>(now-requested_at)>=TIMEOUT_MS)active=false;
    return active;
  }
};
}
