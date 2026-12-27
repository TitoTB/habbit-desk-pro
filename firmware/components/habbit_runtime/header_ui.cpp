#include "habbit_runtime.h"
#include "page_ui.h"
#include "esphome/core/log.h"
#include "header_icons.h"
#include "weather_icons.h"
#include "esphome/components/unicode/unicode.h"
#include "esphome/components/wifi/wifi_component.h"
#include <cmath>
#include <cstdio>

namespace esphome::habbit_runtime {
namespace {
const font::Glyph *icon_glyph(font::Font *font, const char *text) {
  size_t length;
  return font->find_glyph(unicode::extract_unicode_codepoint(text, &length));
}
void text_if_changed(lv_obj_t *label, const std::string &text) {
  if (text != lv_label_get_text(label)) lv_label_set_text(label, text.c_str());
}
}

const char *HabbitRuntime::weather_icon_(const std::string &state) {
  using namespace weather_icons;
  if (state == "sunny") return clear_day;
  if (state == "clear-night") return clear_night;
  if (state == "partlycloudy") return partly_cloudy_day;
  if (state == "cloudy") return cloud;
  if (state == "rainy") return rainy;
  if (state == "pouring") return rainy_heavy;
  if (state == "snowy") return weather_snowy;
  if (state == "snowy-rainy") return rainy_snow;
  if (state == "fog") return foggy;
  if (state == "hail") return weather_hail;
  if (state == "lightning") return thunderstorm;
  if (state == "lightning-rainy") return thunderstorm;
  if (state == "windy") return air;
  if (state == "windy-variant") return air;
  return warning;
}
uint32_t HabbitRuntime::weather_color_(const std::string &state) {
  if (state == "sunny") return 0xFFD166;
  if (state == "clear-night") return 0xB8B4FF;
  if (state == "partlycloudy") return 0xF2D48A;
  if (state == "cloudy") return 0xB8C5D6;
  if (state == "rainy") return 0x64B5F6;
  if (state == "pouring") return 0x42A5F5;
  if (state == "snowy") return 0xE0F7FA;
  if (state == "snowy-rainy") return 0x9DDEF0;
  if (state == "fog") return 0xA7B3C2;
  if (state == "hail") return 0xB3E5FC;
  if (state == "lightning") return 0xCE93D8;
  if (state == "lightning-rainy") return 0xB388FF;
  if (state == "windy" || state == "windy-variant") return 0x80CBC4;
  if (state == "exceptional") return 0xFF8A80;
  return 0x94A3B8;  // No fresh state: neutral, rather than a weather indication.
}
std::string HabbitRuntime::weather_temperature_(float value) const {
  const bool fahrenheit = header_.temperature_unit == "fahrenheit";
  const char *suffix = fahrenheit ? " °F" : " °C";
  const auto *unit = find_(header_.weather_entity, "temperature_unit");
  if (!unit || !unit->fresh || !std::isfinite(value)) return std::string("--") + suffix;
  if (unit->state == "°F") value = (value - 32.0f) * (5.0f / 9.0f);
  else if (unit->state == "K") value -= 273.15f;
  else if (unit->state != "°C") return std::string("--") + suffix;
  if (fahrenheit) value = value * (9.0f / 5.0f) + 32.0f;
  if (!std::isfinite(value) || std::abs(value) > 1000) return std::string("--") + suffix;
  return std::to_string(std::lround(value)) + suffix;
}

namespace {
std::string date_text(const ESPTime &t, const HeaderConfig &h) {
  if (!t.is_valid()) return h.language == "es" ? "Sin fecha" : "Waiting for time";
  static const char *days_es[] = {"Domingo", "Lunes", "Martes", "Miércoles", "Jueves", "Viernes", "Sábado"};
  static const char *months_es[] = {"Enero", "Febrero", "Marzo", "Abril", "Mayo", "Junio", "Julio", "Agosto", "Septiembre", "Octubre", "Noviembre", "Diciembre"};
  static const char *days_en[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
  static const char *months_en[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
  char buffer[96];
  if (h.date_format == "iso") snprintf(buffer, sizeof(buffer), "%04u-%02u-%02u", t.year, t.month, t.day_of_month);
  else if (h.date_format == "short") snprintf(buffer, sizeof(buffer), "%02u/%02u/%04u", t.day_of_month, t.month, t.year);
  else if (h.language == "es") snprintf(buffer, sizeof(buffer), "%s, %u de %s", days_es[t.day_of_week - 1], t.day_of_month, months_es[t.month - 1]);
  else snprintf(buffer, sizeof(buffer), "%s, %u %s", days_en[t.day_of_week - 1], t.day_of_month, months_en[t.month - 1]);
  return buffer;
}
}
void HabbitRuntime::render_header_() {
  auto *strip = lv_obj_create(root_);
  lv_obj_remove_style_all(strip);
  lv_obj_set_size(strip, 1280, 80);
  lv_obj_set_style_bg_color(strip, lv_color_hex(preview_theme_ ? preview_theme_->style.header_background : page_ui::SURFACE_COLOR), 0);
  lv_obj_set_style_bg_opa(strip, preview_theme_ ? preview_theme_->style.header_opacity : page_ui::SURFACE_OPACITY, 0);
  lv_obj_set_style_border_width(strip, 1, 0);
  lv_obj_set_style_border_side(strip, LV_BORDER_SIDE_BOTTOM, 0);
  lv_obj_set_style_border_color(strip, lv_color_hex(0xEAF5FF), 0);
  lv_obj_set_style_border_opa(strip, 42, 0);
  lv_obj_remove_flag(strip, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(strip, LV_OBJ_FLAG_CLICKABLE);
  auto label = [this](lv_obj_t *parent, const char *text, bool icon) {
    auto *obj = lv_label_create(parent);
    lv_obj_set_style_text_font(obj, (icon ? header_icons_ : offline_font_)->get_lv_font(), 0);
    lv_obj_set_style_text_color(obj, lv_color_hex(preview_theme_ ? preview_theme_->style.header_foreground : 0xF1F5F9), 0);
    lv_label_set_text(obj, text);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
  };
  header_temperature_ = label(strip, "", false);
  lv_obj_set_style_text_font(header_temperature_, pairing_ip_font_->get_lv_font(), 0);
  lv_obj_align(header_temperature_, LV_ALIGN_LEFT_MID, 24, 0);
  header_weather_ = label(strip, "", true);
  lv_obj_set_style_text_font(header_weather_, weather_icons_->get_lv_font(), 0);
  lv_label_set_text(header_weather_, weather_icons::warning);
  lv_obj_set_width(header_weather_, 36);
  lv_obj_align(header_weather_, LV_ALIGN_LEFT_MID, 24, 0);
  header_date_ = label(strip, "", false);
  lv_obj_set_width(header_date_, 700);
  lv_label_set_long_mode(header_date_, LV_LABEL_LONG_DOT);
  lv_obj_align(header_date_, LV_ALIGN_LEFT_MID, 80, 0);
  header_weather_button_ = lv_button_create(strip);
  lv_obj_remove_style_all(header_weather_button_);
  lv_obj_set_pos(header_weather_button_, 12, 0);
  lv_obj_set_height(header_weather_button_, 80);
  lv_obj_remove_flag(header_weather_button_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(header_weather_button_, LV_OBJ_FLAG_PRESS_LOCK);
  observe_interaction_(header_weather_button_);
  lv_obj_add_event_cb(header_weather_button_, header_event_, LV_EVENT_CLICKED, this);
  auto button = [this, strip, &label](int x, int width, int action, const char *icon, lv_obj_t **out) {
    auto *obj = lv_button_create(strip);
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, 8); lv_obj_set_size(obj, width, 64);
    lv_obj_set_style_radius(obj, 12, 0);
    lv_obj_set_user_data(obj, reinterpret_cast<void *>(static_cast<intptr_t>(action)));
    lv_obj_add_event_cb(obj, header_event_, LV_EVENT_CLICKED, this);
    *out = label(obj, icon, true);
    lv_obj_align(*out, LV_ALIGN_LEFT_MID, 14, 0);
    return obj;
  };
  button(1010, 64, 3, icons::microphone, &header_microphone_);
  lv_obj_set_width(header_microphone_, 36);
  if (const auto *glyph = icon_glyph(header_icons_, icons::microphone)) {
    lv_obj_align(header_microphone_, LV_ALIGN_LEFT_MID, 14 + (36 - glyph->width) / 2 - glyph->offset_x, 0);
  }
  header_wifi_ = label(strip, icons::wifi_strength_outline, true);
  lv_obj_set_width(header_wifi_, 36);
  button(1138, 64, 2, icons::volume_high, &header_volume_);
  lv_obj_set_width(header_volume_, 36);
  header_battery_ = label(strip, icons::power_plug, true);
  lv_obj_set_width(header_battery_, 36);
  lv_label_set_long_mode(header_battery_, LV_LABEL_LONG_CLIP);
  header_percentage_ = label(strip, "", false);
  lv_obj_align(header_percentage_, LV_ALIGN_RIGHT_MID, -24, 0);
  button(0, 64, 4, icons::cog, &header_settings_);
  lv_obj_set_width(header_settings_, 36);
  if (const auto *glyph = icon_glyph(header_icons_, icons::cog))
    lv_obj_align(header_settings_, LV_ALIGN_LEFT_MID, 14 + (36 - glyph->width) / 2 - glyph->offset_x, 0);
  refresh_header_();
}
void HabbitRuntime::header_event_(lv_event_t *event) {
  auto *self = static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
  auto *target = static_cast<lv_obj_t *>(lv_event_get_current_target(event));
  if (self->connection_screen_ != ConnectionScreen::ONLINE) return;
  if (target == self->header_weather_button_) {
    self->show_weather_page_(true);
    return;
  }
  const int kind = static_cast<int>(reinterpret_cast<intptr_t>(lv_obj_get_user_data(target)));
  if (kind == 2 && self->assist_player_) {
    auto call = self->assist_player_->make_call();
    call.set_command(self->assist_player_->is_muted() ? media_player::MEDIA_PLAYER_COMMAND_UNMUTE :
                                                       media_player::MEDIA_PLAYER_COMMAND_MUTE);
    call.perform();
  } else if (kind == 3) {
    self->assist_trigger_.trigger();
  } else if (kind == 4) {
    self->set_settings_page(true);
    return;
  }
  self->refresh_header_();
}
void HabbitRuntime::refresh_header_() {
  if (!header_date_ || !header_clock_) return;
  const bool es = header_.language == "es";
  text_if_changed(header_date_, date_text(header_clock_->now(), header_));
  auto *weather = find_(header_.weather_entity, "");
  const std::string weather_state = weather && weather->fresh ? weather->state : "";
  const auto *temperature = find_(header_.weather_entity, "temperature");
  const bool weather_available = !weather_state.empty() && weather_state != "unavailable" && weather_state != "unknown";
  const auto value = weather_available && temperature && temperature->fresh
                         ? parse_number<float>(temperature->state) : optional<float>();
  const std::string temperature_text = weather_temperature_(value.value_or(NAN));
  if (temperature_text != lv_label_get_text(header_temperature_)) {
    lv_label_set_text(header_temperature_, temperature_text.c_str());
    ESP_LOGD("habbit_runtime", "Outdoor temperature: %s", temperature_text.c_str());
  }
  lv_obj_update_layout(header_temperature_);
  const int weather_x = 24 + lv_obj_get_width(header_temperature_) + 16;

  const char *weather_symbol = weather_icon_(weather_state);
  text_if_changed(header_weather_, weather_symbol);
  page_ui::text_color_if_changed(header_weather_,weather_color_(weather_state));
  const auto *weather_glyph = icon_glyph(weather_icons_, weather_symbol);
  lv_obj_align(header_weather_, LV_ALIGN_LEFT_MID, weather_x - (weather_glyph ? weather_glyph->offset_x : 0), 0);
  auto *wifi = wifi::global_wifi_component;
  const bool online = wifi->is_connected();
  const int rssi = online ? wifi->wifi_rssi() : -127;
  const char *signal = !online ? icons::wifi_strength_off_outline : rssi >= -55 ? icons::wifi_strength_4 : rssi >= -67 ? icons::wifi_strength_3 : rssi >= -75 ? icons::wifi_strength_2 : rssi >= -85 ? icons::wifi_strength_1 : icons::wifi_strength_outline;
  text_if_changed(header_wifi_, signal);
  const int percent = local_volume_percent_();
  bool muted = !assist_player_ || assist_player_->is_muted();
  text_if_changed(header_volume_, muted || percent == 0 ? icons::volume_off : percent < 34 ? icons::volume_low : percent < 67 ? icons::volume_medium : icons::volume_high);
  const bool assist_active = real_assist_state_ != 0 || assist_announcing_;
  page_ui::text_color_if_changed(header_microphone_,assist_active ? 0x5EEAD4 : 0xF1F5F9);
  const auto *settings_glyph = icon_glyph(header_icons_, icons::cog);
  const int settings_width = settings_glyph ? settings_glyph->width : 36;
  const int settings_x = 1280 - 24 - settings_width;
  lv_obj_set_x(lv_obj_get_parent(header_settings_), settings_x - 14 - (36 - settings_width) / 2);

  const float battery = battery_level_ != nullptr ? battery_level_->state : NAN;
  const bool has_level = std::isfinite(battery) && battery >= 0 && battery <= 100;
  const bool show_power = header_.show_power_indicator;
  lv_obj_update_flag(header_battery_, LV_OBJ_FLAG_HIDDEN, !show_power);
  lv_obj_update_flag(header_percentage_, LV_OBJ_FLAG_HIDDEN, !show_power || !has_level);

  // Pack from the gear or the left edge of the power indicator, whichever comes next.
  int right_group_x = settings_x;
  if (show_power) {
    static const char *levels[] = {icons::battery_outline, icons::battery_10, icons::battery_20, icons::battery_30, icons::battery_40, icons::battery_50, icons::battery_60, icons::battery_70, icons::battery_80, icons::battery_90, icons::battery};
    const int charge = has_level ? std::lround(battery) : 0;
    const char *power_symbol = has_level ? levels[charge / 10] : icons::power_plug;
    text_if_changed(header_battery_, power_symbol);
    const auto *power_glyph = icon_glyph(header_icons_, power_symbol);
    const int icon_width = power_glyph ? power_glyph->offset_x + power_glyph->width : 36;
    lv_obj_set_width(header_battery_, icon_width);
    text_if_changed(header_percentage_, has_level ? std::to_string(charge) + "%" : "");
    lv_obj_update_layout(header_percentage_);
    const int power_right = settings_x - 32;
    lv_obj_align(header_percentage_, LV_ALIGN_RIGHT_MID, power_right - 1280, 0);
    const int power_width = icon_width + (has_level ? 12 + lv_obj_get_width(header_percentage_) : 0);
    right_group_x = power_right - power_width;
    lv_obj_align(header_battery_, LV_ALIGN_LEFT_MID, right_group_x, 0);
  }
  lv_obj_set_x(lv_obj_get_parent(header_volume_), right_group_x - 32 - 36 - 14);
  lv_obj_align(header_wifi_, LV_ALIGN_LEFT_MID, right_group_x - 2 * (32 + 36), 0);
  const int microphone_x = right_group_x - 3 * (32 + 36);
  lv_obj_set_x(lv_obj_get_parent(header_microphone_), microphone_x - 14);
  const int date_x = weather_x + 36 + 20;
  lv_obj_set_width(header_weather_button_, date_x - 22);
  const int date_width = std::max(0, microphone_x - 24 - date_x);
  lv_obj_align(header_date_, LV_ALIGN_LEFT_MID, date_x, 0);
  lv_obj_set_width(header_date_, date_width);
}
}  // namespace esphome::habbit_runtime
