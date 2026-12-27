#pragma once

#include "detail_theme.h"
#include "mascot_assets.h"

#include "esphome/core/component.h"
#include "esphome/core/automation.h"
#include "esphome/core/preferences.h"
#include "esphome/components/api/custom_api_device.h"
#include "esphome/components/json/json_util.h"
#include "esphome/components/lvgl/lvgl_esphome.h"
#include "src/misc/cache/instance/lv_image_cache.h"
#include "esphome/components/image/image.h"
#include "esphome/components/font/font.h"
#include "esphome/components/media_player/media_player.h"
#include "esphome/components/light/light_state.h"
#include "esphome/components/habbit_artwork/habbit_artwork.h"
#include <array>
#include <memory>
#include <map>
#include <vector>
#include "motion.h"
#include "assist_audio_gate.h"
#include "pending_climate_mode.h"
#include "artwork_resampler.h"
#include "diagnostic_counters.h"
#include "psram_image.h"
#include "mdi_icons.h"
#include "esphome/components/time/real_time_clock.h"
#include "esphome/components/sensor/sensor.h"

namespace esphome::habbit_runtime {
static constexpr int CLOCK_AREA_TOP = 80;
static constexpr int CLOCK_AREA_HEIGHT = 584;  // Ends at y=664: 56 px from the screen bottom.
static constexpr int CLOCK_BADGE_HEIGHT = 64;
static constexpr int FAVORITE_LEFT = 524;
static constexpr int FAVORITE_STEP = 148;
static constexpr int FAVORITE_BUTTON_WIDTH = 124;
static constexpr int FAVORITE_ICON_SIZE = 64;
static constexpr int FAVORITE_LOGO_SIZE = 56;
static constexpr int WIDGET_EDGE_ALLOWANCE = 18;
static constexpr int WIDGET_LEFT = FAVORITE_LEFT + (FAVORITE_BUTTON_WIDTH - FAVORITE_ICON_SIZE) / 2 - WIDGET_EDGE_ALLOWANCE;
static constexpr int WIDGET_WIDTH = 4 * FAVORITE_STEP + (FAVORITE_ICON_SIZE + FAVORITE_LOGO_SIZE) / 2 + 2 * WIDGET_EDGE_ALLOWANCE;
static constexpr int CALENDAR_TOP = 112;
static constexpr int CALENDAR_HEIGHT = 132;
static constexpr int MEDIA_TOP = CALENDAR_TOP + CALENDAR_HEIGHT + 16;
static constexpr int MEDIA_HEIGHT = CALENDAR_HEIGHT;
static constexpr int GOAL_TOP = MEDIA_TOP + MEDIA_HEIGHT + 16;
static constexpr int GOAL_HEIGHT = CALENDAR_HEIGHT;

struct Block {
  std::string id, type, title, entity, unit;
  int x, y, w, h;
  uint32_t color;
  lv_obj_t *card{nullptr}, *value{nullptr}, *slider{nullptr};
};
struct HeaderConfig {
  std::string weather_entity;
  std::string language{"es"}, date_format{"long"}, temperature_unit{"celsius"};
  bool show_power_indicator{true};
};
struct ScreenSettingsConfig {
  std::string voice_payload;
  int brightness{-1}, volume{-1};
  uint32_t screen_off_seconds{0}, screensaver_seconds{0};
  bool screensaver_show_event{false}, screensaver_show_media{false};
};
struct BadgeCondition {
  std::string op, value;
  bool numeric{false};
  float number{0};
};
struct BadgeRule {
  BadgeCondition condition;
  std::string text;
  uint32_t color{0xF1F5F9};
};
struct BadgeItem {
  std::string entity, icon, history_entity;
  int decimals{0}, icon_width{0}, icon_offset{0}, width{0};
  uint32_t value_color{0xF1F5F9};
  bool conditional{false};
  std::string default_text;
  std::vector<BadgeRule> rules;
  std::vector<BadgeCondition> critical;
  lv_obj_t *container{nullptr}, *symbol{nullptr}, *value{nullptr};
  lv_obj_t *critical_tint{nullptr}, *critical_dot{nullptr};
};
struct ClockAreaConfig {
  std::string time_format{"24h"}, mascot{"habbit_avocado"}, font{"outfit"}, badge_font{"space_grotesk"};
  uint32_t badge_interval_seconds{10};
  std::vector<BadgeItem> badge;
};
struct Watch {
  std::string entity, attribute, state;
  bool fresh{false};
  // Display fallback only; never used to decide availability or send commands.
  std::string retained_reading;
  std::string retained_room;
  bool retain_room{false};
};
struct FavoritesConfig {
  struct Item { std::string entity, icon, action, name; std::vector<std::string> entities; bool favorite{false};
    bool printer_enabled{false}; std::string printer_model{"bambu_lab_p2s"}, printer_name; std::map<std::string, std::string> printer, vacuum, entity_icons, climate_types;
  };
  std::vector<Item> items, devices;
  bool custom{false}, custom_devices{false};
  bool enabled{false};
  std::string light, cover1, cover2, printer, climate, fan, temperature;
  float fan_threshold{23.0f};
};
bool device_domain_supported(const std::string &domain);
bool device_active(const std::string &entity, const std::string &state);
std::vector<std::pair<std::string, std::string>> device_signals(const FavoritesConfig &config, const std::vector<std::string> &extra = {});

inline int original_favorite_icon(const std::string &icon, bool fan = false) {
  if (icon == "google:light") return 0;
  if (icon == "google:blinds") return 1;
  if (icon == "google:deployed_code") return 2;
  if (icon == "google:mode_heat") return 3;
  if (icon == "google:mode_fan") return 4;
  if (icon == "habbit:temperature") return fan ? 4 : 3;
  return -1;
}
struct CalendarConfig {
  bool hide_without_events{false};
  std::vector<std::string> sources, agenda_sources;
  std::vector<std::pair<std::string, uint32_t>> agenda_colors;
};
struct MediaConfig {
  bool hide_when_idle{false};
  std::string entity, home_assistant_url;
};
struct GoalConfig {
  std::string entity, title, unit, icon{"mdi:chart-line"};
  double target{0};
  uint32_t color{0xBD535D};
  int decimals{0};
};
struct ProgressConfig {
  std::string entity, progress_entity, title, room_entity, elapsed_entity, file_entity, finish_entity, device_entity, power_entity;
  bool linked_device{false};
  bool hide_when_idle{true};
};
struct ReserveConfig {
  std::string entity, title, unit, icon{"mdi:cpu-64-bit"};
  double capacity{100};
  int decimals{0}, segments{24};
  bool show_quantity{true};
};
struct WidgetLayoutConfig {
  std::array<bool, 6> enabled{{true, true, true, true, true, true}};
  std::array<uint8_t, 6> order{{3, 4, 0, 1, 2, 5}};  // vacuum, printer, calendar, multimedia, goal, reserve
  ProgressConfig vacuum, printer;
  ReserveConfig reserve;
};
struct ProgressWidgetRuntime {
  lv_obj_t *card{nullptr}, *fill{nullptr}, *detail{nullptr}, *percent{nullptr};
  int width{-1};
  bool active{false};
};
struct CalendarEvent {
  time_t start{0}, end{0};
  bool all_day{false};
  std::string title, source, location, description, entity;
};
struct LegacyStoredLayout {
  uint32_t version{0};
  uint32_t length{0};
  uint32_t checksum{0};
  std::array<char, 4096> json{};
};

struct StoredLayout {
  uint32_t version{0}, length{0}, checksum{0};
  std::array<char, 65536> json{};
};

class HabbitRuntime : public Component, public api::CustomAPIDevice {
 public:
  void record_touch(bool pressed);
  void set_render_diagnostics(bool enabled) { render_diagnostics_=enabled; }
  float get_setup_priority() const override { return setup_priority::LATE; }
  void setup() override;
  void loop() override;
  void apply_layout(const std::string &payload);
  void store_theme_chunk(int offset, int size, const std::string &sha256, const std::string &data);
  const std::string &preview_theme_status() const { return preview_theme_status_; }

