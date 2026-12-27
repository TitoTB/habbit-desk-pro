#include "habbit_runtime.h"
#include "badge_icons.h"
#include "page_ui.h"
#include "esphome/core/log.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace esphome::habbit_runtime {
using namespace page_ui;
namespace {
constexpr int CARD_RADIUS = 18;

optional<double> read_goal_value(const Watch *state) {
  if (!state || !state->fresh) return {};
  const char *start = state->state.c_str();
  char *end = nullptr;
  const double value = std::strtod(start, &end);
  if (end == start || *end != '\0' || !std::isfinite(value)) return {};
  return value;
}

std::string format_number(double value, int decimals, bool spanish) {
  char number[32];
  if (std::abs(value) >= 1e12) {
    snprintf(number, sizeof(number), "%.4g", value);
  } else {
    snprintf(number, sizeof(number), "%.*f", decimals, value);
  }
  std::string text(number);
  const auto point = text.find('.');
  if (point != std::string::npos && spanish) text[point] = ',';
  if (text.find('e') == std::string::npos) {
    const auto first_digit = text.front() == '-' ? 1u : 0u;
    auto end = point == std::string::npos ? text.size() : point;
    while (end > first_digit + 3) {
      end -= 3;
      text.insert(end, 1, spanish ? '.' : ',');
    }
  }
  return text;
}
}  // namespace

void HabbitRuntime::render_goal_widget_() {
  goal_card_ = goal_fill_ = goal_value_ = goal_percent_ = nullptr;
  goal_width_ = 0;
  if (goal_config_.entity.empty()) return;

  goal_card_ = panel(root_, 0, LV_OPA_TRANSP, CARD_RADIUS);
  lv_obj_set_pos(goal_card_, WIDGET_LEFT, GOAL_TOP);
  lv_obj_set_size(goal_card_, WIDGET_WIDTH, GOAL_HEIGHT);
  theme_widget_surface_(goal_card_, CARD_RADIUS);
  theme_progress_card_surface_(goal_card_);
  lv_obj_add_flag(goal_card_, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(goal_card_, widget_history_event_, LV_EVENT_CLICKED, this);
  
  goal_fill_ = add_progress_fill(goal_card_, WIDGET_WIDTH, GOAL_HEIGHT, CARD_RADIUS,
                                theme_progress_(goal_config_.color), theme_progress_card_fill_(117));

  constexpr int TEXT_LEFT = 118, PERCENT_LEFT = WIDGET_WIDTH - 153;
  const auto *icon = find_badge_icon(goal_config_.icon);
  auto *icon_font = calendar_icon_font_ && calendar_icon_font_->find_glyph(icon->codepoint) ? calendar_icon_font_ : header_icons_;
  auto *symbol = label(goal_card_, icon_font, icon->glyph, theme_widget_fg_(WHITE), 0, 0, 76);
  lv_obj_align(symbol, LV_ALIGN_LEFT_MID, 23, 0);

  const bool spanish = header_.language == "es";
  const char *title = goal_config_.title.empty() ? (spanish ? "Objetivo" : "Goal") : goal_config_.title.c_str();
  auto *title_font = calendar_title_font_ ? calendar_title_font_ : offline_font_;
  constexpr int TEXT_WIDTH = PERCENT_LEFT - TEXT_LEFT - 15;
  auto *heading = label(goal_card_, title_font, title, theme_widget_fg_(WHITE), TEXT_LEFT, 30, TEXT_WIDTH, LV_TEXT_ALIGN_LEFT);
  lv_obj_set_height(heading, lv_font_get_line_height(title_font->get_lv_font()));
  lv_label_set_long_mode(heading, LV_LABEL_LONG_DOT);
  goal_value_ = label(goal_card_, offline_font_, "", theme_widget_fg_(WHITE), TEXT_LEFT, 72, TEXT_WIDTH, LV_TEXT_ALIGN_LEFT);
  lv_obj_set_height(goal_value_, lv_font_get_line_height(offline_font_->get_lv_font()));
  lv_label_set_long_mode(goal_value_, LV_LABEL_LONG_DOT);
  goal_percent_ = label(goal_card_, assist_answer_font_, "", theme_widget_fg_(WHITE), PERCENT_LEFT, 0, 128, LV_TEXT_ALIGN_RIGHT);
  lv_obj_align(goal_percent_, LV_ALIGN_RIGHT_MID, -25, 0);
  lv_obj_set_style_text_opa(goal_value_, 160, 0);
  lv_obj_set_style_text_opa(goal_percent_, 160, 0);
  refresh_goal_widget_();
}

void HabbitRuntime::refresh_goal_widget_() {
  if (!goal_card_) return;
  const auto value = read_goal_value(find_(goal_config_.entity, ""));
  const bool available = value.has_value();
  const bool reached = available && *value >= goal_config_.target;
  const double progress = available ? std::clamp(*value / goal_config_.target, 0.0, 1.0) : 0.0;
  const int percent = reached ? 100 : std::min(99, static_cast<int>(progress * 100));
  const int width = static_cast<int>(std::lround(progress * WIDGET_WIDTH));
  if (width != goal_width_) {
    goal_width_ = width;
    lv_obj_set_width(goal_fill_, width);
    lv_obj_update_flag(goal_fill_, LV_OBJ_FLAG_HIDDEN, width == 0);
  }
  if (lv_obj_has_state(goal_card_, LV_STATE_USER_1) != available) {
    lv_obj_set_state(goal_card_, LV_STATE_USER_1, available);
    lv_obj_set_style_text_opa(goal_value_, available ? 224 : 160, 0);
    lv_obj_set_style_text_opa(goal_percent_, available ? LV_OPA_COVER : 160, 0);
  }

  const bool spanish = header_.language == "es";
  std::string detail = available ? format_number(*value, goal_config_.decimals, spanish) : "--";
  detail += " / " + format_number(goal_config_.target, goal_config_.decimals, spanish);
  const auto *unit = goal_config_.unit.empty() ? find_(goal_config_.entity, "unit_of_measurement") : nullptr;
  if (!goal_config_.unit.empty()) detail += " " + goal_config_.unit;
  else if (unit && unit->fresh && unit->state != "None" && unit->state != "unknown" &&
           unit->state != "unavailable" && unit->state != "null" && !unit->state.empty()) detail += " " + unit->state;

  const std::string progress_text = available ? std::to_string(percent) + "%" : "--";
  const bool detail_changed = detail != lv_label_get_text(goal_value_);
  const bool progress_changed = progress_text != lv_label_get_text(goal_percent_);
  if (detail_changed) lv_label_set_text(goal_value_, detail.c_str());
  if (progress_changed) lv_label_set_text(goal_percent_, progress_text.c_str());
  if (detail_changed || progress_changed)
    ESP_LOGD("habbit.goal", "Goal updated: %s (%s)", detail.c_str(), progress_text.c_str());
}
}  // namespace esphome::habbit_runtime
