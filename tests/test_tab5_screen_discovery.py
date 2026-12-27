"""Both Tab5 revisions may share a display name without sharing their design."""
import ast
from pathlib import Path
import re
from types import SimpleNamespace
import unittest

ROOT=Path(__file__).resolve().parents[1]


class Tab5ScreenDiscoveryTests(unittest.TestCase):
    def setUp(self):
        self.registry=[]
        self.devices={}
        self.entries=[]
        self.services=set()
        self.states={}
        fields='name action revision_entity status_entity battery_entity brightness_entity volume_entity assistant_entity speech_end_entity voice_status_entity'.split()
        entities=SimpleNamespace(async_get=lambda hass:self.registry,
            async_entries_for_config_entry=lambda registry,entry:[item for item in registry if item.config_entry_id==entry])
        devices=SimpleNamespace(async_get=lambda hass:SimpleNamespace(async_get=self.devices.get))
        self.namespace={'entity_registry':entities,'device_registry':devices,'re':re,
            'Screen':lambda *args:SimpleNamespace(**dict(zip(fields,args))),
            'BUILT_IN_LAYOUTS':{},'layout':SimpleNamespace(revision=lambda payload:'3a33af32' if payload=='saved design' else 'mismatch'),
            'screen_level_entities':lambda entries,device:{'brightness_entity':'light.'+device,'volume_entity':'media_player.'+device}}
        source=ast.parse((ROOT/'custom_components/habbit_desk_pro/editor.py').read_text(encoding='utf-8'))
        functions=[node for node in source.body if isinstance(node,ast.FunctionDef) and node.name in ('screens','active_revision','select_screen','stored_payload')]
        exec(compile(ast.Module(body=functions,type_ignores=[]),'editor.py','exec'),self.namespace)
        self.hass=SimpleNamespace(config_entries=SimpleNamespace(async_loaded_entries=lambda domain:self.entries),
            services=SimpleNamespace(has_service=lambda domain,action:action in self.services),states=self.states)
        for node,model,revision in [('habbit-desk-pro','ST7121','3a33af32'),('habbit-desk-pro-ili9881c','ILI9881C','abc12345')]:
            self.devices[node]=SimpleNamespace(name_by_user=None,name='Habbit Desk PRO',model=model)
            self.entries.append(SimpleNamespace(entry_id=node,title='Habbit Desk PRO',runtime_data=SimpleNamespace(device_info=SimpleNamespace(name=node))))
            self.services.add(node.replace('-','_')+'_apply_layout')
            for key,caption in [('revision','Revision del diseno'),('status','Estado del diseno'),('battery','Batería de la Tab5')]:
                entity_id='sensor.'+node.replace('-','_')+'_'+key
                self.registry.append(SimpleNamespace(config_entry_id=node,device_id=node,domain='sensor',disabled=False,original_name=caption,entity_id=entity_id))
                self.states[entity_id]=SimpleNamespace(state=revision if key=='revision' else 'Diseno cargado')

    def test_both_panels_with_same_name_have_independent_actions_and_entities(self):
        screens=list(self.namespace['screens'](self.hass))
        self.assertEqual(len(screens),2)
        self.assertEqual([screen.name for screen in screens],['Habbit Desk PRO']*2)
        self.assertEqual(len({screen.action for screen in screens}),2)
        for screen,node in zip(screens,['habbit_desk_pro','habbit_desk_pro_ili9881c']):
            self.assertEqual(screen.revision_entity,'sensor.'+node+'_revision')
            self.assertEqual(screen.battery_entity,'sensor.'+node+'_battery')
        selected,revision=self.namespace['select_screen'](self.hass,'habbit_desk_pro_ili9881c_apply_layout')
        self.assertEqual(revision,'abc12345')
        self.assertEqual(selected.volume_entity,'media_player.habbit-desk-pro-ili9881c')

    def test_offline_legacy_screen_does_not_hide_the_st7121(self):
        self.services.remove('habbit_desk_pro_ili9881c_apply_layout')
        self.assertEqual([screen.action for screen in self.namespace['screens'](self.hass)],['habbit_desk_pro_apply_layout'])
        with self.assertRaises(ValueError):
            self.namespace['select_screen'](self.hass,'habbit_desk_pro_ili9881c_apply_layout')

    def test_public_node_can_recover_the_matching_legacy_design(self):
        stored_payload = self.namespace['stored_payload']
        data = {'habbit_desk_pro_apply_layout': {'3a33af32': 'saved design', 'deadbeef': 'mismatch'}}
        node = 'habbit_desk_pro_e2ecda_apply_layout'
        self.assertEqual(stored_payload(data, node, '3a33af32'), 'saved design')
        self.assertIsNone(stored_payload(data, node, 'deadbeef'))
        self.assertIsNone(stored_payload(data, 'other_e2ecda_apply_layout', '3a33af32'))
        data[node] = {'3a33af32': 'current node copy'}
        self.assertEqual(stored_payload(data, node, '3a33af32'), 'current node copy')


if __name__=='__main__':unittest.main()
