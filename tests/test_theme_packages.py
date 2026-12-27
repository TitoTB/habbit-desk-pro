"""Exercise imported theme validation without shipping any theme packs."""

import base64
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import unittest
import zipfile

from PIL import Image


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "portable_theme_package", ROOT / "custom_components/habbit_desk_pro/theme_package.py")
THEMES = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(THEMES)


class ThemePackageTest(unittest.TestCase):
    def package(self, *, extra=False, corrupt=False, opacity=0.2):
        output = io.BytesIO()
        Image.new("RGB", (1280, 720), "#101418").save(output, "JPEG")
        image = output.getvalue()
        manifest = {
            "format": "habbit-theme", "format_version": 1,
            "id": "test-theme", "name": "Test", "version": "1.0.0",
            "target": {"width": 1280, "height": 720},
            "appearance": {"background": "background",
                           "widgets": {"background_opacity": opacity}},
            "assets": {"background": {
                "path": "assets/background.jpg", "media_type": "image/jpeg",
                "width": 1280, "height": 720,
                "sha256": hashlib.sha256(image).hexdigest()}},
        }
        result = io.BytesIO()
        with zipfile.ZipFile(result, "w", zipfile.ZIP_DEFLATED) as archive:
            archive.writestr("manifest.json", json.dumps(manifest))
            archive.writestr("assets/background.jpg", image + b"bad" if corrupt else image)
            if extra:
                archive.writestr("../outside.txt", "unexpected")
        return base64.b64encode(result.getvalue()).decode("ascii")

    def test_import_generates_image_urls_from_validated_assets(self):
        theme = THEMES.read_package(self.package())
        self.assertEqual(theme["id"], "test-theme")
        self.assertTrue(theme["images"]["background"].startswith("data:image/jpeg;base64,"))
        self.assertEqual(theme["appearance"]["widgets"]["background_opacity"], 0.2)

    def test_rejects_tampered_images_and_undeclared_files(self):
        for kwargs in ({"corrupt": True}, {"extra": True}, {"opacity": 1.1}):
            with self.subTest(kwargs=kwargs), self.assertRaises(ValueError):
                THEMES.read_package(self.package(**kwargs))

    def test_rejects_oversized_input_before_opening_archive(self):
        with self.assertRaisesRegex(ValueError, "2 MB"):
            THEMES.read_package("x" * (THEMES.MAX_ENCODED + 1))
