#include "artwork_resampler.h"
#include <cassert>
#include <vector>
#include <cstdio>
using esphome::habbit_runtime::ArtworkResampler;
int main(){
  // Incremental blur must match a direct edge-clamped box filter, including
  // tiny/narrow sources and all channels. Original covers remain untouched.
  for(auto size:std::vector<std::pair<int,int>>{{1,1},{1,7},{9,1},{7,5}}){
    const auto [w,h]=size;const int radius=2,window=5;
    std::vector<uint8_t> input(w*h*3),temporary(input.size()),output(input.size()),reference(input.size()),horizontal(input.size());
    for(size_t p=0;p<input.size();++p)input[p]=(p*31)%256;
    const auto original=input;
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)for(int c=0;c<3;++c){
      int sum=0;for(int n=-radius;n<=radius;++n)sum+=input[(y*w+std::clamp(x+n,0,w-1))*3+c];
      horizontal[(y*w+x)*3+c]=(sum+window/2)/window;
    }
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)for(int c=0;c<3;++c){
      int sum=0;for(int n=-radius;n<=radius;++n)sum+=horizontal[(std::clamp(y+n,0,h-1)*w+x)*3+c];
      reference[(y*w+x)*3+c]=(sum+window/2)/window;
    }
    esphome::habbit_runtime::ArtworkBlur blur;
    blur.begin(input.data(),temporary.data(),output.data(),w,h,radius);
    size_t steps=0;while(!blur.done()){blur.step(3);assert(++steps<=size_t(w*h*2));}
    assert(input==original && output==reference);
    blur.step(100);assert(output==reference);
  }
  // Edges and 1px sources must never read outside the source buffer.
  for(auto channel:{0,255}){
    uint8_t input[]={uint8_t(channel),uint8_t(channel),uint8_t(channel)};
    ArtworkResampler resize(1,1,1280,720);
    for(size_t p=0;p<1280U*720U;++p)assert(resize.pixel(input,p)==(channel?0xffff:0));
  }
  uint8_t red[]={0,0,255};
  assert(ArtworkResampler(1,1,1,1).pixel(red,0)==0xf800);
  // A wide source's outer columns are cropped, not squeezed into a square.
  const uint8_t wide[]={255,0,0, 0,0,255, 0,0,255, 255,0,0};
  ArtworkResampler crop(4,1,2,2);
  for(size_t p=0;p<4;++p)assert(crop.pixel(wide,p)==0xf800);
  // Upscaling interpolates instead of repeating nearest-neighbour blocks.
  const uint8_t ramp[]={0,0,0, 255,255,255};
  ArtworkResampler smooth(2,1,8,4);
  const auto left=smooth.pixel(ramp,0), middle=smooth.pixel(ramp,3), right=smooth.pixel(ramp,7);
  assert(left==0 && middle>left && middle<right && right==0xffff);
  // Interrupting work into small batches produces exactly the same raster.
  std::vector<uint8_t> source(13*7*3);
  for(size_t i=0;i<source.size();++i)source[i]=i*37;
  ArtworkResampler resize(13,7,31,17);
  std::vector<uint16_t> whole(31*17),chunked(whole.size());
  for(size_t i=0;i<whole.size();++i)whole[i]=resize.pixel(source.data(),i);
  for(size_t start=0;start<whole.size();start+=11)
    for(size_t i=start;i<std::min(start+11,whole.size());++i)chunked[i]=resize.pixel(source.data(),i);
  assert(whole==chunked);
  // Ordered dithering retains intermediate tones rather than one flat level.
  const uint8_t gray[]={128,128,128};
  ArtworkResampler dither(1,1,4,4);
  bool varied=false;for(size_t i=1;i<16;++i)varied|=dither.pixel(gray,i)!=dither.pixel(gray,0);
  assert(varied);
  puts("PASS artwork crop, interpolation, RGB565 dithering, bounds and incremental rendering");
}
