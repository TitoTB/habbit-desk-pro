#include "habbit_runtime.h"
#include "page_ui.h"
#include "mdi_icons.h"
#include "esphome/components/api/homeassistant_service.h"
#include <algorithm>
#include <cmath>

namespace esphome::habbit_runtime {
using namespace page_ui;
namespace {
constexpr int WHEEL_SIZE=220;
bool mode(const std::string &text,const char *name){return text.find(std::string("'")+name+"'")!=std::string::npos || text.find(std::string("\"")+name+"\"")!=std::string::npos;}
void hs_action(const std::string &entity,float hue,float saturation){
  const std::string service="light.turn_on",value="{{ ["+std::to_string(hue)+","+std::to_string(saturation)+"] }}";
  api::HomeassistantActionRequest call;call.service=StringRef(service);call.data.init(1);
  auto &id=call.data.emplace_back();id.key=StringRef("entity_id");id.value=StringRef(entity);
  call.data_template.init(1);auto &color=call.data_template.emplace_back();color.key=StringRef("hs_color");color.value=StringRef(value);
  api::global_api_server->send_homeassistant_action(call);
}
void marker(lv_obj_t *dot,float hue,float saturation){
  const float angle=(hue-90)*3.14159265f/180, radius=(WHEEL_SIZE/2.0f-1)*saturation/100;
  lv_obj_set_pos(dot,WHEEL_SIZE/2+std::lround(std::cos(angle)*radius)-12,WHEEL_SIZE/2+std::lround(std::sin(angle)*radius)-12);
  lv_obj_set_style_bg_color(dot,lv_color_hsv_to_rgb(std::lround(hue)%360,std::lround(saturation),100),0);
}
}
bool HabbitRuntime::render_light_detail_(DeviceControl &c,lv_obj_t *card,size_t index){
  const int width=lv_obj_get_style_width(card,LV_PART_MAIN);
  if(c.title)lv_obj_add_flag(c.title,LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_pos(c.status,0,20);lv_obj_set_width(c.status,width);
  lv_obj_set_style_text_font(c.status,assist_answer_font_->get_lv_font(),0);lv_obj_set_style_text_color(c.status,lv_color_hex(WHITE),0);lv_obj_set_style_text_align(c.status,LV_TEXT_ALIGN_CENTER,0);
  lv_obj_set_height(c.status,lv_font_get_line_height(assist_answer_font_->get_lv_font()));
  c.changed=label(card,offline_font_,"",WHITE,0,72,width);lv_obj_set_style_text_opa(c.changed,170,0);
  auto bind=[&](lv_obj_t *obj,int code,lv_event_code_t event=LV_EVENT_CLICKED){c.controls[code]=obj;lv_obj_set_user_data(obj,reinterpret_cast<void *>(index*256+code));lv_obj_add_event_cb(obj,device_control_event_,event,this);};
  render_device_power_(c,card,index,132,282);
  auto *dimmer=lv_slider_create(card);lv_obj_remove_style_all(dimmer);lv_obj_set_pos(dimmer,(width-152)/2,132);lv_obj_set_size(dimmer,152,282);lv_slider_set_range(dimmer,0,100);
  for(auto part:{LV_PART_MAIN,LV_PART_INDICATOR}){lv_obj_set_style_radius(dimmer,42,part);lv_obj_set_style_bg_opa(dimmer,part==LV_PART_MAIN?44:255,part);}
  lv_obj_set_style_bg_color(dimmer,lv_color_hex(WHITE),LV_PART_MAIN);lv_obj_set_style_bg_opa(dimmer,0,LV_PART_KNOB);lv_obj_set_style_clip_corner(dimmer,true,0);bind(dimmer,40,LV_EVENT_RELEASED);
  c.value=label(card,assist_answer_font_,"",0x263D43,(width-152)/2,247,152);
  auto *wheel=panel(card,0,LV_OPA_TRANSP,0);lv_obj_set_pos(wheel,(width-WHEEL_SIZE)/2,128);lv_obj_set_size(wheel,WHEEL_SIZE,WHEEL_SIZE);lv_obj_add_flag(wheel,LV_OBJ_FLAG_CLICKABLE);c.controls[41]=wheel;
  lv_obj_add_flag(wheel,LV_OBJ_FLAG_OVERFLOW_VISIBLE);
  lv_obj_set_user_data(wheel,reinterpret_cast<void *>(index*256+41));
  for(auto event:{LV_EVENT_PRESSED,LV_EVENT_PRESSING,LV_EVENT_RELEASED})lv_obj_add_event_cb(wheel,light_wheel_event_,event,this);
  c.progress=lv_image_create(wheel);lv_obj_remove_flag(c.progress,LV_OBJ_FLAG_CLICKABLE);
  c.wheel_marker=panel(wheel,WHITE,255,LV_RADIUS_CIRCLE);lv_obj_set_size(c.wheel_marker,24,24);lv_obj_set_style_border_width(c.wheel_marker,3,0);lv_obj_set_style_border_color(c.wheel_marker,lv_color_hex(WHITE),0);
  auto *white=lv_slider_create(card);lv_obj_remove_style_all(white);lv_obj_set_pos(white,(width-152)/2,132);lv_obj_set_size(white,152,282);
  // Slider values run upward; Kelvin runs downward, from warm at the top to white below.
  lv_slider_set_range(white,0,1000);lv_obj_set_style_radius(white,42,LV_PART_MAIN);lv_obj_set_style_clip_corner(white,true,0);
  lv_obj_set_style_bg_color(white,lv_color_hex(0xFFA85F),LV_PART_MAIN);lv_obj_set_style_bg_grad_color(white,lv_color_hex(0xFFF9F2),LV_PART_MAIN);lv_obj_set_style_bg_grad_dir(white,LV_GRAD_DIR_VER,LV_PART_MAIN);lv_obj_set_style_bg_opa(white,255,LV_PART_MAIN);
  lv_obj_set_style_pad_top(white,22,LV_PART_MAIN);lv_obj_set_style_pad_bottom(white,22,LV_PART_MAIN);lv_obj_set_style_bg_opa(white,0,LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(white,255,LV_PART_KNOB);lv_obj_set_style_bg_color(white,lv_color_hex(0xFFFFFF),LV_PART_KNOB);lv_obj_set_style_radius(white,6,LV_PART_KNOB);
  lv_obj_set_style_pad_left(white,0,LV_PART_KNOB);lv_obj_set_style_pad_right(white,0,LV_PART_KNOB);lv_obj_set_style_pad_top(white,-54,LV_PART_KNOB);lv_obj_set_style_pad_bottom(white,-54,LV_PART_KNOB);
  c.values[44]=panel(white,0xADB5BB,255,2);lv_obj_set_size(c.values[44],76,4);lv_obj_set_pos(c.values[44],38,139);
  lv_obj_set_style_translate_y(c.values[44],-22,0);
  lv_obj_set_ext_click_area(white,16);bind(white,43,LV_EVENT_RELEASED);lv_obj_add_event_cb(white,light_temperature_event_,LV_EVENT_VALUE_CHANGED,this);
  lv_obj_set_y(wheel,158);
  auto *selector=panel(card,WHITE,24,36);lv_obj_set_pos(selector,(width-192)/2,442);lv_obj_set_size(selector,192,66);c.secondary=selector;
  for(int m=0;m<4;++m){
    auto *button=panel(selector,WHITE,m==0?255:0,LV_RADIUS_CIRCLE);lv_obj_set_size(button,56,56);lv_obj_set_pos(button,5+m*63,5);lv_obj_add_flag(button,LV_OBJ_FLAG_CLICKABLE);bind(button,20+m);
    if(m==3){auto *disc=panel(button,0xFFA85F,255,LV_RADIUS_CIRCLE);lv_obj_set_size(disc,34,34);lv_obj_set_style_bg_grad_color(disc,lv_color_hex(0xFFF9F2),0);lv_obj_set_style_bg_grad_dir(disc,LV_GRAD_DIR_VER,0);lv_obj_center(disc);c.values[20+m]=disc;}
    else{const auto *symbol=find_mdi_icon(m==0?"mdi:power":m==1?"mdi:brightness-6":"mdi:palette");
      auto *glyph=label(button,mdi_icons_,symbol?symbol->glyph:"",m==0?0x263D43:WHITE,0,0,44);lv_obj_center(glyph);c.values[20+m]=glyph;}
  }
  return true;
}
bool HabbitRuntime::refresh_light_detail_(DeviceControl &c){
  const bool es=header_.language=="es",available=favorite_available_(c.entity);
  const auto text=[&](const char *key){const auto *w=find_(c.entity,key);return w && w->fresh?w->state:std::string();};
  const auto number=[&](const char *key,float fallback){return parse_number<float>(text(key)).value_or(fallback);};
  const auto modes=text("supported_color_modes");const unsigned legacy=number("supported_features",0);
  const bool colored=mode(modes,"hs") || mode(modes,"xy") || mode(modes,"rgb") || mode(modes,"rgbw") || mode(modes,"rgbww") || (modes.empty() && (legacy&16));
  const bool white=mode(modes,"color_temp") || (modes.empty() && (legacy&2));
  const bool dimmer=colored || white || mode(modes,"brightness") || mode(modes,"white") || (modes.empty() && (legacy&1));
  if((c.light_mode==1 && !dimmer) || (c.light_mode==2 && !colored) || (c.light_mode==3 && !white))c.light_mode=0;
  const bool on=text("")=="on";const int brightness=std::clamp<int>(std::lround(number("brightness",on?255:0)*100/255),0,100);
  if(!c.wheel_dragging && (!c.color_pending_until || static_cast<int32_t>(millis()-c.color_pending_until)>=0)){c.color_pending_until=0;auto hs=text("hs_color");if(hs.size()>1 && hs.front()=='('){hs.front()='[';hs.back()=']';}JsonDocument doc;if(!deserializeJson(doc,hs) && doc.is<JsonArray>() && doc.size()>=2){c.hue=std::clamp(doc[0]|0.0f,0.0f,360.0f);c.saturation=std::clamp(doc[1]|100.0f,0.0f,100.0f);}}
  float kelvin=number("color_temp_kelvin",0);if(kelvin<=0){const float mired=number("color_temp",0);if(mired>0)kelvin=1000000.0f/mired;}
  lv_color_t color=lv_color_hsv_to_rgb(std::lround(c.hue)%360,std::lround(c.saturation),100);
  if(!colored || text("color_mode")=="color_temp")color=lv_color_hsv_to_rgb(40,std::clamp<int>((6500-kelvin)*65/4500,5,80),100);
  if(!on)color=lv_color_hex(WHITE);
  page_ui::text_if_changed(c.status,available?(on?(es?"Encendido":"On"):(es?"Apagado":"Off")):(es?"Sin conexión":"Unavailable"));
  refresh_device_power_(c,on,available,color);
  auto show=[&](lv_obj_t *obj,bool visible){lv_obj_update_flag(obj,LV_OBJ_FLAG_HIDDEN,!visible);};
  show(c.controls[1],c.light_mode==0);show(c.controls[40],c.light_mode==1);show(c.value,c.light_mode==1 && on);
  show(c.controls[41],c.light_mode==2 && colored);show(c.controls[43],c.light_mode==3 && white);
  if(!lv_obj_has_state(c.controls[40],LV_STATE_PRESSED))lv_slider_set_value(c.controls[40],on?brightness:0,LV_ANIM_OFF);
  lv_obj_set_style_bg_color(c.controls[40],color,LV_PART_INDICATOR);page_ui::text_if_changed(c.value,(std::to_string(brightness)+"%").c_str());
  if(c.light_mode==2 && colored && !c.wheel){
    c.wheel=std::make_unique<DeviceControl::Wheel>();const int count=WHEEL_SIZE*WHEEL_SIZE;c.wheel->pixels.resize(count*3);
    for(int y=0;y<WHEEL_SIZE;++y)for(int x=0;x<WHEEL_SIZE;++x){const float dx=x-(WHEEL_SIZE-1)/2.0f,dy=y-(WHEEL_SIZE-1)/2.0f,r=std::sqrt(dx*dx+dy*dy),radius=(WHEEL_SIZE-1)/2.0f;
      const int i=y*WHEEL_SIZE+x;if(r>radius){c.wheel->pixels[count*2+i]=0;continue;}
      const int hue=(static_cast<int>(std::atan2(dy,dx)*180/3.14159265f+450))%360;const uint32_t rgb=lv_color_to_u32(lv_color_hsv_to_rgb(hue,std::clamp<int>(std::lround(r/radius*100),0,100),100));
      const uint16_t pixel=((rgb>>19)&31)<<11 | ((rgb>>10)&63)<<5 | ((rgb>>3)&31);c.wheel->pixels[i*2]=pixel&255;c.wheel->pixels[i*2+1]=pixel>>8;c.wheel->pixels[count*2+i]=std::clamp<int>((radius-r)*255,0,255);
    }
    auto &d=c.wheel->descriptor;d.header.magic=LV_IMAGE_HEADER_MAGIC;d.header.cf=LV_COLOR_FORMAT_RGB565A8;d.header.w=WHEEL_SIZE;d.header.h=WHEEL_SIZE;d.header.stride=WHEEL_SIZE*2;d.data_size=c.wheel->pixels.size();d.data=c.wheel->pixels.data();lv_image_set_src(c.progress,&d);
  }
  marker(c.wheel_marker,c.hue,c.saturation);
  const float low=number("min_color_temp_kelvin",1000000.0f/std::max(1.0f,number("max_mireds",500))),high=number("max_color_temp_kelvin",1000000.0f/std::max(1.0f,number("min_mireds",153)));
  if(std::isfinite(low) && std::isfinite(high) && low>0 && high>low){c.white_min=low;c.white_max=high;}
  if(!lv_obj_has_state(c.controls[43],LV_STATE_PRESSED)){const float position=std::clamp((c.white_max-(kelvin>0?kelvin:c.white_min))/(c.white_max-c.white_min),0.0f,1.0f);lv_slider_set_value(c.controls[43],std::lround(position*1000),LV_ANIM_OFF);}
  lv_obj_set_y(c.values[44],20+std::lround(238*(1-lv_slider_get_value(c.controls[43])/1000.0f)));
  const int count=1+(dimmer?1:0)+(colored?1:0)+(white?1:0);lv_obj_set_width(c.secondary,count*63+3);lv_obj_set_x(c.secondary,(lv_obj_get_style_width(c.card,LV_PART_MAIN)-count*63-3)/2);int slot=0;
  for(int m=0;m<4;++m){const bool visible=m==0 || (m==1?dimmer:m==2?colored:white);show(c.controls[20+m],visible);if(visible)lv_obj_set_x(c.controls[20+m],5+slot++*63);lv_obj_set_style_bg_opa(c.controls[20+m],c.light_mode==m && m!=3?255:0,0);lv_obj_set_style_border_width(c.controls[20+m],m==3 && c.light_mode==3?2:0,0);lv_obj_set_style_border_color(c.controls[20+m],lv_color_hex(WHITE),0);lv_obj_set_style_text_color(c.values[20+m],lv_color_hex(c.light_mode==m?0x263D43:WHITE),0);}
  for(const auto &[code,obj]:c.controls)lv_obj_set_state(obj,LV_STATE_DISABLED,!available);
  return true;
}
bool HabbitRuntime::light_device_event_(DeviceControl &c,int code,lv_obj_t *target){
  if(code>=20 && code<=23){c.light_mode=code-20;refresh_light_detail_(c);return true;}
  if(!favorite_available_(c.entity))return true;
  if(code==1)call_homeassistant_service("light.toggle",{{"entity_id",c.entity}});
  if(code==40)call_homeassistant_service("light.turn_on",{{"entity_id",c.entity},{"brightness_pct",std::to_string(lv_slider_get_value(target))}});
  if(code==43){const int kelvin=std::lround(c.white_max-(c.white_max-c.white_min)*lv_slider_get_value(target)/1000.0f);call_homeassistant_service("light.turn_on",{{"entity_id",c.entity},{"color_temp_kelvin",std::to_string(kelvin)}});}
  return true;
}
void HabbitRuntime::light_temperature_event_(lv_event_t *event){
  auto *self=static_cast<HabbitRuntime *>(lv_event_get_user_data(event));auto *target=static_cast<lv_obj_t *>(lv_event_get_current_target(event));const auto index=reinterpret_cast<uintptr_t>(lv_obj_get_user_data(target))/256;
  if(!self->device_detail_visible_() || index>=self->device_controls_.size())return;
  auto &c=self->device_controls_[index];lv_obj_set_y(c.values[44],20+std::lround(238*(1-lv_slider_get_value(target)/1000.0f)));
}
void HabbitRuntime::light_wheel_event_(lv_event_t *event){
  auto *self=static_cast<HabbitRuntime *>(lv_event_get_user_data(event));auto *target=static_cast<lv_obj_t *>(lv_event_get_current_target(event));const auto index=reinterpret_cast<uintptr_t>(lv_obj_get_user_data(target))/256;
  if(!self->device_detail_visible_() || self->connection_screen_!=ConnectionScreen::ONLINE || index>=self->device_controls_.size() || lv_obj_has_state(target,LV_STATE_DISABLED))return;
  auto &c=self->device_controls_[index];lv_point_t p;auto *input=lv_indev_active();if(!input)return;lv_indev_get_point(input,&p);lv_area_t area;lv_obj_get_coords(target,&area);
  const float dx=p.x-area.x1-WHEEL_SIZE/2.0f,dy=p.y-area.y1-WHEEL_SIZE/2.0f,r=std::sqrt(dx*dx+dy*dy);
  if(lv_event_get_code(event)==LV_EVENT_PRESSED){c.wheel_dragging=r<=WHEEL_SIZE/2;if(!c.wheel_dragging)return;}
  if(!c.wheel_dragging)return;
  c.hue=std::fmod(std::atan2(dy,dx)*180/3.14159265f+450,360.0f);c.saturation=std::clamp(r/(WHEEL_SIZE/2)*100,0.0f,100.0f);c.color_pending_until=millis()+1500;marker(c.wheel_marker,c.hue,c.saturation);
  if(lv_event_get_code(event)==LV_EVENT_RELEASED){c.wheel_dragging=false;hs_action(c.entity,c.hue,c.saturation);}
}
void HabbitRuntime::refresh_device_name_(DeviceControl &c){
  if(!c.changed)return;
  const auto *name=find_(c.entity,"friendly_name");
  page_ui::text_if_changed(c.changed,name && name->fresh && !name->state.empty()?name->state.c_str():c.entity.c_str());
  if(lv_label_get_long_mode(c.changed)!=LV_LABEL_LONG_DOT)lv_label_set_long_mode(c.changed,LV_LABEL_LONG_DOT);
  lv_obj_set_height(c.changed,lv_font_get_line_height(offline_font_->get_lv_font()));
}
void HabbitRuntime::request_device_metadata_(const std::string &entity){
  static uint32_t next=0x44000000;const uint32_t id=++next,generation=device_detail_generation_;
  for(auto &c:device_controls_)if(c.entity==entity){c.metadata_pending=true;c.metadata_requested=millis();}
  device_metadata_calls_.push_back(id);auto *server=api::global_api_server;
  server->register_action_response_callback(id,[this,id,generation,entity](const api::ActionResponse &response){
    device_metadata_calls_.erase(std::remove(device_metadata_calls_.begin(),device_metadata_calls_.end(),id),device_metadata_calls_.end());cancel_timeout(id);
    if(generation!=device_detail_generation_ || !device_detail_visible_())return;
    for(auto &c:device_controls_)if(c.entity==entity){
      c.metadata_pending=false;
      if(response.is_success()){
        const auto data=response.get_json()["response"];const double stamp=data["last_updated"]|0.0;if(std::isfinite(stamp) && stamp>0 && stamp<4294967295.0)c.last_updated=stamp;
        if(c.domain=="humidifier"){
          const std::string tank=data["tank"]["entity_id"]|"",kind=data["tank"]["kind"]|"";
          const bool valid=tank.size()<=120 && (tank.rfind("binary_sensor.",0)==0 || tank.rfind("sensor.",0)==0) && tank.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_.")==std::string::npos && tank.find('.',tank.find('.')+1)==std::string::npos && (kind=="full" || kind=="empty" || kind=="level");
          c.tank_entity=valid?tank:"";c.tank_kind=valid?kind:"";if(valid)watch_(tank,"");
        }
      }
    }
    dirty_=true;
  });
  api::HomeassistantActionRequest call;call.service=StringRef("habbit_desk_pro.device_details");call.call_id=id;call.wants_response=true;call.data.init(1);auto &value=call.data.emplace_back();value.key=StringRef("entity_id");value.value=StringRef(entity);server->send_homeassistant_action(call);
  set_timeout(id,8000,[id](){api::global_api_server->handle_action_response(id,false,StringRef());});
}
void HabbitRuntime::cancel_device_metadata_(){++device_detail_generation_;auto calls=std::move(device_metadata_calls_);device_metadata_calls_.clear();for(auto id:calls)api::global_api_server->handle_action_response(id,false,StringRef());}
} // namespace esphome::habbit_runtime
