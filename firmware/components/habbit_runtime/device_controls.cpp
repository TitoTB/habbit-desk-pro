#include "habbit_runtime.h"
#include "page_ui.h"
#include "mdi_icons.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <tuple>

namespace esphome::habbit_runtime {
using namespace page_ui;
namespace {
std::string domain_of(const std::string &entity) { return entity.substr(0, entity.find('.')); }
bool active_device(const std::string &state) { return state != "off" && state != "closed" && state != "idle" && state != "standby" && state != "locked" && state != "docked"; }
std::vector<std::string> members(const FavoritesConfig::Item &item) { return item.entities.empty() ? std::vector<std::string>{item.entity} : item.entities; }
}
bool device_domain_supported(const std::string &domain) {
  static const std::set<std::string> supported{"light","switch","fan","climate","humidifier","media_player","vacuum","cover","lock","scene","script","button","input_button","input_boolean","automation"};
  return supported.count(domain) != 0;
}
bool device_active(const std::string &entity,const std::string &state){
  const auto domain=domain_of(entity);
  if(domain=="scene" || domain=="button" || domain=="input_button")return false;
  return domain=="media_player"?state=="playing" || state=="buffering":active_device(state);
}
std::vector<std::pair<std::string,std::string>> device_signals(const FavoritesConfig &config, const std::vector<std::string> &extra) {
  std::set<std::pair<std::string,std::string>> signals;
  std::vector<std::string> entities;
  for (const auto &entity : extra) if (!entity.empty()) entities.push_back(entity);
  for (const auto *items : {&config.devices, &config.items}) for (const auto &item : *items)
    {for (const auto &entity : members(item)) entities.push_back(entity);
    for (const auto &[key,entity] : item.printer) if(!entity.empty()){signals.emplace(entity,"");signals.emplace(entity,"unit_of_measurement");}
    for (const auto &[key,entity] : item.vacuum) if(!entity.empty()){signals.emplace(entity,"");signals.emplace(entity,"unit_of_measurement");}}
  for (const auto *entity : {&config.light,&config.cover1,&config.cover2,&config.printer,&config.climate,&config.fan}) if (!entity->empty()) entities.push_back(*entity);
  for (const auto &entity : entities) {
    const auto domain=domain_of(entity); signals.emplace(entity, ""); signals.emplace(entity,"friendly_name");
    const auto add=[&](std::initializer_list<const char *> attrs){for(const char *attr:attrs)signals.emplace(entity,attr);};
    if(domain=="cover")add({"current_position","supported_features"});
    else if(domain=="light")add({"brightness","supported_features","supported_color_modes","color_mode","hs_color","color_temp_kelvin","min_color_temp_kelvin","max_color_temp_kelvin","color_temp","min_mireds","max_mireds","icon"});
    else if(domain=="fan")add({"percentage","percentage_step","direction","oscillating","supported_features"});
    else if(domain=="climate")add({"temperature","current_temperature","current_humidity","min_temp","max_temp","hvac_modes","hvac_action","supported_features","target_temp_step","temperature_unit","target_temp_low","target_temp_high","fan_modes","fan_mode","preset_modes","preset_mode","swing_modes","swing_mode"});
    else if(domain=="humidifier")add({"humidity","current_humidity","min_humidity","max_humidity","mode","available_modes","supported_features"});
    else if(domain=="media_player")add({"volume_level","media_title","media_artist","supported_features"});
    else if(domain=="vacuum")add({"battery_level","status","supported_features","cleaning_progress","current_room","cleaning_time","error"});
  }
  return {signals.begin(),signals.end()};
}
bool HabbitRuntime::activate_device_entity_(const std::string &entity) {
  for(size_t i=0;i<device_entries_.size();++i) {
    const auto &item=device_entries_[i];const auto group=members(item);
    if(std::find(group.begin(),group.end(),entity)!=group.end()){activate_device_(i);return true;}
  }
  return false;
}
void HabbitRuntime::activate_device_(size_t index) {
  if(index>=device_entries_.size() || connection_screen_!=ConnectionScreen::ONLINE || assist_popup_visible_)return;
  const auto item=device_entries_[index];
  if(item.action=="detail" || item.action=="habbit.covers" || item.action=="habbit.printer") {
    if(item.entity==media_config_.entity && members(item).size()==1 && media_page_)set_media_page(true);
    else show_device_detail_(item);
  }
  else toggle_device_(item);
}
void HabbitRuntime::toggle_device_(const FavoritesConfig::Item &item) {
  bool active=false;
  for(const auto &entity:members(item))if(favorite_available_(entity)){
    const auto domain=domain_of(entity);const auto &state=find_(entity,"")->state;
    if(domain=="scene" || domain=="button" || domain=="input_button")continue;
    active=active || device_active(entity,state);
  }
  for(const auto &entity:members(item)){
    const auto domain=domain_of(entity);if(!device_domain_supported(domain) || !favorite_available_(entity))continue;
    std::string command=active?"turn_off":"turn_on";
    if(domain=="cover")command=active?"close_cover":"open_cover";
    else if(domain=="media_player")command=active?"media_pause":"media_play";
    else if(domain=="vacuum")command=active?"return_to_base":"start";
    else if(domain=="lock")command=active?"lock":"unlock";
    else if(domain=="scene")command="turn_on";
    else if(domain=="button" || domain=="input_button")command="press";
    call_homeassistant_service(domain+"."+command,{{"entity_id",entity}});
  }
}
void HabbitRuntime::update_device_page_() {
  if(!devices_page_)return;
  const size_t pages=std::max<size_t>(1,(device_entries_.size()+8)/9);device_page_index_=std::min(device_page_index_,pages-1);
  constexpr int top=128;
  for(size_t slot=0;slot<device_tiles_.size();++slot) {
    auto &tile=device_tiles_[slot];const size_t index=device_page_index_*9+slot;tile.index=index;
    lv_obj_update_flag(tile.card,LV_OBJ_FLAG_HIDDEN,index>=device_entries_.size());if(index>=device_entries_.size())continue;
    const auto &item=device_entries_[index];tile.entity=item.entity;
    lv_obj_set_y(tile.card,top+(slot/3)*176);page_ui::text_if_changed(tile.title,(item.name.empty()?item.entity:item.name).c_str());
    bool available=false,active=false;for(const auto &entity:members(item))if(favorite_available_(entity)){available=true;active=active || device_active(entity,find_(entity,"")->state);}
    const auto *theme = detail_theme(tile.card);
    const lv_opa_t opacity = theme ? (active ? theme->surface_opacity : theme->surface_opacity * 2 / 3)
                                  : (active ? LV_OPA_40 : SURFACE_OPACITY);
    lv_obj_set_style_bg_opa(tile.card, opacity, 0);
    std::string status=!available?(header_.language=="es"?"Sin datos":"No data"):active?(header_.language=="es"?"Activo":"On"):(header_.language=="es"?"Apagado":"Off");
    const auto group=members(item);
    if(std::all_of(group.begin(),group.end(),[](const std::string &entity){return domain_of(entity)=="cover";})) {
      float total=0;size_t positions=0;
      for(const auto &entity:members(item)) {
        if(!favorite_available_(entity))continue;
        const auto *position=find_(entity,"current_position");
        const auto value=position && position->fresh?parse_number<float>(position->state):optional<float>();
        if(value && std::isfinite(*value) && *value>=0 && *value<=100){total+=*value;++positions;}
      }
      status=positions?std::to_string(static_cast<int>(std::lround(total/positions)))+"%":(header_.language=="es"?"Sin datos":"No data");
    }
    page_ui::text_if_changed(tile.status,status.c_str());lv_obj_set_style_text_opa(tile.status,!available?64:active?255:115,0);
    if (preview_theme_ && preview_theme_->active_device_foreground != UINT32_MAX) {
      const auto accent = preview_theme_->active_device_foreground;
      const auto color = active ? (preview_theme_->star_wars ? 0x080D19 : accent)
                                : preview_theme_->style.widget_foreground;
      page_ui::text_color_if_changed(tile.title, color);
      page_ui::text_color_if_changed(tile.status, color);
      if (theme) {
        constexpr lv_opa_t active_tint = 31;  // 12% accent, with the original surface opacity.
        const auto surface = lv_color_hex(theme->surface);
        const auto background = !active ? surface : preview_theme_->star_wars ? lv_color_hex(accent)
            : lv_color_mix(lv_color_hex(accent), surface, active_tint);
        if (!lv_color_eq(lv_obj_get_style_bg_color(tile.card, LV_PART_MAIN), background))
          lv_obj_set_style_bg_color(tile.card, background, 0);
      }
    }
    lv_obj_set_state(tile.card,LV_STATE_DISABLED,!available);
  }
  const auto caption=std::to_string(device_page_index_+1)+" / "+std::to_string(pages);
  page_ui::text_if_changed(devices_counter_,caption.c_str());
  lv_obj_update_flag(devices_counter_,LV_OBJ_FLAG_HIDDEN,pages==1);
  lv_obj_update_flag(devices_previous_,LV_OBJ_FLAG_HIDDEN,pages==1);lv_obj_update_flag(devices_next_,LV_OBJ_FLAG_HIDDEN,pages==1);
  lv_obj_set_state(devices_previous_,LV_STATE_DISABLED,device_page_index_==0);
  lv_obj_set_state(devices_next_,LV_STATE_DISABLED,device_page_index_+1>=pages);
}
void HabbitRuntime::device_page_event_(lv_event_t *event) {
  auto *self=static_cast<HabbitRuntime *>(lv_event_get_user_data(event));auto *target=static_cast<lv_obj_t *>(lv_event_get_current_target(event));
  if(self->connection_screen_!=ConnectionScreen::ONLINE || lv_obj_has_state(target,LV_STATE_DISABLED))return;
  const intptr_t value=reinterpret_cast<intptr_t>(lv_obj_get_user_data(target));
  if(value==-1){if(self->device_page_index_)--self->device_page_index_;self->update_device_page_();}
  else if(value==-2){++self->device_page_index_;self->update_device_page_();}
  else if(static_cast<size_t>(value)<self->device_tiles_.size())self->activate_device_(self->device_tiles_[value].index);
}
bool HabbitRuntime::device_detail_visible_() const { return device_detail_ && !lv_obj_has_flag(device_detail_,LV_OBJ_FLAG_HIDDEN); }
void HabbitRuntime::hide_device_detail_(){
  cancel_device_metadata_();
  for(auto &control:device_controls_)if(control.domain=="vacuum" && control.values.count(216)){
    auto *icon=control.values[216];lv_anim_delete(icon,nullptr);
    lv_obj_set_style_translate_x(icon,0,0);lv_obj_set_style_transform_rotation(icon,0,0);control.vacuum_working=false;
  }
  if(device_detail_)lv_obj_add_flag(device_detail_,LV_OBJ_FLAG_HIDDEN);
}
void HabbitRuntime::show_device_detail_(const FavoritesConfig::Item &item) {
  cancel_device_metadata_();++device_detail_generation_;
  const bool back=devices_page_visible_();show_weather_page_(false);close_history_page_();set_calendar_page(false);set_media_page(false);set_settings_page(false);set_devices_page(false);
  if(device_detail_)lv_obj_delete(device_detail_);
  device_controls_.clear();detail_device_=item;device_detail_return_=back;
  device_detail_=render_detail_page_();
  label(device_detail_,assist_answer_font_,(item.name.empty()?item.entity:item.name).c_str(),WHITE,48,39,1000,LV_TEXT_ALIGN_LEFT);
  add_page_home_button_(device_detail_,[](lv_event_t *event){auto *self=static_cast<HabbitRuntime *>(lv_event_get_user_data(event));self->hide_device_detail_();if(self->device_detail_return_)self->set_devices_page(true);});
  auto *list=panel(device_detail_,0,LV_OPA_TRANSP,0);lv_obj_set_pos(list,48,128);lv_obj_set_size(list,1184,544);lv_obj_add_flag(list,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_scroll_dir(list,LV_DIR_VER);
  const auto entities=members(item);device_controls_.reserve(entities.size());const bool grouped_grid=entities.size()>1,es=header_.language=="es";
  for(size_t i=0;i<entities.size();++i) {
    DeviceControl control;control.entity=entities[i];control.domain=domain_of(control.entity);control.icon=item.entity_icons.count(control.entity)?item.entity_icons.at(control.entity):control.entity==item.entity?item.icon:"";control.climate_type=item.climate_types.count(control.entity)?item.climate_types.at(control.entity):"auto";const bool cover=control.domain=="cover";
    const auto &printer_widget=widget_layout_.printer;
    const std::string printer_entity=!printer_widget.device_entity.empty()?printer_widget.device_entity:!favorites_.printer.empty()?favorites_.printer:printer_widget.entity;
    const int width=grouped_grid?568:1166;
    auto *card=detail_panel(list,0,0,width,544,20);control.card=card;
    lv_obj_set_style_clip_corner(card,true,0);lv_obj_add_flag(card,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(card,LV_DIR_VER);lv_obj_set_scrollbar_mode(card,LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_pad_bottom(card,16,0);
    const auto *name=find_(control.entity,"friendly_name");
    control.title=label(card,calendar_title_font_?calendar_title_font_:offline_font_,name && name->fresh?name->state.c_str():control.entity.c_str(),WHITE,24,16,width-48,LV_TEXT_ALIGN_LEFT);
    lv_obj_add_flag(control.title,LV_OBJ_FLAG_HIDDEN);
    lv_label_set_long_mode(control.title,LV_LABEL_LONG_DOT);lv_obj_set_height(control.title,lv_font_get_line_height((calendar_title_font_?calendar_title_font_:offline_font_)->get_lv_font()));
    control.status=label(card,offline_font_,"",ACCENT,24,58,width-48,LV_TEXT_ALIGN_LEFT);
    lv_obj_set_height(control.status,lv_font_get_line_height(offline_font_->get_lv_font()));lv_label_set_long_mode(control.status,LV_LABEL_LONG_DOT);
    if(control.domain!="light" || detail_device_.printer_enabled || (!printer_entity.empty() && control.entity==printer_entity)) {
      lv_obj_set_pos(control.status,0,20);lv_obj_set_width(control.status,width);
      page_ui::set_text_font(control.status,assist_answer_font_->get_lv_font(),0);
      page_ui::set_text_color(control.status,lv_color_hex(WHITE),0);lv_obj_set_style_text_align(control.status,LV_TEXT_ALIGN_CENTER,0);
      lv_obj_set_height(control.status,lv_font_get_line_height(assist_answer_font_->get_lv_font()));
      control.changed=label(card,offline_font_,"",WHITE,0,72,width);lv_obj_set_style_text_opa(control.changed,170,0);
    }
    if(render_special_device_(control,card,i)){
      device_controls_.push_back(std::move(control));continue;
    }
    if(control.domain=="switch" || control.domain=="input_boolean"){
      render_device_power_(control,card,i,134,340);
      device_controls_.push_back(std::move(control));continue;
    }
    int button_slot=0;
    const auto button=[&](const char *caption,int code,int x,int y,int button_width=164){
      if(grouped_grid){x=24+(button_slot%2)*272;y=112+(button_slot/2)*72;button_width=248;++button_slot;}
      auto *obj=detail_panel(card,x,y,button_width,56,14);lv_obj_add_flag(obj,LV_OBJ_FLAG_CLICKABLE);
      lv_obj_set_user_data(obj,reinterpret_cast<void *>(i*256+code));lv_obj_add_event_cb(obj,device_control_event_,LV_EVENT_CLICKED,this);
      auto *text=label(obj,offline_font_,caption,WHITE,0,0,button_width);lv_obj_center(text);
    };
    if(cover){
      auto *frame=panel(card,0x303B4B,150,30);lv_obj_set_pos(frame,(width-284)/2,174);lv_obj_set_size(frame,284,284);
      lv_label_set_long_mode(control.changed,LV_LABEL_LONG_DOT);
      lv_obj_set_height(control.changed,lv_font_get_line_height(offline_font_->get_lv_font()));
      control.field="position";
    }
    else {
      const char *toggle_caption = control.domain=="button" || control.domain=="input_button" ? (es?"Pulsar":"Press") : control.domain=="scene" ? (es?"Activar":"Activate") :
          control.domain=="media_player" ? (es?"Play / pausa":"Play / pause") : control.domain=="vacuum" ? (es?"Limpiar / base":"Clean / dock") :
          control.domain=="lock" ? (es?"Cerrar / abrir":"Lock / unlock") : (es?"Encender / apagar":"Toggle");
      if(control.domain!="sensor" && control.domain!="binary_sensor" && control.domain!="select" && control.domain!="input_select")button(toggle_caption,1,24,112,260);
      if(control.domain=="light")control.field="brightness";
      else if(control.domain=="fan")control.field="percentage";
      else if(control.domain=="climate")control.field="temperature";
      else if(control.domain=="humidifier")control.field="humidity";
      else if(control.domain=="media_player") {
        control.field="volume_level";button("|<",6,320,112);button(es?"Play / pausa":"Play / pause",7,506,112,220);button(">|",8,748,112);
      } else if(control.domain=="vacuum") {button(es?"Limpiar":"Start",9,320,112);button(es?"Pausa":"Pause",10,506,112);button(es?"Base":"Dock",11,692,112);button(es?"Parar":"Stop",12,878,112);}
      else if(control.domain=="lock"){button(es?"Cerrar":"Lock",13,320,112);button(es?"Abrir":"Unlock",14,506,112);}
      if(control.domain=="fan")button(es?"Oscilación":"Oscillate",15,320,112,240);
      if(control.domain=="climate") {
        const auto *modes=find_(control.entity,"hvac_modes");int x=320;
        for(const auto &[caption,mode,code]:{std::tuple{"Calor","heat",16},std::tuple{"Frío","cool",17},std::tuple{"Auto","auto",18}})
          if(modes && modes->fresh && (modes->state.find(std::string("\"")+mode+"\"")!=std::string::npos || modes->state.find(std::string("'")+mode+"'")!=std::string::npos)){button(caption,code,x,112);x+=186;}
      }
    }
    if(!control.field.empty()) {
      control.slider=lv_slider_create(card);lv_obj_remove_style_all(control.slider);
      lv_obj_set_pos(control.slider,cover?(width-260)/2:103,cover?186:grouped_grid?376:260);lv_obj_set_size(control.slider,cover?260:width-206,cover?260:18);
      lv_slider_set_range(control.slider,control.field=="temperature"?7:0,control.field=="temperature"?35:100);
      page_ui::set_bg_color(control.slider,lv_color_hex(0x17333E),LV_PART_MAIN);lv_obj_set_style_bg_opa(control.slider,LV_OPA_COVER,LV_PART_MAIN);
      page_ui::set_bg_color(control.slider,lv_color_hex(ACCENT),LV_PART_INDICATOR);lv_obj_set_style_bg_opa(control.slider,LV_OPA_COVER,LV_PART_INDICATOR);
      page_ui::set_bg_color(control.slider,lv_color_hex(WHITE),LV_PART_KNOB);lv_obj_set_style_bg_opa(control.slider,LV_OPA_COVER,LV_PART_KNOB);lv_obj_set_style_pad_all(control.slider,8,LV_PART_KNOB);
      if(cover) {
        lv_slider_set_orientation(control.slider,LV_SLIDER_ORIENTATION_VERTICAL);
        page_ui::set_bg_color(control.slider,lv_color_hex(0x59616C),LV_PART_MAIN);
        lv_obj_set_style_radius(control.slider,18,LV_PART_MAIN);lv_obj_set_style_clip_corner(control.slider,true,LV_PART_MAIN);
        page_ui::set_bg_color(control.slider,lv_color_hex(0x85BDE3),LV_PART_INDICATOR);lv_obj_set_style_radius(control.slider,0,LV_PART_INDICATOR);
        lv_obj_set_style_radius(control.slider,5,LV_PART_KNOB);
        lv_obj_set_style_pad_left(control.slider,-98,LV_PART_KNOB);lv_obj_set_style_pad_right(control.slider,-98,LV_PART_KNOB);
        lv_obj_set_style_pad_top(control.slider,-125,LV_PART_KNOB);lv_obj_set_style_pad_bottom(control.slider,-125,LV_PART_KNOB);
        lv_obj_set_style_pad_top(control.slider,6,LV_PART_MAIN);lv_obj_set_style_pad_bottom(control.slider,6,LV_PART_MAIN);

      }
      lv_obj_set_ext_click_area(control.slider,18);lv_obj_set_user_data(control.slider,reinterpret_cast<void *>(i*256+5));lv_obj_add_event_cb(control.slider,device_control_event_,LV_EVENT_RELEASED,this);
      control.value=label(card,cover && assist_answer_font_?assist_answer_font_:offline_font_,"",cover?0x426970:WHITE,cover?164:width-146,cover?240:grouped_grid?322:204,cover?240:120);
    }
    if(cover && control.value)lv_obj_add_flag(control.value,LV_OBJ_FLAG_HIDDEN);
    if(!cover){for(uint32_t n=0;n<lv_obj_get_child_count(card);++n){auto *child=lv_obj_get_child(card,n);if(child!=control.title && child!=control.status && child!=control.changed && child!=control.slider && child!=control.value)lv_obj_set_y(child,lv_obj_get_y_aligned(child)+40);}}
    device_controls_.push_back(std::move(control));
  }
  set_interval("device_detail_clock",1000,[this](){if(device_detail_visible_())refresh_device_detail_();});
  lv_obj_move_foreground(device_detail_);lv_obj_remove_flag(device_detail_,LV_OBJ_FLAG_HIDDEN);refresh_device_detail_();
}
void HabbitRuntime::refresh_device_detail_() {
  if(!device_detail_visible_())return;
  for(auto &control:device_controls_) {
    refresh_device_name_(control);
    if(refresh_special_device_(control))continue;
    const bool available=favorite_available_(control.entity);
    std::string text=available?find_(control.entity,"")->state:(header_.language=="es"?"Sin datos":"No data");
    if (header_.language=="es" && available) {
      for (const auto &[state,caption] : {std::pair{"on","Encendido"},std::pair{"off","Apagado"},std::pair{"heat","Calefacción"},std::pair{"cool","Refrigeración"},std::pair{"auto","Automático"},
           std::pair{"playing","Reproduciendo"},std::pair{"paused","En pausa"},std::pair{"cleaning","Limpiando"},std::pair{"docked","En la base"},std::pair{"locked","Cerrado"},std::pair{"unlocked","Abierto"}})
        if(text==state){text=caption;break;}
    }
    if(control.domain=="cover")text=favorite_cover_text_(control.entity);
    else if(control.domain=="media_player")for(const char *attr:{"media_title","media_artist"}){const auto *value=find_(control.entity,attr);if(value && value->fresh && !value->state.empty())text+=" · "+value->state;}
    for (const auto *progress : {&widget_layout_.vacuum, &widget_layout_.printer}) {
      const auto &entity = !progress->device_entity.empty() ? progress->device_entity : progress == &widget_layout_.printer && !favorites_.printer.empty() ? favorites_.printer : progress->entity;
      if (entity != control.entity) continue;
      const auto *percent = find_(progress->progress_entity, "");
      if (percent && percent->fresh && !percent->state.empty()) text += " · " + percent->state + "%";
      const auto *file = find_(progress->file_entity, "");
      if (file && file->fresh && !file->state.empty()) text += " · " + file->state;
    }
    page_ui::text_if_changed(control.status,text.c_str());
    for(const auto &[code,obj]:control.controls)lv_obj_set_state(obj,LV_STATE_DISABLED,!available);
    if(control.domain=="switch" || control.domain=="input_boolean"){
      const bool on=available && find_(control.entity,"")->state=="on";
      refresh_device_power_(control,on,available,lv_color_hex(WHITE));
      continue;
    }
    if(!control.slider)continue;
    const auto *watch=find_(control.entity,control.field=="position"?"current_position":control.field);
    const float value=watch && watch->fresh?parse_number<float>(watch->state).value_or(NAN):NAN;
    lv_obj_set_state(control.slider,LV_STATE_DISABLED,!available || !std::isfinite(value));
    if(control.domain=="cover"){const auto *features=find_(control.entity,"supported_features");const int supported=features && features->fresh?parse_number<int>(features->state).value_or(0):0;lv_obj_set_state(control.slider,LV_STATE_DISABLED,!available || !std::isfinite(value) || !(supported&4));for(const auto &[code,obj]:control.controls){const int flag=code==2?1:code==3?8:code==4?2:4;lv_obj_set_state(obj,LV_STATE_DISABLED,!available || !(supported&flag));}}
    if(!std::isfinite(value)){page_ui::text_if_changed(control.value,"--");continue;}
    float scaled=value;if(control.field=="brightness")scaled=scaled*100/255;else if(control.field=="volume_level")scaled*=100;
    if(control.field=="temperature" || control.field=="humidity") {
      const auto *low=find_(control.entity,control.field=="temperature"?"min_temp":"min_humidity"),*high=find_(control.entity,control.field=="temperature"?"max_temp":"max_humidity");
      const float a=low && low->fresh?parse_number<float>(low->state).value_or(NAN):NAN,b=high && high->fresh?parse_number<float>(high->state).value_or(NAN):NAN;
      if(std::isfinite(a) && std::isfinite(b) && a<b)lv_slider_set_range(control.slider,std::lround(a),std::lround(b));
    }
    if(!lv_obj_has_state(control.slider,LV_STATE_PRESSED))lv_slider_set_value(control.slider,std::lround(scaled),LV_ANIM_OFF);
    page_ui::text_if_changed(control.value,(std::to_string(static_cast<int>(std::lround(scaled)))+(control.field=="temperature"?"°":"%")).c_str());
  }
  int row_y=0;
  for(size_t i=0;i<device_controls_.size();i+=2){
    int row_height=0;
    for(size_t j=i;j<std::min(i+2,device_controls_.size());++j){
      auto *card=device_controls_[j].card;
      lv_obj_set_pos(card,(j-i)*592,row_y);
      row_height=std::max(row_height,static_cast<int>(lv_obj_get_style_height(card,LV_PART_MAIN)));
    }
    row_y+=row_height+16;
  }
}
void HabbitRuntime::device_control_event_(lv_event_t *event) {
  auto *self=static_cast<HabbitRuntime *>(lv_event_get_user_data(event));auto *target=static_cast<lv_obj_t *>(lv_event_get_current_target(event));
  if(!self->device_detail_visible_() || self->connection_screen_!=ConnectionScreen::ONLINE || lv_obj_has_state(target,LV_STATE_DISABLED))return;
  const auto value=reinterpret_cast<uintptr_t>(lv_obj_get_user_data(target));const size_t index=value/256;const int code=value%256;
  if(index>=self->device_controls_.size())return;
  auto &control=self->device_controls_[index];
  if(control.special){self->special_device_event_(control,code,target);return;}
  if(!self->favorite_available_(control.entity))return;
  if(code==1){FavoritesConfig::Item item;item.entity=control.entity;item.entities={control.entity};self->toggle_device_(item);return;}
  std::string action,field,argument;
  if(code==5){if(lv_obj_has_state(target,LV_STATE_DISABLED))return;const int level=lv_slider_get_value(target);field=control.field;
    if(field=="position")action="set_cover_position";
    else if(field=="brightness"){action="turn_on";field="brightness_pct";}
    else if(field=="percentage")action="set_percentage";
    else if(field=="temperature")action="set_temperature";
    else if(field=="humidity")action="set_humidity";
    else if(field=="volume_level"){action="volume_set";argument=std::to_string(level/100.0f);}
    if(argument.empty())argument=std::to_string(level);
  } else {
    switch(code){case 2:action="open_cover";break;case 3:action="stop_cover";break;case 4:action="close_cover";break;
      case 6:action="media_previous_track";break;case 7:action=self->find_(control.entity,"")->state=="playing"?"media_pause":"media_play";break;case 8:action="media_next_track";break;
      case 9:action="start";break;case 10:action="pause";break;case 11:action="return_to_base";break;case 12:action="stop";break;case 13:action="lock";break;case 14:action="unlock";break;
      case 15:{action="oscillate";field="oscillating";const auto *watch=self->find_(control.entity,"oscillating");argument=watch && (watch->state=="True" || watch->state=="true" || watch->state=="on")?"false":"true";break;}
      case 16:case 17:case 18:action="set_hvac_mode";field="hvac_mode";argument=code==16?"heat":code==17?"cool":"auto";break;default:return;}
  }
  if(action.empty())return;
  if(field.empty())self->call_homeassistant_service(control.domain+"."+action,{{"entity_id",control.entity}});
  else self->call_homeassistant_service(control.domain+"."+action,{{"entity_id",control.entity},{field,argument}});
}
void HabbitRuntime::progress_device_event_(lv_event_t *event) {
  auto *self=static_cast<HabbitRuntime *>(lv_event_get_user_data(event));const auto index=reinterpret_cast<uintptr_t>(lv_obj_get_user_data(static_cast<lv_obj_t *>(lv_event_get_current_target(event))));
  const auto &config=index==0?self->widget_layout_.vacuum:self->widget_layout_.printer;
  const auto &entity = !config.device_entity.empty() ? config.device_entity : index == 1 && !self->favorites_.printer.empty() ? self->favorites_.printer : config.entity;
  if(self->activate_device_entity_(entity))return;
  FavoritesConfig::Item item;item.entity=entity;item.entities={entity};item.name=config.title.empty()?(index==0?"Robot aspirador":"Impresora 3D"):config.title;self->show_device_detail_(item);
}
}  // namespace esphome::habbit_runtime
