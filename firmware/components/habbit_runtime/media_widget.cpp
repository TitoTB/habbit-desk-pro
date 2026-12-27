#include "habbit_runtime.h"
#include "page_ui.h"
#include "artwork_resampler.h"
#include "esp_heap_caps.h"
#include "esphome/core/log.h"
#include "src/misc/cache/instance/lv_image_cache.h"
#include "src/misc/cache/instance/lv_image_header_cache.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>

namespace esphome::habbit_runtime {
using namespace page_ui;
namespace {
constexpr char TAG[] = "habbit.media";
constexpr int CARD_RADIUS = 18, COVER_SIZE = 88;
constexpr lv_opa_t BACKDROP_OPACITY = 89;
constexpr int PAGE_PANEL_WIDTH = 1184, PAGE_PANEL_HEIGHT = 520, PAGE_PANEL_RADIUS = 24;
constexpr int PAGE_COVER_SIZE = 384;
constexpr int DETAIL_WIDTH = 680;
constexpr const char *NOTE = "\U000F0387", *PREVIOUS = "\U000F04AE", *NEXT = "\U000F04AD";
constexpr const char *PLAY = "\U000F040A", *PAUSE = "\U000F03E4";

// Home Assistant's MediaPlayerEntityFeature values.
constexpr uint32_t FEATURE_PAUSE = 1, FEATURE_VOLUME_SET = 4, FEATURE_PREVIOUS = 16, FEATURE_NEXT = 32, FEATURE_PLAY = 16384;

std::string watch_text(const Watch *watch) {
  if (!watch || !watch->fresh || watch->state == "unknown" || watch->state == "unavailable" ||
      watch->state == "None" || watch->state == "null") return {};
  return watch->state;
}

void set_text(lv_obj_t *obj, const std::string &value) {
  if (value != lv_label_get_text(obj)) lv_label_set_text(obj, value.c_str());
}

std::string capitalize_track_title(std::string title) {
  constexpr auto prefix = " \t\r\n\"'([{0123456789";
  auto first = title.find_first_not_of(prefix);
  if (first == std::string::npos) return title;
  const auto start = std::string_view(title).substr(first);
  if (start.starts_with("¿") || start.starts_with("¡") || start.starts_with("«"))
    first = title.find_first_not_of(prefix, first + 2);
  else if (start.starts_with("“") || start.starts_with("‘"))
    first = title.find_first_not_of(prefix, first + 3);
  if (first == std::string::npos) return title;

  const auto initial = static_cast<unsigned char>(title[first]);
  if (initial >= 'a' && initial <= 'z') {
    title[first] -= 'a' - 'A';
  } else if (initial == 0xC3 && first + 1 < title.size()) {
    // UTF-8 encodes Latin-1 letters such as á and ñ with the same lead byte in both cases.
    const auto suffix = static_cast<unsigned char>(title[first + 1]);
    if (suffix >= 0xA0 && suffix <= 0xBE && suffix != 0xB7) title[first + 1] = static_cast<char>(suffix - 0x20);
  }
  return title;
}

bool is_playing(const std::string &state) {
  return state == "playing" || state == "buffering";
}

lv_obj_t *cover_image(lv_obj_t *parent, int radius, lv_opa_t opacity) {
  auto *frame = panel(parent, 0, LV_OPA_TRANSP, radius);
  lv_obj_set_size(frame, LV_PCT(100), LV_PCT(100));
  lv_obj_set_style_clip_corner(frame, true, 0);
  auto *cover = lv_image_create(frame);
  lv_obj_remove_flag(cover, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(cover, LV_PCT(100), LV_PCT(100));
  lv_image_set_inner_align(cover, LV_IMAGE_ALIGN_CENTER);
  lv_image_set_antialias(cover, true);
  lv_obj_set_style_image_opa(cover, opacity, 0);
  lv_obj_add_flag(cover, LV_OBJ_FLAG_HIDDEN);
  return cover;
}

time_t position_timestamp(std::string_view value) {
  if (value.size() < 19) return 0;
  char wall[20];
  value.copy(wall, 19);
  if (wall[10] == 'T') wall[10] = ' ';
  wall[19] = '\0';
  ESPTime time{};
  if (!ESPTime::strptime(wall, 19, time) || !time.is_valid(false, false)) return 0;
  const auto zone = value.find_first_of("Z+-", 19);
  if (zone == std::string_view::npos) {
    time.recalc_timestamp_local();
  } else {
    time.recalc_timestamp_utc(false);
    if (value[zone] != 'Z') {
      unsigned hours = 0, minutes = 0;
      if (value.size() != zone + 6 || sscanf(value.data() + zone + 1, "%2u:%2u", &hours, &minutes) != 2 ||
          hours > 23 || minutes > 59) return 0;
      const int seconds = static_cast<int>(hours * 3600 + minutes * 60);
      time.timestamp += value[zone] == '+' ? -seconds : seconds;
    }
  }
  return time.timestamp;
}

std::string track_time(float seconds) {
  const auto whole = static_cast<unsigned>(seconds);
  char text[24];
  if (whole >= 3600) snprintf(text, sizeof(text), "%u:%02u:%02u", whole / 3600, (whole / 60) % 60, whole % 60);
  else snprintf(text, sizeof(text), "%u:%02u", whole / 60, whole % 60);
  return text;
}
}  // namespace

void HabbitRuntime::remember_home_assistant(const std::string &client, const std::string &address) {
  if (!client.starts_with("Home Assistant ") || address.empty() ||
      address.find_first_not_of("0123456789abcdefABCDEF:.") != std::string::npos) return;
  home_assistant_address_ = address.find(':') == std::string::npos ? address : "[" + address + "]";
  dirty_ = true;
}

void HabbitRuntime::render_media_widget_() {
  media_card_ = media_backdrop_ = media_cover_ = media_placeholder_ = nullptr;
  media_page_ = media_page_backdrop_ = media_page_cover_ = media_page_placeholder_ = nullptr;
  media_progress_width_ = 0;
  media_progress_ready_=false;media_progress_identity_.clear();
  if (media_config_.entity.empty()) return;
  media_card_ = panel(root_, 0, LV_OPA_TRANSP, CARD_RADIUS);
  lv_obj_set_pos(media_card_, WIDGET_LEFT, MEDIA_TOP);
  lv_obj_set_size(media_card_, WIDGET_WIDTH, MEDIA_HEIGHT);
  theme_widget_surface_(media_card_, CARD_RADIUS);
  theme_progress_card_surface_(media_card_);
  
  media_backdrop_ = cover_image(media_card_, CARD_RADIUS, BACKDROP_OPACITY);
  media_progress_ = add_progress_fill(media_card_, WIDGET_WIDTH, MEDIA_HEIGHT, CARD_RADIUS,
                                      theme_progress_(0x102C38), theme_progress_card_fill_(102));

  constexpr int COVER_RADIUS = 13;
  auto *art = panel(media_card_, 0x0B1F29, 156, COVER_RADIUS);
  lv_obj_set_size(art, COVER_SIZE, COVER_SIZE);
  lv_obj_align(art, LV_ALIGN_LEFT_MID, 19, 0);
  media_placeholder_ = label(art, header_icons_, NOTE, theme_widget_fg_(WHITE), 0, 0, COVER_SIZE);
  lv_obj_center(media_placeholder_);
  media_cover_ = cover_image(art, COVER_RADIUS, LV_OPA_COVER);

  auto *title_font = calendar_title_font_ ? calendar_title_font_ : offline_font_;
  media_title_ = label(media_card_, title_font, "", theme_widget_fg_(WHITE), 124, 26, 316, LV_TEXT_ALIGN_LEFT);
  media_artist_ = label(media_card_, offline_font_, "", theme_widget_fg_(WHITE), 124, 68, 316, LV_TEXT_ALIGN_LEFT);
  lv_obj_set_height(media_title_, lv_font_get_line_height(title_font->get_lv_font()));
  lv_obj_set_height(media_artist_, lv_font_get_line_height(offline_font_->get_lv_font()));
  lv_obj_set_style_text_opa(media_artist_, 208, 0);
  lv_label_set_long_mode(media_title_, LV_LABEL_LONG_DOT);
  lv_label_set_long_mode(media_artist_, LV_LABEL_LONG_DOT);

  auto *details = panel(media_card_, 0, LV_OPA_TRANSP, 0);
  lv_obj_set_size(details, 448, MEDIA_HEIGHT);
  lv_obj_add_flag(details, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_user_data(details, this);
  lv_obj_add_event_cb(details, media_page_event_, LV_EVENT_CLICKED, this);
  render_media_controls_(media_card_, 452, 33, media_buttons_, media_toggle_icon_);
}

void HabbitRuntime::render_media_controls_(lv_obj_t *parent, int x, int y, std::array<lv_obj_t *, 3> &buttons,
                                           lv_obj_t *&toggle) {
  constexpr const char *SYMBOLS[] = {PREVIOUS, PLAY, NEXT};
  for (size_t i = 0; i < buttons.size(); ++i) {
    auto *button = buttons[i] = lv_button_create(parent);
    lv_obj_remove_style_all(button);
    lv_obj_set_pos(button, x + i * 73, y);
    lv_obj_set_size(button, 66, 66);
    lv_obj_set_style_radius(button, LV_RADIUS_CIRCLE, 0);
    page_ui::set_bg_color(button, lv_color_hex(0x132C38), 0);
    lv_obj_set_style_bg_opa(button, i == 1 ? 58 : 0, 0);
    lv_obj_set_style_opa(button, 94, LV_STATE_DISABLED);
    lv_obj_set_user_data(button, reinterpret_cast<void *>(i));
    lv_obj_add_event_cb(button, media_button_event_, LV_EVENT_CLICKED, this);
    auto *symbol = label(button, header_icons_, SYMBOLS[i], parent == media_card_ ? theme_widget_fg_(WHITE) : WHITE, 0, 0, 42);
    lv_obj_center(symbol);
    if (i == 1) toggle = symbol;
  }
}

void HabbitRuntime::render_media_page_() {
  if (!media_card_) return;
  const bool es = header_.language == "es";
  media_page_ = render_detail_page_();
  label(media_page_, assist_answer_font_, es ? "Multimedia" : "Media", WHITE, 48, 44, 800, LV_TEXT_ALIGN_LEFT);
  add_page_home_button_(media_page_, media_page_event_);

  auto *card = detail_panel(media_page_, 48, 140, PAGE_PANEL_WIDTH, PAGE_PANEL_HEIGHT, PAGE_PANEL_RADIUS);
  media_page_backdrop_ = cover_image(card, PAGE_PANEL_RADIUS, BACKDROP_OPACITY);

  auto *art = panel(card, 0x0B1F29, 130, 20);
  lv_obj_set_pos(art, 34, 68);
  lv_obj_set_size(art, PAGE_COVER_SIZE, PAGE_COVER_SIZE);
  media_page_placeholder_ = label(art, header_icons_, NOTE, WHITE, 0, 0, PAGE_COVER_SIZE);
  lv_obj_center(media_page_placeholder_);
  media_page_cover_ = cover_image(art, 20, LV_OPA_COVER);

  constexpr int LEFT = 455;
  media_page_status_ = label(card, offline_font_, "", ACCENT, LEFT, 36, DETAIL_WIDTH, LV_TEXT_ALIGN_LEFT);
  media_page_title_ = label(card, assist_answer_font_, "", WHITE, LEFT, 82, DETAIL_WIDTH, LV_TEXT_ALIGN_LEFT);
  lv_obj_set_height(media_page_title_, 2 * lv_font_get_line_height(assist_answer_font_->get_lv_font()));
  lv_label_set_long_mode(media_page_title_, LV_LABEL_LONG_DOT);
  media_page_artist_ = label(card, offline_font_, "", WHITE, LEFT, 187, DETAIL_WIDTH, LV_TEXT_ALIGN_LEFT);
  media_page_album_ = label(card, offline_font_, "", MUTED, LEFT, 224, DETAIL_WIDTH, LV_TEXT_ALIGN_LEFT);
  for (auto *item : {media_page_status_, media_page_artist_, media_page_album_}) {
    lv_obj_set_height(item, lv_font_get_line_height(offline_font_->get_lv_font()));
    lv_label_set_long_mode(item, LV_LABEL_LONG_DOT);
  }
  media_page_elapsed_ = label(card, offline_font_, "", WHITE, LEFT, 275, 120, LV_TEXT_ALIGN_LEFT);
  media_page_duration_ = label(card, offline_font_, "", WHITE, LEFT + DETAIL_WIDTH - 120, 275, 120, LV_TEXT_ALIGN_RIGHT);
  media_page_progress_ = lv_bar_create(card);
  lv_obj_remove_style_all(media_page_progress_);
  lv_obj_remove_flag(media_page_progress_, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_pos(media_page_progress_, LEFT, 317);
  lv_obj_set_size(media_page_progress_, DETAIL_WIDTH, 5);
  page_ui::set_bg_color(media_page_progress_, lv_color_hex(WHITE), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(media_page_progress_, 62, LV_PART_MAIN);
  lv_obj_set_style_radius(media_page_progress_, LV_RADIUS_CIRCLE, LV_PART_MAIN);
  page_ui::set_bg_color(media_page_progress_, lv_color_hex(ACCENT), LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(media_page_progress_, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_radius(media_page_progress_, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
  lv_bar_set_range(media_page_progress_, 0, 1000);
  render_media_controls_(card, LEFT + (DETAIL_WIDTH - 212) / 2, 338, media_page_buttons_, media_page_toggle_icon_);

  label(card, offline_font_, es ? "Volumen" : "Volume", WHITE, LEFT, 434, 125, LV_TEXT_ALIGN_LEFT);
  media_volume_ = lv_slider_create(card);
  lv_obj_set_pos(media_volume_, LEFT + 150, 443);
  lv_obj_set_size(media_volume_, DETAIL_WIDTH - 240, 18);
  lv_slider_set_range(media_volume_, 0, 100);
  page_ui::set_bg_color(media_volume_, lv_color_hex(0x17333E), LV_PART_MAIN);
  page_ui::set_bg_color(media_volume_, lv_color_hex(ACCENT), LV_PART_INDICATOR);
  page_ui::set_bg_color(media_volume_, lv_color_hex(ACCENT), LV_PART_KNOB);
  lv_obj_set_style_opa(media_volume_, 102, LV_STATE_DISABLED);
  lv_obj_set_ext_click_area(media_volume_, 14);
  lv_obj_add_event_cb(media_volume_, media_volume_event_, LV_EVENT_VALUE_CHANGED, this);
  lv_obj_add_event_cb(media_volume_, media_volume_event_, LV_EVENT_RELEASED, this);
  media_volume_value_ = label(card, offline_font_, "", WHITE, LEFT + DETAIL_WIDTH - 80, 434, 80, LV_TEXT_ALIGN_RIGHT);
  refresh_media_widget_();
}

std::string HabbitRuntime::media_action_(size_t index) const {
  if (connection_screen_ != ConnectionScreen::ONLINE) return {};
  const auto state = watch_text(find_(media_config_.entity, ""));
  const auto features = parse_number<uint32_t>(watch_text(find_(media_config_.entity, "supported_features")));
  if (state.empty() || !features) return {};
  if (index == 0) return *features & FEATURE_PREVIOUS ? "media_player.media_previous_track" : "";
  if (index == 2) return *features & FEATURE_NEXT ? "media_player.media_next_track" : "";
  if (is_playing(state)) return *features & FEATURE_PAUSE ? "media_player.media_pause" : "";
  return *features & FEATURE_PLAY ? "media_player.media_play" : "";
}

void HabbitRuntime::media_button_event_(lv_event_t *event) {
  auto *self = static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
  auto *target = static_cast<lv_obj_t *>(lv_event_get_current_target(event));
  const auto index = reinterpret_cast<uintptr_t>(lv_obj_get_user_data(target));
  const auto action = self->media_action_(index);
  if (!action.empty()) self->call_homeassistant_service(action, {{"entity_id", self->media_config_.entity}});
}

bool HabbitRuntime::media_page_visible_() const {
  return media_page_ && !lv_obj_has_flag(media_page_, LV_OBJ_FLAG_HIDDEN);
}

void HabbitRuntime::set_media_page(bool show) {
  if (!show) {
    if (media_page_) lv_obj_add_flag(media_page_, LV_OBJ_FLAG_HIDDEN);
    cancel_timeout("media_volume_feedback");
    media_volume_pending_ = false;
    return;
  }
  if (!media_page_ || media_page_visible_() || connection_screen_ != ConnectionScreen::ONLINE) return;
  set_devices_page(false);
  show_weather_page_(false);
  close_history_page_();
  set_calendar_page(false);
  lv_obj_move_foreground(media_page_);
  lv_obj_remove_flag(media_page_, LV_OBJ_FLAG_HIDDEN);
  refresh_media_widget_();
  const int volume = lv_obj_has_state(media_volume_, LV_STATE_DISABLED) ? -1 : lv_slider_get_value(media_volume_);
  const bool backdrop_visible = !lv_obj_has_flag(media_page_backdrop_, LV_OBJ_FLAG_HIDDEN);
  ESP_LOGD(TAG, "Multimedia page opened: volume=%d progress=%d backdrop=%d", volume,
           static_cast<int>(lv_bar_get_value(media_page_progress_)), backdrop_visible);
}

void HabbitRuntime::media_page_event_(lv_event_t *event) {
  auto *self = static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
  auto *target = static_cast<lv_obj_t *>(lv_event_get_current_target(event));
  if (lv_obj_get_user_data(target) != nullptr && self->activate_device_entity_(self->media_config_.entity)) return;
  self->set_media_page(lv_obj_get_user_data(target) != nullptr);
}

void HabbitRuntime::media_volume_event_(lv_event_t *event) {
  auto *self = static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
  if (!self->media_page_visible_() || self->connection_screen_ != ConnectionScreen::ONLINE ||
      lv_obj_has_state(self->media_volume_, LV_STATE_DISABLED)) return;
  const int value = lv_slider_get_value(self->media_volume_);
  set_text(self->media_volume_value_, std::to_string(value) + "%");
  if (lv_event_get_code(event) != LV_EVENT_RELEASED) return;
  char level[8];
  snprintf(level, sizeof(level), "%.2f", value / 100.0);
  self->media_volume_pending_ = true;
  self->call_homeassistant_service("media_player.volume_set", {{"entity_id", self->media_config_.entity}, {"volume_level", level}});
  self->set_timeout("media_volume_feedback", 1600, [self]() {
    self->media_volume_pending_ = false;
    self->refresh_media_widget_();
  });
}

void HabbitRuntime::refresh_media_widget_() {
  if (!media_card_) return;
  const bool es = header_.language == "es";
  const auto state = watch_text(find_(media_config_.entity, ""));
  const bool active = is_playing(state) || state == "paused";
  const auto title = active ? watch_text(find_(media_config_.entity, "media_title")) : "";
  const auto artist = active ? watch_text(find_(media_config_.entity, "media_artist")) : "";
  const char *status = state == "paused" ? (es ? "En pausa" : "Paused") :
      is_playing(state) ? (es ? "En reproducción" : "Playing") :
      state.empty() ? (es ? "Reproductor no disponible" : "Player unavailable") :
                      (es ? "Sin reproducción" : "Nothing playing");
  const auto caption = title.empty() ? (es ? "Multimedia" : "Media") : capitalize_track_title(title);
  set_text(media_title_, caption);
  set_text(media_artist_, artist.empty() ? status : artist);
  const char *play_symbol = is_playing(state) ? PAUSE : PLAY;
  set_text(media_toggle_icon_, play_symbol);
  for (size_t i = 0; i < media_buttons_.size(); ++i) {
    const bool disabled = media_action_(i).empty();
    for (auto *button : {media_buttons_[i], media_page_ ? media_page_buttons_[i] : nullptr}) {
      if (!button) continue;
      if (disabled) lv_obj_add_state(button, LV_STATE_DISABLED);
      else lv_obj_remove_state(button, LV_STATE_DISABLED);
    }
  }
  if (media_page_) {
    const auto player = watch_text(find_(media_config_.entity, "friendly_name"));
    const auto album = active ? watch_text(find_(media_config_.entity, "media_album_name")) : "";
    set_text(media_page_status_, player.empty() ? status : player + " · " + status);
    set_text(media_page_title_, title.empty() ? status : title);
    set_text(media_page_artist_, artist);
    set_text(media_page_album_, album);
    set_text(media_page_toggle_icon_, play_symbol);
    const auto features = parse_number<uint32_t>(watch_text(find_(media_config_.entity, "supported_features")));
    const auto volume = parse_number<float>(watch_text(find_(media_config_.entity, "volume_level")));
    const bool has_volume = connection_screen_ == ConnectionScreen::ONLINE && !state.empty() &&
                            features && (*features & FEATURE_VOLUME_SET) && volume && std::isfinite(*volume);
    if (has_volume) lv_obj_remove_state(media_volume_, LV_STATE_DISABLED);
    else lv_obj_add_state(media_volume_, LV_STATE_DISABLED);
    if (!has_volume) set_text(media_volume_value_, "--");
    else if (!media_volume_pending_ && !lv_obj_has_state(media_volume_, LV_STATE_PRESSED)) {
      const int percent = std::lround(std::clamp(*volume, 0.0f, 1.0f) * 100);
      if (lv_slider_get_value(media_volume_) != percent) lv_slider_set_value(media_volume_, percent, LV_ANIM_OFF);
      set_text(media_volume_value_, std::to_string(percent) + "%");
    }
  }
  refresh_media_progress_();
  update_media_artwork_(active ? watch_text(find_(media_config_.entity, "entity_picture")) : "");
}

void HabbitRuntime::refresh_media_progress_() {
  if (!media_card_) return;
  const auto state = watch_text(find_(media_config_.entity, ""));
  const auto duration = parse_number<float>(watch_text(find_(media_config_.entity, "media_duration")));
  const auto position = parse_number<float>(watch_text(find_(media_config_.entity, "media_position")));
  const bool known = (is_playing(state) || state == "paused") && duration && position &&
                     std::isfinite(*duration) && std::isfinite(*position) && *duration > 0 && *duration < 31536000;
  float elapsed = 0, ratio = 0;
  if (known) {
    elapsed = *position;
    if (state == "playing") {
      const auto updated = position_timestamp(watch_text(find_(media_config_.entity, "media_position_updated_at")));
      const auto now = header_clock_->now();
      if (now.is_valid() && updated > 0 && now.timestamp > updated) elapsed += now.timestamp - updated;
    }
    elapsed = std::clamp(elapsed, 0.0f, *duration);
    ratio = elapsed / *duration;
  }
  const int width = std::lround(ratio * WIDGET_WIDTH);
  const auto identity=state+"\n"+watch_text(find_(media_config_.entity,"media_title"))+"\n"+watch_text(find_(media_config_.entity,"media_artist"));
  const uint32_t now=millis();
  const bool update=!media_progress_ready_ || identity!=media_progress_identity_ || now-media_progress_updated_>=5000 || !known;
  if(update){media_progress_ready_=true;media_progress_updated_=now;media_progress_identity_=identity;}
  if (update && width != media_progress_width_) {
    media_progress_width_ = width;
    if (width == 0) lv_obj_add_flag(media_progress_, LV_OBJ_FLAG_HIDDEN);
    else {
      lv_obj_set_width(media_progress_, width);
      lv_obj_remove_flag(media_progress_, LV_OBJ_FLAG_HIDDEN);
    }
  }
  if (!media_page_visible_()) return;
  set_text(media_page_elapsed_, known ? track_time(elapsed) : "--:--");
  set_text(media_page_duration_, known ? track_time(*duration) : "--:--");
  const int progress = std::lround(ratio * 1000);
  if (lv_bar_get_value(media_page_progress_) != progress) lv_bar_set_value(media_page_progress_, progress, LV_ANIM_OFF);
}

void HabbitRuntime::update_media_artwork_(const std::string &picture) {
  std::string url;
  if (connection_screen_ == ConnectionScreen::ONLINE && !picture.empty() &&
      picture.find_first_of(" \r\n\t\\") == std::string::npos) {
    if (picture.starts_with("https://") || picture.starts_with("http://")) {
      url = picture;
    } else if (picture.starts_with('/') && !picture.starts_with("//")) {
      if (!media_config_.home_assistant_url.empty()) url = media_config_.home_assistant_url + picture;
      else if (!home_assistant_address_.empty()) url = "http://" + home_assistant_address_ + ":8123" + picture;
    }
  }
  if (url.size() > 2048) url.clear();
  if (url == media_picture_url_) return;
  reset_media_artwork_();
  if (url.empty()) return;
  media_picture_url_ = std::move(url);
  set_timeout("media_artwork", 350, [this]() {
    media_artwork_->set_url(media_picture_url_);
    media_artwork_->update();
  });
}

void HabbitRuntime::reset_media_artwork_() {
  cancel_timeout("media_artwork");
  if (media_picture_url_.empty()) return;
  artwork_source_ready_=false;
  artwork_blur_attempted_=false;
  artwork_blur_=ArtworkBlur{};
  heap_caps_free(artwork_blur_temporary_);artwork_blur_temporary_=nullptr;
  heap_caps_free(artwork_blur_pixels_);artwork_blur_pixels_=nullptr;
  for (auto *cover : {media_backdrop_, media_cover_, media_page_backdrop_, media_page_cover_, idle_artwork_}) if (cover) {
    lv_obj_add_flag(cover, LV_OBJ_FLAG_HIDDEN);
    lv_image_set_src(cover, nullptr);
  }
  for (auto *placeholder : {media_placeholder_, media_page_placeholder_})
    if (placeholder) lv_obj_remove_flag(placeholder, LV_OBJ_FLAG_HIDDEN);
  // Detach every LVGL user before dropping descriptors or releasing buffers.
  for(auto &cache:artwork_cache_){
    lv_image_cache_drop(&cache.descriptor);
    lv_image_header_cache_drop(&cache.descriptor);
    heap_caps_free(cache.pixels);
    cache={};
  }
  media_artwork_->release();
  media_picture_url_.clear();
}

void HabbitRuntime::media_artwork_finished(bool success) {
  if (!media_cover_ || media_picture_url_.empty()) return;
  if (success && media_artwork_->get_width() > 0 && media_artwork_->get_height() > 0 &&
      media_artwork_->get_type()==image::IMAGE_TYPE_RGB && media_artwork_->get_bpp()==24) {
    artwork_source_ready_=true;
    ESP_LOGD(TAG,"Artwork downloaded: %dx%d; preparing exact-size caches",media_artwork_->get_width(),media_artwork_->get_height());
  } else {
    ESP_LOGD(TAG, "Artwork unavailable");
  }
}

void HabbitRuntime::prepare_media_artwork_() {
  if(!artwork_source_ready_ || !media_artwork_ || touch_interacting_(millis()) || assist_popup_visible_)return;
  // Covers first so the useful thumbnail appears quickly. RGB565 consumes
  // ~3.4 MiB total in PSRAM, without repeating RGB888 transforms each frame.
  constexpr int widths[]={COVER_SIZE,WIDGET_WIDTH,PAGE_COVER_SIZE,PAGE_PANEL_WIDTH,1280};
  constexpr int heights[]={COVER_SIZE,MEDIA_HEIGHT,PAGE_COVER_SIZE,PAGE_PANEL_HEIGHT,720};
  const uint32_t started=micros();
  // Blurring a 384px source once is inexpensive compared with processing
  // the 1280x720 background on every frame. Covers keep the original pixels.
  if(!artwork_blur_attempted_){
    artwork_blur_attempted_=true;
    const size_t bytes=size_t(media_artwork_->get_width())*media_artwork_->get_height()*3;
    artwork_blur_temporary_=static_cast<uint8_t *>(heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    artwork_blur_pixels_=static_cast<uint8_t *>(heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(artwork_blur_temporary_ && artwork_blur_pixels_)
      artwork_blur_.begin(media_artwork_->get_data_start(),artwork_blur_temporary_,artwork_blur_pixels_,media_artwork_->get_width(),media_artwork_->get_height());
    else {
      heap_caps_free(artwork_blur_temporary_);artwork_blur_temporary_=nullptr;
      heap_caps_free(artwork_blur_pixels_);artwork_blur_pixels_=nullptr;
      ESP_LOGW(TAG,"Artwork blur unavailable; using exact-size unblurred caches");
    }
  }
  if(!artwork_blur_.done()){
    do{artwork_blur_.step(64);}while(!artwork_blur_.done() && micros()-started<2000);
    if(artwork_blur_.done()){
      heap_caps_free(artwork_blur_temporary_);artwork_blur_temporary_=nullptr;
      ESP_LOGD(TAG,"Artwork background blur ready");
    }
    return;
  }
  for(size_t i=0;i<artwork_cache_.size();++i){
    auto &cache=artwork_cache_[i];
    const size_t count=size_t(widths[i])*heights[i];
    if(cache.failed || cache.written==count)continue;
    if(!cache.pixels){
      cache.pixels=static_cast<uint16_t *>(heap_caps_malloc(count*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
      if(!cache.pixels){cache.failed=true;ESP_LOGW(TAG,"Artwork cache %u unavailable",unsigned(i));continue;}
      cache.descriptor.header.magic=LV_IMAGE_HEADER_MAGIC;
      cache.descriptor.header.cf=LV_COLOR_FORMAT_RGB565;
      cache.descriptor.header.w=widths[i];cache.descriptor.header.h=heights[i];
      cache.descriptor.header.stride=widths[i]*2;
      cache.descriptor.data_size=count*2;
      cache.descriptor.data=reinterpret_cast<const uint8_t *>(cache.pixels);
    }
    const ArtworkResampler resize(media_artwork_->get_width(),media_artwork_->get_height(),widths[i],heights[i]);
    do {
      const auto end=std::min(count,cache.written+64);
      for(;cache.written<end;++cache.written)
        cache.pixels[cache.written]=resize.pixel((i==1 || i==3 || i==4) && artwork_blur_pixels_?artwork_blur_pixels_:media_artwork_->get_data_start(),cache.written);
    }while(cache.written<count && micros()-started<2000);
    if(cache.written==count){
      ESP_LOGD(TAG,"Artwork cache ready: %dx%d",widths[i],heights[i]);
      attach_media_artwork_();
    }
    return; // Give the scheduler, input and audio a turn after at most 2 ms.
  }
}

void HabbitRuntime::attach_media_artwork_() {
  lv_obj_t *objects[]={media_cover_,media_backdrop_,media_page_cover_,media_page_backdrop_,idle_artwork_};
  for(size_t i=0;i<artwork_cache_.size();++i){
    auto &cache=artwork_cache_[i];auto *object=objects[i];
    if(!object || !cache.pixels || cache.written!=size_t(cache.descriptor.header.w)*cache.descriptor.header.h)continue;
    if(lv_image_get_src(object)!=&cache.descriptor)lv_image_set_src(object,&cache.descriptor);
    if(i!=4)lv_obj_remove_flag(object,LV_OBJ_FLAG_HIDDEN);
    auto *placeholder=i==0?media_placeholder_:i==2?media_page_placeholder_:nullptr;
    if(placeholder)lv_obj_add_flag(placeholder,LV_OBJ_FLAG_HIDDEN);
  }
  if(idle_screen_==IdleScreen::SCREENSAVER)refresh_idle_clock_();
}
}  // namespace esphome::habbit_runtime
