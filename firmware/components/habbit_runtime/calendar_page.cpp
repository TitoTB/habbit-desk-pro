#include "habbit_runtime.h"
#include "page_ui.h"
#include "esphome/components/api/homeassistant_service.h"
#include "esphome/core/log.h"
#include "src/misc/lv_text_private.h"
#include <algorithm>

namespace esphome::habbit_runtime {
using namespace page_ui;
namespace {
constexpr char TAG[] = "habbit.calendar";
constexpr int AGENDA_DAYS = 14;
constexpr size_t MAX_EVENTS = 20;
constexpr int ROW_WIDTH = 1166, ROW_GAP = 12, ROW_RADIUS = 20, DIVIDER_WIDTH = 4;
constexpr char AGENDA_TEMPLATE[] = R"(
{%- set agenda = namespace(rows=[]) -%}
{%- for entity, calendar in response.items() -%}
  {%- set source = ((state_attr(entity, 'friendly_name') or entity) | striptags)[:60] -%}
  {%- for event in calendar.events -%}
    {%- set start = as_datetime(event.start, none) -%}
    {%- set end = as_datetime(event.end, none) -%}
    {%- if start is not none and end is not none and as_local(end) > now() -%}
      {%- set agenda.rows = agenda.rows + [dict(
           start=as_timestamp(as_local(start)) | int, end=as_timestamp(as_local(end)) | int,
           all_day=(event.start | length == 10),
           title=((event.summary | default('', true)) | striptags)[:100], source=source, entity=entity,
           location=((event.location | default('', true)) | striptags)[:80],
           description=(((event.description | default('', true)) | striptags) | truncate(120, true, '...', 0)))] -%}
    {%- endif -%}
  {%- endfor -%}
{%- endfor -%}
{{ (agenda.rows | sort(attribute='start'))[:20] }}
)";

}  // namespace

std::string HabbitRuntime::readable_calendar_text_(font::Font *font, const std::string &text) {
  std::string result;
  uint32_t offset = 0;
  bool space = false;
  while (offset < text.size()) {
    const uint32_t begin = offset;
    const uint32_t codepoint = lv_text_encoded_next(text.c_str(), &offset);
    if (offset <= begin || codepoint == 0) break;
    // Remove complete keycap emoji sequences, including their otherwise printable digit.
    if (codepoint == '#' || codepoint == '*' || (codepoint >= '0' && codepoint <= '9')) {
      uint32_t next_offset = offset;
      auto next = lv_text_encoded_next(text.c_str(), &next_offset);
      if (next == 0xFE0F) next = lv_text_encoded_next(text.c_str(), &next_offset);
      if (next == 0x20E3) { offset = next_offset; continue; }
    }
    // A variation selector requests the emoji presentation of the preceding symbol.
    uint32_t next_offset = offset;
    if (lv_text_encoded_next(text.c_str(), &next_offset) == 0xFE0F) {
      offset = next_offset;
      continue;
    }
    if (codepoint == ' ' || codepoint == '\n' || codepoint == '\r' || codepoint == '\t') {
      space = !result.empty();
      continue;
    }
    // Use the actual label font rather than retaining unsupported emoji, joiners or tags.
    if (!font->find_glyph(codepoint)) continue;
    if (space) { result += ' '; space = false; }
    result.append(text, begin, offset - begin);
  }
  return result;
}

namespace {
lv_obj_t *row_label(lv_obj_t *parent, font::Font *font, const std::string &text, uint32_t color,
                    int x, int y, int width, int lines = 1, lv_text_align_t align = LV_TEXT_ALIGN_LEFT) {
  auto *item = label(parent, font, text.c_str(), color, x, y, width, align);
  lv_obj_set_height(item, lv_font_get_line_height(font->get_lv_font()) * lines);
  lv_label_set_long_mode(item, LV_LABEL_LONG_DOT);
  return item;
}
}  // namespace

