#include "habbit_runtime.h"
#include "badge_icons.h"
#include "mdi_icons.h"
#include "page_ui.h"
#include "esphome/components/api/homeassistant_service.h"
#include "esphome/core/log.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace esphome::habbit_runtime {
using namespace page_ui;
namespace {
constexpr char TAG[] = "habbit.history";
constexpr int CARD_X = 48, CARD_Y = 120, CARD_WIDTH = 1184, CARD_HEIGHT = 496, CARD_RADIUS = 24;
constexpr int TAB_WIDTHS[] = {112, 156, 192, 176};
constexpr int TAB_HEIGHT = 56, TAB_GAP = 12, TAB_Y = 632;
constexpr int TAB_STRIP_WIDTH = TAB_WIDTHS[0] + TAB_WIDTHS[1] + TAB_WIDTHS[2] + TAB_WIDTHS[3] + 3 * TAB_GAP;
constexpr int TAB_LEFT = CARD_X + CARD_WIDTH - TAB_STRIP_WIDTH;
constexpr int AXIS_X = 128, AXIS_Y = 30, AXIS_WIDTH = 990, AXIS_HEIGHT = CARD_HEIGHT - AXIS_Y - 66;
constexpr int INTERVALS = 4;
constexpr size_t MAX_POINTS = 300;  // A 25-hour local day has 300 five-minute buckets.
constexpr char STATISTICS_TEMPLATE[] = R"(
{%- set statistic, rows = (response.statistics | items | first) if response.statistics else ('', []) -%}
{%- set series = namespace(points=[]) -%}
{%- for row in rows if row.mean is defined or row.state is defined -%}
  {%- set series.points = series.points + [[as_timestamp(row.start) | int, row.mean | default(row.state)]] -%}
{%- endfor -%}
{{ dict(points=series.points,
        name=state_attr(statistic, 'friendly_name') if statistic else none,
        unit=state_attr(statistic, 'unit_of_measurement') if statistic else none) }}
)";

struct HistoryPeriod {
  const char *es, *en, *aggregation;
  int step;
};
constexpr HistoryPeriod PERIODS[] = {
    {"Hoy", "Today", "5minute", 300},
    {"Ayer", "Yesterday", "5minute", 300},
    {"Esta semana", "This week", "hour", 3600},
    {"Este mes", "This month", "day", 86400},
};

double curve_tangent(double left, double right) {
  if (left * right <= 0) return 0;
  return 2 * left * right / (left + right);
}

std::pair<time_t, time_t> history_range(ESPTime now, int period) {
  if (!now.is_valid()) return {};
  ESPTime midnight = now;
  midnight.hour = midnight.minute = midnight.second = 0;
  midnight.recalc_timestamp_local();
  ESPTime start = midnight;
  if (period == 1 || period == 2) {
    // Shift the civil date before applying the timezone, including 23- and 25-hour days.
    const int days_back = period == 1 ? 1 : (now.day_of_week + 5) % 7;
    start.recalc_timestamp_utc(false);
    start = ESPTime::from_epoch_utc(start.timestamp - days_back * 86400);
  } else if (period == 3) {
    start.day_of_month = 1;
  }
  start.recalc_timestamp_local();
  return {start.timestamp, period == 1 ? midnight.timestamp : now.timestamp};
}

std::string axis_value(double value, double step, bool es) {
  char text[32];
  if (std::abs(value) >= 1e6 || step < 1e-4) snprintf(text, sizeof(text), "%.4g", value);
  else {
    const int decimals = step >= 10 ? 0 : std::clamp(1 - static_cast<int>(std::floor(std::log10(step))), 0, 4);
    snprintf(text, sizeof(text), "%.*f", decimals, value);
  }
  std::string result = text;
  if (es) std::replace(result.begin(), result.end(), '.', ',');
  return result;
}
}  // namespace

