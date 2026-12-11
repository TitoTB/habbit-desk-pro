import importlib.util
import json
from pathlib import Path
import unittest

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('widget_layout',ROOT/'custom_components/habbit_desk_pro/layout.py')
layout=importlib.util.module_from_spec(spec);spec.loader.exec_module(layout)

PRINTER={'entity':'switch.printer','icon':'mdi:printer-3d','action':'detail','printer':{'state_entity':'sensor.printer_state','progress_entity':'sensor.print_progress'}}
ROBOT={'entity':'vacuum.robot','icon':'mdi:robot-vacuum','action':'detail','vacuum':{'progress_entity':'sensor.clean_progress','room_entity':'select.room'}}

class DeviceWidgetTests(unittest.TestCase):
 def test_robot_battery_sensor_binding(self):
  robot={**ROBOT,'vacuum':{'battery_entity':'sensor.robot_battery','water_entity':'binary_sensor.water'}}
  saved=layout.parse(layout.serialize({'version':1,'blocks':[],'favorites':{'enabled':True,'devices':[robot]}}))
  layout.validate_devices(saved['favorites']['devices'])
  self.assertEqual(saved['favorites']['devices'][0]['vacuum']['battery_entity'],'sensor.robot_battery')
  robot['vacuum']['battery_entity']='light.invalid'
  with self.assertRaises(ValueError):layout.validate_devices([robot])
 def base(self):return layout.serialize({'version':1,'blocks':[],'favorites':{'enabled':True,'devices':[PRINTER,ROBOT]}})
 def test_links_without_duplicate_entity_configuration(self):
  saved=layout.parse(layout.edit(self.base(),{'widgets':{'printer':{'device_entity':'switch.printer'},'vacuum':{'device_entity':'vacuum.robot'},'active':['printer','vacuum']}}))
  self.assertEqual(saved['widgets']['printer'],{'device_entity':'switch.printer'})
  self.assertEqual(saved['widgets']['active'],['printer','vacuum'])
 def test_cannot_activate_missing_or_incompatible_device(self):
  for kind,device in [('printer',''),('printer','vacuum.robot'),('vacuum','switch.printer'),('vacuum','vacuum.missing')]:
   with self.subTest(kind=kind,device=device),self.assertRaisesRegex(ValueError,'Vincula'):
    layout.edit(self.base(),{'widgets':{kind:{'device_entity':device},'active':[kind]}})
  with self.assertRaisesRegex(ValueError,'Vincula'):layout.edit(self.base(),{'widgets':{'active':['printer']}})
 def test_device_removal_disables_widget_but_keeps_title_and_link(self):
  initial=layout.edit(self.base(),{'widgets':{'printer':{'device_entity':'switch.printer','title':'Mi impresión'},'active':['printer','calendar']}})
  saved=layout.parse(layout.edit(initial,{'favorites':{'devices':[ROBOT]}}))
  self.assertEqual(saved['widgets']['active'],['calendar'])
  self.assertEqual(saved['widgets']['printer'],{'device_entity':'switch.printer','title':'Mi impresión'})
 def test_legacy_sensors_migrate_once_and_device_settings_take_precedence(self):
  original=json.loads(self.base());original['favorites']['devices'][0]['printer']={}
  original['widgets']={'printer':{'device_entity':'switch.printer','entity':'sensor.old_state','progress_entity':'sensor.old_progress'},'active':['printer']}
  saved=layout.parse(layout.edit(layout.serialize(original),{}))
  self.assertEqual(saved['favorites']['devices'][0]['printer'],{'state_entity':'sensor.old_state','progress_entity':'sensor.old_progress'})
  self.assertEqual(saved['widgets']['printer'],{'device_entity':'switch.printer'})
  devices=saved['favorites']['devices'];devices[0]['printer']['progress_entity']='sensor.new_progress'
  saved=layout.parse(layout.edit(layout.serialize(saved),{'favorites':{'devices':devices}}))
  self.assertEqual(saved['favorites']['devices'][0]['printer']['progress_entity'],'sensor.new_progress')
  self.assertNotIn('progress_entity',saved['widgets']['printer'])
 def test_grouped_robot_uses_the_configured_group(self):
  group={**ROBOT,'entity':'switch.group','entities':['switch.group','vacuum.robot']}
  saved=layout.parse(layout.edit(self.base(),{'favorites':{'devices':[group]},'widgets':{'vacuum':{'device_entity':'switch.group'},'active':['vacuum']}}))
  self.assertEqual(saved['widgets']['vacuum']['device_entity'],'switch.group')

if __name__=='__main__':unittest.main()
