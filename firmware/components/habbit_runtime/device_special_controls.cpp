#include "habbit_runtime.h"
#include "page_ui.h"
#include "mdi_icons.h"
#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <tuple>

namespace esphome::habbit_runtime {
using namespace page_ui;
namespace {
std::vector<std::string> options(const std::string &text) {
  std::vector<std::string> result;
  JsonDocument doc;
  if (!deserializeJson(doc,text) && doc.is<JsonArray>()) {
    for (JsonVariant value:doc.as<JsonArray>()) if(value.is<const char *>())result.push_back(value.as<std::string>());
    return result;
  }
  // ESPHome forwards Python's str(attribute), including StrEnum reprs such as
  // [<ColorMode.RGB: 'rgb'>], not necessarily JSON. Keep the quoted values.
  for(size_t i=0;i<text.size();++i) {
    if(text[i]!='\'' && text[i]!='"')continue;
    const char quote=text[i];std::string value;bool closed=false;
    for(++i;i<text.size();++i) {
      if(text[i]=='\\' && i+1<text.size())value+=text[++i];
      else if(text[i]==quote){closed=true;break;}
      else value+=text[i];
    }
    if(closed)result.push_back(value);
  }
  return result;
}
std::string degrees(float value) { char out[32];std::snprintf(out,sizeof(out),"%.1f",static_cast<double>(value));return out; }

}

bool HabbitRuntime::render_special_device_(DeviceControl &c,lv_obj_t *card,size_t index) {
  const bool es=header_.language=="es";const int card_width=lv_obj_get_style_width(card,LV_PART_MAIN),center=card_width/2;
  const auto &printer_widget=widget_layout_.printer;
  const auto printer_entity=!printer_widget.device_entity.empty()?printer_widget.device_entity:!favorites_.printer.empty()?favorites_.printer:printer_widget.entity;
  const bool printer=detail_device_.printer_enabled || (!printer_entity.empty() && c.entity==printer_entity);
  const bool light=c.domain=="light" && !printer,climate=c.domain=="climate" && !printer,humidity=c.domain=="humidifier" && !printer;
  if(c.domain=="vacuum" && !printer){
    c.special=true;c.card=card;
    const auto first=std::find_if(detail_device_.entities.begin(),detail_device_.entities.end(),[](const auto &entity){return entity.rfind("vacuum.",0)==0;});
    if(c.entity==detail_device_.entity || (first!=detail_device_.entities.end() && c.entity==*first))c.vacuum=detail_device_.vacuum;
    const auto &widget=widget_layout_.vacuum;
    if(c.entity==widget.entity)for(const auto &[key,entity]:std::map<std::string,std::string>{{"progress_entity",widget.progress_entity},{"room_entity",widget.room_entity},{"elapsed_entity",widget.elapsed_entity}})
      if(!c.vacuum.count(key) && !entity.empty())c.vacuum[key]=entity;
    render_vacuum_detail_(c,card,index);return true;
  }
  if(c.domain=="fan" && !printer){c.special=true;c.card=card;render_fan_detail_(c,card,index);return true;}
  if(!light && !climate && !humidity && !printer)return false;
  c.special=true;c.printer_enabled=printer;c.card=card;
  auto bind=[&](lv_obj_t *object,int code,lv_event_code_t event=LV_EVENT_CLICKED){
    lv_obj_set_user_data(object,reinterpret_cast<void *>(index*256+code));
    lv_obj_add_event_cb(object,device_control_event_,event,this);c.controls[code]=object;
  };
  auto button=[&](const std::string &caption,int code,int x,int y,int width=160,uint32_t color=0x203E48){
    auto *object=detail_panel(card,x,y,width,58,29);
    lv_obj_set_style_bg_color(object,lv_color_hex(color),0);lv_obj_set_style_bg_opa(object,150,0);
    // Keep a small finger movement from turning a tap into a parent scroll.
    lv_obj_add_flag(object,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(object,LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_remove_flag(object,LV_OBJ_FLAG_SCROLL_CHAIN);
    // Mode buttons have 12 px gaps: 6 px expands their target without overlap.
    lv_obj_set_ext_click_area(object,6);
    lv_obj_set_style_bg_color(object,lv_color_hex(WHITE),LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(object,55,LV_STATE_PRESSED);
    bind(object,code);
    auto *text=label(object,offline_font_,caption.c_str(),WHITE,0,0,width);lv_obj_center(text);
    return object;
  };
  if(light)return render_light_detail_(c,card,index);
  if(climate || humidity) {
    const int top=0;
    lv_obj_add_flag(c.status,LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_pos(c.changed,center-150,190);lv_obj_set_width(c.changed,300);
    c.values[34]=label(card,assist_answer_font_,"--",WHITE,center-280,54+top,260);
    c.values[35]=label(card,assist_answer_font_,"--",WHITE,center+20,54+top,260);
    lv_label_set_long_mode(c.values[35],LV_LABEL_LONG_DOT);lv_obj_set_height(c.values[35],lv_font_get_line_height(assist_answer_font_->get_lv_font()));
    label(card,offline_font_,humidity?(es?"Humedad":"Humidity"):(es?"Temperatura":"Temperature"),MUTED,center-280,14+top,260);
    c.values[37]=label(card,offline_font_,humidity?(es?"Depósito":"Tank"):(es?"Humedad":"Humidity"),MUTED,center+20,14+top,260);
    c.dial=lv_arc_create(card);lv_obj_remove_style_all(c.dial);lv_obj_set_pos(c.dial,center-165,110+top);lv_obj_set_size(c.dial,330,330);
    lv_arc_set_rotation(c.dial,135);lv_arc_set_bg_angles(c.dial,0,270);
    for(auto part:{LV_PART_MAIN,LV_PART_INDICATOR}){lv_obj_set_style_arc_width(c.dial,24,part);lv_obj_set_style_arc_rounded(c.dial,true,part);}
    lv_obj_set_style_arc_color(c.dial,lv_color_hex(0x31414A),LV_PART_MAIN);
    lv_obj_set_style_bg_color(c.dial,lv_color_hex(WHITE),LV_PART_KNOB);lv_obj_set_style_bg_opa(c.dial,LV_OPA_COVER,LV_PART_KNOB);lv_obj_set_style_pad_all(c.dial,5,LV_PART_KNOB);lv_obj_set_style_border_width(c.dial,5,LV_PART_KNOB);lv_obj_set_style_radius(c.dial,LV_RADIUS_CIRCLE,LV_PART_KNOB);bind(c.dial,30,LV_EVENT_RELEASED);
    c.secondary=label(card,offline_font_,"",ACCENT,center-150,176+top,300);lv_obj_add_flag(c.secondary,LV_OBJ_FLAG_HIDDEN);
    c.value=label(card,assist_answer_font_,"--",WHITE,center-63,230+top,LV_SIZE_CONTENT);
    lv_label_set_long_mode(c.value,LV_LABEL_LONG_CLIP);lv_obj_set_style_transform_pivot_x(c.value,0,0);lv_obj_set_style_transform_pivot_y(c.value,0,0);
    c.values[38]=label(card,offline_font_,"",WHITE,center+27,283+top,65,LV_TEXT_ALIGN_LEFT);
    c.values[39]=label(card,offline_font_,"",WHITE,center+27,230+top,65,LV_TEXT_ALIGN_LEFT);
    button("-",31,center-68,374+top,56);button("+",32,center+12,374+top,56);
    for(int code:{31,32}){lv_obj_set_size(c.controls[code],56,56);lv_obj_set_style_radius(c.controls[code],28,0);lv_obj_set_style_bg_opa(c.controls[code],0,0);lv_obj_set_style_border_color(c.controls[code],lv_color_hex(WHITE),0);lv_obj_set_style_border_opa(c.controls[code],130,0);lv_obj_center(lv_obj_get_child(c.controls[code],0));}
    auto *high=lv_arc_create(card);lv_obj_remove_style_all(high);lv_obj_set_pos(high,center-138,137+top);lv_obj_set_size(high,276,276);
    lv_arc_set_rotation(high,135);lv_arc_set_bg_angles(high,0,270);lv_obj_set_style_arc_width(high,12,LV_PART_MAIN);lv_obj_set_style_arc_width(high,12,LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(high,lv_color_hex(0x2A414A),LV_PART_MAIN);lv_obj_set_style_arc_color(high,lv_color_hex(0x8AB9E7),LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(high,LV_OPA_COVER,LV_PART_KNOB);lv_obj_set_style_bg_color(high,lv_color_hex(WHITE),LV_PART_KNOB);lv_obj_set_style_pad_all(high,4,LV_PART_KNOB);bind(high,33,LV_EVENT_RELEASED);
    // Arcs must not intercept taps on the +/- buttons inside their bounds,
    // including when the second (range) arc is visible.
    for(auto *arc:{c.dial,high}){lv_obj_add_flag(arc,LV_OBJ_FLAG_ADV_HITTEST);lv_obj_add_flag(arc,LV_OBJ_FLAG_PRESS_LOCK);}
    for(int code:{31,32}){
      lv_obj_set_ext_click_area(c.controls[code],10);
      lv_obj_move_foreground(c.controls[code]);
    }
    const std::vector<std::tuple<std::string,std::string,std::string>> modes=humidity?
      std::vector<std::tuple<std::string,std::string,std::string>>{{"on",es?"Encender":"On","mdi:water-percent"},{"auto","Auto","mdi:autorenew"},{"off",es?"Apagar":"Off","mdi:power"}}:
      std::vector<std::tuple<std::string,std::string,std::string>>{{"heat",es?"Calor":"Heat","mdi:fire"},{"cool",es?"Frío":"Cool","mdi:snowflake"},{"auto","Auto","mdi:autorenew"},{"off",es?"Apagar":"Off","mdi:power"},{"heat_cool",es?"Calor / frío":"Heat / cool","mdi:thermostat"},{"dry",es?"Seco":"Dry","mdi:water-percent"},{"fan_only",es?"Ventilador":"Fan","mdi:fan"}};
    for(const auto &[mode,caption,icon]:modes){
      const int code=80+c.commands.size();auto *object=button("",code,0,448+top,148);lv_obj_set_height(object,72);lv_obj_set_style_radius(object,20,0);
      lv_obj_delete(lv_obj_get_child(object,0));
      if(const auto *glyph=find_mdi_icon(icon)){auto *mode_font=load_mdi_font(48);c.values[code]=label(object,mode_font?mode_font:mdi_icons_,glyph->glyph,WHITE,0,0,52);lv_obj_set_style_transform_pivot_x(c.values[code],LV_PCT(50),0);lv_obj_set_style_transform_pivot_y(c.values[code],LV_PCT(50),0);lv_obj_center(c.values[code]);}
      c.commands[code]=mode;c.fields[code]="hvac_mode";
    }
    return true;
  }
  c.printer=detail_device_.printer;
  auto fallback=[&](const char *key,const std::string &entity){if(!c.printer.count(key) && !entity.empty())c.printer[key]=entity;};
  if(c.entity==printer_entity){fallback("state_entity",printer_widget.entity);fallback("progress_entity",printer_widget.progress_entity);fallback("file_entity",printer_widget.file_entity);fallback("finish_entity",printer_widget.finish_entity);}
  if(c.domain=="switch" || c.domain=="input_boolean")fallback("power_entity",c.entity);
  render_printer_detail_(c,card,index);
  return true;
}

bool HabbitRuntime::refresh_special_device_(DeviceControl &c) {
  if(!c.special)return false;
  if(c.domain=="vacuum" && !c.printer_enabled)return refresh_vacuum_detail_(c);
  if(c.domain=="fan" && !c.printer_enabled)return refresh_fan_detail_(c);
  const bool es=header_.language=="es",available=favorite_available_(c.entity);
  const auto number=[&](const std::string &attribute)->optional<float>{const auto *watch=find_(c.entity,attribute);if(!watch || !watch->fresh)return {};auto value=parse_number<float>(watch->state);return value && std::isfinite(*value)?value:optional<float>();};
  const auto text=[&](const std::string &attribute){const auto *watch=find_(c.entity,attribute);return watch && watch->fresh?watch->state:std::string();};
  const auto show=[&](int code,bool visible){if(c.controls.count(code)){lv_obj_update_flag(c.controls[code],LV_OBJ_FLAG_HIDDEN,!visible);lv_obj_set_state(c.controls[code],LV_STATE_DISABLED,!available);}if(c.values.count(code))lv_obj_update_flag(c.values[code],LV_OBJ_FLAG_HIDDEN,!visible);};
  const auto list=options(text(c.domain=="light"?"supported_color_modes":c.domain=="humidifier"?"available_modes":"hvac_modes"));
  const auto has=[&](const char *mode){return std::find(list.begin(),list.end(),mode)!=list.end();};
  const std::string state=text("");
  if(c.domain=="light" && !c.printer_enabled)return refresh_light_detail_(c);
  if(c.domain=="humidifier" && !c.printer_enabled){
    constexpr uint32_t color=0x67ACD9;
    const int center=lv_obj_get_style_width(c.card,LV_PART_MAIN)/2;
    const auto target=number("humidity"),current=number("current_humidity");
    const int low=std::clamp(static_cast<int>(std::ceil(number("min_humidity").value_or(0))),0,100),high=std::clamp(static_cast<int>(std::floor(number("max_humidity").value_or(100))),0,100);
    const bool adjustable=available && target && low<high;
    lv_obj_set_style_arc_color(c.dial,lv_color_hex(color),LV_PART_INDICATOR);lv_obj_set_style_border_color(c.dial,lv_color_hex(color),LV_PART_KNOB);lv_obj_set_style_opa(c.dial,state=="off"?115:255,0);
    if(low<high)lv_arc_set_range(c.dial,low,high);
    if(target && low<high && !lv_obj_has_state(c.dial,LV_STATE_PRESSED))lv_arc_set_value(c.dial,std::clamp(static_cast<int>(std::lround(*target)),low,high));
    lv_obj_add_flag(c.controls[33],LV_OBJ_FLAG_HIDDEN);
    for(int code:{30,31,32})lv_obj_set_state(c.controls[code],LV_STATE_DISABLED,!adjustable);
    lv_obj_add_flag(c.values[38],LV_OBJ_FLAG_HIDDEN);lv_obj_update_flag(c.values[39],LV_OBJ_FLAG_HIDDEN,!target);
    lv_obj_set_style_transform_scale(c.value,target?448:256,0);page_ui::text_if_changed(c.value,target?std::to_string(static_cast<int>(std::lround(*target))).c_str():"--");page_ui::text_if_changed(c.values[39],"%");
    lv_obj_update_layout(c.value);lv_obj_update_layout(c.values[39]);
    const float scale=target?1.75f:1.0f;
    const int whole_width=std::lround(lv_obj_get_width(c.value)*scale),value_height=std::lround(lv_obj_get_height(c.value)*scale);
    lv_point_t unit_size{};lv_text_get_size(&unit_size,"%",offline_font_->get_lv_font(),0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
    const int unit_width=target?unit_size.x:0;
    const int name_height=lv_font_get_line_height(offline_font_->get_lv_font()),unit_height=name_height;
    const int name_y=275-(name_height+10+value_height)/2,value_y=name_y+name_height+10;
    const int left=center-(whole_width+(target?unit_width+2:0))/2;
    lv_obj_set_pos(c.changed,center-150,name_y);
    lv_obj_set_pos(c.value,left,value_y);lv_obj_set_pos(c.values[39],left+whole_width+2,value_y+(value_height-unit_height)/2);
    auto current_text=current?degrees(*current):std::string();if(current_text.ends_with(".0"))current_text.resize(current_text.size()-2);if(es)std::replace(current_text.begin(),current_text.end(),'.',',');page_ui::text_if_changed(c.values[34],current?(current_text+"%").c_str():"--");
    std::string automatic;for(const auto &mode:list){auto key=mode;std::transform(key.begin(),key.end(),key.begin(),[](unsigned char value){return std::tolower(value);});if(key=="auto" || key=="automatic"){automatic=mode;break;}}
    c.commands[81]=automatic;
    const bool auto_selected=state=="on" && !automatic.empty() && text("mode")==automatic;const int count=automatic.empty()?2:3,left_buttons=(center*2-(count*148+(count-1)*12))/2;
    int slot=0;for(int code=80;code<=82;++code){const bool visible=code!=81 || !automatic.empty();show(code,visible);if(visible)lv_obj_set_pos(c.controls[code],left_buttons+slot++*160,448);const bool selected=code==82?state=="off":code==81?auto_selected:state=="on" && !auto_selected;lv_obj_set_style_bg_opa(c.controls[code],selected?100:75,0);lv_obj_set_style_bg_color(c.controls[code],lv_color_hex(selected?color:0x203E48),0);lv_obj_set_style_border_color(c.controls[code],lv_color_hex(color),0);lv_obj_set_style_border_opa(c.controls[code],selected?110:0,0);}
    if(!c.metadata_pending && (!c.metadata_requested || millis()-c.metadata_requested>=60000))request_device_metadata_(c.entity);
    const auto *tank=find_(c.tank_entity,"");
    const char *tank_status="--";
    if(tank && tank->fresh){
      if((c.tank_kind=="full" || c.tank_kind=="empty") && (tank->state=="on" || tank->state=="off"))
        tank_status=tank->state=="off"?"OK":c.tank_kind=="full"?(es?"Lleno":"Full"):(es?"Vacío":"Empty");
      else if(c.tank_kind=="level"){
        const auto level=parse_number<float>(tank->state);
        if(level && std::isfinite(*level) && *level>=0 && *level<=100)tank_status=*level>=100?(es?"Lleno":"Full"):"OK";
      }
    }
    page_ui::text_if_changed(c.values[35],tank_status);
    return true;
  }
  if(c.domain=="climate" && !c.printer_enabled) {
    const int width=lv_obj_get_style_width(c.card,LV_PART_MAIN),center=width/2;
    const bool pending=c.climate_pending.waiting(available,millis());
    const auto &display_mode=pending?c.climate_pending.mode:state;
    const auto format=[&](float v){auto out=degrees(v);if(es)std::replace(out.begin(),out.end(),'.',',');return out;};
    const bool range=state=="heat_cool";const unsigned features=number("supported_features").value_or(0);
    const bool can_set=range?(features&2):((features&1) || (text("supported_features").empty() && number("temperature").has_value()));
    const float low=number("min_temp").value_or(7),high=number("max_temp").value_or(35);
    const float step=number("target_temp_step").value_or(.5f);const float scale=step>0?1/step:2;
    const auto target=number(range?"target_temp_low":"temperature"),upper=number("target_temp_high"),current=number("current_temperature");
    std::string suffix=text("temperature_unit");if(suffix.empty())suffix="°";
    const auto action=text("hvac_action");
    if(display_mode=="cool")c.climate_cooling=true;
    else if(display_mode=="heat")c.climate_cooling=false;
    else if(action=="cooling")c.climate_cooling=true;
    else if(action=="heating")c.climate_cooling=false;
    else if(c.climate_type=="cooling")c.climate_cooling=true;
    else if(c.climate_type=="heating")c.climate_cooling=false;
    else if(has("cool"))c.climate_cooling=true;
    else if(has("heat"))c.climate_cooling=false;
    if(state=="heat" || state=="cool" || action=="heating" || action=="cooling" || c.climate_type!="auto" || has("heat") || has("cool"))c.climate_orientation_known=true;
    const uint32_t color=!c.climate_orientation_known?MUTED:c.climate_cooling?0x67ACD9:0xDD6462;
    const int top=0;
    lv_obj_set_style_arc_color(c.dial,lv_color_hex(color),LV_PART_INDICATOR);lv_obj_set_style_opa(c.dial,display_mode=="off"?115:255,0);lv_obj_set_style_border_color(c.dial,lv_color_hex(color),LV_PART_KNOB);
    if(low<high)for(int code:{30,33})lv_arc_set_range(c.controls[code],0,std::max(1,static_cast<int>(std::floor((high-low)*scale+.001f))));
    if(target && !lv_obj_has_state(c.dial,LV_STATE_PRESSED))lv_arc_set_value(c.dial,std::lround((*target-low)*scale));
    if(upper && !lv_obj_has_state(c.controls[33],LV_STATE_PRESSED))lv_arc_set_value(c.controls[33],std::lround((*upper-low)*scale));
    lv_obj_update_flag(c.controls[33],LV_OBJ_FLAG_HIDDEN,!range);
    for(int code:{30,31,32,33})lv_obj_set_state(c.controls[code],LV_STATE_DISABLED,!available || !can_set || !target || (code==33 && !upper));
    lv_obj_set_style_transform_scale(c.value,range?256:448,0);
    if(target && !range){
      const auto number=format(*target);const auto separator=number.find(es?',':'.');
      page_ui::text_if_changed(c.value,number.substr(0,separator).c_str());page_ui::text_if_changed(c.values[38],separator==std::string::npos?"":number.substr(separator).c_str());page_ui::text_if_changed(c.values[39],suffix.c_str());
      lv_obj_update_layout(c.value);const int whole_width=std::lround(lv_obj_get_width(c.value)*1.75f),left=center-(whole_width+48)/2;
      lv_obj_set_pos(c.value,left,230+top);lv_obj_set_pos(c.values[38],left+whole_width+2,283+top);lv_obj_set_pos(c.values[39],left+whole_width+2,230+top);
    }else{
      page_ui::text_if_changed(c.value,target?(format(*target)+(upper?"–"+format(*upper):"")+suffix).c_str():"--");lv_obj_update_layout(c.value);lv_obj_set_pos(c.value,center-lv_obj_get_width(c.value)/2,230+top);
    }
    lv_obj_update_flag(c.values[38],LV_OBJ_FLAG_HIDDEN,range || !target);lv_obj_update_flag(c.values[39],LV_OBJ_FLAG_HIDDEN,range || !target);
    page_ui::text_if_changed(c.values[34],(current?format(*current)+suffix:"--").c_str());
    const auto humidity=number("current_humidity");const auto fan=text("fan_mode");
    const bool has_fan=!options(text("fan_modes")).empty() || (!fan.empty() && fan!="None" && fan!="unknown" && fan!="unavailable");
    const bool air_conditioner=c.climate_type=="cooling" || (c.climate_type=="auto" && has("cool"));
    const bool show_fan=has_fan && (air_conditioner || !humidity);
    page_ui::text_if_changed(c.values[37],show_fan?(air_conditioner?(es?"Velocidad":"Speed"):(es?"Ventilador":"Fan")):(es?"Humedad":"Humidity"));
    if(show_fan){
      std::string key=fan;std::transform(key.begin(),key.end(),key.begin(),[](unsigned char value){return std::toupper(value);});
      const std::map<std::string,std::pair<const char *,const char *>> names{{"LOW",{"Baja","Low"}},{"MEDIUM",{"Media","Medium"}},{"HIGH",{"Alta","High"}},{"AUTO",{"Auto","Auto"}},{"QUIET",{"Silencioso","Quiet"}},{"SILENT",{"Silencioso","Silent"}},{"TURBO",{"Turbo","Turbo"}}};
      const std::string caption=fan.empty() || fan=="None" || fan=="unknown" || fan=="unavailable"?"--":names.count(key)?(es?names.at(key).first:names.at(key).second):fan;
      page_ui::text_if_changed(c.values[35],caption.c_str());
    }else page_ui::text_if_changed(c.values[35],(humidity?format(*humidity)+"%":"--").c_str());
    const std::map<std::string,std::string> mode_names{{"off",es?"Apagado":"Off"},{"heat",es?"Calefacción":"Heating"},{"cool",es?"Refrigeración":"Cooling"},{"heat_cool",es?"Calor / frío":"Heat / cool"},{"auto",es?"Automático":"Auto"},{"dry",es?"Deshumidificar":"Dry"},{"fan_only",es?"Ventilación":"Fan"}};
    page_ui::text_if_changed(c.secondary,mode_names.count(state)?mode_names.at(state).c_str():state.c_str());lv_obj_set_style_text_color(c.secondary,lv_color_hex(color),0);
    const std::map<std::string,std::string> captions{{"off","Apagado"},{"heat","Calor"},{"cool","Frío"},{"heat_cool","Calor / frío"},{"auto","Auto"},{"dry","Deshumidificando"},{"fan_only","Ventilación"},{"heating","Calentando"},{"cooling","Enfriando"},{"idle","En espera"}};
    const auto status=!action.empty()?action:state;
    page_ui::text_if_changed(c.status,available?(es && captions.count(status)?captions.at(status):status).c_str():(es?"Sin conexión":"Unavailable"));
    const std::string primary_mode=c.climate_type=="heating"?"heat":c.climate_type=="cooling"?"cool":has("cool")?"cool":"heat";
    const auto visible_mode=[&](const std::string &mode){return has(mode.c_str()) && (mode==primary_mode || mode=="auto" || mode=="off");};
    int count=0;for(const auto &[code,mode]:c.commands)if(visible_mode(mode))++count;
    const int columns=3;
    int slot=0;
    for(const auto &[code,mode]:c.commands){const bool visible=visible_mode(mode),selected=display_mode==mode;show(code,visible);if(visible){const int row=slot/columns,in_row=std::min(columns,count-row*columns),left=(width-(in_row*148+(in_row-1)*12))/2;lv_obj_set_pos(c.controls[code],left+(slot%columns)*160,448+top+row*84);++slot;}lv_obj_set_style_bg_opa(c.controls[code],selected?100:75,0);lv_obj_set_style_bg_color(c.controls[code],lv_color_hex(selected?color:0x203E48),0);lv_obj_set_style_border_color(c.controls[code],lv_color_hex(color),0);lv_obj_set_style_border_opa(c.controls[code],selected?(pending?70:110):0,0);}
    return true;
  }
  return refresh_printer_detail_(c);
}

bool HabbitRuntime::special_device_event_(DeviceControl &c,int code,lv_obj_t *target) {
  const auto number=[&](const char *attr,float fallback){
    const auto *watch=find_(c.entity,attr);
    if(!watch || !watch->fresh)return fallback;
    const float value=parse_number<float>(watch->state).value_or(NAN);
    return std::isfinite(value)?value:fallback;
  };
  if(c.domain=="vacuum" && !c.printer_enabled)return vacuum_device_event_(c,code);
  if(c.domain=="fan" && !c.printer_enabled)return fan_device_event_(c,code,target);
  if(c.domain=="light" && !c.printer_enabled)return light_device_event_(c,code,target);
  if(c.domain=="humidifier" && !c.printer_enabled){
    if(!favorite_available_(c.entity))return true;
    if(code==80 || code==82)call_homeassistant_service(code==80?"humidifier.turn_on":"humidifier.turn_off",{{"entity_id",c.entity}});
    else if(code==81 && !c.commands[81].empty()){
      call_homeassistant_service("humidifier.turn_on",{{"entity_id",c.entity}});
      call_homeassistant_service("humidifier.set_mode",{{"entity_id",c.entity},{"mode",c.commands[81]}});
    }else if(code==30 || code==31 || code==32){
      const auto *watch=find_(c.entity,"humidity");const auto value=watch && watch->fresh?parse_number<float>(watch->state):optional<float>();
      const int low=std::clamp(static_cast<int>(std::ceil(number("min_humidity",0))),0,100),high=std::clamp(static_cast<int>(std::floor(number("max_humidity",100))),0,100);
      if(!value || !std::isfinite(*value) || low>=high)return true;
      const int next=code==30?lv_arc_get_value(target):std::lround(*value)+(code==31?-1:1);
      call_homeassistant_service("humidifier.set_humidity",{{"entity_id",c.entity},{"humidity",std::to_string(std::clamp(next,low,high))}});
    }
    return true;
  }
  if(c.domain=="climate" && !c.printer_enabled) {
    if(!favorite_available_(c.entity))return true;
    if(code>=80 && code<100 && c.commands.count(code)){
      const auto &mode=c.commands[code];const auto *state=find_(c.entity,"");
      if(!c.climate_pending.active && state && state->state==mode)return true;
      if(!c.climate_pending.request(mode,millis()))return true;
      dirty_=true;
      call_homeassistant_service("climate.set_hvac_mode",{{"entity_id",c.entity},{"hvac_mode",mode}});
    }
    else if(code>=100 && code<=102) {
      char value[192];lv_dropdown_get_selected_str(target,value,sizeof(value));const auto field=c.fields[code];
      call_homeassistant_service("climate.set_"+field,{{"entity_id",c.entity},{field,value}});
    } else if(code==30 || code==31 || code==32 || code==33) {
      const auto *state=find_(c.entity,"");const bool range=state && state->state=="heat_cool";
      const float step=std::max(.1f,number("target_temp_step",.5f)),low=number("min_temp",7),high=number("max_temp",35);
      float value=code==30 || code==33?low+lv_arc_get_value(target)*step:number(range?"target_temp_low":"temperature",low)+(code==31?-step:step);
      if(low>=high)return true;
      value=std::clamp(low+std::round((value-low)/step)*step,low,high);
      if(range){float a=number("target_temp_low",low),b=number("target_temp_high",high);if(code==33)b=std::max(a,value);else a=std::min(b,value);
        call_homeassistant_service("climate.set_temperature",{{"entity_id",c.entity},{"target_temp_low",std::to_string(a)},{"target_temp_high",std::to_string(b)}});
      }else call_homeassistant_service("climate.set_temperature",{{"entity_id",c.entity},{"temperature",std::to_string(value)}});
    }
    return true;
  }
  if(code>=120 && code<=123) {
    const auto entity=c.printer[c.fields[code]];const auto *watch=find_(entity,"");if(entity.empty() || !watch || !watch->fresh || watch->state=="unavailable")return true;
    const auto domain=entity.substr(0,entity.find('.'));
    call_homeassistant_service(domain+"."+(code==120?"toggle":domain=="script"?"turn_on":"press"),{{"entity_id",entity}});
  }
  return true;
}
}  // namespace esphome::habbit_runtime