  Trigger<> *get_assist_trigger() { return &assist_trigger_; }
  Trigger<> *get_assist_stop_trigger() { return &assist_stop_trigger_; }
  void begin_assist_session();
  void set_assist_state(int state);
  void set_assist_transcript(const std::string &text);
  void set_assist_response(const std::string &text);
  void record_assist_audio_output(uint32_t frames) { assist_audio_gate_.record_output(frames); }
  void finish_assist_session();
  void cancel_assist_session();
  void set_assist_error(const std::string &code);
  void preview_assist_popup(const std::string &state);
  void preview_badge_history(int badge, int period);
  void set_calendar_page(bool show);
  void set_media_page(bool show);
  void set_devices_page(bool show);
  void set_settings_page(bool show);
  void set_backlight(light::LightState *backlight) { backlight_ = backlight; }
  void set_media_artwork(habbit_artwork::HabbitArtwork *artwork) { media_artwork_ = artwork; }
  void remember_home_assistant(const std::string &client, const std::string &address);
  void media_artwork_finished(bool success);
  void set_assist_player(media_player::MediaPlayer *player) { assist_player_ = player; }
  void set_header_icons(font::Font *font) { header_icons_ = font; }
  // Retain the YAML setter for existing configurations; MDI loads from the vector bank.
  void set_mdi_icons(font::Font *) {}
  void set_weather_icons(font::Font *font) { weather_icons_ = font; }
  void set_forecast_icons(font::Font *font) { forecast_icons_ = font; }
  void add_forecast_image(const std::string &state, image::Image *icon) { forecast_images_.emplace_back(state, icon); }
  void set_forecast_temperature_font(font::Font *font) { forecast_temperature_font_ = font; }
  void preview_weather(bool show) { show_weather_page_(show); }
  void set_header_clock(time::RealTimeClock *clock) { header_clock_ = clock; }
  void set_battery_level(sensor::Sensor *battery_level) { battery_level_ = battery_level; }
  void set_jarvis_clock_font(font::Font *font) { jarvis_clock_font_ = font; }
  void set_star_wars_clock_font(font::Font *font) { star_wars_clock_font_ = font; }
  void add_clock_font(const std::string &name, font::Font *font) { clock_fonts_.emplace_back(name, font); }
  void add_badge_font(const std::string &name, font::Font *font) { badge_fonts_.emplace_back(name, font); }
  void add_clock_image(image::Image *image) { clock_images_.push_back(image); }
  void add_mascot_image(const std::string &name, image::Image *image) { mascot_images_[name].push_back(image); }
  void set_demo_mode(bool enabled) { demo_enabled_ = enabled; }
  void set_offline_logo(image::Image *logo) { offline_logo_ = logo; }
  void set_pairing_logo(image::Image *logo) { pairing_logo_ = logo; }
  void set_background_tile(image::Image *image) { background_tile_ = image; }
  void set_main_background(image::Image *image) { main_background_ = image; }
  void set_calendar_icon_font(font::Font *font) { calendar_icon_font_ = font; }
  void set_calendar_fonts(font::Font *title, font::Font *detail) {
    calendar_title_font_ = title;
    calendar_detail_font_ = detail;
  }
  void set_favorite_icon(int index, image::Image *image) { favorite_icon_images_[index] = image; }
  void set_favorite_ha_logo(image::Image *image) { favorite_ha_logo_ = image; }
  void set_printer_detail_image(image::Image *image) { printer_detail_image_ = image; }
  void set_vacuum_detail_image(image::Image *image) { vacuum_detail_image_ = image; }
  void set_offline_font(font::Font *font) { offline_font_ = font; }
  void set_small_text_font(font::Font *font) { small_text_font_ = font; }
  void set_assist_fonts(font::Font *question, font::Font *answer) { assist_question_font_ = question; assist_answer_font_ = answer; }
  void set_pairing_title_font(font::Font *font) { pairing_title_font_ = font; }
  void set_pairing_ip_font(font::Font *font) { pairing_ip_font_ = font; }
  void set_setup_qr(image::Image *qr) { setup_qr_image_ = qr; }
#ifdef HABBIT_DYNAMIC_SETUP_QR
  void configure_setup_network();
#endif
  void set_setup_watermark(image::Image *image) { setup_watermark_image_ = image; }
  void set_setup_credentials(const std::string &ssid, const std::string &password) {
    setup_ssid_ = ssid; setup_password_ = password;
  }
  const std::string &status() const { return status_; }
  std::string revision() const;

