#include "habbit_runtime.h"
#include "page_ui.h"
#include "mdi_icons.h"
#include "esphome/core/log.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace esphome::habbit_runtime {
using namespace page_ui;
namespace {
lv_obj_t *home_mdi_icon(lv_obj_t *button, const std::string &name, MdiFont *fallback, uint32_t color) {
  constexpr int target = 64;
  const auto *icon = find_mdi_icon(name.empty() ? "mdi:power" : name);
  auto *font = load_mdi_font(target);
  if (!font) font = fallback;
  auto *symbol = lv_label_create(button);
  lv_obj_set_style_text_color(symbol, lv_color_hex(color), 0);
  lv_obj_set_style_pad_all(symbol, 0, 0);
  lv_font_glyph_dsc_t ink{};
  const auto measure = [&](MdiFont *candidate) {
    return candidate && icon && lv_font_get_glyph_dsc(candidate->get_lv_font(), &ink, icon->codepoint, 0);
  };
  if (measure(font)) {
    const int extent = std::max<int>(ink.box_w, ink.box_h);
    // Tiny TTF includes a one-pixel bitmap guard. Fit actual ink, preserving
    // aspect ratio, before rasterizing; never enlarge a 36 px bitmap.
    int size = std::clamp<int>(std::lround(target * (target - 1.0f) / std::max(1, extent - 1)), 1, 256);
    if (auto *native = load_mdi_font(size); measure(native)) {
      font = native;
      const int rendered = std::max<int>(ink.box_w, ink.box_h);
      if (rendered > target) {
        size = std::max(1, size - static_cast<int>(std::ceil((rendered - target) * size / static_cast<float>(rendered - 1))));
        if (auto *smaller = load_mdi_font(size); measure(smaller)) font = smaller;
      }
    }
  }
  lv_obj_set_style_text_font(symbol, font->get_lv_font(), 0);
  lv_label_set_text(symbol, icon ? icon->glyph : "");
  if (measure(font)) {
    // Center the visible drawing, including asymmetric bearings/baselines.
    const auto *native = font->get_lv_font();
    const int x = (lv_obj_get_style_width(button, LV_PART_MAIN) - ink.box_w) / 2 - ink.ofs_x;
    const int y = (lv_obj_get_style_height(button, LV_PART_MAIN) - ink.box_h) / 2 -
        (native->line_height - native->base_line - ink.box_h - ink.ofs_y);
    lv_obj_set_pos(symbol, x, y);
  } else lv_obj_center(symbol);
  return symbol;
}

enum FavoriteAction {
  ACTION_LIGHT, ACTION_COVERS, ACTION_PRINTER, ACTION_TEMPERATURE_CONTROL, ACTION_DEVICES,
  ACTION_COVER_FIRST = 10, ACTION_CLOSE_POPUP = 20, ACTION_FAN, ACTION_CLIMATE, ACTION_PRINTER_POWER = 30,
};

struct DeviceDefinition {
  std::string FavoritesConfig::*entity;
  const char *es, *en;
  FavoriteAction action;
};
constexpr DeviceDefinition DEVICES[] = {
    {&FavoritesConfig::light, "Luz del estudio", "Study light", ACTION_LIGHT},
    {&FavoritesConfig::cover1, "Estor 1", "Blind 1", ACTION_COVERS},
    {&FavoritesConfig::cover2, "Estor 2", "Blind 2", ACTION_COVERS},
    {&FavoritesConfig::fan, "Ventilador", "Fan", ACTION_FAN},
    {&FavoritesConfig::climate, "Calefacción", "Heating", ACTION_CLIMATE},
    {&FavoritesConfig::printer, "Impresora 3D", "3D printer", ACTION_PRINTER},
};
constexpr const char *COVER_ES[] = {"Abrir", "Parar", "Cerrar"};
constexpr const char *COVER_EN[] = {"Open", "Stop", "Close"};

bool active_state(const std::string &state) {
  return state != "off" && state != "closed" && state != "idle" && state != "standby";
}
}

bool HabbitRuntime::favorite_available_(const std::string &entity) const {
  const auto *state = find_(entity, "");
  return connected_ && state && state->fresh && !state->state.empty() &&
      state->state != "unknown" && state->state != "unavailable";
}

