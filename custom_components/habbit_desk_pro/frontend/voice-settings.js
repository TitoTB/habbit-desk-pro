export const VOICE_DEFAULTS={wake_enabled:false,microphone_muted:false,wake_models:[],sensitivity:50,microphone_gain:1,noise_suppression:0,auto_gain:0,conversation_timeout:300,max_listening_seconds:60,wake_cooldown_seconds:2};
export const WAKE_WORDS={okay_nabu:'Okay Nabu',hey_jarvis:'Hey Jarvis',hey_mycroft:'Hey Mycroft'};
export function wakeModelCaption(id,info){return WAKE_WORDS[id] || (info?.wake_word?.trim()?info.wake_word.trim()+' · ID '+id.slice(8):'Biblioteca · '+id.slice(8));}
export function libraryModelId(text){const id=text.trim();if(!/^[A-Za-z0-9_-]{1,160}$/.test(id))throw Error('Indica la ID del modelo de la biblioteca, sin URL.');return 'library:'+id;}
const node=(tag,cls,text)=>{const el=document.createElement(tag);el.className=cls;if(text!==undefined)el.textContent=text;return el;};
export function renderVoiceSettings(root,options){
 const {getSettings,onChange,onError,resolveModel}=options,config={...VOICE_DEFAULTS,...getSettings().voice},modelCache=options.modelCache ?? new Map();
 const group=node('fieldset','screen-voice-settings');group.append(node('legend','','Asistente'));
 const pipeline=node('div','screen-voice-pipeline');group.append(pipeline);
 const emit=(key,value)=>onChange('voice',{...VOICE_DEFAULTS,...getSettings().voice,[key]:value});
 const toggles=node('div','screen-voice-grid');
 for(const [key,title] of [['wake_enabled','Activación por voz'],['microphone_muted','Silenciar micrófono']]){
  const field=node('label','checkbox'),control=node('input','');control.type='checkbox';control.checked=config[key];control.dataset.voiceSetting=key;
  control.onchange=()=>{if(key==='wake_enabled' && control.checked && !(getSettings().voice?.wake_models ?? config.wake_models).length){control.checked=false;onError('Añade primero una palabra de activación.');return;}emit(key,control.checked);};field.append(control,node('span','',title));toggles.append(field);
 }group.append(toggles);
 const words=node('fieldset','screen-voice-models');words.append(node('legend','','Palabras de activación'));
 const list=node('div','screen-voice-model-list');words.append(list);
 const paint=()=>{
  list.replaceChildren();
  for(const id of getSettings().voice?.wake_models ?? config.wake_models){
   const row=node('div','screen-voice-model-row'),caption=node('span','',wakeModelCaption(id)),remove=node('button','text-button','Eliminar');
   row.append(caption);remove.type='button';remove.setAttribute('aria-label','Eliminar '+(WAKE_WORDS[id]||id));
   if(!WAKE_WORDS[id] && resolveModel){
    caption.textContent='Consultando palabra… · ID '+id.slice(8);
    if(!modelCache.has(id))modelCache.set(id,Promise.resolve().then(()=>resolveModel(id)).catch(error=>{modelCache.delete(id);throw error;}));
    modelCache.get(id).then(info=>{caption.textContent=wakeModelCaption(id,info);remove.setAttribute('aria-label','Eliminar '+(info?.wake_word || id));}).catch(error=>{caption.textContent=wakeModelCaption(id)+' (nombre no disponible)';caption.title=error.message || 'No se pudo consultar la palabra de activación.';});
   }
   remove.onclick=()=>{const models=(getSettings().voice?.wake_models ?? config.wake_models).filter(value=>value!==id);const next={...VOICE_DEFAULTS,...getSettings().voice,wake_models:models};if(!models.length){next.wake_enabled=false;group.querySelector('[data-voice-setting="wake_enabled"]').checked=false;}onChange('voice',next);paint();};row.append(remove);list.append(row);
  }
  if(!list.children.length)list.append(node('small','badge-help','Sin modelos seleccionados. Puedes seguir usando el botón del micrófono.'));
 };
 const add=id=>{const models=getSettings().voice?.wake_models ?? config.wake_models;if(models.includes(id))throw Error('Este modelo ya está seleccionado.');if(models.length>=3)throw Error('Puedes activar hasta tres modelos a la vez.');emit('wake_models',[...models,id]);paint();};
 const row=node('div','screen-voice-model-add'),label=node('label','','Palabra predefinida'),select=node('select','');select.setAttribute('aria-label','Palabra de activación predefinida');select.add(new Option('Selecciona una palabra…',''));for(const [id,title] of Object.entries(WAKE_WORDS))select.add(new Option(title,id));select.onchange=()=>{if(!select.value)return;try{add(select.value);}catch(error){onError(error.message);}select.value='';};label.append(select);row.append(label);words.append(row);
 const custom=node('div','screen-voice-model-add'),customLabel=node('label','','ID del modelo de microWakeWord'),input=node('input','');input.type='text';input.maxLength=160;input.placeholder='ID del modelo';input.autocomplete='off';customLabel.append(input);const button=node('button','text-button','Añadir modelo');button.type='button';button.onclick=()=>{try{add(libraryModelId(input.value));input.value='';}catch(error){onError(error.message);}};custom.append(customLabel,button);words.append(custom);
 const link=node('a','','Abrir biblioteca de microWakeWord');link.href='https://microwakeword.com/library';link.target='_blank';link.rel='noopener noreferrer';words.append(link,node('p','badge-help','Solo se cargarán los modelos seleccionados. Al desactivar la activación por voz se liberan de la memoria de la Tab5.'));group.append(words);paint();
 const fields=node('div','screen-voice-grid');
 for(const [key,title,min,max,unit] of [['sensitivity','Sensibilidad de activación',0,100,'%'],['microphone_gain','Ganancia del micrófono',1,64,'×'],['auto_gain','Ganancia automática',0,31,'dBFS'],['conversation_timeout','Memoria de conversación',1,3600,'s'],['max_listening_seconds','Tiempo máximo de escucha',5,120,'s'],['wake_cooldown_seconds','Pausa tras responder',0,10,'s']]){
  const field=node('label','screen-voice-field'),caption=node('span','',title),control=node('input','');control.type='number';control.min=min;control.max=max;control.step=1;control.value=config[key];control.dataset.voiceSetting=key;control.onchange=()=>{const value=Number(control.value);if(!control.value.trim()||!Number.isInteger(value)||value<min||value>max){onError(title+': indica un valor entre '+min+' y '+max+'.');control.value=getSettings().voice?.[key]??config[key];return;}emit(key,value);};const line=node('span','screen-voice-number');line.append(control,node('span','',unit));field.append(caption,line);fields.append(field);
 }
 const noise=node('label','screen-voice-field');noise.append(node('span','','Supresión de ruido'));const suppression=node('select','');for(let level=0;level<=4;level++)suppression.add(new Option(level?String(level):'Desactivada',String(level)));suppression.value=config.noise_suppression;suppression.onchange=()=>emit('noise_suppression',Number(suppression.value));noise.append(suppression);fields.append(noise);
 const ending=node('label','screen-voice-field');ending.append(node('span','','Detección de fin de habla'));const endSelect=node('select','');endSelect.setAttribute('aria-label','Detección de fin de habla');ending.append(endSelect);fields.append(ending);group.append(fields);
 const status=node('p','badge-help');group.append(status);root.append(group);
 return {pipeline,endSelect,status};
}
