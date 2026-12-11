#include "artwork_policy.h"
#include <vector>
#include <cassert>
#include <cstdio>
using namespace esphome::habbit_artwork;
int main(){
  ArtworkGeneration gate;auto a=gate.advance();assert(gate.current(a));auto b=gate.advance();assert(!gate.current(a) && gate.current(b));
  assert(valid_url("http://192.0.2.1/image?token=abc"));assert(valid_url("https://example.test/a.png"));
  assert(!valid_url("file:///a"));assert(!valid_url("http://test/\nHost:x"));assert(!valid_url(std::string("http://test/\0bad",16)));
  std::vector<uint8_t> png={137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,1,128,0,0,1,128};
  auto header=image_header(png.data(),png.size());assert(header.format==EncodedFormat::PNG && header.width==384 && header.height==384);
  png[16]=255;assert(image_header(png.data(),png.size()).format==EncodedFormat::INVALID);
  std::vector<uint8_t> jpeg={255,216,255,224,0,4,0,0,255,192,0,8,8,1,44,2,88,3,255,217};
  header=image_header(jpeg.data(),jpeg.size());assert(header.format==EncodedFormat::JPEG && header.width==600 && header.height==300);
  jpeg[10]=255;assert(image_header(jpeg.data(),jpeg.size()).format==EncodedFormat::INVALID);
  for(size_t n=0;n<16;++n)assert(image_header(jpeg.data(),n).format==EncodedFormat::INVALID);
  const std::vector<uint8_t>qoi={'q','o','i','f',0,0,0,2,0,0,0,3,3,0};
  header=image_header(qoi.data(),qoi.size());assert(header.format==EncodedFormat::QOI && header.width==2 && header.height==3);
  std::vector<uint8_t>bmp(26);bmp[0]='B';bmp[1]='M';bmp[14]=40;bmp[18]=2;
  bmp[22]=253;bmp[23]=bmp[24]=bmp[25]=255; // top-down DIB, height -3
  header=image_header(bmp.data(),bmp.size());assert(header.format==EncodedFormat::BMP && header.width==2 && header.height==3);
  for(size_t n=0;n<24;++n)assert(image_header(png.data(),n).format==EncodedFormat::INVALID);
  assert(!reasonable_dimensions(0,100) && !reasonable_dimensions(8192,8192) && reasonable_dimensions(4096,4096));
  puts("PASS artwork format sniffing, bounded dimensions, malformed headers, URL validation and stale generations");
}
