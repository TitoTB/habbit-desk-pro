#include "psram_image.h"
#include <cassert>
#include <vector>
#include <cstdio>
using namespace esphome::image;
using esphome::habbit_runtime::PsramImage;
int main(){
  for(auto mode:{TRANSPARENCY_OPAQUE,TRANSPARENCY_ALPHA_CHANNEL,TRANSPARENCY_CHROMA_KEY}){
    const size_t bytes=mode==TRANSPARENCY_ALPHA_CHANNEL?18:12;
    std::vector<uint8_t> pixels(bytes);for(size_t i=0;i<bytes;++i)pixels[i]=i*17;
    const auto original=pixels;
    Image source(pixels.data(),3,2,IMAGE_TYPE_RGB565,mode);
    // Cache a never-rendered source: the new lazy descriptor must be valid.
    {
      PsramImage cached(source);
      assert(cached.cache());assert(cached.cached_bytes()==bytes);
      assert(live_bytes==bytes && last_flags==(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
      assert(cached.get_data_start()!=source.get_data_start());
      assert(std::memcmp(cached.get_data_start(),pixels.data(),bytes)==0);
      const auto *actual=cached.get_lv_image_dsc(),*expected=source.get_lv_image_dsc();
      assert(actual->header.w==3 && actual->header.h==2 && actual->header.stride==expected->header.stride);
      assert(actual->header.cf==expected->header.cf && actual->data_size==expected->data_size);
      const auto allocations=allocation_calls;assert(cached.cache() && allocation_calls==allocations);
      // Changing the test source proves alpha and colors live independently.
      pixels.back()^=0xff;assert(cached.get_data_start()[bytes-1]==original.back());
      assert(source.get_data_start()==pixels.data());
    }
    assert(live_bytes==0);
  }
  uint8_t pixels[4]={1,2,3,4};Image source(pixels,2,1,IMAGE_TYPE_RGB565,TRANSPARENCY_OPAQUE);
  fail_allocation=true;
  {
    PsramImage cached(source);assert(!cached.cache());
    assert(cached.get_data_start()==pixels && cached.cached_bytes()==0 && live_bytes==0);
    fail_allocation=false;assert(cached.cache());assert(std::memcmp(cached.get_data_start(),pixels,4)==0);
  }
  assert(live_bytes==0);
  Image empty(nullptr,0,0,IMAGE_TYPE_RGB565,TRANSPARENCY_OPAQUE);
  PsramImage invalid(empty);const auto allocations=allocation_calls;
  assert(!invalid.cache() && allocation_calls==allocations);
  puts("PASS PSRAM images: exact pixels and alpha plane, lazy metadata, ownership, idempotence and allocation failure");
}
