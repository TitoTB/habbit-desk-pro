"""Exercise save confirmation independently of Home Assistant's installation."""
import ast
from pathlib import Path
from types import SimpleNamespace
from datetime import datetime, timedelta, timezone
import unittest

ROOT = Path(__file__).resolve().parents[1]


class SaveConfirmationTests(unittest.TestCase):
    def wait_function(self, revision, sleep):
        source = ast.parse((ROOT / 'custom_components/habbit_desk_pro/editor.py').read_text(encoding='utf-8'))
        function = next(node for node in source.body if isinstance(node, ast.AsyncFunctionDef) and node.name == 'wait_for_save')
        namespace = {'active_revision': revision, 'asyncio': SimpleNamespace(sleep=sleep)}
        exec(compile(ast.Module(body=[function], type_ignores=[]), '<save confirmation>', 'exec'), namespace)
        return namespace['wait_for_save']

    def test_repeated_old_rejection_is_reported_instead_of_timeout(self):
        started = datetime.now(timezone.utc)
        message = 'Rechazado: limite de suscripciones; reinicia y vuelve a aplicar'
        state = SimpleNamespace(state=message, last_updated=started - timedelta(minutes=10))
        hass = SimpleNamespace(states=SimpleNamespace(get=lambda _: state))
        async def tick(_):
            return
        wait = self.wait_function(lambda *_: '87654321', tick)
        with self.assertRaisesRegex(ValueError, 'limite de suscripciones'):
            wait(hass, SimpleNamespace(status_entity='sensor.status'), '87654321', '12345678', started).send(None)

    def test_reboot_can_take_longer_than_the_old_eight_second_timeout(self):
        started = datetime.now(timezone.utc)
        counter = [0]
        state = SimpleNamespace(state='unavailable', last_updated=started)
        async def tick(_):
            counter[0] += 1
            if counter[0] == 40:
                state.state = 'Diseno cargado'
        wait = self.wait_function(lambda *_: '12345678' if counter[0] >= 40 else None, tick)
        hass = SimpleNamespace(states=SimpleNamespace(get=lambda _: state))
        with self.assertRaises(StopIteration):
            wait(hass, SimpleNamespace(status_entity='sensor.status'), '87654321', '12345678', started).send(None)
        self.assertEqual(counter[0], 40)

    def test_loaded_expected_revision_confirms_save_after_reboot(self):
        source = ast.parse((ROOT / 'custom_components/habbit_desk_pro/editor.py').read_text(encoding='utf-8'))
        function = next(node for node in source.body if isinstance(node, ast.AsyncFunctionDef) and node.name == 'wait_for_save')
        async def unexpected_wait(_):
            self.fail('The expected persisted revision must confirm without waiting.')
        namespace = {'active_revision': lambda *_: '12345678', 'asyncio': SimpleNamespace(sleep=unexpected_wait)}
        exec(compile(ast.Module(body=[function], type_ignores=[]), '<save confirmation>', 'exec'), namespace)
        for status in ('Aplicado y guardado', 'Diseno cargado'):
            with self.subTest(status=status):
                hass = SimpleNamespace(states=SimpleNamespace(get=lambda _: SimpleNamespace(state=status)))
                screen = SimpleNamespace(status_entity='sensor.status')
                confirmation = namespace['wait_for_save'](hass, screen, '87654321', '12345678', None)
                with self.assertRaises(StopIteration):
                    confirmation.send(None)
