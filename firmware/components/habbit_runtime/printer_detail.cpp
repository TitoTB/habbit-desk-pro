#include "habbit_runtime.h"
#include "page_ui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <cctype>

namespace esphome::habbit_runtime {
using namespace page_ui;
namespace {
time_t printer_finish_time(const std::string &raw){
  if(raw.size()<19)return 0;
  std::string wall=raw.substr(0,19);wall[10]=' ';ESPTime time{};
  if(!ESPTime::strptime(wall,time) || !time.is_valid(false,false))return 0;
  const auto zone=raw.find_first_of("Z+-",19);
  if(zone==std::string::npos)time.recalc_timestamp_local();
  else{time.recalc_timestamp_utc(false);if(raw[zone]!='Z'){
    unsigned hours=0,minutes=0;if(sscanf(raw.c_str()+zone+1,"%2u:%2u",&hours,&minutes)!=2 || hours>23 || minutes>59)return 0;
    time.timestamp+=(raw[zone]=='+'?-1:1)*static_cast<int>(hours*3600+minutes*60);
  }}
  return time.timestamp;
}
std::string printer_duration(double seconds){
  const auto minutes=static_cast<unsigned long>(std::ceil(std::max(0.0,seconds)/60));
  if(minutes>=60)return std::to_string(minutes/60)+" h "+std::to_string(minutes%60)+" min";
  return std::to_string(minutes)+" min";
}
}

void HabbitRuntime::render_printer_detail_(DeviceControl &c,lv_obj_t *card,size_t index){
  const bool es=header_.language=="es",compact=lv_obj_get_style_width(card,LV_PART_MAIN)<1000;
  const int right=compact?250:380;
  const int content_width=compact?520:754,content_x=compact?24:right;
  auto *title_font=calendar_title_font_?calendar_title_font_:offline_font_;
  auto *state_font=small_text_font_?small_text_font_:offline_font_;
  const int header_width=right-72,title_y=44;
  lv_obj_set_pos(c.title,48,title_y);lv_obj_set_width(c.title,header_width);
  lv_obj_set_style_text_font(c.title,title_font->get_lv_font(),0);
  lv_obj_set_style_text_color(c.title,lv_color_hex(WHITE),0);
  lv_obj_set_height(c.title,lv_font_get_line_height(title_font->get_lv_font()));
  lv_label_set_text(c.title,detail_device_.printer_name.empty()?(es?"Impresora 3D":"3D printer"):detail_device_.printer_name.c_str());
  lv_obj_remove_flag(c.title,LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_pos(c.status,48,title_y+lv_font_get_line_height(title_font->get_lv_font())+8);lv_obj_set_width(c.status,header_width);
  lv_obj_set_style_text_align(c.status,LV_TEXT_ALIGN_LEFT,0);
  lv_obj_set_style_text_font(c.status,state_font->get_lv_font(),0);
  lv_obj_set_height(c.status,lv_font_get_line_height(state_font->get_lv_font()));
  lv_obj_set_style_text_color(c.status,lv_color_hex(WHITE),0);lv_obj_set_style_text_opa(c.status,178,0);
  lv_label_set_long_mode(c.status,LV_LABEL_LONG_DOT);lv_obj_add_flag(c.changed,LV_OBJ_FLAG_HIDDEN);
  c.values[110]=label(card,offline_font_,"",MUTED,right,150,compact?294:754,LV_TEXT_ALIGN_RIGHT);
  lv_label_set_long_mode(c.values[110],LV_LABEL_LONG_DOT);
  c.fields[110]="connection_entity";
  auto *printer_image=printer_detail_image_;
  if(printer_image){
    auto *picture=c.values[119]=lv_image_create(card);lv_image_set_src(picture,printer_image->get_lv_image_dsc());
    lv_image_set_pivot(picture,0,0);lv_image_set_scale(picture,compact?133:205);
    lv_obj_set_style_image_recolor(picture,lv_color_hex(0xFFFFFF),0);lv_obj_set_style_image_recolor_opa(picture,LV_OPA_COVER,0);
    lv_obj_remove_flag(picture,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_transform_pivot_x(picture,0,0);lv_obj_set_style_transform_pivot_y(picture,0,0);
  }
  for(int n=0;n<2;++n){
    const int row_height=compact?36:44;
    const int x=right,y=44+n*(row_height+6),width=compact?294:754;
    const int icon_size=compact?26:32,gap=compact?10:14,available_width=width-icon_size-gap;
    c.fields[111+n]=n==0?"bed_temperature_entity":"nozzle_temperature_entity";
    const int text_width=compact?(available_width*5+3)/4:available_width;
    const int text_height=lv_font_get_line_height(offline_font_->get_lv_font())*(compact?205:256)/256;
    auto *reading=c.values[111+n]=label(card,offline_font_,"0 °C",WHITE,x+available_width-text_width,y+(row_height-text_height)/2,text_width,LV_TEXT_ALIGN_RIGHT);
    lv_obj_set_height(reading,lv_font_get_line_height(offline_font_->get_lv_font()));
    lv_label_set_long_mode(reading,LV_LABEL_LONG_DOT);
    if(compact){
      lv_obj_set_style_transform_pivot_x(reading,LV_PCT(100),0);
      lv_obj_set_style_transform_pivot_y(reading,0,0);
      lv_obj_set_style_transform_scale(reading,205,0);
    }
    auto *temperature_font=load_mdi_font(icon_size);
    if(!temperature_font)temperature_font=mdi_icons_;
    const auto *glyph=find_mdi_icon(n==0?"mdi:square":"mdi:printer-3d-nozzle");
    c.values[115+n]=label(card,temperature_font,glyph?glyph->glyph:"",WHITE,x+width-icon_size,
        y+(row_height-lv_font_get_line_height(temperature_font->get_lv_font()))/2,icon_size);
  }
  const int button_width=compact?118:176,button_y=compact?400:209,button_height=compact?88:116;
  auto *icon_font=load_mdi_font(compact?48:64);
  for(int n=0;n<4;++n){
    const int code=120+n;
    auto *object=detail_panel(card,content_x+n*(button_width+16),button_y,button_width,button_height,10);
    lv_obj_add_flag(object,LV_OBJ_FLAG_CLICKABLE);lv_obj_set_user_data(object,reinterpret_cast<void *>(index*256+code));
    lv_obj_add_event_cb(object,device_control_event_,LV_EVENT_CLICKED,this);c.controls[code]=object;
    c.fields[code]=n==0?"power_entity":n==1?"pause_entity":n==2?"resume_entity":"stop_entity";
    const auto *glyph=find_mdi_icon(n==0?"mdi:power":n==1?"mdi:pause-circle-outline":n==2?"mdi:play-circle-outline":"mdi:stop-circle-outline");
    auto *symbol=label(object,icon_font?icon_font:mdi_icons_,glyph?glyph->glyph:"",WHITE,0,0,button_width);
    lv_obj_center(symbol);
  }
  const int progress_y=compact?516:353;
  c.progress=lv_bar_create(card);lv_obj_remove_style_all(c.progress);lv_obj_set_pos(c.progress,content_x,progress_y);lv_obj_set_size(c.progress,content_width,128);lv_bar_set_range(c.progress,0,100);
  for(auto part:{LV_PART_MAIN,LV_PART_INDICATOR}){lv_obj_set_style_bg_opa(c.progress,part==LV_PART_MAIN?60:105,part);lv_obj_set_style_radius(c.progress,18,part);}
  lv_obj_set_style_bg_color(c.progress,lv_color_hex(SURFACE_COLOR),LV_PART_MAIN);lv_obj_set_style_bg_color(c.progress,lv_color_hex(0x799F93),LV_PART_INDICATOR);
  c.value=label(card,assist_answer_font_,"--%",WHITE,content_x+24,progress_y+38,compact?140:176,LV_TEXT_ALIGN_LEFT);
  c.values[117]=label(card,offline_font_,es?"Tiempo restante":"Time remaining",MUTED,content_x+(compact?182:220),progress_y+20,compact?314:510,LV_TEXT_ALIGN_RIGHT);
  const int remaining_width=compact?393:510,remaining_right=content_x+content_width-24;
  c.values[113]=label(card,offline_font_,"--",WHITE,remaining_right-remaining_width,progress_y+66,remaining_width,LV_TEXT_ALIGN_RIGHT);
  lv_obj_set_height(c.values[113],lv_font_get_line_height(offline_font_->get_lv_font()));lv_label_set_long_mode(c.values[113],LV_LABEL_LONG_DOT);
  if(compact){
    lv_obj_set_style_transform_pivot_x(c.values[113],LV_PCT(100),0);lv_obj_set_style_transform_pivot_y(c.values[113],0,0);
    lv_obj_set_style_transform_scale(c.values[113],205,0);
  }
  c.values[114]=label(card,offline_font_,"",MUTED,content_x,compact?668:497,content_width,LV_TEXT_ALIGN_LEFT);
  lv_obj_set_height(c.values[114],lv_font_get_line_height(offline_font_->get_lv_font()));
  lv_label_set_long_mode(c.values[114],LV_LABEL_LONG_DOT);
  layout_printer_detail_(c,false);
}

void HabbitRuntime::layout_printer_detail_(DeviceControl &c,bool has_file){
  const bool compact=lv_obj_get_style_width(c.card,LV_PART_MAIN)<1000;
  const float image_width=280.0f*(compact?133:205)/256;
  const int image_x=std::lround(((compact?250:380)-image_width)/2);
  if(compact){
    const int image_y=144+std::lround(345.0f*(166-133)/512);
    if(c.values.count(119))lv_obj_set_pos(c.values[119],image_x,image_y);
    return;
  }
  // Center the visible composition between the temperature rows and the
  // card's bottom. Include the optional file line so it never gets clipped.
  const float image_height=345.0f*205/256;
  const float visible_height=345.0f;
  const int file_height=has_file?16+lv_font_get_line_height(offline_font_->get_lv_font()):0;
  const float content_y=138+(544-138-visible_height-file_height)/2;
  const int image_y=std::lround(content_y+(visible_height-image_height)/2);
  // Align with the visible, scaled illustration rather than its old 345px box.
  const int bottom=std::lround(image_y+image_height),progress_y=bottom-128;
  if(c.values.count(119))lv_obj_set_pos(c.values[119],image_x,image_y);
  for(int code=120;code<=123;++code)lv_obj_set_y(c.controls[code],progress_y-28-116);
  lv_obj_set_y(c.progress,progress_y);lv_obj_set_y(c.value,progress_y+38);
  lv_obj_set_y(c.values[117],progress_y+20);lv_obj_set_y(c.values[114],bottom+16);
}

bool HabbitRuntime::refresh_printer_detail_(DeviceControl &c){
  const bool es=header_.language=="es";
  auto binding=[&](const std::string &key){auto found=c.printer.find(key);return found!=c.printer.end()?found->second:std::string();};
  auto sensor=[&](const std::string &key){const auto *watch=find_(binding(key),"");return watch && watch->fresh && watch->state!="unknown" && watch->state!="unavailable" && watch->state!="None"?watch->state:std::string();};
  const std::string operation=sensor("state_entity");
  std::string state=operation;if(state.empty())state=sensor("connection_entity");
  if(state.empty()){const auto *watch=find_(c.entity,"");if(watch && watch->fresh)state=watch->state;}
  std::string state_key=state;std::transform(state_key.begin(),state_key.end(),state_key.begin(),[](unsigned char value){return std::tolower(value);});
  const auto first=state_key.find_first_not_of(" \t\r\n");state_key=first==std::string::npos?"":state_key.substr(first,state_key.find_last_not_of(" \t\r\n")-first+1);
  const auto power=sensor("power_entity");
  const bool powered_off=power=="off" || (power!="on" && (state_key=="off" || state_key=="apagada" || state_key=="apagado"));
  const bool powered_on=power=="on" || (!powered_off && (state_key=="on" || state_key=="encendida" || state_key=="encendido" ||
    state_key=="printing" || state_key=="paused" || state_key=="pausing" || state_key=="resuming" || state_key=="busy" ||
    state_key=="idle" || state_key=="ready" || state_key=="operational" || state_key=="complete" || state_key=="completed" ||
    state_key=="finished" || state_key.starts_with("printing ")));
  const lv_opa_t text_opacity=powered_off?LV_OPA_50:LV_OPA_COVER;
  text_if_changed(c.status,powered_off?(es?"Apagada":"Off"):powered_on?(es?"Encendida":"On"):(es?"Sin datos":"No data"));
  lv_obj_remove_flag(c.status,LV_OBJ_FLAG_HIDDEN);
  const std::string connection=sensor("connection_entity");lv_obj_update_flag(c.values[110],LV_OBJ_FLAG_HIDDEN,connection.empty() || connection==state);
  lv_label_set_text(c.values[110],(connection=="on"?(es?"Conectada":"Connected"):connection=="off"?(es?"Sin conexión":"Offline"):connection).c_str());
  for(int code=111;code<=112;++code){
    const auto key=c.fields[code],value=sensor(key);const auto *unit=find_(binding(key),"unit_of_measurement");
    const std::string caption=code==111?(es?"Tª Cama":"Bed temp."):(es?"Tª Extrusor":"Nozzle temp.");
    const auto numeric=parse_number<float>(value);
    const std::string unit_text=unit && unit->fresh && !unit->state.empty() && unit->state!="unknown" && unit->state!="unavailable" && unit->state!="None" && unit->state!="null"?unit->state:"°C";
    lv_label_set_text(c.values[code],(caption+"  "+(numeric && std::isfinite(*numeric)?value:"0")+" "+unit_text).c_str());
    lv_obj_set_style_text_opa(c.values[code],text_opacity,0);
    lv_obj_set_style_text_opa(c.values[code+4],text_opacity,0);
  }
  for(int code=120;code<=123;++code){const auto entity=binding(c.fields[code]);const auto *watch=find_(entity,"");const bool available=!entity.empty() && watch && watch->fresh && watch->state!="unavailable" && (code!=120 || watch->state=="on" || watch->state=="off");lv_obj_set_state(c.controls[code],LV_STATE_DISABLED,!available);lv_obj_set_style_opa(c.controls[code],available?(code==120 && watch->state=="off"?160:255):80,0);}
  const auto progress=parse_number<float>(sensor("progress_entity"));const bool valid=progress && std::isfinite(*progress);
  const int percent=valid?std::lround(std::clamp(*progress,0.0f,100.0f)):0;lv_bar_set_value(c.progress,percent,LV_ANIM_OFF);
  lv_label_set_text(c.value,(valid?std::to_string(percent)+"%":"--%").c_str());
  const bool active=!powered_off && (state_key=="printing" || state_key=="paused" || state_key=="pausing" || state_key=="resuming" || state_key=="busy" || (state_key=="on" && !operation.empty()) || state_key.starts_with("printing ") || (state_key.empty() && valid && percent>0 && percent<100));
  lv_obj_update_flag(c.values[117],LV_OBJ_FLAG_HIDDEN,!active);
  const bool compact=lv_obj_get_style_width(c.card,LV_PART_MAIN)<1000;
  const auto file=sensor("file_entity");layout_printer_detail_(c,!file.empty());
  const int message_height=lv_font_get_line_height(offline_font_->get_lv_font())*(compact?205:256)/256;
  lv_obj_set_y(c.values[113],lv_obj_get_style_y(c.progress,LV_PART_MAIN)+(active?66:(128-message_height)/2));
  for(auto *text:{c.value,c.values[113],c.values[117]})lv_obj_set_style_text_opa(text,text_opacity,0);
  std::string remaining=active?"--":(es?"Ninguna impresión en curso":"No print in progress");
  if(active){
    const auto raw=sensor("finish_entity");const auto finish=printer_finish_time(raw);const auto now=header_clock_?header_clock_->now():ESPTime();
    if(finish && now.is_valid())remaining=printer_duration(std::difftime(finish,now.timestamp));
    else if(const auto numeric=parse_number<float>(raw);numeric && std::isfinite(*numeric)){
      const auto *unit=find_(binding("finish_entity"),"unit_of_measurement");const auto name=unit && unit->fresh?unit->state:std::string();
      if(name=="s" || name=="sec" || name=="seconds")remaining=printer_duration(*numeric);
      else if(name=="min" || name=="minutes")remaining=printer_duration(*numeric*60);
      else if(name=="h" || name=="hours")remaining=printer_duration(*numeric*3600);
    }
  }
  lv_label_set_text(c.values[113],remaining.c_str());
  lv_label_set_text(c.values[114],file.c_str());lv_obj_update_flag(c.values[114],LV_OBJ_FLAG_HIDDEN,file.empty());
  return true;
}
}
