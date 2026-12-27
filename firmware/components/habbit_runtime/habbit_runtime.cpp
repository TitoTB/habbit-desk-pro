#include "habbit_runtime.h"
#include "badge_icons.h"
#include "mdi_icons.h"
#include "layout_storage.h"
#include "page_ui.h"
#include "esphome/components/habbit_voice/voice_config.h"
#include "esphome/core/log.h"
#include <algorithm>
#include <cstdio>
#include <set>
#include <cmath>
#include <cstring>
#include "esp_heap_caps.h"
#include "esphome/components/wifi/wifi_component.h"
#ifdef HABBIT_DYNAMIC_SETUP_QR
#include "bootloader_random.h"
#include "esp_random.h"
#include "esphome/components/provisioning/provisioning.h"
#endif

namespace esphome::habbit_runtime {
static const char *const TAG = "habbit_runtime";
static constexpr uint32_t LEGACY_PREF_KEY = 0x48425031;
static constexpr uint32_t PREF_KEY = 0x48425032;
static constexpr uint32_t LINKED_PREF_KEY = 0x48424C31;
static constexpr const char *CALENDAR_FIELDS[] = {"", "message", "start_time", "end_time", "all_day"};
static constexpr const char *MEDIA_FIELDS[] = {"", "media_title", "media_artist", "entity_picture",
                                               "supported_features", "media_duration", "media_position", "media_position_updated_at",
                                               "friendly_name", "media_album_name", "volume_level"};
static constexpr size_t SUBSCRIPTION_HEADROOM = 40;

static bool valid_room_reading(const std::string &value) {
  return value.find_first_not_of(" \t\r\n")!=std::string::npos && value!="unknown" && value!="unavailable" && value!="None" && value!="null";
}

static bool read_badge_condition(JsonVariantConst config, BadgeCondition &condition, std::string &error) {
  condition.op = config["op"] | "";
  const bool equality = condition.op == "eq" || condition.op == "ne";
  if (!equality && condition.op != "lt" && condition.op != "lte" && condition.op != "gt" && condition.op != "gte") {
    error = "Operador condicional no soportado";
    return false;
  }
  const auto value = config["value"];
  if (value.is<float>()) {
    condition.numeric = true;
    condition.number = value.as<float>();
    if (std::isfinite(condition.number)) return true;
    error = "Valor condicional no finito";
  } else if (value.is<const char *>()) {
    condition.value = value.as<std::string>();
    if (!equality) error = "Comparacion numerica requiere numero";
    else if (condition.value.size() > 120) error = "Texto condicional demasiado largo";
    else return true;
  } else {
    error = "value debe ser texto o numero";
  }
  return false;
}

uint32_t HabbitRuntime::checksum_(const std::string &payload) {
  uint32_t hash = 2166136261u;
  for (unsigned char c : payload) hash = (hash ^ c) * 16777619u;
  return hash;
}
std::string HabbitRuntime::revision() const {
  char buffer[12];
  snprintf(buffer, sizeof(buffer), "%08lx", static_cast<unsigned long>(revision_));
  return buffer;
}

void HabbitRuntime::setup() {
  mdi_icons_ = load_mdi_font();
  if (!mdi_icons_) { ESP_LOGE(TAG, "Unable to load MDI catalogue into PSRAM"); mark_failed(); return; }
  ESP_LOGI(TAG, "MDI catalogue loaded into PSRAM");
  prepare_hot_images_();
  linked_preference_ = global_preferences->make_preference<uint32_t>(LINKED_PREF_KEY);
  uint32_t linked_marker = 0;
  ever_linked_ = linked_preference_.load(&linked_marker) && linked_marker == 1;
  if (demo_enabled_) {
    lv_display_add_event_cb(lv_display_get_default(), [](lv_event_t *event) {
      auto *self = static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
      if (self->demo_visible_) self->demo_renders_++;
    }, LV_EVENT_RENDER_READY, this);
  }
  watches_.reserve(SUBSCRIPTION_HEADROOM);
  preference_ = global_preferences->make_preference<StoredLayout>(PREF_KEY);
  local_idle_preference_ = global_preferences->make_preference<LocalIdleSettings>(0x48424931);
  local_idle_loaded_ = local_idle_preference_.load(&local_idle_settings_) && local_idle_settings_.version == 1;
  for (size_t i = 0; i < 2; ++i)
    local_idle_loaded_ = local_idle_loaded_ && local_idle_settings_.baseline[i] <= 86400 &&
        local_idle_settings_.seconds[i] <= 86400 && local_idle_settings_.delay[i] >= 1 && local_idle_settings_.delay[i] <= 86400;
  if (!local_idle_loaded_) local_idle_settings_ = LocalIdleSettings{};
  restore_theme_();
  PersistedLayout compact;
  if (load_layout_record(compact)) {
    std::string payload(compact.data(), compact.size());
    if (install_(payload, false)) { persisted_ = true; return; }
    ESP_LOGW(TAG, "Compact layout invalid; trying the previous format");
  }
  // Keep the expanded layout buffer off the embedded main task stack.
  auto saved = std::make_unique<StoredLayout>();
  if (preference_.load(saved.get()) && saved->version == 2 && saved->length > 0 &&
      saved->length < saved->json.size()) {
    std::string payload(saved->json.data(), saved->length);
    if (checksum_(payload) == saved->checksum && install_(payload, false)) { persisted_ = true; return; }
    ESP_LOGW(TAG, "Stored layout invalid; using unbound defaults");
  }
  // Read the previous 4 KB record without changing its key or erasing it.
  auto legacy_preference = global_preferences->make_preference<LegacyStoredLayout>(LEGACY_PREF_KEY);
  auto legacy = std::make_unique<LegacyStoredLayout>();
  if (legacy_preference.load(legacy.get()) && legacy->version == 1 && legacy->length > 0 && legacy->length < legacy->json.size()) {
    std::string payload(legacy->json.data(), legacy->length);
    if (checksum_(payload) == legacy->checksum && install_(payload, false)) { persisted_ = true; return; }
  }
  install_(R"({"version":1,"clock_area":{"enabled":true,"time_format":"24h","badge":[{"entity":"sensor.habbit_test_temperature","icon":"mdi:thermometer"},{"entity":"sensor.habbit_test_humidity","icon":"mdi:water-percent"}]},"blocks":[]})", false);
}

bool HabbitRuntime::parse_(const std::string &payload, std::vector<Block> &blocks, HeaderConfig &header,
                           ClockAreaConfig &clock_area, FavoritesConfig &favorites,
                           CalendarConfig &calendar_config, MediaConfig &media, GoalConfig &goal, WidgetLayoutConfig &widgets, ScreenSettingsConfig &settings, std::string &error) {
  if (payload.empty() || payload.size() > 60000) {
    error = "JSON vacio o mayor de 60000 bytes";
    return false;
  }
  bool valid = false;
  bool parsed = json::parse_json(payload, [&](JsonObject doc) -> bool {
    if (!doc["version"].is<int>() || doc["version"].as<int>() != 1 || !doc["blocks"].is<JsonArray>()) {
      error = "Se requiere version 1 y blocks[]"; return true;
    }
    if(!doc["settings"].isNull()){
      if(!doc["settings"].is<JsonObject>()){error="settings debe ser un objeto";return true;}
      const auto prefs=doc["settings"].as<JsonObject>();
      for(JsonPair value:prefs){
        const std::string key=value.key().c_str();const int maximum=key=="brightness" || key=="volume"?100:86400;
        if(key=="voice"){
          if(!value.value().is<JsonObject>() || !habbit_voice::validate_settings(value.value().as<JsonObjectConst>(),error))return true;
          serializeJson(value.value(),settings.voice_payload);continue;
        }
        if(key=="screensaver_show_event" || key=="screensaver_show_media"){
          if(!value.value().is<bool>()){error="Ajuste de salvapantallas incompatible";return true;}
          continue;
        }
        const int minimum=key=="brightness"?15:0;
        if((key!="brightness" && key!="volume" && key!="screen_off_seconds" && key!="screensaver_seconds") || !value.value().is<int>() || value.value().as<int>()<minimum || value.value().as<int>()>maximum){error="Ajuste de pantalla incompatible";return true;}
      }
      settings.brightness=prefs["brightness"] | -1;settings.volume=prefs["volume"] | -1;
      settings.screen_off_seconds=prefs["screen_off_seconds"] | 0U;settings.screensaver_seconds=prefs["screensaver_seconds"] | 0U;
      settings.screensaver_show_event=prefs["screensaver_show_event"] | false;
      settings.screensaver_show_media=prefs["screensaver_show_media"] | false;
    }
    if (!doc["header"].isNull()) {
      if (!doc["header"].is<JsonObject>()) { error = "header debe ser un objeto"; return true; }
      JsonObject h = doc["header"].as<JsonObject>();
      for (const char *key : {"weather_entity", "language", "date_format", "temperature_unit"})
        if (!h[key].isNull() && !h[key].is<const char *>()) { error = "Opciones de cabecera deben ser textos"; return true; }
      header.weather_entity = h["weather_entity"] | "";
      header.language = h["language"] | "es";
      header.date_format = h["date_format"] | "long";
      header.temperature_unit = h["temperature_unit"] | "celsius";
      if (header.temperature_unit != "celsius" && header.temperature_unit != "fahrenheit") { error = "Unidad no soportada (celsius/fahrenheit)"; return true; }
      if ((!header.weather_entity.empty() && (header.weather_entity.rfind("weather.", 0) != 0 || header.weather_entity.size() <= 8)) ||
          header.weather_entity.size() > 120) {
        error = "Entidad de clima incompatible"; return true;
      }
      if (header.language != "es" && header.language != "en") { error = "Idioma no soportado (es/en)"; return true; }
      if (header.date_format != "long" && header.date_format != "short" && header.date_format != "iso") { error = "Formato de fecha no soportado (long/short/iso)"; return true; }
      if (!h["show_battery_percentage"].isNull() && !h["show_battery_percentage"].is<bool>()) { error = "show_battery_percentage debe ser booleano"; return true; }
      header.show_power_indicator = h["show_battery_percentage"] | true;
    }
    if (!doc["clock_area"].isNull()) {
      if (!doc["clock_area"].is<JsonObject>()) { error = "clock_area debe ser un objeto"; return true; }
      JsonObject c = doc["clock_area"].as<JsonObject>();
      if (!c["floating"].isNull() && !c["floating"].is<bool>()) { error = "floating debe ser booleano"; return true; }
      if (!c["animation_effect"].isNull()) {
        if (!c["animation_effect"].is<const char *>()) { error = "animation_effect debe ser texto"; return true; }
        std::string effect = c["animation_effect"].as<std::string>();
        if (effect != "floating" && effect != "static") { error = "Efecto no soportado (floating/static)"; return true; }
        if (!c["floating"].isNull() && (effect == "floating") != c["floating"].as<bool>()) { error = "Opciones de animacion contradictorias"; return true; }
      }
      if (!c["mascot"].isNull()) {
        if (!c["mascot"].is<const char *>()) { error = "mascot debe ser texto"; return true; }
        clock_area.mascot = c["mascot"].as<std::string>();
        if (clock_area.mascot == "turtle") clock_area.mascot = "habbit_avocado";
        if (find_mascot_asset(clock_area.mascot) == nullptr) {
          error = "Mascota no disponible";
          return true;
        }
      }

      if (!c["time_format"].isNull() && !c["time_format"].is<const char *>()) { error = "time_format debe ser texto"; return true; }
      if (!c["font"].isNull() && !c["font"].is<const char *>()) { error = "font debe ser texto"; return true; }
      clock_area.font = c["font"] | "outfit";
      if (std::none_of(clock_fonts_.begin(), clock_fonts_.end(), [&](const auto &entry) { return entry.first == clock_area.font; })) {
        error = "Fuente del reloj no disponible"; return true;
      }
      clock_area.time_format = c["time_format"] | "24h";
      if (clock_area.time_format != "24h" && clock_area.time_format != "12h") { error = "Formato de hora no soportado (12h/24h)"; return true; }
      if (!c["image_interval_seconds"].isNull() && !c["image_interval_seconds"].is<int>()) { error = "Intervalo de imagen debe ser entero"; return true; }
      int seconds = c["image_interval_seconds"] | 10;
      if (seconds < 2 || seconds > 3600) { error = "Intervalo de imagen entre 2 y 3600 segundos"; return true; }
      if (!c["badge_interval_seconds"].isNull() && !c["badge_interval_seconds"].is<int>()) { error = "Intervalo de badges debe ser entero"; return true; }
      int badge_seconds = c["badge_interval_seconds"] | 10;
      if (badge_seconds < 2 || badge_seconds > 3600) { error = "Intervalo de badges entre 2 y 3600 segundos"; return true; }
      clock_area.badge_interval_seconds = badge_seconds;
      if (!c["badge_font"].isNull() && !c["badge_font"].is<const char *>()) { error = "badge_font debe ser texto"; return true; }
      clock_area.badge_font = c["badge_font"] | "space_grotesk";
      if (std::none_of(badge_fonts_.begin(), badge_fonts_.end(), [&](const auto &entry) { return entry.first == clock_area.badge_font; })) {
        error = "Fuente de badges no disponible"; return true;
      }
      if (!c["badge"].isNull()) {
        if (!c["badge"].is<JsonArray>() || c["badge"].as<JsonArray>().size() > 8) { error = "badge debe tener entre 0 y 8 lecturas"; return true; }
        JsonArray readings = c["badge"].as<JsonArray>();
        for (JsonVariant reading : readings) {
          if (!reading.is<JsonObject>() || !reading["entity"].is<const char *>() || !reading["icon"].is<const char *>()) { error = "Cada lectura requiere entity e icon"; return true; }
          BadgeItem item;
          item.entity = reading["entity"].as<std::string>();
          item.icon = reading["icon"].as<std::string>();
          if (item.entity.rfind("sensor.", 0) != 0 || item.entity.size() <= 7 || item.entity.size() > 120) { error = "El badge requiere entidades sensor"; return true; }
          if (!reading["history_entity"].isNull()) {
            if (!reading["history_entity"].is<const char *>()) { error = "history_entity debe ser texto"; return true; }
            item.history_entity = reading["history_entity"].as<std::string>();
            if (item.history_entity.rfind("sensor.", 0) != 0 ||
                item.history_entity.size() <= 7 || item.history_entity.size() > 120) {
              error = "history_entity requiere una entidad sensor"; return true;
            }
          } else {
            item.history_entity = item.entity;
          }
          if (!find_mdi_icon(item.icon)) { error = "Icono MDI del badge no disponible"; return true; }
          if (!reading["decimals"].isNull() && !reading["decimals"].is<int>()) { error = "decimals debe ser entero"; return true; }
          item.decimals = reading["decimals"] | 0;
          if (item.decimals < 0 || item.decimals > 4) { error = "decimals entre 0 y 4"; return true; }
          if (!reading["critical"].isNull()) {
            if (!reading["critical"].is<JsonObject>()) { error = "critical requiere un objeto con op y value"; return true; }
            JsonObject critical = reading["critical"].as<JsonObject>();
            if (!critical["any"].isUnbound()) {
              if (!critical["any"].is<JsonArray>() || critical.size() != 1 ||
                  critical["any"].size() < 1 || critical["any"].size() > 8) {
                error = "Entre una y ocho condiciones criticas"; return true;
              }
              JsonArray conditions = critical["any"].as<JsonArray>();
              for (JsonVariant condition : conditions) {
                if (!condition.is<JsonObject>()) { error = "Condicion critica invalida"; return true; }
                BadgeCondition next;
                if (!read_badge_condition(condition, next, error)) return true;
                item.critical.push_back(std::move(next));
              }
            } else {
              BadgeCondition next;
              if (!read_badge_condition(critical, next, error)) return true;
              item.critical.push_back(std::move(next));
            }
          }
          if (!reading["display"].isNull()) {
            JsonVariant display = reading["display"];
            if (!display.is<JsonObject>() || !display["default"].is<const char *>() ||
                !display["rules"].is<JsonArray>() || display["rules"].as<JsonArray>().size() > 8) {
              error = "display requiere default y rules (hasta 8 reglas)"; return true;
            }
            item.conditional = true;
            item.default_text = display["default"].as<std::string>();
            if (item.default_text.size() > 80) { error = "Texto condicional demasiado largo"; return true; }
            JsonArray rules = display["rules"].as<JsonArray>();
            for (JsonVariant rule : rules) {
              if (!rule.is<JsonObject>() || !rule["op"].is<const char *>() || !rule["text"].is<const char *>()) {
                error = "Regla requiere op, value y text"; return true;
              }
              BadgeRule next;
              if (!read_badge_condition(rule, next.condition, error)) return true;
              next.text = rule["text"].as<std::string>();
              if (next.text.size() > 80) { error = "Texto condicional demasiado largo"; return true; }
              if (!rule["color"].isNull()) {
                if (!rule["color"].is<const char *>()) { error = "Color condicional debe ser #RRGGBB"; return true; }
                std::string color = rule["color"].as<std::string>();
                if (color.size() != 7 || color[0] != '#' || color.find_first_not_of("0123456789abcdefABCDEF", 1) != std::string::npos) {
                  error = "Color condicional debe ser #RRGGBB"; return true;
                }
                next.color = std::stoul(color.substr(1), nullptr, 16);
              }
              item.rules.push_back(std::move(next));
            }
          }
          clock_area.badge.push_back(std::move(item));
        }
      }

    }
    if (!doc["favorites"].isNull()) {
      if (!doc["favorites"].is<JsonObject>()) { error = "favorites debe ser un objeto"; return true; }
      JsonObject f = doc["favorites"].as<JsonObject>();
      if (!f["enabled"].isNull() && !f["enabled"].is<bool>()) { error = "favorites.enabled debe ser booleano"; return true; }
      favorites.enabled = f["enabled"] | true;
      for (const char *key : {"items", "devices"}) {
        if (f[key].isNull()) continue;
        const bool menu = std::strcmp(key, "devices") == 0;
        if (!f[key].is<JsonArray>() || (!menu && f[key].size() > 4)) { error = "Demasiados dispositivos o favoritos"; return true; }
        if (menu) favorites.custom_devices = true; else favorites.custom = true;
        JsonArray entries = f[key].as<JsonArray>();
        for (JsonVariant entry : entries) {
          if (!entry.is<JsonObject>() || !entry["entity"].is<const char *>() ||
              !entry["icon"].is<const char *>() || !entry["action"].is<const char *>()) {
            error = "Acceso requiere entity, icon y action"; return true;
          }
          FavoritesConfig::Item item{entry["entity"].as<std::string>(), entry["icon"].as<std::string>(), entry["action"].as<std::string>()};
          auto dot = item.entity.find('.');
          auto action_dot = item.action.find('.');
          const bool standard_action = item.action == "toggle" || item.action == "detail";
          if (standard_action && !device_domain_supported(item.entity.substr(0, dot))) { error = "Dominio de dispositivo no compatible"; return true; }
          const bool original_action =
              (item.action == "habbit.covers" && (item.entity == (f["cover1"] | "") || item.entity == (f["cover2"] | ""))) ||
              (item.action == "habbit.printer" && item.entity == (f["printer"] | "")) ||
              (item.action == "habbit.temperature" && (item.entity == (f["climate"] | "") || item.entity == (f["fan"] | "")));
          if (dot == std::string::npos || item.entity.find('.', dot + 1) != std::string::npos || item.entity.size() <= dot + 1 || item.entity.size() > 120 ||
              item.entity.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_.") != std::string::npos ||
              (!standard_action && (action_dot == std::string::npos || (!original_action && item.action.substr(0, action_dot) != item.entity.substr(0, dot)))) ||
              item.action.find_first_not_of("abcdefghijklmnopqrstuvwxyz_.") != std::string::npos ||
              (!item.icon.empty() && !find_mdi_icon(item.icon) && original_favorite_icon(item.icon) < 0)) { error = "Acceso rapido incompatible"; return true; }
          const auto action = standard_action ? item.action : item.action.substr(action_dot + 1);
          if (!standard_action && !original_action && action != "toggle" && action != "turn_on" && action != "turn_off" && action != "open_cover" &&
              action != "close_cover" && action != "stop_cover" && action != "press" && action != "trigger" &&
              action != "media_play_pause" && action != "media_stop" && action != "media_next_track" && action != "media_previous_track") {
            error = "Accion de acceso no soportada"; return true;
          }
          item.entities.push_back(item.entity);
          if (!entry["entities"].isNull()) {
            if (!entry["entities"].is<JsonArray>() || entry["entities"].size() == 0) { error = "Grupo vacio"; return true; }
            if (entry["entities"].size() > 2) { error = "Maximo 2 entidades por pantalla"; return true; }
            item.entities.clear(); std::set<std::string> seen;
            JsonArray group = entry["entities"].as<JsonArray>();
            for (JsonVariant member : group) {
              if (!member.is<const char *>()) { error = "Entidad de grupo incompatible"; return true; }
              std::string entity = member.as<std::string>();
              const auto member_dot=entity.find('.');
              if (entity.size() > 120 || member_dot==std::string::npos || member_dot==0 || entity.size()<=member_dot+1 || !device_domain_supported(entity.substr(0,member_dot)) || entity.find('.', member_dot+1) != std::string::npos ||
                  entity.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_.") != std::string::npos || !seen.insert(entity).second) {
                error = "Agrupa entidades compatibles y distintas"; return true;
              }
              item.entities.push_back(std::move(entity));
            }
            if (item.entities.front() != item.entity) { error = "Entidad principal de grupo incompatible"; return true; }
            if(!standard_action && std::any_of(item.entities.begin(),item.entities.end(),[&](const std::string &member){return member.substr(0,member.find('.'))!=item.entity.substr(0,dot);})){error="Un grupo mixto requiere Toggle o Detalle";return true;}
          }
          if(!entry["entity_icons"].isNull()){
            if(!entry["entity_icons"].is<JsonObject>()){error="Iconos de entidades incompatibles";return true;}
            const JsonObject entity_icons=entry["entity_icons"].as<JsonObject>();
            for(JsonPair value:entity_icons){
              const std::string entity=value.key().c_str();
              if(!value.value().is<const char *>() || std::find(item.entities.begin(),item.entities.end(),entity)==item.entities.end()){error="Icono de una entidad ajena al grupo";return true;}
              const std::string icon=value.value().as<std::string>();
              if(!icon.empty() && !find_mdi_icon(icon) && original_favorite_icon(icon)<0){error="Icono de entidad desconocido";return true;}
              item.entity_icons[entity]=icon;
            }
          }
          if(!entry["climate_types"].isNull()){
            if(!entry["climate_types"].is<JsonObject>()){error="Tipos de climatizacion incompatibles";return true;}
            const JsonObject types=entry["climate_types"].as<JsonObject>();
            for(JsonPair value:types){
              const std::string entity=value.key().c_str();
              if(!value.value().is<const char *>() || entity.rfind("climate.",0)!=0 || std::find(item.entities.begin(),item.entities.end(),entity)==item.entities.end()){error="Tipo de una entidad climate ajena al grupo";return true;}
              const std::string type=value.value().as<std::string>();
              if(type!="auto" && type!="heating" && type!="cooling"){error="Tipo de climatizacion desconocido";return true;}
              item.climate_types[entity]=type;
            }
          }
          item.favorite = entry["favorite"] | false;
          if (!entry["printer_name"].isNull()) {
            if (!menu || entry["printer"].isNull() || !entry["printer_name"].is<const char *>()) {error="Nombre de impresora incompatible";return true;}
            item.printer_name=entry["printer_name"].as<std::string>();
            if(item.printer_name.size()>80){error="Nombre de impresora incompatible";return true;}
          }
          if (!entry["printer_model"].isNull()) {
            if (!menu || entry["printer"].isNull() || !entry["printer_model"].is<const char *>()) {error="Modelo de impresora incompatible";return true;}
            item.printer_model=entry["printer_model"].as<std::string>();
            if(item.printer_model!="bambu_lab_p2s" && item.printer_model!="creality_sparkx_i8"){error="Modelo de impresora incompatible";return true;}
          }
          if (menu && !entry["printer"].isNull()) {
            if (!entry["printer"].is<JsonObject>() || item.entities.size()!=1) { error="Impresora individual incompatible";return true; }
            item.printer_enabled=true;
            JsonObject printer_config=entry["printer"].as<JsonObject>();
            const std::map<std::string,std::set<std::string>> fields{
                {"state_entity",{"sensor","binary_sensor","select","input_select"}},{"progress_entity",{"sensor","number","input_number"}},
                {"file_entity",{"sensor"}},{"finish_entity",{"sensor"}},{"bed_temperature_entity",{"sensor"}},{"nozzle_temperature_entity",{"sensor"}},
                {"connection_entity",{"binary_sensor","sensor","switch"}},{"power_entity",{"switch","input_boolean"}},
                {"pause_entity",{"button","input_button","script"}},{"resume_entity",{"button","input_button","script"}},{"stop_entity",{"button","input_button","script"}}};
            for(JsonPair binding:printer_config) {
              const std::string key=binding.key().c_str();
              if (!binding.value().is<const char *>() || !fields.count(key)) {error="Dato de impresora incompatible";return true;}
              const std::string entity=binding.value().as<std::string>();const auto separator=entity.find('.');
              if (!entity.empty() && (entity.size()>120 || separator==std::string::npos || separator+1==entity.size() ||
                  !fields.at(key).count(entity.substr(0,separator)) || entity.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_",separator+1)!=std::string::npos)) {
                error="Entidad de impresora incompatible";return true;
              }
              item.printer[key]=entity;
            }
          }
          if (menu && !entry["vacuum"].isNull()) {
            if (!entry["vacuum"].is<JsonObject>() || item.printer_enabled ||
                std::none_of(item.entities.begin(), item.entities.end(), [](const auto &entity){return entity.rfind("vacuum.",0)==0;})) {
              error="Sensores de aspirador incompatibles";return true;
            }
            const std::map<std::string,std::set<std::string>> fields{
              {"progress_entity",{"sensor","number","input_number"}},{"room_entity",{"sensor","select","input_select"}},
              {"elapsed_entity",{"sensor"}},{"last_clean_entity",{"sensor"}},
              {"battery_entity",{"sensor"}},
              {"water_entity",{"binary_sensor"}},{"error_entity",{"sensor","binary_sensor"}}};
            JsonObject vacuum_config=entry["vacuum"].as<JsonObject>();
            for(JsonPair binding:vacuum_config) {
              const std::string key=binding.key().c_str();
              if (!binding.value().is<const char *>() || !fields.count(key)) {error="Dato de aspirador incompatible";return true;}
              const std::string entity=binding.value().as<std::string>();const auto separator=entity.find('.');
              if (!entity.empty() && (entity.size()>120 || separator==std::string::npos || separator+1==entity.size() ||
                  !fields.at(key).count(entity.substr(0,separator)) || entity.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_",separator+1)!=std::string::npos)) {
                error="Entidad de aspirador incompatible";return true;
              }
              item.vacuum[key]=entity;
            }
          }
          if (menu) {
            if ((!entry["name"].isNull() && !entry["name"].is<const char *>()) ||
                (!entry["favorite"].isNull() && !entry["favorite"].is<bool>())) { error = "Datos de dispositivo incompatibles"; return true; }
            item.name = entry["name"] | "";
            if (item.name.size() > 80) { error = "Nombre de dispositivo demasiado largo"; return true; }
            favorites.devices.push_back(std::move(item));
          } else favorites.items.push_back(std::move(item));
        }
      }
      std::set<std::string> menu_entities;
      size_t favorites_count = 0;
      for (const auto &item : favorites.devices) {
        if (item.favorite) ++favorites_count;
        for (const auto &entity : item.entities) if (!menu_entities.insert(entity).second) { error = "Entidad duplicada entre dispositivos"; return true; }
      }
      if (favorites_count > 4) { error = "Maximo 4 favoritos"; return true; }
      struct Binding { const char *key; const char *domain; std::string *value; };
      Binding bindings[] = {
        {"light", "light.", &favorites.light}, {"cover1", "cover.", &favorites.cover1},
        {"cover2", "cover.", &favorites.cover2}, {"printer", "switch.", &favorites.printer},
        {"climate", "climate.", &favorites.climate}, {"fan", "fan.", &favorites.fan},
        {"temperature", "sensor.", &favorites.temperature}};
      for (const auto &binding : bindings) {
        if (!f[binding.key].isNull() && !f[binding.key].is<const char *>()) { error = "Entidades de favoritos deben ser textos"; return true; }
        *binding.value = f[binding.key] | "";
        const size_t prefix = strlen(binding.domain);
        if (!binding.value->empty() && (binding.value->size() > 120 || binding.value->size() <= prefix || binding.value->rfind(binding.domain, 0) != 0)) {
          error = "Entidad incompatible en favoritos"; return true;
        }
      }
      if (!f["fan_threshold"].isNull()) {
        if (!f["fan_threshold"].is<float>()) { error = "fan_threshold debe ser numerico"; return true; }
        favorites.fan_threshold = f["fan_threshold"].as<float>();
        if (!std::isfinite(favorites.fan_threshold) || favorites.fan_threshold < -20 || favorites.fan_threshold > 60) {
          error = "fan_threshold fuera de rango"; return true;
        }
      }
      if (favorites.enabled && (!favorite_ha_logo_ || std::any_of(favorite_icon_images_.begin(), favorite_icon_images_.end(), [](image::Image *icon) { return icon == nullptr; }))) { error = "Recursos de favoritos no disponibles"; return true; }
    }
    if (!doc["widgets"].isNull()) {
      if (!doc["widgets"].is<JsonObject>()) { error = "widgets debe ser un objeto"; return true; }
      JsonVariant order = doc["widgets"]["order"];
      if (!order.isNull()) {
        if (!order.is<JsonArray>() || order.size() > 6) { error = "Orden de widgets incompatible"; return true; }
        std::array<bool, 6> seen{}; size_t at = 0;
        JsonArray entries = order.as<JsonArray>();
        for (JsonVariant entry : entries) {
          const std::string key = entry | "";
          const int id = key == "calendar" ? 0 : key == "multimedia" ? 1 : key == "goal" ? 2 : key == "vacuum" ? 3 : key == "printer" ? 4 : key == "reserve" ? 5 : -1;
          if (id < 0 || seen[id]) { error = "Orden de widgets incompatible"; return true; }
          seen[id] = true; widgets.order[at++] = id;
        }
        for (const int id : {3, 4, 0, 1, 2, 5}) if (!seen[id]) widgets.order[at++] = id;
      }
      JsonVariant active = doc["widgets"]["active"];
      if (!active.isNull()) {
        if (!active.is<JsonArray>() || active.size() > 6) { error = "Widgets activos incompatibles"; return true; }
        widgets.enabled.fill(false);
        for (JsonVariant entry : active.as<JsonArray>()) {
          const std::string key = entry | "";
          const int id = key == "calendar" ? 0 : key == "multimedia" ? 1 : key == "goal" ? 2 : key == "vacuum" ? 3 : key == "printer" ? 4 : key == "reserve" ? 5 : -1;
          if (id < 0 || widgets.enabled[id]) { error = "Widgets activos incompatibles"; return true; }
          widgets.enabled[id] = true;
        }
      }
      for (auto binding : {std::pair{"vacuum", &widgets.vacuum}, std::pair{"printer", &widgets.printer}}) {
        JsonVariant progress = doc["widgets"][binding.first];
        if (progress.isNull()) continue;
        const bool linked=progress.is<JsonObject>() && progress["device_entity"].is<const char *>() && progress["entity"].isNull();
        if (!progress.is<JsonObject>() || (!linked && (!progress["entity"].is<const char *>() || !progress["progress_entity"].is<const char *>()))) {
          error = "El progreso requiere estado y porcentaje"; return true;
        }
        auto &config = *binding.second;
        for (auto field : {std::pair{"entity", &config.entity}, std::pair{"progress_entity", &config.progress_entity},
              std::pair{"room_entity", &config.room_entity}, std::pair{"elapsed_entity", &config.elapsed_entity},
              std::pair{"file_entity", &config.file_entity}, std::pair{"finish_entity", &config.finish_entity}, std::pair{"title", &config.title}}) {
          if (!progress[field.first].isNull() && !progress[field.first].is<const char *>()) { error = "Texto de progreso incompatible"; return true; }
          *field.second = progress[field.first] | "";
          if (field.second->size() > 120) { error = "Texto de progreso demasiado largo"; return true; }
          if (field.second != &config.title && !field.second->empty()) {
            const auto dot = field.second->find('.');
            if (dot == std::string::npos || dot + 1 == field.second->size() ||
                field.second->find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_", dot + 1) != std::string::npos) {
              error = "Entidad de progreso incompatible"; return true;
            }
            const auto domain = field.second->substr(0, dot);
            const bool ok = field.second == &config.entity ?
                (std::string(binding.first) == "vacuum" ? domain == "vacuum" : domain == "sensor" || domain == "binary_sensor" || domain == "select" || domain == "input_select") :
                field.second == &config.progress_entity ? domain == "sensor" || domain == "number" || domain == "input_number" : field.second == &config.room_entity ? domain == "sensor" || domain == "select" || domain == "input_select" : domain == "sensor";
            if (!ok) { error = "Dominio de progreso incompatible"; return true; }
          }
        }
        if ((!linked && (config.entity.empty() || config.progress_entity.empty())) ||
            (!progress["hide_when_idle"].isNull() && !progress["hide_when_idle"].is<bool>())) { error = "Configuracion de progreso incompleta"; return true; }
        config.device_entity = progress["device_entity"] | "";
        if (!config.device_entity.empty() && (config.device_entity.find('.') == std::string::npos || !device_domain_supported(config.device_entity.substr(0, config.device_entity.find('.'))) || config.device_entity.size() > 120 ||
            config.device_entity.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_.") != std::string::npos)) { error = "Dispositivo asociado incompatible"; return true; }
        config.hide_when_idle = progress["hide_when_idle"] | true;
      }
      JsonVariant calendar = doc["widgets"]["calendar"];
      if (!calendar.isNull()) {
        if (!calendar["hide_without_events"].isNull() && !calendar["hide_without_events"].is<bool>()) { error = "Visibilidad del calendario incompatible"; return true; }
        calendar_config.hide_without_events = calendar["hide_without_events"] | false;
        if (!calendar.is<JsonObject>() || !calendar["sources"].is<JsonArray>()) {
          error = "El calendario requiere una lista sources"; return true;
        }
        auto read_sources = [](JsonArray sources, std::vector<std::string> &output, bool allow_sensors) {
          if (sources.isNull()) return false;
          for (JsonVariant source : sources) {
            std::string entity = source | "";
            const size_t prefix = entity.rfind("calendar.", 0) == 0 ? 9 :
                                  allow_sensors && entity.rfind("sensor.", 0) == 0 ? 7 : 0;
            if (prefix == 0 || entity.size() <= prefix || entity.size() > 120 ||
                entity.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_", prefix) != std::string::npos ||
                std::find(output.begin(), output.end(), entity) != output.end()) return false;
            output.push_back(std::move(entity));
          }
          return true;
        };
        if (!read_sources(calendar["sources"].as<JsonArray>(), calendar_config.sources, true) ||
            (!calendar["agenda_sources"].isNull() &&
             !read_sources(calendar["agenda_sources"].as<JsonArray>(), calendar_config.agenda_sources, false))) {
          error = "El calendario requiere fuentes compatibles y sin duplicados"; return true;
        }
        constexpr uint32_t palette[] = {0x7CE3DE, 0xFFD166, 0xF4A9C6, 0xC6B6FF,
                                        0xA9E58E, 0xFFAA83, 0x98C4FF, 0xF6C5EE};
        auto &colors = calendar_config.agenda_colors;
        const auto find_color = [&colors](const std::string &entity) {
          return std::find_if(colors.begin(), colors.end(), [&entity](const auto &item) { return item.first == entity; });
        };
        for (const auto *sources : {&calendar_config.agenda_sources, &calendar_config.sources}) {
          for (const auto &entity : *sources) {
            if (find_color(entity) == colors.end()) colors.emplace_back(entity, palette[colors.size() % (sizeof(palette) / sizeof(palette[0]))]);
          }
        }
        if (!calendar["agenda_colors"].isNull()) {
          const auto overrides = calendar["agenda_colors"].as<JsonObjectConst>();
          if (overrides.isNull()) { error = "agenda_colors debe ser un objeto"; return true; }
          for (JsonPairConst entry : overrides) {
            auto binding = find_color(entry.key().c_str());
            const std::string color = entry.value() | "";
            if (binding == colors.end() || color.size() != 7 || color.front() != '#' ||
                color.find_first_not_of("0123456789abcdefABCDEF", 1) != std::string::npos) {
              error = "agenda_colors requiere fuentes configuradas y colores #RRGGBB"; return true;
            }
            binding->second = std::stoul(color.substr(1), nullptr, 16);
          }
        }
      }
      JsonVariant multimedia = doc["widgets"]["multimedia"];
      if (!multimedia.isNull()) {
        if (!multimedia["hide_when_idle"].isNull() && !multimedia["hide_when_idle"].is<bool>()) { error = "Visibilidad multimedia incompatible"; return true; }
        media.hide_when_idle = multimedia["hide_when_idle"] | false;
        if (!multimedia.is<JsonObject>() || !multimedia["entity"].is<const char *>() ||
            (!multimedia["home_assistant_url"].isNull() && !multimedia["home_assistant_url"].is<const char *>())) {
          error = "Multimedia requiere una entidad media_player"; return true;
        }
        media.entity = multimedia["entity"] | "";
        if (media.entity.rfind("media_player.", 0) != 0 || media.entity.size() <= 13 || media.entity.size() > 120 ||
            media.entity.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_", 13) != std::string::npos) {
          error = "Entidad multimedia incompatible"; return true;
        }
        media.home_assistant_url = multimedia["home_assistant_url"] | "";
        if (!media.home_assistant_url.empty()) {
          const auto &url = media.home_assistant_url;
          const size_t prefix = url.starts_with("https://") ? 8 : url.starts_with("http://") ? 7 : 0;
          if (prefix == 0 || url.size() <= prefix || url.size() > 220 ||
              url.find_first_of(" \t\r\n?#@\\") != std::string::npos || url[prefix] == '/') {
            error = "URL de Home Assistant incompatible"; return true;
          }
          while (media.home_assistant_url.back() == '/') media.home_assistant_url.pop_back();
        }
      }
      JsonVariant reserve = doc["widgets"]["reserve"];
      if(!reserve.isNull()){
        if(!reserve.is<JsonObject>() || !reserve["entity"].is<const char *>()){error="El widget Nivel requiere una entidad numerica";return true;}
        const std::set<std::string> allowed{"entity","capacity","title","unit","icon","decimals","segments","show_quantity"};
        for(JsonPair field:reserve.as<JsonObject>())if(!allowed.count(field.key().c_str())){error="Opcion del widget Nivel desconocida";return true;}
        auto &config=widgets.reserve;config.entity=reserve["entity"]|"";
        const auto dot=config.entity.find('.');const auto domain=config.entity.substr(0,dot);
        if(dot==std::string::npos || dot+1==config.entity.size() || config.entity.size()>120 || (domain!="sensor" && domain!="number" && domain!="input_number" && domain!="counter") || config.entity.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_",dot+1)!=std::string::npos){error="Entidad del widget Nivel incompatible";return true;}
        if(!reserve["capacity"].isNull() && !reserve["capacity"].is<double>()){error="La capacidad total debe ser numerica";return true;}
        config.capacity=reserve["capacity"]|100.0;
        if(!std::isfinite(config.capacity) || config.capacity<=0 || config.capacity>1e30){error="Capacidad total positiva y finita requerida";return true;}
        for(const char *key:{"title","unit","icon"})if(!reserve[key].isNull() && !reserve[key].is<const char *>()){error="Texto del widget Nivel incompatible";return true;}
        config.title=reserve["title"]|"";config.unit=reserve["unit"]|"";config.icon=reserve["icon"]|"mdi:cpu-64-bit";
        if(config.title.size()>120 || config.unit.size()>28 || !find_mdi_icon(config.icon)){error="Titulo, unidad o icono del widget Nivel incompatible";return true;}
        if((!reserve["decimals"].isNull() && !reserve["decimals"].is<int>()) || (!reserve["segments"].isNull() && !reserve["segments"].is<int>()) || (!reserve["show_quantity"].isNull() && !reserve["show_quantity"].is<bool>())){error="Opciones de slots incompatibles";return true;}
        config.decimals=reserve["decimals"]|0;config.segments=reserve["segments"]|24;config.show_quantity=reserve["show_quantity"]|true;
        if(config.decimals<0 || config.decimals>4 || config.segments<10 || config.segments>32){error="Slots entre 10 y 32 y decimales entre 0 y 4";return true;}
      }
      JsonVariant objective = doc["widgets"]["goal"];
      if (!objective.isNull()) {
        if (!objective.is<JsonObject>() || !objective["entity"].is<const char *>() ||
            !objective["target"].is<double>()) {
          error = "El objetivo requiere entity y un target numerico"; return true;
        }
        for (const char *key : {"title", "unit", "icon", "color"}) {
          if (!objective[key].isNull() && !objective[key].is<const char *>()) {
            error = "title, unit, icon y color del objetivo deben ser textos"; return true;
          }
        }
        goal.entity = objective["entity"] | "";
        const size_t dot = goal.entity.find('.');
        const std::string domain = goal.entity.substr(0, dot);
        if (dot == std::string::npos || dot + 1 == goal.entity.size() || goal.entity.size() > 120 ||
            (domain != "sensor" && domain != "input_number" && domain != "number" && domain != "counter") ||
            goal.entity.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_", dot + 1) != std::string::npos) {
          error = "Entidad numerica del objetivo incompatible"; return true;
        }
        goal.target = objective["target"].as<double>();
        if (!std::isfinite(goal.target) || goal.target <= 0) { error = "El target del objetivo debe ser positivo"; return true; }
        goal.title = objective["title"] | "";
        goal.unit = objective["unit"] | "";
        goal.icon = objective["icon"] | "mdi:chart-line";
        if (goal.title.size() > 120 || goal.unit.size() > 28 || !find_badge_icon(goal.icon)) {
          error = "Titulo, unidad o icono del objetivo incompatible"; return true;
        }
        if (!objective["decimals"].isNull() && !objective["decimals"].is<int>()) {
          error = "decimals del objetivo debe ser entero"; return true;
        }
        goal.decimals = objective["decimals"] | 0;
        if (goal.decimals < 0 || goal.decimals > 4) { error = "decimals del objetivo entre 0 y 4"; return true; }
        const std::string color = objective["color"] | "#BD535D";
        if (color.size() != 7 || color.front() != '#' ||
            color.find_first_not_of("0123456789abcdefABCDEF", 1) != std::string::npos) {
          error = "Color del objetivo debe tener formato #RRGGBB"; return true;
        }
        goal.color = std::stoul(color.substr(1), nullptr, 16);
      }
    }
    resolve_device_widgets_(favorites,widgets);
    JsonArray items = doc["blocks"].as<JsonArray>();
    if (items.size() > 8) { error = "Entre 0 y 8 bloques"; return true; }
    std::set<std::string> ids;
    for (JsonVariant item : items) {
      if (!item.is<JsonObject>()) { error = "Bloque no valido"; return true; }
      for (const char *key : {"id", "type", "title"}) {
        if (!item[key].is<const char *>()) { error = "Falta id, type o title"; return true; }
      }
      for (const char *key : {"entity", "unit", "color"}) {
        if (!item[key].isNull() && !item[key].is<const char *>()) {
          error = "entity, unit y color deben ser textos"; return true;
        }
      }
      Block b;
      b.id = item["id"].as<std::string>();
      b.type = item["type"].as<std::string>();
      b.title = item["title"].as<std::string>();
      b.entity = item["entity"] | "";
      b.unit = item["unit"] | "";
      if (b.id.empty() || b.id.size() > 32 || !ids.insert(b.id).second ||
          b.title.size() > 80 || b.unit.size() > 16 || b.entity.size() > 120) {
        error = "IDs duplicados o textos demasiado largos"; return true;
      }
      if (b.type != "sensor" && b.type != "toggle" && b.type != "light" && b.type != "assist") {
        error = "Tipo no soportado"; return true;
      }
      const std::string domain = b.entity.substr(0, b.entity.find('.'));
      if (b.type != "assist" && (b.entity.find('.') == std::string::npos ||
          (b.type == "sensor" && domain != "sensor") ||
          (b.type == "toggle" && domain != "switch" && domain != "light" && domain != "input_boolean") ||
          (b.type == "light" && domain != "light"))) {
        error = "Entidad incompatible con el bloque"; return true;
      }
      for (const char *key : {"x", "y", "w", "h"}) {
        if (!item[key].is<int>()) { error = "Geometria debe ser entera"; return true; }
      }
      b.x = item["x"]; b.y = item["y"]; b.w = item["w"]; b.h = item["h"];
      if (b.x < 0 || b.y < 88 || b.w < 180 || b.h < (b.type == "light" ? 220 : 150) ||
          b.w > 1280 || b.h > 632 || b.x > 1280 - b.w || b.y > 720 - b.h) {
        error = "Bloque fuera de pantalla o demasiado pequeno"; return true;
      }
      if (b.x < 492 && b.x + b.w > 12 && b.y < CLOCK_AREA_TOP + CLOCK_AREA_HEIGHT && b.y + b.h > CLOCK_AREA_TOP) {
        error = "Bloque invade el area reservada para reloj e imagen"; return true;
      }
      if (favorites.enabled && b.x < 1256 && b.x + b.w > 516 && b.y < 680 && b.y + b.h > 584) {
        error = "Bloque invade los controles favoritos"; return true;
      }
      const bool has_widgets = !calendar_config.sources.empty() || !media.entity.empty() || !goal.entity.empty() ||
          !widgets.vacuum.entity.empty() || !widgets.printer.entity.empty() || !widgets.reserve.entity.empty();
      if (has_widgets && b.x < WIDGET_LEFT + WIDGET_WIDTH && b.x + b.w > WIDGET_LEFT &&
          b.y < GOAL_TOP + GOAL_HEIGHT && b.y + b.h > CALENDAR_TOP) {
        error = "Bloque invade el area reservada para widgets"; return true;
      }
      std::string color = item["color"] | "#334155";
      if (color.size() != 7 || color[0] != '#' ||
          color.find_first_not_of("0123456789abcdefABCDEF", 1) != std::string::npos) {
        error = "Color debe tener formato #RRGGBB"; return true;
      }
      b.color = std::stoul(color.substr(1), nullptr, 16);
      for (const auto &other : blocks) {
        if (b.x < other.x + other.w && other.x < b.x + b.w &&
            b.y < other.y + other.h && other.y < b.y + b.h) {
          error = "Los bloques se solapan"; return true;
        }
      }
      blocks.push_back(std::move(b));
    }
    valid = true;
    return true;
  });
  if (!parsed) error = "JSON no valido";
  return parsed && valid;
}

bool HabbitRuntime::install_(const std::string &payload, bool persist) {
  std::vector<Block> next;
  HeaderConfig next_header;
  ClockAreaConfig next_clock;
  FavoritesConfig next_favorites;
  CalendarConfig next_calendar;
  MediaConfig next_media;
  GoalConfig next_goal;
  WidgetLayoutConfig next_widgets;
  ScreenSettingsConfig next_settings;
  std::string error;
  if (!parse_(payload, next, next_header, next_clock, next_favorites, next_calendar, next_media, next_goal, next_widgets, next_settings, error)) {
    status_ = "Rechazado: " + error;
    ESP_LOGW(TAG, "%s", status_.c_str());
    return false;
  }
  std::set<std::pair<std::string, std::string>> needed;
  for (const auto &b : next) if (b.type != "assist") {
    needed.emplace(b.entity, "");
    if (b.type == "light") needed.emplace(b.entity, "brightness");
  }
  if (!next_header.weather_entity.empty())
    for (const char *attribute : {"", "temperature", "temperature_unit"}) needed.emplace(next_header.weather_entity, attribute);
  for (const auto &item : next_clock.badge) {
    needed.emplace(item.entity, "");
    if (!item.conditional) needed.emplace(item.entity, "unit_of_measurement");
  }
  if (next_favorites.enabled) {
    for (const auto &item : next_favorites.items) needed.emplace(item.entity, "");
    for (const auto &[entity, attribute] : device_signals(next_favorites, {next_widgets.vacuum.entity, next_widgets.printer.entity, next_widgets.vacuum.device_entity, next_widgets.printer.device_entity})) needed.emplace(entity, attribute);
    for (const auto *entity : {&next_favorites.light, &next_favorites.cover1, &next_favorites.cover2,
          &next_favorites.printer, &next_favorites.climate, &next_favorites.fan, &next_favorites.temperature})
      if (!entity->empty()) needed.emplace(*entity, "");
    for (const auto *entity : {&next_favorites.cover1, &next_favorites.cover2})
      if (!entity->empty()) needed.emplace(*entity, "current_position");
    if (!next_favorites.temperature.empty()) needed.emplace(next_favorites.temperature, "unit_of_measurement");
  }
  for (const auto &source : next_calendar.sources)
    for (const char *attribute : CALENDAR_FIELDS) needed.emplace(source, attribute);
  if (!next_media.entity.empty())
    for (const char *attribute : MEDIA_FIELDS) needed.emplace(next_media.entity, attribute);
  if(!next_widgets.reserve.entity.empty()){
    needed.emplace(next_widgets.reserve.entity,"");
    if(next_widgets.reserve.unit.empty())needed.emplace(next_widgets.reserve.entity,"unit_of_measurement");
  }
  if (!next_goal.entity.empty()) {
    needed.emplace(next_goal.entity, "");
    if (next_goal.unit.empty()) needed.emplace(next_goal.entity, "unit_of_measurement");
  }
  for (const auto *config : {&next_widgets.vacuum, &next_widgets.printer}) {
    for (const auto *entity : {&config->entity, &config->progress_entity, &config->room_entity, &config->elapsed_entity, &config->file_entity, &config->finish_entity, &config->power_entity})
      if (!entity->empty()) needed.emplace(*entity, "");
    if (!config->elapsed_entity.empty()) needed.emplace(config->elapsed_entity, "unit_of_measurement");
  }

  // Size the live allowance for this complete design. The remaining headroom
  // bounds obsolete imports retained by the native API after previous edits.
  const size_t watch_budget = needed.size() + SUBSCRIPTION_HEADROOM;
  for (const auto &w : watches_) needed.emplace(w.entity, w.attribute);
  // Persist first, then restart only when too many obsolete imports accumulated.
  // Every valid design fits when loaded with a clean subscription list at boot.
  const bool restart_for_widget = persist && needed.size() > watch_budget;
  if (needed.size() > watch_budget && !restart_for_widget) {
    status_ = "Rechazado: limite de suscripciones; reinicia y vuelve a aplicar"; return false;
  }
  if (persist && (!persisted_ || checksum_(payload) != revision_)) {
    if (!save_layout_record(payload.data(), payload.size(), checksum_(payload))) {
      status_ = "Error al guardar; se conserva el diseno activo"; return false;
    }
    persisted_ = true;
  }
  if (restart_for_widget) {
    App.safe_reboot();
  }
  destroy_ui_();
  if (clock_config_.mascot != next_clock.mascot) reset_mascot_();
  blocks_ = std::move(next);
  header_ = std::move(next_header);
  clock_config_ = std::move(next_clock);
  favorites_ = std::move(next_favorites);
  calendar_config_ = std::move(next_calendar);
  media_config_ = std::move(next_media);
  goal_config_ = std::move(next_goal);
  widget_layout_ = std::move(next_widgets);
  for (const auto *config : {&widget_layout_.vacuum, &widget_layout_.printer}) {
    for (const auto *entity : {&config->entity, &config->progress_entity, &config->room_entity, &config->elapsed_entity, &config->file_entity, &config->finish_entity, &config->power_entity})
      if (!entity->empty()) watch_(*entity, "");
    if (!config->elapsed_entity.empty()) watch_(config->elapsed_entity, "unit_of_measurement");
  }
  for (const auto &source : calendar_config_.sources)
    for (const char *attribute : CALENDAR_FIELDS) watch_(source, attribute);
  if (!media_config_.entity.empty())
    for (const char *attribute : MEDIA_FIELDS) watch_(media_config_.entity, attribute);
  if(!widget_layout_.reserve.entity.empty()){
    watch_(widget_layout_.reserve.entity,"");
    if(widget_layout_.reserve.unit.empty())watch_(widget_layout_.reserve.entity,"unit_of_measurement");
  }
  if (!goal_config_.entity.empty()) {
    watch_(goal_config_.entity, "");
    if (goal_config_.unit.empty()) watch_(goal_config_.entity, "unit_of_measurement");
  }
  if (favorites_.enabled) {
    for (const auto &item : favorites_.items) watch_(item.entity, "");
    for (const auto &[entity, attribute] : device_signals(favorites_, {widget_layout_.vacuum.entity, widget_layout_.printer.entity, widget_layout_.vacuum.device_entity, widget_layout_.printer.device_entity})) watch_(entity, attribute);
    for (const auto *entity : {&favorites_.light, &favorites_.cover1, &favorites_.cover2,
          &favorites_.printer, &favorites_.climate, &favorites_.fan, &favorites_.temperature})
      if (!entity->empty()) watch_(*entity, "");
    for (const auto *entity : {&favorites_.cover1, &favorites_.cover2})
      if (!entity->empty()) watch_(*entity, "current_position");
    if (!favorites_.temperature.empty()) watch_(favorites_.temperature, "unit_of_measurement");
  }
  if (!header_.weather_entity.empty())
    for (const char *attribute : {"", "temperature", "temperature_unit"}) watch_(header_.weather_entity, attribute);
  for (const auto &item : clock_config_.badge) {
    watch_(item.entity, "");
    if (!item.conditional) watch_(item.entity, "unit_of_measurement");
  }

  revision_ = checksum_(payload);
  for (const auto &b : blocks_) if (b.type != "assist") {
    watch_(b.entity, "");
    if (b.type == "light") watch_(b.entity, "brightness");
  }
  apply_screen_settings_(next_settings);
  render_();
  status_ = persist ? "Aplicado y guardado" : "Diseno cargado";
  dirty_ = true;
  ESP_LOGI(TAG, "Layout %s loaded (%u blocks)", revision().c_str(), static_cast<unsigned>(blocks_.size()));
  return true;
}

void HabbitRuntime::apply_layout(const std::string &payload) {
  if (payload.empty() || payload.size() > 60000) { status_ = "Rechazado: tamano JSON"; return; }
  pending_ = payload;  // Process in loop, outside API and LVGL event callbacks.
}
void HabbitRuntime::watch_(const std::string &entity, const std::string &attribute) {
  // Classify once when binding, so incoming states do not scan the design.
  bool retain_room=attribute=="current_room" && entity.starts_with("vacuum.");
  if(attribute.empty()){
    retain_room=widget_layout_.vacuum.room_entity==entity;
    for(const auto *items:{&favorites_.devices,&favorites_.items})for(const auto &item:*items){
      const auto binding=item.vacuum.find("room_entity");
      if(binding!=item.vacuum.end() && binding->second==entity)retain_room=true;
    }
  }
  for(auto &watch:watches_)if(watch.entity==entity && watch.attribute==attribute){
    watch.retain_room=retain_room;
    if(retain_room && watch.fresh && valid_room_reading(watch.state))watch.retained_room=watch.state;
    return;
  }
  size_t index = watches_.size();
  watches_.push_back({entity, attribute, "", false});
  watches_.back().retain_room=retain_room;
  api::global_api_server->subscribe_home_assistant_state(
      std::string(entity), attribute.empty() ? optional<std::string>() : optional<std::string>(attribute),
      std::function<void(StringRef)>([this, index](StringRef value) {
        auto &watch=watches_[index];auto next=value.str();
        if(watch.retain_room && valid_room_reading(next))watch.retained_room=next;
        if(watch.attribute=="battery_level" && watch.entity.starts_with("vacuum.")){
          const auto battery=parse_number<float>(next);
          if(battery && std::isfinite(*battery) && *battery>=0 && *battery<=100)watch.retained_reading=next;
        }else if(watch.attribute.empty()){
          if(next=="on" || next=="off")watch.retained_reading=next;
          else if(const auto reading=parse_number<float>(next);reading && std::isfinite(*reading) && *reading>=0 && *reading<=100)
            watch.retained_reading=next;
        }
        if(watch.attribute.empty())for(auto &control:device_controls_)
          if(control.domain=="climate" && control.entity==watch.entity && control.climate_pending.confirm(next))dirty_=true;
        if(watch.fresh && watch.state==next){++performance_state_duplicates_;return;}
        watch.state=std::move(next);watch.fresh=true;dirty_=true;++performance_state_changes_;
      }));
  // ESPHome normally enumerates imports once on connection. Restart the
  // enumeration so newly bound entities work without reconnecting or rebooting.
  // Public connection API in the pinned ESPHome 2026.10.2 source.
  for (const auto &client : api::global_api_server->active_clients())
    client->on_subscribe_home_assistant_states_request();
}
const Watch *HabbitRuntime::find_(const std::string &entity, const std::string &attribute) const {
  for (const auto &w : watches_) if (w.entity == entity && w.attribute == attribute) return &w;
  return nullptr;
}

void HabbitRuntime::destroy_ui_() {
  // Delete old objects while their event user-data (Block pointers) is still alive.
  if (root_ != nullptr) {
    cancel_assistant_options_();
    settings_assistant_=nullptr;
    show_weather_page_(false);
    close_history_page_();
    set_calendar_page(false);
    set_media_page(false);
    set_devices_page(false);
    set_settings_page(false);
    reset_media_artwork_();
    lv_obj_delete(root_); root_ = nullptr;
  }
}

void HabbitRuntime::render_() {
  root_ = lv_obj_create(lv_screen_active());
  lv_obj_remove_style_all(root_);
  lv_obj_set_size(root_, 1280, 720);
  lv_obj_set_style_bg_color(root_, lv_color_hex(0x101418), 0);
  lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
  auto *wallpaper = preview_theme_ ? preview_theme_->background.get() : main_background_;
  if (wallpaper) lv_obj_set_style_bg_image_src(root_, wallpaper->get_lv_image_dsc(), 0);
  lv_obj_set_style_text_color(root_, lv_color_hex(0xF1F5F9), 0);
  lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
  render_header_();
  render_clock_area_();
  render_calendar_widget_();
  render_media_widget_();
  render_goal_widget_();
  render_reserve_widget_();
  render_progress_widgets_();
  layout_widgets_();
  render_favorites_();
  render_devices_page_();
  for (auto &b : blocks_) {
    b.card = lv_obj_create(root_);
    lv_obj_set_pos(b.card, b.x, b.y); lv_obj_set_size(b.card, b.w, b.h);
    lv_obj_set_style_pad_all(b.card, 22, 0);
    lv_obj_set_style_radius(b.card, 16, 0);
    lv_obj_set_style_bg_color(b.card, lv_color_hex(page_ui::SURFACE_COLOR), 0);
    lv_obj_set_style_bg_opa(b.card, page_ui::SURFACE_OPACITY, 0);
    lv_obj_set_style_bg_opa(b.card, page_ui::SURFACE_OPACITY, LV_STATE_PRESSED);
    lv_obj_set_style_text_color(b.card, lv_color_hex(0xF1F5F9), 0);
    lv_obj_set_style_border_width(b.card, 1, 0);
    lv_obj_set_style_border_color(b.card, lv_color_hex(b.color), 0);
    lv_obj_set_style_border_opa(b.card, 0, 0);
    lv_obj_remove_flag(b.card, LV_OBJ_FLAG_SCROLLABLE);
    auto *label = lv_label_create(b.card);
    lv_obj_set_style_text_color(label, lv_color_hex(0xF1F5F9), 0);
    lv_label_set_text(label, b.title.c_str());
    lv_obj_set_width(label, b.w - 52);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    b.value = lv_label_create(b.card);
    lv_obj_set_style_text_color(b.value, lv_color_hex(0xF1F5F9), 0);
    lv_obj_set_pos(b.value, 0, 54);
    lv_obj_set_width(b.value, b.w - 52);
    lv_label_set_long_mode(b.value, LV_LABEL_LONG_DOT);
    if (b.type != "sensor") {
      lv_obj_add_flag(b.card, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_set_user_data(b.card, this);
      lv_obj_add_event_cb(b.card, event_, LV_EVENT_CLICKED, &b);
      // Children should not consume card clicks.
      lv_obj_remove_flag(label, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_remove_flag(b.value, LV_OBJ_FLAG_CLICKABLE);
    }
    if (b.type == "light") {
      b.slider = lv_slider_create(b.card);
      lv_obj_set_size(b.slider, b.w - 76, 24);
      lv_obj_align(b.slider, LV_ALIGN_BOTTOM_MID, 0, -16);
      lv_slider_set_range(b.slider, 0, 100);
      lv_obj_set_user_data(b.slider, this);
      lv_obj_add_event_cb(b.slider, event_, LV_EVENT_RELEASED, &b);
      lv_obj_remove_flag(b.slider, LV_OBJ_FLAG_EVENT_BUBBLE);
    }
  }
  offline_ = lv_obj_create(root_);
  // Clear the theme entirely so no border, radius, padding or shadow survives.
  lv_obj_remove_style_all(offline_);
  lv_obj_set_size(offline_, 1280, 720);
  lv_obj_set_pos(offline_, 0, 0);
  lv_obj_set_style_bg_color(offline_, lv_color_hex(0x7A1725), 0);
  lv_obj_set_style_bg_grad_dir(offline_, LV_GRAD_DIR_NONE, 0);
  lv_obj_set_style_bg_opa(offline_, LV_OPA_COVER, 0);
  lv_obj_set_style_text_color(offline_, lv_color_hex(0xFFFFFF), 0);
  lv_obj_remove_flag(offline_, LV_OBJ_FLAG_SCROLLABLE);
  auto *logo = lv_image_create(offline_);
  lv_image_set_src(logo, offline_logo_->get_lv_image_dsc());
  lv_obj_align(logo, LV_ALIGN_CENTER, 0, -34);
  auto *message = lv_label_create(offline_);
  lv_obj_set_style_text_color(message, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_text_font(message, offline_font_->get_lv_font(), 0);
  lv_obj_set_style_text_opa(message, LV_OPA_COVER, 0);
  lv_label_set_text(message, "Sin conexión con Home Assistant");
  lv_obj_set_style_text_align(message, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align_to(message, logo, LV_ALIGN_OUT_BOTTOM_MID, 0, 32);
  offline_status_ = setup_text_(offline_, "", 90, 550, 1100, 0xE5CAD0);
  lv_obj_set_style_text_align(offline_status_, LV_TEXT_ALIGN_CENTER, 0);
  offline_wifi_button_ = setup_button_(offline_, "Configurar Wi-Fi", 490, 620, 300, 0);
  lv_obj_align(offline_wifi_button_, LV_ALIGN_TOP_RIGHT, -24, 24);
  lv_obj_set_style_bg_color(offline_wifi_button_, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(offline_wifi_button_, 64, 0);
  lv_obj_set_style_text_opa(lv_obj_get_child(offline_wifi_button_, 0), 128, 0);
  render_setup_();
  if (demo_enabled_) {
    auto *open = lv_label_create(offline_);
    lv_label_set_text(open, "Ver demo");
    lv_obj_set_style_text_color(open, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_pad_all(open, 18, 0);
    lv_obj_align(open, LV_ALIGN_BOTTOM_MID, 0, -18);
    lv_obj_add_flag(open, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_user_data(open, reinterpret_cast<void *>(1));
    lv_obj_add_event_cb(open, demo_event_, LV_EVENT_CLICKED, this);
    render_demo_();
    show_demo_(true);
  }
  render_weather_page_();
  render_history_page_();
  render_calendar_page_();
  render_media_page_();
  render_settings_page_();
  render_assist_popup_();
  connection_screen_ = ConnectionScreen::INITIAL;
  update_connection_screen_();
}

lv_obj_t *HabbitRuntime::setup_text_(lv_obj_t *parent, const char *value, int x, int y, int width, uint32_t color) {
  auto *label = lv_label_create(parent);
  lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
  lv_obj_set_style_text_font(label, offline_font_->get_lv_font(), 0);
  lv_obj_set_width(label, width);
  lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
  lv_label_set_text(label, value);
  lv_obj_set_pos(label, x, y);
  return label;
}

lv_obj_t *HabbitRuntime::setup_button_(lv_obj_t *parent, const char *value, int x, int y, int width, int action) {
  auto *button = lv_obj_create(parent);
  lv_obj_remove_style_all(button);
  lv_obj_set_pos(button, x, y); lv_obj_set_size(button, width, 54);
  lv_obj_set_style_bg_color(button, lv_color_hex(0x26323E), 0);
  lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(button, 12, 0);
  lv_obj_remove_flag(button, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
  auto *label = setup_text_(button, value, 0, 0, width, 0xFFFFFF);
  lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_center(label);
  lv_obj_set_user_data(button, reinterpret_cast<void *>(static_cast<intptr_t>(action)));
  lv_obj_add_event_cb(button, setup_event_, LV_EVENT_CLICKED, this);
  return button;
}

void HabbitRuntime::tile_background_(lv_obj_t *parent) {
  auto *background = lv_image_create(parent);
  lv_image_set_src(background, background_tile_->get_lv_image_dsc());
  // A8 supplies opacity only; white is applied over the parent's own background.
  lv_obj_set_style_image_recolor(background, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_image_recolor_opa(background, LV_OPA_COVER, 0);
  lv_image_set_inner_align(background, LV_IMAGE_ALIGN_TILE);
  lv_obj_set_size(background, 1280, 720);
  lv_obj_set_pos(background, 0, 0);
}

#ifdef HABBIT_DYNAMIC_SETUP_QR
void HabbitRuntime::configure_setup_network() {
  const auto &name = App.get_name();
  setup_ssid_ = "Habbit-Tab5-" + name.substr(name.size() - std::min<size_t>(6, name.size()));
  uint8_t bytes[10];
  // The P4's Wi-Fi radio is a separate chip. Feed the P4 RNG from its own
  // entropy source here, before any ADC drivers are started.
  bootloader_random_enable();
  esp_fill_random(bytes, sizeof(bytes));
  bootloader_random_disable();
  static constexpr char HEX[] = "0123456789ABCDEF";
  setup_password_.resize(sizeof(bytes) * 2);
  for (size_t i = 0; i < sizeof(bytes); ++i) {
    setup_password_[i * 2] = HEX[bytes[i] >> 4];
    setup_password_[i * 2 + 1] = HEX[bytes[i] & 15];
  }
  auto *wifi = wifi::global_wifi_component;
  auto ap = wifi->get_ap();
  ap.set_ssid(setup_ssid_.c_str());
  ap.set_password(setup_password_.c_str());
  wifi->set_ap(ap);
}
#endif

void HabbitRuntime::render_setup_() {
  auto page = [this]() {
    auto *obj = lv_obj_create(root_);
    lv_obj_remove_style_all(obj);
    lv_obj_set_size(obj, 1280, 720);
    lv_obj_set_style_bg_color(obj, lv_color_hex(0x101418), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    return obj;
  };
  setup_ = page();
  auto *watermark = lv_image_create(setup_);
  lv_image_set_src(watermark, setup_watermark_image_->get_lv_image_dsc());
  lv_obj_set_pos(watermark, 936, 16);
  setup_title_ = setup_text_(setup_, "Conecta Habbit Desk PRO a tu Wi-Fi", 64, 42, 1152);
  setup_status_ = setup_text_(setup_, "Preparando la red de configuración...", 64, 98, 1152, 0x5EEAD4);
  setup_qr_ = lv_obj_create(setup_);
  lv_obj_remove_style_all(setup_qr_);
  lv_obj_set_pos(setup_qr_, 64, 166);
  lv_obj_set_size(setup_qr_, 360, 360);
  lv_obj_set_style_bg_color(setup_qr_, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_bg_opa(setup_qr_, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(setup_qr_, 24, 0);
  lv_obj_set_style_clip_corner(setup_qr_, true, 0);
  lv_obj_remove_flag(setup_qr_, LV_OBJ_FLAG_SCROLLABLE);
  if (setup_qr_image_) {
    auto *qr_image = lv_image_create(setup_qr_);
    lv_image_set_src(qr_image, setup_qr_image_->get_lv_image_dsc());
    lv_obj_set_pos(qr_image, 0, 0);
  }
  setup_steps_ = setup_text_(setup_, "", 480, 166, 736);
  setup_address_ = setup_text_(setup_, "http://192.168.4.1", 64, 608, 544, 0x5EEAD4);
  setup_password_label_ = setup_text_(setup_, "", 650, 608, 566);
  lv_obj_set_width(setup_password_label_, LV_SIZE_CONTENT);
  setup_password_icon_ = lv_obj_create(setup_);
  lv_obj_remove_style_all(setup_password_icon_);
  lv_obj_set_size(setup_password_icon_, 24, 30);
  lv_obj_remove_flag(setup_password_icon_, LV_OBJ_FLAG_SCROLLABLE);
  auto *shackle = lv_obj_create(setup_password_icon_);
  lv_obj_remove_style_all(shackle);
  lv_obj_set_pos(shackle, 5, 0);
  lv_obj_set_size(shackle, 14, 20);
  lv_obj_set_style_border_color(shackle, lv_color_hex(0xF1F5F9), 0);
  lv_obj_set_style_border_width(shackle, 3, 0);
  lv_obj_set_style_radius(shackle, 7, 0);
  auto *lock_body = lv_obj_create(setup_password_icon_);
  lv_obj_remove_style_all(lock_body);
  lv_obj_set_pos(lock_body, 0, 12);
  lv_obj_set_size(lock_body, 24, 18);
  lv_obj_set_style_bg_color(lock_body, lv_color_hex(0xF1F5F9), 0);
  lv_obj_set_style_bg_opa(lock_body, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(lock_body, 3, 0);
  setup_back_ = setup_button_(setup_, "Volver", 480, 454, 220, 3);

  pairing_ = page();
  lv_obj_set_style_bg_color(pairing_, lv_color_hex(0x18BCF2), 0);
  tile_background_(pairing_);
  auto *pairing_logo = lv_image_create(pairing_);
  lv_image_set_src(pairing_logo, pairing_logo_->get_lv_image_dsc());
  lv_obj_set_style_image_opa(pairing_logo, LV_OPA_COVER, 0);
  lv_obj_align(pairing_logo, LV_ALIGN_CENTER, 0, -34);
  auto centered_line = [this](const char *value) {
    auto *label = setup_text_(pairing_, value, 64, 0, 1152, 0xFFFFFF);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    return label;
  };
  auto *discovered = centered_line("Home Assistant ha descubierto tu #BFFF00 Habbit Desk PRO!!#");
  lv_label_set_recolor(discovered, true);
  lv_obj_set_style_text_font(discovered, pairing_title_font_->get_lv_font(), 0);
  lv_obj_align_to(discovered, pairing_logo, LV_ALIGN_OUT_BOTTOM_MID, 0, 32);
  auto *instructions = centered_line("Añádelo desde Configuración > Dispositivos y servicios");
  lv_obj_align_to(instructions, discovered, LV_ALIGN_OUT_BOTTOM_MID, 0, 16);
  pairing_address_ = setup_text_(pairing_, "", 0, 0, 0, 0xFFFFFF);
  lv_obj_set_style_text_font(pairing_address_, pairing_ip_font_->get_lv_font(), 0);
  lv_obj_set_width(pairing_address_, LV_SIZE_CONTENT);
  lv_obj_align(pairing_address_, LV_ALIGN_TOP_RIGHT, -64, 42);
}

void HabbitRuntime::setup_event_(lv_event_t *event) {
  auto *self = static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
  auto *target = static_cast<lv_obj_t *>(lv_event_get_current_target(event));
  intptr_t action = reinterpret_cast<intptr_t>(lv_obj_get_user_data(target));
  if (action == 0) self->force_wifi_setup_ = true;
  else if (action == 3) self->force_wifi_setup_ = false;
  self->update_connection_screen_();
}

void HabbitRuntime::update_connection_screen_() {
  if (!setup_ || !pairing_) return;
  auto *wifi = wifi::global_wifi_component;
  bool wifi_connected = wifi->is_connected();
  bool ap_active = wifi->is_ap_active();
  if (wifi_connected) force_wifi_setup_ = false;
  ConnectionScreen next;
  if (preview_offline_) next = ConnectionScreen::LOST;
  else if (force_wifi_setup_) next = ConnectionScreen::WIFI_SETUP;
  else if (wifi_connected && connected_) next = ConnectionScreen::ONLINE;
  else if (ever_linked_ || (!wifi_connected && wifi->has_sta())) next = ConnectionScreen::LOST;
  else next = wifi_connected ? ConnectionScreen::HA_PAIRING : ConnectionScreen::WIFI_SETUP;
  const bool connection_changed = next != connection_screen_;
  if (connection_changed) {
    connection_screen_ = next;
    if (next != ConnectionScreen::ONLINE) {
      show_weather_page_(false);
      close_history_page_();
      set_calendar_page(false);
      set_media_page(false);
      set_devices_page(false);
      set_settings_page(false);
      reset_media_artwork_();
    }
    static const char *const names[] = {"initial", "wifi_setup", "ha_pairing", "online", "connection_lost"};
    ESP_LOGI(TAG, "Connection screen: %s", names[static_cast<int>(next)]);
  }
  auto visible = [](lv_obj_t *object, bool show) {
    if (show) lv_obj_remove_flag(object, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
  };
  auto text = [](lv_obj_t *label, const std::string &value) {
    if (value != lv_label_get_text(label)) lv_label_set_text(label, value.c_str());
  };
  visible(setup_, next == ConnectionScreen::WIFI_SETUP);
  visible(pairing_, next == ConnectionScreen::HA_PAIRING);
  visible(offline_, next == ConnectionScreen::LOST);
  visible(setup_back_, force_wifi_setup_);
  visible(offline_wifi_button_, !wifi_connected);
  bool qr_ready = setup_qr_image_ != nullptr;
#ifdef HABBIT_DYNAMIC_SETUP_QR
  if (next == ConnectionScreen::WIFI_SETUP && ap_active && lv_obj_get_child_count(setup_qr_) == 0) {
    // Both fields are generated from ASCII letters, digits and hyphens.
    const std::string payload = "WIFI:T:WPA;S:" + setup_ssid_ + ";P:" + setup_password_ + ";;";
    auto *qr = lv_qrcode_create(setup_qr_);
    lv_qrcode_set_size(qr, 280);
    lv_obj_center(qr);
    setup_qr_encoded_ = lv_qrcode_update(qr, payload.data(), payload.size()) == LV_RESULT_OK;
  }
  qr_ready = setup_qr_encoded_;
#endif
  visible(setup_qr_, ap_active && qr_ready);
  visible(setup_address_, ap_active);
  if (ap_active) {
    text(setup_status_, "Red de configuración disponible: " + setup_ssid_);
    text(setup_steps_, (qr_ready ? "1. Escanea el código QR y únete a la red temporal.\n\n" :
         "1. Conecta el móvil a la red temporal de la Tab5.\n\n") +
         std::string("2. Abre el portal y elige tu red Wi-Fi.\n\n") +
         "Si el portal no aparece, abre la dirección de abajo.");
#ifdef HABBIT_DYNAMIC_SETUP_QR
  } else if (provisioning::global_provisioning_manager->closed()) {
    text(setup_status_, "El plazo de configuración ha terminado");
    text(setup_steps_, "Reinicia la Tab5 para volver a abrir la red temporal.");
#endif
  } else {
    text(setup_status_, wifi->has_sta() ? "Conectando a tu red Wi-Fi..." : "Preparando la red de configuración...");
    text(setup_steps_, "Cuando la red temporal esté lista, aparecerá aquí el código QR.\n\n"
         "También puedes configurar el Wi-Fi desde el instalador web por USB.");
  }
  text(setup_password_label_, ap_active ? "Contraseña: " + setup_password_ : "");
  visible(setup_password_icon_, ap_active);
  if (next == ConnectionScreen::WIFI_SETUP) {
    // Measure text before distributing the space between the header and footer.
    lv_obj_update_layout(setup_);
    const int margin = lv_obj_get_y(setup_title_);
    lv_obj_align(setup_address_, LV_ALIGN_BOTTOM_LEFT, 64, -margin);
    lv_obj_align(setup_password_label_, LV_ALIGN_BOTTOM_RIGHT, -64, -margin);
    const int content_top = lv_obj_get_y(setup_status_) + lv_obj_get_height(setup_status_);
    const int content_bottom = lv_obj_get_height(setup_) - margin - lv_obj_get_height(setup_address_);
    if (ap_active && qr_ready) {
      lv_obj_set_width(setup_steps_, 736);
      const int content_height = std::max(lv_obj_get_height(setup_qr_), lv_obj_get_height(setup_steps_));
      const int content_y = content_top + (content_bottom - content_top - content_height) / 2;
      lv_obj_set_y(setup_qr_, content_y + (content_height - lv_obj_get_height(setup_qr_)) / 2);
      lv_obj_align_to(setup_steps_, setup_qr_, LV_ALIGN_OUT_RIGHT_MID, 56, 0);
    } else {
      lv_obj_set_width(setup_steps_, 1152);
      lv_obj_align(setup_steps_, LV_ALIGN_LEFT_MID, 64, 0);
    }
    lv_obj_align_to(setup_password_icon_, setup_password_label_, LV_ALIGN_OUT_LEFT_MID, -12, 0);
    lv_obj_align_to(setup_back_, setup_steps_, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 24);
  }
  if (wifi_connected) {
    std::string address = "...";
    for (const auto &ip : wifi->get_ip_addresses()) {
      if (ip.is_set() && ip.is_ip4()) {
        char buffer[network::IP_ADDRESS_BUFFER_SIZE];
        address = ip.str_to(buffer);
        break;
      }
    }
    text(pairing_address_, address);
  }
  text(offline_status_, wifi_connected ? "Wi-Fi conectada. Intentando reconectar con Home Assistant..." :
       "Wi-Fi desconectada. Intentando recuperar la conexión...");
}

void HabbitRuntime::render_demo_() {
  // Objects are built once per layout, then animated in the main LVGL thread.
  demo_ = lv_obj_create(root_);
  lv_obj_remove_style_all(demo_);
  lv_obj_set_size(demo_, 1280, 720);
  lv_obj_set_style_bg_color(demo_, lv_color_hex(0x101418), 0);
  lv_obj_set_style_bg_opa(demo_, LV_OPA_COVER, 0);
  lv_obj_remove_flag(demo_, LV_OBJ_FLAG_SCROLLABLE);
  auto text = [](lv_obj_t *parent, const char *value, int x, int y, uint32_t color = 0xF1F5F9) {
    auto *label = lv_label_create(parent);
    lv_label_set_text(label, value);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    return label;
  };
  auto control = [this, &text](lv_obj_t *parent, const char *value, int x, int y, int w, int action) {
    auto *button = lv_obj_create(parent);
    lv_obj_remove_style_all(button);
    lv_obj_set_pos(button, x, y); lv_obj_set_size(button, w, 56);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x26323E), 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(button, 14, 0);
    lv_obj_remove_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    auto *label = text(button, value, 0, 0);
    lv_obj_center(label);
    lv_obj_set_user_data(button, reinterpret_cast<void *>(static_cast<intptr_t>(action)));
    lv_obj_add_event_cb(button, demo_event_, LV_EVENT_CLICKED, this);
    return button;
  };
  text(demo_, "Habbit Desk PRO", 64, 38);
  text(demo_, "Demo de animaciones", 64, 80, 0x94A3B8);
  control(demo_, "Repetir", 832, 38, 168, 2);
  control(demo_, "Ver aviso", 1020, 38, 196, 0);
  demo_card_ = lv_obj_create(demo_);
  lv_obj_remove_style_all(demo_card_);
  lv_obj_set_pos(demo_card_, 64, 160); lv_obj_set_size(demo_card_, 520, 400);
  lv_obj_set_style_radius(demo_card_, 24, 0);
  lv_obj_set_style_bg_color(demo_card_, lv_color_hex(0x1C232B), 0);
  lv_obj_set_style_bg_opa(demo_card_, LV_OPA_COVER, 0);
  lv_obj_remove_flag(demo_card_, LV_OBJ_FLAG_SCROLLABLE);
  text(demo_card_, "Entrada suave", 32, 34);
  text(demo_card_, "Tu escritorio, a tu ritmo.", 32, 86, 0x94A3B8);
  text(demo_card_, "Toca el boton varias veces.", 32, 136, 0x94A3B8);
  demo_button_ = control(demo_card_, "Efecto muelle", 120, 244, 280, 3);
  lv_obj_set_height(demo_button_, 82);
  lv_obj_set_style_radius(demo_button_, 20, 0);
  lv_obj_set_style_bg_color(demo_button_, lv_color_hex(0x5EEAD4), 0);
  lv_obj_set_style_text_color(lv_obj_get_child(demo_button_, 0), lv_color_hex(0x101418), 0);
  // The spring follows press/release as well as rapid repeated taps.
  lv_obj_add_event_cb(demo_button_, demo_event_, LV_EVENT_PRESSED, this);
  lv_obj_add_event_cb(demo_button_, demo_event_, LV_EVENT_RELEASED, this);
  lv_obj_add_event_cb(demo_button_, demo_event_, LV_EVENT_PRESS_LOST, this);

  auto *assist = lv_obj_create(demo_);
  lv_obj_remove_style_all(assist);
  lv_obj_set_pos(assist, 624, 160); lv_obj_set_size(assist, 592, 400);
  lv_obj_set_style_radius(assist, 24, 0);
  lv_obj_set_style_bg_color(assist, lv_color_hex(0x1C232B), 0);
  lv_obj_set_style_bg_opa(assist, LV_OPA_COVER, 0);
  lv_obj_remove_flag(assist, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(assist, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_user_data(assist, reinterpret_cast<void *>(4));
  lv_obj_add_event_cb(assist, demo_event_, LV_EVENT_CLICKED, this);
  text(assist, "Assist", 32, 34);
  demo_state_ = text(assist, "Escuchando", 32, 86, 0x5EEAD4);
  demo_source_ = text(assist, "Demo local", 32, 340, 0x94A3B8);
  for (size_t i = 0; i < demo_bars_.size(); i++) {
    auto *bar = lv_obj_create(assist);
    lv_obj_remove_style_all(bar);
    lv_obj_set_size(bar, 20, 12);
    lv_obj_set_pos(bar, 210 + i * 38, 208);
    lv_obj_set_style_radius(bar, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(bar, lv_color_hex(0x5EEAD4), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    demo_bars_[i] = bar;
  }
  text(demo_, "Toca Assist para recorrer sus estados. El microfono no se activa en esta demo.", 64, 614, 0x94A3B8);
}

void HabbitRuntime::show_demo_(bool show) {
  if (!demo_) return;
  demo_visible_ = show;
  preview_offline_ = !show;
  if (show) {
    lv_obj_remove_flag(demo_, LV_OBJ_FLAG_HIDDEN);
    demo_entered_ = millis();
    demo_last_frame_ = demo_entered_;
    demo_metrics_at_ = demo_entered_;
    demo_state_changed_ = demo_entered_;
    demo_spring_ = motion::Spring{};
    demo_ticks_ = demo_renders_ = demo_max_gap_ = 0;
    demo_entry_opacity_ = demo_button_width_ = demo_shown_state_ = -1;
    lv_obj_set_style_opa(demo_card_, 0, 0);
    lv_obj_set_style_translate_y(demo_card_, 56, 0);
  } else {
    lv_obj_add_flag(demo_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(offline_, LV_OBJ_FLAG_HIDDEN);
  }
  ESP_LOGI(TAG, "Motion demo %s", show ? "visible" : "hidden");
}

void HabbitRuntime::demo_event_(lv_event_t *event) {
  auto *self = static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
  auto *target = static_cast<lv_obj_t *>(lv_event_get_current_target(event));
  intptr_t action = reinterpret_cast<intptr_t>(lv_obj_get_user_data(target));
  auto code = lv_event_get_code(event);
  if (action == 3) {
    if (code == LV_EVENT_PRESSED) self->demo_spring_.target = 0.90f;
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
      self->demo_spring_.target = 1.0f;
      self->demo_spring_.velocity += 1.6f;
    }
    return;
  }
  if (code != LV_EVENT_CLICKED) return;
  if (action == 0) self->show_demo_(false);
  else if (action == 1 || action == 2) self->show_demo_(true);
  else if (action == 4) {
    self->demo_assist_state_ = (self->demo_assist_state_ + 1) % 4;
    self->demo_state_changed_ = millis();
  }
}

void HabbitRuntime::animate_demo_(uint32_t now) {
  if (!demo_visible_ || !demo_ || now - demo_last_frame_ < 33) return;
  uint32_t gap = now - demo_last_frame_;
  demo_last_frame_ = now;
  demo_max_gap_ = std::max(demo_max_gap_, gap);
  demo_ticks_++;
  float dt = std::min(gap / 1000.0f, 0.25f);
  float progress = motion::ease_out_cubic((now - demo_entered_) / 650.0f);
  int opacity = static_cast<int>(progress * 255);
  if (opacity != demo_entry_opacity_) {
    lv_obj_set_style_opa(demo_card_, opacity, 0);
    lv_obj_set_style_translate_y(demo_card_, static_cast<int>((1 - progress) * 56), 0);
    demo_entry_opacity_ = opacity;
  }
  demo_spring_.step(dt);
  float scale = std::clamp(demo_spring_.value, 0.82f, 1.16f);
  int width = std::lround(280 * scale), height = std::lround(82 * scale);
  if (width != demo_button_width_) {
    lv_obj_set_size(demo_button_, width, height);
    lv_obj_set_pos(demo_button_, 120 + (280 - width) / 2, 244 + (82 - height) / 2);
    demo_button_width_ = width;
  }
  if (real_assist_state_ == 0 && now - demo_state_changed_ >= 5000) {
    demo_assist_state_ = (demo_assist_state_ + 1) % 4;
    demo_state_changed_ = now;
  }
  int state = real_assist_state_ != 0 ? real_assist_state_ : demo_assist_state_;
  if (state != demo_shown_state_) {
    static const char *const labels[] = {"En reposo", "Escuchando", "Pensando", "Respondiendo"};
    lv_label_set_text(demo_state_, labels[state]);
    uint32_t color = state == 2 ? 0xE9B56C : (state == 3 ? 0xA5B4FC : 0x5EEAD4);
    lv_obj_set_style_text_color(demo_state_, lv_color_hex(color), 0);
    for (auto *bar : demo_bars_) lv_obj_set_style_bg_color(bar, lv_color_hex(color), 0);
    demo_shown_state_ = state;
  }
  const char *source = real_assist_state_ != 0 ? "Assist real" : "Demo local";
  if (std::string(lv_label_get_text(demo_source_)) != source) lv_label_set_text(demo_source_, source);
  float t = (now - demo_entered_) / 1000.0f;
  for (size_t i = 0; i < demo_bars_.size(); i++) {
    int height = 12;
    if (state == 1) height = 24 + std::lround(72 * std::abs(std::sin(t * 3.8f + i * 0.7f)));
    if (state == 2) height = 16;
    if (state == 3) height = 24 + std::lround(84 * std::abs(std::sin(t * 6.2f + i * 0.95f)));
    int y = 214 - height / 2;
    if (state == 2) y -= std::lround(18 * std::sin(t * 4.5f - i * 0.6f));
    auto *bar = demo_bars_[i];
    if (lv_obj_get_height(bar) != height) lv_obj_set_height(bar, height);
    if (lv_obj_get_y(bar) != y) lv_obj_set_y(bar, y);
    if (state == 0) lv_obj_set_style_bg_opa(bar, 120 + std::lround(50 * (1 + std::sin(t * 2))), 0);
    else lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
  }
  if (now - demo_metrics_at_ >= 10000) {
    float seconds = (now - demo_metrics_at_) / 1000.0f;
    ESP_LOGI(TAG, "Motion: %.1f updates/s, %.1f renders/s, max gap %ums, internal heap %u",
             demo_ticks_ / seconds, demo_renders_ / seconds, static_cast<unsigned>(demo_max_gap_),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
    demo_metrics_at_ = now;
    demo_ticks_ = demo_renders_ = demo_max_gap_ = 0;
  }
}

void HabbitRuntime::event_(lv_event_t *event) {
  auto *b = static_cast<Block *>(lv_event_get_user_data(event));
  auto *target = static_cast<lv_obj_t *>(lv_event_get_current_target(event));
  auto *self = static_cast<HabbitRuntime *>(lv_obj_get_user_data(target));
  if (!self->connected_) return;
  if (b->type == "assist") { self->assist_trigger_.trigger(); return; }
  auto *state = self->find_(b->entity, "");
  if (state == nullptr || !state->fresh || state->state.empty() || state->state == "unavailable" || state->state == "unknown") return;
  if (target == b->slider) {
    self->call_homeassistant_service("light.turn_on", {
      {"entity_id", b->entity}, {"brightness_pct", std::to_string(lv_slider_get_value(b->slider))}});
  } else {
    std::string domain = b->entity.substr(0, b->entity.find('.'));
    self->call_homeassistant_service(domain + ".toggle", {{"entity_id", b->entity}});
  }
}
void HabbitRuntime::refresh_() {
  if (!root_) return;
  update_connection_screen_();
  refresh_assist_popup_();
  if (assist_popup_visible_) return;
  // An opaque secondary page covers Home. Keep live controls up to date,
  // but leave the hidden Home tree alone until it becomes visible again.
  if(detail_page_visible_()){
    refresh_devices_page_();refresh_device_detail_();
    if(media_page_visible_())refresh_media_widget_();
    refresh_settings_page_();return;
  }
  refresh_header_();
  refresh_clock_area_();
  refresh_favorites_();
  refresh_devices_page_();
  refresh_device_detail_();
  refresh_media_widget_();
  refresh_goal_widget_();
  refresh_reserve_widget_();
  refresh_progress_widgets_();
  refresh_calendar_widget_();
  layout_widgets_();
  for (auto &b : blocks_) {
    if (b.type == "assist") {
      const int state = assist_announcing_ ? 3 : real_assist_state_;
      static const char *const labels[] = {"Pulsa para hablar", "Escuchando...", "Procesando...", "Respondiendo..."};
      page_ui::text_if_changed(b.value, labels[state]);
      lv_obj_set_style_border_color(b.card, lv_color_hex(state == 0 ? b.color : 0x5EEAD4), 0);
      lv_obj_set_style_border_opa(b.card, state == 0 ? 0 : 180, 0);
      continue;
    }
    auto *state = find_(b.entity, "");
    bool available = state && state->fresh && !state->state.empty() && state->state != "unavailable" && state->state != "unknown";
    std::string text = !available ? "Sin datos" : (b.type == "sensor" ? state->state + b.unit :
      (state->state == "on" ? "Encendido" : "Apagado"));
    page_ui::text_if_changed(b.value, text.c_str());
    if (b.slider) {
      if (available) lv_obj_remove_state(b.slider, LV_STATE_DISABLED);
      else lv_obj_add_state(b.slider, LV_STATE_DISABLED);
      auto *brightness = find_(b.entity, "brightness");
      if (brightness && brightness->fresh && !lv_obj_has_state(b.slider, LV_STATE_PRESSED)) {
        auto value = parse_number<float>(brightness->state);
        if (value.has_value()) lv_slider_set_value(b.slider, std::clamp<int>(*value * 100 / 255, 0, 100), LV_ANIM_OFF);
      }
    }
  }
}
void HabbitRuntime::loop() {
  performance_tick_();
  update_preview_theme_();
  prepare_media_artwork_();
  if (!pending_.empty()) {
    std::string payload; payload.swap(pending_);
    install_(payload, true);
  }
  if (millis() - last_check_ >= 250) {
    last_check_ = millis();
    const bool announcing = assist_player_ != nullptr &&
      assist_player_->state == media_player::MEDIA_PLAYER_STATE_ANNOUNCING;
    if (announcing != assist_announcing_) { assist_announcing_ = announcing; dirty_ = true; assist_popup_dirty_ = true; }
    // A log-only API client must not hide the HA connection error.
    bool now = api::global_api_server->is_connected_with_state_subscription();
    if (now != connected_) {
      connected_ = now;
      if (!now) for (auto &w : watches_) w.fresh = false;
      dirty_ = true;
    }
    if (now && !ever_linked_) {
      ever_linked_ = true;
      uint32_t marker = 1;
      if (!linked_preference_.save(&marker) || !global_preferences->sync())
        ESP_LOGW(TAG, "Could not persist the Home Assistant linked marker");
    }
    update_connection_screen_();
  }
  update_idle_screen_();
  if(idle_screen_!=IdleScreen::AWAKE)return;
  update_mascot_();
  const bool home_visible=!detail_page_visible_() && !assist_popup_visible_;
  if(home_visible && !home_was_visible_)dirty_=true;
  home_was_visible_=home_visible;
  if (millis() - header_updated_ >= 1000) {
    header_updated_ = millis();
    if (!assist_popup_visible_ && !badge_animating_) {
      if(!detail_page_visible_()){
        refresh_header_();refresh_clock_area_();refresh_calendar_widget_();
        refresh_progress_widgets_();layout_widgets_();
      }
      refresh_media_progress_();
      if(device_detail_visible_())for(auto &control:device_controls_)if(control.printer_enabled)refresh_printer_detail_(control);
      refresh_settings_page_();
    }
  }
  if (dirty_) { dirty_ = false; refresh_(); }
  refresh_assist_popup_();
  animate_assist_popup_(millis());
  animate_badges_(millis());
  animate_clock_area_(millis());
  animate_demo_(millis());
}
}  // namespace esphome::habbit_runtime
