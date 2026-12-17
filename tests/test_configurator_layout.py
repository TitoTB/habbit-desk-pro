"""Regression tests for importing and patching existing Tab5 layouts."""

import importlib.util
import json
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location(
    "habbit_layout", ROOT / "custom_components" / "habbit_desk_pro" / "layout.py"
)
layout = importlib.util.module_from_spec(spec)
spec.loader.exec_module(layout)


class ConfiguratorLayoutTests(unittest.TestCase):
    def test_printer_name_is_optional_and_preserved(self):
        printer = {"entity":"switch.printer", "icon":"mdi:printer-3d", "action":"detail", "printer":{}}
        for name in ("", "Mi impresora", "Impresora del salón", "a" * 80):
            device = {**printer, "printer_name":name}
            result = layout.parse(layout.edit(layout.STARTER_PAYLOAD, {"favorites":{"devices":[device]}}))
            self.assertEqual(result["favorites"]["devices"][0], device)
        for name in (None, 42, "a" * 81, "á" * 41):
            with self.assertRaises(ValueError):
                layout.edit(layout.STARTER_PAYLOAD, {"favorites":{"devices":[{**printer,"printer_name":name}]}})
        with self.assertRaises(ValueError):
            layout.edit(layout.STARTER_PAYLOAD, {"favorites":{"devices":[{"entity":"switch.printer","icon":"mdi:printer-3d","action":"detail","printer_name":"Mi impresora"}]}})

    def test_printer_model_selection_round_trip(self):
        printer = {"entity":"switch.printer", "icon":"mdi:printer-3d", "action":"detail", "printer":{}}
        for model in (None, "bambu_lab_p2s", "creality_sparkx_i8"):
            device = {**printer, **({"printer_model":model} if model else {})}
            result = layout.parse(layout.edit(layout.STARTER_PAYLOAD, {"favorites":{"devices":[device]}}))
            self.assertEqual(result["favorites"]["devices"][0], device)
        for model in ("unknown", "", None, 42):
            with self.assertRaises(ValueError):
                layout.edit(layout.STARTER_PAYLOAD, {"favorites":{"devices":[{**printer,"printer_model":model}]}})
        with self.assertRaises(ValueError):
            layout.edit(layout.STARTER_PAYLOAD, {"favorites":{"devices":[{"entity":"switch.printer","icon":"mdi:printer-3d","action":"detail","printer_model":"creality_sparkx_i8"}]}})

    def test_climate_type_is_per_member_and_survives_home_sync(self):
        device = {"entity": "climate.salon", "entities": ["climate.salon", "climate.ac"], "icon": "mdi:thermostat",
                  "action": "detail", "favorite": True, "climate_types": {"climate.salon": "heating", "climate.ac": "cooling"}}
        result = layout.parse(layout.edit(layout.STARTER_PAYLOAD, {"favorites": {"devices": [device]}}))
        self.assertEqual(result["favorites"]["devices"][0]["climate_types"], device["climate_types"])
        self.assertEqual(result["favorites"]["items"][0]["climate_types"], device["climate_types"])
        for invalid in ({"climate.salon": "wrong"}, {"climate.outside": "cooling"}, {"switch.x": "heating"}, None):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                layout.edit(layout.STARTER_PAYLOAD, {"favorites": {"devices": [{**device, "climate_types": invalid}]}})

    def test_device_member_icons_and_empty_icons_round_trip(self):
        device = {"entity": "light.study", "entities": ["light.study", "switch.desk"],
                  "icon": "mdi:home", "action": "detail", "name": "Estudio", "favorite": True,
                  "entity_icons": {"light.study": "", "switch.desk": "mdi:desk"}}
        result = layout.parse(layout.edit(layout.STARTER_PAYLOAD, {"favorites": {"devices": [device]}}))
        self.assertEqual(result["favorites"]["devices"][0], device)
        self.assertEqual(result["favorites"]["items"][0]["entity_icons"], device["entity_icons"])
        single = {"entity": "light.study", "icon": "", "action": "detail"}
        layout.edit(layout.STARTER_PAYLOAD, {"favorites": {"devices": [single]}})
        for icons in ({"light.unrelated": "mdi:power"}, {"light.study": "mdi:does-not-exist"},
                      {"light.study": None}, [], {"light.study": 42}):
            with self.subTest(icons=icons), self.assertRaises(ValueError):
                layout.edit(layout.STARTER_PAYLOAD, {"favorites": {"devices": [{**device, "entity_icons": icons}]}})

    def test_screen_settings_round_trip_and_preservation(self):
        settings = {"brightness": 45, "volume": 80, "screensaver_seconds": 60, "screen_off_seconds": 300,
                    "screensaver_show_event": True, "screensaver_show_media": False}
        payload = layout.edit(layout.STARTER_PAYLOAD, {"settings": settings})
        self.assertEqual(layout.parse(payload)["settings"], settings)
        edited = layout.parse(layout.edit(payload, {"settings": {"volume": 0, "screensaver_seconds": 0}}))
        self.assertEqual(edited["settings"], {**settings, "volume": 0, "screensaver_seconds": 0})
        self.assertEqual(edited["favorites"], {"enabled": False})
        for key, value in (("brightness", 15), ("brightness", 100), ("volume", 100),
                           ("screensaver_seconds", 86400), ("screen_off_seconds", 0)):
            layout.edit(payload, {"settings": {key: value}})

    def test_screen_settings_reject_invalid_patches_and_imports(self):
        for key, value in (("brightness", 14), ("brightness", 101), ("volume", -1),
                           ("volume", 101), ("volume", True), ("volume", 50.5),
                           ("screen_off_seconds", 86401), ("screensaver_seconds", -1),
                           ("screensaver_show_event", 1), ("screensaver_show_media", "true"),
                           ("screensaver_seconds", "60"), ("unknown", 60)):
            with self.subTest(key=key, value=value):
                with self.assertRaises(ValueError):
                    layout.edit(layout.STARTER_PAYLOAD, {"settings": {key: value}})
                with self.assertRaises(ValueError):
                    layout.parse(json.dumps({"version": 1, "blocks": [], "settings": {key: value}}))

    def test_printer_detail_bindings_round_trip(self):
        printer = {"entity":"switch.printer", "icon":"mdi:printer-3d", "action":"detail", "favorite":True,
                   "printer":{"state_entity":"sensor.print_state", "progress_entity":"sensor.print_progress",
                              "file_entity":"sensor.print_file", "finish_entity":"sensor.print_finish",
                              "bed_temperature_entity":"sensor.bed", "nozzle_temperature_entity":"sensor.nozzle",
                              "connection_entity":"binary_sensor.octoprint", "power_entity":"switch.printer",
                              "pause_entity":"button.pause", "resume_entity":"script.resume", "stop_entity":"input_button.stop"}}
        result=layout.parse(layout.edit(layout.STARTER_PAYLOAD,{"favorites":{"devices":[printer]}}))
        self.assertEqual(result["favorites"]["devices"][0],printer)
        self.assertNotIn("printer",result["favorites"]["items"][0])
        for invalid in ({"progress_entity":"light.test"},{"pause_entity":"sensor.pause"},
                        {"power_entity":"climate.test"},{"unknown":"sensor.test"},{"file_entity":42}):
            with self.subTest(invalid=invalid),self.assertRaises(ValueError):
                layout.edit(layout.STARTER_PAYLOAD,{"favorites":{"devices":[{**printer,"printer":invalid}]}})
        with self.assertRaises(ValueError):
            layout.edit(layout.STARTER_PAYLOAD,{"favorites":{"devices":[{**printer,"entities":["switch.printer","switch.other"]}]}})

    def test_menu_devices_independent_of_home_favorites(self):
        devices = [{"entity": f"switch.test{i}", "icon": "mdi:power", "action": "switch.toggle",
                    "name": f"Dispositivo {i}", "favorite": i < 2} for i in range(12)]
        shortcuts = [{key: item[key] for key in ("entity", "icon", "action")} for item in devices[:2]]
        result = layout.parse(layout.edit(layout.STARTER_PAYLOAD, {"favorites": {"devices": devices, "items": shortcuts}}))
        self.assertEqual(result["favorites"]["devices"], devices)
        self.assertEqual(result["favorites"]["items"], shortcuts)
        result = layout.parse(layout.edit(layout.serialize(result), {"favorites": {"devices": [], "items": []}}))
        self.assertEqual(result["favorites"]["devices"], [])
        for invalid in ([{**devices[0], "favorite": "yes"}], [{**devices[0], "name": "x" * 81}],
                        [{**devices[0], "action": "light.toggle"}], devices * 2,
                        [{**item, "favorite": True} for item in devices]):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                layout.edit(layout.STARTER_PAYLOAD, {"favorites": {"devices": invalid}})

    def test_widget_activation_preserves_configuration(self):
        config={"entity":"media_player.study","hide_when_idle":True}
        payload=layout.edit(layout.STARTER_PAYLOAD,{"widgets":{"multimedia":config}})
        inactive=layout.parse(layout.edit(payload,{"widgets":{"active":[]}}))
        self.assertEqual(inactive["widgets"]["multimedia"],config)
        enabled=layout.parse(layout.edit(layout.serialize(inactive),{"widgets":{"active":["multimedia"]}}))
        self.assertEqual(enabled["widgets"]["multimedia"],config)
        for active in (["unknown"],["calendar","calendar"],"calendar",[42]):
            with self.subTest(active=active),self.assertRaises(ValueError):
                layout.edit(payload,{"widgets":{"active":active}})

    def test_expanded_layout_keeps_encrypted_message_margin(self):
        base='{"version":1,"blocks":[],"metadata":""}'
        exact=base[:-2]+"x"*(60000-len(base))+base[-2:]
        self.assertEqual(len(exact.encode()),60000)
        self.assertEqual(layout.parse(exact)["version"],1)
        with self.assertRaisesRegex(ValueError,"60000"):
            layout.parse(exact[:-2]+"x"+exact[-2:])

    def test_unlimited_device_list_groups_and_four_favorites(self):
        devices=[{"entity":f"switch.device_{i}","icon":"mdi:power","action":"toggle","name":f"Dispositivo {i}","favorite":i<4} for i in range(100)]
        payload=layout.edit(layout.STARTER_PAYLOAD,{"favorites":{"devices":devices}})
        self.assertGreater(len(payload.encode()),4095)
        result=layout.parse(payload)
        self.assertEqual(len(result["favorites"]["devices"]),100)
        self.assertEqual(len(result["favorites"]["items"]),4)
        group={"entity":"cover.first","entities":["cover.first","cover.second"],"icon":"mdi:blinds","action":"detail","name":"Estores","favorite":True}
        grouped=layout.parse(layout.edit(layout.STARTER_PAYLOAD,{"favorites":{"devices":[group]}}))
        self.assertEqual(grouped["favorites"]["items"][0]["entities"],group["entities"])
        mixed={**group,"entities":["cover.first","light.second"]}
        for action in ("toggle","detail"):
            result=layout.parse(layout.edit(layout.STARTER_PAYLOAD,{"favorites":{"devices":[{**mixed,"action":action}]}}))
            self.assertEqual(result['favorites']['items'][0]['entities'],mixed['entities'])
        for invalid in ([{**group,"entities":["cover.first","sensor.second"]}],
                        [{**group,"entities":["cover.first","light.second","switch.third"]}],
                        [{**mixed,"action":"cover.open_cover"}],
                        [{**group,"entities":["cover.first","cover.first"]}],
                        [{**group,"entities":["cover.second","cover.first"]}],
                        [{**group,"entities":[]}],
                        [group,{**group,"entity":"cover.second","entities":["cover.second"]}],
                        [{**item,"favorite":True} for item in devices[:5]],
                        [{**group,"action":"unsupported"}]):
            with self.subTest(invalid=invalid),self.assertRaises(ValueError):
                layout.edit(layout.STARTER_PAYLOAD,{"favorites":{"devices":invalid}})

    def test_two_entity_limit_applies_to_devices_shortcuts_and_imports(self):
        group={"entity":"light.one","entities":["light.one","switch.two","cover.three"],"icon":"mdi:home","action":"detail"}
        for action in ('detail','toggle'):
            value={**group,'action':action}
            with self.assertRaisesRegex(ValueError,'máximo 2'):
                layout.validate_devices([value])
            with self.assertRaisesRegex(ValueError,'máximo 2'):
                layout.validate_favorites([value])
            with self.assertRaisesRegex(ValueError,'máximo 2'):
                layout.parse(json.dumps({'version':1,'blocks':[],'favorites':{'enabled':True,'devices':[value]}}))

    def test_widget_visibility_progress_sources_and_priority(self):
        widgets = {
            "calendar": {"sources": ["calendar.home"], "hide_without_events": True},
            "multimedia": {"entity": "media_player.study", "hide_when_idle": True},
            "vacuum": {"entity": "vacuum.robot", "progress_entity": "sensor.cleaning_progress",
                       "room_entity": "sensor.room", "elapsed_entity": "sensor.cleaning_time", "hide_when_idle": True},
            "printer": {"entity": "sensor.octoprint_current_state", "progress_entity": "sensor.octoprint_job_percentage",
                        "file_entity": "sensor.octoprint_current_file", "finish_entity": "sensor.octoprint_estimated_finish_time"},
            "order": ["printer", "vacuum", "multimedia", "calendar", "goal"],
        }
        payload = layout.edit(layout.STARTER_PAYLOAD, {"widgets": widgets})
        saved = layout.parse(payload)["widgets"]
        self.assertEqual(saved["calendar"], widgets["calendar"])
        self.assertEqual(saved["order"], widgets["order"])
        self.assertEqual(saved["vacuum"], widgets["vacuum"])
        self.assertNotIn("vacuum", saved["active"])
        changed = layout.parse(layout.edit(payload, {"widgets": {"order": ["goal", "calendar"]}}))
        self.assertEqual(changed["widgets"]["vacuum"], saved["vacuum"])
        for change in ({"order": ["calendar", "calendar"]}, {"order": ["unknown"]},
                       {"multimedia": {"entity": "media_player.study", "hide_when_idle": "true"}},
                       {"calendar": {"sources": [], "hide_without_events": 1}},
                       {"vacuum": {"entity": "switch.robot", "progress_entity": "sensor.progress"}},
                       {"printer": {"entity": "sensor.status", "progress_entity": "light.progress"}}):
            with self.subTest(change=change), self.assertRaises(ValueError):
                layout.edit(payload, {"widgets": change})

    def test_original_favorite_symbols_keep_grouped_actions(self):
        original = {"version": 1, "blocks": [], "favorites": {
            "light": "light.study", "cover1": "cover.first", "cover2": "cover.second",
            "printer": "switch.printer", "climate": "climate.study", "fan": "fan.study", "temperature": "sensor.temperature"}}
        items = [{"entity": "light.study", "icon": "google:light", "action": "light.toggle"},
                 {"entity": "cover.first", "icon": "google:blinds", "action": "habbit.covers"},
                 {"entity": "switch.printer", "icon": "google:deployed_code", "action": "habbit.printer"},
                 {"entity": "climate.study", "icon": "habbit:temperature", "action": "habbit.temperature"}]
        result = layout.parse(layout.edit(layout.serialize(original), {"favorites": {"items": items}}))
        self.assertEqual(result["favorites"]["items"], items)
        for field, value in original["favorites"].items():
            self.assertEqual(result["favorites"][field], value)
        items[0]["icon"] = "mdi:sofa"
        result = layout.parse(layout.edit(layout.serialize(result), {"favorites": {"items": items}}))
        self.assertEqual(result["favorites"]["items"][1]["action"], "habbit.covers")
        with self.assertRaises(ValueError):
            layout.edit(layout.STARTER_PAYLOAD, {"favorites": {"items": [items[1]]}})

    def test_multiple_critical_conditions_preserve_legacy_conditions(self):
        badge = {"entity": "sensor.temperature", "icon": "mdi:thermometer",
                 "critical": {"any": [{"op": "lt", "value": 18}, {"op": "gt", "value": 28}]}}
        payload = layout.edit(layout.STARTER_PAYLOAD, {"clock_area": {"badge": [badge]}})
        self.assertEqual(layout.parse(payload)["clock_area"]["badge"], [badge])
        legacy = {**badge, "critical": {"op": "eq", "value": "poor"}}
        self.assertEqual(layout.parse(layout.edit(payload, {"clock_area": {"badge": [legacy]}}))["clock_area"]["badge"], [legacy])
        for critical in ({"any": []}, {"any": [badge["critical"]["any"][0]] * 9},
                         {"any": [{"op": "gt", "value": "warm"}]},
                         {"any": [{"any": [{"op": "lt", "value": 18}]}]},
                         {"any": [{"op": "lt", "value": 18}], "op": "lt"}):
            with self.subTest(critical=critical), self.assertRaises(ValueError):
                layout.edit(payload, {"clock_area": {"badge": [{**badge, "critical": critical}]}})

    def test_widget_edit_preserves_other_widgets_and_private_bindings(self):
        original = {"version": 1, "blocks": [], "widgets": {
            "calendar": {"sources": ["sensor.next_event"], "agenda_sources": ["calendar.home"],
                         "agenda_colors": {"calendar.home": "#123456"}},
            "multimedia": {"entity": "media_player.study", "home_assistant_url": "http://homeassistant.local:8123"},
            "goal": {"entity": "sensor.goal", "target": 100, "color": "#123456"}}}
        payload = layout.serialize(original)
        edited = layout.parse(layout.edit(payload, {"widgets": {"calendar": {"sources": ["calendar.home", "calendar.work"]}}}))
        self.assertEqual(edited["widgets"]["multimedia"], original["widgets"]["multimedia"])
        self.assertEqual(edited["widgets"]["goal"], original["widgets"]["goal"])
        removed = layout.parse(layout.edit(payload, {"widgets": {"multimedia": None}}))
        self.assertNotIn("multimedia", removed["widgets"])
        self.assertEqual(removed["widgets"]["calendar"], original["widgets"]["calendar"])
        self.assertEqual(layout.parse(payload), original)

    def test_widgets_reject_incompatible_entities_and_values(self):
        for kind, value in (("calendar", {"sources": ["calendar.home"] * 2}),
                            ("calendar", {}), ("calendar", {"sources": ["light.test"]}),
                            ("multimedia", {"entity": "sensor.test"}),
                            ("multimedia", {"entity": "media_player.test", "home_assistant_url": "javascript:alert(1)"}),
                            ("goal", {"entity": "sensor.goal", "target": 0}),
                            ("goal", {"entity": "sensor.goal", "target": float("nan")}),
                            ("goal", {"entity": "sensor.goal", "target": True})):
            with self.subTest(kind=kind, value=value), self.assertRaises(ValueError):
                layout.edit(layout.STARTER_PAYLOAD, {"widgets": {kind: value}})

    def test_calendar_accepts_many_sources_in_widget_and_agenda(self):
        sources = [f"calendar.test{i}" for i in range(20)]
        agenda = [f"calendar.agenda{i}" for i in range(20)]
        config = {"sources": sources, "agenda_sources": agenda,
                  "agenda_colors": {entity: "#7CE3DE" for entity in sources + agenda}}
        payload = layout.edit(layout.STARTER_PAYLOAD, {"widgets": {"calendar": config}})
        self.assertEqual(layout.parse(payload)["widgets"]["calendar"], config)

    def test_custom_favorites_and_free_mdi_icons(self):
        item = {"entity": "light.study", "icon": "mdi:sofa", "action": "light.toggle"}
        payload = layout.edit(layout.STARTER_PAYLOAD, {"favorites": {"items": [item]},
                              "clock_area": {"badge": [{"entity": "sensor.test", "icon": "mdi:sofa"}]}})
        result = layout.parse(payload)
        self.assertTrue(result["favorites"]["enabled"])
        self.assertEqual(result["favorites"]["items"], [item])
        for invalid in ([item] * 9, [{**item, "action": "switch.toggle"}], [{**item, "action": "light.delete"}],
                        [{**item, "icon": "mdi:no-such-icon"}], [{**item, "action": {}}]):
            with self.subTest(items=invalid), self.assertRaises(ValueError):
                layout.edit(payload, {"favorites": {"items": invalid}})
        self.assertEqual(layout.parse(layout.edit(payload, {"favorites": {"items": []}}))["favorites"]["items"], [])

    def test_clock_and_mascot_are_enabled_when_saving_legacy_designs(self):
        for legacy_clock in (None, {}, {"enabled": False, "font": "outfit", "badge": []}):
            with self.subTest(clock_area=legacy_clock):
                original = {"version": 1, "blocks": [], "clock_area": legacy_clock,
                            "widgets": {"calendar": {"sources": ["calendar.personal"]}}}
                payload = layout.serialize(original)
                self.assertEqual(layout.parse(payload), original)
                edited = layout.parse(layout.edit(payload, {}))
                self.assertEqual(edited["clock_area"], {**(legacy_clock or {}), "enabled": True})
                self.assertEqual(edited["widgets"], original["widgets"])
        omitted = layout.serialize({"version": 1, "blocks": []})
        self.assertTrue(layout.parse(layout.edit(omitted, {}))["clock_area"]["enabled"])
        with self.assertRaisesRegex(ValueError, "enabled"):
            layout.edit(omitted, {"clock_area": {"enabled": False}})

    def test_retired_mascot_falls_back_to_avocado_in_saved_designs(self):
        payload = '{"version":1,"blocks":[],"clock_area":{"mascot":"turtle","font":"outfit"}}'
        old_revision = layout.revision(payload)
        self.assertEqual(layout.import_payload(payload, old_revision), payload)
        self.assertEqual(layout.parse(payload)["clock_area"]["mascot"], "habbit_avocado")
        edited = layout.edit(payload, {"clock_area": {"time_format": "12h"}})
        self.assertEqual(layout.parse(edited)["clock_area"]["mascot"], "habbit_avocado")
        self.assertEqual(layout.parse(edited)["clock_area"]["font"], "outfit")
        with self.assertRaisesRegex(ValueError, "mascot"):
            layout.edit(payload, {"clock_area": {"mascot": "turtle"}})
        self.assertEqual(layout.parse(layout.edit(payload, {"clock_area": {"mascot": "homie"}}))["clock_area"]["mascot"], "homie")

    def test_legacy_battery_entity_is_readable_but_cannot_be_saved(self):
        original = layout.serialize({
            "version": 1, "blocks": [], "header": {"battery_entity": "sensor.otro_dispositivo"}
        })
        self.assertEqual(layout.parse(original)["header"]["battery_entity"], "sensor.otro_dispositivo")
        edited = layout.edit(original, {"header": {"show_battery_percentage": False}})
        self.assertEqual(layout.parse(edited)["header"], {"show_battery_percentage": False})
        with self.assertRaisesRegex(ValueError, "battery_entity"):
            layout.edit(original, {"header": {"battery_entity": "sensor.otro_dispositivo"}})

    def test_starter_design_can_be_generated_without_an_existing_layout(self):
        new_design = layout.edit(layout.STARTER_PAYLOAD, {
            "header": {"weather_entity": "weather.home"},
            "clock_area": {"time_format": "12h"},
        })
        self.assertEqual(layout.parse(new_design), {
            "version": 1,
            "blocks": [],
            "favorites": {"enabled": False},
            "header": {"weather_entity": "weather.home"},
            "clock_area": {"enabled": True, "time_format": "12h"},
        })

    def test_factory_payload_matches_firmware(self):
        runtime = ROOT / "firmware/components/habbit_runtime/habbit_runtime.cpp"
        payload = re.search(r'install_\(R"\((\{[^\n]+\})\)", false\);', runtime.read_text(encoding="utf-8"))
        self.assertEqual(layout.FACTORY_PAYLOAD, payload[1])

    def test_import_rejects_other_revisions(self):
        payload = layout.serialize({"version": 1, "blocks": [], "clock_area": {"time_format": "12h"}})
        pretty = json.dumps(json.loads(payload), indent=2)
        self.assertEqual(layout.import_payload(pretty, layout.revision(payload)), payload)
        with self.assertRaisesRegex(ValueError, "revisión activa"):
            layout.import_payload(pretty, "00000000")

    def test_patch_preserves_sections_and_resolves_legacy_floating_setting(self):
        original = {
            "version": 1,
            "blocks": [],
            "header": {"language": "es", "weather_entity": "weather.home"},
            "clock_area": {"floating": False, "badge": [{"entity": "sensor.co2", "icon": "mdi:molecule-co2"}]},
            "widgets": {"calendar": {"sources": ["calendar.personal"]}},
        }
        edited = json.loads(
            layout.edit(layout.serialize(original), {
                "header": {"language": "en"},
                "clock_area": {"animation_effect": "floating"},
            })
        )
        self.assertEqual(edited["header"], {"language": "en", "weather_entity": "weather.home"})
        self.assertEqual(edited["clock_area"]["badge"], original["clock_area"]["badge"])
        self.assertEqual(edited["widgets"], original["widgets"])
        self.assertNotIn("floating", edited["clock_area"])
        self.assertEqual(edited["clock_area"]["animation_effect"], "floating")

    def test_rejects_invalid_fields_and_preserves_exact_noop_payload(self):
        original = '{ "version": 1, "blocks": [], "header": { "language": "es" }, "clock_area": { "enabled": true } }'
        self.assertEqual(layout.edit(original, {"header": {"language": "es"}}), original)
        with self.assertRaisesRegex(ValueError, "incompatible"):
            layout.edit(original, {"header": {"weather_entity": "light.invalid"}})
        with self.assertRaisesRegex(ValueError, "8 badges"):
            layout.edit(original, {"clock_area": {"badge": "invalid"}})

    def test_badges_preserve_conditions_history_and_other_sections(self):
        badges = [{"entity": "sensor.air", "icon": "mdi:molecule-co2",
                   "history_entity": "sensor.co2", "critical": {"op": "gt", "value": 1000},
                   "display": {"default": "OK", "rules": [{"op": "eq", "value": "poor", "text": "KO"}]}},
                  {"entity": "sensor.temperature", "icon": "mdi:thermometer", "decimals": 1,
                   "critical": {"op": "lt", "value": 10}}]
        source = layout.serialize({"version": 1, "blocks": [], "clock_area": {"font": "outfit"},
                                   "widgets": {"calendar": {"sources": ["calendar.home"]}}})
        result = layout.parse(layout.edit(source, {"clock_area": {"badge": badges}}))
        self.assertEqual(result["clock_area"]["badge"], badges)
        self.assertEqual(result["clock_area"]["font"], "outfit")
        self.assertEqual(result["widgets"], layout.parse(source)["widgets"])
        cleared = layout.parse(layout.edit(layout.serialize(result), {"clock_area": {"badge": []}}))
        self.assertEqual(cleared["clock_area"]["badge"], [])

    def test_invalid_badges_are_rejected_before_sending(self):
        badge = {"entity": "sensor.temperature", "icon": "mdi:thermometer"}
        invalid = [[badge] * 9, [{**badge, "entity": "light.test"}], [{**badge, "icon": "mdi:missing"}],
                   [{**badge, "decimals": True}], [{**badge, "critical": {"op": "gt", "value": "hot"}}],
                   [{**badge, "critical": {"op": "lt", "value": float("nan")}}],
                   [{**badge, "critical": {"op": "gt", "value": 10**400}}],
                   [{**badge, "display": {"default": "OK", "rules": [{"op": "eq", "value": "poor", "text": "é" * 41}]}}],
                   [{**badge, "display": {"default": "OK", "rules": [{"op": "eq", "value": "poor", "text": "KO"}] * 9}}]]
        for badges in invalid:
            with self.subTest(badges=badges), self.assertRaises(ValueError):
                layout.edit(layout.STARTER_PAYLOAD, {"clock_area": {"badge": badges}})
