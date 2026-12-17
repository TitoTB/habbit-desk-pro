"""Exercise native ESPHome recovery without a live Home Assistant instance."""

import ast
import asyncio
from contextlib import suppress
from dataclasses import dataclass
from enum import Enum
import logging
from pathlib import Path
import re
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, Mock

ROOT = Path(__file__).resolve().parents[1]


class FlowType(Enum):
    FORM = "form"
    ABORT = "abort"


class UnknownFlow(Exception):
    pass


class RecoveryTests(unittest.IsolatedAsyncioTestCase):
    def setUp(self):
        self.entities = []
        self.entries = []
        store = SimpleNamespace(async_load=AsyncMock(return_value=None), async_save=AsyncMock())
        self.store = store
        namespace = {
            "asyncio": SimpleNamespace(Lock=asyncio.Lock, timeout=asyncio.timeout, sleep=AsyncMock()),
            "suppress": suppress, "dataclass": dataclass, "logging": logging, "re": re,
            "ConfigEntry": SimpleNamespace, "SOURCE_RECONFIGURE": "reconfigure", "FlowResultType": FlowType,
            "UnknownFlow": UnknownFlow, "HomeAssistantError": RuntimeError, "Store": lambda *args: store,
            "entity_registry": SimpleNamespace(
                async_get=lambda hass: self.entities,
                async_entries_for_config_entry=lambda registry, entry_id: [
                    item for item in registry if item.config_entry_id == entry_id
                ],
            ),
        }
        source = ast.parse((ROOT / "custom_components/habbit_desk_pro/esphome_recovery.py").read_text(encoding="utf-8"))
        source.body = [node for node in source.body if not isinstance(node, (ast.Import, ast.ImportFrom))]
        exec(compile(source, "esphome_recovery.py", "exec"), namespace)
        self.recovery = namespace["ESPHomeRecovery"]
        self.incomplete = namespace["incomplete_entries"]
        self.flow = SimpleNamespace(
            async_init=AsyncMock(return_value={"type": FlowType.FORM, "step_id": "user", "flow_id": "own-flow"}),
            async_configure=AsyncMock(return_value={"type": FlowType.ABORT, "reason": "reconfigure_successful"}),
            async_abort=Mock(),
        )
        self.hass = SimpleNamespace(config_entries=SimpleNamespace(
            async_loaded_entries=lambda domain: self.entries, flow=self.flow,
        ))
        self.ready = Mock(return_value=True)

    def add_entry(self, name="habbit-desk-pro-e2a5ba", available=True, mac="30:ED:A0:E2:A5:BA"):
        entry = SimpleNamespace(entry_id=str(len(self.entries)), title="Tab5", unique_id="30:ed:a0:e2:a5:ba",
                                data={"host": "tab5.local", "port": 6054, "noise_psk": "retained-key"},
                                runtime_data=SimpleNamespace(available=available, device_info=SimpleNamespace(
                                    name=name, mac_address=mac, friendly_name="Habbit Desk PRO")))
        self.entries.append(entry)
        return entry

    def add_diagnostic(self, entry, name, disabled=False):
        self.entities.append(SimpleNamespace(config_entry_id=entry.entry_id, original_name=name,
                                              domain="sensor", disabled=disabled))

    async def test_native_flow_uses_saved_address_and_runs_only_once(self):
        entry = self.add_entry()
        recovery = self.recovery(self.hass)
        await asyncio.gather(recovery.async_recover(self.ready), recovery.async_recover(self.ready))
        self.flow.async_init.assert_awaited_once_with(
            "esphome", context={"source": "reconfigure", "entry_id": entry.entry_id}
        )
        self.flow.async_configure.assert_awaited_once_with("own-flow", {"host": "tab5.local", "port": 6054})
        self.store.async_save.assert_awaited_once_with([entry.entry_id])
        self.ready.assert_called_once_with("habbit_desk_pro_e2a5ba_apply_layout")
        self.flow.async_abort.assert_not_called()
        self.assertEqual(entry.data["noise_psk"], "retained-key")

    async def test_attempt_survives_home_assistant_restart(self):
        entry = self.add_entry()
        self.store.async_load.return_value = [entry.entry_id]
        await self.recovery(self.hass).async_recover(self.ready)
        self.flow.async_init.assert_not_awaited()

    async def test_ignore_unrelated_disconnected_and_disabled_diagnostics(self):
        self.add_entry(name="m5stack-tab5")
        self.add_entry(available=False)
        self.add_entry(mac="30:ED:A0:E2:A5:FF")
        complete = self.add_entry()
        self.add_diagnostic(complete, "Revision del diseno")
        self.add_diagnostic(complete, "Estado del diseno")
        disabled = self.add_entry()
        self.add_diagnostic(disabled, "Revision del diseno", disabled=True)
        await self.recovery(self.hass).async_recover(self.ready)
        self.flow.async_init.assert_not_awaited()

    async def test_abort_if_esphome_asks_for_credentials(self):
        self.add_entry()
        self.flow.async_configure.return_value = {"type": FlowType.FORM, "step_id": "encryption_key"}
        await self.recovery(self.hass).async_recover(self.ready)
        self.flow.async_configure.assert_awaited_once()
        self.flow.async_abort.assert_called_once_with("own-flow")
        self.ready.assert_not_called()
        self.assertEqual(len(list(self.incomplete(self.hass))), 1)


if __name__ == "__main__":
    unittest.main()