void HabbitRuntime::render_history_page_() {
  const bool es = header_.language == "es";
  auto *small_font=small_text_font_?small_text_font_:offline_font_;
  history_page_ = render_detail_page_();
  label(history_page_, assist_answer_font_, es ? "Histórico" : "History", WHITE, 48, 39, 470, LV_TEXT_ALIGN_LEFT);
  history_icon_ = label(history_page_, mdi_icons_, "", WHITE, 48, 642, 40);
  history_sensor_ = label(history_page_, offline_font_, "", WHITE, 101, 645, TAB_LEFT - 101 - 24, LV_TEXT_ALIGN_LEFT);
  lv_obj_set_height(history_sensor_, 42);
  lv_label_set_long_mode(history_sensor_, LV_LABEL_LONG_DOT);

  int tab_x = TAB_LEFT;
  for (size_t i = 0; i < history_tabs_.size(); ++i) {
    const int width = TAB_WIDTHS[i];
    auto *tab = history_tabs_[i] = lv_button_create(history_page_);
    lv_obj_remove_style_all(tab);
    lv_obj_set_pos(tab, tab_x, TAB_Y);
    lv_obj_set_size(tab, width, TAB_HEIGHT);
    lv_obj_set_style_radius(tab, TAB_HEIGHT / 2, 0);
    page_ui::set_bg_color(tab, lv_color_hex(SURFACE_COLOR), 0);
    if (const auto *theme = detail_theme(tab)) {
      lv_obj_set_style_bg_opa(tab, theme->surface_opacity * 2 / 3, 0);
      lv_obj_set_style_bg_opa(tab, theme->surface_opacity, LV_STATE_CHECKED);
    } else {
      lv_obj_set_style_bg_opa(tab, SURFACE_OPACITY, 0);
      lv_obj_set_style_bg_opa(tab, LV_OPA_40, LV_STATE_CHECKED);
    }
    lv_obj_set_style_opa(tab, 195, LV_STATE_PRESSED);
    lv_obj_set_user_data(tab, reinterpret_cast<void *>(i + 1));
    lv_obj_add_event_cb(tab, history_button_event_, LV_EVENT_CLICKED, this);
    tab_x += width + TAB_GAP;
    auto *caption = label(tab, small_font, es ? PERIODS[i].es : PERIODS[i].en, WHITE, 0, 0, width - 28);
    lv_obj_center(caption);
  }

  auto *card = detail_panel(history_page_, CARD_X, CARD_Y, CARD_WIDTH, CARD_HEIGHT, CARD_RADIUS);
  history_plot_ = panel(card, 0, LV_OPA_TRANSP, 0);
  lv_obj_set_size(history_plot_, LV_PCT(100), LV_PCT(100));
  lv_obj_add_event_cb(history_plot_, history_plot_event_, LV_EVENT_DRAW_MAIN, this);
  // Leave the lower-left intersection unlabeled on both axes.
  for (int i = 0; i < INTERVALS; ++i) {
    const int x = AXIS_X + AXIS_WIDTH * (i + 1) / INTERVALS;
    const int y = AXIS_Y + AXIS_HEIGHT * i / INTERVALS;
    history_y_ticks_[i] = label(history_plot_, small_font, "", WHITE, 6,
                                y - lv_font_get_line_height(small_font->get_lv_font()) / 2, 104, LV_TEXT_ALIGN_RIGHT);
    history_x_ticks_[i + 1] = label(history_plot_, small_font, "", WHITE, x - 59, AXIS_Y + AXIS_HEIGHT + 20, 118);
  }
  history_message_ = label(card, assist_question_font_, "", WHITE, 0, 0, CARD_WIDTH - 96);
  lv_obj_center(history_message_);
  add_page_home_button_(history_page_, history_button_event_);
}

bool HabbitRuntime::history_page_visible_() const {
  return history_page_ && !lv_obj_has_flag(history_page_, LV_OBJ_FLAG_HIDDEN);
}

void HabbitRuntime::show_history_page_(const BadgeItem &badge, int period) {
  if (!history_page_ || connection_screen_ != ConnectionScreen::ONLINE) return;
  set_devices_page(false);
  show_weather_page_(false);
  history_entity_ = badge.history_entity;
  lv_label_set_text(history_icon_, find_mdi_icon(badge.icon)->glyph);
  std::string name = history_entity_.substr(history_entity_.find('.') + 1);
  std::replace(name.begin(), name.end(), '_', ' ');
  lv_label_set_text(history_sensor_, name.c_str());
  lv_obj_move_foreground(history_page_);
  lv_obj_remove_flag(history_page_, LV_OBJ_FLAG_HIDDEN);
  request_history_(period);
}

