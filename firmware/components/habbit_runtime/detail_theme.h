#pragma once

#include "esphome/components/lvgl/lvgl_esphome.h"
#include <array>
#include <map>

namespace esphome::habbit_runtime::page_ui {

struct DetailTheme {
  uint32_t foreground, surface, progress;
  lv_opa_t surface_opacity;
  unsigned family;
  std::array<std::pair<const lv_font_t *, int>, 8> text_sizes;
  std::map<const lv_font_t *, lv_font_t *> fonts;

  ~DetailTheme();
  const lv_font_t *font(const lv_font_t *original);
};

inline void attach_detail_theme(lv_obj_t *page, DetailTheme &theme) {
  lv_obj_set_user_data(page, &theme);
  lv_obj_add_flag(page, LV_OBJ_FLAG_USER_4);
}

inline DetailTheme *detail_theme(lv_obj_t *obj) {
  for (; obj; obj = lv_obj_get_parent(obj)) {
    if (lv_obj_has_flag(obj, LV_OBJ_FLAG_USER_4))
      return static_cast<DetailTheme *>(lv_obj_get_user_data(obj));
  }
  return nullptr;
}

inline lv_color_t detail_text_color(lv_obj_t *obj, lv_color_t color) {
  auto *theme = detail_theme(obj);
  if (!theme) return color;
  const auto rgb = lv_color_to_int(color) & 0xFFFFFF;
  if (rgb == 0x9DE7E4) return lv_color_hex(theme->progress);
  if (rgb == 0xF1F7FA || rgb == 0xFFFFFF || rgb == 0xABC5CE)
    return lv_color_hex(theme->foreground);
  return color;
}

inline void set_text_color(lv_obj_t *obj, lv_color_t color, lv_style_selector_t selector) {
  lv_obj_set_style_text_color(obj, detail_text_color(obj, color), selector);
}

inline void set_text_font(lv_obj_t *obj, const lv_font_t *font, lv_style_selector_t selector) {
  auto *theme = detail_theme(obj);
  lv_obj_set_style_text_font(obj, theme ? theme->font(font) : font, selector);
}

inline void set_bg_color(lv_obj_t *obj, lv_color_t color, lv_style_selector_t selector) {
  if (auto *theme = detail_theme(obj)) {
    const auto rgb = lv_color_to_int(color) & 0xFFFFFF;
    if (rgb == 0x121B24) color = lv_color_hex(theme->surface);
    else if (rgb == 0x9DE7E4 || rgb == 0xA5DBD1 || rgb == 0xCCE5EF)
      color = lv_color_hex(theme->progress);
    else if (rgb == 0x17333E || rgb == 0x203E48 || rgb == 0x1C3038 || rgb == 0x132C38 || rgb == 0x0B1F29)
      color = lv_color_mix(lv_color_hex(theme->foreground), lv_color_hex(theme->surface), 118);
  }
  lv_obj_set_style_bg_color(obj, color, selector);
}
}  // namespace esphome::habbit_runtime::page_ui
