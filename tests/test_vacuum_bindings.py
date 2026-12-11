import importlib.util
from pathlib import Path
import unittest

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('vacuum_bindings',ROOT/'custom_components/habbit_desk_pro/vacuum_bindings.py')
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
layout_spec=importlib.util.spec_from_file_location('wire_layout',ROOT/'custom_components/habbit_desk_pro/layout.py')
layout=importlib.util.module_from_spec(layout_spec);layout_spec.loader.exec_module(layout)

def entry(entity, key=None, device='robot', **extra):
    return dict(entity_id=entity,translation_key=key,device_id=device,**extra)

class VacuumBindingsTests(unittest.TestCase):
    def entries(self):return [entry('vacuum.robot'),entry('sensor.renamed_percent','clean_percent'),entry('sensor.renamed_room','current_room'),entry('sensor.renamed_time','cleaning_time'),entry('sensor.renamed_error','vacuum_error'),entry('sensor.robot_total_cleaning_time','total_cleaning_time'),entry('sensor.other_progress','clean_percent','other')]
    def test_registered_device_keys_resolve_readings_without_attributes(self):
        self.assertEqual(module.vacuum_bindings_for_registry(self.entries())['vacuum.robot'],{
            'progress_entity':'sensor.renamed_percent','room_entity':'sensor.renamed_room','elapsed_entity':'sensor.renamed_time','error_entity':'sensor.renamed_error'})
    def test_disabled_ambiguous_and_other_device_are_not_guessed(self):
        entries=self.entries();entries[1]['disabled_by']='user';entries.append(entry('sensor.second_room','current_room'))
        bindings=module.vacuum_bindings_for_registry(entries)['vacuum.robot']
        self.assertNotIn('progress_entity',bindings);self.assertNotIn('room_entity',bindings)
        entries[0]['device_id']=None
        self.assertNotIn('vacuum.robot',module.vacuum_bindings_for_registry(entries))
    def test_spanish_name_fallback_ignores_total_cleaning_time(self):
        entries=[entry('vacuum.robot'),entry('sensor.robot_progreso_de_la_limpieza'),entry('sensor.robot_habitacion_actual'),entry('sensor.robot_tiempo_de_limpieza'),entry('sensor.robot_tiempo_total_de_limpieza')]
        bindings=module.vacuum_bindings_for_registry(entries)['vacuum.robot']
        self.assertEqual(bindings['elapsed_entity'],'sensor.robot_tiempo_de_limpieza')
        self.assertEqual(bindings['room_entity'],'sensor.robot_habitacion_actual')
        self.assertEqual(bindings['progress_entity'],'sensor.robot_progreso_de_la_limpieza')
    def test_fills_group_and_shortcut_without_overwriting_manual_sources(self):
        item={'entity':'switch.group','entities':['switch.group','vacuum.robot'],'vacuum':{'battery_entity':'sensor.battery','water_entity':'binary_sensor.water','progress_entity':'sensor.custom','room_entity':''}}
        layout={'favorites':{'devices':[item],'items':[item]}}
        resolved=module.bind_vacuum_layout(layout,module.vacuum_bindings_for_registry(self.entries()))
        for key in ('devices','items'):
            config=resolved['favorites'][key][0]['vacuum']
            self.assertEqual(config['battery_entity'],'sensor.battery');self.assertEqual(config['water_entity'],'binary_sensor.water')
            self.assertEqual(config['progress_entity'],'sensor.custom');self.assertEqual(config['room_entity'],'sensor.renamed_room')
        self.assertEqual(item['vacuum']['room_entity'],'')
    def test_detected_readings_serialize_into_existing_firmware_contract(self):
        value={'version':1,'blocks':[],'favorites':{'devices':[{'entity':'vacuum.robot','icon':'mdi:robot-vacuum','action':'detail'}]}}
        payload=layout.serialize(module.bind_vacuum_layout(value,module.vacuum_bindings_for_registry(self.entries())))
        saved=layout.parse(payload)['favorites']['devices'][0]['vacuum']
        self.assertEqual(saved['progress_entity'],'sensor.renamed_percent');self.assertEqual(saved['elapsed_entity'],'sensor.renamed_time')

if __name__=='__main__':unittest.main()
