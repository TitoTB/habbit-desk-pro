"""Prepare the pixel buffer expected by the Tab5 theme firmware."""

import base64
import hashlib
import io
from pathlib import Path
import struct

from PIL import Image

from .theme_package import PROJECTION_FRAMES, _mascot_bounds, mascot_overlay

CHUNK_SIZE = 4096
LOCAL_THEME_LIMIT = 144 * 1024
FONTS = ("outfit", "figtree", "space_grotesk", "rajdhani")
MASCOTS = {
    "habbit_avocado": ("desk-active.png", "desk-idle.png"),
    "homie": ("preview/homie-active.png", "preview/homie-idle.png"),
}
FRONTEND = Path(__file__).with_name("frontend")
STYLE = (
    ("clock", "foreground", "#F1F5F9"),
    ("header", "foreground", "#F1F5F9"), ("header", "background", "#121B24"),
    ("header", "background_opacity", .2),
    ("badges", "foreground", "#F1F5F9"), ("badges", "background", "#121B24"),
    ("badges", "background_opacity", .2),
    ("widgets", "foreground", "#FFFFFF"), ("widgets", "background", "#121B24"),
    ("widgets", "background_opacity", .2), ("widgets", "progress", "#253E48"),
    ("favorites", "foreground", "#FFFFFF"), ("favorites", "inactive_opacity", 115 / 255),
)


def customize_theme(theme, overrides):
    """Derive a device theme from its imported version and independent overrides."""
    if not overrides:
        return theme
    appearance = dict(theme["appearance"])
    images = dict(theme["images"])
    if font := overrides.get("font"):
        appearance["typography"] = {"source": "built_in", "family": font}
    if mascot := overrides.get("mascot"):
        appearance["mascot"] = {"primary": "mascot_primary", "secondary": "mascot_secondary"}
        for key, path in zip(appearance["mascot"].values(), MASCOTS[mascot]):
            with Image.open(FRONTEND / path) as image, io.BytesIO() as output:
                pose = image.convert("RGBA").resize((384, 384), Image.Resampling.LANCZOS)
                pose.save(output, "PNG")
                images[key] = "data:image/png;base64," + base64.b64encode(output.getvalue()).decode("ascii")
    return {**theme, "appearance": appearance, "images": images, "overrides": overrides}


def _read_image(theme, name, size):
    source = theme["images"][name].partition(",")[2]
    with Image.open(io.BytesIO(base64.b64decode(source, validate=True))) as image:
        if image.size != size:
            raise ValueError("Las dimensiones de las imágenes no coinciden con la Tab5.")
        return image.convert("RGBA" if name.startswith("mascot_") else "RGB")


