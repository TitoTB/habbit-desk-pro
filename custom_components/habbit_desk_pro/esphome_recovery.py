"""Recover an incomplete ESPHome registration without replacing its entry."""

import asyncio
import logging
import re
from contextlib import suppress
from dataclasses import dataclass

from homeassistant.config_entries import ConfigEntry, SOURCE_RECONFIGURE
from homeassistant.data_entry_flow import FlowResultType, UnknownFlow
from homeassistant.exceptions import HomeAssistantError
from homeassistant.helpers import entity_registry
from homeassistant.helpers.storage import Store

RECOVERY_KEY = "habbit_desk_pro_esphome_recovery"
DIAGNOSTICS = frozenset(("Revision del diseno", "Estado del diseno"))
_LOGGER = logging.getLogger(__name__)


@dataclass(frozen=True)
class IncompleteScreen:
    entry: ConfigEntry
    name: str
    action: str


def incomplete_entries(hass):
    """Find known Tab5s whose diagnostic entities were never registered."""
    registry = entity_registry.async_get(hass)
    for entry in hass.config_entries.async_loaded_entries("esphome"):
        data = entry.runtime_data
        info = getattr(data, "device_info", None)
        if not getattr(data, "available", False) or info is None:
            continue
        mac = (entry.unique_id or "").replace(":", "").lower()
        observed_mac = (getattr(info, "mac_address", None) or "").replace(":", "").lower()
        if not re.fullmatch(r"[0-9a-f]{12}", mac) or observed_mac != mac:
            continue
        if info.name not in (f"habbit-desk-pro-{mac[-6:]}", "habbit-desk-pro", "habbit-desk-pro-ili9881c"):
            continue
        entities = entity_registry.async_entries_for_config_entry(registry, entry.entry_id)
        diagnostics = {entity.original_name: entity for entity in entities
                       if entity.domain == "sensor" and entity.original_name in DIAGNOSTICS}
        # A registered but disabled sensor is a user choice, not an incomplete setup.
        if diagnostics.keys() != DIAGNOSTICS and not any(entity.disabled for entity in diagnostics.values()):
            yield IncompleteScreen(entry, getattr(info, "friendly_name", None) or entry.title,
                                   f"{info.name.replace('-', '_')}_apply_layout")


async def revalidate_entry(hass, entry):
    """Submit only the current address to ESPHome's standard reconfigure flow."""
    manager = hass.config_entries.flow
    open_flow = None
    try:
        async with asyncio.timeout(20):
            result = await manager.async_init(
                "esphome", context={"source": SOURCE_RECONFIGURE, "entry_id": entry.entry_id}
            )
            if result["type"] is FlowResultType.ABORT:
                return False
            open_flow = result["flow_id"]
            if result["type"] is not FlowResultType.FORM or result.get("step_id") != "user":
                return False
            result = await manager.async_configure(open_flow, {
                "host": entry.data["host"], "port": entry.data.get("port", 6053),
            })
            if result["type"] is FlowResultType.ABORT:
                open_flow = None
                return result.get("reason") == "reconfigure_successful"
    except (TimeoutError, HomeAssistantError, UnknownFlow) as error:
        _LOGGER.debug("ESPHome revalidation did not finish: %s", type(error).__name__)
    finally:
        if open_flow is not None:
            with suppress(UnknownFlow):
                manager.async_abort(open_flow)
    return False


class ESPHomeRecovery:
    """Record one automatic attempt per ESPHome entry, across HA restarts."""

    def __init__(self, hass):
        self.hass = hass
        self.store = Store(hass, 1, RECOVERY_KEY)
        self.lock = asyncio.Lock()
        self.attempted = None

    async def async_recover(self, screen_ready):
        """Revalidate incomplete entries and allow their revision to arrive."""
        async with self.lock:
            if self.attempted is None:
                self.attempted = set(await self.store.async_load() or [])
            candidates = [screen for screen in incomplete_entries(self.hass)
                          if screen.entry.entry_id not in self.attempted and screen.entry.data.get("host")]
            if not candidates:
                return

            # A normal connection also has a brief gap before registering its sensors.
            await asyncio.sleep(2)
            still_incomplete = {screen.entry.entry_id for screen in incomplete_entries(self.hass)}
            for screen in candidates:
                entry = screen.entry
                if entry.entry_id not in still_incomplete:
                    continue
                self.attempted.add(entry.entry_id)
                await self.store.async_save(sorted(self.attempted))
                if await revalidate_entry(self.hass, entry):
                    for _ in range(20):
                        if screen_ready(screen.action):
                            break
                        await asyncio.sleep(0.5)
