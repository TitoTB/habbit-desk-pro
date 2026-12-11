import assert from 'node:assert/strict';
import {withVacuumBindings,vacuumBindingsPending} from '../custom_components/habbit_desk_pro/frontend/vacuum-bindings.js';
globalThis.FontFace=class {};globalThis.document={fonts:{add(){}}};
const {widgetViews}=await import('../custom_components/habbit_desk_pro/frontend/preview.js');
const {vacuumView}=await import('../custom_components/habbit_desk_pro/frontend/vacuum-detail.js');
const item={entity:'vacuum.robot',vacuum:{battery_entity:'sensor.battery',water_entity:'binary_sensor.water'}};
const config={devices:[item],items:[item]};
const bindings={'vacuum.robot':{progress_entity:'sensor.progress',room_entity:'sensor.room',elapsed_entity:'sensor.time',error_entity:'sensor.error'}};
const resolved=withVacuumBindings(config,bindings);
assert.equal(vacuumBindingsPending(config,bindings),true);assert.equal(vacuumBindingsPending(resolved,bindings),false);
assert.equal(item.vacuum.progress_entity,undefined);assert.equal(resolved.devices[0].vacuum.battery_entity,'sensor.battery');
const states={'vacuum.robot':{state:'cleaning',attributes:{}},'sensor.progress':{state:'43'},'sensor.room':{state:'Salón'},'sensor.time':{state:'1800',attributes:{unit_of_measurement:'s'}},'sensor.battery':{state:'78'}};
const widgets={vacuum:{device_entity:'vacuum.robot'},active:['vacuum']};
const view=widgetViews(widgets,states,Date.now(),'Europe/Madrid',true,false,resolved.devices)[0];
assert.equal(view.percent,'43%');assert.match(view.detail,/Salón.*30 min/);
const detail=vacuumView(resolved.devices[0],{widgets},states,'vacuum.robot');
assert.equal(detail.progress,43);assert.equal(detail.room,'Salón');assert.equal(detail.elapsed,'30 min');assert.equal(detail.battery,'Batería: 78%');
assert.deepEqual(withVacuumBindings(config,{}),config);
globalThis.HTMLElement=class {};
const components=new Map();globalThis.customElements={get:key=>components.get(key),define:(key,value)=>components.set(key,value)};
await import('../custom_components/habbit_desk_pro/frontend/editor.js');
const Editor=components.get('habbit-desk-pro-editor'),editor=Object.create(Editor.prototype),controls=new Map();
let sent;
Object.assign(editor,{layout:{favorites:config},changes:{},target:{node:'tab5_apply_layout',vacuum_bindings:bindings},revision:'old',creating:false,isBusy:false,
  $(id){if(!controls.has(id))controls.set(id,{dataset:{}});return controls.get(id);},message(){},
  async request(command,args){sent={command,args};return {revision:'new',layout:{favorites:resolved}};},
  showDraft(value){this.layout=value;this.changes={};},error(error){throw error;}});
editor.updateControls();assert.equal(controls.get('save').disabled,false);assert.equal(controls.get('reset').disabled,true);
await editor.save();
assert.equal(sent.command,'save');assert.deepEqual(sent.args.changes,{});assert.equal(editor.deviceBindingsPending(),false);
console.log('PASS registry bindings feed widget and device detail when vacuum attributes are absent, preserving draft and manual fields');
