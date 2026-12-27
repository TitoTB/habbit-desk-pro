#include "habbit_runtime.h"
#include "page_ui.h"
#include "esphome/components/runtime_image/runtime_image.h"
#include "esphome/core/log.h"
#include "esp_heap_caps.h"
#include "mbedtls/sha256.h"
#include "nvs.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

namespace esphome::habbit_runtime {
namespace {
constexpr char TAG[] = "habbit.theme";
constexpr char STORE[] = "habbit_theme", KEY[] = "selected";
constexpr size_t BACKGROUND_BYTES = 1280 * 720 * 2;
constexpr size_t POSE_BYTES = 384 * 384 * 4;
constexpr size_t CHUNK = 4096, DIGEST_BYTES = 64, MAX_PACK = 144 * 1024;
constexpr size_t MIN_PACK = 72;
constexpr uint32_t EXPIRY_MS = 30000;

uint8_t *allocate(size_t bytes) {
  return static_cast<uint8_t *>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
}

bool valid_digest(const uint8_t *record, size_t size) {
  uint8_t digest[32];
  if (mbedtls_sha256(record + DIGEST_BYTES, size - DIGEST_BYTES, digest, 0) != 0) return false;
  char hex[DIGEST_BYTES + 1]{};
  for (size_t i = 0; i < sizeof(digest); ++i) std::snprintf(hex + i * 2, 3, "%02x", digest[i]);
  return std::memcmp(record, hex, DIGEST_BYTES) == 0;
}

bool decode_image(uint8_t *pixel_data, int width, int height, uint8_t *encoded, size_t size, bool alpha) {
  const auto format = alpha ? runtime_image::PNG : runtime_image::JPEG;
  runtime_image::RuntimeImage image(format, alpha ? image::IMAGE_TYPE_RGB : image::IMAGE_TYPE_RGB565,
      alpha ? image::TRANSPARENCY_ALPHA_CHANNEL : image::TRANSPARENCY_OPAQUE, nullptr, false, width, height);
  if (!image.set_external_buffer(pixel_data, width, height) || !image.begin_decode(size, format)) return false;
  return image.feed_data(encoded, size) == static_cast<int>(size) && image.is_decode_finished() && image.end_decode();
}

bool decode_dithered_wallpaper(uint8_t *target, uint8_t *encoded, size_t size) {
  constexpr int WIDTH = 1280, HEIGHT = 720;
  constexpr std::array<int, 3> LEVELS{31, 63, 31};
  constexpr size_t STRIDE = (WIDTH + 2) * 3;
  std::unique_ptr<uint8_t, decltype(&free)> rgb(allocate(WIDTH * HEIGHT * 3), free);
  std::unique_ptr<float, decltype(&free)> errors(
      reinterpret_cast<float *>(allocate(2 * STRIDE * sizeof(float))), free);
  if (!rgb || !errors) return false;
  constexpr uint8_t PNG_SIGNATURE[] = {137, 80, 78, 71, 13, 10, 26, 10};
  const auto format = size >= sizeof(PNG_SIGNATURE) &&
      std::memcmp(encoded, PNG_SIGNATURE, sizeof(PNG_SIGNATURE)) == 0 ? runtime_image::PNG : runtime_image::JPEG;
  runtime_image::RuntimeImage image(format, image::IMAGE_TYPE_RGB,
      image::TRANSPARENCY_OPAQUE, nullptr, false, WIDTH, HEIGHT);
  if (!image.set_external_buffer(rgb.get(), WIDTH, HEIGHT) ||
      !image.begin_decode(size, format) ||
      image.feed_data(encoded, size) != static_cast<int>(size) ||
      !image.is_decode_finished() || !image.end_decode()) return false;
  auto *current = errors.get();
  auto *following = current + STRIDE;
  std::fill_n(current, STRIDE, 0.0f);
  for (int y = 0; y < HEIGHT; ++y) {
    std::fill_n(following, STRIDE, 0.0f);
    const int step = y % 2 == 0 ? 1 : -1;
    for (int x = step > 0 ? 0 : WIDTH - 1; x >= 0 && x < WIDTH; x += step) {
      const int pixel = y * WIDTH + x;
      std::array<int, 3> code{};
      for (int channel = 0; channel < 3; ++channel) {
        const int position = 3 * (x + 1) + channel;
        const int level = LEVELS[channel];
        // RuntimeImage exposes RGB888 pixels in BGR byte order.
        const float value = std::clamp(rgb.get()[pixel * 3 + (2 - channel)] + current[position], 0.0f, 255.0f);
        code[channel] = static_cast<int>(value * level / 255.0f + 0.5f);
        const float error = (value - code[channel] * 255.0f / level) / 16.0f;
        current[position + step * 3] += 7 * error;
        following[position - step * 3] += 3 * error;
        following[position] += 5 * error;
        following[position + step * 3] += error;
      }
      const uint16_t color = (code[0] << 11) | (code[1] << 5) | code[2];
      target[pixel * 2] = color & 0xFF;
      target[pixel * 2 + 1] = color >> 8;
    }
    std::swap(current, following);
  }
  return true;
}

bool save_record(const uint8_t *record, size_t size) {
  nvs_handle_t handle;
  if (nvs_open(STORE, NVS_READWRITE, &handle) != ESP_OK) return false;
  esp_err_t error;
  if (record) {
    // Leave room for a maximum-sized design, Wi-Fi credentials and settings.
    nvs_stats_t stats{};
    constexpr size_t RESERVED_ENTRIES = (72 * 1024) / 32;
    const size_t required = (size + 31) / 32 + 64 + RESERVED_ENTRIES;
    error = nvs_get_stats(nullptr, &stats);
    if (error == ESP_OK && stats.available_entries >= required)
      error = nvs_set_blob(handle, KEY, record, size);
    else if (error == ESP_OK)
      error = ESP_ERR_NVS_NOT_ENOUGH_SPACE;
  } else {
    error = nvs_erase_key(handle, KEY);
    if (error == ESP_ERR_NVS_NOT_FOUND) error = ESP_OK;
  }
  if (error == ESP_OK) error = nvs_commit(handle);
  nvs_close(handle);
  if (error != ESP_OK) ESP_LOGW(TAG, "Theme storage: %s", esp_err_to_name(error));
  return error == ESP_OK;
}
}  // namespace

void HabbitRuntime::store_theme_chunk(int offset, int size, const std::string &hash, const std::string &data) {
  if (offset == -1) {
    theme_record_.reset();
    preview_offset_ = 0;
    theme_record_bytes_ = 0;
    preview_clear_ = true;
    return;
  }
  if (size < int(MIN_PACK) || size > int(MAX_PACK) || offset < 0 || offset >= size || hash.size() != DIGEST_BYTES ||
      hash.find_first_not_of("0123456789abcdef") != std::string::npos) return;
  const size_t count = std::min(CHUNK, size_t(size - offset));
  if (data.size() != ((count + 2) / 3) * 4) return;
  if (offset == 0) {
    preview_clear_ = false;
    theme_record_.reset(allocate(size + DIGEST_BYTES));
    if (!theme_record_) {
      preview_theme_status_ = "error:memory";
      return;
    }
    theme_record_bytes_ = size + DIGEST_BYTES;
    std::memcpy(theme_record_.get(), hash.data(), DIGEST_BYTES);
    preview_offset_ = 0;
    preview_theme_status_ = "receiving";
  }
  if (!theme_record_ || theme_record_bytes_ != size_t(size) + DIGEST_BYTES || preview_offset_ != size_t(offset) ||
      std::memcmp(theme_record_.get(), hash.data(), DIGEST_BYTES) != 0) return;
  auto *dest = theme_record_.get() + DIGEST_BYTES + offset;
  if (base64_decode(reinterpret_cast<const uint8_t *>(data.data()), data.size(), dest, count) != count) return;
  preview_offset_ += count;
  preview_last_chunk_ = millis();
}

std::unique_ptr<HabbitRuntime::PreviewTheme> HabbitRuntime::decode_theme_(uint8_t *record, size_t size) {
  static_assert(sizeof(ThemeStyle) == 56);
  constexpr size_t header_size = 4 + sizeof(ThemeStyle) + 3 * sizeof(uint32_t);
  if (size <= DIGEST_BYTES + header_size || size > DIGEST_BYTES + MAX_PACK || !valid_digest(record, size))
    return nullptr;
  uint8_t *pack = record + DIGEST_BYTES;
  const auto contains_header = [record, size](const uint8_t *start, size_t extension) {
    const auto offset = size_t(start - record);
    return offset < size && size - offset > header_size && extension < size - offset - header_size;
  };
  const bool star_wars = std::memcmp(pack, "HT06", 4) == 0;
  uint16_t variant_rect[4]{};
  uint32_t variant_sizes[3]{};
  uint8_t *variant_data = nullptr;
  if (star_wars) {
    constexpr size_t prefix = 4 + sizeof(variant_rect) + sizeof(variant_sizes);
    if (!contains_header(pack, prefix)) return nullptr;
    std::memcpy(variant_rect, pack + 4, sizeof(variant_rect));
    std::memcpy(variant_sizes, pack + 4 + sizeof(variant_rect), sizeof(variant_sizes));
    if (!variant_rect[2] || !variant_rect[3] || variant_rect[0] + variant_rect[2] > 384 ||
        variant_rect[1] + variant_rect[3] > 384) return nullptr;
    variant_data = pack + prefix;
    pack = variant_data;
    for (const auto bytes : variant_sizes) {
      if (!bytes || !contains_header(pack, bytes)) return nullptr;
      pack += bytes;
    }
  }
  uint32_t active_device_foreground = UINT32_MAX, screensaver_foreground = UINT32_MAX;
  if (std::memcmp(pack, "HT05", 4) == 0) {
    constexpr size_t color_prefix = 4 + 2 * sizeof(uint32_t);
    if (!contains_header(pack, color_prefix)) return nullptr;
    std::memcpy(&active_device_foreground, pack + 4, sizeof(uint32_t));
    std::memcpy(&screensaver_foreground, pack + 8, sizeof(uint32_t));
    if ((active_device_foreground > 0xFFFFFF && active_device_foreground != UINT32_MAX) ||
        (screensaver_foreground > 0xFFFFFF && screensaver_foreground != UINT32_MAX)) return nullptr;
    pack += color_prefix;
  }
  const auto *progress_cards = std::memcmp(pack, "HT04", 4) == 0 ? pack : nullptr;
  constexpr size_t progress_card_prefix = 6;
  if (progress_cards) {
    if (!contains_header(pack, progress_card_prefix)) return nullptr;
    pack += progress_card_prefix;
  }
  int progress_fill_percent = -1;
  if (std::memcmp(pack, "HT07", 4) == 0) {
    constexpr size_t progress_scale_prefix = 5;
    if (!contains_header(pack, progress_scale_prefix) || pack[4] > 100) return nullptr;
    progress_fill_percent = pack[4];
    pack += progress_scale_prefix;
  }
  const bool rings = std::memcmp(pack, "HT02", 4) == 0;
  const bool fade = std::memcmp(pack, "HT03", 4) == 0;
  if (star_wars && !fade) return nullptr;
  if (!rings && !fade && std::memcmp(pack, "HT01", 4) != 0) return nullptr;

  auto theme = std::unique_ptr<PreviewTheme>(new (std::nothrow) PreviewTheme());
  if (!theme) return nullptr;
  theme->rings = rings;
  theme->fade = fade;
  theme->star_wars = star_wars;
  theme->active_device_foreground = active_device_foreground;
  theme->screensaver_foreground = screensaver_foreground;
  theme->progress_card_fill_percent = progress_fill_percent;
  if (progress_cards) {
    theme->progress_card_background_opacity = progress_cards[4];
    theme->progress_card_fill_opacity = progress_cards[5];
  }
  uint32_t lengths[3];
  std::memcpy(&theme->style, pack + 4, sizeof(ThemeStyle));
  std::memcpy(lengths, pack + 4 + sizeof(ThemeStyle), sizeof(lengths));
  size_t remaining = size - (pack - record) - header_size;
  for (size_t i = 0; i < 3; ++i) {
    const uint32_t count = lengths[i];
    if (i == 2 && rings ? count != 0 : count == 0 || count > remaining) return nullptr;
    remaining -= count;
  }
  const auto &s = theme->style;
  if (remaining || s.font > 3 || s.header_opacity > 255 || s.badge_opacity > 255 ||
      s.widget_opacity > 255 || s.favorite_opacity > 255) return nullptr;
  const size_t variant_bytes = size_t(variant_rect[2]) * variant_rect[3] * 4;
  theme->bytes.reset(allocate(BACKGROUND_BYTES + 2 * POSE_BYTES + 3 * variant_bytes));
  if (!theme->bytes) return nullptr;

  uint8_t *pixel_data = theme->bytes.get();
  uint8_t *encoded = pack + header_size;
  // Keep the low-contrast gradients and fine HUD strokes when converting to the panel's RGB565.
  const bool decoded = (rings || fade) ? decode_dithered_wallpaper(pixel_data, encoded, lengths[0])
                             : decode_image(pixel_data, 1280, 720, encoded, lengths[0], false);
  if (!decoded) return nullptr;
  theme->background.reset(new (std::nothrow) image::Image(pixel_data, 1280, 720,
      image::IMAGE_TYPE_RGB565, image::TRANSPARENCY_OPAQUE));
  if (!theme->background) return nullptr;
  encoded += lengths[0];
  pixel_data += BACKGROUND_BYTES;
  for (size_t pose = 0; pose < theme->mascot.size(); ++pose) {
    uint16_t width = 384, height = 384;
    size_t metadata = 0;
    if (fade && pose == 1) {
      uint16_t rectangle[4];
      metadata = sizeof(rectangle);
      if (lengths[pose + 1] <= metadata) return nullptr;
      std::memcpy(rectangle, encoded, metadata);
      theme->overlay_x = rectangle[0];
      theme->overlay_y = rectangle[1];
      width = rectangle[2];
      height = rectangle[3];
      if (!width || !height || theme->overlay_x + width > 384 || theme->overlay_y + height > 384) return nullptr;
    }
    if (rings && pose == 1) {
      // The second image buffer is a reusable surface for composed frames.
      std::memcpy(pixel_data, pixel_data - POSE_BYTES, POSE_BYTES);
    } else if (!decode_image(pixel_data, width, height, encoded + metadata, lengths[pose + 1] - metadata, true)) {
      return nullptr;
    }
    theme->mascot[pose].reset(new (std::nothrow) image::Image(pixel_data, width, height,
        image::IMAGE_TYPE_RGB, image::TRANSPARENCY_ALPHA_CHANNEL));
    if (!theme->mascot[pose]) return nullptr;
    encoded += lengths[pose + 1];
    pixel_data += POSE_BYTES;
  }
  if (star_wars) {
    theme->variant_x = variant_rect[0];
    theme->variant_y = variant_rect[1];
    for (size_t i = 0; i < theme->variants.size(); ++i) {
      auto *pixels = pixel_data + i * variant_bytes;
      if (!decode_image(pixels, variant_rect[2], variant_rect[3], variant_data, variant_sizes[i], true))
        return nullptr;
      theme->variants[i].reset(new (std::nothrow) image::Image(pixels, variant_rect[2], variant_rect[3],
          image::IMAGE_TYPE_RGB, image::TRANSPARENCY_ALPHA_CHANNEL));
      if (!theme->variants[i]) return nullptr;
      variant_data += variant_sizes[i];
    }
  }
  theme->hash.assign(reinterpret_cast<const char *>(record), DIGEST_BYTES);
  return theme;
}

void HabbitRuntime::restore_theme_() {
  nvs_handle_t handle;
  if (nvs_open(STORE, NVS_READONLY, &handle) != ESP_OK) return;
  size_t size = 0;
  if (nvs_get_blob(handle, KEY, nullptr, &size) != ESP_OK ||
      size < DIGEST_BYTES + MIN_PACK || size > DIGEST_BYTES + MAX_PACK) {
    nvs_close(handle);
    return;
  }
  std::unique_ptr<uint8_t, decltype(&free)> record(allocate(size), free);
  const auto result = record ? nvs_get_blob(handle, KEY, record.get(), &size) : ESP_ERR_NO_MEM;
  nvs_close(handle);
  if (result != ESP_OK) return;
  auto next = decode_theme_(record.get(), size);
  if (!next) {
    ESP_LOGW(TAG, "Saved theme is invalid; keeping the original style");
    return;
  }
  select_theme_(std::move(next));
  ESP_LOGI(TAG, "Selected theme restored from flash before network connection");
}

void HabbitRuntime::select_theme_(std::unique_ptr<PreviewTheme> theme) {
  preview_poses_.clear();
  preview_theme_ = std::move(theme);
  if (preview_theme_) {
    for (auto &pose : preview_theme_->mascot) preview_poses_.push_back(pose.get());
  }
  preview_theme_status_ = preview_theme_ ? "active:" + preview_theme_->hash : "original";
}

void HabbitRuntime::update_preview_theme_() {
  if (!root_ || touch_interacting_(millis()) || assist_popup_visible_) return;
  std::unique_ptr<PreviewTheme> next;
  if (preview_clear_) {
    preview_clear_ = false;
    if (!save_record(nullptr, 0)) {
      preview_theme_status_ = "error:storage";
      return;
    }
  } else {
    if (!theme_record_) return;
    if (preview_offset_ + DIGEST_BYTES != theme_record_bytes_) {
      if (millis() - preview_last_chunk_ > EXPIRY_MS) {
        theme_record_.reset();
        preview_theme_status_ = "error:timeout";
      }
      return;
    }
    next = decode_theme_(theme_record_.get(), theme_record_bytes_);
    const bool saved = next && save_record(theme_record_.get(), theme_record_bytes_);
    theme_record_.reset();
    if (!saved) {
      preview_theme_status_ = next ? "error:storage" : "error:assets";
      return;
    }
  }
  if (!preview_theme_ && !next) {
    preview_theme_status_ = "original";
    return;
  }
  destroy_ui_();
  reset_mascot_();
  if (idle_wallpaper_) lv_image_set_src(idle_wallpaper_, nullptr);
  if (preview_theme_) {
    lv_image_cache_drop(preview_theme_->background->get_lv_image_dsc());
    for (auto &pose : preview_theme_->mascot) lv_image_cache_drop(pose->get_lv_image_dsc());
    for (auto &pose : preview_theme_->variants) if (pose) lv_image_cache_drop(pose->get_lv_image_dsc());
  }
  select_theme_(std::move(next));
  render_();
  dirty_ = true;
}

void HabbitRuntime::theme_widget_surface_(lv_obj_t *card, int radius, bool dimmed) {
  page_ui::widget_surface(card, radius, dimmed);
  if (!preview_theme_) return;
  lv_obj_set_style_bg_color(card, lv_color_hex(preview_theme_->style.widget_background), 0);
  lv_obj_set_style_bg_opa(card, preview_theme_->style.widget_opacity, 0);
}

void HabbitRuntime::theme_progress_card_surface_(lv_obj_t *card) {
  if (preview_theme_ && preview_theme_->progress_card_background_opacity >= 0)
    lv_obj_set_style_bg_opa(card, preview_theme_->progress_card_background_opacity, 0);
}

lv_opa_t HabbitRuntime::theme_progress_card_fill_(lv_opa_t fallback) const {
  if (preview_theme_ && preview_theme_->progress_card_fill_percent >= 0)
    return (fallback * preview_theme_->progress_card_fill_percent + 50) / 100;
  if (preview_theme_ && preview_theme_->progress_card_fill_opacity >= 0)
    return preview_theme_->progress_card_fill_opacity;
  return fallback;
}

uint32_t HabbitRuntime::theme_widget_fg_(uint32_t fallback) const {
  return preview_theme_ ? preview_theme_->style.widget_foreground : fallback;
}

uint32_t HabbitRuntime::theme_progress_(uint32_t fallback) const {
  return preview_theme_ ? preview_theme_->style.progress : fallback;
}

const std::string &HabbitRuntime::theme_font_(const std::string &fallback) const {
  static const std::array<std::string, 4> names{"outfit", "figtree", "space_grotesk", "rajdhani"};
  return preview_theme_ ? names[preview_theme_->style.font] : fallback;
}
}  // namespace esphome::habbit_runtime
