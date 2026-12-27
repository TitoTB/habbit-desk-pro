"""Home Assistant editor for the Habbit Desk PRO display."""

import asyncio
from pathlib import Path

from homeassistant.components import panel_custom, websocket_api
from homeassistant.components.frontend import async_remove_panel
from homeassistant.components.http import StaticPathConfig
from homeassistant.helpers.storage import Store
from homeassistant.core import SupportsResponse
from homeassistant.helpers import config_validation as cv
from homeassistant.helpers import entity_registry
import probatio

from . import editor, firmware_update, theme_store
from .device_metadata import device_metadata, screen_assistant_state
from .esphome_recovery import ESPHomeRecovery, RECOVERY_KEY

DOMAIN = "habbit_desk_pro"
CONFIG_SCHEMA = cv.config_entry_only_config_schema(DOMAIN)
URL = "habbit-desk-pro"
ASSETS = "/habbit_desk_pro_static"


async def async_setup(hass, config):
    """Serve the bundled panel and register its administrator commands."""
    package = Path(__file__).parent
    await hass.http.async_register_static_paths(
        [
            StaticPathConfig(ASSETS, str(package / "frontend"), False),
            StaticPathConfig("/habbit_desk_pro_brand_icon.png", str(package / "brand" / "icon.png"), False),
        ]
    )
    hass.data[DOMAIN] = (Store(hass, 1, DOMAIN), asyncio.Lock())
    hass.data[RECOVERY_KEY] = ESPHomeRecovery(hass)
    theme_store.register(hass)
    firmware_update.register(hass)
    async def device_details(call):
        entity_id = call.data["entity_id"]
        entries = entity_registry.async_get(hass).entities.values() if entity_id.startswith('humidifier.') else ()
        return device_metadata(hass, entity_id, entries)
    hass.services.async_register(DOMAIN,"device_details",device_details,
        schema=probatio.Schema({probatio.Required("entity_id"):cv.entity_id}),supports_response=SupportsResponse.ONLY)
    async def assistant_options(call):
        screen, _ = editor.select_screen(hass, call.data['node'])
        return screen_assistant_state(hass, screen)
    hass.services.async_register(DOMAIN, 'assistant_options', assistant_options,
        schema=probatio.Schema({probatio.Required('node'): editor.NODE}), supports_response=SupportsResponse.ONLY)
    async def voice_model_chunk(call):
        from .voice_models import async_model_chunk
        return await async_model_chunk(hass, call.data['node'], call.data['model_id'], call.data['offset'], call.data.get('sha256', ''))
    hass.services.async_register(DOMAIN, 'voice_model_chunk', voice_model_chunk,
        schema=probatio.Schema({probatio.Required('node'): editor.NODE, probatio.Required('model_id'):str,
                               probatio.Required('offset'):probatio.All(probatio.Coerce(int),probatio.Range(min=0,max=1048575)),
                               probatio.Optional('sha256',default=''):str}), supports_response=SupportsResponse.ONLY)
    async def mascot_chunk(call):
        from .mascot_assets import async_mascot_chunk
        data = call.data
        return await async_mascot_chunk(hass, data["node"], data["mascot"], data["offset"], data["sha256"])
    hass.services.async_register(DOMAIN, "mascot_chunk", mascot_chunk,
        schema=probatio.Schema({probatio.Required("node"): editor.NODE, probatio.Required("mascot"): str,
                               probatio.Required("offset"): probatio.All(probatio.Coerce(int), probatio.Range(min=0, max=524287)),
                               probatio.Optional("sha256", default=""): str}), supports_response=SupportsResponse.ONLY)
    for command in (editor.starter, editor.devices, editor.load, editor.voice_model_info, editor.forecast, editor.history, editor.agenda, editor.import_backup, editor.save):
        websocket_api.async_register_command(hass, command)
    return True


async def async_setup_entry(hass, entry):
    """Add the panel to the sidebar."""
    await panel_custom.async_register_panel(
        hass,
        frontend_url_path=URL,
        webcomponent_name="habbit-desk-pro-editor",
        sidebar_title="Habbit Desk PRO",
        sidebar_icon="mdi:tablet-dashboard",
        module_url=f"{ASSETS}/editor.js?v=1.1.1",
        require_admin=True,
    )
    return True


async def async_unload_entry(hass, entry):
    """Remove the sidebar panel."""
    async_remove_panel(hass, URL)
    return True