 protected:
  bool parse_(const std::string &payload, std::vector<Block> &blocks, HeaderConfig &header, ClockAreaConfig &clock_area,
              FavoritesConfig &favorites, CalendarConfig &calendar, MediaConfig &media, GoalConfig &goal, WidgetLayoutConfig &widgets,
              ScreenSettingsConfig &settings, std::string &error);
  bool install_(const std::string &payload, bool persist);
  void render_();
  void prepare_hot_images_();
  image::Image *cache_hot_image_(image::Image *source,const char *name);
  struct CachedStaticImage { image::Image *source;std::unique_ptr<PsramImage> cached; };
  std::vector<CachedStaticImage> hot_images_;
  bool hot_images_prepared_{false};
  void refresh_();
  void render_clock_area_();
  void refresh_clock_area_();
  void animate_clock_area_(uint32_t now);
  void render_badge_();
  static void badge_event_(lv_event_t *event);
  void refresh_badge_();
  void layout_badges_();
  void position_badges_(float progress);
  void animate_badges_(uint32_t now);
  lv_obj_t *badge_viewport_{nullptr};
  size_t badge_first_{0};
  bool badge_animating_{false};
  uint32_t badge_changed_at_{0}, badge_step_at_{0}, badge_frame_at_{0}, badge_paused_at_{0};
  uint32_t badge_motion_frames_{0}, badge_motion_max_gap_{0};
  void render_favorites_();
  void render_calendar_widget_();
  void refresh_calendar_widget_();
  void render_calendar_page_();
  bool calendar_page_visible_() const;
  void request_calendar_page_();
  void cancel_calendar_request_();
  void show_calendar_events_(std::vector<CalendarEvent> events, const char *empty_message, bool single_event_sources = false);
  static std::string readable_calendar_text_(font::Font *font, const std::string &text);
  std::vector<CalendarEvent> calendar_snapshot_(bool sensors_only = false) const;
  optional<CalendarEvent> read_calendar_event_(const std::string &entity, time_t now, bool &available) const;
  std::string calendar_event_details_(ESPTime start, ESPTime end, bool all_day, bool show_date = true) const;
  static void calendar_page_event_(lv_event_t *event);
  enum class CalendarPhase { Waiting, Empty, Future, Today, Running };
  CalendarPhase calendar_phase_{CalendarPhase::Waiting};
  CalendarConfig calendar_config_;
  lv_obj_t *calendar_page_{nullptr}, *calendar_list_{nullptr}, *calendar_page_status_{nullptr};
  uint32_t calendar_call_id_{0};
  font::Font *calendar_icon_font_{nullptr};
  font::Font *calendar_title_font_{nullptr}, *calendar_detail_font_{nullptr};
  lv_obj_t *calendar_card_{nullptr}, *calendar_title_{nullptr}, *calendar_detail_{nullptr};
  lv_obj_t *calendar_progress_{nullptr};
  int calendar_progress_width_{0};
  void render_media_widget_();
  void render_media_page_();
  bool media_page_visible_() const;
  void refresh_media_widget_();
  void render_media_controls_(lv_obj_t *parent, int x, int y, std::array<lv_obj_t *, 3> &buttons, lv_obj_t *&toggle);
  void refresh_media_progress_();
  void update_media_artwork_(const std::string &picture);
  void reset_media_artwork_();
  void prepare_media_artwork_();
  void attach_media_artwork_();
  struct ArtworkCache {
    lv_image_dsc_t descriptor{};
    uint16_t *pixels{nullptr};
    size_t written{0};
    bool failed{false};
  };
  std::array<ArtworkCache, 5> artwork_cache_{};
  bool artwork_source_ready_{false};
  bool artwork_blur_attempted_{false};
  uint8_t *artwork_blur_temporary_{nullptr}, *artwork_blur_pixels_{nullptr};
  ArtworkBlur artwork_blur_;
  std::string media_action_(size_t index) const;
  static void media_button_event_(lv_event_t *event);
  static void media_page_event_(lv_event_t *event);
  static void media_volume_event_(lv_event_t *event);
  MediaConfig media_config_;
  habbit_artwork::HabbitArtwork *media_artwork_{nullptr};
  lv_obj_t *media_card_{nullptr}, *media_cover_{nullptr}, *media_placeholder_{nullptr};
  lv_obj_t *media_backdrop_{nullptr};
  lv_obj_t *media_title_{nullptr}, *media_artist_{nullptr}, *media_progress_{nullptr};
  std::array<lv_obj_t *, 3> media_buttons_{};
  lv_obj_t *media_toggle_icon_{nullptr};
  lv_obj_t *media_page_{nullptr}, *media_page_cover_{nullptr}, *media_page_placeholder_{nullptr};
  lv_obj_t *media_page_backdrop_{nullptr};
  lv_obj_t *media_page_title_{nullptr}, *media_page_artist_{nullptr}, *media_page_album_{nullptr};
  lv_obj_t *media_page_status_{nullptr}, *media_page_elapsed_{nullptr}, *media_page_duration_{nullptr};
  lv_obj_t *media_page_progress_{nullptr}, *media_volume_{nullptr}, *media_volume_value_{nullptr};
  std::array<lv_obj_t *, 3> media_page_buttons_{};
  lv_obj_t *media_page_toggle_icon_{nullptr};
  int media_progress_width_{0};
  uint32_t media_progress_updated_{0};
  bool media_progress_ready_{false};
  std::string media_progress_identity_;
  bool media_volume_pending_{false};
  std::string home_assistant_address_, media_picture_url_;
  void render_goal_widget_();
  void refresh_goal_widget_();
  void render_reserve_widget_();
  void refresh_reserve_widget_();
  lv_obj_t *reserve_card_{nullptr}, *reserve_percent_{nullptr};
  std::vector<lv_obj_t *> reserve_slots_, reserve_fills_;
  void render_progress_widgets_();
  void resolve_device_widgets_(const FavoritesConfig &favorites, WidgetLayoutConfig &widgets);
  void refresh_progress_widgets_();
  void layout_widgets_();
  WidgetLayoutConfig widget_layout_;
  std::array<ProgressWidgetRuntime, 2> progress_widgets_{};
  bool calendar_has_week_event_{false};
  GoalConfig goal_config_;
  lv_obj_t *goal_card_{nullptr}, *goal_fill_{nullptr}, *goal_value_{nullptr}, *goal_percent_{nullptr};
  int goal_width_{0};
  void refresh_favorites_();
  void show_legacy_device_detail_(int kind);
  void bind_favorite_action_(lv_obj_t *obj, int action);
  lv_obj_t *favorite_button_(lv_obj_t *parent, int action, int x, int y, int width, int height, const char *caption);
  static void favorite_event_(lv_event_t *event);
  bool favorite_available_(const std::string &entity) const;
  std::string favorite_cover_text_(const std::string &entity) const;
  void build_device_entries_();
  bool activate_device_entity_(const std::string &entity);
  void activate_device_(size_t index);
  void toggle_device_(const FavoritesConfig::Item &item);
  void show_device_detail_(const FavoritesConfig::Item &item);
  void hide_device_detail_();
  bool device_detail_visible_() const;
  void refresh_device_detail_();
  void update_device_page_();
  static void device_page_event_(lv_event_t *event);
  static void device_control_event_(lv_event_t *event);
  static void progress_device_event_(lv_event_t *event);
  struct DeviceControl {
    std::string entity, domain, icon, climate_type{"auto"}, tank_entity, tank_kind;
    lv_obj_t *status{nullptr}, *slider{nullptr}, *value{nullptr};
    std::string field;
    bool special{false}, printer_enabled{false};
    lv_obj_t *card{nullptr}, *dial{nullptr}, *secondary{nullptr}, *progress{nullptr};
    std::map<int,lv_obj_t *> controls, values;
    std::map<int,std::string> fields, commands;
    std::map<std::string,std::string> printer, vacuum;
    lv_obj_t *title{nullptr}, *changed{nullptr}, *light_icon{nullptr}, *wheel_marker{nullptr};
    int light_mode{0}; float hue{0}, saturation{100}, white_min{2000}, white_max{6500}; uint32_t last_updated{0}, metadata_requested{0};
    bool metadata_pending{false}, wheel_dragging{false}, climate_cooling{false}, climate_orientation_known{false}; std::string light_snapshot;
    PendingClimateMode climate_pending;
    uint32_t color_pending_until{0};
    int fan_speed{-1}; bool fan_on{false}, fan_reverse{false}, vacuum_working{false};
    struct Wheel {lv_image_dsc_t descriptor{};std::vector<uint8_t> pixels;~Wheel(){lv_image_cache_drop(&descriptor);}};
    std::unique_ptr<Wheel> wheel;
  };
  bool render_light_detail_(DeviceControl &control,lv_obj_t *card,size_t index);
  void render_fan_detail_(DeviceControl &control,lv_obj_t *card,size_t index);
  bool refresh_fan_detail_(DeviceControl &control);
  bool fan_device_event_(DeviceControl &control,int code,lv_obj_t *target);
  void render_device_power_(DeviceControl &control,lv_obj_t *card,size_t index,int top,int height);
  void refresh_device_power_(DeviceControl &control,bool on,bool available,lv_color_t color);
  bool refresh_light_detail_(DeviceControl &control);
  void refresh_device_name_(DeviceControl &c);
  bool light_device_event_(DeviceControl &control,int code,lv_obj_t *target);
  static void light_wheel_event_(lv_event_t *event);
  static void light_temperature_event_(lv_event_t *event);
  void request_device_metadata_(const std::string &entity);
  void cancel_device_metadata_();
  std::vector<uint32_t> device_metadata_calls_;
  uint32_t device_detail_generation_{0};
  bool render_special_device_(DeviceControl &control, lv_obj_t *card, size_t index);
  bool refresh_special_device_(DeviceControl &control);
  void render_printer_detail_(DeviceControl &control, lv_obj_t *card, size_t index);
  void layout_printer_detail_(DeviceControl &control, bool has_file);
  bool refresh_printer_detail_(DeviceControl &control);
  void render_vacuum_detail_(DeviceControl &control, lv_obj_t *card, size_t index);
  bool refresh_vacuum_detail_(DeviceControl &control);
  bool vacuum_device_event_(DeviceControl &control, int code);
  bool special_device_event_(DeviceControl &control, int code, lv_obj_t *target);
  std::vector<FavoritesConfig::Item> device_entries_;
  std::vector<DeviceControl> device_controls_;
  FavoritesConfig::Item detail_device_;
  lv_obj_t *device_detail_{nullptr}, *devices_counter_{nullptr};
  lv_obj_t *devices_previous_{nullptr}, *devices_next_{nullptr};
  size_t device_page_index_{0};
  bool device_detail_return_{false};
  void render_devices_page_();
  void refresh_devices_page_();
  bool devices_page_visible_() const;
  void render_settings_page_();
  void refresh_settings_page_();
  bool settings_page_visible_() const;
  int local_volume_percent_() const;
  void set_local_volume_(int percent);
  static void settings_event_(lv_event_t *event);
  static void settings_idle_event_(lv_event_t *event);
  static void settings_assistant_event_(lv_event_t *event);
  void request_assistant_options_();
  void refresh_assistant_selector_();
  void cancel_assistant_options_();
  bool save_local_idle_settings_();
  void apply_screen_settings_(const ScreenSettingsConfig &settings);
  void update_idle_screen_();
  void wake_idle_screen_();
  void refresh_idle_clock_();
  static void idle_wake_event_(lv_event_t *event);
  enum class IdleScreen { AWAKE, SCREENSAVER, OFF };
  ScreenSettingsConfig screen_settings_;
  bool screen_settings_initialized_{false};
  IdleScreen idle_screen_{IdleScreen::AWAKE};
  lv_obj_t *idle_overlay_{nullptr}, *idle_clock_{nullptr}, *idle_period_{nullptr};
  lv_obj_t *idle_wallpaper_{nullptr}, *idle_artwork_{nullptr}, *idle_shade_{nullptr};
  lv_obj_t *idle_event_{nullptr}, *idle_event_icon_{nullptr}, *idle_media_{nullptr}, *idle_media_icon_{nullptr};
  float idle_restore_brightness_{1.0f};
  uint32_t idle_clock_updated_{0};
  light::LightState *backlight_{nullptr};
  lv_obj_t *settings_page_{nullptr};
  std::array<lv_obj_t *, 2> settings_sliders_{}, settings_values_{};
  struct LocalIdleSettings {
    uint32_t version{1};
    std::array<uint32_t, 2> baseline{}, seconds{}, delay{{60, 300}};
  } local_idle_settings_;
  ESPPreferenceObject local_idle_preference_;
  bool local_idle_loaded_{false};
  std::array<lv_obj_t *, 2> settings_idle_toggle_{}, settings_idle_value_{}, settings_idle_unit_{};
  std::array<lv_obj_t *, 2> settings_idle_minus_{}, settings_idle_plus_{};
  std::array<bool, 2> settings_idle_minutes_{{true, true}};
  lv_obj_t *settings_hint_{nullptr};
  lv_obj_t *settings_assistant_{nullptr};
  std::string settings_assistant_entity_, settings_assistant_current_;
  std::vector<std::string> settings_assistant_options_;
  uint32_t settings_assistant_call_{0}, settings_assistant_requested_{0};
  struct DeviceTile {
    lv_obj_t *card{nullptr}, *status{nullptr};
    std::string entity;
    bool cover{false};
    lv_obj_t *title{nullptr};
    size_t index{0};
  };
  lv_obj_t *devices_page_{nullptr};
  std::vector<DeviceTile> device_tiles_;
  FavoritesConfig favorites_;
  std::array<image::Image *, 5> favorite_icon_images_{};
  image::Image *favorite_ha_logo_{nullptr};
  image::Image *printer_detail_image_{nullptr};
  image::Image *vacuum_detail_image_{nullptr};
  std::array<lv_obj_t *, 5> favorite_buttons_{}, favorite_symbols_{};
  std::array<int, 4> favorite_opacity_{{-1, -1, -1, -1}};
  bool favorite_fan_selected_{false};
  lv_obj_t *favorite_overlay_{nullptr}, *favorite_panel_{nullptr}, *favorite_title_{nullptr};
  lv_obj_t *favorite_printer_status_{nullptr}, *favorite_printer_button_{nullptr};
  std::array<lv_obj_t *, 2> favorite_cover_rows_{}, favorite_cover_status_{};
  std::array<std::array<lv_obj_t *, 3>, 2> favorite_cover_buttons_{};
  std::vector<std::pair<std::string, font::Font *>> badge_fonts_;
  font::Font *badge_selected_font_{nullptr};
  int clock_scene_shift_{0};
  ClockAreaConfig clock_config_;
  std::vector<std::pair<std::string, font::Font *>> clock_fonts_;
  struct MascotDownload {
    std::unique_ptr<uint8_t, decltype(&heap_caps_free)> compressed{nullptr, heap_caps_free};
    std::unique_ptr<uint8_t, decltype(&heap_caps_free)> pixels{nullptr, heap_caps_free};
    std::array<std::unique_ptr<image::Image>, 2> poses;
    std::string sha256;
    size_t size{0}, offset{0};
    uint32_t call{0}, next_request{0};
  } mascot_;
  void update_mascot_();
  void reset_mascot_();
  void fail_mascot_download_();
  bool accept_mascot_chunk_(JsonObjectConst data);
  bool decode_mascot_();
  void show_mascot_();
  std::vector<image::Image *> downloaded_poses_;
  std::vector<image::Image *> clock_images_;
  std::map<std::string, std::vector<image::Image *>> mascot_images_;
  font::Font *jarvis_clock_font_{nullptr};
  font::Font *star_wars_clock_font_{nullptr};
  const std::vector<image::Image *> &original_clock_poses_() const {
    const auto mascot = mascot_images_.find(clock_config_.mascot);
    if (mascot != mascot_images_.end() && !mascot->second.empty()) return mascot->second;
    return clock_images_.empty() ? downloaded_poses_ : clock_images_;
  }
  const std::vector<image::Image *> &clock_poses_() const {
    return preview_poses_.empty() ? original_clock_poses_() : preview_poses_;
  }
  int clock_art_top_() const { return preview_theme_ ? 112 : clock_config_.mascot == "homie" ? 136 : 64; }
  lv_obj_t *clock_area_{nullptr}, *clock_text_{nullptr}, *clock_period_{nullptr};
  lv_obj_t *clock_art_{nullptr}, *clock_art_overlay_{nullptr};
  std::array<lv_obj_t *, 7> clock_highlights_{};
  std::array<lv_obj_t *, 3> clock_variants_{};
  uint32_t star_wars_cycle_{UINT32_MAX};
  std::array<size_t, 3> star_wars_order_{{0, 1, 2}};
  uint32_t clock_started_{0}, clock_frame_at_{0}, clock_changed_at_{0};
  size_t clock_pose_{0};
  void render_assist_popup_();
  void refresh_assist_popup_();
  void animate_assist_popup_(uint32_t now);
  void dismiss_assist_popup_(bool stop);
  static void assist_popup_event_(lv_event_t *event);
  lv_obj_t *assist_overlay_{nullptr}, *assist_panel_{nullptr};
  lv_obj_t *assist_title_label_{nullptr}, *assist_body_{nullptr};
  lv_obj_t *assist_question_label_{nullptr}, *assist_answer_label_{nullptr};
  std::array<lv_obj_t *, 5> assist_bars_{};
  std::array<float, 5> assist_bar_heights_{};
  std::string assist_question_, assist_answer_, assist_error_;
  bool assist_popup_requested_{false}, assist_popup_visible_{false}, assist_preview_{false};
  bool assist_session_live_{false}, assist_dismissed_{false}, assist_pipeline_ended_{false};
  bool assist_popup_dirty_{true}, assist_scroll_reset_{true}, assist_audio_seen_{false};
  AssistAudioGate assist_audio_gate_;
  int assist_phase_{0}, assist_drawn_phase_{-1};
  uint32_t assist_motion_at_{0}, assist_entered_at_{0}, assist_end_at_{0}, assist_terminal_at_{0};
  uint32_t assist_animation_sample_at_{0}, assist_animation_frames_{0}, assist_animation_max_gap_{0};
  void render_header_();
  void refresh_header_();
  static void header_event_(lv_event_t *event);
  lv_obj_t *render_detail_page_();
  void add_page_home_button_(lv_obj_t *page, lv_event_cb_t on_click);
  bool detail_page_visible_() const;
  void render_weather_page_();
  void show_weather_page_(bool show);
  void request_weather_forecast_();
  void cancel_weather_forecast_();
  void show_weather_forecast_(JsonArrayConst forecast);
  bool weather_page_visible_() const;
  static void weather_home_event_(lv_event_t *event);
  static const char *weather_icon_(const std::string &state);
  static uint32_t weather_color_(const std::string &state);
  std::string weather_temperature_(float value) const;
  struct ForecastCard {
    lv_obj_t *panel, *day, *icon, *symbol, *high, *low, *rain, *separator;
  };
  static constexpr size_t FORECAST_DAY_COUNT = 7;
  std::array<ForecastCard, FORECAST_DAY_COUNT> forecast_cards_{};
  std::vector<std::pair<std::string, image::Image *>> forecast_images_;
  lv_obj_t *weather_page_{nullptr}, *weather_message_{nullptr}, *header_weather_button_{nullptr};
  font::Font *forecast_icons_{nullptr};
  font::Font *forecast_temperature_font_{nullptr};
  uint32_t weather_call_id_{0};
  void render_history_page_();
  void show_history_page_(const BadgeItem &badge, int period = 0);
  void close_history_page_();
  bool history_page_visible_() const;
  void request_history_(int period);
  void cancel_history_request_();
  void draw_history_(const JsonObjectConst &response);
  static void history_button_event_(lv_event_t *event);
  static void widget_history_event_(lv_event_t *event);
  static void history_plot_event_(lv_event_t *event);
  struct HistoryPoint {
    time_t timestamp;
    double value;
  };
  std::vector<HistoryPoint> history_points_;
  std::string history_entity_;
  lv_obj_t *history_page_{nullptr}, *history_sensor_{nullptr}, *history_icon_{nullptr}, *history_plot_{nullptr};
  lv_obj_t *history_message_{nullptr};
  std::array<lv_obj_t *, 4> history_tabs_{};
  std::array<lv_obj_t *, 5> history_x_ticks_{}, history_y_ticks_{};
  time_t history_start_{0}, history_end_{0};
  double history_low_{0}, history_high_{0};
  uint32_t history_call_id_{0};
  int history_period_{0};
  HeaderConfig header_;
  font::Font *header_icons_{nullptr}, *weather_icons_{nullptr};
  MdiFont *mdi_icons_{nullptr};
  std::vector<lv_obj_t *> custom_favorite_buttons_, custom_favorite_symbols_;
  time::RealTimeClock *header_clock_{nullptr};
  sensor::Sensor *battery_level_{nullptr};
  lv_obj_t *header_temperature_{nullptr}, *header_date_{nullptr}, *header_weather_{nullptr}, *header_wifi_{nullptr};
  lv_obj_t *header_microphone_{nullptr}, *header_volume_{nullptr}, *header_battery_{nullptr}, *header_percentage_{nullptr};
  lv_obj_t *header_settings_{nullptr};
  uint32_t header_updated_{0};
  bool home_was_visible_{false};
  enum class ConnectionScreen { INITIAL, WIFI_SETUP, HA_PAIRING, ONLINE, LOST };
  void render_setup_();
  void tile_background_(lv_obj_t *parent);
  void update_connection_screen_();
  lv_obj_t *setup_text_(lv_obj_t *parent, const char *text, int x, int y, int width, uint32_t color = 0xF1F5F9);
  lv_obj_t *setup_button_(lv_obj_t *parent, const char *text, int x, int y, int width, int action);
  static void setup_event_(lv_event_t *event);
  void render_demo_();
  void show_demo_(bool show);
  void animate_demo_(uint32_t now);
  static void demo_event_(lv_event_t *event);
  void watch_(const std::string &entity, const std::string &attribute);
  const Watch *find_(const std::string &entity, const std::string &attribute) const;
  static void event_(lv_event_t *event);
  static uint32_t checksum_(const std::string &payload);
  std::vector<Block> blocks_;
  std::vector<Watch> watches_;
  Trigger<> assist_trigger_, assist_stop_trigger_;
  ESPPreferenceObject preference_;
  ESPPreferenceObject linked_preference_;
  bool ever_linked_{false}, force_wifi_setup_{false};
  ConnectionScreen connection_screen_{ConnectionScreen::INITIAL};
  lv_obj_t *setup_{nullptr}, *pairing_{nullptr}, *setup_qr_{nullptr}, *setup_status_{nullptr};
  lv_obj_t *setup_steps_{nullptr}, *setup_password_label_{nullptr};
  lv_obj_t *setup_password_icon_{nullptr};
  lv_obj_t *setup_title_{nullptr}, *setup_address_{nullptr};
  lv_obj_t *setup_back_{nullptr}, *pairing_address_{nullptr};
  lv_obj_t *offline_status_{nullptr};
  lv_obj_t *offline_wifi_button_{nullptr};
  image::Image *setup_qr_image_{nullptr};
#ifdef HABBIT_DYNAMIC_SETUP_QR
  bool setup_qr_encoded_{false};
#endif
  image::Image *setup_watermark_image_{nullptr};
  std::string setup_ssid_, setup_password_;
  lv_obj_t *root_{nullptr}, *offline_{nullptr};
  image::Image *offline_logo_{nullptr};
  image::Image *pairing_logo_{nullptr};
  image::Image *background_tile_{nullptr};
  image::Image *main_background_{nullptr};
  struct ThemeStyle {
    uint32_t clock_foreground, header_foreground, header_background, header_opacity;
    uint32_t badge_foreground, badge_background, badge_opacity;
    uint32_t widget_foreground, widget_background, widget_opacity, progress;
    uint32_t favorite_foreground, favorite_opacity, font;
  };
  struct PreviewTheme {
    std::unique_ptr<uint8_t, decltype(&free)> bytes{nullptr, free};
    std::unique_ptr<image::Image> background;
    std::array<std::unique_ptr<image::Image>, 2> mascot;
    ThemeStyle style{};
    bool rings{false}, fade{false};
    bool star_wars{false};
    std::array<std::unique_ptr<image::Image>, 3> variants;
    uint16_t variant_x{0}, variant_y{0};
    uint16_t overlay_x{0}, overlay_y{0};
    int progress_card_background_opacity{-1}, progress_card_fill_opacity{-1};
    int progress_card_fill_percent{-1};
    uint32_t active_device_foreground{UINT32_MAX}, screensaver_foreground{UINT32_MAX};
    std::unique_ptr<page_ui::DetailTheme> detail;
    std::string hash;
  };
  std::unique_ptr<PreviewTheme> preview_theme_;
  std::unique_ptr<uint8_t, decltype(&free)> theme_record_{nullptr, free};
  size_t theme_record_bytes_{0};
  std::unique_ptr<PreviewTheme> decode_theme_(uint8_t *record, size_t size);
  void restore_theme_();
  void select_theme_(std::unique_ptr<PreviewTheme> theme);
  void draw_theme_rings_(uint32_t elapsed);
  std::vector<image::Image *> preview_poses_;
  std::string preview_theme_status_{"original"};
  size_t preview_offset_{0};
  uint32_t preview_last_chunk_{0};
  bool preview_clear_{false};
  void update_preview_theme_();
  void destroy_ui_();
  void theme_widget_surface_(lv_obj_t *card, int radius, bool dimmed = false);
  void theme_progress_card_surface_(lv_obj_t *card);
  lv_opa_t theme_progress_card_fill_(lv_opa_t fallback) const;
  uint32_t theme_widget_fg_(uint32_t fallback) const;
  uint32_t theme_progress_(uint32_t fallback) const;
  const std::string &theme_font_(const std::string &fallback) const;

