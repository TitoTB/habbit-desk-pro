import assert from 'node:assert/strict';

globalThis.FontFace=class {};
globalThis.document={fonts:{add(){}}};
globalThis.HTMLElement=class {};
const components=new Map();
globalThis.customElements={get:name=>components.get(name),define:(name,value)=>components.set(name,value)};

const {FavoriteSettings}=await import('../custom_components/habbit_desk_pro/frontend/favorites.js');
await import('../custom_components/habbit_desk_pro/frontend/editor.js');
const Editor=components.get('habbit-desk-pro-editor');
const devices=[{entity:'switch.extra'}, {entity:'light.desk',entities:['light.desk','switch.strip'],action:'detail'}, {entity:'vacuum.robot'}];
// Display order differs from the original indices (favorites are listed first).
const cards=[2,0,1].map(index=>({dataset:{index:String(index)},open:index!==1}));
const settings=new FavoriteSettings({querySelectorAll:()=>cards},{getBadges:()=>devices});
assert.equal(settings.openDevice('switch.strip'),true);
assert.deepEqual([...settings.open],[1]);
assert.deepEqual(cards.map(card=>card.open),[false,false,true]);
assert.equal(settings.openDevice('sensor.missing'),false);
assert.deepEqual([...settings.open],[1]);

const editor=Object.create(Editor.prototype);
const draft={clock_area:{format:'12h'},favorites:{devices}};
const preview={dataset:{signature:'old'},_deviceDetailState:new Map([['light.desk',{}],['switch.strip',{}]])};
let renders=0,refreshes=0,opened=[];
Object.assign(editor,{section:'clock_area',zoneInfoOpen:true,changes:draft,
  $:()=>preview,refreshPreview(){refreshes++;},
  renderFields(){
    renders++;
    assert.equal(this.section,'favorites');
    assert.equal(this.selectedDeviceEntity,'light.desk');
    assert.equal(this.detailPage,'device_detail');
    this.favoriteSettings={openDevice:entity=>opened.push(entity)};
  },
});
editor.openDevicePreview(devices[1]);
assert.equal(renders,1);assert.equal(refreshes,1);assert.deepEqual(opened,['light.desk']);
assert.equal(editor.zoneInfoOpen,false);assert.equal(editor.changes,draft);
assert.equal(preview.dataset.signature,undefined);assert.equal(preview._deviceDetailState.size,0);

// Expanding settings already updates the preview; it must not reopen settings
// recursively or rebuild the fields the user is currently editing.
editor.openDevicePreview(devices[2],{editSettings:false});
assert.equal(renders,1);assert.equal(refreshes,2);assert.deepEqual(opened,['light.desk']);
assert.equal(editor.selectedDeviceEntity,'vacuum.robot');
editor.openDevicePreview(devices[1]);
assert.equal(renders,1);assert.deepEqual(opened,['light.desk','light.desk']);
console.log('PASS device preview navigation opens matching settings, grouped entities, original indices and preserves unsaved edits without recursion');
