#pragma once
#include <algorithm>
#include <cstdint>
#include <cstddef>

namespace esphome::habbit_runtime {
// Separable box blur on the small BGR source, never on a full-screen frame.
// State survives batches; at most `budget` output pixels are processed per call.
class ArtworkBlur {
 public:
  void begin(const uint8_t *source,uint8_t *temporary,uint8_t *output,int width,int height,int radius=8) {
    source_=source;temporary_=temporary;output_=output;width_=width;height_=height;
    radius_=radius;stage_=line_=offset_=0;
  }
  bool done() const { return stage_==2; }
  void step(size_t budget) {
    while(budget-- && !done()){
      const bool horizontal=stage_==0;
      const int length=horizontal?width_:height_,lines=horizontal?height_:width_;
      const auto *input=horizontal?source_:temporary_;
      auto *output=horizontal?temporary_:output_;
      const auto position=[&](int along){
        along=std::clamp(along,0,length-1);
        return (horizontal?size_t(line_)*width_+along:size_t(along)*width_+line_)*3;
      };
      if(offset_==0){
        sum_[0]=sum_[1]=sum_[2]=0;
        for(int i=-radius_;i<=radius_;++i)
          for(int channel=0;channel<3;++channel)sum_[channel]+=input[position(i)+channel];
      }
      const int window=radius_*2+1;
      const size_t at=position(offset_),removed=position(offset_-radius_),added=position(offset_+radius_+1);
      for(int channel=0;channel<3;++channel){
        output[at+channel]=(sum_[channel]+window/2)/window;
        sum_[channel]+=int(input[added+channel])-input[removed+channel];
      }
      if(++offset_==length){offset_=0;if(++line_==lines){line_=0;++stage_;}}
    }
  }
 private:
  const uint8_t *source_{nullptr};
  uint8_t *temporary_{nullptr},*output_{nullptr};
  int width_{0},height_{0},radius_{8},stage_{2},line_{0},offset_{0},sum_[3]{};
};
// Prepare exact-size, centre-cropped RGB565 images once per track. The caller
// owns the buffers and processes small batches between input/audio updates.
class ArtworkResampler {
 public:
  ArtworkResampler(int sw, int sh, int dw, int dh) : sw_(sw), sh_(sh), dw_(dw) {
    const double step = std::min(double(sw) / dw, double(sh) / dh);
    step_ = static_cast<int64_t>(step * 65536);
    x0_ = static_cast<int64_t>(((sw - dw * step) / 2 + step / 2 - .5) * 65536);
    y0_ = static_cast<int64_t>(((sh - dh * step) / 2 + step / 2 - .5) * 65536);
  }
  uint16_t pixel(const uint8_t *bgr, size_t index) const {
    const int x = index % dw_, y = index / dw_;
    const int64_t sx = std::clamp(x0_ + x * step_, int64_t(0), int64_t(sw_ - 1) * 65536);
    const int64_t sy = std::clamp(y0_ + y * step_, int64_t(0), int64_t(sh_ - 1) * 65536);
    const int ix = sx >> 16, iy = sy >> 16;
    const int fx = (sx & 65535) >> 8, fy = (sy & 65535) >> 8;
    const auto *a = bgr + (size_t(iy) * sw_ + ix) * 3;
    const auto *b = bgr + (size_t(iy) * sw_ + std::min(ix + 1, sw_ - 1)) * 3;
    const auto *c = bgr + (size_t(std::min(iy + 1, sh_ - 1)) * sw_ + ix) * 3;
    const auto *d = bgr + (size_t(std::min(iy + 1, sh_ - 1)) * sw_ + std::min(ix + 1, sw_ - 1)) * 3;
    const auto channel = [&](int n) {
      return (a[n] * (256-fx) * (256-fy) + b[n] * fx * (256-fy) +
              c[n] * (256-fx) * fy + d[n] * fx * fy + 32768) >> 16;
    };
    constexpr uint8_t bayer[16] = {0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
    const int threshold = 31 - 2 * bayer[(y & 3) * 4 + (x & 3)];
    const auto quantize = [&](int value, int levels) {
      return std::min(levels, (value * levels * 32 + threshold * 255) / (255 * 32));
    };
    return (quantize(channel(2),31) << 11) | (quantize(channel(1),63) << 5) | quantize(channel(0),31);
  }
 private:
  int sw_, sh_, dw_;
  int64_t step_, x0_, y0_;
};
}  // namespace esphome::habbit_runtime
