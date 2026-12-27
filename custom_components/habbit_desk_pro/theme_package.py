"""Read a portable theme without extracting files to disk."""

import base64
import binascii
import hashlib
import io
import json
import re
import struct
import zipfile
import zlib

MAX_PACKAGE = 2 * 1024 * 1024
MAX_ENCODED = 4 * ((MAX_PACKAGE + 2) // 3)
ASSETS = {"background": ("image/jpeg", (1280, 720)), "preview": ("image/jpeg", (640, 360)),
          "mascot_primary": ("image/png", (384, 384)), "mascot_secondary": ("image/png", (384, 384))}
COLORS = {
    "clock": {"foreground"}, "header": {"foreground", "background", "background_opacity"},
    "badges": {"foreground", "background", "background_opacity"},
    "widgets": {"foreground", "background", "background_opacity", "progress"},
    "progress_cards": {"background_opacity", "fill_opacity"},
    "devices": {"active_foreground"}, "screensaver": {"foreground"},
    "favorites": {"foreground", "inactive_opacity"},
}
FONTS = {"outfit", "figtree", "space_grotesk", "rajdhani"}
PROJECTION_FRAMES = ("mascot_frame_1", "mascot_frame_2", "mascot_frame_3")


def image_size(data, mime, *, allow_indexed=False):
    """Check the raster header before assets are handed to the browser decoder."""
    if mime == "image/png":
        if (len(data) >= 33 and data[:16] == b"\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR"
                and (data[24:26] == b"\x08\x06"
                     or allow_indexed and data[24] in (1, 2, 4, 8) and data[25] == 3)):
            return struct.unpack_from(">II", data, 16)
    elif data.startswith(b"\xff\xd8") and data.endswith(b"\xff\xd9"):
        offset = 2
        while offset + 4 <= len(data) and data[offset] == 255:
            marker = data[offset + 1]
            length = int.from_bytes(data[offset + 2:offset + 4], "big")
            if length < 2 or offset + 2 + length > len(data):
                break
            if marker == 192 and length >= 8:
                height, width = struct.unpack_from(">HH", data, offset + 5)
                return width, height
            if marker in (218, 217):
                break
            offset += 2 + length
    raise ValueError("El formato de una de las imágenes no es compatible.")


def _mascot_bounds(bounds):
    if not isinstance(bounds, dict) or set(bounds) != {"x", "y", "width", "height"}:
        raise ValueError("Faltan las dimensiones de la máscara del fundido.")
    x, y, width, height = (bounds[key] for key in ("x", "y", "width", "height"))
    if (any(type(value) is not int for value in (x, y, width, height))
            or x < 0 or y < 0 or width <= 0 or height <= 0
            or x + width > 384 or y + height > 384):
        raise ValueError("La máscara del fundido queda fuera de la mascota.")
    return x, y, width, height


def mascot_overlay(mascot):
    """Return the bounds of a localized overlay, or None for two full poses."""
    if not isinstance(mascot, dict) or mascot.get("animation") not in ("crossfade", "projection"):
        return None
    return _mascot_bounds(mascot.get("overlay"))


def validate_appearance(appearance, assets):
    if not isinstance(appearance, dict) or set(appearance) - (COLORS.keys() | {"background", "mascot", "typography"}):
        raise ValueError("El manifiesto contiene ajustes visuales desconocidos.")
    if "background" in appearance and (appearance["background"] != "background" or "background" not in assets):
        raise ValueError("Falta la imagen de fondo indicada.")
    if "mascot" in appearance:
        mascot = appearance["mascot"]
        keys = {"primary", "secondary"}
        overlay = mascot_overlay(mascot)
        if overlay:
            keys |= {"animation", "overlay"}
        if overlay and mascot["animation"] == "projection":
            keys.add("frame_bounds")
            _mascot_bounds(mascot.get("frame_bounds"))
            if not set(PROJECTION_FRAMES) <= assets.keys():
                raise ValueError("Faltan los fotogramas de la proyección.")
        elif set(PROJECTION_FRAMES) & assets.keys():
            raise ValueError("Los fotogramas requieren una animación de proyección.")
        if (not isinstance(mascot, dict) or set(mascot) != keys
                or mascot["primary"] != "mascot_primary" or mascot["secondary"] != "mascot_secondary"
                or not {"mascot_primary", "mascot_secondary"} <= assets.keys()):
            raise ValueError("La mascota debe incluir las dos poses.")
        if overlay and appearance.get("background") != "background":
            raise ValueError("El tema con fundido debe incluir un fondo.")
    if "typography" in appearance:
        font = appearance["typography"]
        if (not isinstance(font, dict) or set(font) != {"source", "family"}
                or font["source"] != "built_in" or font["family"] not in FONTS):
            raise ValueError("La tipografía indicada no está disponible.")
    for section, allowed in COLORS.items():
        values = appearance.get(section, {})
        if not isinstance(values, dict) or set(values) - allowed:
            raise ValueError("El manifiesto contiene colores o estilos desconocidos.")
        if section == "progress_cards" and section in appearance and set(values) != allowed:
            raise ValueError("Indica la opacidad del fondo y del avance de los widgets con progreso.")
        for key, value in values.items():
            if key.endswith("_opacity"):
                valid = type(value) in (float, int) and 0 <= value <= 1
            else:
                valid = isinstance(value, str) and re.fullmatch(r"#[\dA-Fa-f]{6}", value)
            if not valid:
                raise ValueError("El tema contiene un color u opacidad incompatible.")


def read_package(encoded):
    """Return only validated manifest data and server-generated image URLs."""
    if len(encoded) > MAX_ENCODED:
        raise ValueError("El archivo supera el límite de 2 MB.")
    try:
        raw = base64.b64decode(encoded, validate=True)
        if len(raw) > MAX_PACKAGE:
            raise ValueError("El archivo supera el límite de 2 MB.")
        with zipfile.ZipFile(io.BytesIO(raw)) as archive:
            entries = archive.infolist()
            sizes = {entry.filename: entry.file_size for entry in entries}
            if (len(entries) != len(sizes) or len(entries) > 1 + len(ASSETS) + len(PROJECTION_FRAMES)
                    or not 1 <= sizes.get("manifest.json", 0) <= 8192
                    or sum(sizes.values()) > MAX_PACKAGE
                    or any(entry.compress_type not in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED) or entry.flag_bits & 1
                           for entry in entries)):
                raise ValueError("El paquete contiene archivos incompatibles o demasiado grandes.")
            manifest = json.loads(archive.read("manifest.json"))
            if (not isinstance(manifest, dict) or manifest.get("format") != "habbit-theme"
                    or manifest.get("format_version") != 1 or manifest.get("target") != {"width": 1280, "height": 720}):
                raise ValueError("El formato del tema no es compatible con la Tab5.")
            for key, expression in {"id": r"[a-z0-9][a-z0-9_-]{0,47}", "version": r"[0-9]+\.[0-9]+\.[0-9]+"}.items():
                if not isinstance(manifest.get(key), str) or not re.fullmatch(expression, manifest[key]):
                    raise ValueError("El identificador o la versión del tema no son válidos.")
            name, assets = manifest.get("name"), manifest.get("assets")
            if (not isinstance(name, str) or not 1 <= len(name.strip()) <= 60
                    or not isinstance(assets, dict) or set(assets) - (ASSETS.keys() | set(PROJECTION_FRAMES))):
                raise ValueError("El nombre o los recursos del tema no son válidos.")
            appearance = manifest.get("appearance")
            validate_appearance(appearance, assets)
            if "progress_fill_scale" in manifest:
                scale = manifest["progress_fill_scale"]
                if type(scale) not in (int, float) or not 0 <= scale <= 1 or "progress_cards" not in appearance:
                    raise ValueError("El multiplicador del avance de los widgets no es válido.")
                appearance["progress_cards"]["fill_scale"] = scale
            mascot = appearance.get("mascot")
            overlay = mascot_overlay(mascot)
            projection = overlay and mascot["animation"] == "projection"
            frame_size = _mascot_bounds(mascot["frame_bounds"])[2:] if projection else None
            if "preview" in manifest and (manifest["preview"] != "preview" or "preview" not in assets):
                raise ValueError("Falta la miniatura indicada.")
            images = {}
            paths = {"manifest.json"}
            for key, spec in assets.items():
                if key in PROJECTION_FRAMES:
                    if not projection:
                        raise ValueError("Los fotogramas requieren una animación de proyección.")
                    mime, dims = "image/png", frame_size
                else:
                    mime, dims = ASSETS[key]
                if not isinstance(spec, dict):
                    raise ValueError("La descripción de una imagen no es válida.")
                if key == "background" and overlay and spec.get("media_type") == "image/png":
                    mime = "image/png"
                if key == "mascot_secondary" and overlay:
                    dims = overlay[2:]
                path = spec.get("path")
                extension = "png" if mime == "image/png" else "jpg"
                if (not isinstance(path, str) or not re.fullmatch(rf"assets/[a-z0-9_-]+\.{extension}", path)
                        or not sizes.get(path) or path in paths or spec.get("media_type") != mime
                        or (spec.get("width"), spec.get("height")) != dims):
                    raise ValueError("La ruta o las dimensiones de una imagen no son válidas.")
                paths.add(path)
                data = archive.read(path)
                if (hashlib.sha256(data).hexdigest() != spec.get("sha256")
                        or image_size(data, mime, allow_indexed=bool(projection) or key == "background" and bool(overlay)) != dims):
                    raise ValueError("Una imagen del tema está dañada o tiene un tamaño incorrecto.")
                images[key] = f"data:{mime};base64,{base64.b64encode(data).decode('ascii')}"
            if sizes.keys() != paths:
                raise ValueError("El paquete incluye archivos sin declarar.")
    except (binascii.Error, zipfile.BadZipFile, UnicodeError, json.JSONDecodeError, zlib.error, RecursionError, TypeError) as error:
        raise ValueError("El archivo no es un tema Habbit Desk PRO válido.") from error
    return {"id": manifest["id"], "name": name.strip(), "version": manifest["version"],
            "appearance": appearance, "images": images}
