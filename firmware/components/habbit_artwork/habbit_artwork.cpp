#include "habbit_artwork.h"
#include "esphome/core/log.h"
#include <new>

namespace esphome::habbit_artwork {
void HabbitArtwork::setup(){
  requests_=xQueueCreate(1,sizeof(Request *));results_=xQueueCreate(1,sizeof(Result *));
  if(!requests_ || !results_){
    if(requests_)vQueueDelete(requests_);if(results_)vQueueDelete(results_);
    requests_=results_=nullptr;mark_failed();ESP_LOGE("habbit.artwork","Cannot allocate worker queues");return;
  }
#if CONFIG_FREERTOS_UNICORE
  const BaseType_t core=tskNO_AFFINITY;
#else
  const BaseType_t core=xPortGetCoreID()==0?1:0;
#endif
  if(xTaskCreatePinnedToCore(task_entry_,"habbit_artwork",8192,this,1,&worker_,core)!=pdPASS){
    vQueueDelete(requests_);vQueueDelete(results_);requests_=results_=nullptr;
    mark_failed();ESP_LOGE("habbit.artwork","Cannot create image worker");return;
  }
  ESP_LOGI("habbit.artwork","Background loader ready: size=%d worker_core=%d",size_,int(core));
}
void HabbitArtwork::clear_requests_(){
  Request *request=nullptr;if(requests_)while(xQueueReceive(requests_,&request,0)==pdTRUE)delete request;
}
void HabbitArtwork::clear_results_(){
  Result *result=nullptr;if(results_)while(xQueueReceive(results_,&result,0)==pdTRUE)delete result;
}
void HabbitArtwork::update(){
  const auto generation=generation_.advance();
  clear_requests_();
  if(!worker_ || !requests_ || !results_ || stopping_.load() || !valid_url(url_)){
    ESP_LOGW("habbit.artwork","Image request unavailable or invalid");error_trigger_.trigger();return;
  }
  auto *request=new(std::nothrow) Request{generation,url_};
  if(!request || xQueueSend(requests_,&request,0)!=pdTRUE){delete request;error_trigger_.trigger();}
}
void HabbitArtwork::release(){
  generation_.advance();clear_requests_();clear_results_();
  active_.reset();data_start_=nullptr;width_=height_=0;dsc_={};
}
void HabbitArtwork::loop(){
  Result *raw=nullptr;
  if(!results_ || xQueueReceive(results_,&raw,0)!=pdTRUE)return;
  std::unique_ptr<Result> result(raw);
  if(cancelled_(result->generation))return;
  ESP_LOGI("habbit.artwork","Load: bytes=%u open_ms=%u download_ms=%u decode_ms=%u read_max_ms=%u feed_max_ms=%u success=%u",
    unsigned(result->bytes),unsigned(result->open_ms),unsigned(result->download_ms),unsigned(result->decode_ms),
    unsigned(result->max_read_ms),unsigned(result->max_feed_ms),unsigned(result->image!=nullptr));
  if(!result->image){ESP_LOGW("habbit.artwork","Image unavailable: %s",result->error?result->error:"unknown");error_trigger_.trigger();return;}
  active_=std::move(result->image);
  data_start_=active_->get_data_start();width_=active_->get_width();height_=active_->get_height();dsc_={};
  // Only metadata/pointer handoff and automation callbacks happen on the UI loop.
  finished_trigger_.trigger();
}
void HabbitArtwork::worker_loop_(){
  while(!stopping_.load(std::memory_order_acquire)){
    Request *raw=nullptr;if(xQueueReceive(requests_,&raw,portMAX_DELAY)!=pdTRUE)continue;
    std::unique_ptr<Request> request(raw);
    if(!request || cancelled_(request->generation))continue;
    auto result=load_(*request);
    if(!result || cancelled_(request->generation))continue;
    // Both queues transfer sole ownership. Replace a pending result, never an
    // image already adopted by the main loop. Stale generations never publish.
    clear_results_();auto *completed=result.release();
    if(xQueueSend(results_,&completed,0)!=pdTRUE)delete completed;
  }
}
void HabbitArtwork::task_entry_(void *argument){static_cast<HabbitArtwork *>(argument)->worker_loop_();vTaskDelete(nullptr);}
void HabbitArtwork::on_shutdown(){
  stopping_.store(true,std::memory_order_release);generation_.advance();clear_requests_();
  Request *wake=nullptr;if(requests_)xQueueSend(requests_,&wake,0);
}
}  // namespace esphome::habbit_artwork
