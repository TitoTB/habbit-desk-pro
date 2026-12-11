"""Package the Tab5 wallpaper material and shared artwork for the HA preview."""

from importlib.util import module_from_spec, spec_from_file_location
from pathlib import Path
from shutil import copyfile

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "firmware/assets"
OUTPUT = ROOT / "custom_components/habbit_desk_pro/frontend/preview"
SPEC = spec_from_file_location("habbit_encoding", ROOT / "firmware/components/habbit_rgb565/encoding.py")
encoding = module_from_spec(SPEC)
SPEC.loader.exec_module(encoding)


def rgb565_image(image):
    packed = encoding.encode_rgb565(image)
    rgb = bytearray(image.width * image.height * 3)
    for offset in range(0, len(packed), 2):
        word = packed[offset] | packed[offset + 1] << 8
        red, green, blue = word >> 11, (word >> 5) & 63, word & 31
        index = offset // 2 * 3
        rgb[index:index + 3] = ((red << 3) | (red >> 2), (green << 2) | (green >> 4), (blue << 3) | (blue >> 2))
    return Image.frombytes("RGB", image.size, bytes(rgb))


def build_printer_artwork():
    # Normalize the supplied transparent illustration once, at build time.
    # The firmware's A8 image and HA preview share these exact bounds.
    with Image.open(ASSETS / "printer-detail-source.png") as source:
        printer = source.convert("RGBA").crop((104, 10, 920, 1014))
        printer = printer.resize((280, 345), Image.Resampling.LANCZOS)
    printer.save(ASSETS / "printer-detail.png", optimize=True)
    OUTPUT.mkdir(parents=True, exist_ok=True)
    copyfile(ASSETS / "printer-detail.png", OUTPUT / "printer-detail.png")


def main():
    OUTPUT.mkdir(parents=True, exist_ok=True)
    build_printer_artwork()
    with Image.open(ASSETS / "main-background-v2.jpg") as source:
        wallpaper = encoding.fit_image(source, (1280, 720))
    rgb565_image(wallpaper).save(OUTPUT / "wallpaper.png", optimize=True)
    for filename in (
        "favorite-light.svg", "favorite-cover.svg", "favorite-printer.svg", "favorite-heat.svg",
        "favorite-fan.svg", "homeassistant.svg", "Weather-Symbols-Rounded.ttf", "Material-Symbols-LICENSE.txt",
        "Badge-Outfit-Medium.ttf", "Badge-SpaceGrotesk-Medium.ttf", "Badge-Figtree-Regular.ttf",
        "Badge-Rajdhani-Medium.ttf", "Roboto.ttf", "Roboto-Bold.ttf", "Roboto-OFL.txt",
        "printer-detail.png", "outfit-OFL.txt", "figtree-OFL.txt",
        "spacegrotesk-OFL.txt", "rajdhani-OFL.txt", "Home-Assistant-NOTICE.txt",
    ):
        copyfile(ASSETS / filename, OUTPUT / filename)


if __name__ == "__main__":
    main()
