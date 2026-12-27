#include "habbit_runtime.h"
#include "esphome/core/log.h"
#include "esp_random.h"
#include <cmath>
#include <cstdio>

namespace esphome::habbit_runtime {

void HabbitRuntime::render_clock_area_() {
  clock_area_ = clock_text_ = clock_period_ = nullptr;
  clock_art_ = clock_art_overlay_ = nullptr;
  clock_highlights_.fill(nullptr);
  clock_variants_.fill(nullptr);
  star_wars_cycle_ = UINT32_MAX;
  badge_viewport_ = nullptr;
  clock_pose_ = 0;
  const auto &poses = clock_poses_();
  const auto &asset = *find_mascot_asset(clock_config_.mascot);
  const int art_width = poses.empty() ? asset.size : poses.front()->get_width();
  const int art_height = poses.empty() ? asset.size : poses.front()->get_height();
  const bool rings = preview_theme_ && preview_theme_->rings;
  const bool fade = preview_theme_ && preview_theme_->fade;
  const bool star_wars = preview_theme_ && preview_theme_->star_wars;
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

  const auto find_clock_font = [this](const std::string &name) {
    auto entry = std::find_if(clock_fonts_.begin(), clock_fonts_.end(),
                             [&name](const auto &item) { return item.first == name; });
    return (entry != clock_fonts_.end() ? entry : clock_fonts_.begin())->second;
  };
  auto *original_font = find_clock_font(clock_config_.font);
  auto *clock_font = rings && jarvis_clock_font_ ? jarvis_clock_font_ : find_clock_font(theme_font_(clock_config_.font));
  if (star_wars && star_wars_clock_font_) clock_font = star_wars_clock_font_;
  const auto glyph_top = [](font::Font *font) {
    int top = 130;
    for (uint32_t digit = '0'; digit <= '9'; ++digit)
      if (const auto *glyph = font->find_glyph(digit))
        top = std::min(top, 130 - font->get_baseline() + glyph->offset_y);
    return top;
  };
  const int scene_top = glyph_top(clock_font);
  const bool homie = clock_config_.mascot == "homie";
  const float original_baseline = homie ? 1014.0f / 1024 : 361.0f / 400;
  const float art_baseline = rings ? 0.97f : preview_theme_ ? 902.0f / 1024 : original_baseline;
  const int art_top = star_wars ? 169 : fade ? 146 : rings ? scene_top + 91 : clock_art_top_();
  const int scene_bottom = art_top + std::lround(art_height * art_baseline);
  const int available_bottom = CLOCK_AREA_HEIGHT - (clock_config_.badge.empty() ? 0 : CLOCK_BADGE_HEIGHT);
  clock_scene_shift_ = (available_bottom - scene_top - scene_bottom) / 2;
  int art_shift = clock_scene_shift_;
  if (rings || fade) {
    // Match Original at the top of the visible digits, independent of font metrics.
    const int original_top = glyph_top(original_font);
    const int original_bottom = (homie ? 136 : 64) +
                                 std::lround((original_clock_poses_().empty() ? asset.size : original_clock_poses_().front()->get_height()) * original_baseline);
    const int original_shift = (available_bottom - original_top - original_bottom) / 2;
    clock_scene_shift_ = original_top + original_shift - scene_top;
    art_shift = fade ? 0 : std::min(clock_scene_shift_, available_bottom - scene_bottom);
  }
  ESP_LOGD("habbit_runtime", "Clock scene: upper gap=%d lower gap=%d, badges top=%d",
    scene_top + clock_scene_shift_, available_bottom - scene_bottom - art_shift,
    CLOCK_AREA_TOP + available_bottom);

  const int text_y = 130 - clock_font->get_baseline() + clock_scene_shift_;
  const int text_width = clock_config_.time_format == "12h" ? 420 : 480;
  const auto create_clock_label = [&](lv_obj_t *parent, int y, uint32_t color) {
    auto *label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, clock_font->get_lv_font(), 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(label, 0, y);
    lv_obj_set_width(label, text_width);
    lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
    lv_obj_remove_flag(label, LV_OBJ_FLAG_CLICKABLE);
    return label;
  };
  if (star_wars) {
    // Clip aligned copies of the digits into bands to keep their antialiased edges.
    // The light-to-dark break across the middle gives the numerals their metallic finish.
    constexpr int stops[] = {0, 25, 38, 48, 53, 61, 69, 78, 100};
    constexpr uint32_t colors[] = {
        0xF9FBFF, 0xF3F7FF, 0xEAF0FC, 0xE0E9FA, 0xA4BAD9, 0xB4C7E1, 0xC3D3E9, 0xC9D8EC};
    int bottom = scene_top;
    for (uint32_t digit = '0'; digit <= '9'; ++digit)
      if (const auto *glyph = clock_font->find_glyph(digit))
        bottom = std::max(bottom, 130 - clock_font->get_baseline() + glyph->offset_y + glyph->height);
    const int height = bottom - scene_top;
    const int top = scene_top + clock_scene_shift_;
    for (size_t i = 0; i < std::size(colors); ++i) {
      const int y = top + height * stops[i] / 100;
      auto *band = lv_obj_create(clock_area_);
      lv_obj_remove_style_all(band);
      lv_obj_set_pos(band, 0, y);
      lv_obj_set_size(band, text_width, top + height * stops[i + 1] / 100 - y);
      lv_obj_remove_flag(band, LV_OBJ_FLAG_SCROLLABLE);
      lv_obj_remove_flag(band, LV_OBJ_FLAG_CLICKABLE);
      auto *label = create_clock_label(band, text_y - y, colors[i]);
      lv_obj_set_style_text_letter_space(label, -3, 0);
      (i == 0 ? clock_text_ : clock_highlights_[i - 1]) = label;
    }
  } else {
    clock_text_ = create_clock_label(clock_area_, text_y,
        preview_theme_ ? preview_theme_->style.clock_foreground : 0xF1F5F9);
  }
  clock_period_ = lv_label_create(clock_area_);
  lv_obj_set_style_text_font(clock_period_, offline_font_->get_lv_font(), 0);
  lv_obj_set_style_text_color(clock_period_, lv_color_hex(0x94A3B8), 0);
  lv_obj_set_pos(clock_period_, 425, 38 + clock_scene_shift_);
  lv_obj_remove_flag(clock_period_, LV_OBJ_FLAG_CLICKABLE);

  clock_art_ = lv_image_create(clock_area_);
  if (poses.empty()) lv_obj_add_flag(clock_art_, LV_OBJ_FLAG_HIDDEN);
  else lv_image_set_src(clock_art_, poses[rings ? 1 : 0]->get_lv_image_dsc());
  lv_obj_set_pos(clock_art_, (480 - art_width) / 2, art_top + art_shift);
  if (!preview_theme_ && homie) {
    lv_image_set_pivot(clock_art_, art_width / 2, art_height / 2);
    lv_image_set_scale(clock_art_, (LV_SCALE_NONE * 4 + 2) / 5);
  }
  lv_obj_remove_flag(clock_art_, LV_OBJ_FLAG_CLICKABLE);
  if (star_wars) {
    for (size_t i = 0; i < clock_variants_.size(); ++i) {
      auto *variant = clock_variants_[i] = lv_image_create(clock_area_);
      lv_image_set_src(variant, preview_theme_->variants[i]->get_lv_image_dsc());
      lv_obj_set_pos(variant, (480 - art_width) / 2 + preview_theme_->variant_x,
          art_top + art_shift + preview_theme_->variant_y);
      lv_obj_set_style_image_opa(variant, LV_OPA_TRANSP, 0);
      lv_obj_remove_flag(variant, LV_OBJ_FLAG_CLICKABLE);
    }
  }
  if (fade) {
    clock_art_overlay_ = lv_image_create(clock_area_);
    lv_image_set_src(clock_art_overlay_, poses[1]->get_lv_image_dsc());
    lv_obj_set_pos(clock_art_overlay_, (480 - art_width) / 2 + preview_theme_->overlay_x,
                   art_top + art_shift + preview_theme_->overlay_y);
    lv_obj_remove_flag(clock_art_overlay_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_image_opa(clock_art_overlay_, LV_OPA_TRANSP, 0);
    if (!star_wars) {
      lv_obj_move_foreground(clock_text_);
      lv_obj_move_foreground(clock_period_);
    }
  }
  clock_started_ = clock_changed_at_ = millis();
  clock_frame_at_ = clock_started_;
  render_badge_();
  refresh_clock_area_();
}

void HabbitRuntime::show_mascot_() {
  if (!clock_art_ || !mascot_.poses.front()) return;
  clock_pose_ = 0;
  lv_image_set_src(clock_art_, mascot_.poses.front()->get_lv_image_dsc());
  lv_obj_remove_flag(clock_art_, LV_OBJ_FLAG_HIDDEN);
  clock_started_ = clock_changed_at_ = clock_frame_at_ = millis();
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
  if (std::string(text) != lv_label_get_text(clock_text_)) {
    lv_label_set_text(clock_text_, text);
    for (auto *label : clock_highlights_) if (label) lv_label_set_text(label, text);
  }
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
      idle_screen_ != IdleScreen::AWAKE) return;
  const bool rings = preview_theme_ && preview_theme_->rings;
  const bool fade = preview_theme_ && preview_theme_->fade;
  const bool star_wars = preview_theme_ && preview_theme_->star_wars;
  if (now - clock_frame_at_ < (rings ? 83U : fade && !star_wars ? 50U : 33U)) return;
  clock_frame_at_ = now;
  if (star_wars) {
    constexpr uint32_t idle = 5000, end = 1850, interval = 225, blend = 135, first = 145, reset = 1530;
    const uint32_t elapsed = now - clock_started_;
    const int stage = int(elapsed % (idle + end)) - int(idle);
    const uint32_t cycle = elapsed / (idle + end);
    if (stage >= 0 && star_wars_cycle_ != cycle) {
      star_wars_cycle_ = cycle;
      std::swap(star_wars_order_[2], star_wars_order_[esp_random() % 3]);
      std::swap(star_wars_order_[1], star_wars_order_[esp_random() % 2]);
    }
    const auto fade_in = [](int ms) -> int { return std::clamp(ms * 255 / int(blend), 0, 255); };
    std::array<int, 3> alpha{};
    for (size_t cue = 0; cue < 6; ++cue) {
      const int start = int(first + cue * interval);
      const int stop = cue == 5 ? int(reset) : start + int(interval);
      const size_t index = star_wars_order_[cue % 3];
      alpha[index] = std::max(alpha[index], std::min(fade_in(stage - start), 255 - fade_in(stage - stop)));
    }
    for (size_t i = 0; i < clock_variants_.size(); ++i)
      if (lv_obj_get_style_image_opa(clock_variants_[i], LV_PART_MAIN) != alpha[i])
        lv_obj_set_style_image_opa(clock_variants_[i], alpha[i], 0);
    const auto beam = std::min(std::clamp(stage * 255 / 370, 0, 255),
        std::clamp((int(end) - stage) * 255 / 440, 0, 255));
    if (lv_obj_get_style_image_opa(clock_art_overlay_, LV_PART_MAIN) != beam)
      lv_obj_set_style_image_opa(clock_art_overlay_, beam, 0);
    return;
  }
  if (fade) {
    const uint32_t phase = (now - clock_started_) % 7200;
    float progress = 0.0f;
    if (phase >= 6600) progress = (7200 - phase) / 600.0f;
    else if (phase >= 5600) progress = 1.0f;
    else if (phase >= 5000) progress = (phase - 5000) / 600.0f;
    const auto opacity = static_cast<lv_opa_t>(std::lround(255 * progress * progress * (3 - 2 * progress)));
    if (lv_obj_get_style_image_opa(clock_art_overlay_, LV_PART_MAIN) != opacity)
      lv_obj_set_style_image_opa(clock_art_overlay_, opacity, 0);
    return;
  }
  if (rings) {
    draw_theme_rings_(now - clock_started_);
    return;
  }
  // A bounded phase avoids loss of precision after days of uptime. No timers,
  // new widgets, image transforms or allocation are needed for each frame.
  float wave = std::sin((now - clock_started_) % 4400 * (6.283185307f / 4400));
  int y = clock_art_top_() + clock_scene_shift_ + std::lround(10 * wave);
  if (lv_obj_get_y(clock_art_) != y) lv_obj_set_y(clock_art_, y);
  const auto &poses = clock_poses_();
  const bool short_secondary = preview_theme_ || clock_config_.mascot == "habbit_avocado";
  const uint32_t pose_duration_ms = short_secondary ? (clock_pose_ == 0 ? 5000 : 1000) : 10000;
  if (poses.size() > 1 && now - clock_changed_at_ >= pose_duration_ms) {
    clock_pose_ = (clock_pose_ + 1) % poses.size();
    lv_image_set_src(clock_art_, poses[clock_pose_]->get_lv_image_dsc());
    clock_changed_at_ = now;
  }
}
}  // namespace esphome::habbit_runtime
