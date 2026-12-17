#include "habbit_runtime.h"
#include "esphome/core/log.h"
#include <cmath>
#include <cstdio>

namespace esphome::habbit_runtime {

void HabbitRuntime::render_clock_area_() {
  clock_area_ = clock_text_ = clock_period_ = nullptr;
  clock_art_ = nullptr;
  badge_viewport_ = nullptr;
  clock_pose_ = 0;
  const auto &poses = clock_poses_();
  if (poses.empty()) return;
  clock_area_ = lv_obj_create(root_);
  lv_obj_remove_style_all(clock_area_);
  lv_obj_set_pos(clock_area_, 12, CLOCK_AREA_TOP);
  lv_obj_set_size(clock_area_, 480, CLOCK_AREA_HEIGHT);
  lv_obj_remove_flag(clock_area_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(clock_area_, LV_OBJ_FLAG_CLICKABLE);
  // The badges end at this group's lower edge. Their soft shadows need 9 px
  // beyond it; otherwise LVGL clips them into a straight horizontal cut.
  // OVERFLOW_VISIBLE also needs an extended draw area in LVGL 9.
  lv_obj_add_flag(clock_area_, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
  lv_obj_add_event_cb(clock_area_, [](lv_event_t *event) {
    lv_event_set_ext_draw_size(event, 12);
  }, LV_EVENT_REFR_EXT_DRAW_SIZE, nullptr);
  lv_obj_refresh_ext_draw_size(clock_area_);

  auto selected = std::find_if(clock_fonts_.begin(), clock_fonts_.end(),
      [this](const auto &entry) { return entry.first == clock_config_.font; });
  auto *clock_font = (selected != clock_fonts_.end() ? selected : clock_fonts_.begin())->second;
  int scene_top = 130;
  for (uint32_t digit = '0'; digit <= '9'; digit++)
    if (const auto *glyph = clock_font->find_glyph(digit))
      scene_top = std::min(scene_top, 130 - clock_font->get_baseline() + glyph->offset_y);
  // Use the lowest visible pixel (alpha >= 8) across both poses of the mascot.
  float baseline = 361.0f / 400;
  if (clock_config_.mascot == "turtle") baseline = 902.0f / 1024;
  if (clock_config_.mascot == "homie") baseline = 1014.0f / 1024;
  const int scene_bottom = clock_art_top_() + std::lround(poses.front()->get_height() * baseline);
  const int available_bottom = CLOCK_AREA_HEIGHT - (clock_config_.badge.empty() ? 0 : CLOCK_BADGE_HEIGHT);
  clock_scene_shift_ = (available_bottom - scene_top - scene_bottom) / 2;
  ESP_LOGD("habbit_runtime", "Clock scene: upper gap=%d lower gap=%d, badges top=%d",
    scene_top + clock_scene_shift_, available_bottom - scene_bottom - clock_scene_shift_,
    CLOCK_AREA_TOP + available_bottom);

  clock_text_ = lv_label_create(clock_area_);
  lv_obj_set_style_text_font(clock_text_, clock_font->get_lv_font(), 0);
  lv_obj_set_style_text_color(clock_text_, lv_color_hex(0xF1F5F9), 0);
  lv_obj_set_style_text_align(clock_text_, LV_TEXT_ALIGN_CENTER, 0);
  // Keep the visible numeral baseline stable across the bundled font metrics.
  lv_obj_set_pos(clock_text_, 0, 130 - clock_font->get_baseline() + clock_scene_shift_);
  lv_obj_set_width(clock_text_, clock_config_.time_format == "12h" ? 420 : 480);
  lv_label_set_long_mode(clock_text_, LV_LABEL_LONG_CLIP);
  lv_obj_remove_flag(clock_text_, LV_OBJ_FLAG_CLICKABLE);
  clock_period_ = lv_label_create(clock_area_);
  lv_obj_set_style_text_font(clock_period_, offline_font_->get_lv_font(), 0);
  lv_obj_set_style_text_color(clock_period_, lv_color_hex(0x94A3B8), 0);
  lv_obj_set_pos(clock_period_, 425, 38 + clock_scene_shift_);
  lv_obj_remove_flag(clock_period_, LV_OBJ_FLAG_CLICKABLE);

  clock_art_ = lv_image_create(clock_area_);
  lv_image_set_src(clock_art_, poses.front()->get_lv_image_dsc());
  lv_obj_set_pos(clock_art_, (480 - poses.front()->get_width()) / 2, clock_art_top_() + clock_scene_shift_);
  lv_obj_remove_flag(clock_art_, LV_OBJ_FLAG_CLICKABLE);
  clock_started_ = clock_changed_at_ = millis();
  clock_frame_at_ = clock_started_;
  render_badge_();
  refresh_clock_area_();
}

void HabbitRuntime::refresh_clock_area_() {
  if (!clock_text_ || !header_clock_) return;
  refresh_badge_();
  auto time = header_clock_->now();
  char text[12] = "--:--";
  const char *period = "";
  if (time.is_valid()) {
    if (clock_config_.time_format == "12h") {
      unsigned hour = time.hour % 12;
      if (hour == 0) hour = 12;
      snprintf(text, sizeof(text), "%u:%02u", hour, time.minute);
      period = time.hour < 12 ? "AM" : "PM";
    } else {
      snprintf(text, sizeof(text), "%02u:%02u", time.hour, time.minute);
    }
  }
  if (std::string(text) != lv_label_get_text(clock_text_)) lv_label_set_text(clock_text_, text);
  if (std::string(period) != lv_label_get_text(clock_period_)) lv_label_set_text(clock_period_, period);
}

void HabbitRuntime::animate_clock_area_(uint32_t now) {
  if (touch_interacting_(now)) return;
  // Give the brief badge slide the drawing budget; its completion advances
  // clock_started_ by the paused time, so the float resumes at the same phase.
  if (badge_animating_) return;
  if (favorite_overlay_ && !lv_obj_has_flag(favorite_overlay_, LV_OBJ_FLAG_HIDDEN)) return;
  if (!clock_area_ || assist_popup_visible_ || detail_page_visible_() ||
      connection_screen_ != ConnectionScreen::ONLINE || demo_visible_ ||
      now - clock_frame_at_ < 33) return;
  clock_frame_at_ = now;
  // A bounded phase avoids loss of precision after days of uptime. No timers,
  // new widgets, image transforms or allocation are needed for each frame.
  float wave = clock_config_.floating ? std::sin((now - clock_started_) % 4400 * (6.283185307f / 4400)) : 0;
  int y = clock_art_top_() + clock_scene_shift_ + std::lround(10 * wave);
  if (lv_obj_get_y(clock_art_) != y) lv_obj_set_y(clock_art_, y);
  const auto &poses = clock_poses_();
  if (poses.size() > 1 &&
      now - clock_changed_at_ >= clock_config_.image_interval_seconds * 1000) {
    clock_pose_ = (clock_pose_ + 1) % poses.size();
    lv_image_set_src(clock_art_, poses[clock_pose_]->get_lv_image_dsc());
    clock_changed_at_ = now;
  }
}
}  // namespace esphome::habbit_runtime
