#include "habbit_runtime.h"
#include "page_ui.h"
#include "mdi_icons.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace esphome::habbit_runtime {
using namespace page_ui;
namespace {
std::string state_text(const Watch *watch) {
  if (!watch || !watch->fresh || watch->state.empty() || watch->state == "unknown" || watch->state == "unavailable" ||
      watch->state == "None" || watch->state == "null") return "";
  return watch->state;
}
bool progress_active(bool vacuum, std::string state) {
  std::transform(state.begin(), state.end(), state.begin(), [](unsigned char c) { return std::tolower(c); });
  const auto first = state.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) return false;
  state = state.substr(first, state.find_last_not_of(" \t\r\n") - first + 1);
  return vacuum ? state == "cleaning" || state == "paused" || state == "returning" :
      state == "printing" || state == "paused" || state == "pausing" || state == "resuming" || state == "on" || state == "busy" || state.starts_with("printing ");
}
void set_text(lv_obj_t *obj, const std::string &text) {
  if (text != lv_label_get_text(obj)) lv_label_set_text(obj, text.c_str());
}
time_t finish_timestamp(const std::string &raw) {
  if (raw.size() < 19) return 0;
  std::string wall = raw.substr(0, 19); wall[10] = ' ';
  ESPTime time{};
  if (!ESPTime::strptime(wall, time) || !time.is_valid(false, false)) return 0;
  const auto zone = raw.find_first_of("Z+-", 19);
  if (zone == std::string::npos) time.recalc_timestamp_local();
  else {
    time.recalc_timestamp_utc(false);
    if (raw[zone] != 'Z') {
      unsigned hours = 0, minutes = 0;
      if (sscanf(raw.c_str() + zone + 1, "%2u:%2u", &hours, &minutes) != 2 || hours > 23 || minutes > 59) return 0;
      time.timestamp += (raw[zone] == '+' ? -1 : 1) * static_cast<int>(hours * 3600 + minutes * 60);
    }
  }
  return time.timestamp;
}
}

void HabbitRuntime::resolve_device_widgets_(const FavoritesConfig &favorites,WidgetLayoutConfig &widgets){
  const auto &devices=favorites.custom_devices?favorites.devices:favorites.items;
  for(int index=0;index<2;++index){
    const bool vacuum=index==0;auto &config=vacuum?widgets.vacuum:widgets.printer;
    const auto legacy=config;const FavoritesConfig::Item *selected=nullptr;bool ambiguous=false;
    for(const auto &item:devices){
      const auto members=item.entities.empty()?std::vector<std::string>{item.entity}:item.entities;
      const auto robot=std::find_if(members.begin(),members.end(),[](const auto &id){return id.rfind("vacuum.",0)==0;});
      const bool printer=item.printer_enabled || item.action=="habbit.printer";
      if(vacuum?(printer || robot==members.end()):!printer)continue;
      const bool explicit_link=!config.device_entity.empty();
      const bool match=explicit_link?(config.device_entity==item.entity || std::find(members.begin(),members.end(),config.device_entity)!=members.end()):
          !legacy.entity.empty() && (std::find(members.begin(),members.end(),legacy.entity)!=members.end() || (!vacuum && item.printer.count("state_entity") && item.printer.at("state_entity")==legacy.entity));
      if(!match)continue;
      if(selected){ambiguous=true;break;}selected=&item;
    }
    config.entity.clear();config.progress_entity.clear();config.room_entity.clear();config.elapsed_entity.clear();config.file_entity.clear();config.finish_entity.clear();config.power_entity.clear();config.linked_device=false;
    if(!selected || ambiguous || !favorites.enabled){widgets.enabled[vacuum?3:4]=false;continue;}
    config.linked_device=true;config.device_entity=selected->entity;
    if(config.title.empty())config.title=selected->name;
    const auto &bindings=vacuum?selected->vacuum:selected->printer;
    auto binding=[&](const char *key,const std::string &fallback){auto found=bindings.find(key);return found!=bindings.end()?found->second:!legacy.entity.empty()?fallback:std::string{};};
    if(vacuum){
      const auto members=selected->entities.empty()?std::vector<std::string>{selected->entity}:selected->entities;
      config.entity=*std::find_if(members.begin(),members.end(),[](const auto &id){return id.rfind("vacuum.",0)==0;});
      config.room_entity=binding("room_entity",legacy.room_entity);config.elapsed_entity=binding("elapsed_entity",legacy.elapsed_entity);
    }else{
      config.entity=binding("state_entity",legacy.entity);config.file_entity=binding("file_entity",legacy.file_entity);config.finish_entity=binding("finish_entity",legacy.finish_entity);
      auto power=bindings.find("power_entity");config.power_entity=power!=bindings.end()?power->second:
        selected->entity.rfind("switch.",0)==0 || selected->entity.rfind("input_boolean.",0)==0?selected->entity:"";
    }
    config.progress_entity=binding("progress_entity",legacy.progress_entity);
  }
}