void HabbitRuntime::close_history_page_() {
  if (history_page_) lv_obj_add_flag(history_page_, LV_OBJ_FLAG_HIDDEN);
  cancel_history_request_();
}

void HabbitRuntime::widget_history_event_(lv_event_t *event) {
  auto *self = static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
  const bool reserve = lv_event_get_current_target(event) == self->reserve_card_;
  BadgeItem source{};
  source.entity = reserve ? self->widget_layout_.reserve.entity : self->goal_config_.entity;
  source.history_entity = source.entity;
  source.icon = reserve ? self->widget_layout_.reserve.icon : self->goal_config_.icon;
  self->show_history_page_(source);
}

void HabbitRuntime::preview_badge_history(int badge, int period) {
  if (badge == -1) close_history_page_();
  else if (badge >= 0 && static_cast<size_t>(badge) < clock_config_.badge.size() &&
           period >= 0 && static_cast<size_t>(period) < history_tabs_.size()) {
    show_history_page_(clock_config_.badge[badge], period);
  }
}

void HabbitRuntime::history_button_event_(lv_event_t *event) {
  auto *self = static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
  auto *target = static_cast<lv_obj_t *>(lv_event_get_current_target(event));
  const int index = static_cast<int>(reinterpret_cast<intptr_t>(lv_obj_get_user_data(target)));
  if (index == 0) self->close_history_page_();
  else if (self->history_call_id_ == 0 || self->history_period_ != index - 1) self->request_history_(index - 1);
}

void HabbitRuntime::cancel_history_request_() {
  if (history_call_id_ != 0) {
    const uint32_t call_id = history_call_id_;
    history_call_id_ = 0;
    cancel_timeout("badge_history");
    api::global_api_server->handle_action_response(call_id, false, StringRef());
  }
}

void HabbitRuntime::request_history_(int period) {
  if (!history_page_visible_() || connection_screen_ != ConnectionScreen::ONLINE) return;
  cancel_history_request_();
  history_period_ = period;
  for (size_t i = 0; i < history_tabs_.size(); ++i)
    lv_obj_set_state(history_tabs_[i], LV_STATE_CHECKED, i == static_cast<size_t>(period));
  history_points_.clear();
  lv_obj_add_flag(history_plot_, LV_OBJ_FLAG_HIDDEN);
  lv_obj_remove_flag(history_message_, LV_OBJ_FLAG_HIDDEN);
  const bool es = header_.language == "es";
  const auto [start, end] = history_range(header_clock_->now(), period);
  if (start == 0 || end <= start) {
    lv_label_set_text(history_message_, start == 0 ? (es ? "Esperando la hora de Home Assistant" : "Waiting for Home Assistant time")
                                                   : (es ? "Aún no hay datos en este periodo" : "No data for this period yet"));
    return;
  }
  history_start_ = start;
  history_end_ = end;
  lv_label_set_text(history_message_, es ? "Consultando el histórico…" : "Loading history…");

  static uint32_t next_call = 0x48000000;
  const uint32_t call_id = history_call_id_ = ++next_call;
  auto *server = api::global_api_server;
  server->register_action_response_callback(call_id, [this, call_id](const api::ActionResponse &response) {
    if (history_call_id_ != call_id) return;
    history_call_id_ = 0;
    cancel_timeout("badge_history");
    if (!history_page_visible_()) return;
    const auto payload = response.get_json()["response"].as<JsonObjectConst>();
    if (response.is_success() && !payload.isNull()) {
      draw_history_(payload);
    } else {
      lv_label_set_text(history_message_, header_.language == "es" ? "No se pudo consultar el histórico" : "Could not load history");
      const auto &error = response.get_error_message();
      ESP_LOGW(TAG, "Recorder request failed (period %d) %.*s", history_period_, static_cast<int>(error.size()), error.c_str());
    }
  });
  api::HomeassistantActionRequest call;
  call.service = StringRef("recorder.get_statistics");
  call.call_id = call_id;
  call.wants_response = true;
  call.response_template = StringRef(STATISTICS_TEMPLATE);
  auto start_text = ESPTime::from_epoch_utc(start).strftime("%Y-%m-%dT%H:%M:%SZ");
  auto end_text = ESPTime::from_epoch_utc(end).strftime("%Y-%m-%dT%H:%M:%SZ");
  call.data.init(4);
  for (const auto &[key, value] : {std::pair{"statistic_ids", history_entity_.c_str()},
                                   std::pair{"start_time", start_text.c_str()},
                                   std::pair{"end_time", end_text.c_str()},
                                   std::pair{"period", PERIODS[period].aggregation}}) {
    auto &entry = call.data.emplace_back();
    entry.key = StringRef(key);
    entry.value = StringRef(value);
  }
  call.data_template.init(1);
  auto &types = call.data_template.emplace_back();
  types.key = StringRef("types");
  types.value = StringRef("{{ ['mean', 'state'] }}");
  server->send_homeassistant_action(call);
  set_timeout("badge_history", 12000, [this, call_id]() {
    api::global_api_server->handle_action_response(call_id, false, StringRef());
  });
}

