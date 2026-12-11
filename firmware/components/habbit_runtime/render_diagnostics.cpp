#include "habbit_runtime.h"
#include "esphome/core/log.h"
#include <cstring>

// This observer is deliberately restricted to the pinned synchronous LVGL
// renderer. Draw events only time descriptor creation, not rasterization.
// Never modify the SDK: wrap its original dispatcher, once, without reordering
// tasks or changing any descriptor, object, timer or input event.
#if LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR == 5 && LV_USE_OS == LV_OS_NONE && LV_USE_DRAW_SW
#define HABBIT_SYNC_DRAW_PROBE 1
#include "src/core/lv_global.h"
#include "src/draw/lv_draw_private.h"
#include "src/draw/sw/lv_draw_sw_private.h"
#else
#define HABBIT_SYNC_DRAW_PROBE 0
#endif

namespace esphome::habbit_runtime {
HabbitRuntime *HabbitRuntime::performance_draw_owner_=nullptr;
namespace {
constexpr const char *ZONE_NAMES[]={"background","header","clock","mascot","badges","calendar","media_bg","media_cover","media",
  "goal","level","progress","favorites","weather_page","history_page","calendar_page","media_page","devices_page","device_detail",
  "settings_page","assist","idle","other"};
constexpr const char *KIND_NAMES[]={"fill_border","image","text","shadow","layer","mask","line_arc","other"};
unsigned draw_kind(lv_draw_task_type_t type){
  switch(type){
    case LV_DRAW_TASK_TYPE_FILL:case LV_DRAW_TASK_TYPE_BORDER:return 0;
    case LV_DRAW_TASK_TYPE_IMAGE:return 1;
    case LV_DRAW_TASK_TYPE_LABEL:case LV_DRAW_TASK_TYPE_LETTER:return 2;
    case LV_DRAW_TASK_TYPE_BOX_SHADOW:return 3;
    case LV_DRAW_TASK_TYPE_LAYER:return 4;
    case LV_DRAW_TASK_TYPE_MASK_RECTANGLE:case LV_DRAW_TASK_TYPE_MASK_BITMAP:return 5;
    case LV_DRAW_TASK_TYPE_LINE:case LV_DRAW_TASK_TYPE_ARC:return 6;
    default:return 7;
  }
}
}

void HabbitRuntime::install_render_diagnostics_(){
  if(!render_diagnostics_ || performance_draw_attempted_)return;
#if HABBIT_SYNC_DRAW_PROBE
  auto *unit=LV_GLOBAL_DEFAULT()->draw_info.unit_head;
  if(!unit)return;
  performance_draw_attempted_=true;
  if(lv_draw_get_unit_count()!=1 || !unit->name || std::strcmp(unit->name,"SW") ||
      !unit->dispatch_cb || performance_draw_owner_){
    ESP_LOGW("habbit.profile","Draw probe disabled: requires one unwrapped synchronous SW unit");return;
  }
  performance_original_dispatch_=unit->dispatch_cb;
  performance_draw_owner_=this;
  unit->dispatch_cb=performance_dispatch_;
  ESP_LOGI("habbit.profile","Draw probe enabled: LVGL 9.5 synchronous SW; no rendering changes");
#else
  performance_draw_attempted_=true;
  ESP_LOGW("habbit.profile","Draw probe unavailable for this LVGL configuration; touch diagnostics remain active");
#endif
}

int32_t HabbitRuntime::performance_dispatch_(lv_draw_unit_t *unit,lv_layer_t *layer){
#if HABBIT_SYNC_DRAW_PROBE
  auto *self=performance_draw_owner_;
  if(!self->render_diagnostics_)return self->performance_original_dispatch_(unit,layer);
  // LVGL owns the unit and calls only after the wrapper is fully installed.
  auto *sw=reinterpret_cast<lv_draw_sw_unit_t *>(unit);
  if(sw->task_act)return self->performance_original_dispatch_(unit,layer);
  const uint32_t probe_at=micros();
  auto *task=lv_draw_get_available_task(layer,nullptr,1);
  if(!task)return self->performance_original_dispatch_(unit,layer);
  const auto *base=static_cast<const lv_draw_dsc_base_t *>(lv_draw_task_get_draw_dsc(task));
  const auto zone=self->performance_zone_(base?base->obj:nullptr);
  const auto kind=draw_kind(lv_draw_task_get_type(task));
  const auto &area=task->_real_area;const auto &clip=task->clip_area;
  const int width=std::max<int32_t>(0,std::min(area.x2,clip.x2)-std::max(area.x1,clip.x1)+1);
  const int height=std::max<int32_t>(0,std::min(area.y2,clip.y2)-std::max(area.y1,clip.y1)+1);
  const uint32_t started=micros();
  const int32_t result=self->performance_original_dispatch_(unit,layer);
  const uint32_t elapsed=micros()-started;
  if(result==1)self->performance_zones_[static_cast<size_t>(zone)].add(elapsed,self->performance_frame_serial_,uint32_t(width)*height,kind);
  self->performance_probe_overhead_us_+=uint32_t(micros()-probe_at)-elapsed;
  return result;
#else
  return 0; // Never installed in unsupported builds.
#endif
}

HabbitRuntime::RenderZone HabbitRuntime::performance_zone_(lv_obj_t *object) const {
  if(object==root_ && object)return RenderZone::BACKGROUND;
  const auto *header=header_date_?lv_obj_get_parent(header_date_):nullptr;
  for(auto *item=object;item;item=lv_obj_get_parent(item)){
    if(item==clock_art_)return RenderZone::MASCOT;
    if(item==badge_viewport_)return RenderZone::BADGES;
    if(item==media_backdrop_)return RenderZone::MEDIA_BG;
    if(item==media_cover_)return RenderZone::MEDIA_COVER;
    if(item==header)return RenderZone::HEADER;
    if(item==clock_area_)return RenderZone::CLOCK;
    if(item==calendar_card_)return RenderZone::CALENDAR;
    if(item==media_card_)return RenderZone::MEDIA;
    if(item==goal_card_)return RenderZone::GOAL;
    if(item==reserve_card_)return RenderZone::LEVEL;
    for(const auto &progress:progress_widgets_)if(item==progress.card)return RenderZone::PROGRESS;
    for(auto *button:custom_favorite_buttons_)if(item==button)return RenderZone::FAVORITES;
    for(auto *button:favorite_buttons_)if(item==button)return RenderZone::FAVORITES;
    if(item==weather_page_)return RenderZone::WEATHER_PAGE;
    if(item==history_page_)return RenderZone::HISTORY_PAGE;
    if(item==calendar_page_)return RenderZone::CALENDAR_PAGE;
    if(item==media_page_)return RenderZone::MEDIA_PAGE;
    if(item==devices_page_)return RenderZone::DEVICES_PAGE;
    if(item==device_detail_)return RenderZone::DEVICE_DETAIL;
    if(item==settings_page_)return RenderZone::SETTINGS_PAGE;
    if(item==assist_overlay_)return RenderZone::ASSIST;
    if(item==idle_overlay_)return RenderZone::IDLE;
  }
  return RenderZone::OTHER;
}

unsigned HabbitRuntime::performance_target_(lv_obj_t *object) const {
  for(auto *item=object;item;item=lv_obj_get_parent(item)){
    if(item==header_weather_button_)return 0;
    for(const auto &badge:clock_config_.badge)if(item==badge.container)return 1;
  }
  return 2;
}

void HabbitRuntime::observe_interaction_(lv_obj_t *object){
  if(render_diagnostics_)lv_obj_add_event_cb(object,performance_target_event_,LV_EVENT_ALL,this);
}

void HabbitRuntime::performance_target_event_(lv_event_t *event){
  auto *self=static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
  if(lv_event_get_target(event)!=lv_event_get_current_target(event))return;
  const auto target=self->performance_target_(static_cast<lv_obj_t *>(lv_event_get_current_target(event)));
  if(target>=self->performance_targets_.size())return;
  DiagnosticTouch code;
  switch(lv_event_get_code(event)){
    case LV_EVENT_PRESSED:code=DiagnosticTouch::PRESS;break;
    case LV_EVENT_RELEASED:code=DiagnosticTouch::RELEASE;break;
    case LV_EVENT_CLICKED:code=DiagnosticTouch::CLICK;break;
    case LV_EVENT_PRESS_LOST:code=DiagnosticTouch::LOST;break;
    case LV_EVENT_LONG_PRESSED:code=DiagnosticTouch::LONG;break;
    case LV_EVENT_SCROLL_BEGIN:code=DiagnosticTouch::SCROLL;break;
    default:return;
  }
  self->performance_targets_[target].observe(code,millis());
}

void HabbitRuntime::report_render_diagnostics_(){
  if(!render_diagnostics_)return;
  static_assert(sizeof(ZONE_NAMES)/sizeof(*ZONE_NAMES)==static_cast<size_t>(RenderZone::COUNT));
  for(size_t zone=0;zone<performance_zones_.size();++zone){
    auto &stats=performance_zones_[zone];if(!stats.tasks)continue;
    const auto kind=std::max_element(stats.kinds.begin(),stats.kinds.end())-stats.kinds.begin();
    ESP_LOGI("habbit.profile","Zone: name=%s frames=%u tasks=%u total_us=%llu max_us=%u pixels=%llu top=%s top_us=%llu",
      ZONE_NAMES[zone],unsigned(stats.frames),unsigned(stats.tasks),static_cast<unsigned long long>(stats.total_us),unsigned(stats.max_us),
      static_cast<unsigned long long>(stats.pixels),KIND_NAMES[kind],static_cast<unsigned long long>(stats.kinds[kind]));
    stats={};
  }
  for(size_t i=0;i<performance_targets_.size();++i){
    auto &stats=performance_targets_[i];
    ESP_LOGI("habbit.profile","Target: name=%s pressed=%u released=%u clicked=%u lost=%u long=%u scroll=%u hold_max_ms=%u held=%u",
      i==0?"climate":"badge",unsigned(stats.presses),unsigned(stats.releases),unsigned(stats.clicks),unsigned(stats.lost),
      unsigned(stats.long_presses),unsigned(stats.scrolls),unsigned(stats.max_hold_ms),unsigned(stats.active));
    stats.clear_window();
  }
  ESP_LOGI("habbit.profile","Hit: climate=%u badge=%u other=%u probe_us=%llu",unsigned(performance_target_hits_[0]),
    unsigned(performance_target_hits_[1]),unsigned(performance_target_hits_[2]),static_cast<unsigned long long>(performance_probe_overhead_us_));
  performance_target_hits_.fill(0);performance_probe_overhead_us_=0;
}
}  // namespace esphome::habbit_runtime
