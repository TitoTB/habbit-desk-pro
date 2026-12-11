import assert from 'node:assert/strict';
import {compatibleWidgetDevices,linkedWidgetDevice,resolveDeviceWidget} from '../custom_components/habbit_desk_pro/frontend/device-widgets.js';
globalThis.document={fonts:{add(){}}};globalThis.FontFace=class {};
const {widgetViews}=await import('../custom_components/habbit_desk_pro/frontend/preview.js');
const printer={entity:'switch.printer',name:'Impresora',printer:{state_entity:'sensor.state',progress_entity:'sensor.progress'},action:'detail'};
const vacuum={entity:'switch.group',entities:['switch.group','vacuum.robot'],vacuum:{},name:'Limpieza'};
const devices=[printer,vacuum,{entity:'light.study'}],config={device_entity:'switch.printer',hide_when_idle:false};
assert.deepEqual(compatibleWidgetDevices('printer',devices),[printer]);
assert.deepEqual(compatibleWidgetDevices('vacuum',devices),[vacuum]);
assert.equal(linkedWidgetDevice('printer',{device_entity:'light.study'},devices),null);
assert.equal(resolveDeviceWidget('printer',config,[]),null);
assert.equal(resolveDeviceWidget('printer',config,devices).progress_entity,'sensor.progress');
printer.printer.progress_entity='sensor.changed';
assert.equal(resolveDeviceWidget('printer',config,devices).progress_entity,'sensor.changed');
const states={'sensor.state':{state:'printing'},'sensor.changed':{state:'42'},'switch.printer':{state:'on'},'vacuum.robot':{state:'cleaning',attributes:{cleaning_progress:72,current_room:'Estudio',cleaning_time:12}}};
const widgets={printer:config,vacuum:{device_entity:'switch.group'},active:['printer','vacuum']};
let views=widgetViews(widgets,states,Date.now(),'Europe/Madrid',true,false,devices);
assert.equal(views.find(v=>v.kind==='printer').percent,'42%');
printer.printer.finish_entity='sensor.remaining';states['sensor.remaining']={state:'125',attributes:{unit_of_measurement:'s'}};
views=widgetViews(widgets,states,Date.now(),'Europe/Madrid',true,false,devices);
assert.match(views.find(v=>v.kind==='printer').detail,/Termina en 3 min/);
assert.equal(views.find(v=>v.kind==='vacuum').percent,'72%');
assert.match(views.find(v=>v.kind==='vacuum').detail,/Estudio.*12 min/);
assert.equal(widgetViews(widgets,states,Date.now(),'Europe/Madrid',true,false,[]).length,0);
states['switch.printer'].state='off';
views=widgetViews(widgets,states,Date.now(),'Europe/Madrid',true,false,devices);
assert.equal(views.find(v=>v.kind==='printer').muted,true);
console.log('PASS device-bound widgets: compatible links, grouped robot, sensor changes, shared attributes, removal and printer power');

// Activation must also be blocked in the catalogue and its drag-and-drop path.
class Element {
 constructor(tag){this.tagName=tag;this.children=[];this.dataset={};this.attributes={};this.textContent='';}
 append(...children){this.children.push(...children);}
 setAttribute(key,value){this.attributes[key]=value;}
}
document.createElement=tag=>new Element(tag);
const {WidgetSettings}=await import('../custom_components/habbit_desk_pro/frontend/widgets.js');
let changes=[],errors=[],linked=false;
const options={getWidget:kind=>kind==='printer'?(linked?config:{device_entity:''}):null,getActive:()=>[],getOrder:()=>['printer','vacuum'],getDevices:()=>devices,
 onActiveChange:value=>changes.push(value),onError:value=>errors.push(value),onSelect(){},getStates:()=>states};
const settings=new WidgetSettings(new Element('div'),options);
const find=(root,predicate)=>predicate(root)?root:root.children.map(child=>find(child,predicate)).find(Boolean);
let catalogue=settings.priorities();
let row=find(catalogue,node=>node.dataset.kind==='printer');
assert.equal(find(row,node=>node.dataset.action==='toggle-widget').disabled,true);
find(catalogue,node=>node.dataset.widgetGroup==='active').ondrop({preventDefault(){},dataTransfer:{getData:()=> 'printer'}});
assert.equal(changes.length,0);assert.equal(errors.length,1);
linked=true;catalogue=settings.priorities();row=find(catalogue,node=>node.dataset.kind==='printer');
assert.equal(find(row,node=>node.dataset.action==='toggle-widget').disabled,false);
find(row,node=>node.dataset.action==='toggle-widget').onclick();
assert.deepEqual(changes,[['printer']]);
console.log('PASS widget catalogue: missing links disable activation and reject drops; configured links activate');
