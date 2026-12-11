#pragma once
#include <algorithm>
#include <cmath>

namespace esphome::habbit_runtime::motion {

inline float ease_out_cubic(float progress) {
  float remaining = 1.0f - std::clamp(progress, 0.0f, 1.0f);
  return 1.0f - remaining * remaining * remaining;
}

// Exact solution of an under-damped spring. Target changes preserve velocity,
// allowing another tap to interrupt the motion without snapping to a new start.
// Independent of LVGL and of Raven; the component applies the resulting values.
struct Spring {
  float value{1.0f}, velocity{0.0f}, target{1.0f};
  void step(float dt) {
    constexpr float omega = 21.0f;
    constexpr float damping = 0.48f;
    constexpr float wd = omega * 0.8772685f;  // sqrt(1 - damping^2)
    float offset = value - target;
    float b = (velocity + damping * omega * offset) / wd;
    float decay = std::exp(-damping * omega * dt);
    float c = std::cos(wd * dt), s = std::sin(wd * dt);
    value = target + decay * (offset * c + b * s);
    velocity = decay * ((b * wd - damping * omega * offset) * c -
                        (offset * wd + damping * omega * b) * s);
    if (std::abs(value - target) < 0.0005f && std::abs(velocity) < 0.005f) {
      value = target;
      velocity = 0.0f;
    }
  }
};
}  // namespace esphome::habbit_runtime::motion