void HabbitRuntime::render_calendar_page_() {
  calendar_page_ = nullptr;
  if (!calendar_card_) return;
  const bool es = header_.language == "es";
  calendar_page_ = render_detail_page_();
  label(calendar_page_, assist_answer_font_, es ? "Calendario" : "Calendar", WHITE, 48, 39, 500, LV_TEXT_ALIGN_LEFT);
  calendar_page_status_ = label(calendar_page_, offline_font_, "", WHITE, 48, 100, 1100, LV_TEXT_ALIGN_LEFT);
  calendar_list_ = panel(calendar_page_, 0, LV_OPA_TRANSP, 0);
  lv_obj_set_pos(calendar_list_, 48, 154);
  lv_obj_set_size(calendar_list_, 1184, 518);
  lv_obj_add_flag(calendar_list_, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(calendar_list_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(calendar_list_, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(calendar_list_, LV_SCROLLBAR_MODE_AUTO);
  lv_obj_set_style_bg_color(calendar_list_, lv_color_hex(WHITE), LV_PART_SCROLLBAR);
  lv_obj_set_style_bg_opa(calendar_list_, 135, LV_PART_SCROLLBAR);
  lv_obj_set_style_width(calendar_list_, 5, LV_PART_SCROLLBAR);
  lv_obj_set_style_radius(calendar_list_, 3, LV_PART_SCROLLBAR);
  add_page_home_button_(calendar_page_, calendar_page_event_);
}

bool HabbitRuntime::calendar_page_visible_() const {
  return calendar_page_ && !lv_obj_has_flag(calendar_page_, LV_OBJ_FLAG_HIDDEN);
}

void HabbitRuntime::calendar_page_event_(lv_event_t *event) {
  auto *self = static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
  self->set_calendar_page(lv_event_get_current_target(event) == self->calendar_card_);
}

void HabbitRuntime::set_calendar_page(bool show) {
  if (!show) {
    if (calendar_page_) lv_obj_add_flag(calendar_page_, LV_OBJ_FLAG_HIDDEN);
    cancel_calendar_request_();
    return;
  }
  if (!calendar_page_ || calendar_page_visible_() || connection_screen_ != ConnectionScreen::ONLINE) return;
  set_devices_page(false);
  show_weather_page_(false);
  close_history_page_();
  lv_obj_clean(calendar_list_);
  lv_obj_scroll_to_y(calendar_list_, 0, LV_ANIM_OFF);
  lv_obj_move_foreground(calendar_page_);
  lv_obj_remove_flag(calendar_page_, LV_OBJ_FLAG_HIDDEN);
  request_calendar_page_();
}

void HabbitRuntime::cancel_calendar_request_() {
  if (calendar_call_id_ == 0) return;
  const uint32_t call_id = calendar_call_id_;
  calendar_call_id_ = 0;
  cancel_timeout("calendar_agenda");
  api::global_api_server->handle_action_response(call_id, false, StringRef());
}

std::vector<CalendarEvent> HabbitRuntime::calendar_snapshot_(bool sensors_only) const {
  std::vector<CalendarEvent> events;
  const auto now = header_clock_->now();
  if (!now.is_valid()) return events;
  bool available = false;
  for (const auto &entity : calendar_config_.sources) {
    if (sensors_only && entity.rfind("sensor.", 0) != 0) continue;
    auto event = read_calendar_event_(entity, now.timestamp, available);
    if (event) events.push_back(std::move(*event));
  }
  return events;
}

void HabbitRuntime::request_calendar_page_() {
  const bool es = header_.language == "es";
  const auto now = header_clock_->now();
  if (!now.is_valid()) {
    lv_label_set_text(calendar_page_status_, es ? "Esperando la hora de Home Assistant" : "Waiting for Home Assistant time");
    return;
  }
  std::string entities;
  const auto &sources = calendar_config_.agenda_sources.empty() ? calendar_config_.sources : calendar_config_.agenda_sources;
  for (const auto &entity : sources) {
    if (entity.rfind("calendar.", 0) != 0) continue;
    if (!entities.empty()) entities += ',';
    entities += entity;
  }
  if (entities.empty()) {
    show_calendar_events_(calendar_snapshot_(), es ? "Sin próximos eventos disponibles" : "No upcoming events available", true);
    return;
  }

  lv_label_set_text(calendar_page_status_, es ? "Consultando la agenda…" : "Loading the agenda…");
  ESPTime start = now;
  start.hour = start.minute = start.second = 0;
  // Advance the civil date before resolving both midnights in the local timezone.
  start.recalc_timestamp_utc(false);
  auto end = ESPTime::from_epoch_utc(start.timestamp + AGENDA_DAYS * 86400);
  start.recalc_timestamp_local();
  end.recalc_timestamp_local();
  const auto from = ESPTime::from_epoch_utc(start.timestamp).strftime("%Y-%m-%dT%H:%M:%SZ");
  const auto until = ESPTime::from_epoch_utc(end.timestamp).strftime("%Y-%m-%dT%H:%M:%SZ");

  static uint32_t next_call = 0x43000000;
  const uint32_t call_id = calendar_call_id_ = ++next_call;
  auto *server = api::global_api_server;
  server->register_action_response_callback(call_id, [this, call_id, es, limit = end.timestamp](const api::ActionResponse &response) {
    if (calendar_call_id_ != call_id) return;
    calendar_call_id_ = 0;
    cancel_timeout("calendar_agenda");
    if (!calendar_page_visible_()) return;
    const auto rows = response.get_json()["response"].as<JsonArrayConst>();
    if (!response.is_success() || rows.isNull()) {
      ESP_LOGW(TAG, "Calendar agenda request failed");
      show_calendar_events_(calendar_snapshot_(), es ? "No se pudo consultar la agenda" : "Could not load the agenda", true);
      return;
    }
    std::vector<CalendarEvent> events;
    events.reserve(std::min(rows.size(), MAX_EVENTS));
    const auto now = header_clock_->now().timestamp;
    for (JsonObjectConst row : rows) {
      const auto start = row["start"].as<time_t>(), end = row["end"].as<time_t>();
      if (start <= 0 || end <= start || end <= now) continue;
      events.push_back({start, end, row["all_day"] | false, row["title"] | "", row["source"] | "",
                        row["location"] | "", row["description"] | "", row["entity"] | ""});
      if (events.size() == MAX_EVENTS) break;
    }
    if (calendar_config_.agenda_sources.empty()) {
      for (auto &event : calendar_snapshot_(true)) {
        if (event.start >= limit || std::any_of(events.begin(), events.end(), [&](const CalendarEvent &other) {
              return other.start == event.start && other.end == event.end && other.title == event.title;
            })) continue;
        events.push_back(std::move(event));
      }
    }
    show_calendar_events_(std::move(events), es ? "Sin eventos en los próximos 14 días" : "No events in the next 14 days");
  });

  api::HomeassistantActionRequest call;
  call.service = StringRef("calendar.get_events");
  call.call_id = call_id;
  call.wants_response = true;
  call.response_template = StringRef(AGENDA_TEMPLATE);
  call.data.init(3);
  for (const auto &[key, value] : {std::pair{"entity_id", entities.c_str()},
                                  std::pair{"start_date_time", from.c_str()}, std::pair{"end_date_time", until.c_str()}}) {
    auto &entry = call.data.emplace_back();
    entry.key = StringRef(key);
    entry.value = StringRef(value);
  }
  server->send_homeassistant_action(call);
  set_timeout("calendar_agenda", 12000, [call_id]() {
    api::global_api_server->handle_action_response(call_id, false, StringRef());
  });
}

void HabbitRuntime::show_calendar_events_(std::vector<CalendarEvent> events, const char *empty_message, bool single_event_sources) {
  const bool es = header_.language == "es";
  lv_label_set_text(calendar_page_status_, events.empty() ? empty_message :
      single_event_sources ? (es ? "Próximos eventos disponibles" : "Available upcoming events") :
                             "");
  std::stable_sort(events.begin(), events.end(), [](const CalendarEvent &a, const CalendarEvent &b) { return a.start < b.start; });
  if (events.size() > MAX_EVENTS) events.resize(MAX_EVENTS);
  auto *title_font = calendar_title_font_ ? calendar_title_font_ : offline_font_;
  auto *detail_font = calendar_detail_font_ ? calendar_detail_font_ : offline_font_;
  const auto now = header_clock_->now().timestamp;
  static const char *const months_es[] = {"Ene", "Feb", "Mar", "Abr", "May", "Jun", "Jul", "Ago", "Sep", "Oct", "Nov", "Dic"};
  static const char *const months_en[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  const auto *months = es ? months_es : months_en;
  int y = 0;
  for (const auto &event : events) {
    const auto title = readable_calendar_text_(title_font, event.title);
    const auto source = readable_calendar_text_(detail_font, event.source);
    const auto location = readable_calendar_text_(detail_font, event.location);
    const auto description = readable_calendar_text_(offline_font_, event.description);
    auto start = ESPTime::from_epoch_local(event.start);
    const auto end = ESPTime::from_epoch_local(event.end);
    const bool ongoing = event.start <= now;
    const int row_height = description.empty() ? 110 : 184;
    auto *row = detail_panel(calendar_list_, 0, y, ROW_WIDTH, row_height, ROW_RADIUS);

    row_label(row, assist_answer_font_, start.strftime("%d"), ongoing ? ACCENT : WHITE, 0, 8, 124, 1, LV_TEXT_ALIGN_CENTER);
    row_label(row, detail_font, months[start.month - 1], WHITE, 0, 63, 124, 1, LV_TEXT_ALIGN_CENTER);
    const auto &colors = calendar_config_.agenda_colors;
    const auto color = std::find_if(colors.begin(), colors.end(), [&event](const auto &item) { return item.first == event.entity; });
    auto *divider = panel(row, color == colors.end() ? ACCENT : color->second, LV_OPA_COVER, DIVIDER_WIDTH / 2);
    lv_obj_set_pos(divider, 126, 15);
    lv_obj_set_size(divider, DIVIDER_WIDTH, row_height - 30);

    row_label(row, title_font, title.empty() ? (es ? "Sin título" : "Untitled event") : title,
              WHITE, 151, 13, 986);
    std::string detail = calendar_event_details_(start, end, event.all_day, false);
    if (ongoing) detail = (es ? "En curso · " : "In progress · ") + detail;
    for (const auto *text : {&source, &location}) if (!text->empty()) detail += " · " + *text;
    row_label(row, detail_font, detail, ongoing ? ACCENT : WHITE, 151, 59, 986);
    if (!description.empty()) row_label(row, offline_font_, description, WHITE, 151, 103, 986, 2);
    y += row_height + ROW_GAP;
  }
  ESP_LOGD(TAG, "Agenda rendered: events=%u snapshot=%d", static_cast<unsigned>(events.size()), single_event_sources);
}
}  // namespace esphome::habbit_runtime
