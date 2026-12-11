#include "habbit_runtime.h"
#include "page_ui.h"
#include "mdi_icons.h"
#include <algorithm>
#include <cmath>

namespace esphome::habbit_runtime {
using namespace page_ui;
namespace {
void fan_spin(void *object,int32_t angle){lv_obj_set_style_transform_rotation(static_cast<lv_obj_t *>(object),angle,0);}
}

void HabbitRuntime::render_fan_detail_(DeviceControl &c,lv_obj_t *card,size_t index){
  const int center=lv_obj_get_style_width(card,LV_PART_MAIN)/2;
  const int width=std::min<int>(360,lv_obj_get_style_width(card,LV_PART_MAIN)-96),left=center-width/2;
  const auto bind=[&](lv_obj_t *object,int code,lv_event_code_t event=LV_EVENT_CLICKED){
    lv_obj_set_user_data(object,reinterpret_cast<void *>(index*256+code));
    lv_obj_add_event_cb(object,device_control_event_,event,this);c.controls[code]=object;
  };
  auto *power=panel(card,0,LV_OPA_TRANSP,0);lv_obj_set_pos(power,center-130,132);lv_obj_set_size(power,260,282);
  lv_obj_add_flag(power,LV_OBJ_FLAG_CLICKABLE);bind(power,160);
  // The MDI fan's internal margins leave only 176 px of ink at 190 px.
  // Rasterize at 205 px to match the Google illumination icon's 190 px ink.
  auto *font=load_mdi_font(205);if(!font)font=mdi_icons_;
  const auto *glyph=find_mdi_icon("mdi:fan");
  c.light_icon=label(power,font,glyph?glyph->glyph:"",WHITE,0,0,260,LV_TEXT_ALIGN_LEFT);
  lv_font_glyph_dsc_t ink{};
  if(glyph && lv_font_get_glyph_dsc(font->get_lv_font(),&ink,glyph->codepoint,0)){
    const auto *native=font->get_lv_font();
    // MDI's fan hub is (256,192) in its 512-unit font cell. The blade
    // bounds are asymmetric; rotating about their midpoint makes the hub orbit.
    // Scale from the advance, using the same baseline as LVGL's glyph renderer.
    const int hub_x=std::lround(ink.adv_w/2.0f);
    const int hub_y=native->line_height-native->base_line-std::lround(ink.adv_w*3.0f/8.0f);
    lv_obj_set_width(c.light_icon,std::max<int>(ink.adv_w,ink.box_w+std::max<int>(0,ink.ofs_x)));
    lv_obj_set_pos(c.light_icon,130-hub_x,141-hub_y);
    lv_obj_set_style_transform_pivot_x(c.light_icon,hub_x,0);
    lv_obj_set_style_transform_pivot_y(c.light_icon,hub_y,0);
  }else {
    lv_obj_center(c.light_icon);
    lv_obj_set_style_transform_pivot_x(c.light_icon,LV_PCT(50),0);
    lv_obj_set_style_transform_pivot_y(c.light_icon,LV_PCT(50),0);
  }
  lv_obj_remove_flag(c.light_icon,LV_OBJ_FLAG_CLICKABLE);
  c.slider=lv_slider_create(card);lv_obj_remove_style_all(c.slider);lv_obj_set_pos(c.slider,left,444);lv_obj_set_size(c.slider,width,72);lv_slider_set_range(c.slider,0,100);
  lv_obj_set_style_bg_color(c.slider,lv_color_hex(SURFACE_COLOR),LV_PART_MAIN);lv_obj_set_style_bg_opa(c.slider,77,LV_PART_MAIN);lv_obj_set_style_radius(c.slider,20,LV_PART_MAIN);
  lv_obj_set_style_bg_color(c.slider,lv_color_hex(0xCCE5EF),LV_PART_INDICATOR);lv_obj_set_style_bg_opa(c.slider,102,LV_PART_INDICATOR);lv_obj_set_style_radius(c.slider,20,LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(c.slider,0,LV_PART_KNOB);lv_obj_set_style_border_width(c.slider,0,LV_PART_KNOB);lv_obj_set_style_pad_all(c.slider,0,LV_PART_KNOB);
  c.value=label(c.slider,assist_question_font_,"0 %",WHITE,0,0,width);lv_obj_center(c.value);
  lv_obj_set_ext_click_area(c.slider,8);bind(c.slider,161,LV_EVENT_RELEASED);
  lv_obj_add_event_cb(c.slider,[](lv_event_t *event){
    auto *self=static_cast<HabbitRuntime *>(lv_event_get_user_data(event));auto *target=static_cast<lv_obj_t *>(lv_event_get_current_target(event));
    const auto index=reinterpret_cast<uintptr_t>(lv_obj_get_user_data(target))/256;
    if(index<self->device_controls_.size())page_ui::text_if_changed(self->device_controls_[index].value,(std::to_string(lv_slider_get_value(target))+" %").c_str());
  },LV_EVENT_VALUE_CHANGED,this);
}

bool HabbitRuntime::refresh_fan_detail_(DeviceControl &c){
  const bool es=header_.language=="es",available=favorite_available_(c.entity);
  const auto text=[&](const char *attribute){const auto *w=find_(c.entity,attribute);return w && w->fresh?w->state:std::string();};
  const bool on=available && text("")=="on",reverse=text("direction")=="reverse";
  const unsigned features=parse_number<unsigned>(text("supported_features")).value_or(0);
  const bool speed_control=available && (features&1);
  const auto raw=parse_number<float>(text("percentage"));
  const int speed=on && raw && std::isfinite(*raw)?std::clamp<int>(std::lround(*raw),0,100):0;
  page_ui::text_if_changed(c.status,on?(es?"Encendido":"On"):(es?"Apagado":"Off"));
  lv_obj_set_state(c.controls[160],LV_STATE_DISABLED,!available);
  lv_obj_set_state(c.slider,LV_STATE_DISABLED,!speed_control);lv_obj_set_style_opa(c.slider,speed_control?255:80,0);
  if(!lv_obj_has_state(c.slider,LV_STATE_PRESSED)){lv_slider_set_value(c.slider,speed,LV_ANIM_OFF);page_ui::text_if_changed(c.value,(std::to_string(speed)+" %").c_str());}
  lv_obj_set_style_text_color(c.light_icon,lv_color_hex(WHITE),0);lv_obj_set_style_opa(c.light_icon,!available?64:on?255:115,0);
  if(c.fan_on!=on || c.fan_reverse!=reverse || c.fan_speed!=speed){
    lv_anim_delete(c.light_icon,fan_spin);
    if(on){
      const int angle=lv_obj_get_style_transform_rotation(c.light_icon,LV_PART_MAIN)%3600;
      lv_anim_t animation;lv_anim_init(&animation);lv_anim_set_var(&animation,c.light_icon);lv_anim_set_exec_cb(&animation,fan_spin);
      lv_anim_set_values(&animation,angle,angle+(reverse?-3600:3600));lv_anim_set_duration(&animation,4000-speed*31);
      lv_anim_set_repeat_count(&animation,LV_ANIM_REPEAT_INFINITE);lv_anim_start(&animation);
    }
    c.fan_on=on;c.fan_reverse=reverse;c.fan_speed=speed;
  }
  return true;
}

bool HabbitRuntime::fan_device_event_(DeviceControl &c,int code,lv_obj_t *target){
  if(!favorite_available_(c.entity))return true;
  if(code==160)call_homeassistant_service("fan.toggle",{{"entity_id",c.entity}});
  else if(code==161){
    const int speed=lv_slider_get_value(target);page_ui::text_if_changed(c.value,(std::to_string(speed)+" %").c_str());
    if(speed==0)call_homeassistant_service("fan.turn_off",{{"entity_id",c.entity}});
    else call_homeassistant_service("fan.set_percentage",{{"entity_id",c.entity},{"percentage",std::to_string(speed)}});
  }
  return true;
}
}
