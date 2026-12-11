#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace esphome::habbit_runtime {
struct DrawDiagnostic {
  uint64_t total_us{0},pixels{0};
  uint32_t tasks{0},frames{0},max_us{0},last_frame{0};
  std::array<uint64_t,8> kinds{};
  void add(uint32_t elapsed,uint32_t frame,uint32_t area,unsigned kind){
    total_us+=elapsed;pixels+=area;++tasks;max_us=std::max(max_us,elapsed);
    if(!frames || frame!=last_frame){++frames;last_frame=frame;}
    if(kind<kinds.size())kinds[kind]+=elapsed;
  }
};
enum class DiagnosticTouch { PRESS,RELEASE,CLICK,LOST,LONG,SCROLL };
struct InteractionDiagnostic {
  uint32_t presses{0},releases{0},clicks{0},lost{0},long_presses{0},scrolls{0},max_hold_ms{0};
  uint32_t pressed_at{0};bool active{false};
  void observe(DiagnosticTouch event,uint32_t now){
    switch(event){
      case DiagnosticTouch::PRESS:++presses;pressed_at=now;active=true;break;
      case DiagnosticTouch::RELEASE:
        ++releases;if(active)max_hold_ms=std::max(max_hold_ms,uint32_t(now-pressed_at));active=false;break;
      case DiagnosticTouch::CLICK:++clicks;break;
      case DiagnosticTouch::LOST:++lost;active=false;break;
      case DiagnosticTouch::LONG:++long_presses;break;
      case DiagnosticTouch::SCROLL:++scrolls;break;
    }
  }
  void clear_window(){
    // A held contact may straddle a reporting boundary.
    const auto at=pressed_at;const auto held=active;
    *this={};pressed_at=at;active=held;
  }
};
}  // namespace esphome::habbit_runtime
