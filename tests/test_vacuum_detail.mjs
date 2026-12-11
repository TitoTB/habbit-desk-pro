import assert from 'node:assert/strict';
import {vacuumView} from '../custom_components/habbit_desk_pro/frontend/vacuum-detail.js';
const entity='vacuum.robot',item={entity,vacuum:{progress_entity:'sensor.progress',room_entity:'sensor.room',elapsed_entity:'sensor.elapsed',water_entity:'binary_sensor.water',error_entity:'sensor.error',last_clean_entity:'sensor.last'}};
const states={[entity]:{state:'cleaning',attributes:{friendly_name:'Robot',battery_level:84,supported_features:8192|4|16|8}},'sensor.progress':{state:'42'},'sensor.room':{state:'Salón'},'sensor.elapsed':{state:'1800',attributes:{unit_of_measurement:'s'}},'binary_sensor.water':{state:'off'},'sensor.error':{state:'none'},'sensor.last':{state:'2026-12-09T12:15:00+01:00'}};
let view=vacuumView(item,{},states,entity);
assert.equal(view.working,true);
for(const status of ['paused','docked','idle','error','unknown','unavailable']) {
  assert.equal(vacuumView(item,{}, {...states,[entity]:{...states[entity],state:status}},entity).working,false,status);
}
assert.equal(vacuumView(item,{}, {...states,[entity]:{...states[entity],state:'returning'}},entity).working,true);
assert.equal(view.state,'Limpiando');assert.equal(view.room,'Salón');assert.equal(view.progress,42);assert.equal(view.elapsed,'30 min');assert.equal(view.battery,'Batería: 84%');assert.equal(Object.hasOwn(view,'last'),false);assert.equal(view.hasError,false);assert.equal(view.lowWater,false);assert.ok(view.actions.every(action=>action.enabled));
states['sensor.progress'].state='0';states['binary_sensor.water'].state='on';states['sensor.error'].state='Cepillo bloqueado';
view=vacuumView(item,{},states,entity);assert.equal(view.progress,0);assert.equal(view.lowWater,true);assert.equal(view.hasError,true);
states['sensor.progress'].state='unavailable';states['binary_sensor.water'].state='unknown';states['sensor.error'].state='unknown';states[entity].state='unavailable';
view=vacuumView(item,{},states,entity);assert.equal(view.progress,null);assert.equal(view.water,'Depósito de agua');assert.equal(view.error,'Robot: --');assert.ok(view.actions.every(action=>!action.enabled));
const fallback={widgets:{vacuum:{entity,progress_entity:'sensor.widget'}}},fallbackStates={[entity]:{state:'docked',attributes:{supported_features:8192}},'sensor.widget':{state:'15'}};
view=vacuumView({entity},fallback,fallbackStates,entity);assert.equal(view.progress,15);assert.deepEqual(view.actions.map(action=>action.enabled),[true,false,false,false]);
assert.equal(vacuumView({entity,vacuum:{progress_entity:''}},fallback,fallbackStates,entity).progress,null);
assert.equal(vacuumView({entity},fallback,fallbackStates,'vacuum.other').progress,null);
const group={entity:'light.desk',entities:['light.desk',entity,'vacuum.other'],vacuum:{progress_entity:'sensor.widget'}};
assert.equal(vacuumView(group,{},fallbackStates,entity).progress,15);assert.equal(vacuumView(group,{},fallbackStates,'vacuum.other').progress,null);
const cache=new Map();
const readingStates={[entity]:{state:'docked',attributes:{battery_level:0,supported_features:8220}},'binary_sensor.water':{state:'off'}};
view=vacuumView(item,{},readingStates,entity,true,cache);
assert.equal(view.battery,'Batería: 0%');assert.equal(view.water,'Depósito de agua');assert.equal(view.lowWater,false);
assert.deepEqual(view.actions.map(action=>action.opacity),[1,.5,.5,.5]);
for(const status of ['unknown','unavailable','',null]){
  readingStates[entity]={state:'paused',attributes:{battery_level:status,supported_features:8220}};
  readingStates['binary_sensor.water'].state=status;
  view=vacuumView(item,{},readingStates,entity,true,cache);
  assert.equal(view.battery,'Batería: 0%');assert.equal(view.water,'Depósito de agua');assert.equal(view.lowWater,false);
  assert.deepEqual(view.actions.map(action=>action.opacity),[1,.5,.5,.5]);
}
readingStates[entity]={state:'cleaning',attributes:{battery_level:78,supported_features:8220}};
readingStates['binary_sensor.water'].state='on';
view=vacuumView(item,{},readingStates,entity,true,cache);
assert.deepEqual(view.actions.map(action=>action.opacity),[1,1,1,1]);
assert.equal(view.battery,'Batería: 78%');assert.equal(view.water,'Depósito de agua');
readingStates[entity].attributes.battery_level=101;readingStates['binary_sensor.water'].state='unavailable';
view=vacuumView(item,{},readingStates,entity,true,cache);
assert.equal(view.battery,'Batería: 78%');assert.equal(view.lowWater,true);
view=vacuumView(item,{},readingStates,'vacuum.other',true,cache);
assert.equal(view.battery,'Batería: --');assert.equal(view.water,'Depósito de agua');
view=vacuumView({...item,vacuum:{water_entity:'binary_sensor.other'}},{},readingStates,entity,true,cache);
assert.equal(view.water,'Depósito de agua');
console.log('PASS aspirador: sensores, cero, avisos, datos ausentes, capacidades, fallback y grupos independientes');

