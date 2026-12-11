#pragma once
#include <vector>
#include <atomic>
#include <cstdint>
namespace esphome::image{
enum ImageType{IMAGE_TYPE_RGB};enum Transparency{TRANSPARENCY_OPAQUE};
class Image{public:Image(const uint8_t *p,int w,int h,ImageType,Transparency):data_start_(p),width_(w),height_(h){}
 const uint8_t *get_data_start()const{return data_start_;}int get_width()const{return width_;}int get_height()const{return height_;}
 protected:const uint8_t *data_start_;int width_,height_;struct{const uint8_t *data{};}dsc_;
};}
namespace esphome::runtime_image{
enum ImageFormat{AUTO};inline std::atomic<int> live_images{0};
class RuntimeImage:public image::Image{public:
 RuntimeImage(ImageFormat,image::ImageType type,image::Transparency alpha,void *,bool,int w,int h):Image(nullptr,w,h,type,alpha),pixels(size_t(w)*h*3){++live_images;data_start_=pixels.data();}
 ~RuntimeImage(){--live_images;}std::vector<uint8_t>pixels;
};}
