#include "habbit_runtime.h"
#include "badge_icons.h"
#include "mdi_icons.h"
#include "page_ui.h"
#include "esphome/core/log.h"
#include <cmath>
#include <cstdio>
#include <algorithm>

namespace esphome::habbit_runtime {
namespace {
constexpr int BADGE_PADDING_X = 26;
constexpr int BADGE_MIN_PADDING_X = 12;
constexpr int BADGE_ICON_GAP = 14;
constexpr int BADGE_GAP = 12;
constexpr int CRITICAL_DOT_SIZE = 18;
constexpr int SHADOW_ROOM = 12;
constexpr uint32_t SLIDE_MS = 1300;
constexpr float FADE_EDGE = 0.10f;

bool rule_matches(const BadgeCondition &rule, const std::string &state) {
  if (!rule.numeric) return rule.op == "eq" ? state == rule.value : state != rule.value;
  const auto value = parse_number<float>(state);
  if (!value || !std::isfinite(*value)) return false;
  if (rule.op == "eq") return *value == rule.number;
  if (rule.op == "ne") return *value != rule.number;
  if (rule.op == "lt") return *value < rule.number;
  if (rule.op == "lte") return *value <= rule.number;
  if (rule.op == "gt") return *value > rule.number;
  return *value >= rule.number;
}
}

void HabbitRuntime::render_badge_() {
  badge_first_ = 0; badge_animating_ = false;
  badge_changed_at_ = millis(); badge_step_at_ = badge_frame_at_ = badge_paused_at_ = 0;
  if (!clock_area_ || clock_config_.badge.empty()) return;
  auto selected = std::find_if(badge_fonts_.begin(), badge_fonts_.end(),
      [this](const auto &entry) { return entry.first == theme_font_(clock_config_.badge_font); });
  badge_selected_font_ = (selected != badge_fonts_.end() ? selected : badge_fonts_.begin())->second;
  // Keep vertical space for the complete shadows, while clipping the moving
  // cards only at the horizontal edges of the carousel window.
  badge_viewport_ = lv_obj_create(clock_area_);
  lv_obj_remove_style_all(badge_viewport_);
  lv_obj_remove_flag(badge_viewport_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(badge_viewport_, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_pos(badge_viewport_, -SHADOW_ROOM, CLOCK_AREA_HEIGHT - CLOCK_BADGE_HEIGHT - SHADOW_ROOM);
  lv_obj_set_size(badge_viewport_, 480 + 2 * SHADOW_ROOM, CLOCK_BADGE_HEIGHT + 2 * SHADOW_ROOM);
  for (auto &item : clock_config_.badge) {
    item.container = lv_obj_create(badge_viewport_);
    lv_obj_remove_style_all(item.container);
    lv_obj_set_size(item.container, 1, CLOCK_BADGE_HEIGHT);
    lv_obj_set_style_radius(item.container, CLOCK_BADGE_HEIGHT / 2, 0);
    lv_obj_set_style_bg_color(item.container, lv_color_hex(preview_theme_ ? preview_theme_->style.badge_background : page_ui::SURFACE_COLOR), 0);
    lv_obj_set_style_bg_opa(item.container, preview_theme_ ? preview_theme_->style.badge_opacity : page_ui::SURFACE_OPACITY, 0);
    lv_obj_set_style_border_width(item.container, 1, 0);
    lv_obj_set_style_border_color(item.container, lv_color_hex(0x344C56), 0);
    lv_obj_set_style_border_opa(item.container, 55, 0);
    lv_obj_set_style_shadow_width(item.container, 10, 0);
    lv_obj_set_style_shadow_opa(item.container, 45, 0);
    lv_obj_set_style_shadow_color(item.container, lv_color_hex(0x000000), 0);
    lv_obj_set_style_shadow_ofs_y(item.container, 3, 0);
    observe_interaction_(item.container);
    lv_obj_add_event_cb(item.container, badge_event_, LV_EVENT_CLICKED, this);
    lv_obj_add_flag(item.container, LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_set_ext_click_area(item.container, 6);
    lv_obj_set_user_data(item.container, &item);
    lv_obj_remove_flag(item.container, LV_OBJ_FLAG_SCROLLABLE);
    if (!item.critical.empty()) {
      item.critical_tint = page_ui::panel(item.container, 0xD94855, 48, CLOCK_BADGE_HEIGHT / 2);
      lv_obj_set_size(item.critical_tint, LV_PCT(100), LV_PCT(100));
      lv_obj_add_flag(item.critical_tint, LV_OBJ_FLAG_HIDDEN);
    }
    const auto *icon = find_mdi_icon(item.icon);
    const auto *glyph = mdi_icons_->find_glyph(icon->codepoint);
    item.icon_width = glyph ? glyph->width : 36;
    item.icon_offset = glyph ? glyph->offset_x : 0;
    item.symbol = lv_label_create(item.container);
    lv_obj_set_style_text_font(item.symbol, mdi_icons_->get_lv_font(), 0);
    lv_obj_set_style_text_color(item.symbol, lv_color_hex(preview_theme_ ? preview_theme_->style.badge_foreground : 0xFFFFFF), 0);
    lv_label_set_text(item.symbol, icon->glyph);
    lv_obj_remove_flag(item.symbol, LV_OBJ_FLAG_CLICKABLE);
    item.value = lv_label_create(item.container);
    lv_obj_set_style_text_font(item.value, badge_selected_font_->get_lv_font(), 0);
    lv_obj_set_style_text_color(item.value, lv_color_hex(0xF1F5F9), 0);
    lv_obj_set_width(item.value, 1);
    lv_label_set_long_mode(item.value, LV_LABEL_LONG_DOT);
    lv_obj_remove_flag(item.value, LV_OBJ_FLAG_CLICKABLE);
    if (!item.critical.empty()) {
      lv_obj_add_flag(item.container, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
      item.critical_dot = page_ui::panel(item.container, 0xC9757C, LV_OPA_COVER, LV_RADIUS_CIRCLE);
      lv_obj_set_size(item.critical_dot, CRITICAL_DOT_SIZE, CRITICAL_DOT_SIZE);
      lv_obj_align(item.critical_dot, LV_ALIGN_TOP_RIGHT, -2, -5);
      lv_obj_add_flag(item.critical_dot, LV_OBJ_FLAG_HIDDEN);
    }
  }
  refresh_badge_();
}

void HabbitRuntime::badge_event_(lv_event_t *event) {
  auto *self = static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
  auto *target = static_cast<lv_obj_t *>(lv_event_get_current_target(event));
  const auto *badge = static_cast<const BadgeItem *>(lv_obj_get_user_data(target));
  self->show_history_page_(*badge);
}

void HabbitRuntime::layout_badges_() {
  if (!clock_area_ || !badge_selected_font_ || clock_config_.badge.empty()) return;
  lv_obj_update_layout(clock_area_);
  const size_t count = clock_config_.badge.size();
  std::array<int, 8> widths{}, text_widths{};
  int total = (count - 1) * BADGE_GAP;
  for (size_t i = 0; i < count; i++) {
    auto &item = clock_config_.badge[i];
    if (!item.container || !item.value) return;
    int width, offset, baseline, height;
    badge_selected_font_->measure(lv_label_get_text(item.value), &width, &offset, &baseline, &height);
    text_widths[i] = std::max(1, width + offset);
    widths[i] = 2 * BADGE_PADDING_X + item.icon_width + BADGE_ICON_GAP + text_widths[i];
    total += widths[i];
  }
  const int budget = 480 - (count - 1) * BADGE_GAP;
  if (count <= 2 && total > 480) {
    if (count == 1) widths[0] = budget;
    else if (widths[0] < budget / 2) widths[1] = budget - widths[0];
    else if (widths[1] < budget / 2) widths[0] = budget - widths[1];
    else { widths[0] = budget / 2; widths[1] = budget - widths[0]; }
    total = 480;
  }
  for (size_t i = 0; i < count; i++) {
    auto &item = clock_config_.badge[i];
    if (count > 2) widths[i] = std::min(widths[i], (480 - BADGE_GAP) / 2);
    item.width = widths[i];
    const int icon_and_gap = item.icon_width + BADGE_ICON_GAP;
    const int padding = std::clamp((item.width - icon_and_gap - text_widths[i]) / 2, BADGE_MIN_PADDING_X, BADGE_PADDING_X);
    lv_obj_set_size(item.container, widths[i], CLOCK_BADGE_HEIGHT);
    lv_obj_align(item.symbol, LV_ALIGN_LEFT_MID, padding - item.icon_offset, 0);
    lv_obj_set_width(item.value, std::max(1, item.width - 2 * padding - icon_and_gap));
    lv_obj_align(item.value, LV_ALIGN_LEFT_MID, padding + icon_and_gap, 0);
  }
  position_badges_(0);
  ESP_LOGD("habbit_runtime", "Badges layout: count=%u widths=%d/%d bottom=%d", static_cast<unsigned>(count),
           widths[0], widths[1], static_cast<int>(lv_obj_get_y(clock_area_) + lv_obj_get_height(clock_area_)));
}

void HabbitRuntime::position_badges_(float progress) {
  const size_t count = clock_config_.badge.size();
  if (!badge_viewport_ || count == 0) return;
  const bool carousel = count > 2;
  const size_t first = carousel ? badge_first_ : 0;
  const size_t second = (first + 1) % count, incoming = (first + 2) % count;
  int total = clock_config_.badge[first].width;
  if (count > 1) total += BADGE_GAP + clock_config_.badge[second].width;
  int shift = 0;
  if (carousel && badge_animating_) {
    const int next_total = clock_config_.badge[second].width + BADGE_GAP + clock_config_.badge[incoming].width;
    total += std::lround((next_total - total) * progress);
    shift = std::lround((clock_config_.badge[first].width + BADGE_GAP) * progress);
  }
  const int viewport_width = carousel ? total + 2 * SHADOW_ROOM : 480 + 2 * SHADOW_ROOM;
  lv_obj_set_x(badge_viewport_, carousel ? (480 - viewport_width) / 2 : -SHADOW_ROOM);
  lv_obj_set_width(badge_viewport_, viewport_width);
  for (size_t i = 0; i < count; i++) {
    auto &item = clock_config_.badge[i];
    const size_t order = (i + count - first) % count;
    if (order >= (carousel && badge_animating_ ? 3u : std::min<size_t>(count, 2))) {
      lv_obj_add_flag(item.container, LV_OBJ_FLAG_HIDDEN); continue;
    }
    int x = SHADOW_ROOM + (carousel ? 0 : (480 - total) / 2) - shift;
    if (order >= 1) x += clock_config_.badge[first].width + BADGE_GAP;
    if (order >= 2) x += clock_config_.badge[second].width + BADGE_GAP;
    lv_obj_set_pos(item.container, x, SHADOW_ROOM);
    lv_obj_remove_flag(item.container, LV_OBJ_FLAG_HIDDEN);
    // LVGL 9's normal opacity scales the pill and its children without
    // allocating a compositing layer. The shared pill stays fully visible.
    lv_opa_t opacity = LV_OPA_COVER;
    if (carousel && badge_animating_ && order != 1) {
      // Hold at zero while the entering/leaving edge is still visible. The
      // viewport must not hide the last translucent part of the fade.
      const float visible_progress = order == 0 ? 1.0f - progress : progress;
      const float fade = std::clamp((visible_progress - FADE_EDGE) / (1.0f - FADE_EDGE), 0.0f, 1.0f);
      opacity = static_cast<lv_opa_t>(std::lround(static_cast<float>(LV_OPA_COVER) * fade));
    }
    if (lv_obj_get_style_opa(item.container, LV_PART_MAIN) != opacity)
      lv_obj_set_style_opa(item.container, opacity, LV_PART_MAIN);
    if (opacity >= LV_OPA_10) lv_obj_add_flag(item.container, LV_OBJ_FLAG_CLICKABLE);
    else lv_obj_remove_flag(item.container, LV_OBJ_FLAG_CLICKABLE);
  }
}

void HabbitRuntime::animate_badges_(uint32_t now) {
  if (!badge_viewport_ || clock_config_.badge.size() <= 2) return;
  const bool popup = favorite_overlay_ && !lv_obj_has_flag(favorite_overlay_, LV_OBJ_FLAG_HIDDEN);
  if (touch_interacting_(now) || assist_popup_visible_ || popup || detail_page_visible_() || connection_screen_ != ConnectionScreen::ONLINE || demo_visible_) {
    if (badge_paused_at_ == 0) badge_paused_at_ = now;
    return;
  }
  if (badge_paused_at_ != 0) {
    const uint32_t elapsed = now - badge_paused_at_;
    badge_changed_at_ += elapsed;
    if (badge_animating_) badge_step_at_ += elapsed;
    badge_frame_at_ = now; badge_paused_at_ = 0;
  }
  if (!badge_animating_) {
    if (now - badge_changed_at_ < clock_config_.badge_interval_seconds * 1000) return;
    badge_animating_ = true; badge_step_at_ = badge_frame_at_ = badge_changed_at_ = now;
    badge_motion_frames_ = badge_motion_max_gap_ = 0;
    position_badges_(0);
    return;
  }
  if (now - badge_frame_at_ < 33) return;
  badge_motion_max_gap_ = std::max(badge_motion_max_gap_, now - badge_frame_at_);
  badge_frame_at_ = now; badge_motion_frames_++;
  const uint32_t elapsed = now - badge_step_at_;
  if (elapsed >= SLIDE_MS) {
    badge_first_ = (badge_first_ + 1) % clock_config_.badge.size();
    badge_animating_ = false;
    layout_badges_();
    clock_started_ += millis() - badge_step_at_;
    clock_frame_at_ = millis();
    ESP_LOGD("habbit_runtime", "Badge carousel: first=%u next=%u frames=%u max_gap=%u ms", static_cast<unsigned>(badge_first_),
        static_cast<unsigned>((badge_first_ + 1) % clock_config_.badge.size()),
        static_cast<unsigned>(badge_motion_frames_), static_cast<unsigned>(badge_motion_max_gap_));
  } else {
    const float t = elapsed / static_cast<float>(SLIDE_MS);
    position_badges_(t * t * (3.0f - 2.0f * t));
  }
}

void HabbitRuntime::refresh_badge_() {
  bool changed = false;
  for (auto &item : clock_config_.badge) {
    if (!item.value) continue;
    const auto *state = find_(item.entity, "");
    const auto *unit = find_(item.entity, "unit_of_measurement");
    bool available = state && state->fresh && !state->state.empty() &&
                     state->state != "unavailable" && state->state != "unknown";
    std::string text = "--";
    uint32_t color = available ? (preview_theme_ ? preview_theme_->style.badge_foreground : 0xF1F5F9) : 0x94A3B8;
    if (available && item.conditional) {
      text = item.default_text;
      for (const auto &rule : item.rules) if (rule_matches(rule.condition, state->state)) {
        text = rule.text; color = rule.color; break;
      }
    } else if (available) {
      auto number = parse_number<float>(state->state);
      if (number.has_value()) {
        if (std::isfinite(*number)) {
          static constexpr float ZERO_LIMIT[] = {0.5f, 0.05f, 0.005f, 0.0005f, 0.00005f};
          float value = std::abs(*number) < ZERO_LIMIT[item.decimals] ? 0 : *number;
          char buffer[64];
          if (item.decimals == 0) snprintf(buffer, sizeof(buffer), "%.0f", std::round(static_cast<double>(value)));
          else snprintf(buffer, sizeof(buffer), "%.*f", item.decimals, value);
          text = buffer;
          if (header_.language == "es") std::replace(text.begin(), text.end(), '.', ',');
        } else {
          available = false;
          color = 0x94A3B8;
        }
      } else {
        text = state->state;
      }
    }
    if (!item.conditional && unit && unit->fresh && !unit->state.empty() && unit->state != "None" &&
        unit->state != "none" && unit->state != "null" && unit->state != "unknown" &&
        unit->state != "unavailable") text += " " + unit->state;
    if (text != lv_label_get_text(item.value)) {
      lv_label_set_text(item.value, text.c_str());
      changed = true;
      ESP_LOGD("habbit_runtime", "Badge %s: %s", item.entity.c_str(), text.c_str());
    }
    if (item.value_color != color) {
      item.value_color = color;
      lv_obj_set_style_text_color(item.value, lv_color_hex(color), 0);
    }
    if (item.critical_tint) {
      const bool critical = available && std::any_of(item.critical.begin(), item.critical.end(),
          [&](const BadgeCondition &condition) { return rule_matches(condition, state->state); });
      const bool was_critical = !lv_obj_has_flag(item.critical_tint, LV_OBJ_FLAG_HIDDEN);
      if (was_critical != critical) {
        lv_obj_update_flag(item.critical_tint, LV_OBJ_FLAG_HIDDEN, !critical);
        lv_obj_update_flag(item.critical_dot, LV_OBJ_FLAG_HIDDEN, !critical);
        ESP_LOGD("habbit_runtime", "Badge alert: %s active=%d text_color=%06x dot=%d", item.entity.c_str(), critical,
                 static_cast<unsigned>(item.value_color), !lv_obj_has_flag(item.critical_dot, LV_OBJ_FLAG_HIDDEN));
      }
    }
  }
  // Defer width changes until a running slide completes, avoiding jumps.
  if (changed && !badge_animating_) layout_badges_();
}
}  // namespace esphome::habbit_runtime
