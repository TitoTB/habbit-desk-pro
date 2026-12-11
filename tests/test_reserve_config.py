import importlib.util
from pathlib import Path
import unittest

spec=importlib.util.spec_from_file_location('reserve_layout',Path(__file__).resolve().parents[1]/'custom_components/habbit_desk_pro/layout.py')
layout=importlib.util.module_from_spec(spec);spec.loader.exec_module(layout)

class ReserveConfigTests(unittest.TestCase):
    def test_roundtrip_priority_and_disable_preserve_configuration(self):
        config={'entity':'sensor.tokens','capacity':20000,'title':'Tokens restantes','icon':'mdi:cpu-64-bit','segments':24,'unit':'tokens','show_quantity':True}
        payload=layout.edit(layout.STARTER_PAYLOAD,{'widgets':{'reserve':config,'active':['reserve'],'order':['reserve','goal','calendar','multimedia','vacuum','printer']}})
        self.assertEqual(layout.parse(payload)['widgets']['reserve'],config)
        disabled=layout.parse(layout.edit(payload,{'widgets':{'active':[]}}))
        self.assertEqual(disabled['widgets']['reserve'],config)
        self.assertEqual(disabled['widgets']['order'][0],'reserve')
        self.assertNotIn('reserve',layout.parse(layout.STARTER_PAYLOAD).get('widgets',{}))

    def test_battery_default_and_invalid_configuration(self):
        layout.validate_widget('reserve',{'entity':'sensor.battery'})
        for field,value in [('capacity',0),('capacity',-1),('capacity',float('inf')),('capacity',float('nan')),('capacity',10**1000),('capacity',True),('segments',9),('segments',33),('segments',24.5),('decimals',5),('show_quantity',1),('icon','mdi:not-a-real-habbit-icon'),('entity','light.study')]:
            with self.subTest(field=field,value=str(value)[:50]),self.assertRaises(ValueError):
                layout.validate_widget('reserve',{'entity':'sensor.tokens',field:value})

    def test_rejects_unknown_fields(self):
        with self.assertRaises(ValueError):layout.validate_widget('reserve',{'entity':'sensor.tokens','unexpected':True})
