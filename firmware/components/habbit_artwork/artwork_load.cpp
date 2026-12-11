#include "habbit_artwork.h"
#include "esphome/components/runtime_image/png_decoder.h"
#include "esphome/components/runtime_image/jpeg_decoder.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include <algorithm>
#include <cstring>
#include <new>
#if CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
#include "esp_crt_bundle.h"
#endif

namespace esphome::habbit_artwork {
namespace {
constexpr size_t MAX_ENCODED_BYTES=2U*1024U*1024U;
constexpr uint32_t MAX_JOB_MS=15000;
struct HeapFree {void operator()(uint8_t *p)const{heap_caps_free(p);}};
struct HttpScope {
  esp_http_client_handle_t client{nullptr};
  ~HttpScope(){if(client){esp_http_client_close(client);esp_http_client_cleanup(client);}}
};

// The SDK PNG callback calls App.feed_wdt(), which services main-loop state.
// Replace only that callback in this private worker-owned decoder. Drawing,
// resizing and color conversion still use the same RuntimeImage implementation.
class WorkerPngDecoder final:public runtime_image::PngDecoder {
 public:
  WorkerPngDecoder(runtime_image::RuntimeImage *image,const ArtworkGeneration &generation,uint32_t id,bool &finished)
    :PngDecoder(image),generation_(generation),id_(id),finished_(finished){}
  int prepare(size_t expected)override{
    const int result=PngDecoder::prepare(expected);finished_=false;
    if(result>=0){pngle_set_draw_callback(pngle_,draw_);pngle_set_done_callback(pngle_,done_);}
    return result;
  }
 private:
  static void draw_(pngle_t *pngle,uint32_t x,uint32_t y,uint32_t w,uint32_t h,const uint8_t rgba[4]){
    auto *self=static_cast<WorkerPngDecoder *>(pngle_get_user_data(pngle));
    if(!self->generation_.current(self->id_))return;
    self->draw(x,y,w,h,Color(rgba[0],rgba[1],rgba[2],rgba[3]));
    const uint32_t pixels=w*h;self->increment_pixels_decoded(pixels);
    if(self->get_pixels_decoded()%4096<pixels)vTaskDelay(1);
  }
  static void done_(pngle_t *pngle){static_cast<WorkerPngDecoder *>(pngle_get_user_data(pngle))->finished_=true;}
  const ArtworkGeneration &generation_;const uint32_t id_;bool &finished_;
};
class WorkerJpegDecoder final:public runtime_image::JpegDecoder {
 public:
  WorkerJpegDecoder(runtime_image::RuntimeImage *image,const ArtworkGeneration &generation,uint32_t id,uint32_t started)
    :JpegDecoder(image),generation_(generation),id_(id),started_(started){}
  int decode(uint8_t *buffer,size_t size)override{
    if(expected_size_ && size<expected_size_)return 0;
    if(!jpeg_.openRAM(buffer,size,draw_))return runtime_image::DECODE_ERROR_INVALID_TYPE;
    const auto type=jpeg_.getJPEGType();
    if(type==JPEG_MODE_INVALID || type==JPEG_MODE_PROGRESSIVE){jpeg_.close();return runtime_image::DECODE_ERROR_UNSUPPORTED_FORMAT;}
    jpeg_.setUserPointer(this);jpeg_.setPixelType(RGB8888);
    if(!set_size(jpeg_.getWidth(),jpeg_.getHeight())){jpeg_.close();return runtime_image::DECODE_ERROR_OUT_OF_MEMORY;}
    const bool success=jpeg_.decode(0,0,0);jpeg_.close();
    if(!success)return runtime_image::DECODE_ERROR_INTERNAL_DECODER_ERROR;
    decoded_bytes_=size;return size;
  }
 private:
  static int draw_(JPEGDRAW *block){
    auto *self=static_cast<WorkerJpegDecoder *>(block->pUser);
    if(!self->generation_.current(self->id_) || uint32_t(millis()-self->started_)>MAX_JOB_MS)return 0;
    size_t position=0;
    for(int y=0;y<block->iHeight;++y)for(int x=0;x<block->iWidth;++x){
      const auto rg=decode_value(block->pPixels[position++]),ba=decode_value(block->pPixels[position++]);
      self->draw(block->x+x,block->y+y,1,1,Color(rg[1],rg[0],ba[1],ba[0]));
    }
    self->pixels_+=uint32_t(block->iWidth)*block->iHeight;
    if(self->pixels_>=4096){self->pixels_=0;vTaskDelay(1);}
    return 1;
  }
  const ArtworkGeneration &generation_;const uint32_t id_,started_;uint32_t pixels_{0};
};
runtime_image::ImageFormat format_for(EncodedFormat format){
  switch(format){
    case EncodedFormat::PNG:return runtime_image::PNG;
    case EncodedFormat::JPEG:return runtime_image::JPEG;
    case EncodedFormat::BMP:return runtime_image::BMP;
    case EncodedFormat::QOI:return runtime_image::QOI;
    default:return runtime_image::AUTO;
  }
}
}

DecodedArtwork::DecodedArtwork(int size):RuntimeImage(runtime_image::AUTO,image::IMAGE_TYPE_RGB,image::TRANSPARENCY_OPAQUE,nullptr,false,size,size){}
bool DecodedArtwork::begin(size_t length,runtime_image::ImageFormat format,const ArtworkGeneration &generation,uint32_t id,uint32_t started){
  png_done_=format!=runtime_image::PNG;
  if(format==runtime_image::PNG)decoder_.reset(new(std::nothrow) WorkerPngDecoder(this,generation,id,png_done_));
  else if(format==runtime_image::JPEG)decoder_.reset(new(std::nothrow) WorkerJpegDecoder(this,generation,id,started));
  if((format==runtime_image::PNG || format==runtime_image::JPEG) && !decoder_)return false;
  return begin_decode(length,format);
}
bool DecodedArtwork::complete(){return png_done_ && end_decode() && get_width()>0 && get_height()>0 && get_data_start();}

std::unique_ptr<HabbitArtwork::Result> HabbitArtwork::load_(const Request &request){
  std::unique_ptr<Result> result(new(std::nothrow) Result);
  if(!result)return {};
  result->generation=request.generation;
  const uint32_t started=millis();
  const auto expired=[&](){return cancelled_(request.generation) || uint32_t(millis()-started)>MAX_JOB_MS;};
  const auto failure=[&](const char *error){result->error=error;return std::move(result);};
  std::unique_ptr<uint8_t,HeapFree> encoded(static_cast<uint8_t *>(heap_caps_malloc(MAX_ENCODED_BYTES,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)));
  if(!encoded)return failure("download buffer allocation");
  esp_http_client_config_t config{};
  config.url=request.url.c_str();config.timeout_ms=timeout_ms_;
  config.buffer_size=2048;config.buffer_size_tx=1024;config.disable_auto_redirect=true;
#if CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
  config.crt_bundle_attach=esp_crt_bundle_attach;
#endif
  HttpScope http{esp_http_client_init(&config)};
  if(!http.client)return failure("HTTP initialization");
  esp_http_client_set_header(http.client,"Accept","image/*");
  int64_t content_length=-1;bool opened=false;
  for(unsigned redirects=0;redirects<=3;++redirects){
    if(expired())return failure("cancelled or deadline");
    if(esp_http_client_open(http.client,0)!=ESP_OK)return failure("HTTP connection");
    content_length=esp_http_client_fetch_headers(http.client);
    if(content_length<0)return failure("HTTP headers");
    const int status=esp_http_client_get_status_code(http.client);
    if(status==200){opened=true;break;}
    if(status!=301 && status!=302 && status!=303 && status!=307 && status!=308)return failure("HTTP status");
    if(redirects==3 || esp_http_client_set_redirection(http.client)!=ESP_OK)return failure("HTTP redirects");
    esp_http_client_close(http.client);
  }
  result->open_ms=millis()-started;
  if(!opened || content_length>int64_t(MAX_ENCODED_BYTES))return failure("image too large");
  const uint32_t download_at=millis();size_t used=0;
  while(true){
    if(expired())return failure("cancelled or deadline");
    uint8_t extra=0;const size_t available=MAX_ENCODED_BYTES-used;
    const uint32_t read_at=millis();
    const int count=esp_http_client_read(http.client,reinterpret_cast<char *>(available?encoded.get()+used:&extra),available?std::min<size_t>(4096,available):1);
    result->max_read_ms=std::max(result->max_read_ms,uint32_t(millis()-read_at));
    if(count<0)return failure("HTTP read");
    if(count==0){if(!esp_http_client_is_complete_data_received(http.client))return failure("incomplete download");break;}
    if(!available)return failure("image too large");
    used+=count;
    if(content_length>0 && used>=size_t(content_length))break;
    vTaskDelay(1);
  }
  result->bytes=used;result->download_ms=millis()-download_at;
  esp_http_client_close(http.client);esp_http_client_cleanup(http.client);http.client=nullptr;
  if(!used || expired())return failure("empty image or deadline");
  const auto header=image_header(encoded.get(),used);
  if(header.format==EncodedFormat::INVALID)return failure("unsupported header or dimensions");
  std::unique_ptr<DecodedArtwork> image(new(std::nothrow) DecodedArtwork(size_));
  const auto format=format_for(header.format);const uint32_t decode_at=millis();
  if(!image || !image->begin(used,format,generation_,request.generation,started))return failure("decoder initialization");
  size_t cursor=0,offered=format==runtime_image::JPEG?used:std::min<size_t>(1024,used);
  while(cursor<used){
    if(expired())return failure("cancelled or deadline");
    const uint32_t feed_at=millis();const int consumed=image->feed_data(encoded.get()+cursor,offered);
    result->max_feed_ms=std::max(result->max_feed_ms,uint32_t(millis()-feed_at));
    if(consumed<0 || size_t(consumed)>offered)return failure("image decode");
    if(consumed){cursor+=consumed;offered=std::min<size_t>(1024,used-cursor);}
    else {if(offered==used-cursor)return failure("incomplete encoded image");offered=std::min(used-cursor,offered+1024);}
    vTaskDelay(1);
  }
  if(expired() || !image->complete())return failure("incomplete image or deadline");
  result->decode_ms=millis()-decode_at;result->image=std::move(image);
  return result;
}
}  // namespace esphome::habbit_artwork
