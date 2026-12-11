#include "layout_storage.h"
#include "esphome/core/log.h"
#include "esp_heap_caps.h"
#include "nvs.h"
#include <cstring>

namespace esphome::habbit_runtime {
namespace {
constexpr const char *TAG = "habbit.storage";
constexpr const char *NAMESPACE = "habbit_layout", *KEY = "design";
constexpr uint32_t VERSION = 3;
constexpr size_t MAX_PAYLOAD = 60000;
struct Header {
  uint32_t version, length, checksum;
};
static_assert(sizeof(Header) == 12);

uint8_t *allocate_record(size_t bytes) {
  auto *buffer = static_cast<uint8_t *>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!buffer) buffer = static_cast<uint8_t *>(heap_caps_malloc(bytes, MALLOC_CAP_8BIT));
  return buffer;
}
}  // namespace

PersistedLayout::~PersistedLayout() { heap_caps_free(buffer_); }
const char *PersistedLayout::data() const {
  return buffer_ ? reinterpret_cast<const char *>(buffer_ + sizeof(Header)) : nullptr;
}

bool load_layout_record(PersistedLayout &record) {
  nvs_handle_t handle;
  if (nvs_open(NAMESPACE, NVS_READONLY, &handle) != ESP_OK) return false;
  size_t bytes = 0;
  esp_err_t error = nvs_get_blob(handle, KEY, nullptr, &bytes);
  if (error != ESP_OK || bytes <= sizeof(Header) || bytes > sizeof(Header) + MAX_PAYLOAD) {
    nvs_close(handle);
    return false;
  }
  uint8_t *buffer = allocate_record(bytes);
  if (!buffer) {
    nvs_close(handle);
    ESP_LOGW(TAG, "Not enough memory to read layout (%u bytes)", static_cast<unsigned>(bytes));
    return false;
  }
  const size_t capacity = bytes;
  error = nvs_get_blob(handle, KEY, buffer, &bytes);
  nvs_close(handle);
  Header header{};
  if (error == ESP_OK && bytes == capacity) std::memcpy(&header, buffer, sizeof(header));
  uint32_t checksum = 2166136261u;
  if (error == ESP_OK && bytes == capacity && header.version == VERSION &&
      header.length == bytes - sizeof(Header)) {
    for (size_t i = sizeof(Header); i < bytes; ++i) checksum = (checksum ^ buffer[i]) * 16777619u;
    if (checksum == header.checksum) {
      heap_caps_free(record.buffer_);
      record.buffer_ = buffer;
      record.length_ = header.length;
      record.checksum_ = header.checksum;
      return true;
    }
  }
  heap_caps_free(buffer);
  ESP_LOGW(TAG, "Invalid compact layout; keeping the legacy record available");
  return false;
}

bool save_layout_record(const char *payload, size_t length, uint32_t checksum) {
  if (!payload || length == 0 || length > MAX_PAYLOAD) return false;
  const size_t bytes = sizeof(Header) + length;
  uint8_t *buffer = allocate_record(bytes);
  if (!buffer) {
    ESP_LOGW(TAG, "Not enough memory to save layout (%u bytes)", static_cast<unsigned>(bytes));
    return false;
  }
  const Header header{VERSION, static_cast<uint32_t>(length), checksum};
  std::memcpy(buffer, &header, sizeof(header));
  std::memcpy(buffer + sizeof(header), payload, length);
  nvs_handle_t handle;
  esp_err_t error = nvs_open(NAMESPACE, NVS_READWRITE, &handle);
  if (error == ESP_OK) {
    // One variable-length blob: no fixed 64 KB pending copy or comparison
    // buffer in ESPHome's preferences manager. Never erase the legacy key.
    error = nvs_set_blob(handle, KEY, buffer, bytes);
    if (error == ESP_OK) error = nvs_commit(handle);
    nvs_close(handle);
  }
  heap_caps_free(buffer);
  if (error != ESP_OK) {
    ESP_LOGW(TAG, "Layout save failed: %s", esp_err_to_name(error));
    return false;
  }
  ESP_LOGD(TAG, "Saved compact layout: %u bytes", static_cast<unsigned>(bytes));
  return true;
}
}  // namespace esphome::habbit_runtime
