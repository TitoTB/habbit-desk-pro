// Generated MDI vector catalogue. Source font: Apache 2.0; renderer: LVGL Tiny TTF.
#pragma once
#include <cstdint>
#include <string>
#include "esphome/components/lvgl/lvgl_esphome.h"
namespace esphome::habbit_runtime {
struct MdiIcon { const char *name; const char *glyph; uint32_t codepoint; };
struct MdiGlyphMetrics { int width, offset_x; };
class MdiFont {
 public:
  explicit MdiFont(lv_font_t *font): font_(font) {}
  const lv_font_t *get_lv_font() const { return font_; }
  const MdiGlyphMetrics *find_glyph(uint32_t codepoint) const {
    lv_font_glyph_dsc_t dsc{};
    if(!lv_font_get_glyph_dsc(font_, &dsc, codepoint, 0))return nullptr;
    metrics_={static_cast<int>(dsc.box_w),dsc.ofs_x};return &metrics_;
  }
 private:
  lv_font_t *font_;
  mutable MdiGlyphMetrics metrics_{};
};
const MdiIcon *find_mdi_icon(const std::string &name);
MdiFont *load_mdi_font(uint16_t size=36);
}
