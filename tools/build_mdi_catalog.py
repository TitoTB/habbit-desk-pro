"""Embed the complete MDI vector font and name index for native-size LVGL rendering."""
import json
import struct
import zlib
from pathlib import Path
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parents[1]
font_path = ROOT / 'firmware/assets/materialdesignicons-webfont.ttf'
font = TTFont(font_path)
icons = dict(sorted(('mdi:' + name, code) for code, name in font.getBestCmap().items()))
(ROOT / 'custom_components/habbit_desk_pro/mdi-icons.json').write_text(json.dumps(icons, separators=(',', ':')), encoding='utf-8')
(ROOT / 'firmware/assets/mdi-glyphs.yaml').write_text('\n'.join('- "\\U%08X"' % code for code in sorted(icons.values())) + '\n', encoding='utf-8')
header = '''// Generated MDI vector catalogue. Source font: Apache 2.0; renderer: LVGL Tiny TTF.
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
'''
(ROOT / 'firmware/components/habbit_runtime/mdi_icons.h').write_text(header, encoding='utf-8')
record_size = 12
body = bytearray(record_size * len(icons))
for index, (name, code) in enumerate(icons.items()):
    name_offset = len(body);body.extend(name.encode() + b'\0')
    utf_offset = len(body);body.extend(chr(code).encode() + b'\0')
    struct.pack_into('<3I', body, index * record_size, code, name_offset, utf_offset)
while len(body) % 4:body.append(0)
ttf_offset = len(body)
ttf_data = font_path.read_bytes();body.extend(ttf_data)
compressed = zlib.compress(body, 9)
assert zlib.decompress(compressed) == body
rows = [', '.join(f'0x{value:02X}' for value in compressed[i:i+24]) for i in range(0, len(compressed), 24)]
implementation = '''// Generated MDI vector bank; font data and names decompressed once into PSRAM.
#include "mdi_icons.h"
#include "esp_heap_caps.h"
#include "miniz.h"
#include "src/libs/tiny_ttf/lv_tiny_ttf.h"
#include <algorithm>
#include <cstring>
#include <map>
#include <new>
namespace esphome::habbit_runtime {
namespace {
MdiIcon *icon_table=nullptr;
uint8_t *font_data=nullptr;
std::map<uint16_t,MdiFont *> fonts;
constexpr size_t ICON_COUNT = %d;
constexpr size_t RAW_SIZE = %d;
constexpr size_t TTF_OFFSET = %d;
constexpr size_t TTF_SIZE = %d;
const uint8_t COMPRESSED[] = {
%s
};
bool load_bank() {
  if(icon_table)return true;
  auto *raw=static_cast<uint8_t *>(heap_caps_malloc(RAW_SIZE,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  auto *table=static_cast<MdiIcon *>(heap_caps_malloc(ICON_COUNT*sizeof(MdiIcon),MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  auto *state=static_cast<tinfl_decompressor *>(heap_caps_malloc(sizeof(tinfl_decompressor),MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if(!raw || !table || !state){heap_caps_free(raw);heap_caps_free(table);heap_caps_free(state);return false;}
  tinfl_init(state);size_t input_size=sizeof(COMPRESSED),output_size=RAW_SIZE;
  const auto status=tinfl_decompress(state,COMPRESSED,&input_size,raw,raw,&output_size,TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
  heap_caps_free(state);
  if(status!=TINFL_STATUS_DONE || output_size!=RAW_SIZE){heap_caps_free(raw);heap_caps_free(table);return false;}
  for(size_t i=0;i<ICON_COUNT;++i){
    uint32_t record[3];std::memcpy(record,raw+i*sizeof(record),sizeof(record));
    new (&table[i]) MdiIcon{reinterpret_cast<const char *>(raw+record[1]),reinterpret_cast<const char *>(raw+record[2]),record[0]};
  }
  icon_table=table;font_data=raw+TTF_OFFSET;return true;
}
}
MdiFont *load_mdi_font(uint16_t size) {
  if(size<1 || size>300 || !load_bank())return nullptr;
  const auto cached=fonts.find(size);if(cached!=fonts.end())return cached->second;
  // The cache counts glyphs, not bytes: keep large icons bounded in PSRAM.
  auto *font=lv_tiny_ttf_create_data_ex(font_data,TTF_SIZE,size,LV_FONT_KERNING_NONE,size>64?16:64);
  if(!font)return nullptr;
  auto *result=new(std::nothrow) MdiFont(font);
  if(!result){lv_tiny_ttf_destroy(font);return nullptr;}
  fonts[size]=result;return result;
}
const MdiIcon *find_mdi_icon(const std::string &name) {
  if(!icon_table)return nullptr;
  auto *end=icon_table+ICON_COUNT;
  auto *it=std::lower_bound(icon_table,end,name,[](const MdiIcon &icon,const std::string &key){return icon.name<key;});
  return it!=end && name==it->name?it:nullptr;
}
}
''' % (len(icons),len(body),ttf_offset,len(ttf_data),',\n'.join(rows))
(ROOT / 'firmware/components/habbit_runtime/mdi_icons.cpp').write_text(implementation, encoding='utf-8')
print(f'Vector MDI bank: {len(compressed)} bytes; decoded: {len(body)} bytes; {len(icons)} icons')
