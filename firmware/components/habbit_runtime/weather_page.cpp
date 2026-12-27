#include "habbit_runtime.h"
#include "header_icons.h"
#include "page_ui.h"
#include "esphome/components/api/homeassistant_service.h"
#include "esphome/core/log.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>

namespace esphome::habbit_runtime {
using namespace page_ui;
namespace {
constexpr char TAG[] = "habbit.weather";
constexpr int PANEL_WIDTH = 1184, PANEL_HEIGHT = 520, PANEL_RADIUS = 24;
constexpr int CARD_WIDTH = 150, CARD_HEIGHT = 365, GAP = 13, CARD_TOP = 66;
constexpr int ICON_SIZE = 100, ICON_TOP = 82, LOW_WIDTH = 108;

int date_key(const ESPTime &date) {
  return date.year * 10000 + date.month * 100 + date.day_of_month;
}

ESPTime forecast_date(std::string_view text) {
  ESPTime date{};
  if (text.size() < 10 || !ESPTime::strptime(text.data(), 10, date) || !date.is_valid(false, false)) return {};
  // Preserve calendar dates as given. ISO timestamps with an offset are
  // converted to the same local timezone used by the home clock.
  if (text.size() == 10) {
    date.recalc_timestamp_utc(false);
    return date.timestamp > 0 ? ESPTime::from_epoch_utc(date.timestamp) : ESPTime{};
  }
  if (text.size() < 16 || (text[10] != 'T' && text[10] != ' ')) return {};
  char wall_time[17];
  text.copy(wall_time, 16);
  wall_time[10] = ' ';
  wall_time[16] = '\0';
  if (!ESPTime::strptime(wall_time, 16, date) || !date.is_valid(false, false)) return {};
  const auto offset_at = text.find_first_of("Z+-", 16);
  if (offset_at == std::string_view::npos) {
    date.recalc_timestamp_local();
  } else {
    date.recalc_timestamp_utc(false);
    const auto offset = text.substr(offset_at);
    if (offset != "Z") {
      unsigned hours = 0, minutes = 0;
      if (offset.size() != 6 || sscanf(offset.data() + 1, "%2u:%2u", &hours, &minutes) != 2 ||
          hours > 23 || minutes > 59) return {};
      const int seconds = static_cast<int>(hours * 3600 + minutes * 60);
      date.timestamp += offset.front() == '+' ? -seconds : seconds;
    }
  }
  return date.timestamp > 0 ? ESPTime::from_epoch_local(date.timestamp) : ESPTime{};
}

std::string_view forecast_image_key(std::string_view state) {
  if (state == "pouring") return "rainy";
  if (state == "snowy-rainy") return "snowy";
  if (state == "lightning" || state == "lightning-rainy") return "storm";
  if (state == "windy-variant") return "windy";
  return state;
}
}  // namespace

lv_obj_t *HabbitRuntime::render_detail_page_() {
  auto *page = panel(root_, 0x142932, LV_OPA_COVER, 0);
  lv_obj_set_size(page, 1280, 720);
  lv_obj_add_flag(page, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(page, LV_OBJ_FLAG_CLICKABLE);
  auto *wallpaper = preview_theme_ ? preview_theme_->background.get() : main_background_;
  if (wallpaper) lv_obj_set_style_bg_image_src(page, wallpaper->get_lv_image_dsc(), 0);
  if (preview_theme_) {
    auto &theme = *preview_theme_;
    if (!theme.detail) {
      theme.detail = std::make_unique<DetailTheme>();
      const auto &style = theme.style;
      *theme.detail = {style.widget_foreground, style.widget_background, style.progress,
                       static_cast<lv_opa_t>(style.widget_opacity), style.font, {{
        {small_text_font_->get_lv_font(), 24}, {offline_font_->get_lv_font(), 30},
        {assist_question_font_->get_lv_font(), 36}, {assist_answer_font_->get_lv_font(), 44},
        {pairing_ip_font_->get_lv_font(), 30}, {forecast_temperature_font_->get_lv_font(), 24},
        {calendar_title_font_->get_lv_font(), 30}, {calendar_detail_font_->get_lv_font(), 24},
      }}, {}};
    }
    attach_detail_theme(page, *theme.detail);
    auto *wash = panel(page, theme.detail->surface, 158, 0);
    lv_obj_set_size(wash, 1280, 720);
  }
  return page;
}

void HabbitRuntime::add_page_home_button_(lv_obj_t *page, lv_event_cb_t on_click) {
  const bool large = calendar_icon_font_ && calendar_icon_font_->find_glyph(0xF1398);
  auto *close = label(page, large ? calendar_icon_font_ : header_icons_, icons::close_thick, 0xFFFFFF,
                      0, 0, large ? 84 : 42);
  lv_obj_set_style_text_opa(close, LV_OPA_50, 0);
  lv_obj_align(close, LV_ALIGN_TOP_RIGHT, -48, large ? 28 : 45);
  lv_obj_set_ext_click_area(close, 12);
  lv_obj_add_flag(close, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(close, on_click, LV_EVENT_CLICKED, this);
}

void HabbitRuntime::render_weather_page_() {
  const bool es = header_.language == "es";
  weather_page_ = render_detail_page_();
  label(weather_page_, assist_answer_font_, es ? "Clima" : "Weather", WHITE, 48, 44, 800, LV_TEXT_ALIGN_LEFT);
  auto *forecast = detail_panel(weather_page_, 48, 140, PANEL_WIDTH, PANEL_HEIGHT, PANEL_RADIUS);
  weather_message_ = label(forecast, assist_question_font_, "", WHITE, 0, 0, PANEL_WIDTH - 40);
  lv_obj_center(weather_message_);

  auto *value_font = forecast_temperature_font_ ? forecast_temperature_font_ : pairing_ip_font_;
  for (auto &card : forecast_cards_) {
    card.panel = panel(forecast, 0, LV_OPA_TRANSP, 0);
    lv_obj_set_size(card.panel, CARD_WIDTH + GAP, CARD_HEIGHT);
    lv_obj_add_flag(card.panel, LV_OBJ_FLAG_HIDDEN);
    card.day = label(card.panel, assist_question_font_, "", WHITE, 0, 9, CARD_WIDTH);
    card.icon = lv_image_create(card.panel);
    lv_obj_remove_flag(card.icon, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(card.icon, (CARD_WIDTH - ICON_SIZE) / 2, ICON_TOP);
    lv_obj_set_size(card.icon, ICON_SIZE, ICON_SIZE);
    lv_image_set_inner_align(card.icon, LV_IMAGE_ALIGN_CONTAIN);
    lv_image_set_antialias(card.icon, true);
    lv_obj_add_flag(card.icon, LV_OBJ_FLAG_HIDDEN);
    card.symbol = label(card.panel, forecast_icons_, "", ACCENT, 0, ICON_TOP + 12, CARD_WIDTH);

    card.high = label(card.panel, pairing_ip_font_, "", WHITE, 0, 215, CARD_WIDTH);
    auto *low = panel(card.panel, 0x1C3038, 66, 13);
    lv_obj_set_pos(low, (CARD_WIDTH - LOW_WIDTH) / 2, 269);
    lv_obj_set_size(low, LOW_WIDTH, 43);
    card.low = label(low, value_font, "", WHITE, 0, 0, LOW_WIDTH);
    lv_obj_center(card.low);
    card.rain = label(card.panel, value_font, "", WHITE, 0, 332, CARD_WIDTH);
    lv_obj_set_style_text_opa(card.rain, 220, 0);
    card.separator = panel(card.panel, 0xE4F2F2, 53, 0);
    lv_obj_set_pos(card.separator, CARD_WIDTH + GAP / 2, 12);
    lv_obj_set_size(card.separator, 1, 342);
  }

  add_page_home_button_(weather_page_, weather_home_event_);
}

bool HabbitRuntime::weather_page_visible_() const {
  return weather_page_ && !lv_obj_has_flag(weather_page_, LV_OBJ_FLAG_HIDDEN);
}

bool HabbitRuntime::detail_page_visible_() const {
  return weather_page_visible_() || history_page_visible_() || calendar_page_visible_() || media_page_visible_() ||
         devices_page_visible_() || settings_page_visible_() || device_detail_visible_();
}

void HabbitRuntime::show_weather_page_(bool show) {
  if (!show) {
    if (weather_page_) lv_obj_add_flag(weather_page_, LV_OBJ_FLAG_HIDDEN);
    cancel_weather_forecast_();
    return;
  }
  if (!weather_page_ || weather_page_visible_() || connection_screen_ != ConnectionScreen::ONLINE) return;
  set_devices_page(false);
  for (const auto &card : forecast_cards_) lv_obj_add_flag(card.panel, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(weather_page_);
  lv_obj_remove_flag(weather_page_, LV_OBJ_FLAG_HIDDEN);
  lv_obj_remove_flag(weather_message_, LV_OBJ_FLAG_HIDDEN);
  ESP_LOGD(TAG, "Weather page opened");
  request_weather_forecast_();
}

void HabbitRuntime::weather_home_event_(lv_event_t *event) {
  auto *self = static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
  self->show_weather_page_(false);
}

void HabbitRuntime::request_weather_forecast_() {
  const bool es = header_.language == "es";
  if (header_.weather_entity.empty()) {
    lv_label_set_text(weather_message_, es ? "Configura una entidad meteorológica" : "Configure a weather entity");
    return;
  }
  lv_label_set_text(weather_message_, es ? "Consultando la previsión…" : "Loading the forecast…");

  // Keep the call ID so closing the page or timing out can release the API callback.
  static uint32_t next_call = 0x57000000;
  weather_call_id_ = ++next_call;
  auto *server = api::global_api_server;
  server->register_action_response_callback(weather_call_id_, [this](const api::ActionResponse &response) {
    weather_call_id_ = 0;
    cancel_timeout("weather_forecast");
    if (!weather_page_visible_()) return;
    if (response.is_success()) {
      show_weather_forecast_(response.get_json()["response"][header_.weather_entity]["forecast"].as<JsonArrayConst>());
    } else {
      const bool es = header_.language == "es";
      lv_label_set_text(weather_message_, es ? "No se pudo obtener la previsión" : "Could not load the forecast");
      ESP_LOGW(TAG, "Daily forecast request failed");
    }
  });

  api::HomeassistantActionRequest call;
  call.service = StringRef("weather.get_forecasts");
  call.call_id = weather_call_id_;
  call.wants_response = true;
  call.data.init(2);
  auto &entity = call.data.emplace_back();
  entity.key = StringRef("entity_id");
  entity.value = StringRef(header_.weather_entity);
  auto &type = call.data.emplace_back();
  type.key = StringRef("type");
  type.value = StringRef("daily");
  server->send_homeassistant_action(call);
  set_timeout("weather_forecast", 10000, [this]() { cancel_weather_forecast_(); });
}

void HabbitRuntime::cancel_weather_forecast_() {
  if (weather_call_id_ != 0) {
    api::global_api_server->handle_action_response(weather_call_id_, false, StringRef());
  }
}

void HabbitRuntime::show_weather_forecast_(JsonArrayConst forecast) {
  const bool es = header_.language == "es";
  const auto now = header_clock_->now();
  const int today = now.is_valid() ? date_key(now) : 0;
  struct Entry { ESPTime date; JsonObjectConst row; };
  std::array<Entry, FORECAST_DAY_COUNT> days{};
  size_t count = 0;
  for (JsonObjectConst row : forecast) {
    const auto date = forecast_date(row["datetime"] | "");
    const auto key = date_key(date);
    if (!date.is_valid() || key < today) continue;
    auto end = days.begin() + count;
    auto position = std::lower_bound(days.begin(), end, key, [](const Entry &entry, int key) {
      return date_key(entry.date) < key;
    });
    if (position == days.end() || (position != end && date_key(position->date) == key)) continue;
    if (count == days.size()) --end;
    else ++count;
    std::move_backward(position, end, end + 1);
    *position = {date, row};
  }
  if (count == 0) {
    lv_label_set_text(weather_message_, es ? "No hay previsión diaria disponible" : "No daily forecast available");
    ESP_LOGD(TAG, "No daily forecast entries");
    return;
  }
  lv_obj_add_flag(weather_message_, LV_OBJ_FLAG_HIDDEN);
  static const char *const weekdays_es[] = {"Dom", "Lun", "Mar", "Mié", "Jue", "Vie", "Sáb"};
  static const char *const weekdays_en[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  const auto *weekdays = es ? weekdays_es : weekdays_en;
  const int start = (PANEL_WIDTH - 2 - (static_cast<int>(count) * (CARD_WIDTH + GAP) - GAP)) / 2;
  unsigned image_count = 0;
  for (size_t i = 0; i < count; ++i) {
    const auto &card = forecast_cards_[i];
    auto &day = days[i];
    const std::string condition = day.row["condition"] | "";
    lv_obj_set_pos(card.panel, start + i * (CARD_WIDTH + GAP), CARD_TOP);
    lv_label_set_text(card.day, weekdays[day.date.day_of_week - 1]);
    const auto key = forecast_image_key(condition);
    const auto icon = std::find_if(forecast_images_.begin(), forecast_images_.end(), [key](const auto &image) {
      return image.first == key;
    });
    const bool has_image = icon != forecast_images_.end();
    lv_obj_update_flag(card.icon, LV_OBJ_FLAG_HIDDEN, !has_image);
    lv_obj_update_flag(card.symbol, LV_OBJ_FLAG_HIDDEN, has_image);
    if (has_image) {
      lv_image_set_src(card.icon, icon->second->get_lv_image_dsc());
      ++image_count;
    } else {
      lv_obj_set_style_text_color(card.symbol, lv_color_hex(weather_color_(condition)), 0);
      lv_label_set_text(card.symbol, weather_icon_(condition));
    }
    lv_obj_update_flag(card.separator, LV_OBJ_FLAG_HIDDEN, i + 1 == count);
    lv_label_set_text(card.high, weather_temperature_(day.row["temperature"] | NAN).c_str());
    lv_label_set_text(card.low, weather_temperature_(day.row["templow"] | NAN).c_str());
    const float rain = day.row["precipitation_probability"] | NAN;
    if (std::isfinite(rain) && rain >= 0 && rain <= 100) {
      char text[32];
      snprintf(text, sizeof(text), es ? "Lluvia %ld%%" : "Rain %ld%%", std::lround(rain));
      lv_label_set_text(card.rain, text);
    } else {
      lv_label_set_text(card.rain, "");
    }
    lv_obj_remove_flag(card.panel, LV_OBJ_FLAG_HIDDEN);
  }
  ESP_LOGD(TAG, "Daily forecast rendered: %u days (%u with pack icons)", static_cast<unsigned>(count), image_count);
}
}  // namespace esphome::habbit_runtime
