#include "habbit_runtime.h"
#include "header_icons.h"
#include "mdi_icons.h"
#include "page_ui.h"
#include "esphome/core/log.h"
#include <algorithm>
#include <cmath>

namespace esphome::habbit_runtime {
using namespace page_ui;
namespace {
constexpr int SCREEN_BRIGHTNESS = 0, SPEAKER_VOLUME = 1, MIN_BRIGHTNESS = 15;
constexpr int CARD_WIDTH = 582, CARD_HEIGHT = 184, CARD_TOP = 128;
constexpr char TAG[] = "habbit.settings";

int as_percent(float value) {
  return std::isfinite(value) ? std::lround(std::clamp(value, 0.0f, 1.0f) * 100) : 0;
}

bool set_caption(lv_obj_t *item, const std::string &text) {
  if (text == lv_label_get_text(item)) return false;
  lv_label_set_text(item, text.c_str());
  return true;
}
}  // namespace

int HabbitRuntime::local_volume_percent_() const {
  return assist_player_ ? as_percent(assist_player_->volume) : 0;
}

void HabbitRuntime::set_local_volume_(int percent) {
  if (!assist_player_) return;
  auto call = assist_player_->make_call();
  call.set_volume(percent / 100.0f);
  call.perform();
}

void HabbitRuntime::render_settings_page_() {
  const bool es = header_.language == "es";
  settings_page_ = render_detail_page_();
  label(settings_page_, assist_answer_font_, es ? "Configuración" : "Settings", WHITE, 48, 39, 800, LV_TEXT_ALIGN_LEFT);
  add_page_home_button_(settings_page_, [](lv_event_t *event) {
    static_cast<HabbitRuntime *>(lv_event_get_user_data(event))->set_settings_page(false);
  });

  for (int index = SCREEN_BRIGHTNESS; index <= SPEAKER_VOLUME; ++index) {
    const bool brightness = index == SCREEN_BRIGHTNESS;
    auto *card = detail_panel(settings_page_, 48 + index * (CARD_WIDTH + 20), CARD_TOP, CARD_WIDTH, CARD_HEIGHT, 24);
    const char *icon = brightness ? "\U000F00DE" : icons::volume_high;
    label(card, header_icons_, icon, WHITE, 45, 29, 44);
    const char *title = brightness ? (es ? "Brillo" : "Brightness") : (es ? "Volumen" : "Volume");
    label(card, assist_question_font_, title, WHITE, 105, 24, 290, LV_TEXT_ALIGN_LEFT);
    settings_values_[index] = label(card, assist_question_font_, "", WHITE, 400, 24, 128, LV_TEXT_ALIGN_RIGHT);

    auto *slider = settings_sliders_[index] = lv_slider_create(card);
    lv_obj_set_pos(slider, 52, 108);
    lv_obj_set_size(slider, 478, 18);
    lv_slider_set_range(slider, brightness ? MIN_BRIGHTNESS : 0, 100);
    lv_obj_set_style_bg_color(slider, lv_color_hex(0x17333E), LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider, lv_color_hex(ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, lv_color_hex(ACCENT), LV_PART_KNOB);
    lv_obj_set_style_opa(slider, 102, LV_STATE_DISABLED);
    lv_obj_set_ext_click_area(slider, 20);
    lv_obj_add_event_cb(slider, settings_event_, LV_EVENT_VALUE_CHANGED, this);
    lv_obj_add_event_cb(slider, settings_event_, LV_EVENT_RELEASED, this);
    lv_obj_set_state(slider, LV_STATE_DISABLED, brightness ? backlight_ == nullptr : assist_player_ == nullptr);


  }
  for(size_t index=0;index<2;++index){
    auto *card=detail_panel(settings_page_,48+index*(CARD_WIDTH+20),CARD_TOP+CARD_HEIGHT+20,CARD_WIDTH,CARD_HEIGHT,24);
    if(const auto *icon=find_mdi_icon(index==0?"mdi:monitor-shimmer":"mdi:monitor-off")){
      auto *font=load_mdi_font(44);label(card,font?font:mdi_icons_,icon->glyph,WHITE,45,29,44);
    }
    label(card,assist_question_font_,index==0?(es?"Salvapantallas":"Screensaver"):(es?"Apagado":"Screen off"),WHITE,105,24,318,LV_TEXT_ALIGN_LEFT);
    auto control=[&](int action,int x,int y,int width,const char *caption){
      auto *object=detail_panel(card,x,y,width,56,18);lv_obj_add_flag(object,LV_OBJ_FLAG_CLICKABLE);
      lv_obj_set_user_data(object,reinterpret_cast<void *>(index*10+action));
      lv_obj_add_event_cb(object,settings_idle_event_,LV_EVENT_CLICKED,this);
      if(action==1 || action==2)lv_obj_add_event_cb(object,settings_idle_event_,LV_EVENT_LONG_PRESSED_REPEAT,this);
      auto *text=label(object,offline_font_,caption,WHITE,0,0,width);lv_obj_center(text);
      return object;
    };
    auto *toggle=settings_idle_toggle_[index]=lv_switch_create(card);
    lv_obj_set_pos(toggle,446,26);lv_obj_set_size(toggle,84,44);
    lv_obj_set_style_bg_color(toggle,lv_color_hex(SURFACE_COLOR),LV_PART_MAIN);
    lv_obj_set_style_bg_opa(toggle,110,LV_PART_MAIN);
    lv_obj_set_style_bg_color(toggle,lv_color_hex(ACCENT),static_cast<lv_style_selector_t>(LV_PART_INDICATOR)|LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(toggle,180,static_cast<lv_style_selector_t>(LV_PART_INDICATOR)|LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(toggle,lv_color_hex(WHITE),LV_PART_KNOB);
    lv_obj_set_user_data(toggle,reinterpret_cast<void *>(index*10));
    lv_obj_add_event_cb(toggle,settings_idle_event_,LV_EVENT_VALUE_CHANGED,this);
    settings_idle_minus_[index]=control(1,52,108,56,"−");
    const int value_y=108+(56-lv_font_get_line_height(assist_question_font_->get_lv_font()))/2;
    settings_idle_value_[index]=label(card,assist_question_font_,"",WHITE,124,value_y,128);
    settings_idle_plus_[index]=control(2,268,108,56,"+");
    settings_idle_unit_[index]=control(3,340,108,190,"");
    const uint32_t seconds=local_idle_settings_.delay[index];settings_idle_minutes_[index]=seconds>=60 && seconds%60==0;
  }
  settings_hint_=label(settings_page_,offline_font_,"",MUTED,48,670,1184,LV_TEXT_ALIGN_LEFT);
}

bool HabbitRuntime::settings_page_visible_() const {
  return settings_page_ && !lv_obj_has_flag(settings_page_, LV_OBJ_FLAG_HIDDEN);
}

void HabbitRuntime::set_settings_page(bool show) {
  if (!show) {
    cancel_assistant_options_();
    if(settings_assistant_)lv_dropdown_close(settings_assistant_);
    if (settings_page_) lv_obj_add_flag(settings_page_, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  if (!settings_page_ || settings_page_visible_() || connection_screen_ != ConnectionScreen::ONLINE || assist_popup_visible_)
    return;
  show_weather_page_(false);
  close_history_page_();
  set_calendar_page(false);
  set_media_page(false);
  set_devices_page(false);
  if (favorite_overlay_) lv_obj_add_flag(favorite_overlay_, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(settings_page_);
  lv_obj_remove_flag(settings_page_, LV_OBJ_FLAG_HIDDEN);
  ESP_LOGD(TAG, "Settings page opened");
  refresh_settings_page_();
}

void HabbitRuntime::refresh_settings_page_() {
  if (!settings_page_visible_()) return;
  const int brightness = backlight_ && backlight_->remote_values.is_on() ?
      as_percent(backlight_->remote_values.get_brightness()) : 0;
  const int volume = local_volume_percent_();
  const bool muted = assist_player_ && assist_player_->is_muted();
  bool changed = false;
  for (int index = SCREEN_BRIGHTNESS; index <= SPEAKER_VOLUME; ++index) {
    auto *slider = settings_sliders_[index];
    if (lv_obj_has_state(slider, LV_STATE_PRESSED)) continue;
    const bool is_screen = index == SCREEN_BRIGHTNESS;
    const int percent = is_screen ? brightness : volume;
    const bool available = is_screen ? backlight_ != nullptr : assist_player_ != nullptr;
    const int thumb = std::max(is_screen ? MIN_BRIGHTNESS : 0, percent);
    if (lv_slider_get_value(slider) != thumb) lv_slider_set_value(slider, thumb, LV_ANIM_OFF);
    changed |= set_caption(settings_values_[index], available ? std::to_string(percent) + "%" : "--");
  }
  for(size_t index=0;index<2;++index){
    const bool enabled=local_idle_settings_.seconds[index]>0,minutes=settings_idle_minutes_[index];
    lv_obj_set_state(settings_idle_toggle_[index],LV_STATE_CHECKED,enabled);
    set_caption(settings_idle_value_[index],std::to_string((local_idle_settings_.delay[index]+(minutes?59:0))/(minutes?60:1)));
    set_caption(lv_obj_get_child(settings_idle_unit_[index],0),minutes?(header_.language=="es"?"Minutos":"Minutes"):(header_.language=="es"?"Segundos":"Seconds"));
    for(auto *object:{settings_idle_minus_[index],settings_idle_plus_[index],settings_idle_unit_[index]}){
      lv_obj_set_state(object,LV_STATE_DISABLED,!enabled);lv_obj_set_style_opa(object,enabled?255:90,0);
    }
    lv_obj_set_style_opa(settings_idle_value_[index],enabled?255:90,0);
  }
  if (changed) ESP_LOGD(TAG, "Settings values: brightness=%d volume=%d muted=%d", brightness, volume, muted);
}

bool HabbitRuntime::save_local_idle_settings_(){
  return local_idle_preference_.save(&local_idle_settings_) && global_preferences->sync();
}

void HabbitRuntime::settings_idle_event_(lv_event_t *event){
  auto *self=static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
  auto *target=static_cast<lv_obj_t *>(lv_event_get_current_target(event));
  if(!self->settings_page_visible_() || lv_obj_has_state(target,LV_STATE_DISABLED))return;
  const auto code=reinterpret_cast<uintptr_t>(lv_obj_get_user_data(target));const size_t index=code/10;const int action=code%10;
  if(index>=2)return;
  auto &config=self->local_idle_settings_;const bool enabled=config.seconds[index]>0;
  if(action==0)config.seconds[index]=enabled?0:config.delay[index];
  else if(action==3){
    self->settings_idle_minutes_[index]=!self->settings_idle_minutes_[index];
    if(self->settings_idle_minutes_[index])config.delay[index]=std::min<uint32_t>(86400,((config.delay[index]+59)/60)*60);
    config.seconds[index]=config.delay[index];
  }else if(action==1 || action==2){
    const int unit=self->settings_idle_minutes_[index]?60:1;
    const int step=unit*(lv_event_get_code(event)==LV_EVENT_LONG_PRESSED_REPEAT?5:1);
    config.delay[index]=std::clamp(static_cast<int>(config.delay[index])+(action==1?-step:step),unit,86400);
    config.seconds[index]=config.delay[index];
  }else return;
  self->screen_settings_.screensaver_seconds=config.seconds[0];self->screen_settings_.screen_off_seconds=config.seconds[1];
  self->wake_idle_screen_();self->refresh_settings_page_();
  set_caption(self->settings_hint_,self->header_.language=="es"?"Guardando…":"Saving…");
  // Coalesce presses/long presses so holding +/- does not repeatedly write flash.
  self->set_timeout("save_local_idle_settings",600,[self](){
    const bool saved=self->save_local_idle_settings_();
    if(self->settings_hint_)set_caption(self->settings_hint_,saved?(self->header_.language=="es"?"Ajustes guardados":"Settings saved"):(self->header_.language=="es"?"No se han podido guardar los ajustes":"Could not save settings"));
    if(!saved)ESP_LOGW(TAG,"Could not save local idle settings");
  });
}

void HabbitRuntime::settings_event_(lv_event_t *event) {
  auto *self = static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
  auto *target = static_cast<lv_obj_t *>(lv_event_get_current_target(event));
  if (!self->settings_page_visible_() || self->connection_screen_ != ConnectionScreen::ONLINE ||
      lv_obj_has_state(target, LV_STATE_DISABLED)) return;

  const auto code = lv_event_get_code(event);
  const bool brightness = target == self->settings_sliders_[SCREEN_BRIGHTNESS];
  const int percent = lv_slider_get_value(target);
  if (code == LV_EVENT_VALUE_CHANGED) {
    set_caption(self->settings_values_[brightness ? SCREEN_BRIGHTNESS : SPEAKER_VOLUME], std::to_string(percent) + "%");
  } else if (brightness && self->backlight_) {
    auto call = self->backlight_->turn_on();
    call.set_brightness(percent / 100.0f);
    call.perform();
  } else if (!brightness) {
    self->set_local_volume_(percent);
  }
}
}  // namespace esphome::habbit_runtime
