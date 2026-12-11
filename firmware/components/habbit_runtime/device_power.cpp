#include "habbit_runtime.h"
#include "page_ui.h"
#include "mdi_icons.h"
#include "favorite_vectors.h"

namespace esphome::habbit_runtime {
using namespace page_ui;

void HabbitRuntime::render_device_power_(DeviceControl &c,lv_obj_t *card,size_t index,int top,int height){
  const bool icon=!c.icon.empty();const int width=icon?260:160;
  // All icon controls share the light detail's center, including mixed-domain
  // groups. A switch's taller no-icon toggle must not lower its icon.
  if(icon){top=132;height=282;}
  auto *power=panel(card,icon?0:0x3B4553,icon?LV_OPA_TRANSP:LV_OPA_COVER,icon?0:46);
  lv_obj_set_pos(power,(lv_obj_get_style_width(card,LV_PART_MAIN)-width)/2,top);lv_obj_set_size(power,width,height);
  lv_obj_add_flag(power,LV_OBJ_FLAG_CLICKABLE);lv_obj_set_user_data(power,reinterpret_cast<void *>(index*256+1));
  lv_obj_add_event_cb(power,device_control_event_,LV_EVENT_CLICKED,this);c.controls[1]=power;
  if(icon){
    if(const auto *glyph=find_mdi_icon(c.icon)){
      auto *large_font=load_mdi_font(190);
      c.light_icon=label(power,large_font?large_font:mdi_icons_,glyph->glyph,WHITE,0,0,190);
    }else{
      const int original=original_favorite_icon(c.icon);
      if(auto *font=load_favorite_detail_font()){
        c.light_icon=label(power,font,favorite_detail_glyph(original),WHITE,0,0,190);
      }else{
        c.light_icon=lv_image_create(power);lv_image_set_src(c.light_icon,favorite_icon_images_[original>=0?original:0]->get_lv_image_dsc());
        lv_obj_set_style_transform_scale(c.light_icon,760,0);lv_obj_set_style_image_recolor_opa(c.light_icon,LV_OPA_COVER,0);
      }
    }
    lv_obj_set_style_transform_pivot_x(c.light_icon,LV_PCT(50),0);lv_obj_set_style_transform_pivot_y(c.light_icon,LV_PCT(50),0);lv_obj_center(c.light_icon);
    lv_obj_remove_flag(c.light_icon,LV_OBJ_FLAG_CLICKABLE);
  }else{
    const int thumb_height=height/2-10;
    auto *thumb=panel(power,0x9F9F9F,LV_OPA_COVER,38);lv_obj_set_pos(thumb,8,height-thumb_height-8);lv_obj_set_size(thumb,144,thumb_height);c.values[1]=thumb;
    auto *mark=panel(thumb,0,LV_OPA_TRANSP,LV_RADIUS_CIRCLE);lv_obj_set_size(mark,18,18);lv_obj_set_style_border_width(mark,2,0);
    lv_obj_set_style_border_color(mark,lv_color_hex(WHITE),0);lv_obj_center(mark);c.values[2]=mark;
  }
}

void HabbitRuntime::refresh_device_power_(DeviceControl &c,bool on,bool available,lv_color_t color){
  auto *power=c.controls.at(1);lv_obj_set_state(power,LV_STATE_DISABLED,!available);
  if(c.light_icon){
    lv_obj_set_style_opa(c.light_icon,!available?64:on?255:115,0);
    if(lv_obj_check_type(c.light_icon,&lv_label_class))lv_obj_set_style_text_color(c.light_icon,on?color:lv_color_hex(WHITE),0);
    else lv_obj_set_style_image_recolor(c.light_icon,on?color:lv_color_hex(WHITE),0);
    return;
  }
  lv_obj_set_style_opa(power,available?255:100,0);
  auto *thumb=c.values.at(1),*mark=c.values.at(2);
  lv_obj_set_y(thumb,on?8:lv_obj_get_style_height(power,LV_PART_MAIN)-lv_obj_get_style_height(thumb,LV_PART_MAIN)-8);
  lv_obj_set_style_bg_color(thumb,lv_color_hex(on?0xFFD67C:0x9F9F9F),0);
  lv_obj_set_size(mark,on?3:18,18);lv_obj_set_style_border_width(mark,on?0:2,0);lv_obj_set_style_bg_color(mark,lv_color_hex(WHITE),0);
  lv_obj_set_style_bg_opa(mark,on?LV_OPA_COVER:LV_OPA_TRANSP,0);lv_obj_set_style_radius(mark,on?1:LV_RADIUS_CIRCLE,0);lv_obj_center(mark);
}
} // namespace esphome::habbit_runtime
