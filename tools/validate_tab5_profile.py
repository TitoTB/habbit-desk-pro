"""Validate one real ESPHome profile without compiling or accessing a device."""
from pathlib import Path
import argparse,json

from esphome.config import read_config
from esphome.core import CORE

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('profile',type=Path)
parser.add_argument('--panel',required=True,choices=['ili9881c','st7121','st7123'])
parser.add_argument('--engineering-sample',action='store_true')
parser.add_argument('--output',type=Path)
parser.add_argument('--fixed-api-key',action='store_true',help='Validate an existing private development pairing instead of distributed firmware')
args=parser.parse_args()
CORE.config_path=args.profile.resolve()
config=read_config({})
if config is None:raise SystemExit('ESPHome validation failed')
expected={'ili9881c':('M5STACK-TAB5','gt911'),'st7121':('M5STACK-TAB5-ST7121','st7123'),'st7123':('M5STACK-TAB5-ST7123','st7123')}
model,touch=expected[args.panel]
screen=config['display'][0];controller=config['touchscreen'][0];ui=config['lvgl']
if isinstance(ui,list):ui=ui[0]
assert screen['model']==model,(screen['model'],model)
assert controller['platform']==touch,(controller['platform'],touch)
assert str(screen['id'])=='tab5_display'
assert str(controller['id'])=='tab5_touch'
assert str(controller['display'])=='tab5_display'
assert controller['interrupt_pin']['number']==23
assert controller['reset_pin']['number']==5
assert controller.get('on_touch') and controller.get('on_release')
assert ui['rotation']==90
assert str(config['esp32']['variant']).upper()=='ESP32P4'
assert bool(config['esp32'].get('engineering_sample',False))==args.engineering_sample
assert config.get('voice_assistant') and config.get('micro_wake_word')
assert config.get('api') and config.get('ota') and config.get('habbit_runtime')
assert 'encryption' in config['api']
assert config.get('provisioning')
if args.fixed_api_key:
    assert config['api']['encryption'].get('key'), 'Expected an existing private development key'
else:
    assert 'key' not in config['api']['encryption'], 'Distributed profiles must provision a unique API key'
assert config.get('habbit_artwork') and config.get('habbit_portal')
if args.panel=='ili9881c':assert 'ili9881c' in str(config['esphome']['build_path'])
report={'profile':str(args.profile),'panel':args.panel,'display_model':screen['model'],'touch_driver':touch,
        'rotation':ui['rotation'],'engineering_sample':args.engineering_sample,
        'build_path':str(config['esphome']['build_path']),'hostname':config['esphome']['name'],
        'touch_interrupt_pin':23,'touch_reset_ioexpander_pin':5,'ui_audio_api_and_setup_present':True,
        'api_pairing':'fixed-local-key' if config['api']['encryption'].get('key') else 'home-assistant-provisioning',
        'configuration_valid':True,'physical_compatibility_confirmed':False}
if args.output:
    args.output.parent.mkdir(parents=True,exist_ok=True)
    args.output.write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps(report,indent=2))
