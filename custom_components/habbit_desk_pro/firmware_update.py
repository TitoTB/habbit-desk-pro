"""Compatibility errors and firmware actions for the selected Tab5."""

import re

import probatio
from homeassistant.components import websocket_api as ws
from homeassistant.core import Context
from homeassistant.exceptions import HomeAssistantError
from homeassistant.helpers import device_registry, entity_registry

_FEATURE_MINIMUM_VERSIONS = {
    "theme_projection": (1, 1, 0),
    "theme_progress_scale": (1, 1, 0),
}
_RELEASE_VERSION = re.compile(r"(\d+)\.(\d+)\.(\d+)(?:\+[0-9A-Za-z.-]+)?")
_LEGACY_THEME_VERSION = re.compile(r"1\.0\.(\d+)-star-wars-local")


class FirmwareRequired(ValueError):
    """The selected device cannot run a feature with its installed firmware."""

    def __init__(self, feature=""):
        super().__init__("Flashea tu dispositivo con la última versión compatible del firmware para utilizar esta función.")
        self.feature = feature


def send_required(connection, msg, error):
    """Keep the text generic and the feature machine-readable."""
    connection.send_message({
        "id": msg["id"], "type": "result", "success": False,
        "error": {"code": "firmware_required", "message": str(error), "feature": error.feature},
    })


def register(hass):
    ws.async_register_command(hass, options)
    ws.async_register_command(hass, install)


def _device_context(hass, screen):
    registry = entity_registry.async_get(hass)
    revision = registry.async_get(screen.revision_entity)
    if not revision or not revision.device_id or not revision.config_entry_id:
        return None, None, None
    entry = hass.config_entries.async_get_entry(revision.config_entry_id)
    info = getattr(getattr(entry, "runtime_data", None), "device_info", None)
    device = device_registry.async_get(hass).async_get(revision.device_id)
    update_entities = [
        entity.entity_id for entity in entity_registry.async_entries_for_config_entry(registry, revision.config_entry_id)
        if entity.device_id == revision.device_id and not entity.disabled and entity.domain == "update"
        and entity.original_name == "Firmware Habbit Desk PRO"
    ]
    return info, device, update_entities[0] if len(update_entities) == 1 else None


def project_version(hass, screen):
    info, _, _ = _device_context(hass, screen)
    return getattr(info, "project_version", None)


def _release_numbers(version):
    match = _RELEASE_VERSION.fullmatch(version) if isinstance(version, str) else None
    return tuple(map(int, match.groups())) if match else None


def _version_order(version):
    legacy = _LEGACY_THEME_VERSION.fullmatch(version) if isinstance(version, str) else None
    return (1, 0, int(legacy[1])) if legacy else _release_numbers(version)


def supports_firmware_offer(version, feature):
    if not feature:
        return True
    minimum = _FEATURE_MINIMUM_VERSIONS.get(feature)
    if minimum is None:
        return False
    release = _release_numbers(version)
    if release is not None:
        return release >= minimum
    # Keep offers working for devices still using the previous local test feed.
    legacy = _LEGACY_THEME_VERSION.fullmatch(version) if isinstance(version, str) else None
    legacy_minimum = {"theme_projection": 10, "theme_progress_scale": 12}[feature]
    return bool(legacy and int(legacy[1]) >= legacy_minimum)


def _options(hass, screen, feature):
    info, device, update_entity = _device_context(hass, screen)
    model = " ".join(str(model or "") for model in (getattr(info, "model", None), getattr(device, "model", None))).lower()
    panels = [panel for panel in ("ili9881c", "st7121") if panel in model]
    state = hass.states.get(update_entity) if update_entity else None
    attrs = state.attributes if state else {}
    version = attrs.get("latest_version")
    installed = attrs.get("installed_version") or getattr(info, "project_version", None)
    available_release = _version_order(version)
    installed_release = _version_order(installed)
    is_newer = (available_release is None or installed_release is None
                or available_release > installed_release)
    ota = bool(state and state.state == "on" and not attrs.get("in_progress")
               and isinstance(version, str) and version and version != installed and is_newer
               and supports_firmware_offer(version, feature))
    return {"node": screen.action, "name": screen.name, "panel": panels[0] if len(panels) == 1 else None,
            "update_entity": update_entity, "version": version if ota else None,
            "in_progress": bool(attrs.get("in_progress"))}


@ws.websocket_command({"type": "habbit_desk_pro/firmware/options", probatio.Required("node"): str,
                       probatio.Optional("feature", default=""): str})
@ws.require_admin
@ws.async_response
async def options(hass, connection, msg):
    from .editor import select_screen

    try:
        screen, _ = select_screen(hass, msg["node"])
        connection.send_result(msg["id"], _options(hass, screen, msg["feature"]))
    except ValueError as error:
        connection.send_error(msg["id"], "firmware_unavailable", str(error))


@ws.websocket_command({"type": "habbit_desk_pro/firmware/install", probatio.Required("node"): str,
                       probatio.Optional("feature", default=""): str, probatio.Required("version"): str})
@ws.require_admin
@ws.async_response
async def install(hass, connection, msg):
    from .editor import select_screen

    try:
        screen, _ = select_screen(hass, msg["node"])
        offer = _options(hass, screen, msg["feature"])
        if not offer["version"] or offer["version"] != msg["version"]:
            raise ValueError("La actualización por Wi-Fi ya no está disponible para esta Tab5.")
        await hass.services.async_call("update", "install", {"entity_id": offer["update_entity"]},
                                      blocking=True, context=Context(user_id=connection.user.id))
    except (ValueError, HomeAssistantError) as error:
        connection.send_error(msg["id"], "firmware_unavailable", str(error))
        return
    connection.send_result(msg["id"], offer)
