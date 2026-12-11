import sys
import unittest
from pathlib import Path
from PIL import Image, ImageChops, ImageStat

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "firmware/components/habbit_rgb565"))
from encoding import encode_rgb565, fit_image


def decode(data, size):
    pixels = []
    for offset in range(0, len(data), 2):
        value = data[offset] | data[offset + 1] << 8
        pixels.append((round((value >> 11) * 255 / 31),
                       round(((value >> 5) & 63) * 255 / 63),
                       round((value & 31) * 255 / 31)))
    image = Image.new("RGB", size)
    image.putdata(pixels)
    return image


class RGB565EncodingTests(unittest.TestCase):
    def test_primary_colors_and_little_endian_storage(self):
        source = Image.new("RGB", (5, 1))
        source.putdata([(255, 0, 0), (0, 255, 0), (0, 0, 255), (0, 0, 0), (255, 255, 255)])
        self.assertEqual(encode_rgb565(source), bytes.fromhex("00f8 e007 1f00 0000 ffff"))

    def test_single_pixel_and_narrow_images(self):
        self.assertEqual(encode_rgb565(Image.new("RGB", (1, 1), (128, 128, 128))), bytes.fromhex("1084"))
        self.assertEqual(len(encode_rgb565(Image.new("RGB", (1, 17), (73, 118, 131)))), 34)

    def test_flat_color_keeps_average_brightness(self):
        source = Image.new("RGB", (128, 64), (73, 118, 131))
        result = decode(encode_rgb565(source), source.size)
        for actual, expected in zip(ImageStat.Stat(result).mean, (73, 118, 131)):
            # The preview rounds the ideal RGB565 levels to integer RGB888;
            # that adds up to half an 8-bit level of reconstruction error.
            self.assertLess(abs(actual - expected), 0.6)

    def test_diffusion_reduces_gradient_block_mean_error(self):
        source = Image.new("RGB", (512, 64))
        source.putdata([(x // 2, 118, 131) for y in range(64) for x in range(512)])
        baseline = bytearray()
        for r, g, b in list(source.convert("RGB").get_flattened_data()):
            value = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
            baseline.extend((value & 255, value >> 8))
        reference = source.resize((32, 4), Image.Resampling.BOX)
        def error(image):
            return sum(ImageStat.Stat(ImageChops.difference(reference,
                image.resize(reference.size, Image.Resampling.BOX))).rms)
        self.assertLess(error(decode(encode_rgb565(source), source.size)),
                        error(decode(baseline, source.size)) * 0.5)

    def test_center_crop_preserves_pixels_without_resizing(self):
        source = Image.new("RGB", (5, 3))
        source.putdata([(x, y, 0) for y in range(3) for x in range(5)])
        self.assertEqual(fit_image(source, (3, 3)).tobytes(),
                         source.crop((1, 0, 4, 3)).tobytes())


class AlphaImageTests(unittest.TestCase):
    def test_alpha_crop_and_bgra_encoding_preserve_transparency(self):
        source = Image.new('RGBA', (4, 2), (10, 20, 30, 0))
        source.putpixel((1, 0), (40, 50, 60, 128))
        prepared = fit_image(source, (2, 2), preserve_alpha=True)
        self.assertEqual(prepared.mode, 'RGBA')
        self.assertEqual(prepared.getpixel((0, 0)), (40, 50, 60, 128))
        self.assertEqual(prepared.tobytes('raw', 'BGRA')[:4], bytes((60, 50, 40, 128)))
        self.assertEqual(len(prepared.tobytes('raw', 'BGRA')), 2*2*4)
        self.assertEqual(prepared.getpixel((1, 1))[-1], 0)


if __name__ == "__main__":
    unittest.main()