void HabbitRuntime::draw_history_(const JsonObjectConst &response) {
  const bool es = header_.language == "es";
  const char *name = response["name"] | "";
  if (*name) {
    std::string caption = name;
    const char *unit = response["unit"] | "";
    if (*unit) caption += std::string(" · ") + unit;
    lv_label_set_text(history_sensor_, caption.c_str());
  }
  for (JsonArrayConst row : response["points"].as<JsonArrayConst>()) {
    const time_t stamp = row[0].as<int64_t>();
    const double value = row[1] | static_cast<double>(NAN);
    if (stamp < history_start_ || stamp >= history_end_ || !std::isfinite(value) || std::abs(value) > 1e30) continue;
    history_points_.push_back({stamp, value});
    if (history_points_.size() >= MAX_POINTS) break;
  }
  if (history_points_.empty()) {
    lv_label_set_text(history_message_, es ? "Sin estadísticas numéricas para este periodo" : "No numeric statistics for this period");
    ESP_LOGD(TAG, "No statistics (period %d)", history_period_);
    return;
  }
  std::sort(history_points_.begin(), history_points_.end(),
            [](const HistoryPoint &a, const HistoryPoint &b) { return a.timestamp < b.timestamp; });
  history_points_.erase(std::unique(history_points_.begin(), history_points_.end(),
                                    [](const HistoryPoint &a, const HistoryPoint &b) { return a.timestamp == b.timestamp; }),
                        history_points_.end());
  const auto [low, high] = std::minmax_element(history_points_.begin(), history_points_.end(),
      [](const HistoryPoint &a, const HistoryPoint &b) { return a.value < b.value; });
  const double range = high->value - low->value;
  const double padding = range > 0 ? std::max(1e-100, range * 0.12) : std::max(0.02, std::abs(low->value) * 0.025);
  history_low_ = low->value - padding;
  history_high_ = high->value + padding;
  const double step = (history_high_ - history_low_) / INTERVALS;
  const auto duration = history_end_ - history_start_;
  const bool hours = history_period_ < 2 || duration < 86400;
  const char *format = hours ? (clock_config_.time_format == "12h" ? "%I:%M %p" : "%H:%M") : (es ? "%d/%m" : "%m/%d");
  for (int i = 0; i < INTERVALS; ++i) {
    auto time = ESPTime::from_epoch_local(history_start_ + duration * (i + 1) / INTERVALS);
    lv_label_set_text(history_x_ticks_[i + 1], time.strftime(format).c_str());
    lv_label_set_text(history_y_ticks_[i], axis_value(history_high_ - i * step, step, es).c_str());
  }
  lv_obj_add_flag(history_message_, LV_OBJ_FLAG_HIDDEN);
  lv_obj_remove_flag(history_plot_, LV_OBJ_FLAG_HIDDEN);
  lv_obj_invalidate(history_plot_);
  ESP_LOGD(TAG, "History rendered: period=%d points=%u", history_period_, static_cast<unsigned>(history_points_.size()));
}

