#include "habbit_runtime.h"
#include "page_ui.h"
#include "esphome/components/habbit_voice/voice_config.h"
#include "mdi_icons.h"
#include "esphome/core/log.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace esphome::habbit_runtime {
using namespace page_ui;

void HabbitRuntime::apply_screen_settings_(const ScreenSettingsConfig &settings) {
  if(settings.voice_payload!=screen_settings_.voice_payload)habbit_voice::apply_settings(settings.voice_payload.empty()?"{}":settings.voice_payload);
  wake_idle_screen_();
  if(settings.brightness>=15 && backlight_ && (!screen_settings_initialized_ || settings.brightness!=screen_settings_.brightness)){
    auto call=backlight_->turn_on();call.set_brightness(settings.brightness/100.0f);call.perform();
  }
  if(settings.volume>=0 && (!screen_settings_initialized_ || settings.volume!=screen_settings_.volume))set_local_volume_(settings.volume);
  screen_settings_=settings;screen_settings_initialized_=true;
  bool changed=!local_idle_loaded_;
  const std::array<uint32_t,2> incoming{{settings.screensaver_seconds,settings.screen_off_seconds}};
  for(size_t i=0;i<incoming.size();++i){
    // A changed timer in the HA design takes precedence. Unrelated design edits
    // and restarts retain the timer selected locally on this Tab5.
    if(!local_idle_loaded_ || incoming[i]!=local_idle_settings_.baseline[i]){
      local_idle_settings_.baseline[i]=incoming[i];local_idle_settings_.seconds[i]=incoming[i];
      if(incoming[i])local_idle_settings_.delay[i]=incoming[i];
      changed=true;
    }
  }
  screen_settings_.screensaver_seconds=local_idle_settings_.seconds[0];
  screen_settings_.screen_off_seconds=local_idle_settings_.seconds[1];
  local_idle_loaded_=true;
  if(changed && !save_local_idle_settings_())ESP_LOGW("habbit.settings","Could not save local idle settings");
}

void HabbitRuntime::wake_idle_screen_() {
  if(backlight_ && (idle_screen_==IdleScreen::OFF || !backlight_->remote_values.is_on())){
    float brightness=idle_screen_==IdleScreen::OFF?idle_restore_brightness_:backlight_->remote_values.get_brightness();
    if(!std::isfinite(brightness) || brightness<.15f)brightness=1.0f;
    auto call=backlight_->turn_on();call.set_brightness(brightness);call.set_transition_length(0);call.set_save(false);call.perform();
  }
  idle_screen_=IdleScreen::AWAKE;
  if(idle_overlay_)lv_obj_add_flag(idle_overlay_,LV_OBJ_FLAG_HIDDEN);
  if(auto *display=lv_display_get_default())lv_display_trigger_activity(display);
  dirty_=true;
}

void HabbitRuntime::idle_wake_event_(lv_event_t *event) {
  // Hide only after release: this first touch never reaches a device control
  // underneath the full-screen blocker, even after a long press or a drag.
  auto *self=static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
  // Only a waking touch returns Home. Programmatic wakes (Assist, brightness
  // commands or applying settings) keep their existing navigation behavior.
  if(self->idle_screen_!=IdleScreen::AWAKE){
    self->set_devices_page(false);
    self->show_weather_page_(false);
    self->close_history_page_();
    self->set_calendar_page(false);
    self->set_media_page(false);
    self->set_settings_page(false);
    if(self->favorite_overlay_)lv_obj_add_flag(self->favorite_overlay_,LV_OBJ_FLAG_HIDDEN);
  }
  self->wake_idle_screen_();
}

