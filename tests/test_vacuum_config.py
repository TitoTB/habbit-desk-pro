import importlib.util
from pathlib import Path
import unittest

spec = importlib.util.spec_from_file_location('vacuum_layout', Path(__file__).resolve().parents[1] / 'custom_components/habbit_desk_pro/layout.py')
layout = importlib.util.module_from_spec(spec)
spec.loader.exec_module(layout)


class VacuumConfigTests(unittest.TestCase):
    def test_bindings_and_mixed_group(self):
        device = {'entity': 'light.desk', 'entities': ['light.desk', 'vacuum.robot'], 'icon': 'mdi:robot-vacuum', 'action': 'detail',
                  'vacuum': {'progress_entity': 'sensor.progress', 'room_entity': 'sensor.room', 'elapsed_entity': 'sensor.elapsed',
                             'last_clean_entity': 'sensor.last', 'water_entity': 'binary_sensor.water', 'error_entity': 'sensor.error'}}
        layout.validate_devices([device])
        result = layout.parse(layout.edit(layout.STARTER_PAYLOAD, {'favorites': {'devices': [device]}}))
        self.assertEqual(result['favorites']['devices'][0]['vacuum'], device['vacuum'])
        device['vacuum']['room_entity'] = ''
        layout.validate_devices([device])

    def test_invalid_bindings_and_missing_robot(self):
        device = {'entity': 'vacuum.robot', 'icon': 'mdi:robot-vacuum', 'action': 'detail', 'vacuum': {'water_entity': 'switch.water'}}
        with self.assertRaises(ValueError): layout.validate_devices([device])
        device['vacuum'] = {'bad_key': 'sensor.state'}
        with self.assertRaises(ValueError): layout.validate_devices([device])
        device.update(entity='switch.robot', vacuum={})
        with self.assertRaises(ValueError): layout.validate_devices([device])


if __name__ == '__main__': unittest.main()
