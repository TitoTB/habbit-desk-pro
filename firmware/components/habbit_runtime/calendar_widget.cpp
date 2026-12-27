#include "habbit_runtime.h"
#include "page_ui.h"
#include "esphome/core/log.h"
#include <algorithm>

namespace esphome::habbit_runtime {
namespace {
constexpr int CARD_RADIUS = 18;
constexpr lv_opa_t DIMMED = 178;

bool usable(const Watch *watch) {
  return watch && watch->fresh && !watch->state.empty() && watch->state != "None" &&
         watch->state != "unknown" && watch->state != "unavailable";
}

bool read_calendar_time(const Watch *watch, ESPTime &time) {
  if (!usable(watch) || watch->state.size() < 10 ||
      !ESPTime::strptime(watch->state, time) || !time.is_valid(false, false)) {
    return false;
  }
  time.recalc_timestamp_local();
  return time.timestamp > 0;
}

bool same_date(const ESPTime &first, const ESPTime &second) {
  return first.year == second.year && first.month == second.month && first.day_of_month == second.day_of_month;
}

void update_label(lv_obj_t *label, const std::string &text) {
  if (text != lv_label_get_text(label)) lv_label_set_text(label, text.c_str());
}
}  // namespace

std::string HabbitRuntime::calendar_event_details_(ESPTime start, ESPTime end, bool all_day, bool show_date) const {
  const bool spanish = header_.language == "es";
  const char *const days_es[] = {"Dom", "Lun", "Mar", "Mié", "Jue", "Vie", "Sáb"};
  const char *const days_en[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  const auto *days = spanish ? days_es : days_en;
  const char *date_format = spanish ? "%d/%m/%y" : "%m/%d/%y";
  std::string detail;
  if (show_date) detail = std::string(days[start.day_of_week - 1]) + " " + start.strftime(date_format) + " · ";
  if (all_day) {
    detail += spanish ? "Todo el día" : "All day";
    auto last_day = ESPTime::from_epoch_local(end.timestamp - 1);
    if (!show_date && !same_date(start, last_day)) detail += (spanish ? " · hasta " : " · until ") + last_day.strftime(date_format);
    return detail;
  }
  const char *time_format = clock_config_.time_format == "12h" ? "%I:%M %p" : "%H:%M";
  detail += start.strftime(time_format) + " - ";
  if (!same_date(start, end)) detail += end.strftime(date_format) + " ";
  return detail + end.strftime(time_format);
}

optional<CalendarEvent> HabbitRuntime::read_calendar_event_(const std::string &entity, time_t now, bool &available) const {
  if (!usable(find_(entity, ""))) return {};
  const auto *start_value = find_(entity, "start_time");
  const auto *end_value = find_(entity, "end_time");
  if (!start_value || !start_value->fresh || !end_value || !end_value->fresh) return {};
  available = true;
  ESPTime start{}, end{};
  if (!read_calendar_time(start_value, start) || !read_calendar_time(end_value, end) ||
      end.timestamp <= start.timestamp || end.timestamp <= now) return {};
  const auto *day_flag = find_(entity, "all_day");
  const bool all_day = start_value->state.size() == 10 || (usable(day_flag) &&
      (day_flag->state == "True" || day_flag->state == "true" || day_flag->state == "1"));
  const auto *message = find_(entity, "message");
  return CalendarEvent{start.timestamp, end.timestamp, all_day, usable(message) ? message->state : "", {}, {}, {}, entity};
}

void HabbitRuntime::render_calendar_widget_() {
  calendar_has_week_event_ = false;
  calendar_card_ = nullptr;
  if (calendar_config_.sources.empty()) return;

  calendar_phase_ = CalendarPhase::Waiting;
  calendar_progress_width_ = 0;
  calendar_card_ = lv_obj_create(root_);
  lv_obj_remove_style_all(calendar_card_);
  lv_obj_set_pos(calendar_card_, WIDGET_LEFT, CALENDAR_TOP);
  lv_obj_set_size(calendar_card_, WIDGET_WIDTH, CALENDAR_HEIGHT);
  theme_widget_surface_(calendar_card_, CARD_RADIUS, true);
  theme_progress_card_surface_(calendar_card_);
  lv_obj_set_style_opa(calendar_card_, DIMMED, 0);
  lv_obj_add_flag(calendar_card_, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(calendar_card_, calendar_page_event_, LV_EVENT_CLICKED, this);
  lv_obj_remove_flag(calendar_card_, LV_OBJ_FLAG_SCROLLABLE);

  // Reveal the rounded progress tint inside the shared outer edge.
  calendar_progress_ = page_ui::add_progress_fill(calendar_card_, WIDGET_WIDTH, CALENDAR_HEIGHT, CARD_RADIUS,
                                                 theme_progress_(0x253E48), theme_progress_card_fill_(155));

  auto *icon = lv_label_create(calendar_card_);
  const auto *icon_font = calendar_icon_font_ ? calendar_icon_font_ : header_icons_;
  lv_obj_set_style_text_font(icon, icon_font->get_lv_font(), 0);
  lv_obj_set_style_text_color(icon, lv_color_hex(theme_widget_fg_(0xFFFFFF)), 0);
  lv_label_set_text(icon, "\U000F00ED");
  lv_obj_align(icon, LV_ALIGN_LEFT_MID, 23, 0);
  lv_obj_remove_flag(icon, LV_OBJ_FLAG_CLICKABLE);

  auto label = [this](font::Font *font, int y, lv_opa_t opacity) {
    auto *obj = lv_label_create(calendar_card_);
    lv_obj_set_pos(obj, 123, y);
    lv_obj_set_width(obj, WIDGET_WIDTH - 149);
    lv_obj_set_height(obj, lv_font_get_line_height(font->get_lv_font()));
    lv_obj_set_style_text_font(obj, font->get_lv_font(), 0);
    lv_obj_set_style_text_color(obj, lv_color_hex(theme_widget_fg_(0xFFFFFF)), 0);
    lv_obj_set_style_text_opa(obj, opacity, 0);
    lv_label_set_long_mode(obj, LV_LABEL_LONG_DOT);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
  };
  calendar_title_ = label(calendar_title_font_ ? calendar_title_font_ : offline_font_, 27, LV_OPA_COVER);
  calendar_detail_ = label(calendar_detail_font_ ? calendar_detail_font_ : offline_font_, 68, 190);
  refresh_calendar_widget_();
}

void HabbitRuntime::refresh_calendar_widget_() {
  if (!calendar_card_) return;
  const auto now = header_clock_->now();
  const bool spanish = header_.language == "es";
  optional<CalendarEvent> selected;
  bool available = false, running = false;

  if (now.is_valid()) {
    for (const auto &entity : calendar_config_.sources) {
      auto candidate = read_calendar_event_(entity, now.timestamp, available);
      if (!candidate) continue;
      const bool active = candidate->start <= now.timestamp;
      if (selected && (running != active ? running : selected->start <= candidate->start)) continue;
      running = active;
      selected = std::move(candidate);
    }
  }

  CalendarPhase phase = available ? CalendarPhase::Empty : CalendarPhase::Waiting;
  std::string title = spanish ? "Calendario" : "Calendar";
  std::string detail = available ? (spanish ? "Sin próximos eventos" : "No upcoming events")
                                 : (spanish ? "Esperando eventos" : "Waiting for events");
  int progress_width = 0;
  if (selected) {
    const auto selected_start = ESPTime::from_epoch_local(selected->start);
    const auto selected_end = ESPTime::from_epoch_local(selected->end);
    phase = running ? CalendarPhase::Running : same_date(now, selected_start) ? CalendarPhase::Today : CalendarPhase::Future;
    title = readable_calendar_text_(calendar_title_font_ ? calendar_title_font_ : offline_font_, selected->title);
    if (title.empty()) title = spanish ? "Sin título" : "Untitled event";
    detail = calendar_event_details_(selected_start, selected_end, selected->all_day);
    if (running) {
      const auto elapsed = now.timestamp - selected_start.timestamp;
      const auto duration = selected_end.timestamp - selected_start.timestamp;
      progress_width = static_cast<int>(static_cast<int64_t>(elapsed) * WIDGET_WIDTH / duration);
    }
  }
  update_label(calendar_title_, title);
  calendar_has_week_event_ = selected.has_value() && now.is_valid() && selected->start < now.timestamp + 7 * 86400;
  update_label(calendar_detail_, detail);
  if (phase != calendar_phase_) {
    calendar_phase_ = phase;
    const auto opacity = (running || phase == CalendarPhase::Today) ? static_cast<lv_opa_t>(LV_OPA_COVER) : DIMMED;
    lv_obj_set_style_opa(calendar_card_, opacity, 0);
    page_ui::widget_border(calendar_card_, opacity != LV_OPA_COVER);
    static const char *const phases[] = {"waiting", "empty", "future", "today", "running"};
    ESP_LOGD("habbit_runtime", "Calendar widget: %s, progress=%d/%d", phases[static_cast<int>(phase)], progress_width, WIDGET_WIDTH);
  }
  if (progress_width != calendar_progress_width_) {
    calendar_progress_width_ = progress_width;
    if (progress_width == 0) {
      lv_obj_add_flag(calendar_progress_, LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_set_width(calendar_progress_, progress_width);
      lv_obj_remove_flag(calendar_progress_, LV_OBJ_FLAG_HIDDEN);
    }
  }
}
}  // namespace esphome::habbit_runtime