void HabbitRuntime::history_plot_event_(lv_event_t *event) {
  const auto *self = static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
  if (self->history_points_.empty()) return;
  auto *layer = lv_event_get_layer(event);
  lv_area_t area;
  lv_obj_get_coords(self->history_plot_, &area);
  const int left = area.x1 + AXIS_X, top = area.y1 + AXIS_Y;
  lv_draw_line_dsc_t line;
  lv_draw_line_dsc_init(&line);
  line.color = lv_color_hex(self->theme_widget_fg_(0xD2E9EE));
  line.opa = 64;
  for (int i = 0; i <= INTERVALS; ++i) {
    const int y = top + AXIS_HEIGHT * i / INTERVALS;
    line.p1 = {left, y}; line.p2 = {left + AXIS_WIDTH, y};
    lv_draw_line(layer, &line);
  }

  line.color = lv_color_hex(self->theme_progress_(0xC9F8F2));
  line.opa = LV_OPA_COVER;
  line.width = 3;
  line.round_start = line.round_end = true;
  lv_draw_rect_dsc_t dot;
  lv_draw_rect_dsc_init(&dot);
  dot.bg_color = line.color;
  dot.radius = LV_RADIUS_CIRCLE;
  const auto &points = self->history_points_;
  const auto duration = self->history_end_ - self->history_start_;
  const double value_range = self->history_high_ - self->history_low_;
  const auto plot_x = [&](size_t index) {
    return left + static_cast<double>(points[index].timestamp - self->history_start_) * AXIS_WIDTH / duration;
  };
  const auto plot_y = [&](double value) {
    return top + (self->history_high_ - value) * AXIS_HEIGHT / value_range;
  };
  const auto slope = [&](size_t index) {
    return (points[index + 1].value - points[index].value) / (plot_x(index + 1) - plot_x(index));
  };
  std::vector<lv_point_precise_t> curve;
  curve.reserve(points.size() + AXIS_WIDTH / 5);
  const auto append = [&](double x, double value) {
    const lv_point_precise_t pixel{static_cast<int>(std::lround(x)), static_cast<int>(std::lround(plot_y(value)))};
    if (curve.empty() || curve.back().x != pixel.x || curve.back().y != pixel.y) curve.push_back(pixel);
  };
  const auto draw_segment = [&](size_t first, size_t end) {
    curve.clear();
    append(plot_x(first), points[first].value);
    for (size_t i = first; i + 1 < end; ++i) {
      const double x = plot_x(i), dx = plot_x(i + 1) - x;
      const double a = points[i].value, b = points[i + 1].value;
      const double secant = slope(i);
      const double start = i == first ? secant : curve_tangent(slope(i - 1), secant);
      const double finish = i + 2 == end ? secant : curve_tangent(secant, slope(i + 1));
      const int samples = std::clamp(static_cast<int>(std::ceil(dx / 5)), 2, 24);
      // Hermite interpolation follows the actual time scale and preserves the range of each pair.
      for (int k = 1; k < samples; ++k) {
        const double t = static_cast<double>(k) / samples;
        const double bend = (1 - t) * (start - secant) + t * (secant - finish);
        const double value = a + (b - a) * t + dx * t * (1 - t) * bend;
        append(x + dx * t, std::clamp(value, std::min(a, b), std::max(a, b)));
      }
      append(plot_x(i + 1), b);
    }
    if (curve.size() == 1) {
      const int x = curve.front().x, y = curve.front().y;
      const lv_area_t marker{x - 3, y - 3, x + 3, y + 3};
      lv_draw_rect(layer, &dot, &marker);
    } else {
      line.points = curve.data();
      line.point_cnt = curve.size();
      lv_draw_line(layer, &line);
    }
  };
  const int max_gap = PERIODS[self->history_period_].step * 3 / 2;
  size_t first = 0;
  for (size_t i = 1; i < points.size(); ++i) {
    if (points[i].timestamp - points[i - 1].timestamp <= max_gap) continue;
    draw_segment(first, i);
    first = i;
  }
  draw_segment(first, points.size());
}
}  // namespace esphome::habbit_runtime
