#include "habbit_runtime.h"

#include "esphome/components/api/homeassistant_service.h"
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include "mbedtls/sha256.h"
#include "miniz.h"
#include <algorithm>
#include <cstdio>
#include <new>

namespace esphome::habbit_runtime {
namespace {
constexpr size_t CHUNK_SIZE = 4096;
constexpr size_t MAX_PACK_SIZE = 512 * 1024;
constexpr unsigned MEMORY_FLAGS = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
}

void HabbitRuntime::reset_mascot_() {
  if (mascot_.call) {
    const auto id = mascot_.call;
    mascot_.call = 0;
    cancel_timeout(id);
    api::global_api_server->handle_action_response(id, false, StringRef());
  }
  for (const auto &pose : mascot_.poses)
    if (pose) lv_image_cache_drop(pose->get_lv_image_dsc());
  downloaded_poses_.clear();
  mascot_.poses = {};
  mascot_ = MascotDownload{};
}

void HabbitRuntime::fail_mascot_download_() {
  reset_mascot_();
  mascot_.next_request = millis() + 30000;
  ESP_LOGW("habbit.mascot", "Mascot download failed; retrying in 30 seconds");
}

void HabbitRuntime::update_mascot_() {
  const uint32_t now = millis();
  if (preview_theme_ || !original_clock_poses_().empty() || mascot_.call || !connected_ || !clock_art_ ||
      connection_screen_ != ConnectionScreen::ONLINE || touch_interacting_(now) ||
      (mascot_.next_request && static_cast<int32_t>(now - mascot_.next_request) < 0))
    return;

  if (mascot_.compressed && mascot_.offset == mascot_.size) {
    if (decode_mascot_()) show_mascot_();
    else fail_mascot_download_();
    return;
  }

  static uint32_t next_call = 0x58000000;
  const uint32_t id = mascot_.call = ++next_call;
  auto *server = api::global_api_server;
  server->register_action_response_callback(id, [this, id](const api::ActionResponse &response) {
    if (mascot_.call != id) return;
    mascot_.call = 0;
    cancel_timeout(id);
    if (!response.is_success() || !accept_mascot_chunk_(response.get_json()["response"])) {
      fail_mascot_download_();
      return;
    }
    mascot_.next_request = millis() + 30;
  });
  std::string node = App.get_name().str();
  std::replace(node.begin(), node.end(), '-', '_');
  node += "_apply_layout";
  const std::string offset = std::to_string(mascot_.offset);
  api::HomeassistantActionRequest call;
  call.service = StringRef("habbit_desk_pro.mascot_chunk");
  call.call_id = id;
  call.wants_response = true;
  const std::pair<const char *, const std::string *> fields[] = {
      {"node", &node}, {"mascot", &clock_config_.mascot}, {"offset", &offset}, {"sha256", &mascot_.sha256}};
  call.data.init(std::size(fields));
  for (const auto &[key, value] : fields) {
    auto &entry = call.data.emplace_back();
    entry.key = StringRef(key);
    entry.value = StringRef(*value);
  }
  set_timeout(id, 15000, [id]() { api::global_api_server->handle_action_response(id, false, StringRef()); });
  server->send_homeassistant_action(call);
}

bool HabbitRuntime::accept_mascot_chunk_(JsonObjectConst data) {
  const std::string_view id = data["id"] | "";
  const std::string_view hash = data["sha256"] | "";
  const size_t size = data["size"] | 0U;
  const size_t offset = data["offset"] | 0U;
  if (id != clock_config_.mascot || offset != mascot_.offset || offset >= size || size > MAX_PACK_SIZE ||
      hash.size() != 64 || hash.find_first_not_of("0123456789abcdef") != std::string_view::npos)
    return false;
  if (mascot_.compressed) {
    if (mascot_.size != size || mascot_.sha256 != hash) return false;
  } else {
    mascot_.compressed.reset(static_cast<uint8_t *>(heap_caps_malloc(size, MEMORY_FLAGS)));
    if (!mascot_.compressed) return false;
    mascot_.size = size;
    mascot_.sha256 = hash;
  }
  const size_t bytes = std::min(CHUNK_SIZE, size - offset);
  const std::string_view encoded = data["data"] | "";
  if (encoded.size() != ((bytes + 2) / 3) * 4 ||
      base64_decode(reinterpret_cast<const uint8_t *>(encoded.data()), encoded.size(),
                    mascot_.compressed.get() + offset, bytes) != bytes)
    return false;
  mascot_.offset += bytes;
  return true;
}

bool HabbitRuntime::decode_mascot_() {
  uint8_t digest[32];
  if (mbedtls_sha256(mascot_.compressed.get(), mascot_.size, digest, 0) != 0) return false;
  char hex[65];
  for (size_t i = 0; i < sizeof(digest); ++i) std::snprintf(hex + i * 2, 3, "%02x", digest[i]);
  if (mascot_.sha256 != hex) return false;

  const int edge = find_mascot_asset(clock_config_.mascot)->size;
  const size_t pose_size = size_t(edge) * edge * 4;
  const size_t raw_size = pose_size * mascot_.poses.size();
  mascot_.pixels.reset(static_cast<uint8_t *>(heap_caps_malloc(raw_size, MEMORY_FLAGS)));
  std::unique_ptr<tinfl_decompressor, decltype(&heap_caps_free)> decoder{
      static_cast<tinfl_decompressor *>(heap_caps_malloc(sizeof(tinfl_decompressor), MEMORY_FLAGS)), heap_caps_free};
  if (!mascot_.pixels || !decoder) return false;
  tinfl_init(decoder.get());
  size_t input = mascot_.size, output = raw_size;
  auto *pixels = mascot_.pixels.get();
  const auto status = tinfl_decompress(decoder.get(), mascot_.compressed.get(), &input, pixels, pixels, &output,
      TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
  if (status != TINFL_STATUS_DONE || output != raw_size || input != mascot_.size) return false;
  mascot_.compressed.reset();
  for (size_t pose = 0; pose < mascot_.poses.size(); ++pose) {
    mascot_.poses[pose].reset(new (std::nothrow) image::Image(pixels + pose * pose_size, edge, edge,
        image::IMAGE_TYPE_RGB, image::TRANSPARENCY_ALPHA_CHANNEL));
    if (!mascot_.poses[pose]) return false;
  }
  for (const auto &pose : mascot_.poses) downloaded_poses_.push_back(pose.get());
  ESP_LOGI("habbit.mascot", "Loaded %s (%u bytes)", clock_config_.mascot.c_str(), static_cast<unsigned>(raw_size));
  return true;
}

}  // namespace esphome::habbit_runtime
