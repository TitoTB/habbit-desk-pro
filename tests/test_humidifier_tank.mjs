import assert from 'node:assert/strict';
import {humidifierTankBinding,humidifierTankView} from '../custom_components/habbit_desk_pro/frontend/humidifier-tank.js';
const registry={
  'humidifier.study':{device_id:'study'},'binary_sensor.study_tank_full':{device_id:'study'},
  'sensor.study_tank':{device_id:'study'},'binary_sensor.other_tank_full':{device_id:'other'}
};
const states={'humidifier.study':{state:'on',attributes:{device_class:'dehumidifier'}},'binary_sensor.study_tank_full':{state:'off'},'sensor.study_tank':{state:'60',attributes:{unit_of_measurement:'%'}}};
const binding=humidifierTankBinding(registry,'humidifier.study',states);
assert.deepEqual(binding,{entity_id:'binary_sensor.study_tank_full',kind:'full'});
assert.equal(humidifierTankView(binding,states).text,'Depósito OK');
assert.equal(humidifierTankView(binding,states).alarm,false);
states[binding.entity_id].state='on';assert.equal(humidifierTankView(binding,states).text,'Depósito lleno');
assert.equal(humidifierTankView(binding,states).icon,'mdi:water-alert-outline');
assert.equal(humidifierTankView(binding,states).alarm,true);
for(const state of ['unknown','unavailable','',null]){states[binding.entity_id].state=state;assert.equal(humidifierTankView(binding,states).available,false);}
assert.equal(humidifierTankView({entity_id:'binary_sensor.empty',kind:'empty'},{'binary_sensor.empty':{state:'on'}}).text,'Depósito vacío');
assert.equal(humidifierTankView({entity_id:'sensor.level',kind:'level'},{'sensor.level':{state:'0'}}).text,'Depósito 0%');
assert.equal(humidifierTankView({entity_id:'sensor.level',kind:'level'},{'sensor.level':{state:'65.5'}},false).text,'Tank 65.5%');
assert.equal(humidifierTankView({entity_id:'sensor.level',kind:'level'},{'sensor.level':{state:'101'}}).available,false);
assert.equal(humidifierTankBinding({...registry,'binary_sensor.second_tank_full':{device_id:'study'}},'humidifier.study',states),null);
assert.equal(humidifierTankBinding({},'humidifier.study',states),null);
registry['binary_sensor.study_tank_full'].disabled_by='user';assert.deepEqual(humidifierTankBinding(registry,'humidifier.study',states),{entity_id:'sensor.study_tank',kind:'level'});
console.log('PASS depósito: mismo dispositivo, selección segura, lleno/vacío/nivel y datos ausentes');
