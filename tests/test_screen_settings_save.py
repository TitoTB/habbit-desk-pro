"""Run the save handler with a fake HA service bus and real layout validation."""
import ast
import asyncio
import importlib.util
from pathlib import Path
from types import SimpleNamespace
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('settings_layout', ROOT/'custom_components/habbit_desk_pro/layout.py')
layout = importlib.util.module_from_spec(spec)
spec.loader.exec_module(layout)
metadata_spec = importlib.util.spec_from_file_location('settings_metadata', ROOT/'custom_components/habbit_desk_pro/device_metadata.py')
metadata = importlib.util.module_from_spec(metadata_spec)
metadata_spec.loader.exec_module(metadata)
bindings_spec = importlib.util.spec_from_file_location('settings_vacuum_bindings',ROOT/'custom_components/habbit_desk_pro/vacuum_bindings.py')
bindings = importlib.util.module_from_spec(bindings_spec)
bindings_spec.loader.exec_module(bindings)
firmware_source = ROOT / 'custom_components/habbit_desk_pro/firmware_update.py'
firmware_tree = ast.parse(firmware_source.read_text(encoding='utf-8'))
firmware_helpers = [
    node for node in firmware_tree.body
    if getattr(node, 'name', None) in {'FirmwareRequired', 'send_required'}
]


class ScreenSettingsSaveTests(unittest.TestCase):
    def run_save(self, changes):
        calls, errors, replies = [], [], []
        payload = layout.edit(layout.STARTER_PAYLOAD, {'settings': {'brightness': 65, 'volume': 0}})
        revision = layout.revision(payload)
        screen = SimpleNamespace(action='tab5_apply_layout', brightness_entity='light.tab5', volume_entity='media_player.tab5',assistant_entity='select.tab5_assistant',speech_end_entity='select.tab5_speech_end',voice_status_entity=None)
        async def service(domain, action, data, **kwargs):
            calls.append((domain, action, data))
        async def load(): return {}
        source = ast.parse((ROOT/'custom_components/habbit_desk_pro/editor.py').read_text(encoding='utf-8'))
        handler = next(item for item in source.body if isinstance(item, ast.AsyncFunctionDef) and item.name == 'save')
        handler.decorator_list = []
        namespace = {'layout': layout, 'DOMAIN': 'habbit_desk_pro',
                     'select_screen': lambda *_: (screen, revision), 'stored_payload': lambda *_: payload,
                     'Context': lambda **kw: kw, 'HomeAssistantError': RuntimeError,
                     'validate_assistant_option':metadata.validate_assistant_option,'validate_speech_end_option':metadata.validate_speech_end_option,
                     'entity_registry':SimpleNamespace(async_get=lambda _:SimpleNamespace(entities={})),
                     'vacuum_bindings_for_registry':bindings.vacuum_bindings_for_registry,'bind_vacuum_layout':bindings.bind_vacuum_layout}
        exec(compile(ast.Module(body=[*firmware_helpers, handler], type_ignores=[]), '<settings save>', 'exec'), namespace)
        hass = SimpleNamespace(data={'habbit_desk_pro': (SimpleNamespace(async_load=load), asyncio.Lock())},
                               services=SimpleNamespace(async_call=service),
                               states={'select.tab5_assistant':SimpleNamespace(state='preferred',attributes={'options':['preferred','Local','OpenAI']}),'select.tab5_speech_end':SimpleNamespace(state='default',attributes={'options':['default','relaxed','aggressive']})})
        connection = SimpleNamespace(user=SimpleNamespace(id='admin'),
                                     send_result=lambda *args: replies.append(args), send_error=lambda *args: errors.append(args),
                                     send_message=lambda msg: errors.append(msg['error']))
        asyncio.run(namespace['save'](hass, connection, {'id': 1, 'node': screen.action, 'revision': revision,
                                                     'replace': False, 'changes': changes}))
        return calls, errors, replies

    def test_explicit_levels_reapply_to_own_entities_even_if_json_is_unchanged(self):
        calls, errors, replies = self.run_save({'settings': {'brightness': 65, 'volume': 0}})
        self.assertFalse(errors)
        self.assertTrue(replies)
        self.assertEqual(calls, [('light', 'turn_on', {'entity_id': 'light.tab5', 'brightness_pct': 65}),
                                 ('media_player', 'volume_set', {'entity_id': 'media_player.tab5', 'volume_level': 0})])

    def test_unrelated_save_does_not_adjust_hardware_levels(self):
        calls, errors, replies = self.run_save({})
        self.assertEqual(calls, [])
        self.assertFalse(errors)
        self.assertTrue(replies)

    def test_invalid_levels_never_reach_the_service_bus(self):
        calls, errors, replies = self.run_save({'settings': {'volume': 101}})
        self.assertEqual(calls, [])
        self.assertTrue(errors)
        self.assertFalse(replies)

    def test_assistant_only_selects_own_pipeline_without_changing_design(self):
        calls, errors, replies = self.run_save({'assistant':{'option':'Local'}})
        self.assertFalse(errors)
        self.assertEqual(calls,[('select','select_option',{'entity_id':'select.tab5_assistant','option':'Local'})])
        self.assertNotIn('assistant',replies[0][1]['layout'])

    def test_invalid_assistant_blocks_other_hardware_changes(self):
        calls, errors, replies = self.run_save({'assistant':{'option':'Missing'},'settings':{'brightness':65,'volume':0}})
        self.assertEqual(calls,[])
        self.assertTrue(errors)
        self.assertFalse(replies)

    def test_speech_end_only_changes_own_ha_select(self):
        calls, errors, replies = self.run_save({'speech_end':{'option':'relaxed'}})
        self.assertFalse(errors)
        self.assertEqual(calls,[('select','select_option',{'entity_id':'select.tab5_speech_end','option':'relaxed'})])
        self.assertNotIn('speech_end',replies[0][1]['layout'])

    def test_old_firmware_is_rejected_before_applying_voice_settings(self):
        calls, errors, replies = self.run_save({'settings':{'voice':{'wake_enabled':True,'wake_models':['okay_nabu']}}})
        self.assertEqual(calls,[])
        self.assertFalse(replies)
        self.assertEqual(errors[0]['code'], 'firmware_required')
        self.assertIn('última versión compatible', errors[0]['message'])

    def test_invalid_settings_envelope_never_reaches_service_bus(self):
        for value in (None, 'voice', []):
            calls, errors, replies = self.run_save({'settings':value})
            self.assertEqual(calls,[])
            self.assertTrue(errors)
            self.assertFalse(replies)
