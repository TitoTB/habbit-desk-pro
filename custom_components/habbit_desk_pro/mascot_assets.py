"""Serve only the two poses selected in the Tab5's active design."""

import base64
from functools import lru_cache
import hashlib
from pathlib import Path

from homeassistant.exceptions import HomeAssistantError

from . import editor, layout

CHUNK_SIZE = 4096
MAX_PACK_SIZE = 512 * 1024
ASSETS = Path(__file__).with_name("mascots")
MASCOTS = layout.CHOICES["clock_area"]["mascot"]


@lru_cache(maxsize=len(MASCOTS))
def load_pack(mascot):
    with (ASSETS / f"{mascot}.bgra.zlib").open("rb") as stream:
        data = stream.read(MAX_PACK_SIZE + 1)
    if not 0 < len(data) <= MAX_PACK_SIZE:
        raise HomeAssistantError("El recurso de la mascota supera el tamaño admitido por la Tab5.")
    return data, hashlib.sha256(data).hexdigest()


async def async_mascot_chunk(hass, node, mascot, offset, expected_hash):
    screen, current = editor.select_screen(hass, node)
    store, _ = hass.data[editor.DOMAIN]
    payload = editor.stored_payload(await store.async_load() or {}, screen.action, current)
    selected = (layout.parse(payload).get("clock_area") or {}).get("mascot", "habbit_avocado") if payload else None
    if mascot not in MASCOTS or mascot != selected:
        raise HomeAssistantError("La mascota no está seleccionada en el diseño activo de esta Tab5.")
    try:
        data, digest = await hass.async_add_executor_job(load_pack, mascot)
    except OSError as error:
        raise HomeAssistantError("Las imágenes de la mascota no están disponibles en Home Assistant.") from error
    if not 0 <= offset < len(data) or offset and expected_hash != digest:
        raise HomeAssistantError("La descarga de la mascota ha cambiado. Vuelve a intentarlo.")
    return {"id": mascot, "offset": offset, "size": len(data), "sha256": digest,
            "data": base64.b64encode(data[offset:offset + CHUNK_SIZE]).decode("ascii")}
