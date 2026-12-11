import assert from 'node:assert/strict';
import {reserveColor,reserveSlots,reserveView,RESERVE_COLORS} from '../custom_components/habbit_desk_pro/frontend/reserve-widget.js';
for(const [percent,key] of [[100,'green'],[75,'green'],[50.1,'green'],[50,'orange'],[20,'orange'],[19.99,'red'],[0,'red']])assert.equal(reserveColor(percent/100),RESERVE_COLORS[key]);
assert.equal(reserveColor(.6/3),RESERVE_COLORS.orange);
for(const count of [10,24,32])for(const ratio of [0,.01,.1999,.2,.5,.75,1]){
  const slots=reserveSlots(ratio,count);assert.equal(slots.length,count);assert.equal(slots.reduce((sum,s)=>sum+s.width,0)+4*(count-1),546);
  assert(slots.every(s=>s.fill>=0 && s.fill<=s.width && Number.isInteger(s.fill)));
  if(ratio===0)assert(slots.every(s=>s.fill===0));if(ratio===1)assert(slots.every(s=>s.fill===s.width));
}
const config={entity:'sensor.tokens',capacity:20000,segments:24,unit:'tokens'};
let view=reserveView(config,{state:'15000',attributes:{}});assert.equal(view.percent,'75%');assert.equal(view.detail,'');assert.equal(view.slotColor,RESERVE_COLORS.green);
view=reserveView({capacity:100},{state:'0',attributes:{unit_of_measurement:'%'}});assert.equal(view.percent,'0%');assert.equal(view.unavailable,false);assert.equal(view.detail,'');
for(const state of ['unavailable','unknown','None','',null,'NaN','Infinity']){view=reserveView(config,{state});assert.equal(view.unavailable,true);assert.equal(view.percent,'--');assert(view.slots.every(s=>s.fill===0));assert.equal(view.slotColor,null);}
assert.equal(reserveView({capacity:100},{state:'120'}).percent,'100%');assert.equal(reserveView({capacity:100},{state:'-10'}).percent,'0%');
assert.equal(reserveView({capacity:2000},{state:'1500'}).percent,'75%');
assert.equal(reserveView({capacity:20000},{state:'15000'},false).percent,'75%');
for(const show_quantity of [true,false])assert.equal(reserveView({capacity:100,show_quantity,unit:'tokens',decimals:4},{state:'50'}).detail,'');
console.log('PASS slots: límites 20/50, cero real, datos ausentes, geometría, formato y capacidad máxima');