def _wallpaper_rgb565(image):
    """Encode the wallpaper with ordered dithering on the RGB565 grid."""
    matrix = ((0, 8, 2, 10), (12, 4, 14, 6), (3, 11, 1, 9), (15, 7, 13, 5))
    levels = (31, 63, 31)
    tables = [
        [[min(level, (value * level * 16 + bias * 255) // (255 * 16))
          for value in range(256)] for level in levels]
        for bias in range(16)
    ]
    width, height = image.size
    data = image.tobytes()
    pixels = bytearray(width * height * 2)
    for y in range(height):
        row = matrix[y % 4]
        for x in range(width):
            red, green, blue = tables[row[x % 4]]
            index = y * width + x
            start = index * 3
            rgb = (red[data[start]] << 11) | (green[data[start + 1]] << 5) | blue[data[start + 2]]
            pixels[index * 2] = rgb & 255
            pixels[index * 2 + 1] = rgb >> 8
    return pixels


def _theme_style(appearance):
    style = []
    for group, key, fallback in STYLE:
        value = appearance.get(group, {}).get(key, fallback)
        style.append(round(value * 255) if key.endswith("opacity") else int(value[1:], 16))
    style.append(FONTS.index(appearance.get("typography", {}).get("family", "outfit")))
    return struct.pack("<14I", *style)


def _crossfade_bytes(theme, style, bounds):
    appearance = theme["appearance"]
    mascot = appearance["mascot"]
    assets = theme["images"]
    background, base, overlay = (
        base64.b64decode(assets[name].partition(",")[2], validate=True)
        for name in (appearance["background"], mascot["primary"], mascot["secondary"])
    )
    overlay = struct.pack("<4H", *bounds) + overlay
    sizes = struct.pack("<3I", len(background), len(base), len(overlay))
    payload = b"".join((b"HT03", style, sizes, background, base, overlay))
    if len(payload) > LOCAL_THEME_LIMIT:
        raise ValueError("El tema no cabe en el almacenamiento reservado de esta Tab5.")
    return payload


def make_payload(theme, on_device=False, progress_cards=False, screen_colors=False, progress_scale=False):
    """Keep the original RAM protocol available for the first local firmware."""
    appearance = theme["appearance"]
    if "background" not in appearance or "mascot" not in appearance:
        raise ValueError("El firmware requiere un fondo y las dos poses de la mascota.")
    mascot = appearance["mascot"]
    projection = mascot.get("animation") == "projection"
    style = _theme_style(appearance)
    if projection and appearance.get("typography", {}).get("family") == "space_grotesk":
        # HT06 uses the firmware's metallic Space Grotesk clock. Keep the
        # reserved clock fields equal to the locally installed Star Wars record.
        style = bytes(4) + style[4:-4] + bytes(4)
    bounds = mascot_overlay(mascot)
    if bounds:
        if not on_device:
            raise ValueError("El firmware de esta Tab5 debe admitir temas guardados con fundido.")
        payload = _crossfade_bytes(theme, style, bounds)
    else:
        wallpaper = _read_image(theme, appearance["background"], (1280, 720))
        poses = tuple(_read_image(theme, mascot[pose], (384, 384)) for pose in ("primary", "secondary"))
        if theme.get("overrides", {}).get("mascot") == "homie":
            smaller_poses = []
            for pose in poses:
                size = round(pose.width * 0.8)
                offset = (pose.width - size) // 2
                canvas = Image.new("RGBA", pose.size)
                canvas.paste(pose.resize((size, size), Image.Resampling.LANCZOS), (offset, offset))
                smaller_poses.append(canvas)
            poses = tuple(smaller_poses)
        if on_device:
            payload = _persistent_bytes(theme, style, wallpaper, poses)
        else:
            payload = b"".join((style, _wallpaper_rgb565(wallpaper), *(pose.tobytes("raw", "BGRA") for pose in poses)))
    if on_device and (progress_cards or projection) and (cards := appearance.get("progress_cards")):
        if progress_scale and "fill_scale" in cards:
            payload = b"HT07" + bytes([round(cards["fill_scale"] * 100)]) + payload
        else:
            opacities = bytes(round(cards[key] * 255) for key in ("background_opacity", "fill_opacity"))
            payload = b"HT04" + opacities + payload
    if on_device and (screen_colors or projection):
        active = appearance.get("devices", {}).get("active_foreground")
        idle = appearance.get("screensaver", {}).get("foreground")
        if active is not None or idle is not None:
            colors = (int(value[1:], 16) if value is not None else 0xFFFFFFFF for value in (active, idle))
            payload = b"HT05" + struct.pack("<2I", *colors) + payload
    if projection:
        frames = [base64.b64decode(theme["images"][key].partition(",")[2], validate=True)
                  for key in PROJECTION_FRAMES]
        payload = (b"HT06" + struct.pack("<4H3I", *_mascot_bounds(mascot["frame_bounds"]), *map(len, frames))
                   + b"".join(frames) + payload)
    if on_device and len(payload) > LOCAL_THEME_LIMIT:
        raise ValueError("El tema no cabe en el almacenamiento reservado de esta Tab5.")
    return hashlib.sha256(payload).hexdigest(), payload


def _persistent_bytes(theme, style, wallpaper, poses):
    def encode_poses(colors):
        sprites = []
        for pose in poses:
            with io.BytesIO() as output:
                pose.quantize(colors=colors, method=Image.Quantize.FASTOCTREE).save(output, "PNG", optimize=True)
                sprites.append(output.getvalue())
        return sprites

    def pack(background):
        sizes = struct.pack("<3I", len(background), *(len(pose) for pose in sprites))
        return b"".join((b"HT01", style, sizes, background, *sprites))

    source = theme["images"][theme["appearance"]["background"]].partition(",")[2]
    background = base64.b64decode(source, validate=True)
    jpeg_source = background.startswith(b"\xff\xd8")
    sprites = encode_poses(256)
    customized = bool(theme.get("overrides", {}).get("mascot"))
    limit = LOCAL_THEME_LIMIT - (18 if customized else 0)
    if jpeg_source:
        original = pack(background)
        if len(original) <= limit:
            return original
    if customized and jpeg_source:
        for colors in (192, 128, 96):
            sprites = encode_poses(colors)
            original = pack(background)
            if len(original) <= limit:
                return original
        sprites = encode_poses(256)
    # HT01 always invokes the JPEG decoder. A theme with a crossfade can use
    # PNG for its wallpaper, so changing to two full poses must transcode it.
    qualities = (98, 96, 93, 90, 87, 81, 75, 69) if not jpeg_source else (87, 81, 75, 69)
    for quality in qualities:
        with io.BytesIO() as output:
            settings = {"subsampling": 0} if not jpeg_source else {}
            wallpaper.save(output, "JPEG", quality=quality, optimize=True, **settings)
            payload = pack(output.getvalue())
        if len(payload) <= limit:
            return payload
    raise ValueError("El tema no cabe en el almacenamiento reservado de esta Tab5.")