const independent={entity,vacuum:{battery_entity:'sensor.robot_battery',water_entity:'binary_sensor.water'}};
const separateStates={[entity]:{state:'docked',attributes:{battery_level:92,cleaning_progress:12,cleaning_time:4}},'sensor.robot_battery':{state:'63'},'binary_sensor.water':{state:'off'}};
const separateCache=new Map();
view=vacuumView(independent,{},separateStates,entity,true,separateCache);
assert.equal(view.battery,'Batería: 63%');assert.equal(view.water,'Depósito de agua');
separateStates['sensor.robot_battery'].state='unavailable';separateStates['binary_sensor.water'].state='unknown';
view=vacuumView(independent,{},separateStates,entity,true,separateCache);
assert.equal(view.battery,'Batería: 63%');assert.equal(view.water,'Depósito de agua');
assert.equal(vacuumView({...independent,vacuum:{...independent.vacuum,battery_entity:'sensor.other'}},{},separateStates,entity,true,separateCache).battery,'Batería: --');
view=vacuumView({entity,vacuum:{battery_entity:'',elapsed_entity:'',progress_entity:''}},{},separateStates,entity);
assert.equal(view.battery,'Batería: 92%');assert.equal(view.elapsed,'4 min');assert.equal(view.progress,12);
assert.equal(view.water,'Depósito de agua');
console.log('PASS independent battery sensor, retained readings by source, empty bindings and attribute fallback');

const roomCache=new Map(),roomItem={entity,vacuum:{room_entity:'sensor.room'}};
const roomStates={[entity]:{state:'cleaning',attributes:{}},'sensor.room':{state:'Salón'}};
assert.equal(vacuumView(roomItem,{},roomStates,entity,true,roomCache).room,'Salón');
roomStates[entity].state='docked';
for(const state of ['unknown','unavailable','','   ','None','null',null]){
  roomStates['sensor.room'].state=state;
  const retained=vacuumView(roomItem,{},roomStates,entity,true,roomCache);
  assert.equal(retained.state,'En la base');assert.equal(retained.room,'Salón');
}
roomStates['sensor.room'].state='Cocina';
assert.equal(vacuumView(roomItem,{},roomStates,entity,true,roomCache).room,'Cocina');
delete roomStates['sensor.room'];
assert.equal(vacuumView(roomItem,{},roomStates,entity,true,roomCache).room,'Cocina');
assert.equal(vacuumView(roomItem,{},roomStates,'vacuum.other',true,roomCache).room,'');
assert.equal(vacuumView({...roomItem,vacuum:{room_entity:'sensor.other'}},{},roomStates,entity,true,roomCache).room,'');
const attributeItem={entity},attributeStates={[entity]:{state:'cleaning',attributes:{current_room:'Despacho'}}};
assert.equal(vacuumView(attributeItem,{},attributeStates,entity,true,roomCache).room,'Despacho');
attributeStates[entity]={state:'docked',attributes:{current_room:'unknown'}};
assert.equal(vacuumView(attributeItem,{},attributeStates,entity,true,roomCache).room,'Despacho');
assert.equal(vacuumView(roomItem,{},roomStates,entity,true,new Map()).room,'');
console.log('PASS última habitación: base, lecturas ausentes, cambio de habitación, aislamiento por robot/fuente y atributo');