  font::Font *offline_font_{nullptr};
  font::Font *small_text_font_{nullptr};
  font::Font *assist_question_font_{nullptr}, *assist_answer_font_{nullptr};
  font::Font *pairing_title_font_{nullptr};
  font::Font *pairing_ip_font_{nullptr};
  media_player::MediaPlayer *assist_player_{nullptr};
  bool assist_announcing_{false};
  lv_obj_t *demo_{nullptr}, *demo_card_{nullptr}, *demo_button_{nullptr};
  lv_obj_t *demo_state_{nullptr}, *demo_source_{nullptr};
  std::array<lv_obj_t *, 5> demo_bars_{};
  motion::Spring demo_spring_;
  uint32_t demo_entered_{0}, demo_last_frame_{0}, demo_state_changed_{0};
  uint32_t demo_metrics_at_{0}, demo_ticks_{0}, demo_max_gap_{0}, demo_renders_{0};
  int demo_assist_state_{1}, demo_shown_state_{-1}, real_assist_state_{0};
  int demo_button_width_{-1}, demo_entry_opacity_{-1};
  bool demo_enabled_{false}, demo_visible_{false}, preview_offline_{false};
  std::string pending_, status_{"Sin configurar"};
  uint32_t revision_{0};
  uint32_t last_check_{0};
  bool connected_{false}, dirty_{false}, persisted_{false};
  void performance_tick_();
  enum class RenderZone : uint8_t { BACKGROUND,HEADER,CLOCK,MASCOT,BADGES,CALENDAR,MEDIA_BG,MEDIA_COVER,MEDIA,
    GOAL,LEVEL,PROGRESS,FAVORITES,WEATHER_PAGE,HISTORY_PAGE,CALENDAR_PAGE,MEDIA_PAGE,DEVICES_PAGE,DEVICE_DETAIL,
    SETTINGS_PAGE,ASSIST,IDLE,OTHER,COUNT };
  RenderZone performance_zone_(lv_obj_t *object) const;
  unsigned performance_target_(lv_obj_t *object) const;
  void observe_interaction_(lv_obj_t *object);
  void install_render_diagnostics_();
  void report_render_diagnostics_();
  static void performance_target_event_(lv_event_t *event);
  static int32_t performance_dispatch_(lv_draw_unit_t *unit,lv_layer_t *layer);
  static HabbitRuntime *performance_draw_owner_;
  int32_t (*performance_original_dispatch_)(lv_draw_unit_t *,lv_layer_t *){nullptr};
  bool render_diagnostics_{false},performance_draw_attempted_{false};
  uint32_t performance_frame_serial_{0};
  uint64_t performance_probe_overhead_us_{0};
  std::array<DrawDiagnostic,static_cast<size_t>(RenderZone::COUNT)> performance_zones_{};
  std::array<InteractionDiagnostic,2> performance_targets_{};
  std::array<uint32_t,3> performance_target_hits_{};
  lv_display_t *performance_display_{nullptr};
  lv_indev_t *performance_input_{nullptr};
  uint32_t performance_sample_at_{0}, performance_loop_at_{0}, performance_loops_{0}, performance_gap_max_{0};
  uint32_t performance_render_at_{0}, performance_renders_{0}, performance_render_max_{0};
  uint64_t performance_render_total_{0};
  uint32_t performance_flush_at_{0},performance_flushes_{0},performance_flush_max_{0};
  uint32_t performance_over_100ms_{0},performance_over_250ms_{0};
  uint64_t performance_flush_total_{0},performance_flush_pixels_{0};
  uint32_t performance_raw_press_at_{0}, performance_raw_release_at_{0};
  bool touch_active_{false};
  bool touch_seen_{false};
  uint32_t touch_activity_at_{0};
  bool touch_interacting_(uint32_t now) const {
    return touch_active_ || (touch_seen_ && now-touch_activity_at_<180);
  }
  bool performance_press_pending_{false}, performance_release_pending_{false};
  uint32_t performance_raw_presses_{0}, performance_raw_releases_{0}, performance_presses_{0}, performance_releases_{0};
  uint32_t performance_input_max_{0}, performance_state_changes_{0}, performance_state_duplicates_{0};
};
}  // namespace esphome::habbit_runtime
