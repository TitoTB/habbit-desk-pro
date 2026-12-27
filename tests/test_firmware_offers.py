"""Verify that the update dialog only offers applicable firmware."""

import ast
from pathlib import Path
import re
from types import SimpleNamespace
import unittest


ROOT = Path(__file__).resolve().parents[1]


class FirmwareOfferTests(unittest.TestCase):
    def setUp(self):
        source = ROOT / "custom_components/habbit_desk_pro/firmware_update.py"
        tree = ast.parse(source.read_text(encoding="utf-8"))
        helper_names = {"_release_numbers", "_version_order", "supports_firmware_offer", "_options"}
        helper_nodes = [
            node for node in tree.body
            if isinstance(node, ast.Assign)
            or isinstance(node, ast.FunctionDef) and node.name in helper_names
        ]
        self.module = {"re": re, "_device_context": lambda hass, screen: self.context}
        exec(compile(ast.Module(body=helper_nodes, type_ignores=[]), str(source), "exec"), self.module)

    def offer(self, installed, latest, *, feature="theme_progress_scale", entity="update.tab5", in_progress=False):
        info = SimpleNamespace(model="M5STACK-TAB5", project_version=installed)
        device = SimpleNamespace(model="ST7121")
        self.context = (info, device, entity)
        state = SimpleNamespace(state="on", attributes={
            "installed_version": installed, "latest_version": latest, "in_progress": in_progress,
        })
        hass = SimpleNamespace(states={"update.tab5": state})
        screen = SimpleNamespace(action="node_tab5_apply_layout", name="Tab5")
        return self.module["_options"](hass, screen, feature)

    def test_only_offers_release_with_required_function(self):
        for latest, expected in (("1.0.11-star-wars-local", None),
                                 ("1.0.12-star-wars-local", "1.0.12-star-wars-local"),
                                 ("1.1.0-rc.1", None), ("1.1.0", "1.1.0"),
                                 ("1.2.0+build.8", "1.2.0+build.8")):
            with self.subTest(latest=latest):
                self.assertEqual(self.offer("1.0.11-star-wars-local", latest)["version"], expected)

    def test_does_not_offer_downgrade(self):
        for latest in ("1.1.0", "1.0.12-star-wars-local", "1.2.0", "1.2.0+other"):
            with self.subTest(latest=latest):
                self.assertIsNone(self.offer("1.2.0", latest)["version"])

    def test_uses_usb_when_target_has_no_update_entity(self):
        offer = self.offer("1.0.11-star-wars-local", "1.1.0", entity=None)
        self.assertIsNone(offer["version"])
        self.assertEqual(offer["panel"], "st7121")

    def test_excludes_unknown_features_and_installations_in_progress(self):
        self.assertIsNone(self.offer("1.0.11", "1.1.0", feature="future_feature")["version"])
        offer = self.offer("1.0.11", "1.1.0", in_progress=True)
        self.assertIsNone(offer["version"])
        self.assertTrue(offer["in_progress"])
