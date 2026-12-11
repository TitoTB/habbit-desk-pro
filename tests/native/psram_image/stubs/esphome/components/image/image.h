#pragma once
#include <cstddef>
#include <cstdint>
struct TestImageDescriptor {
  struct { uint32_t w{},h{},stride{},cf{},flags{}; } header;
  size_t data_size{};const uint8_t *data{};
};
namespace esphome::image {
enum ImageType {IMAGE_TYPE_BINARY,IMAGE_TYPE_GRAYSCALE,IMAGE_TYPE_RGB,IMAGE_TYPE_RGB565};
enum Transparency {TRANSPARENCY_OPAQUE,TRANSPARENCY_CHROMA_KEY,TRANSPARENCY_ALPHA_CHANNEL};
// Match the pinned SDK's lazy descriptor and planar RGB565 alpha byte count.
class Image {
 public:
  Image(const uint8_t *data,int w,int h,ImageType type,Transparency transparency)
    :width_(w),height_(h),type_(type),data_start_(data),transparency_(transparency){
    bpp_=type==IMAGE_TYPE_RGB565?16:type==IMAGE_TYPE_RGB?(transparency==TRANSPARENCY_ALPHA_CHANNEL?32:24):type==IMAGE_TYPE_BINARY?1:8;
  }
  TestImageDescriptor *get_lv_image_dsc(){
    if(dsc_.data!=data_start_){
      dsc_.data=data_start_;dsc_.header={uint32_t(width_),uint32_t(height_),uint32_t(get_width_stride()),uint32_t(type_*10+transparency_),0};
      dsc_.data_size=get_width_stride()*height_;
    }
    return &dsc_;
  }
  const uint8_t *get_data_start()const{return data_start_;}
  size_t get_width_stride()const{return (width_*bpp_+7)/8;}
 protected:
  int width_,height_;ImageType type_;const uint8_t *data_start_;Transparency transparency_;size_t bpp_{};TestImageDescriptor dsc_{};
};
}
