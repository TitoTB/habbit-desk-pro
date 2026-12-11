#pragma once
#include "esphome/core/component.h"
#include "esphome/core/automation.h"
#include "esphome/components/runtime_image/runtime_image.h"
#include "artwork_policy.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include <memory>
#include <string>

namespace esphome::habbit_artwork {
class DecodedArtwork final:public runtime_image::RuntimeImage {
 public:
  explicit DecodedArtwork(int size);
  bool begin(size_t length,runtime_image::ImageFormat format,const ArtworkGeneration &generation,uint32_t id,uint32_t started);
  bool complete();
 private:bool png_done_{true};
};
class HabbitArtwork : public Component,public image::Image {
 public:
  explicit HabbitArtwork(int size=384):image::Image(nullptr,0,0,image::IMAGE_TYPE_RGB,image::TRANSPARENCY_OPAQUE),size_(size){}
  void setup()override;
  void loop()override;
  void on_shutdown()override;
  void set_timeout_ms(uint32_t value){timeout_ms_=value;}
  void set_url(const std::string &url){url_=url;}
  void update();
  void release();
  Trigger<> *get_finished_trigger(){return &finished_trigger_;}
  Trigger<> *get_error_trigger(){return &error_trigger_;}
 protected:
  struct Request {uint32_t generation;std::string url;};
  struct Result {
    uint32_t generation{0};
    std::unique_ptr<DecodedArtwork> image;
    const char *error{nullptr};
    uint32_t open_ms{0},download_ms{0},decode_ms{0},max_read_ms{0},max_feed_ms{0};
    size_t bytes{0};
  };
  virtual std::unique_ptr<Result> load_(const Request &request);
  bool cancelled_(uint32_t generation)const{return stopping_.load(std::memory_order_acquire) || !generation_.current(generation);}
  static void task_entry_(void *argument);
  void worker_loop_();
  void clear_requests_();
  void clear_results_();
  ArtworkGeneration generation_;
  std::atomic<bool> stopping_{false};
  QueueHandle_t requests_{nullptr},results_{nullptr};
  TaskHandle_t worker_{nullptr};
  const int size_;
  uint32_t timeout_ms_{3000};
  std::string url_;
  std::unique_ptr<DecodedArtwork> active_;
  Trigger<> finished_trigger_,error_trigger_;
};
}  // namespace esphome::habbit_artwork
