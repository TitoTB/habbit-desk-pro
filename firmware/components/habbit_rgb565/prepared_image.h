#pragma once
#include "esphome/components/image/image.h"
#include "esphome/core/component.h"
#include "esphome/core/log.h"
#include "esp_heap_caps.h"
#include "miniz.h"
namespace esphome::habbit_rgb565 {
class PreparedImage : public image::Image, public Component {
 public:
  PreparedImage(const uint8_t *data, int width, int height, image::ImageType type,
                image::Transparency transparency, bool compressed, size_t length)
      : image::Image(compressed ? nullptr : data, width, height, type, transparency),
        source_(data), length_(length), compressed_(compressed) {}
  float get_setup_priority() const override { return setup_priority::DATA; }
  void setup() override {
    if (!compressed_) return;
    size_t output_size = get_width_stride() * height_;
    auto *pixels = static_cast<uint8_t *>(heap_caps_malloc(output_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    auto *state = static_cast<tinfl_decompressor *>(heap_caps_malloc(sizeof(tinfl_decompressor), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!pixels || !state) { heap_caps_free(pixels); heap_caps_free(state); mark_failed(); return; }
    tinfl_init(state);
    size_t input_size = length_, decoded = output_size;
    auto status = tinfl_decompress(state, source_, &input_size, pixels, pixels, &decoded,
        TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    heap_caps_free(state);
    if (status != TINFL_STATUS_DONE || decoded != output_size) { heap_caps_free(pixels); mark_failed(); return; }
    data_start_ = pixels;
    ESP_LOGI("habbit.image", "Lossless texture loaded into PSRAM: %u bytes", static_cast<unsigned>(output_size));
  }
 protected:
  const uint8_t *source_;
  size_t length_;
  bool compressed_;
};
}
