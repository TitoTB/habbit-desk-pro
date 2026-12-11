#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
namespace esphome::habbit_artwork {
class ArtworkGeneration {
 public:
  uint32_t advance(){return generation_.fetch_add(1,std::memory_order_acq_rel)+1;}
  bool current(uint32_t value)const{return generation_.load(std::memory_order_acquire)==value;}
 private:std::atomic<uint32_t> generation_{0};
};
enum class EncodedFormat { INVALID,PNG,JPEG,BMP,QOI };
struct ImageHeader { EncodedFormat format{EncodedFormat::INVALID};uint32_t width{0},height{0}; };
inline bool valid_url(const std::string &url){
  return !url.empty() && url.size()<=2048 && (url.rfind("http://",0)==0 || url.rfind("https://",0)==0) &&
    url.find_first_of(" \r\n\t\\")==std::string::npos && url.find('\0')==std::string::npos;
}
inline bool reasonable_dimensions(uint32_t w,uint32_t h){return w && h && w<=8192 && h<=8192 && uint64_t(w)*h<=16U*1024U*1024U;}
inline ImageHeader image_header(const uint8_t *data,size_t size){
  const auto be32=[&](size_t p){return (uint32_t(data[p])<<24)|(uint32_t(data[p+1])<<16)|(uint32_t(data[p+2])<<8)|data[p+3];};
  const auto le32=[&](size_t p){return uint32_t(data[p])|(uint32_t(data[p+1])<<8)|(uint32_t(data[p+2])<<16)|(uint32_t(data[p+3])<<24);};
  ImageHeader result;
  if(size>=24 && data[0]==137 && data[1]=='P' && data[2]=='N' && data[3]=='G' &&
      data[4]==13 && data[5]==10 && data[6]==26 && data[7]==10 &&
      data[12]=='I' && data[13]=='H' && data[14]=='D' && data[15]=='R')result={EncodedFormat::PNG,be32(16),be32(20)};
  else if(size>=14 && data[0]=='q' && data[1]=='o' && data[2]=='i' && data[3]=='f')result={EncodedFormat::QOI,be32(4),be32(8)};
  else if(size>=26 && data[0]=='B' && data[1]=='M'){
    const auto dib=le32(14);
    if(dib==12)result={EncodedFormat::BMP,uint32_t(data[18])|(uint32_t(data[19])<<8),uint32_t(data[20])|(uint32_t(data[21])<<8)};
    else if(dib>=40){
      const auto w=static_cast<int32_t>(le32(18));const int64_t h=static_cast<int32_t>(le32(22));
      if(w>0)result={EncodedFormat::BMP,uint32_t(w),uint32_t(h<0?-h:h)};
    }
  }else if(size>=4 && data[0]==0xff && data[1]==0xd8){
    size_t p=2;
    while(p<size){
      if(data[p++]!=0xff)break;
      while(p<size && data[p]==0xff)++p;
      if(p>=size)break;const unsigned marker=data[p++];
      if(marker==0xda || marker==0xd9)break;
      if(marker==0x01 || (marker>=0xd0 && marker<=0xd8))continue;
      if(size-p<2)break;const size_t length=(unsigned(data[p])<<8)|data[p+1];
      if(length<2 || length>size-p)break;
      if(marker>=0xc0 && marker<=0xcf && marker!=0xc4 && marker!=0xc8 && marker!=0xcc){
        if(length>=8)result={EncodedFormat::JPEG,(uint32_t(data[p+5])<<8)|data[p+6],(uint32_t(data[p+3])<<8)|data[p+4]};
        break;
      }
      p+=length;
    }
  }
  if(!reasonable_dimensions(result.width,result.height))return {};
  return result;
}
}  // namespace esphome::habbit_artwork