void HabbitRuntime::render_progress_widgets_() {
  progress_widgets_ = {};
  for (size_t index = 0; index < progress_widgets_.size(); ++index) {
    const bool vacuum = index == 0;
    const auto &config = vacuum ? widget_layout_.vacuum : widget_layout_.printer;
    if (!config.linked_device) continue;
    auto &view = progress_widgets_[index];
    view.card = panel(root_, 0, LV_OPA_TRANSP, 18);
    lv_obj_set_pos(view.card, WIDGET_LEFT, CALENDAR_TOP);
    lv_obj_set_size(view.card, WIDGET_WIDTH, CALENDAR_HEIGHT);
    theme_widget_surface_(view.card, 18);
    theme_progress_card_surface_(view.card);
    lv_obj_add_flag(view.card, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_user_data(view.card, reinterpret_cast<void *>(index));
    lv_obj_add_event_cb(view.card, progress_device_event_, LV_EVENT_CLICKED, this);
    
    view.fill = add_progress_fill(view.card, WIDGET_WIDTH, CALENDAR_HEIGHT, 18,
                                  theme_progress_(0x253E48), theme_progress_card_fill_(117));
    const auto *glyph = find_mdi_icon(vacuum ? "mdi:robot-vacuum" : "mdi:printer-3d-nozzle");
    // Rasterize at the calendar/goal icon size instead of magnifying a 36 px glyph.
    auto *icon_font = load_mdi_font(76);
    auto *icon = label(view.card, icon_font ? icon_font : mdi_icons_, glyph->glyph, theme_widget_fg_(WHITE), 0, 0, 76);
    lv_obj_align(icon, LV_ALIGN_LEFT_MID, 23, 0);
    const bool es = header_.language == "es";
    auto *title_font = calendar_title_font_ ? calendar_title_font_ : offline_font_;
    const auto title = config.title.empty() ? (vacuum ? (es ? "Robot aspirador" : "Robot vacuum") : (es ? "Impresora 3D" : "3D printer")) : config.title.c_str();
    const auto text_align = vacuum ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_CENTER;
    auto *heading = label(view.card, title_font, title, theme_widget_fg_(WHITE), 118, 30, WIDGET_WIDTH - 286, text_align);
    lv_obj_set_height(heading, lv_font_get_line_height(title_font->get_lv_font()));
    lv_label_set_long_mode(heading, LV_LABEL_LONG_DOT);
    view.detail = label(view.card, offline_font_, "", theme_widget_fg_(WHITE), 118, 72, WIDGET_WIDTH - 286, text_align);
    lv_obj_set_height(view.detail, lv_font_get_line_height(offline_font_->get_lv_font()));
    lv_label_set_long_mode(view.detail, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_opa(view.detail, 224, 0);
    view.percent = label(view.card, assist_answer_font_, "--", theme_widget_fg_(WHITE), 0, 0, 128, LV_TEXT_ALIGN_RIGHT);
    lv_obj_align(view.percent, LV_ALIGN_RIGHT_MID, -25, 0);
  }
  refresh_progress_widgets_();
}

void HabbitRuntime::refresh_progress_widgets_() {
  const bool es = header_.language == "es";
  const auto now = header_clock_->now();
  for (size_t index = 0; index < progress_widgets_.size(); ++index) {
    auto &view = progress_widgets_[index];
    if (!view.card) continue;
    const bool vacuum = index == 0;
    const auto &config = vacuum ? widget_layout_.vacuum : widget_layout_.printer;
    const auto state = state_text(find_(config.entity, ""));
    view.active = progress_active(vacuum, state) && state_text(find_(config.power_entity,""))!="off";
    const auto number = parse_number<float>(state_text(find_(config.progress_entity.empty()?config.entity:config.progress_entity, config.progress_entity.empty() && vacuum?"cleaning_progress":"")));
    const bool available = number && std::isfinite(*number);
    const float progress = available ? std::clamp(*number / 100, 0.0f, 1.0f) : 0;
    const int width = std::lround(progress * WIDGET_WIDTH);
    if (width != view.width) {
      view.width = width; lv_obj_set_width(view.fill, width);
      lv_obj_update_flag(view.fill, LV_OBJ_FLAG_HIDDEN, width == 0);
    }
    set_text(view.percent, available ? std::to_string(static_cast<int>(std::lround(progress * 100))) + "%" : "--");
    const bool paused = state == "paused" || state == "Paused";
    std::string detail = paused ? (es ? "En pausa" : "Paused") : view.active ?
        (vacuum ? (es ? "Limpiando" : "Cleaning") : (es ? "Imprimiendo" : "Printing")) :
        state.empty() ? (es ? "Sin datos" : "No data") : (es ? "En reposo" : "Idle");
    const auto append = [&detail](const std::string &text) { if (!text.empty()) detail += " · " + text; };
    if (vacuum) {
      append(state_text(find_(config.room_entity.empty()?config.entity:config.room_entity,config.room_entity.empty()?"current_room":"")));
      auto elapsed = parse_number<float>(state_text(find_(config.elapsed_entity.empty()?config.entity:config.elapsed_entity,config.elapsed_entity.empty()?"cleaning_time":"")));
      if (elapsed && std::isfinite(*elapsed) && *elapsed >= 0) {
        const auto unit = state_text(find_(config.elapsed_entity, "unit_of_measurement"));
        if (unit == "s" || unit == "sec" || unit == "seconds") *elapsed /= 60;
        if (unit == "h" || unit == "hours") *elapsed *= 60;
        append(std::to_string(static_cast<int>(std::min(*elapsed, 1000000000.0f))) + " min");
      }
    } else {
      append(state_text(find_(config.file_entity, "")));
      const auto raw=state_text(find_(config.finish_entity,""));const auto finish=finish_timestamp(raw);
      float minutes=NAN;
      if(now.is_valid() && finish>now.timestamp)minutes=(finish-now.timestamp+59)/60;
      else if(const auto remaining=parse_number<float>(raw);remaining && std::isfinite(*remaining) && *remaining>=0){
        const auto unit=state_text(find_(config.finish_entity,"unit_of_measurement"));
        const float factor=unit=="s" || unit=="sec" || unit=="seconds"?1.0f/60:unit=="h" || unit=="hours"?60:unit=="min" || unit=="minutes"?1:0;
        if(factor)minutes=std::ceil(std::min(*remaining*factor,1000000000.0f));
      }
      if(view.active && std::isfinite(minutes))append(std::string(es?"Termina en ":"Ends in ")+std::to_string(static_cast<unsigned long>(minutes))+" min");
    }
    set_text(view.detail, detail);
    const lv_opa_t opacity = view.active ? LV_OPA_COVER : 178;
    if (lv_obj_get_style_opa(view.card, LV_PART_MAIN) != opacity) {
      lv_obj_set_style_opa(view.card, opacity, 0);
      page_ui::widget_border(view.card, !view.active);
    }
  }
}

void HabbitRuntime::layout_widgets_() {
  std::array<lv_obj_t *, 6> cards{{calendar_card_, media_card_, goal_card_, progress_widgets_[0].card, progress_widgets_[1].card, reserve_card_}};
  const auto state = state_text(find_(media_config_.entity, ""));
  const std::array<bool, 6> eligible{{!calendar_config_.hide_without_events || calendar_has_week_event_,
      !media_config_.hide_when_idle || state == "playing" || state == "buffering", true,
      !widget_layout_.vacuum.hide_when_idle || progress_widgets_[0].active,
      !widget_layout_.printer.hide_when_idle || progress_widgets_[1].active, true}};
  int slot = 0;
  for (const auto id : widget_layout_.order) {
    if (!cards[id]) continue;
    const bool show = widget_layout_.enabled[id] && eligible[id] && slot < 3;
    lv_obj_update_flag(cards[id], LV_OBJ_FLAG_HIDDEN, !show);
    if (show) {
      const int y = CALENDAR_TOP + slot++ * (CALENDAR_HEIGHT + 16);
      if (lv_obj_get_y(cards[id]) != y) lv_obj_set_y(cards[id], y);
    }
  }
}
}
