#pragma once

#include <cstddef>
#include <cstdint>

namespace esphome::habbit_runtime {

// Owns a compact, externally allocated record. Old fixed-size preferences are
// still read by the runtime when no valid compact record has been saved yet.
class PersistedLayout {
 public:
  PersistedLayout() = default;
  ~PersistedLayout();
  PersistedLayout(const PersistedLayout &) = delete;
  PersistedLayout &operator=(const PersistedLayout &) = delete;
  const char *data() const;
  size_t size() const { return length_; }
  uint32_t checksum() const { return checksum_; }

 private:
  friend bool load_layout_record(PersistedLayout &record);
  uint8_t *buffer_{nullptr};
  size_t length_{0};
  uint32_t checksum_{0};
};

bool load_layout_record(PersistedLayout &record);
bool save_layout_record(const char *payload, size_t length, uint32_t checksum);

}  // namespace esphome::habbit_runtime
