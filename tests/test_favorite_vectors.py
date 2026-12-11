"""Check the full Google icon subset and its native-size box geometry."""
import importlib.util
import io
from pathlib import Path
import re
import unittest
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('favorite_vectors', ROOT/'tools/build_favorite_vectors.py')
builder = importlib.util.module_from_spec(spec)
spec.loader.exec_module(builder)


class FavoriteVectorTests(unittest.TestCase):
    def test_embedded_font_retains_all_original_icons(self):
        source = (ROOT/'firmware/components/habbit_runtime/favorite_vectors.cpp').read_text(encoding='utf-8')
        packed = re.search(r'FONT_DATA\[\] = \{(.*?)\};', source, re.S)[1]
        data = bytes.fromhex(''.join(re.findall(r'0x([0-9A-F]{2})', packed)))
        self.assertEqual(data, builder.build_font())
        with TTFont(io.BytesIO(data)) as font, TTFont(ROOT/'firmware/assets/Favorites-Symbols-Outlined.ttf') as original:
            self.assertEqual(font.getBestCmap(), original.getBestCmap())
            self.assertEqual(set(font.getBestCmap()), set(builder.POINTS))
            for name in font.getBestCmap().values():
                self.assertEqual(font['glyf'][name].numberOfContours, original['glyf'][name].numberOfContours)

    def test_actual_ink_fits_the_same_square_without_stretching(self):
        with TTFont(io.BytesIO(builder.build_font())) as font, TTFont(ROOT/'firmware/assets/Favorites-Symbols-Outlined.ttf') as original:
            em = font['head'].unitsPerEm
            self.assertEqual((font['hhea'].ascent, font['hhea'].descent, font['hhea'].lineGap), (em, 0, 0))
            for name in font.getBestCmap().values():
                glyph, old = font['glyf'][name], original['glyf'][name]
                width, height = glyph.xMax-glyph.xMin, glyph.yMax-glyph.yMin
                self.assertEqual(max(width,height), em)
                self.assertAlmostEqual(width/height, (old.xMax-old.xMin)/(old.yMax-old.yMin), delta=.002)
                self.assertAlmostEqual((glyph.xMax+glyph.xMin)/2, em/2, delta=1)
                self.assertAlmostEqual((glyph.yMax+glyph.yMin)/2, em/2, delta=1)
                self.assertEqual(font['hmtx'][name][0], em)
