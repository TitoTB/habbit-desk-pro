#pragma once
#include "esphome/components/image/image.h"
#include "esp_heap_caps.h"
#include <cstddef>
#include <cstring>

namespace esphome::habbit_runtime {
// Copy the complete encoded payload, including the separate RGB565 alpha plane.
// Keep the SDK Image metadata and LVGL descriptor exactly as in the source.
// This object owns its new pixels; the original flash Image is never modified.
class PsramImage final : public image::Image {
 public:
  explicit PsramImage(const image::Image &source) : image::Image(source) {
    // Descriptors are lazy in ESPHome. Initialize this copy before rebinding it,
    // otherwise a never-used source could leave a descriptor with zero dimensions.
    get_lv_image_dsc();
  }
  ~PsramImage() { heap_caps_free(pixels_); }
  PsramImage(const PsramImage &)=delete;
  PsramImage &operator=(const PsramImage &)=delete;
  bool cache() {
    if(pixels_)return true;
    if(!data_start_ || width_<1 || height_<1 || width_>8192 || height_>8192)return false;
    if(bpp_!=1 && bpp_!=8 && bpp_!=16 && bpp_!=24 && bpp_!=32)return false;
    size_t bytes=((size_t(width_)*bpp_+7)/8)*size_t(height_);
    // In the pinned SDK get_bpp()/descriptor.data_size describe only the color
    // plane for RGB565A8. Alpha follows it and MUST be copied too.
    if(type_==image::IMAGE_TYPE_RGB565 && transparency_==image::TRANSPARENCY_ALPHA_CHANNEL)
      bytes+=size_t(width_)*height_;
    if(bytes>8U*1024U*1024U)return false;
    auto *pixels=static_cast<uint8_t *>(heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!pixels)return false;
    std::memcpy(pixels,data_start_,bytes);
    pixels_=pixels;bytes_=bytes;data_start_=pixels;
    dsc_.data=pixels; // Preserve format, stride, dimensions, flags and alpha layout.
    return true;
  }
  size_t cached_bytes() const { return bytes_; }
 private:
  uint8_t *pixels_{nullptr};
  size_t bytes_{0};
};
}  // namespace esphome::habbit_runtime
