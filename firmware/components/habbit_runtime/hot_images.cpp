#include "habbit_runtime.h"
#include "esphome/core/log.h"
#include "esp_memory_utils.h"
#include <new>

namespace esphome::habbit_runtime {
image::Image *HabbitRuntime::cache_hot_image_(image::Image *source,const char *name){
  if(!source || !source->get_data_start())return source;
  if(esp_ptr_external_ram(source->get_data_start())){
    ESP_LOGD("habbit.image","Hot image %s already in PSRAM",name);return source;
  }
  for(const auto &entry:hot_images_)if(entry.source==source)return entry.cached.get();
  std::unique_ptr<PsramImage> cached(new(std::nothrow) PsramImage(*source));
  if(!cached || !cached->cache()){
    ESP_LOGW("habbit.image","Hot image %s: PSRAM cache unavailable; keeping original pixels",name);return source;
  }
  ESP_LOGI("habbit.image","Hot image %s copied to PSRAM: %u bytes (%dx%d, %u bpp, alpha=%u)",name,
    unsigned(cached->cached_bytes()),source->get_width(),source->get_height(),unsigned(source->get_bpp()),unsigned(source->has_transparency()));
  auto *result=cached.get();hot_images_.push_back({source,std::move(cached)});return result;
}

void HabbitRuntime::prepare_hot_images_(){
  if(hot_images_prepared_)return;
  hot_images_prepared_=true;
  // This runs once, before the first layout is rendered. Pixel copies are never
  // made during input, animations, track changes or later layout reconfiguration.
  const uint32_t started=millis();
  main_background_=cache_hot_image_(main_background_,"background");
  for(auto *&image:clock_images_)image=cache_hot_image_(image,"mascot");
  for (auto &[name, poses] : mascot_images_) {
    // Prepared images have no pixel data if decompression failed.
    poses.erase(std::remove_if(poses.begin(), poses.end(), [](const auto *image) {
      return image->get_data_start() == nullptr;
    }), poses.end());
  }
  size_t total=0;for(const auto &entry:hot_images_)total+=entry.cached->cached_bytes();
  ESP_LOGI("habbit.image","Hot images ready: count=%u bytes=%u setup_ms=%u",unsigned(hot_images_.size()),unsigned(total),unsigned(millis()-started));
}
}  // namespace esphome::habbit_runtime
