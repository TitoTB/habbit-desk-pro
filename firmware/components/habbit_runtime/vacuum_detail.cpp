#include "habbit_runtime.h"
#include "page_ui.h"
#include "mdi_icons.h"
#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdio>

namespace esphome::habbit_runtime {
using namespace page_ui;
namespace {
std::string vacuum_key(std::string text) {
  std::transform(text.begin(),text.end(),text.begin(),[](unsigned char value){return std::tolower(value);});
  return text;
}
bool usable(const Watch *watch) {
  return watch && watch->fresh && !watch->state.empty() && watch->state!="unknown" && watch->state!="unavailable" && watch->state!="None" && watch->state!="null";
}
}

void HabbitRuntime::render_vacuum_detail_(DeviceControl &c,lv_obj_t *card,size_t index) {
  const bool compact=lv_obj_get_style_width(card,LV_PART_MAIN)<1000;
  const int right=compact?250:380,width=compact?294:754,content_x=compact?24:right,content_width=compact?520:754;
  // Match the printer's visible composition (without its optional file line).
  const int button_y=compact?400:207,progress_y=compact?516:351;
  // The wide view places the icon beside the buttons and progress bar.
  // Center its visible ink, not the label's font box or advance width.
  const int icon_column_width=compact?right:content_x;
  const int icon_center_y=compact?266:(button_y+progress_y+128)/2;
  auto *title_font=calendar_title_font_?calendar_title_font_:offline_font_;
  auto *room_font=small_text_font_?small_text_font_:offline_font_;
  const int header_width=right-72;
  lv_obj_set_pos(c.status,48,44);lv_obj_set_width(c.status,header_width);
  lv_obj_set_style_text_align(c.status,LV_TEXT_ALIGN_LEFT,0);
  lv_obj_set_style_text_font(c.status,title_font->get_lv_font(),0);
  lv_obj_set_style_text_color(c.status,lv_color_hex(WHITE),0);
  lv_obj_set_height(c.status,lv_font_get_line_height(title_font->get_lv_font()));
  lv_label_set_long_mode(c.status,LV_LABEL_LONG_DOT);
  lv_obj_add_flag(c.changed,LV_OBJ_FLAG_HIDDEN);
  c.values[210]=label(card,room_font,"",WHITE,48,44+lv_font_get_line_height(title_font->get_lv_font())+8,header_width,LV_TEXT_ALIGN_LEFT);
  lv_obj_set_style_text_opa(c.values[210],178,0);
  lv_obj_set_height(c.values[210],lv_font_get_line_height(room_font->get_lv_font()));lv_label_set_long_mode(c.values[210],LV_LABEL_LONG_DOT);
  // Rasterize the MDI glyph at display size; no scaled photograph or bitmap.
  auto *font=load_mdi_font(compact?190:300);if(!font)font=mdi_icons_;
  const auto *glyph=find_mdi_icon("mdi:robot-vacuum");
  auto *icon=label(card,font,glyph?glyph->glyph:"",WHITE,0,156,compact?220:360,LV_TEXT_ALIGN_LEFT);
  c.values[216]=icon;lv_obj_set_style_opa(icon,102,0);
  lv_font_glyph_dsc_t ink{};
  if(glyph && lv_font_get_glyph_dsc(font->get_lv_font(),&ink,glyph->codepoint,0)) {
    const auto *native=font->get_lv_font();
    const int top=native->line_height-native->base_line-ink.box_h-ink.ofs_y;
    lv_obj_set_width(icon,std::max<int>(ink.adv_w,ink.box_w+std::max<int>(0,ink.ofs_x)));
    lv_obj_set_pos(icon,(icon_column_width-ink.box_w)/2-ink.ofs_x,icon_center_y-ink.box_h/2-top);
    lv_obj_set_style_transform_pivot_x(icon,ink.ofs_x+ink.box_w/2,0);
    lv_obj_set_style_transform_pivot_y(icon,top+ink.box_h/2,0);
  }
  lv_obj_remove_flag(icon,LV_OBJ_FLAG_CLICKABLE);
  for(int n=0;n<3;++n) {
    const int rows[]={1,2,0};
    c.values[211+n]=label(card,offline_font_,"--",WHITE,right,44+rows[n]*50,width,LV_TEXT_ALIGN_RIGHT);
    lv_obj_set_height(c.values[211+n],44);lv_label_set_long_mode(c.values[211+n],LV_LABEL_LONG_DOT);
  }
  const int reading_icon_size=compact?26:32;
  auto *reading_font=load_mdi_font(reading_icon_size);if(!reading_font)reading_font=mdi_icons_;
  for(int n=0;n<2;++n) {
    const auto *reading_icon=find_mdi_icon(n?"mdi:water-outline":"mdi:battery");
    auto *symbol=label(card,reading_font,reading_icon?reading_icon->glyph:"",WHITE,right+width-reading_icon_size,
        44+n*50+(44-lv_font_get_line_height(reading_font->get_lv_font()))/2,reading_icon_size);
    if(n)c.values[221]=symbol;
    lv_obj_set_width(c.values[n?211:213],width-reading_icon_size-(compact?10:14));
  }
  const int button_width=compact?118:176;
  auto *icon_font=load_mdi_font(compact?48:64);
  const char *icons[]={"mdi:play","mdi:pause","mdi:home-import-outline","mdi:stop"};
  for(int n=0;n<4;++n) {
    const int code=140+n;
    auto *object=detail_panel(card,content_x+n*(button_width+16),button_y,button_width,compact?88:116,10);
    lv_obj_add_flag(object,LV_OBJ_FLAG_CLICKABLE);lv_obj_set_user_data(object,reinterpret_cast<void *>(index*256+code));
    lv_obj_add_event_cb(object,device_control_event_,LV_EVENT_CLICKED,this);c.controls[code]=object;
    const auto *glyph=find_mdi_icon(icons[n]);
    auto *symbol=c.values[217+n]=label(object,icon_font?icon_font:mdi_icons_,glyph?glyph->glyph:"",WHITE,0,0,button_width);lv_obj_center(symbol);
  }
  const int y=progress_y;
  c.progress=lv_bar_create(card);lv_obj_remove_style_all(c.progress);lv_obj_set_pos(c.progress,content_x,y);lv_obj_set_size(c.progress,content_width,128);lv_bar_set_range(c.progress,0,100);
  for(auto part:{LV_PART_MAIN,LV_PART_INDICATOR}){lv_obj_set_style_bg_opa(c.progress,part==LV_PART_MAIN?SURFACE_OPACITY:105,part);lv_obj_set_style_radius(c.progress,18,part);}
  lv_obj_set_style_bg_color(c.progress,lv_color_hex(SURFACE_COLOR),LV_PART_MAIN);
  lv_obj_set_style_bg_color(c.progress,lv_color_hex(0x799F93),LV_PART_INDICATOR);
  const int percent_height=lv_font_get_line_height(assist_answer_font_->get_lv_font());
  c.value=label(card,assist_answer_font_,"--%",WHITE,content_x+24,y+(128-percent_height)/2,compact?140:176,LV_TEXT_ALIGN_LEFT);
  lv_obj_set_height(c.value,percent_height);
  const bool es=header_.language=="es";
  label(card,offline_font_,es?"Tiempo de limpieza":"Cleaning time",MUTED,content_x+(compact?182:220),y+20,compact?314:510,LV_TEXT_ALIGN_RIGHT);
  c.values[214]=label(card,offline_font_,"--",WHITE,content_x+(compact?182:220),y+66,compact?314:510,LV_TEXT_ALIGN_RIGHT);
}

bool HabbitRuntime::refresh_vacuum_detail_(DeviceControl &c) {
  const bool es=header_.language=="es";
  auto sensor=[&](const char *key,const char *attribute="")->const Watch *{
    auto binding=c.vacuum.find(key);
    return binding!=c.vacuum.end() && !binding->second.empty()?find_(binding->second,""):*attribute?find_(c.entity,attribute):nullptr;
  };
  auto text=[](const Watch *watch){return usable(watch)?watch->state:std::string();};
  const auto state=text(find_(c.entity,""));const bool available=!state.empty();
  const bool working=available && (state=="cleaning" || state=="returning");
  if(c.vacuum_working!=working) {
    lv_obj_set_style_opa(c.values[216],working?255:102,0);c.vacuum_working=working;
  }
  const std::map<std::string,std::string> captions{{"cleaning","Limpiando"},{"paused","En pausa"},{"returning","Volviendo a la base"},{"docked","En la base"},{"idle","En reposo"},{"error","Error"}};
  text_if_changed(c.status,available?(es && captions.count(state)?captions.at(state).c_str():state.c_str()):(es?"Sin datos":"No data"));
  const auto *room_watch=sensor("room_entity","current_room");
  const auto room=room_watch?room_watch->retained_room:std::string();
  text_if_changed(c.values[210],room.c_str());
  const auto *water_watch=sensor("water_entity");
  const auto water=water_watch?water_watch->retained_reading:std::string();
  const auto error=text(sensor("error_entity","error"));
  const bool low_water=water=="on";
  const auto error_key=vacuum_key(error);
  const bool no_error=error_key=="0" || error_key=="off" || error_key=="none" || error_key=="no_error" || error_key=="no error" || error_key=="ok";
  const bool compact=lv_obj_get_style_width(c.card,LV_PART_MAIN)<1000;
  const char *water_caption=compact?(es?"Agua":"Water"):(es?"Depósito de agua":"Water tank");
  text_if_changed(c.values[211],water_caption);
  const auto water_color=lv_color_hex(low_water?0xFF9C96:WHITE);
  lv_obj_set_style_text_color(c.values[211],water_color,0);
  lv_obj_set_style_text_color(c.values[221],water_color,0);
  text_if_changed(c.values[212],((es?"Robot: ":"Robot: ")+(error.empty()?"--":no_error?(es?"Sin errores":"No errors"):error)).c_str());
  lv_obj_set_style_text_color(c.values[212],lv_color_hex(!error.empty() && !no_error?0xD9827B:WHITE),0);
  lv_obj_update_flag(c.values[212],LV_OBJ_FLAG_HIDDEN,error.empty() || no_error);
  const auto *battery_watch=sensor("battery_entity","battery_level");
  const auto battery=parse_number<float>(battery_watch?battery_watch->retained_reading:std::string());
  const std::string battery_text=battery && std::isfinite(*battery)?std::to_string(std::lround(std::clamp(*battery,0.0f,100.0f)))+"%":"--";
  text_if_changed(c.values[213],((es?"Batería: ":"Battery: ")+battery_text).c_str());
  const int features=parse_number<int>(text(find_(c.entity,"supported_features"))).value_or(0);
  const int flags[]={8192,4,16,8};
  const bool resting=state=="docked" || state=="paused";
  for(int n=0;n<4;++n){
    const bool enabled=available && (features&flags[n]);
    lv_obj_set_state(c.controls[140+n],LV_STATE_DISABLED,!enabled);lv_obj_set_style_opa(c.controls[140+n],enabled?255:80,0);
    lv_obj_set_style_text_opa(c.values[217+n],resting && n!=0?LV_OPA_50:LV_OPA_COVER,0);
  }
  const auto progress=parse_number<float>(text(sensor("progress_entity","cleaning_progress")));
  const bool valid=progress && std::isfinite(*progress);
  const int percent=valid?std::lround(std::clamp(*progress,0.0f,100.0f)):0;
  lv_bar_set_value(c.progress,percent,LV_ANIM_OFF);text_if_changed(c.value,valid?(std::to_string(percent)+"%").c_str():"--%");
  const auto *elapsed=sensor("elapsed_entity","cleaning_time");const auto minutes=parse_number<float>(text(elapsed));std::string duration="--";
  if(minutes && std::isfinite(*minutes) && *minutes>=0){
    const auto binding=c.vacuum.find("elapsed_entity");const auto unit=binding!=c.vacuum.end() && !binding->second.empty()?text(find_(binding->second,"unit_of_measurement")):"min";
    const float factor=unit=="s" || unit=="sec" || unit=="seconds"?1.0f/60:unit=="h" || unit=="hours"?60:unit=="min" || unit=="minutes"?1:0;
    if(factor)duration=std::to_string(static_cast<unsigned long>(std::min(*minutes*factor,1000000000.0f)))+" min";
  }
  text_if_changed(c.values[214],duration.c_str());
  return true;
}

bool HabbitRuntime::vacuum_device_event_(DeviceControl &c,int code) {
  const char *commands[]={"start","pause","return_to_base","stop"};
  if(code<140 || code>143 || !favorite_available_(c.entity))return true;
  auto control=c.controls.find(code);
  if(control==c.controls.end() || lv_obj_has_state(control->second,LV_STATE_DISABLED))return true;
  call_homeassistant_service(std::string("vacuum.")+commands[code-140],{{"entity_id",c.entity}});return true;
}
}  // namespace esphome::habbit_runtime
