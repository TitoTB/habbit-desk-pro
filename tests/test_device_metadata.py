import importlib.util
from pathlib import Path
from types import SimpleNamespace
from datetime import datetime,timezone
import unittest

spec=importlib.util.spec_from_file_location('device_metadata',Path(__file__).resolve().parents[1]/'custom_components/habbit_desk_pro/device_metadata.py')
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
class DeviceMetadataTests(unittest.TestCase):
    def test_primary_assistant_selector_uses_device_and_unique_id_not_name(self):
        def entry(entity, device='tab5', uid='mac-pipeline', disabled=False, platform='esphome'):
            return SimpleNamespace(entity_id=entity,device_id=device,domain='select',original_name='Renamed',unique_id=uid,disabled=disabled,platform=platform)
        entries=[entry('select.tab5_assistant'),entry('select.other','other'),entry('select.second',uid='mac-pipeline_2'),entry('select.unrelated',uid='mac-pipeline',platform='other')]
        self.assertEqual(module.screen_level_entities(entries,'tab5'),{'assistant_entity':'select.tab5_assistant'})
        entries[0].disabled=True
        self.assertEqual(module.screen_level_entities(entries,'tab5'),{})

    def test_speech_end_and_voice_diagnostics_stay_on_selected_device(self):
        def entry(entity,device,domain,uid='',name=''):
            return SimpleNamespace(entity_id=entity,device_id=device,domain=domain,unique_id=uid,original_name=name,disabled=False,platform='esphome')
        entries=[entry('select.tab5_vad','tab5','select','mac-vad_sensitivity'),entry('select.other_vad','other','select','other-vad_sensitivity'),entry('sensor.tab5_voice','tab5','sensor',name='Estado de voz'),entry('sensor.other_voice','other','sensor',name='Estado de voz')]
        self.assertEqual(module.screen_level_entities(entries,'tab5'),{'speech_end_entity':'select.tab5_vad','voice_status_entity':'sensor.tab5_voice'})

    def test_assistant_state_and_option_validation(self):
        screen=SimpleNamespace(assistant_entity='select.tab5_assistant')
        hass=SimpleNamespace(states={'select.tab5_assistant':SimpleNamespace(state='preferred',attributes={'options':['preferred','Local','OpenAI']})})
        self.assertTrue(module.screen_assistant_state(hass,screen)['available'])
        self.assertEqual(module.validate_assistant_option(hass,screen,{'option':'Local'}),('select.tab5_assistant','Local'))
        for invalid in ({'option':'Unknown'},{'option':'Local','entity_id':'select.other'},'Local',{},None):
            with self.assertRaises(ValueError):module.validate_assistant_option(hass,screen,invalid)
        hass.states['select.tab5_assistant'].state='unavailable'
        self.assertFalse(module.screen_assistant_state(hass,screen)['available'])
        with self.assertRaises(ValueError):module.validate_assistant_option(hass,screen,{'option':'Local'})
        self.assertFalse(module.screen_assistant_state(hass,SimpleNamespace())['available'])

    def tank_entries(self):
        def entry(entity, device='dehumidifier', **extra):
            return SimpleNamespace(entity_id=entity,device_id=device,disabled=False,disabled_by=None,original_name='',name=None,original_device_class=None,**extra)
        return [entry('humidifier.study'),entry('binary_sensor.study_tank_full'),entry('sensor.study_tank'),entry('binary_sensor.other_tank_full','other')]

    def test_tank_sensor_belongs_to_device_and_explicit_alarm_takes_priority(self):
        entries=self.tank_entries();states={'humidifier.study':SimpleNamespace(attributes={'device_class':'dehumidifier'}),'sensor.study_tank':SimpleNamespace(attributes={'unit_of_measurement':'%'})}
        self.assertEqual(module.humidifier_tank_binding(entries,'humidifier.study',states),{'entity_id':'binary_sensor.study_tank_full','kind':'full'})
        entries[1].disabled=True
        self.assertEqual(module.humidifier_tank_binding(entries,'humidifier.study',states),{'entity_id':'sensor.study_tank','kind':'level'})

    def test_ambiguous_or_unregistered_tank_is_not_guessed(self):
        entries=self.tank_entries();entries.append(SimpleNamespace(entity_id='binary_sensor.study_second_tank_full',device_id='dehumidifier',disabled=False,original_name=''))
        self.assertIsNone(module.humidifier_tank_binding(entries,'humidifier.study',{}))
        self.assertIsNone(module.humidifier_tank_binding(entries,'humidifier.missing',{}))
        entries[0].device_id=None
        self.assertIsNone(module.humidifier_tank_binding(entries,'humidifier.study',{}))

    def test_humidifier_prefers_empty_alarm_and_metadata_exposes_binding(self):
        entries=self.tank_entries();entries.append(SimpleNamespace(entity_id='binary_sensor.study_tank_empty',device_id='dehumidifier',disabled=False,original_name=''))
        stamp=datetime(2026,12,9,tzinfo=timezone.utc);states={'humidifier.study':SimpleNamespace(attributes={'device_class':'humidifier'},last_updated=stamp)}
        data=module.device_metadata(SimpleNamespace(states=states),'humidifier.study',entries)
        self.assertEqual(data['tank'],{'entity_id':'binary_sensor.study_tank_empty','kind':'empty'})
        self.assertEqual(data['last_updated'],stamp.timestamp())

    def test_levels_belong_only_to_selected_screen(self):
        def entry(domain,name,device='tab5',disabled=False):
            return SimpleNamespace(domain=domain,original_name=name,device_id=device,disabled=disabled,entity_id=domain+'.'+device)
        entries=[entry('light','Brillo de pantalla'),entry('media_player','Altavoz'),
                 entry('light','Brillo de pantalla','other'),entry('light','Other light'),
                 entry('media_player','Altavoz','disabled',True)]
        self.assertEqual(module.screen_level_entities(entries,'tab5'),
                         {'brightness_entity':'light.tab5','volume_entity':'media_player.tab5'})
        self.assertEqual(module.screen_level_entities(entries,None),{})

    def test_reads_real_timestamp(self):
        stamp=datetime(2026,12,3,10,5,tzinfo=timezone.utc)
        hass=SimpleNamespace(states={'light.study':SimpleNamespace(last_updated=stamp)})
        self.assertEqual(module.device_metadata(hass,'light.study'),{'entity_id':'light.study','last_updated':stamp.timestamp()})
    def test_missing_entity_has_no_invented_timestamp(self):
        self.assertIsNone(module.device_metadata(SimpleNamespace(states={}), 'light.missing')['last_updated'])