std::string HabbitRuntime::favorite_cover_text_(const std::string &entity) const {
  const bool es = header_.language == "es";
  if (!favorite_available_(entity)) return es ? "Sin datos" : "No data";
  const auto &state = find_(entity, "")->state;
  std::string text = state == "closed" ? (es ? "Cerrado" : "Closed") : state == "opening" ? (es ? "Abriendo" : "Opening") :
      state == "closing" ? (es ? "Cerrando" : "Closing") : (es ? "Abierto" : "Open");
  const auto *position = find_(entity, "current_position");
  if (position && position->fresh) {
    auto value = parse_number<float>(position->state);
    if (value && std::isfinite(*value)) text += " · " + std::to_string(static_cast<int>(std::round(*value))) + "%";
  }
  return text;
}

void HabbitRuntime::bind_favorite_action_(lv_obj_t *obj, int action) {
  lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_user_data(obj, this);
  lv_obj_add_event_cb(obj, favorite_event_, LV_EVENT_CLICKED, reinterpret_cast<void *>(static_cast<intptr_t>(action)));
}

lv_obj_t *HabbitRuntime::favorite_button_(lv_obj_t *parent, int action, int x, int y, int width, int height,
                                         const char *caption) {
  auto *obj = lv_button_create(parent);
  lv_obj_remove_style_all(obj);
  lv_obj_set_pos(obj, x, y);
  lv_obj_set_size(obj, width, height);
  lv_obj_set_style_radius(obj, 24, 0);
  if (caption && action != ACTION_CLOSE_POPUP) {
    lv_obj_set_style_bg_color(obj, lv_color_hex(0x173B50), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(obj, 75, LV_STATE_PRESSED);
  }
  bind_favorite_action_(obj, action);
  if (caption) lv_obj_center(label(obj, offline_font_, caption, 0xFFFFFF, 0, 0, width));
  return obj;
}

void HabbitRuntime::build_device_entries_() {
  device_entries_ = favorites_.devices;
  if (favorites_.custom_devices) return;
  for (const auto &definition : DEVICES) {
    const auto &entity = favorites_.*definition.entity;
    if (entity.empty()) continue;
    FavoritesConfig::Item item; item.entity = entity; item.entities = {entity};
    item.name = header_.language == "es" ? definition.es : definition.en;
    item.action = definition.action == ACTION_COVERS || definition.action == ACTION_PRINTER ? "detail" : "toggle";
    item.icon = definition.action == ACTION_LIGHT ? "google:light" : definition.action == ACTION_COVERS ? "google:blinds" :
      definition.action == ACTION_PRINTER ? "google:deployed_code" : definition.action == ACTION_FAN ? "google:mode_fan" : "google:mode_heat";
    device_entries_.push_back(std::move(item));
  }
}

void HabbitRuntime::render_favorites_() {
  favorite_buttons_.fill(nullptr); favorite_symbols_.fill(nullptr);
  custom_favorite_buttons_.clear(); custom_favorite_symbols_.clear();
  device_detail_ = nullptr; device_controls_.clear(); device_entries_.clear();
  favorite_opacity_.fill(-1); favorite_fan_selected_ = false;
  favorite_overlay_ = favorite_panel_ = favorite_title_ = nullptr;
  favorite_printer_status_ = favorite_printer_button_ = nullptr;
  favorite_cover_rows_.fill(nullptr); favorite_cover_status_.fill(nullptr);
  if (!favorites_.enabled || !favorite_icon_images_[0] || !favorite_ha_logo_) return;

  build_device_entries_();
  // Five equal hit areas share the horizontal grid of the widgets above.
  for (int i = 0; !favorites_.custom && i < 5; i++) {
    // Center y=632 matches the badges (600..663), including optical bounds.
    favorite_buttons_[i] = favorite_button_(root_, i, FAVORITE_LEFT + i * FAVORITE_STEP, 584, FAVORITE_BUTTON_WIDTH, 96, nullptr);
    auto *symbol = lv_image_create(favorite_buttons_[i]);
    lv_image_set_src(symbol, (i == 4 ? favorite_ha_logo_ : favorite_icon_images_[i])->get_lv_image_dsc());
    lv_obj_set_style_image_recolor(symbol, lv_color_hex(preview_theme_ ? preview_theme_->style.favorite_foreground : 0xFFFFFF), 0);
    lv_obj_set_style_image_recolor_opa(symbol, LV_OPA_COVER, 0);
    if (i == 4) lv_obj_set_style_image_opa(symbol, preview_theme_ ? preview_theme_->style.favorite_opacity : 115, 0);
    lv_obj_center(symbol);
    lv_obj_remove_flag(symbol, LV_OBJ_FLAG_CLICKABLE);
    favorite_symbols_[i] = symbol;
  }
  if (favorites_.custom) {
    const int count = favorites_.items.size();
    // Keep the five Home slots fixed; unused favorite slots remain on the left.
    const int first_slot = 4 - count;
    for (int i = 0; i <= count; ++i) {
      auto *button = favorite_button_(root_, i == count ? ACTION_DEVICES : 100 + i,
          FAVORITE_LEFT + (first_slot + i) * FAVORITE_STEP, 584, FAVORITE_BUTTON_WIDTH, 96, nullptr);
      if (i == count) {
        favorite_buttons_[ACTION_DEVICES] = button;
        auto *symbol = lv_image_create(button);
        lv_image_set_src(symbol, favorite_ha_logo_->get_lv_image_dsc());
        lv_obj_set_style_image_recolor(symbol, lv_color_hex(preview_theme_ ? preview_theme_->style.favorite_foreground : 0xFFFFFF), 0);
        lv_obj_set_style_image_recolor_opa(symbol, LV_OPA_COVER, 0);
        lv_obj_set_style_image_opa(symbol, preview_theme_ ? preview_theme_->style.favorite_opacity : 115, 0);
        lv_obj_center(symbol);
        lv_obj_remove_flag(symbol, LV_OBJ_FLAG_CLICKABLE);
      } else {
        const int original = original_favorite_icon(favorites_.items[i].icon);
        lv_obj_t *symbol;
        if (original >= 0) {
          symbol = lv_image_create(button);
          lv_image_set_src(symbol, favorite_icon_images_[original]->get_lv_image_dsc());
          lv_obj_set_style_image_recolor(symbol, lv_color_hex(preview_theme_ ? preview_theme_->style.favorite_foreground : 0xFFFFFF), 0);
          lv_obj_set_style_image_recolor_opa(symbol, LV_OPA_COVER, 0);
        } else {
          symbol = home_mdi_icon(button, favorites_.items[i].icon, mdi_icons_, preview_theme_ ? preview_theme_->style.favorite_foreground : 0xFFFFFF);
        }
        if (original >= 0) lv_obj_center(symbol);
        lv_obj_remove_flag(symbol, LV_OBJ_FLAG_CLICKABLE);
        custom_favorite_buttons_.push_back(button);
        custom_favorite_symbols_.push_back(symbol);
      }
    }
  }
  ESP_LOGI("habbit_runtime", "Favorites: 4 controls + HA, center_y=632 icons=64 HA=56/115, widgets reserved above y=560");

  favorite_overlay_ = lv_obj_create(root_);
  lv_obj_remove_style_all(favorite_overlay_);
  lv_obj_set_size(favorite_overlay_, 1280, 720);
  lv_obj_set_style_bg_color(favorite_overlay_, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(favorite_overlay_, 145, 0);
  lv_obj_remove_flag(favorite_overlay_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(favorite_overlay_, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(favorite_overlay_, LV_OBJ_FLAG_HIDDEN);
}

void HabbitRuntime::show_legacy_device_detail_(int kind) {
  FavoritesConfig::Item item;
  item.action = "detail";
  item.name = kind == ACTION_COVERS ? (header_.language == "es" ? "Estores" : "Blinds") : "Impresora 3D";
  if (kind == ACTION_COVERS) {
    for (const auto *entity : {&favorites_.cover1, &favorites_.cover2}) if (!entity->empty()) item.entities.push_back(*entity);
  } else if (!favorites_.printer.empty()) item.entities.push_back(favorites_.printer);
  if (item.entities.empty()) return;
  item.entity = item.entities.front(); show_device_detail_(item);
}

void HabbitRuntime::render_devices_page_() {
  devices_page_ = nullptr; device_tiles_.clear(); device_page_index_ = 0;
  if (!favorite_buttons_[ACTION_DEVICES]) return;
  devices_page_ = render_detail_page_();
  label(devices_page_, assist_answer_font_, header_.language == "es" ? "Dispositivos" : "Devices", WHITE, 48, 39, 800, LV_TEXT_ALIGN_LEFT);
  add_page_home_button_(devices_page_, [](lv_event_t *event) {
    static_cast<HabbitRuntime *>(lv_event_get_user_data(event))->set_devices_page(false);
  });
  device_tiles_.resize(9);
  for (size_t slot = 0; slot < 9; ++slot) {
    auto &tile = device_tiles_[slot];
    tile.card = detail_panel(devices_page_, 170 + (slot % 3) * 320, 128 + (slot / 3) * 176, 300, 160, 16);
    lv_obj_set_style_border_width(tile.card, 0, 0);
    lv_obj_add_flag(tile.card, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_user_data(tile.card, reinterpret_cast<void *>(slot));
    lv_obj_add_event_cb(tile.card, device_page_event_, LV_EVENT_CLICKED, this);
    tile.title = label(tile.card, calendar_title_font_ ? calendar_title_font_ : offline_font_, "", WHITE, 20, 0, 260);
    lv_label_set_long_mode(tile.title, LV_LABEL_LONG_DOT); lv_obj_align(tile.title, LV_ALIGN_CENTER, 0, -22);
    tile.status = label(tile.card, offline_font_, "", WHITE, 20, 0, 260);
    lv_label_set_long_mode(tile.status, LV_LABEL_LONG_DOT); lv_obj_align(tile.status, LV_ALIGN_CENTER, 0, 22);
  }
  auto pager = [this](const char *text, int x, intptr_t command) {
    auto *button = label(devices_page_, offline_font_, text, WHITE, x, 660, 90);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE); lv_obj_set_ext_click_area(button, 12);
    lv_obj_set_user_data(button, reinterpret_cast<void *>(command));
    lv_obj_add_event_cb(button, device_page_event_, LV_EVENT_CLICKED, this); return button;
  };
  devices_previous_ = pager("<", 442, -1); devices_next_ = pager(">", 748, -2);
  devices_counter_ = label(devices_page_, offline_font_, "", WHITE, 540, 660, 200);
  if (device_entries_.empty()) {
    auto *empty = label(devices_page_, offline_font_, header_.language == "es" ? "Añade dispositivos desde Home Assistant" : "Add devices in Home Assistant", WHITE, 0, 0, 1000);
    lv_obj_center(empty);
  }
  update_device_page_();
}

bool HabbitRuntime::devices_page_visible_() const {
  return devices_page_ && !lv_obj_has_flag(devices_page_, LV_OBJ_FLAG_HIDDEN);
}

void HabbitRuntime::set_devices_page(bool show) {
  if (!show) {
    hide_device_detail_();
    if (devices_page_visible_()) {
      lv_obj_add_flag(devices_page_, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(favorite_overlay_, LV_OBJ_FLAG_HIDDEN);
    }
    return;
  }
  if (!devices_page_ || devices_page_visible_() || connection_screen_ != ConnectionScreen::ONLINE || assist_popup_visible_) return;
  show_weather_page_(false);
  close_history_page_();
  set_calendar_page(false);
  set_media_page(false);
  lv_obj_add_flag(favorite_overlay_, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(devices_page_);
  lv_obj_remove_flag(devices_page_, LV_OBJ_FLAG_HIDDEN);
  unsigned count = 0;
  for (const auto &tile : device_tiles_) if (tile.card) ++count;
  ESP_LOGD("habbit.devices", "Devices page opened: %u cards", count);
  refresh_devices_page_();
}

void HabbitRuntime::refresh_devices_page_() {
  if (!devices_page_visible_()) return;
  update_device_page_();
}

void HabbitRuntime::refresh_favorites_() {
  if (favorites_.enabled && favorites_.custom) {
    bool fan = false;
    if (favorite_available_(favorites_.temperature)) {
      const auto value = parse_number<float>(find_(favorites_.temperature, "")->state);
      if (value && std::isfinite(*value)) {
        float temperature = *value;
        const auto *unit = find_(favorites_.temperature, "unit_of_measurement");
        if (unit && unit->fresh && (unit->state == "°F" || unit->state == "F")) temperature = (temperature - 32) * (5.0f / 9.0f);
        fan = !favorites_.fan.empty() && temperature >= favorites_.fan_threshold;
      }
    }
    for (size_t i = 0; i < favorites_.items.size(); ++i) {
      const auto &item = favorites_.items[i];
      const auto &entity = item.action == "habbit.temperature" ? (fan ? favorites_.fan : favorites_.climate) : item.entity;
      bool available = favorite_available_(entity);
      const auto active_for_favorite = [](const std::string &id, const std::string &state, bool grouped) {
        if (id.rfind("vacuum.", 0) == 0) return state == "cleaning" || state == "returning";
        return grouped ? device_active(id, state) : active_state(state);
      };
      bool active = available && active_for_favorite(entity, find_(entity, "")->state, false);
      if (item.action == "habbit.covers") {
        available = false; active = false;
        for (const auto *cover : {&favorites_.cover1, &favorites_.cover2}) {
          if (favorite_available_(*cover)) {
            available = true; active = active || active_state(find_(*cover, "")->state);
          }
        }
      }
      if (item.entities.size() > 1) {
        available = false; active = false;
        for (const auto &member : item.entities) if (favorite_available_(member)) {
          available = true;
          active = active || active_for_favorite(member, find_(member, "")->state, true);
        }
      }
      const int opacity = !available ? 64 : active ? 255 : (preview_theme_ ? preview_theme_->style.favorite_opacity : 115);
      if (preview_theme_ && preview_theme_->star_wars) {
        const auto color = active ? preview_theme_->active_device_foreground : preview_theme_->style.favorite_foreground;
        auto *symbol = custom_favorite_symbols_[i];
        if (original_favorite_icon(item.icon) >= 0) {
          const auto next = lv_color_hex(color);
          if (!lv_color_eq(lv_obj_get_style_image_recolor(symbol, LV_PART_MAIN), next))
            lv_obj_set_style_image_recolor(symbol, next, 0);
        } else page_ui::text_color_if_changed(symbol, color);
      }
      if (original_favorite_icon(item.icon) >= 0) {
        page_ui::image_opacity_if_changed(custom_favorite_symbols_[i],opacity);
        if (item.icon == "habbit:temperature" && fan != favorite_fan_selected_) {
          lv_image_set_src(custom_favorite_symbols_[i], favorite_icon_images_[fan ? 4 : 3]->get_lv_image_dsc());
          lv_obj_center(custom_favorite_symbols_[i]);
        }
      } else page_ui::text_opacity_if_changed(custom_favorite_symbols_[i],opacity);
      if (available) lv_obj_remove_state(custom_favorite_buttons_[i], LV_STATE_DISABLED);
      else lv_obj_add_state(custom_favorite_buttons_[i], LV_STATE_DISABLED);
    }
    favorite_fan_selected_ = fan;
  }
  if (!favorites_.enabled) return;
  if (!favorites_.custom && favorite_symbols_[0]) {
    if (!connected_) lv_obj_add_flag(favorite_overlay_, LV_OBJ_FLAG_HIDDEN);
    bool fan_selected = false;
    if (favorite_available_(favorites_.temperature)) {
      const auto value = parse_number<float>(find_(favorites_.temperature, "")->state);
      if (value && std::isfinite(*value)) {
        float temperature = *value;
        const auto *unit = find_(favorites_.temperature, "unit_of_measurement");
        if (unit && unit->fresh && (unit->state == "°F" || unit->state == "F")) temperature = (temperature - 32) * (5.0f / 9.0f);
        fan_selected = !favorites_.fan.empty() && temperature >= favorites_.fan_threshold;
      }
    }
    if (fan_selected != favorite_fan_selected_) {
      favorite_fan_selected_ = fan_selected;
      lv_image_set_src(favorite_symbols_[3], favorite_icon_images_[fan_selected ? 4 : 3]->get_lv_image_dsc());
      lv_obj_center(favorite_symbols_[3]);
      favorite_opacity_[3] = -1;
    }
    const std::string *primary[] = {&favorites_.light, &favorites_.cover1, &favorites_.printer,
        favorite_fan_selected_ ? &favorites_.fan : &favorites_.climate};
    for (int i = 0; i < 4; i++) {
      bool available = favorite_available_(*primary[i]);
      bool active = available && active_state(find_(*primary[i], "")->state);
      if (i == 1 && favorite_available_(favorites_.cover2)) {
        available = true; active = active || active_state(find_(favorites_.cover2, "")->state);
      }
      const int opacity = !available ? 64 : active ? 255 : (preview_theme_ ? preview_theme_->style.favorite_opacity : 115);
      page_ui::image_opacity_if_changed(favorite_symbols_[i],opacity);
      if (available) lv_obj_remove_state(favorite_buttons_[i], LV_STATE_DISABLED);
      else lv_obj_add_state(favorite_buttons_[i], LV_STATE_DISABLED);
      if (favorite_opacity_[i] != opacity) {
        favorite_opacity_[i] = opacity;
        ESP_LOGD("habbit_runtime", "Favorite %d: available=%d active=%d opacity=%d entity=%s", i,
                 available, active, opacity, primary[i]->c_str());
      }
    }
  }
}

void HabbitRuntime::favorite_event_(lv_event_t *event) {
  auto *target = static_cast<lv_obj_t *>(lv_event_get_current_target(event));
  auto *self = static_cast<HabbitRuntime *>(lv_obj_get_user_data(target));
  int action = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(event)));
  if (action == ACTION_CLOSE_POPUP) { lv_obj_add_flag(self->favorite_overlay_, LV_OBJ_FLAG_HIDDEN); return; }
  if (self->connection_screen_ != ConnectionScreen::ONLINE || self->assist_popup_visible_) return;
  if (action == ACTION_DEVICES) { self->set_devices_page(true); return; }
  if (action >= ACTION_LIGHT && action <= ACTION_TEMPERATURE_CONTROL) {
    const auto &entity = action == ACTION_LIGHT ? self->favorites_.light : action == ACTION_COVERS ? self->favorites_.cover1 :
      action == ACTION_PRINTER ? self->favorites_.printer : self->favorite_fan_selected_ ? self->favorites_.fan : self->favorites_.climate;
    if (self->activate_device_entity_(entity)) return;
  }
  if ((action >= 100 && action < 108 && self->favorites_.custom) ||
      (action >= 200)) {
    const bool menu = action >= 200;
    const size_t index = action - (menu ? 200 : 100);
    if (menu) { self->activate_device_(index); return; }
    const auto &items = self->favorites_.items;
    if (index >= items.size()) return;
    const auto &item = items[index];
    const auto &target_entity = item.action == "habbit.temperature" && !self->favorites_.custom_devices ?
        (self->favorite_fan_selected_ ? self->favorites_.fan : self->favorites_.climate) : item.entity;
    if (self->activate_device_entity_(target_entity)) return;
    if (item.action == "detail") { self->show_device_detail_(item); return; }
    if (item.action == "toggle") { self->toggle_device_(item); return; }
    if (item.action == "habbit.covers") action = ACTION_COVERS;
    else if (item.action == "habbit.printer") action = ACTION_PRINTER;
    else if (item.action == "habbit.temperature") action = ACTION_TEMPERATURE_CONTROL;
    else {
      if (self->favorite_available_(item.entity)) self->call_homeassistant_service(item.action, {{"entity_id", item.entity}});
      return;
    }
  }
  if (action == ACTION_COVERS || action == ACTION_PRINTER) { self->show_legacy_device_detail_(action); return; }
  std::string entity, service;
  if (action == ACTION_LIGHT) { entity = self->favorites_.light; service = "light.toggle"; }
  else if (action == ACTION_FAN || action == ACTION_CLIMATE || action == ACTION_TEMPERATURE_CONTROL) {
    const bool fan = action == ACTION_FAN || (action == ACTION_TEMPERATURE_CONTROL && self->favorite_fan_selected_);
    entity = fan ? self->favorites_.fan : self->favorites_.climate;
    service = fan ? "fan.toggle" : "climate.toggle";
  } else if (action == ACTION_PRINTER_POWER) { entity = self->favorites_.printer; service = "switch.toggle"; }
  else if (action >= ACTION_COVER_FIRST && action < ACTION_COVER_FIRST + 6) {
    const int row = (action - ACTION_COVER_FIRST) / 3, control = (action - ACTION_COVER_FIRST) % 3;
    entity = row == 0 ? self->favorites_.cover1 : self->favorites_.cover2;
    const char *services[] = {"cover.open_cover", "cover.stop_cover", "cover.close_cover"};
    service = services[control];
  }
  if (service.empty() || !self->favorite_available_(entity)) return;
  ESP_LOGI("habbit_runtime", "Favorite action: %s", service.c_str());
  self->call_homeassistant_service(service, {{"entity_id", entity}});
}
}  // namespace esphome::habbit_runtime
