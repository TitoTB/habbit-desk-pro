"""Check real glyph coverage, including each configured fallback font."""
from pathlib import Path
import unittest
import re
import yaml
import esphome_glyphsets
from fontTools.ttLib import TTFont

ROOT=Path(__file__).resolve().parents[1]
REQUIRED=set(" []¿?¡!#%'()+,-—_./:µ³°ªº0123456789ABCDEFGHIJKLMNÑOPQRSTUVWYZabcdefghijklmnñopqrstuvwxyzáéíóúÁÉÍÓÚäëïöü\\")
class TextGlyphsTests(unittest.TestCase):
    def fonts(self):
        source=(ROOT/'firmware/packages/common.yaml').read_text(encoding='utf-8')
        return yaml.safe_load('font:\n'+source.split('\nfont:\n',1)[1].split('\nlvgl:',1)[0])['font']

    def test_text_fonts_include_and_can_draw_requested_characters(self):
        fonts=self.fonts()
        symbols_or_numbers={'weather_icon_font','forecast_icon_font','large_icon_font','all_mdi_icons','header_icon_font','pairing_ip_font','forecast_temperature_font'}
        ids={font['id'] for font in fonts if font['id'] not in symbols_or_numbers and not font['id'].startswith('desk_clock_')}
        self.assertIn('small_text_font',ids)
        for config in fonts:
            if config['id'] not in ids:continue
            declared=''.join(config.get('glyphs',[]))
            with self.subTest(font=config['id'],check='duplicate glyphs'):
                self.assertEqual(len(declared),len(set(declared)))
            selected=set(declared)
            for name in config.get('glyphsets',[]):selected.update(map(chr,esphome_glyphsets.unicodes_per_glyphset(name)))
            with TTFont(ROOT/'firmware'/config['file']) as font:cmap=font.getBestCmap()
            available={char for char in selected if ord(char) in cmap}
            for extra in config.get('extras',[]):
                with TTFont(ROOT/'firmware'/extra['file']) as font:cmap=font.getBestCmap()
                available.update(char for char in ''.join(extra['glyphs']) if ord(char) in cmap)
            with self.subTest(font=config['id']):self.assertFalse(REQUIRED-available,repr(REQUIRED-available))

    def test_default_and_runtime_text_use_audited_fonts(self):
        source=(ROOT/'firmware/packages/common.yaml').read_text(encoding='utf-8')
        default=re.search(r'^  default_font: (\S+)',source,re.M).group(1)
        config=next(font for font in self.fonts() if font['id']==default)
        self.assertIn('GF_Latin_Kernel',config.get('glyphsets',[]))
        for path in (ROOT/'firmware/components/habbit_runtime').glob('*.cpp'):
            with self.subTest(file=path.name):
                self.assertIsNone(re.search(r'&lv_font_montserrat_\d+',path.read_text(encoding='utf-8')),
                                  'Builtin LVGL text fonts bypass the checked accent coverage')
