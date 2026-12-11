"""Opaque little-endian RGB565; no processing runs on the device."""
import math
from PIL import Image


def fit_image(image, size, preserve_alpha=False):
    image = image.convert("RGBA" if preserve_alpha else "RGB")
    width, height = size
    scale = max(width / image.width, height / image.height)
    if scale != 1:
        image = image.resize((math.ceil(image.width * scale), math.ceil(image.height * scale)), Image.Resampling.LANCZOS)
    left, top = (image.width - width) // 2, (image.height - height) // 2
    return image.crop((left, top, left + width, top + height))


def encode_rgb565(image):
    """Serpentine Floyd–Steinberg diffusion on the actual 5/6/5 channel grid."""
    image = image.convert("RGB")
    width, height = image.size
    pixels = image.load()
    output = bytearray(width * height * 2)
    current = [[0.0] * (width + 2) for _ in range(3)]
    levels = (31, 63, 31)
    for y in range(height):
        following = [[0.0] * (width + 2) for _ in range(3)]
        step = 1 if y % 2 == 0 else -1
        columns = range(width) if step == 1 else range(width - 1, -1, -1)
        for x in columns:
            quantized = [0, 0, 0]
            for channel, maximum in enumerate(levels):
                value = min(255.0, max(0.0, pixels[x, y][channel] + current[channel][x + 1]))
                code = int(value * maximum / 255 + 0.5)
                quantized[channel] = code
                error = value - code * 255 / maximum
                current[channel][x + 1 + step] += error * (7 / 16)
                following[channel][x + 1 - step] += error * (3 / 16)
                following[channel][x + 1] += error * (5 / 16)
                following[channel][x + 1 + step] += error * (1 / 16)
            packed = (quantized[0] << 11) | (quantized[1] << 5) | quantized[2]
            offset = (y * width + x) * 2
            output[offset] = packed & 255
            output[offset + 1] = packed >> 8
        current = following
    return output
