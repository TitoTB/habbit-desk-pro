#include "habbit_runtime.h"
#include "esphome/core/log.h"
#include "esp_heap_caps.h"
#include <algorithm>

namespace esphome::habbit_runtime {

void HabbitRuntime::record_touch(bool pressed) {
  touch_active_=pressed;
  touch_seen_=true;
  touch_activity_at_=millis();
  if(pressed){
    ++performance_raw_presses_;performance_raw_press_at_=millis();performance_press_pending_=true;
  }else{
    ++performance_raw_releases_;performance_raw_release_at_=millis();performance_release_pending_=true;
  }
}

void HabbitRuntime::performance_tick_() {
  const uint32_t now=millis();
  if(performance_loop_at_)performance_gap_max_=std::max(performance_gap_max_,now-performance_loop_at_);
  performance_loop_at_=now;++performance_loops_;
  if(!performance_sample_at_)performance_sample_at_=now;
  if(!performance_display_ && lv_display_get_default()){
    performance_display_=lv_display_get_default();
    lv_display_add_event_cb(performance_display_,[](lv_event_t *event){
      auto *self=static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
      if(lv_event_get_code(event)==LV_EVENT_RENDER_START){self->performance_render_at_=micros();++self->performance_frame_serial_;}
      else if(lv_event_get_code(event)==LV_EVENT_RENDER_READY){
        const uint32_t elapsed=micros()-self->performance_render_at_;
        ++self->performance_renders_;self->performance_render_total_+=elapsed;
        self->performance_render_max_=std::max(self->performance_render_max_,elapsed);
        if(elapsed>100000)++self->performance_over_100ms_;
        if(elapsed>250000)++self->performance_over_250ms_;
      }else if(lv_event_get_code(event)==LV_EVENT_FLUSH_START){
        self->performance_flush_at_=micros();
        const auto *area=static_cast<const lv_area_t *>(lv_event_get_param(event));
        if(area)self->performance_flush_pixels_+=size_t(lv_area_get_width(area))*lv_area_get_height(area);
      }else if(lv_event_get_code(event)==LV_EVENT_FLUSH_FINISH){
        const uint32_t elapsed=micros()-self->performance_flush_at_;
        ++self->performance_flushes_;self->performance_flush_total_+=elapsed;
        self->performance_flush_max_=std::max(self->performance_flush_max_,elapsed);
      }
    },LV_EVENT_ALL,this);
  }
  install_render_diagnostics_();
  if(!performance_input_ && performance_display_){
    for(auto *input=lv_indev_get_next(nullptr);input;input=lv_indev_get_next(input)){
      if(lv_indev_get_type(input)!=LV_INDEV_TYPE_POINTER || lv_indev_get_display(input)!=performance_display_)continue;
      performance_input_=input;
      lv_indev_add_event_cb(input,[](lv_event_t *event){
        auto *self=static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
        if(lv_event_get_code(event)==LV_EVENT_PRESSED){
          ++self->performance_presses_;
          if(self->render_diagnostics_)++self->performance_target_hits_[self->performance_target_(lv_indev_get_active_obj())];
          if(self->performance_press_pending_){
            self->performance_input_max_=std::max(self->performance_input_max_,millis()-self->performance_raw_press_at_);
            self->performance_press_pending_=false;
          }
        }else if(lv_event_get_code(event)==LV_EVENT_RELEASED){
          ++self->performance_releases_;
          if(self->performance_release_pending_){
            self->performance_input_max_=std::max(self->performance_input_max_,millis()-self->performance_raw_release_at_);
            self->performance_release_pending_=false;
          }
        }
      },LV_EVENT_ALL,this);
      break;
    }
  }
  if(now-performance_sample_at_<30000)return;
  ESP_LOGI("habbit.performance","UI: loops=%u gap_max=%ums frames=%u refresh_mean=%uus refresh_max=%uus",
    static_cast<unsigned>(performance_loops_),static_cast<unsigned>(performance_gap_max_),static_cast<unsigned>(performance_renders_),
    static_cast<unsigned>(performance_renders_?performance_render_total_/performance_renders_:0),static_cast<unsigned>(performance_render_max_));
  ESP_LOGI("habbit.performance","Input: raw=%u/%u lvgl=%u/%u dispatch_max=%ums states=%u duplicates=%u",
    static_cast<unsigned>(performance_raw_presses_),static_cast<unsigned>(performance_raw_releases_),
    static_cast<unsigned>(performance_presses_),static_cast<unsigned>(performance_releases_),static_cast<unsigned>(performance_input_max_),
    static_cast<unsigned>(performance_state_changes_),static_cast<unsigned>(performance_state_duplicates_));
  ESP_LOGI("habbit.performance","Display: flushes=%u flush_mean=%uus flush_max=%uus pixels=%llu render_over_100ms=%u render_over_250ms=%u",
    static_cast<unsigned>(performance_flushes_),static_cast<unsigned>(performance_flushes_?performance_flush_total_/performance_flushes_:0),
    static_cast<unsigned>(performance_flush_max_),static_cast<unsigned long long>(performance_flush_pixels_),
    static_cast<unsigned>(performance_over_100ms_),static_cast<unsigned>(performance_over_250ms_));
  const uint32_t internal=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT,external=MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT;
  ESP_LOGI("habbit.performance","Memory: internal_free=%u internal_min=%u internal_largest=%u psram_free=%u psram_largest=%u",
    static_cast<unsigned>(heap_caps_get_free_size(internal)),static_cast<unsigned>(heap_caps_get_minimum_free_size(internal)),
    static_cast<unsigned>(heap_caps_get_largest_free_block(internal)),static_cast<unsigned>(heap_caps_get_free_size(external)),
    static_cast<unsigned>(heap_caps_get_largest_free_block(external)));
  performance_sample_at_=now;performance_loops_=performance_gap_max_=performance_renders_=performance_render_max_=0;
  performance_render_total_=0;performance_raw_presses_=performance_raw_releases_=performance_presses_=performance_releases_=0;
  performance_flush_total_=performance_flush_pixels_=0;
  performance_flush_at_=performance_flushes_=performance_flush_max_=performance_over_100ms_=performance_over_250ms_=0;
  performance_input_max_=performance_state_changes_=performance_state_duplicates_=0;
  report_render_diagnostics_();
}
}  // namespace esphome::habbit_runtime
