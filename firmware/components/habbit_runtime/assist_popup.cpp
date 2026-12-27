#include "habbit_runtime.h"
#include "page_ui.h"
#include "esphome/core/log.h"
#include <cmath>

namespace esphome::habbit_runtime {
namespace {
constexpr int ASSIST_WIDTH=1280, ASSIST_HEIGHT=720;
std::string limited_text(const std::string &text, size_t limit) {
  if (text.size() <= limit) return text;
  while (limit && (static_cast<unsigned char>(text[limit]) & 0xC0) == 0x80) limit--;
  return text.substr(0, limit) + "...";
}
void label_text(lv_obj_t *label, const std::string &text) {
  if (text != lv_label_get_text(label)) lv_label_set_text(label, text.c_str());
}
bool blank_text(const std::string &text) {
  return text.find_first_not_of(" \t\r\n") == std::string::npos;
}
}

void HabbitRuntime::begin_assist_session() {
  if (assist_session_live_ && assist_popup_requested_ && !assist_preview_) return;
  assist_preview_ = assist_dismissed_ = assist_pipeline_ended_ = assist_audio_seen_ = false;
  assist_session_live_ = assist_popup_requested_ = true;
  assist_question_.clear(); assist_answer_.clear(); assist_error_.clear();
  assist_phase_ = real_assist_state_ = 0;
  assist_audio_gate_.arm();
  assist_drawn_phase_ = -1;
  assist_entered_at_ = millis();
  assist_popup_dirty_ = assist_scroll_reset_ = dirty_ = true;
}
void HabbitRuntime::set_assist_state(int state) {
  if (assist_dismissed_ || assist_phase_ >= 5) return;
  real_assist_state_ = std::clamp(state, 0, 3);
  if (state > 0) assist_phase_ = real_assist_state_;
  assist_popup_dirty_ = dirty_ = true;
}
void HabbitRuntime::set_assist_transcript(const std::string &text) {
  if (assist_dismissed_ || assist_phase_ >= 5) return;
  if (blank_text(text)) {
    ESP_LOGI("habbit_runtime", "Assist popup: closed without recognized text");
    dismiss_assist_popup_(true);
    return;
  }
  assist_question_ = limited_text(text, 1024);
  set_assist_state(2);
}
void HabbitRuntime::set_assist_response(const std::string &text) {
  if (assist_dismissed_ || assist_phase_ >= 5) return;
  if(assist_phase_!=3)assist_audio_gate_.arm();
  assist_answer_ = limited_text(text, 4096);
  set_assist_state(3);
}
void HabbitRuntime::finish_assist_session() {
  real_assist_state_ = 0;
  if (assist_dismissed_ || assist_phase_ >= 5) return;
  if (blank_text(assist_question_) && blank_text(assist_answer_) && !assist_announcing_) {
    ESP_LOGI("habbit_runtime", "Assist popup: closed empty session");
    dismiss_assist_popup_(false);
    return;
  }
  assist_pipeline_ended_ = true;
  assist_end_at_ = millis();
  assist_popup_dirty_ = dirty_ = true;
}
void HabbitRuntime::cancel_assist_session() {
  real_assist_state_ = 0;
  assist_session_live_ = false;
  assist_pipeline_ended_ = true;
  assist_phase_ = 6;
  assist_popup_dirty_ = dirty_ = true;
}
void HabbitRuntime::set_assist_error(const std::string &code) {
  real_assist_state_ = 0;
  if (assist_dismissed_) return;
  if (code == "duplicate_wake_up_detected") {
    // Home Assistant arbitrates satellites that hear the same wake phrase.
    // Keep that arbitration: the discarded satellite should simply close.
    ESP_LOGI("habbit_runtime", "Assist popup: closed after duplicate wake-up was discarded by Home Assistant");
    dismiss_assist_popup_(false);
    return;
  }
  if (code == "stt-no-text-recognized") {
    ESP_LOGI("habbit_runtime", "Assist popup: closed without recognized text");
    dismiss_assist_popup_(false);
    return;
  }
  assist_error_ = limited_text(code, 256);
  assist_phase_ = 5;
  assist_session_live_ = false;
  assist_popup_dirty_ = dirty_ = true;
}
void HabbitRuntime::dismiss_assist_popup_(bool stop) {
  if (stop && !assist_preview_ && (assist_phase_ <= 3 || assist_announcing_))
    assist_stop_trigger_.trigger();
  assist_popup_requested_ = assist_popup_visible_ = assist_session_live_ = false;
  assist_dismissed_ = true;
  assist_preview_ = false;
  if (assist_overlay_) lv_obj_add_flag(assist_overlay_, LV_OBJ_FLAG_HIDDEN);
  dirty_ = true;
}

void HabbitRuntime::preview_assist_popup(const std::string &state) {
  // A visual-only preview for the future editor. Never starts a mic or TTS.
  if (!assist_preview_ && (assist_session_live_ || real_assist_state_ != 0 || assist_announcing_)) {
    ESP_LOGW("habbit_runtime", "Assist preview ignored during an actual session");
    return;
  }
  if (state == "close") { dismiss_assist_popup_(false); return; }
  if (state == "no_text" || state == "empty") {
    // Exercise quiet dismissal through the normal handlers without recording.
    assist_preview_ = assist_popup_requested_ = true;
    assist_dismissed_ = assist_session_live_ = false;
    assist_phase_ = 1;
    assist_question_.clear(); assist_answer_.clear();
    if (state == "no_text") set_assist_error("stt-no-text-recognized");
    else finish_assist_session();
    return;
  }
  int phase;
  if (state == "listening") phase = 1;
  else if (state == "thinking") phase = 2;
  else if (state == "speaking") phase = 3;
  else if (state == "done" || state == "long") phase = 4;
  else if (state == "error") phase = 5;
  else { ESP_LOGW("habbit_runtime", "Unknown Assist preview state"); return; }
  assist_preview_ = assist_popup_requested_ = true;
  assist_dismissed_ = assist_pipeline_ended_ = assist_session_live_ = false;
  assist_phase_ = phase;
  assist_question_ = phase == 1 ? "" : "¿Qué puedes hacer?";
  assist_answer_ = phase < 3 ? "" : "Puedo ayudarte a consultar tus sensores y controlar tu hogar.";
  if (state == "long")
    for (int i = 0; i < 8; i++) assist_answer_ += " Esta es una respuesta de ejemplo para comprobar el desplazamiento del texto.";
  assist_error_ = state == "error" ? "Vista previa de un error de reconocimiento" : "";
  assist_entered_at_ = millis();
  assist_popup_dirty_ = assist_scroll_reset_ = dirty_ = true;
}

void HabbitRuntime::render_assist_popup_() {
  assist_popup_visible_ = false;
  assist_drawn_phase_ = -1;
  assist_popup_dirty_ = assist_scroll_reset_ = true;
  const bool jarvis = preview_theme_ && (preview_theme_->fade || preview_theme_->rings);
  const uint32_t cyan = jarvis ? preview_theme_->style.favorite_foreground : 0xA9C5D8;
  assist_bars_.fill(nullptr);
  assist_overlay_ = lv_obj_create(root_);
  lv_obj_remove_style_all(assist_overlay_);
  lv_obj_set_pos(assist_overlay_, 0, 0);
  lv_obj_set_size(assist_overlay_, ASSIST_WIDTH, ASSIST_HEIGHT);
  lv_obj_set_style_bg_color(assist_overlay_, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(assist_overlay_, LV_OPA_90, 0);
  // Live full-screen backdrop blur stalls the main loop (over 600 ms on Tab5),
  // delaying both animation frames and microphone/decoder state transitions.
  // Keep the dimmed backdrop without a per-frame software blur.
  lv_obj_remove_flag(assist_overlay_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(assist_overlay_, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(assist_overlay_, LV_OBJ_FLAG_HIDDEN);
  assist_panel_ = lv_obj_create(assist_overlay_);
  lv_obj_remove_style_all(assist_panel_);
  lv_obj_set_pos(assist_panel_, 0, 0);
  lv_obj_set_size(assist_panel_, ASSIST_WIDTH, ASSIST_HEIGHT);
  lv_obj_set_style_bg_color(assist_panel_, lv_color_hex(page_ui::SURFACE_COLOR), 0);
  lv_obj_set_style_bg_opa(assist_panel_, page_ui::SURFACE_OPACITY, 0);
  lv_obj_set_style_radius(assist_panel_, 0, 0);
  lv_obj_set_style_border_width(assist_panel_, 0, 0);
  lv_obj_remove_flag(assist_panel_, LV_OBJ_FLAG_SCROLLABLE);
  auto text = [this](lv_obj_t *parent, const char *value, int x, int y, int width, uint32_t color) {
    auto *label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, offline_font_->get_lv_font(), 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_pos(label, x, y); lv_obj_set_width(label, width);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_label_set_text(label, value);
    lv_obj_remove_flag(label, LV_OBJ_FLAG_CLICKABLE);
    return label;
  };
  assist_title_label_ = text(assist_panel_, "Assist", 32, 22, ASSIST_WIDTH-64, cyan);

  // The only control is a close button at the bottom right. Closing an active
  // session also stops capture/playback; automatic dismissal is unchanged.
  auto *close = lv_button_create(assist_panel_);
  lv_obj_remove_style_all(close);
  lv_obj_set_pos(close, ASSIST_WIDTH-84, ASSIST_HEIGHT-84); lv_obj_set_size(close, 52, 52);
  lv_obj_set_style_radius(close, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(close, lv_color_hex(jarvis ? 0x0B2630 : 0x173B50), 0);
  lv_obj_set_style_bg_opa(close, 170, 0);
  lv_obj_set_style_border_width(close, 1, 0);
  lv_obj_set_style_border_color(close, lv_color_hex(jarvis ? cyan : 0xA7D7EF), 0);
  lv_obj_set_style_border_opa(close, 100, 0);
  auto *cross = text(close, "×", 0, 0, 52, 0xFFFFFF);
  lv_obj_set_style_text_align(cross, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_center(cross);
  lv_obj_add_event_cb(close, assist_popup_event_, LV_EVENT_CLICKED, this);

  assist_body_ = lv_obj_create(assist_panel_);
  lv_obj_remove_style_all(assist_body_);
  lv_obj_set_pos(assist_body_, 48, 92); lv_obj_set_size(assist_body_, ASSIST_WIDTH-96, 300);
  lv_obj_set_scroll_dir(assist_body_, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(assist_body_, LV_SCROLLBAR_MODE_AUTO);
  lv_obj_set_style_bg_color(assist_body_, lv_color_hex(0x8FA9B9), LV_PART_SCROLLBAR);
  lv_obj_set_style_bg_opa(assist_body_, 150, LV_PART_SCROLLBAR);
  lv_obj_set_style_width(assist_body_, 4, LV_PART_SCROLLBAR);
  lv_obj_set_style_radius(assist_body_, 4, LV_PART_SCROLLBAR);
  assist_question_label_ = text(assist_body_, "", 12, 0, ASSIST_WIDTH-120, 0xD0E8FA);
  lv_obj_set_style_text_font(assist_question_label_, assist_question_font_->get_lv_font(), 0);
  lv_obj_set_style_text_opa(assist_question_label_, 170, 0);
  lv_obj_set_style_text_align(assist_question_label_, LV_TEXT_ALIGN_CENTER, 0);
  assist_answer_label_ = text(assist_body_, "", 12, 70, ASSIST_WIDTH-120, jarvis ? 0xE1F8FF : 0xFFFFFF);
  lv_obj_set_style_text_font(assist_answer_label_, assist_answer_font_->get_lv_font(), 0);
  lv_obj_set_style_text_align(assist_answer_label_, LV_TEXT_ALIGN_CENTER, 0);

  if (jarvis) {
    auto *status = text(assist_panel_, "", 740, 22, 500, cyan);
    lv_obj_set_style_text_align(status, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_user_data(assist_panel_, status);
  }
  for (auto &bar : assist_bars_) {
    bar = lv_obj_create(assist_panel_);
    lv_obj_remove_style_all(bar);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_grad_dir(bar, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_radius(bar, LV_RADIUS_CIRCLE, 0);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
  }

}

void HabbitRuntime::assist_popup_event_(lv_event_t *event) {
  auto *self = static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
  self->dismiss_assist_popup_(true);
}

void HabbitRuntime::refresh_assist_popup_() {
  if (!assist_overlay_) return;
  if (assist_popup_requested_ && connection_screen_ != ConnectionScreen::ONLINE) {
    dismiss_assist_popup_(true);
    return;
  }
  if (!assist_popup_requested_) return;
  const uint32_t now = millis();
  if (!assist_preview_ && assist_phase_==3) {
    const bool was_started=assist_audio_gate_.started();
    const bool started=assist_audio_gate_.update(assist_announcing_);
    if (started && !was_started) {
      if (auto *status = static_cast<lv_obj_t *>(lv_obj_get_user_data(assist_panel_)))
        label_text(status, header_.language == "es" ? "Respondiendo..." : "Speaking...");
      ESP_LOGI("habbit_runtime","Assist animation: speaker output confirmed; response motion enabled");
    }
    if(assist_session_live_ && assist_announcing_ && started)assist_audio_seen_=true;
  }
  if (!assist_preview_ && assist_pipeline_ended_ && assist_phase_ < 4) {
    const bool finished = assist_audio_seen_ || assist_answer_.empty() || millis() - assist_end_at_ >= 2000;
    int phase = assist_announcing_ ? 3 : finished ? 4 : assist_phase_;
    if (phase != assist_phase_) {
      assist_phase_ = phase; assist_popup_dirty_ = true;
      if (phase == 4) assist_session_live_ = false;
    }
  }
  const bool opening = !assist_popup_visible_;
  if (opening) {
    assist_popup_dirty_ = true;
  }
  // Never dismiss while the answer is still playing. Preview stays open for
  // editor inspection; actual sessions close after the terminal-state grace.
  if (!assist_preview_ && assist_phase_ >= 4 && !assist_announcing_ &&
      assist_drawn_phase_ == assist_phase_ &&
      now - assist_terminal_at_ >= (assist_phase_ == 5 ? 6000U : 3000U)) {
    ESP_LOGI("habbit_runtime", "Assist popup: automatic close");
    dismiss_assist_popup_(false);
    return;
  }
  if (!assist_popup_dirty_) return;
  assist_popup_dirty_ = false;
  const bool es = header_.language == "es";
  static const char *const ES[] = {"Preparando micrófono...", "Escuchando...", "Procesando...", "Respondiendo...", "Respuesta lista", "No se ha podido completar", "Sesión cancelada"};
  static const char *const EN[] = {"Preparing microphone...", "Listening...", "Thinking...", "Speaking...", "Response ready", "Something went wrong", "Session cancelled"};
  label_text(assist_title_label_, assist_preview_ ? (es ? "Assist (Vista previa)" : "Assist (Preview)") : "Assist");
  const char *waiting_question = assist_phase_ <= 1 ? (es ? "Esperando tu voz..." : "Waiting for your voice...") :
    assist_phase_ == 2 ? (es ? "Transcribiendo..." : "Transcribing...") : (es ? "Sin texto reconocido" : "No recognized text");
  std::string question = assist_question_.empty() ? waiting_question : assist_question_;
  std::string answer = assist_answer_.empty() ? (es ? "Esperando respuesta..." : "Waiting for a response...") : assist_answer_;
  if (assist_phase_ == 4 && assist_answer_.empty()) answer = es ? "Sin respuesta de texto" : "No text response";
  if (assist_phase_ == 5) answer = std::string(es ? "Error de Assist: " : "Assist error: ") + assist_error_;
  if (assist_phase_ == 6 && assist_answer_.empty()) answer = es ? "Sesión cancelada" : "Session cancelled";
  const bool answer_changed = answer != lv_label_get_text(assist_answer_label_);
  label_text(assist_question_label_, question);
  label_text(assist_answer_label_, answer);
  lv_obj_update_layout(assist_body_);
  lv_obj_set_y(assist_answer_label_, lv_obj_get_height(assist_question_label_) + 20);
  lv_obj_update_layout(assist_body_);
  if (assist_scroll_reset_ || answer_changed) {
    lv_obj_scroll_to_y(assist_body_, 0, LV_ANIM_OFF);
    assist_scroll_reset_ = false;
  }
  if (assist_drawn_phase_ != assist_phase_) {
    static constexpr uint32_t TOP[] = {0x66E8EC, 0x6BCBFF, 0x86A8FF, 0xB19AFF, 0xD09BF6};
    static constexpr uint32_t BOTTOM[] = {0x258DAF, 0x3979D3, 0x5365C7, 0x775AC3, 0x9854B8};
    static constexpr uint32_t SUCCESS_TOP[] = {0xB8F49A, 0x99EBA4, 0x7EE8AE, 0x92EFB7, 0xB4F3AA};
    static constexpr uint32_t SUCCESS_BOTTOM[] = {0x439B5D, 0x299F67, 0x1BA67C, 0x269C6D, 0x529B58};
    static constexpr uint32_t ERROR_TOP[] = {0xFFC186, 0xFFAD80, 0xFF9980, 0xFFA084, 0xFFC089};
    static constexpr uint32_t ERROR_BOTTOM[] = {0xD96B3F, 0xCF563E, 0xC74745, 0xD35444, 0xD97A41};
    const bool success = assist_phase_ == 4 && !blank_text(assist_answer_);
    const bool jarvis = preview_theme_ && (preview_theme_->fade || preview_theme_->rings);
    if (jarvis) {
      const bool waiting = assist_phase_ == 3 && !assist_preview_ && !assist_audio_gate_.started();
      auto *status = static_cast<lv_obj_t *>(lv_obj_get_user_data(assist_panel_));
      label_text(status, waiting ? (es ? "Preparando respuesta..." : "Preparing response...")
                                : (es ? ES : EN)[assist_phase_]);
    }
    for (size_t i = 0; i < assist_bars_.size(); i++) {
      uint32_t top = TOP[i], bottom = BOTTOM[i];
      if (jarvis) {
        top = preview_theme_->style.favorite_foreground;
        bottom = 0x187D90;
      } else if (assist_phase_ == 5) { top = ERROR_TOP[i]; bottom = ERROR_BOTTOM[i]; }
      else if (success) { top = SUCCESS_TOP[i]; bottom = SUCCESS_BOTTOM[i]; }
      else if (assist_phase_ >= 4) { top = 0x9FB1BD; bottom = 0x546878; }
      lv_obj_set_style_bg_color(assist_bars_[i], lv_color_hex(top), 0);
      lv_obj_set_style_bg_grad_color(assist_bars_[i], lv_color_hex(bottom), 0);
    }
    assist_drawn_phase_ = assist_phase_;
    assist_entered_at_ = now;
    if (assist_phase_ >= 4) assist_terminal_at_ = now;
    assist_motion_at_ = 0;
    assist_animation_sample_at_ = now;
    assist_animation_frames_ = assist_animation_max_gap_ = 0;
    ESP_LOGI("habbit_runtime", "Assist popup: %s%s", assist_preview_ ? "preview " : "", (es ? ES : EN)[assist_phase_]);
  }
  if (opening) {
    // Prepare the complete initial state before revealing it. No fade, slide,
    // zoom or animated screen switch is used when opening or closing.
    assist_popup_visible_ = true;
    assist_bar_heights_.fill(0);
    assist_entered_at_ = now;
    assist_motion_at_ = 0;
    assist_animation_sample_at_ = now;
    assist_animation_frames_ = assist_animation_max_gap_ = 0;
    animate_assist_popup_(now);
    lv_obj_move_foreground(assist_overlay_);
    lv_obj_remove_flag(assist_overlay_, LV_OBJ_FLAG_HIDDEN);
    ESP_LOGD("habbit_runtime", "Assist popup: direct opening, initial state ready");
  }
}

void HabbitRuntime::animate_assist_popup_(uint32_t now) {
  if (!assist_popup_visible_ || now - assist_motion_at_ < 33) return;
  // Phase 1 starts only on ESPHome's on_listening / STT_START event.
  // Opening the overlay is not evidence that microphone capture is ready.
  const bool speaking=assist_phase_==3 && (assist_preview_ || (assist_announcing_ && assist_audio_gate_.started()));
  const bool waiting_audio=assist_phase_==0 || (assist_phase_==3 && !speaking);
  if ((assist_phase_ >= 4 || waiting_audio) && assist_motion_at_ != 0) return;
  const float delta = assist_motion_at_ == 0 ? 33.0f : std::min<uint32_t>(now - assist_motion_at_, 100);
  if (assist_motion_at_ != 0)
    assist_animation_max_gap_ = std::max(assist_animation_max_gap_, now - assist_motion_at_);
  assist_motion_at_ = now;
  assist_animation_frames_++;
  if (now - assist_animation_sample_at_ >= 2000) {
    ESP_LOGD("habbit_runtime", "Assist animation: %u updates/s, largest gap %u ms",
      static_cast<unsigned>(assist_animation_frames_ * 1000 / (now - assist_animation_sample_at_)),
      static_cast<unsigned>(assist_animation_max_gap_));
    assist_animation_sample_at_ = now;
    assist_animation_frames_ = assist_animation_max_gap_ = 0;
  }
  const float t = ((now - assist_entered_at_) % 18000) * (6.283185307f / 18000);
  const float attack = 1 - std::exp(-delta / (speaking ? 50.0f : 160.0f));
  const float release = 1 - std::exp(-delta / (speaking ? 110.0f : 160.0f));
  constexpr float PROFILE[] = {0.65f, 0.86f, 1.0f, 0.86f, 0.65f};
  for (size_t i = 0; i < assist_bars_.size(); i++) {
    float target = 48;
    if (speaking) {
      // Synthetic speech-like activity, not measured microphone/TTS amplitude.
      const float carrier = 0.5f + 0.5f * std::sin(t * (45 + 7 * i) + i * 1.1f);
      const float modulation = 0.5f + 0.5f * std::sin(t * (17 + 3 * i) + i * 0.8f);
      const float envelope = 0.4f + 0.6f * (0.5f + 0.5f * std::sin(t * 4));
      target += 168 * (0.65f * carrier + 0.35f * modulation) * envelope;
    } else if (assist_phase_ == 2) {
      target = 64 + 36 * (0.5f + 0.5f * std::sin(t * 7 - i * 0.8f));
    } else if (assist_phase_ == 1) {
      // All bars breathe together over 3.6 s, with a gently arched silhouette.
      target = 60 + 64 * (0.5f - 0.5f * std::cos(t * 5)) * PROFILE[i];
    }
    auto &current = assist_bar_heights_[i];
    if (current <= 0 || assist_phase_ >= 4) current = target;
    else current += (target - current) * (target > current ? attack : release);
    const int height = std::clamp<int>(std::lround(current), 48, 216);
    auto *bar = assist_bars_[i];
    if (lv_obj_get_width(bar) != 36 || lv_obj_get_height(bar) != height) lv_obj_set_size(bar, 36, height);
    const int x = (ASSIST_WIDTH-324)/2 + i * 72, y = ASSIST_HEIGHT-192-height/2;
    if (lv_obj_get_x(bar) != x || lv_obj_get_y(bar) != y) lv_obj_set_pos(bar, x, y);
  }
}
}  // namespace esphome::habbit_runtime
