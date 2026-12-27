#pragma once

#include "esphome/components/font/font.h"
#include "esphome/components/lvgl/lvgl_esphome.h"
#include <cstring>
#include "detail_theme.h"

namespace esphome::habbit_runtime::page_ui {
inline constexpr uint32_t WHITE = 0xF1F7FA, MUTED = 0xABC5CE, ACCENT = 0x9DE7E4;
// Shared surface policy: flat dark fill at 20%, never a wallpaper texture.
inline constexpr uint32_t SURFACE_COLOR = 0x121B24;
inline constexpr lv_opa_t SURFACE_OPACITY = LV_OPA_20;

// lv_label_set_text reallocates and invalidates even for an identical string.
// Leave unchanged text and its pixels alone, especially large scaled labels.
inline bool text_if_changed(lv_obj_t *obj, const char *text) {
  if(text && std::strcmp(lv_label_get_text(obj),text)==0)return false;
  lv_label_set_text(obj,text);
  return true;
}

inline void text_color_if_changed(lv_obj_t *obj,uint32_t color) {
  const auto next=detail_text_color(obj, lv_color_hex(color));
  if(!lv_color_eq(lv_obj_get_style_text_color(obj,LV_PART_MAIN),next))lv_obj_set_style_text_color(obj,next,0);
}
inline void text_opacity_if_changed(lv_obj_t *obj,lv_opa_t opacity) {
  if(lv_obj_get_style_text_opa(obj,LV_PART_MAIN)!=opacity)lv_obj_set_style_text_opa(obj,opacity,0);
}
inline void image_opacity_if_changed(lv_obj_t *obj,lv_opa_t opacity) {
  if(lv_obj_get_style_image_opa(obj,LV_PART_MAIN)!=opacity)lv_obj_set_style_image_opa(obj,opacity,0);
}

inline void widget_border(lv_obj_t *obj, bool dimmed = false) {
  lv_obj_set_style_border_width(obj, 1, 0);
  lv_obj_set_style_border_color(obj, lv_color_hex(0x344C56), 0);
  // Match the inactive calendar's visible border (55 at overall opacity 178).
  lv_obj_set_style_border_opa(obj, dimmed ? 55 : 38, 0);
  lv_obj_set_style_border_post(obj, true, 0);
  lv_obj_set_style_shadow_width(obj, 10, 0);
  lv_obj_set_style_shadow_color(obj, lv_color_hex(0x000000), 0);
  lv_obj_set_style_shadow_opa(obj, dimmed ? 45 : 31, 0);
  lv_obj_set_style_shadow_ofs_y(obj, 3, 0);
}

inline void widget_surface(lv_obj_t *obj, int radius, bool dimmed = false) {
  lv_obj_set_style_radius(obj, radius, 0);
  lv_obj_set_style_bg_color(obj, lv_color_hex(SURFACE_COLOR), 0);
  lv_obj_set_style_bg_opa(obj, SURFACE_OPACITY, 0);
  lv_obj_set_style_clip_corner(obj, false, 0);
  widget_border(obj, dimmed);
}

inline lv_obj_t *panel(lv_obj_t *parent, uint32_t color, lv_opa_t opacity, int radius) {
  auto *obj = lv_obj_create(parent);
  lv_obj_remove_style_all(obj);
  lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
  set_bg_color(obj, lv_color_hex(color), 0);
  lv_obj_set_style_bg_opa(obj, opacity, 0);
  lv_obj_set_style_radius(obj, radius, 0);
  return obj;
}

inline lv_obj_t *detail_panel(lv_obj_t *parent, int x, int y, int width, int height, int radius) {
  const auto *theme = detail_theme(parent);
  auto *obj = panel(parent, SURFACE_COLOR, theme ? theme->surface_opacity : SURFACE_OPACITY, radius);
  lv_obj_set_pos(obj, x, y);
  lv_obj_set_size(obj, width, height);
  lv_obj_set_style_border_width(obj, 1, 0);
  lv_obj_set_style_border_color(obj, lv_color_hex(theme ? theme->foreground : 0x344C56), 0);
  lv_obj_set_style_border_opa(obj, 55, 0);
  lv_obj_set_style_border_post(obj, true, 0);
  return obj;
}

inline lv_obj_t *add_progress_fill(lv_obj_t *parent, int width, int height, int radius, uint32_t color, lv_opa_t opacity) {
  // The inset fill below has its own radius. Clipping the card's children
  // again is redundant: LVGL renders its top/bottom strips into ARGB layers
  // but its middle directly
  // into RGB565. Keep the progress tint on one render path instead.
  lv_obj_set_style_clip_corner(parent, false, 0);
  const int border = lv_obj_get_style_border_width(parent, LV_PART_MAIN);
  auto *mask = panel(parent, 0, LV_OPA_TRANSP, 0);
  // Keep the tint inside the border so progress cannot darken the outer edge.
  lv_obj_set_pos(mask, 0, 0);
  lv_obj_set_size(mask, 1, height - 2 * border);
  lv_obj_add_flag(mask, LV_OBJ_FLAG_HIDDEN);
  auto *fill = panel(mask, color, opacity, radius - border);
  lv_obj_set_size(fill, width - 2 * border, height - 2 * border);
  return mask;
}

template<typename FontType>
inline lv_obj_t *label(lv_obj_t *parent, FontType *font, const char *text, uint32_t color,
                       int x, int y, int width, lv_text_align_t align = LV_TEXT_ALIGN_CENTER) {
  auto *obj = lv_label_create(parent);
  lv_obj_remove_style_all(obj);
  lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_pos(obj, x, y);
  lv_obj_set_width(obj, width);
  lv_obj_set_height(obj, LV_SIZE_CONTENT);
  set_text_font(obj, font->get_lv_font(), 0);
  set_text_color(obj, lv_color_hex(color), 0);
  lv_obj_set_style_text_align(obj, align, 0);
  lv_label_set_text(obj, text);
  return obj;
}
}  // namespace esphome::habbit_runtime::page_ui
