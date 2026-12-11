import assert from 'node:assert/strict';
import {fanDetailView} from '../custom_components/habbit_desk_pro/frontend/fan-detail.js';
const state=(on,percentage,direction,features=5)=>({state:on,attributes:{percentage,direction,supported_features:features}});
let view=fanDetailView(state('on',66,'forward'));assert.equal(view.color,'#f1f7fa');assert.equal(view.speed,66);assert(view.canSpeed && view.canDirection && !view.winter);
view=fanDetailView(state('on',100,'reverse'));assert.equal(view.color,'#f1f7fa');assert(view.winter && view.on);
view=fanDetailView(state('off',66,'reverse'));assert.equal(view.color,'#f1f7fa');assert.equal(view.speed,0);assert(!view.on && view.winter);
view=fanDetailView(state('on',50,'forward',1));assert(view.canSpeed && !view.canDirection);
view=fanDetailView(state('on',50,'forward',4));assert(!view.canSpeed && view.canDirection);
for(const status of ['unknown','unavailable']){view=fanDetailView(state(status,70,'reverse'));assert(!view.available && !view.on && !view.canSpeed && !view.canDirection);}
for(const raw of [null,undefined,'','NaN','unknown'])assert.equal(fanDetailView(state('on',raw,'forward')).speed,0);
assert.equal(fanDetailView(state('on',150,'forward')).speed,100);
assert.equal(fanDetailView(state('on',-1,'reverse')).speed,0);
console.log('PASS fan: speed, neutral color in both directions, off/unavailable and capability guards');
