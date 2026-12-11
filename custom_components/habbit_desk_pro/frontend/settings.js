import {renderVoiceSettings} from './voice-settings.js?v=0.1.31';
const node=(tag,cls,text)=>{const element=document.createElement(tag);element.className=cls;if(text!==undefined)element.textContent=text;return element;};
export function liveSpeechEnd(target,states){return liveScreenAssistant({assistant_entity:target?.speech_end_entity},states);}
export function durationSeconds(value,unit){const number=Number(value),seconds=number*(unit==='minutes'?60:1);if(!String(value).trim() || !Number.isFinite(seconds) || !Number.isInteger(seconds) || seconds<1 || seconds>86400)throw Error('Indica un tiempo entre 1 segundo y 24 horas.');return seconds;}
export function idlePreviewState(elapsed,settings){return settings.screen_off_seconds>0 && elapsed>=settings.screen_off_seconds?'off':settings.screensaver_seconds>0 && elapsed>=settings.screensaver_seconds?'screensaver':'awake';}
export function liveScreenAssistant(target,states){
  const entity=target?.assistant_entity,state=states[entity],options=Array.isArray(state?.attributes?.options)?state.attributes.options.filter(option=>typeof option==='string' && option):[];
  return {entity_id:entity,current:state?.state,options,available:!!entity && !!state && !['unknown','unavailable'].includes(state.state) && options.includes(state.state)};
}
export const assistantCaption=(option,spanish=true)=>option==='preferred'?(spanish?'Predeterminado de Home Assistant':'Home Assistant default'):option;
export function liveScreenLevels(target,states){
  const brightness=states[target?.brightness_entity],speaker=states[target?.volume_entity];
  const valid=state=>state && !['unavailable','unknown'].includes(state.state);
  const light=brightness?.attributes?.brightness,volume=speaker?.attributes?.volume_level;
  return {brightness:valid(brightness) && light!=null && Number.isFinite(Number(light))?Math.max(15,Math.round(Number(light)*100/255)):null,
    volume:valid(speaker) && volume!=null && Number.isFinite(Number(volume))?Math.max(0,Math.min(100,Math.round(Number(volume)*100))):null};
}
export class ScreenSettings {
  constructor(container,options){this.container=container;Object.assign(this,options);this.units={};this.delays={};this.controls={};this.wakeModelCache=new Map();}
  render(){
    const root=node('div','screen-settings'),settings=this.getSettings(),draft=this.getDraft(),live=this.getLive();this.controls={};
    root.append(node('p','badge-help','Los cambios se aplican y guardan con Aplicar. Brillo y volumen corresponden a esta Tab5.'));
    const levels=node('div','screen-level-fields');
    for(const [key,title,minimum,fallback] of [['brightness','Brillo',15,100],['volume','Volumen',0,80]]){
      const field=node('label','screen-level-field'),caption=node('span','screen-level-caption',title),output=node('output','');
      const value=Object.hasOwn(draft,key)?draft[key]:live[key] ?? settings[key] ?? fallback;
      output.textContent=value+' %';caption.append(output);const control=node('input','');control.type='range';control.min=minimum;control.max=100;control.step=1;control.value=value;control.dataset.setting=key;
      control.oninput=()=>{output.textContent=control.value+' %';this.onChange(key,Number(control.value));};field.append(caption,control);levels.append(field);this.controls[key]={control,output};
    }
    root.append(levels);
    for(const [key,title,fallback] of [['screensaver_seconds','Salvapantallas',60],['screen_off_seconds','Apagado automático',300]]){
      const seconds=settings[key] ?? 0;this.delays[key]=seconds || this.delays[key] || fallback;this.units[key] ??= this.delays[key]>=60 && this.delays[key]%60===0?'minutes':'seconds';
      const group=node('fieldset','screen-idle-field');group.append(node('legend','',title));
      const enabled=node('label','screen-toggle'),toggle=node('input','');toggle.type='checkbox';toggle.setAttribute('role','switch');toggle.setAttribute('aria-label',title);toggle.checked=seconds>0;toggle.dataset.setting=key;enabled.append(toggle);group.append(enabled);
      const row=node('div','screen-idle-delay'),label=node('label','', 'Tras un periodo de inactividad de'),input=node('input',''),units=node('select','');input.type='number';input.step='any';input.min=this.units[key]==='minutes'?1/60:1;input.max=this.units[key]==='minutes'?1440:86400;input.value=this.delays[key]/(this.units[key]==='minutes'?60:1);input.disabled=!toggle.checked;input.dataset.duration=key;
      units.add(new Option('Segundos','seconds'));units.add(new Option('Minutos','minutes'));units.value=this.units[key];units.disabled=!toggle.checked;units.setAttribute('aria-label','Unidad de '+title.toLowerCase());
      input.onchange=()=>{try{const next=durationSeconds(input.value,units.value);this.delays[key]=next;this.onChange(key,next);}catch(error){input.value=this.delays[key]/(units.value==='minutes'?60:1);this.onError(error.message);}};
      units.onchange=()=>{this.units[key]=units.value;this.render();};toggle.onchange=()=>{this.onChange(key,toggle.checked?this.delays[key]:0);this.render();};
      label.append(input);row.append(label,units);group.append(row);
      if(key==='screensaver_seconds'){
        for(const [option,caption] of [['screensaver_show_event','Mostrar próximo evento'],['screensaver_show_media','Mostrar reproductor multimedia']]){
          const field=node('label','checkbox'),control=node('input','');control.type='checkbox';control.checked=settings[option]===true;control.dataset.setting=option;
          control.onchange=()=>this.onChange(option,control.checked);field.append(control,node('span','',caption));group.append(field);
        }
        const preview=node('button','text-button','Vista previa del salvapantallas');preview.type='button';preview.onclick=()=>this.onPreview();group.append(preview);
      }
      root.append(group);
    }
    this.voiceControls=renderVoiceSettings(root,{getSettings:this.getSettings,onChange:this.onChange,onError:this.onError,resolveModel:this.resolveWakeModel,modelCache:this.wakeModelCache});
    const voice=node('label','screen-assistant-field');voice.append(node('span','','Asistente de voz'));
    this.assistantSelect=node('select','');this.assistantSelect.dataset.setting='assistant';this.assistantSelect.setAttribute('aria-label','Asistente de voz');
    this.assistantSelect.onchange=()=>this.onAssistantChange?.(this.assistantSelect.value);
    voice.append(this.assistantSelect);this.voiceControls.pipeline.append(voice);
    this.voiceControls.endSelect.onchange=()=>this.onSpeechEndChange?.(this.voiceControls.endSelect.value);
    this.refreshAssistant();
    this.container.replaceChildren(root);
  }
  refreshAssistant(){
    if(!this.assistantSelect)return;
    const assistant=this.getAssistant?.() || {options:[],available:false},draft=this.getAssistantDraft?.();
    const options=assistant.options || [],signature=JSON.stringify(options);
    if(this.assistantSelect.dataset.options!==signature){this.assistantSelect.replaceChildren(...(options.length?options.map(option=>new Option(assistantCaption(option),option)):[new Option('Assist no disponible','')]));this.assistantSelect.dataset.options=signature;}
    this.assistantSelect.disabled=!assistant.available;this.assistantSelect.value=draft ?? assistant.current ?? '';
    const ending=this.getSpeechEnd?.() || {options:[],available:false},control=this.voiceControls?.endSelect;
    if(control){const signature=JSON.stringify(ending.options);if(control.dataset.options!==signature){control.replaceChildren(...(ending.options.length?ending.options.map(option=>new Option(({default:'Predeterminada',relaxed:'Más pausada',aggressive:'Más rápida'})[option] || option,option)):[new Option('No disponible en esta Tab5','')]));control.dataset.options=signature;}control.disabled=!ending.available;control.value=this.getSpeechEndDraft?.() ?? ending.current ?? '';}
    if(this.voiceControls)this.voiceControls.status.textContent=this.getVoiceStatus?.() || 'Los ajustes nuevos de voz requieren actualizar el firmware de la Tab5 antes de aplicarlos.';
  }
  refreshLive(){this.refreshAssistant();const draft=this.getDraft(),settings=this.getSettings(),live=this.getLive();for(const [key,field] of Object.entries(this.controls)){if(Object.hasOwn(draft,key) || field.control===document.activeElement || field.control===this.container.getRootNode()?.activeElement)continue;const value=live[key] ?? settings[key] ?? (key==='brightness'?100:80);field.control.value=value;field.output.textContent=value+' %';}}
}
