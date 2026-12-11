"""Validate the complete MDI vector bank and its editor name index."""
import io
import json
from pathlib import Path
import re
import struct
import unittest
import zlib
from fontTools.ttLib import TTFont

ROOT=Path(__file__).resolve().parents[1]
class MdiCatalogTests(unittest.TestCase):
    def test_lossless_vector_font_matches_editor_catalogue(self):
        names=json.loads((ROOT/'custom_components/habbit_desk_pro/mdi-icons.json').read_text(encoding='utf-8'))
        source=(ROOT/'firmware/components/habbit_runtime/mdi_icons.cpp').read_text(encoding='utf-8')
        packed=re.search(r'const uint8_t COMPRESSED\[\] = \{(.*?)\};',source,re.S)[1]
        raw=zlib.decompress(bytes.fromhex(''.join(re.findall(r'0x([0-9A-F]{2})',packed))))
        count=int(re.search(r'ICON_COUNT = (\d+)',source)[1]);offset=int(re.search(r'TTF_OFFSET = (\d+)',source)[1]);size=int(re.search(r'TTF_SIZE = (\d+)',source)[1])
        self.assertEqual(len(raw),int(re.search(r'RAW_SIZE = (\d+)',source)[1]));self.assertEqual(count,len(names))
        self.assertEqual(offset+size,len(raw));self.assertEqual(offset%4,0)
        font_data=raw[offset:];self.assertEqual(font_data,(ROOT/'firmware/assets/materialdesignicons-webfont.ttf').read_bytes())
        font=TTFont(io.BytesIO(font_data));cmap=font.getBestCmap();reconstructed={}
        for index in range(count):
            code,name_at,utf_at=struct.unpack_from('<3I',raw,index*12)
            self.assertTrue(count*12<=name_at<offset);self.assertTrue(count*12<=utf_at<offset)
            name=raw[name_at:raw.index(0,name_at,offset)].decode();glyph=raw[utf_at:raw.index(0,utf_at,offset)].decode()
            self.assertEqual(glyph,chr(code));self.assertEqual(name,'mdi:'+cmap[code]);reconstructed[name]=code
        self.assertEqual(reconstructed,names);self.assertEqual(list(reconstructed),sorted(names))
        self.assertIn('mdi:led-strip-variant',reconstructed)
        glyph=font['glyf'][cmap[reconstructed['mdi:led-strip-variant']]]
        self.assertGreater(glyph.numberOfContours,0)
        font.close()
