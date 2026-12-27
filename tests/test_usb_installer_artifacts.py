import hashlib
import json
from pathlib import Path
import tempfile
import unittest

from tools.build_usb_installer import stage_site


class UsbInstallerArtifactsTest(unittest.TestCase):
    def test_manifest_pairs_usb_image_with_application_only_for_ota(self):
        header = bytearray(24)
        header[0] = 0xE9
        header[12:14] = (18).to_bytes(2, "little")
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            artifacts = {}
            for profile in ("st7121", "ili9881c-es"):
                factory = root / f"{profile}.factory.bin"
                ota = root / f"{profile}.ota.bin"
                factory.write_bytes(bytes(0x2000) + header)
                ota.write_bytes(header + profile.encode())
                artifacts[profile] = factory, ota

            site = root / "site"
            stage_site(site, artifacts, "1.2.3")
            for profile, (factory, ota) in artifacts.items():
                with self.subTest(profile=profile):
                    folder = site / "firmware" / profile
                    manifest = json.loads((folder / "manifest.json").read_text(encoding="utf-8"))
                    self.assertEqual(manifest["version"], "1.2.3")
                    build, = manifest["builds"]
                    self.assertEqual(build["chipFamily"], "ESP32-P4")
                    usb_part, = build["parts"]
                    self.assertEqual(usb_part["offset"], 0)
                    self.assertEqual((folder / usb_part["path"]).read_bytes(), factory.read_bytes())
                    self.assertEqual((folder / build["ota"]["path"]).read_bytes(), ota.read_bytes())
                    self.assertEqual(build["ota"]["md5"], hashlib.md5(ota.read_bytes()).hexdigest())

            factory, _ = artifacts["st7121"]
            with self.assertRaisesRegex(ValueError, "OTA application"):
                stage_site(root / "bad", {"st7121": (factory, factory)}, "1.2.3")