void HabbitRuntime::refresh_idle_clock_() {
  if(!idle_clock_)return;
  const bool jarvis = preview_theme_ && (preview_theme_->rings || preview_theme_->fade);
  const bool custom_foreground = preview_theme_ && preview_theme_->screensaver_foreground != UINT32_MAX;
  const uint32_t color = custom_foreground ? preview_theme_->screensaver_foreground :
      jarvis ? preview_theme_->style.favorite_foreground : WHITE;
  for (auto *caption : {idle_clock_, idle_media_, idle_event_, idle_media_icon_, idle_event_icon_})
    text_color_if_changed(caption, color);
  text_color_if_changed(idle_period_, (jarvis || custom_foreground) ? color : MUTED);
  auto selected=std::find_if(clock_fonts_.begin(),clock_fonts_.end(),[this](const auto &font){return font.first==clock_config_.font;});
  auto *font=selected!=clock_fonts_.end()?selected->second:clock_fonts_.empty()?assist_answer_font_:clock_fonts_.front().second;
  const bool font_changed=lv_obj_get_style_text_font(idle_clock_,LV_PART_MAIN)!=font->get_lv_font();
  if(font_changed)lv_obj_set_style_text_font(idle_clock_,font->get_lv_font(),0);
  const auto now=header_clock_?header_clock_->now():ESPTime();char text[12]="--:--";const char *period="";
  if(now.is_valid()){
    if(clock_config_.time_format=="12h"){unsigned hour=now.hour%12;if(!hour)hour=12;std::snprintf(text,sizeof(text),"%u:%02u",hour,now.minute);period=now.hour<12?"AM":"PM";}
    else std::snprintf(text,sizeof(text),"%02u:%02u",now.hour,now.minute);
  }
  const bool clock_changed=page_ui::text_if_changed(idle_clock_,text);
  if(clock_changed || font_changed)lv_obj_center(idle_clock_);
  if(page_ui::text_if_changed(idle_period_,period))lv_obj_align(idle_period_,LV_ALIGN_CENTER,0,220);
  const auto watch_text=[&](const std::string &entity,const char *attribute){
    const auto *watch=find_(entity,attribute);
    return watch && watch->fresh && watch->state!="unknown" && watch->state!="unavailable" && watch->state!="None"?watch->state:std::string();
  };
  const bool playing=screen_settings_.screensaver_show_media && connected_ && watch_text(media_config_.entity,"")=="playing";
  std::string media;
  if(playing){
    media=watch_text(media_config_.entity,"media_artist");const auto title=watch_text(media_config_.entity,"media_title");
    if(!media.empty() && !title.empty())media+=" · ";
    media+=title;
    // Keep artwork current even when Home is covered or idle, without
    // refreshing its hidden widget tree. Unchanged URLs are a no-op.
    update_media_artwork_(watch_text(media_config_.entity,"entity_picture"));
  }
  const auto &cached=artwork_cache_[4];
  const bool artwork=playing && cached.pixels && cached.written==1280U*720U;
  auto *wallpaper = preview_theme_ ? preview_theme_->background.get() : main_background_;
  const auto *wallpaper_source = wallpaper ? wallpaper->get_lv_image_dsc() : nullptr;
  if (lv_image_get_src(idle_wallpaper_) != wallpaper_source)
    lv_image_set_src(idle_wallpaper_, wallpaper_source);
  lv_obj_update_flag(idle_wallpaper_, LV_OBJ_FLAG_HIDDEN, artwork || !wallpaper_source);
  if(artwork){
    const auto *source=&cached.descriptor;
    if(lv_image_get_src(idle_artwork_)!=source)lv_image_set_src(idle_artwork_,source);
  }
  lv_obj_update_flag(idle_artwork_,LV_OBJ_FLAG_HIDDEN,!artwork);lv_obj_update_flag(idle_shade_,LV_OBJ_FLAG_HIDDEN,!artwork);
  std::string event;
  if(screen_settings_.screensaver_show_event && now.is_valid() && connected_){
    auto events=calendar_snapshot_();
    if(!events.empty()){
      const auto next=std::min_element(events.begin(),events.end(),[](const auto &a,const auto &b){return a.start<b.start;});
      const bool es = header_.language == "es";
      event = readable_calendar_text_(assist_question_font_, next->title);
      if (event.empty()) event = es ? "Sin título" : "Untitled event";
      const auto start=ESPTime::from_epoch_local(next->start);
      static const char *const days_es[]={"Dom","Lun","Mar","Mié","Jue","Vie","Sáb"};
      static const char *const days_en[]={"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
      static const char *const months_es[]={"Ene","Feb","Mar","Abr","May","Jun","Jul","Ago","Sep","Oct","Nov","Dic"};
      static const char *const months_en[]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
      char detail[64];std::snprintf(detail,sizeof(detail),"%s, %02u %s - %02u:%02uh",(es?days_es:days_en)[start.day_of_week-1],start.day_of_month,(es?months_es:months_en)[start.month-1],start.hour,start.minute);
      event+=" · "+std::string(detail);
    }
  }
  const auto row=[&](lv_obj_t *caption,lv_obj_t *icon,std::string value,int y){
    std::replace(value.begin(),value.end(),'\n',' ');std::replace(value.begin(),value.end(),'\r',' ');
    lv_obj_update_flag(caption,LV_OBJ_FLAG_HIDDEN,value.empty());lv_obj_update_flag(icon,LV_OBJ_FLAG_HIDDEN,value.empty());
    if(value.empty())return;
    if(!page_ui::text_if_changed(caption,value.c_str()))return;
    lv_point_t size{};lv_text_get_size(&size,value.c_str(),assist_question_font_->get_lv_font(),0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
    const int width=std::min<int>(1000,size.x),left=(1280-width-56)/2;
    lv_obj_set_width(caption,width);lv_obj_set_pos(caption,left+56,y);lv_obj_set_pos(icon,left,y);
  };
  row(idle_media_,idle_media_icon_,media,100);row(idle_event_,idle_event_icon_,event,600);
}

void HabbitRuntime::update_idle_screen_() {
  auto *display=lv_display_get_default();if(!root_ || !display)return;
  const bool connection_lost = connection_screen_ == ConnectionScreen::LOST;
  // Reveal the connection warning if a screensaver is currently covering it.
  if (connection_lost && idle_screen_ == IdleScreen::SCREENSAVER) wake_idle_screen_();
  // Voice interactions are activity, including speech playback and its popup.
  if(assist_popup_visible_ || real_assist_state_!=0 || assist_announcing_){
    if(idle_screen_!=IdleScreen::AWAKE)wake_idle_screen_();
    lv_display_trigger_activity(display);return;
  }
  // A brightness command from HA is also an explicit wake request. Keep its
  // newly selected brightness instead of restoring the pre-sleep value.
  if(idle_screen_==IdleScreen::OFF && backlight_ && backlight_->remote_values.is_on()){
    idle_screen_=IdleScreen::AWAKE;if(idle_overlay_)lv_obj_add_flag(idle_overlay_,LV_OBJ_FLAG_HIDDEN);lv_display_trigger_activity(display);dirty_=true;return;
  }
  const uint32_t inactive=lv_display_get_inactive_time(display);
  IdleScreen next=IdleScreen::AWAKE;
  // Keep the touch blocker in sync with the real light as well as our timer.
  // Otherwise an externally/restored-off backlight with an AWAKE runtime has
  // no wake surface and the first touch can hit an invisible device control.
  if(backlight_ && !backlight_->remote_values.is_on())next=IdleScreen::OFF;
  else if(screen_settings_.screen_off_seconds && inactive>=screen_settings_.screen_off_seconds*1000U)next=IdleScreen::OFF;
  else if(!connection_lost && screen_settings_.screensaver_seconds && inactive>=screen_settings_.screensaver_seconds*1000U)next=IdleScreen::SCREENSAVER;
  // Input activity starts on press; wait for the blocker's release callback
  // to wake so releasing a waking touch cannot toggle a light or a switch.
  if(next==IdleScreen::AWAKE && idle_screen_!=IdleScreen::AWAKE)return;
  if(idle_screen_==IdleScreen::OFF)return;
  if(next!=idle_screen_){
    if(!idle_overlay_){
      idle_overlay_=panel(lv_layer_top(),0x000000,LV_OPA_COVER,0);lv_obj_set_size(idle_overlay_,1280,720);lv_obj_set_pos(idle_overlay_,0,0);
      lv_obj_add_flag(idle_overlay_,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(idle_overlay_,LV_OBJ_FLAG_PRESS_LOCK);
      lv_obj_remove_flag(idle_overlay_,LV_OBJ_FLAG_GESTURE_BUBBLE);lv_obj_remove_flag(idle_overlay_,LV_OBJ_FLAG_EVENT_BUBBLE);
      lv_obj_add_event_cb(idle_overlay_,idle_wake_event_,LV_EVENT_RELEASED,this);
      idle_wallpaper_ = lv_image_create(idle_overlay_);
      lv_obj_set_size(idle_wallpaper_, 1280, 720);
      lv_image_set_inner_align(idle_wallpaper_, LV_IMAGE_ALIGN_CENTER);
      lv_obj_set_style_image_opa(idle_wallpaper_, LV_OPA_50, 0);
      lv_obj_remove_flag(idle_wallpaper_, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_add_flag(idle_wallpaper_, LV_OBJ_FLAG_HIDDEN);
      idle_artwork_=lv_image_create(idle_overlay_);lv_obj_set_size(idle_artwork_,1280,720);lv_obj_set_pos(idle_artwork_,0,0);
      lv_image_set_inner_align(idle_artwork_,LV_IMAGE_ALIGN_CENTER);lv_image_set_antialias(idle_artwork_,true);
      lv_obj_remove_flag(idle_artwork_,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(idle_artwork_,LV_OBJ_FLAG_HIDDEN);
      idle_shade_=panel(idle_overlay_,0,119,0);lv_obj_set_size(idle_shade_,1280,720);lv_obj_add_flag(idle_shade_,LV_OBJ_FLAG_HIDDEN);
      idle_clock_=label(idle_overlay_,assist_answer_font_,"",WHITE,0,0,LV_SIZE_CONTENT);lv_obj_set_style_transform_scale(idle_clock_,512,0);lv_obj_set_style_transform_pivot_x(idle_clock_,LV_PCT(50),0);lv_obj_set_style_transform_pivot_y(idle_clock_,LV_PCT(50),0);
      idle_period_=label(idle_overlay_,offline_font_,"",MUTED,0,0,LV_SIZE_CONTENT);
      idle_media_=label(idle_overlay_,assist_question_font_,"",WHITE,0,100,1000,LV_TEXT_ALIGN_LEFT);
      idle_event_=label(idle_overlay_,assist_question_font_,"",WHITE,0,600,1000,LV_TEXT_ALIGN_LEFT);
      for(auto *caption:{idle_media_,idle_event_}){lv_label_set_long_mode(caption,LV_LABEL_LONG_DOT);lv_obj_set_height(caption,lv_font_get_line_height(assist_question_font_->get_lv_font()));}
      auto *font=load_mdi_font(40);if(!font)font=mdi_icons_;
      const auto *music=find_mdi_icon("mdi:music"),*calendar=find_mdi_icon("mdi:calendar");
      idle_media_icon_=label(idle_overlay_,font,music?music->glyph:"",WHITE,0,100,40);
      idle_event_icon_=label(idle_overlay_,font,calendar?calendar->glyph:"",WHITE,0,600,40);
      for(auto *object:{idle_media_,idle_event_,idle_media_icon_,idle_event_icon_})lv_obj_add_flag(object,LV_OBJ_FLAG_HIDDEN);
    }
    idle_screen_=next;lv_obj_remove_flag(idle_overlay_,LV_OBJ_FLAG_HIDDEN);lv_obj_move_foreground(idle_overlay_);
    lv_obj_update_flag(idle_clock_,LV_OBJ_FLAG_HIDDEN,next==IdleScreen::OFF);lv_obj_update_flag(idle_period_,LV_OBJ_FLAG_HIDDEN,next==IdleScreen::OFF);
    if(next==IdleScreen::OFF)for(auto *object:{idle_wallpaper_,idle_artwork_,idle_shade_,idle_media_,idle_event_,idle_media_icon_,idle_event_icon_})lv_obj_add_flag(object,LV_OBJ_FLAG_HIDDEN);
    if(next==IdleScreen::OFF && backlight_){
      const float level=backlight_->remote_values.get_brightness();if(std::isfinite(level) && level>0)idle_restore_brightness_=level;
      auto call=backlight_->turn_off();call.set_transition_length(0);call.set_save(false);call.perform();
    }else if(next==IdleScreen::SCREENSAVER){refresh_idle_clock_();idle_clock_updated_=millis();}
  }
  if(idle_screen_==IdleScreen::SCREENSAVER && millis()-idle_clock_updated_>=1000){idle_clock_updated_=millis();refresh_idle_clock_();}
}
}  // namespace esphome::habbit_runtime
