import asyncio
import base64
import hashlib
import importlib.util
import json
from pathlib import Path
import sys
from types import ModuleType, SimpleNamespace
import unittest
from unittest.mock import patch
import zlib

ROOT = Path(__file__).resolve().parents[1]
PACKAGE = ROOT / "custom_components/habbit_desk_pro"
DIMENSIONS = {"habbit_avocado": 400, "homie": 296}


class MascotAssetsTest(unittest.TestCase):
    def test_each_pack_contains_both_transparent_poses(self):
        for mascot, size in DIMENSIONS.items():
            with self.subTest(mascot=mascot):
                packed = (PACKAGE / "mascots" / f"{mascot}.bgra.zlib").read_bytes()
                pose_size = size * size * 4
                poses = zlib.decompress(packed)
                self.assertLessEqual(len(packed), 512 * 1024)
                self.assertEqual(len(poses), 2 * pose_size)
                self.assertNotEqual(poses[:pose_size], poses[pose_size:])
                self.assertEqual(poses[3], 0)
                self.assertEqual(poses[pose_size + 3], 0)

    def test_only_the_active_mascot_can_be_downloaded(self):
        payload = '{"clock_area":{"mascot":"homie"}}'
        package = ModuleType("test_mascot_integration")
        package.__path__ = [str(PACKAGE)]
        package.editor = SimpleNamespace(DOMAIN="habbit_desk_pro",
            select_screen=lambda *_: (SimpleNamespace(action="node_apply_layout"), "01234567"),
            stored_payload=lambda *_: payload)
        package.layout = SimpleNamespace(parse=json.loads, CHOICES={"clock_area": {"mascot": DIMENSIONS}})
        errors = ModuleType("homeassistant.exceptions")
        errors.HomeAssistantError = ValueError
        spec = importlib.util.spec_from_file_location("test_mascot_integration.mascot_assets", PACKAGE / "mascot_assets.py")
        assets = importlib.util.module_from_spec(spec)
        with patch.dict(sys.modules, {"test_mascot_integration": package, "homeassistant.exceptions": errors}):
            spec.loader.exec_module(assets)

        async def load():
            return {}

        async def executor(function, *args):
            return function(*args)

        hass = SimpleNamespace(data={"habbit_desk_pro": (SimpleNamespace(async_load=load), None)},
                               async_add_executor_job=executor)

        async def check_chunks():
            with self.assertRaisesRegex(ValueError, "diseño activo"):
                await assets.async_mascot_chunk(hass, "node_apply_layout", "habbit_avocado", 0, "")
            offset, digest, body = 0, "", bytearray()
            while True:
                chunk = await assets.async_mascot_chunk(hass, "node_apply_layout", "homie", offset, digest)
                digest = chunk["sha256"]
                part = base64.b64decode(chunk["data"], validate=True)
                self.assertEqual(chunk["offset"], offset)
                self.assertLessEqual(len(part), 4096)
                body.extend(part)
                offset += len(part)
                if offset == chunk["size"]:
                    break
            self.assertEqual(hashlib.sha256(body).hexdigest(), digest)
            self.assertEqual(body, (PACKAGE / "mascots/homie.bgra.zlib").read_bytes())
            with self.assertRaisesRegex(ValueError, "ha cambiado"):
                await assets.async_mascot_chunk(hass, "node_apply_layout", "homie", 4096, "old-digest")

        asyncio.run(check_chunks())
