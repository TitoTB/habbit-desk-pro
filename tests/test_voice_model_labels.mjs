import assert from 'node:assert/strict';
import {renderVoiceSettings} from '../custom_components/habbit_desk_pro/frontend/voice-settings.js';

class Element {
 constructor(tag){this.tagName=tag;this.children=[];this.attributes={};this.dataset={};this.textContent='';}
 append(...items){this.children.push(...items);}
 replaceChildren(...items){this.children=[...items];}
 setAttribute(name,value){this.attributes[name]=value;}
 add(option){this.append(option);}
}
globalThis.document={createElement:tag=>new Element(tag)};
globalThis.Option=class extends Element {constructor(text,value){super('option');this.textContent=text;this.value=value;}};
const find=(root,cls)=>root.className===cls?root:root.children.map(child=>find(child,cls)).find(Boolean);
const flush=()=>new Promise(resolve=>setImmediate(resolve));

let settings={voice:{wake_models:['library:3941']}},calls=[];
const root=new Element('main'),cache=new Map();
const options={getSettings:()=>settings,onChange:(key,value)=>{settings={...settings,[key]:value};},onError:error=>{throw Error(error);},modelCache:cache,
 resolveModel:async id=>{calls.push(id);return {id,wake_word:'Hola Habbit'};}};
renderVoiceSettings(root,options);
await flush();
let row=find(root,'screen-voice-model-row');
assert.equal(row.children[0].textContent,'Hola Habbit · ID 3941');
assert.equal(row.children[1].attributes['aria-label'],'Eliminar Hola Habbit');
assert.deepEqual(settings.voice.wake_models,['library:3941']);
assert.equal(settings.voice.wake_enabled,undefined,'Consultar el nombre no activa el micrófono');
renderVoiceSettings(new Element('main'),options);
await flush();
assert.deepEqual(calls,['library:3941'],'Reabrir el bloque reutiliza los metadatos');

const empty=new Element('main');settings={voice:{wake_models:[]}};
renderVoiceSettings(empty,options);
const custom=find(empty,'screen-voice-models').children.find(child=>child.className==='screen-voice-model-add' && child.children[1]?.tagName==='button');
custom.children[0].children[0].value='another-model';
custom.children[1].onclick();
await flush();
assert.equal(find(empty,'screen-voice-model-row').children[0].textContent,'Hola Habbit · ID another-model');

const failed=new Element('main');settings={voice:{wake_models:['library:missing']}};
renderVoiceSettings(failed,{...options,resolveModel:async()=>{throw Error('Modelo no disponible');}});
await flush();
assert.equal(find(failed,'screen-voice-model-row').children[0].textContent,'Biblioteca · missing (nombre no disponible)');
assert.equal(cache.has('library:missing'),false,'Un fallo permite volver a consultar el nombre');
console.log('PASS wake model labels: restored and newly added models show their phrase; cached reads, accessible removal and recoverable errors');
