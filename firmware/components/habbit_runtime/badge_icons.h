// Material Design Icons, Apache 2.0; codepoints from the official meta.json.
#pragma once
#include <cstdint>
#include <string>
namespace esphome::habbit_runtime {
struct BadgeIcon { const char *name; const char *glyph; uint32_t codepoint; uint32_t color; };
inline const BadgeIcon *find_badge_icon(const std::string &name) {
  static constexpr BadgeIcon icons[] = {
    {"mdi:thermometer", "\U000F050F", 0xF050F, 0xFDBA74},
    {"mdi:water-percent", "\U000F058E", 0xF058E, 0x7DD3FC},
    {"mdi:home-thermometer", "\U000F0F54", 0xF0F54, 0xFDBA74},
    {"mdi:molecule-co2", "\U000F07E4", 0xF07E4, 0xA7D8C7},
    {"mdi:air-filter", "\U000F0D43", 0xF0D43, 0xA7D8C7},
    {"mdi:brightness-5", "\U000F00DE", 0xF00DE, 0xA7D8C7},
    {"mdi:flash", "\U000F0241", 0xF0241, 0xFDE68A},
    {"mdi:battery", "\U000F0079", 0xF0079, 0xA7D8C7},
    {"mdi:water", "\U000F058C", 0xF058C, 0x7DD3FC},
    {"mdi:chart-line", "\U000F012A", 0xF012A, 0xA7D8C7},
    {"mdi:gauge", "\U000F029A", 0xF029A, 0xA7D8C7},
    {"mdi:eye-outline", "\U000F06D0", 0xF06D0, 0xA7D8C7},
    {"mdi:currency-btc", "\U000F01AC", 0xF01AC, 0xF7931A},
    {"mdi:youtube", "\U000F05C3", 0xF05C3, 0xBD535D},
  };
  for (const auto &icon : icons) if (name == icon.name) return &icon;
  return nullptr;
}
}  // namespace esphome::habbit_runtime
