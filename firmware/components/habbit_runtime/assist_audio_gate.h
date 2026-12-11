#pragma once

#include <atomic>
#include <cstdint>

namespace esphome::habbit_runtime {

// Audio task records completed output; only the main loop touches UI state.
class AssistAudioGate {
 public:
  void record_output(uint32_t frames) {
    if(frames)output_serial_.fetch_add(1,std::memory_order_relaxed);
  }
  void arm() {
    baseline_=output_serial_.load(std::memory_order_relaxed);
    started_=false;
  }
  bool update(bool announcing) {
    if(announcing && output_serial_.load(std::memory_order_relaxed)!=baseline_)started_=true;
    return started_;
  }
  bool started() const { return started_; }

 protected:
  std::atomic<uint32_t> output_serial_{0};
  uint32_t baseline_{0};
  bool started_{false};
};

}  // namespace esphome::habbit_runtime
