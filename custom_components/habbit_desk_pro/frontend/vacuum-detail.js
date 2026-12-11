import {favoriteSymbol} from "./favorite-icons.js?v=0.1.31";

const valid=state=>state?.state && !['unknown','unavailable','None','null'].includes(state.state);
const numeric=value=>value!==undefined && value!==null && String(value).trim()!=='' && Number.isFinite(Number(value))?Number(value):null;
export function vacuumView(item,layout,states,entity,spanish=true,cache=null) {
  const members=item.entities?.length?item.entities:[item.entity];
  const primary=members.find(id=>id.startsWith('vacuum.'));
  const widget=layout.widgets?.vacuum,config={...(widget?.entity===entity?Object.fromEntries(Object.entries(widget).filter(([,value])=>value!=='')):{}),...(entity===primary?item.vacuum:{})};
  const state=states[entity],attrs=state?.attributes || {},available=!!valid(state);
  const read=(key,attribute)=>config[key]?(valid(states[config[key]])?states[config[key]].state:undefined):attrs[attribute];
  const raw=available?state.state:'unknown';
  const captions={cleaning:'Limpiando',paused:'En pausa',returning:'Volviendo a la base',docked:'En la base',idle:'En reposo',error:'Error',unknown:'Sin datos'};
  const retain=(key,value,usable)=>{
    if(usable){cache?.set(key,value);return value;}
    return cache?.get(key);
  };
  const rawWater=read('water_entity');
  const water=retain('vacuum-water:'+entity+':'+(config.water_entity || ''),rawWater,['on','off'].includes(rawWater));
  const error=read('error_entity','error'),errorKnown=error!==undefined && error!==null && String(error)!=='';
  const noError=['0','off','none','no_error','no error','ok'].includes(String(error).toLowerCase());
  const rawBattery=numeric(read('battery_entity','battery_level'));
  const battery=retain('vacuum-battery:'+entity+':'+(config.battery_entity || ''),rawBattery,rawBattery!==null && rawBattery>=0 && rawBattery<=100) ?? null;
  const progress=numeric(read('progress_entity','cleaning_progress'));
  const elapsed=numeric(read('elapsed_entity','cleaning_time')),unit=config.elapsed_entity?states[config.elapsed_entity]?.attributes?.unit_of_measurement:'min';
  const factor=['s','sec','seconds'].includes(unit)?1/60:['h','hours'].includes(unit)?60:['min','minutes'].includes(unit)?1:0;
  const rawRoom=read('room_entity','current_room');
  const roomText=rawRoom===undefined || rawRoom===null?'':String(rawRoom).trim();
  const room=retain('vacuum-room:'+entity+':'+(config.room_entity || ''),roomText,!!roomText && !['unknown','unavailable','None','null'].includes(roomText));
  const features=Number(attrs.supported_features)||0;
  return {
    working:available && ['cleaning','returning'].includes(raw),
    state:spanish?captions[raw] || raw:raw==='unknown'?'No data':raw,
    name:attrs.friendly_name || entity,
    room:room?String(room):'',
    water:members.length>1?(spanish?'Agua':'Water'):(spanish?'Depósito de agua':'Water tank'),
    lowWater:water==='on',
    error:'Robot: '+(!errorKnown?'--':noError?(spanish?'Sin errores':'No errors'):String(error)),
    hasError:errorKnown && !noError,
    battery:(spanish?'Batería: ':'Battery: ')+(battery===null?'--':Math.round(Math.max(0,Math.min(100,battery)))+'%'),
    progress:progress===null?null:Math.round(Math.max(0,Math.min(100,progress))),
    elapsed:elapsed!==null && elapsed>=0 && factor?Math.floor(Math.min(elapsed*factor,1e9))+' min':'--',
    actions:[['start','mdi:play',spanish?'Limpiar':'Start',8192],['pause','mdi:pause',spanish?'Pausar':'Pause',4],['return_to_base','mdi:home-import-outline',spanish?'Base':'Dock',16],['stop','mdi:stop',spanish?'Detener':'Stop',8]].map(([action,icon,label,flag])=>({action,icon,label,enabled:available && !!(features&flag),opacity:['docked','paused'].includes(raw) && action!=='start'?.5:1})),
  };
}
const node=(tag,cls,text)=>{const element=document.createElement(tag);element.className=cls;if(text!==undefined)element.textContent=text;return element;};
export function renderVacuumDetail(card,heading,item,layout,states,entity,spanish,cache) {
  const view=vacuumView(item,layout,states,entity,spanish,cache);
  card.classList.add('device-vacuum-card');heading.hidden=true;
  card.dataset.vacuumWorking=String(view.working);
  card.append(node('div','device-vacuum-status',view.state),node('div','device-vacuum-room',view.room));
  const icon=node('div','device-vacuum-picture');icon.append(favoriteSymbol('mdi:robot-vacuum'));card.append(icon);
  const readings=node('div','device-vacuum-readings');
  const battery=node('div','',view.battery),water=node('div',view.lowWater?'water-alert':'',view.water);
  battery.append(favoriteSymbol('mdi:battery'));water.append(favoriteSymbol('mdi:water-outline'));
  readings.append(battery,water);
  if(view.hasError)readings.append(node('div','has-alert',view.error));card.append(readings);
  const actions=node('div','device-vacuum-actions');
  for(const action of view.actions){const button=node('button','');button.type='button';button.title=action.label;button.setAttribute('aria-label',action.label);button.dataset.vacuumAction=action.action;button.disabled=!action.enabled;const icon=favoriteSymbol(action.icon);icon.style.opacity=String(action.opacity);button.append(icon);actions.append(button);}card.append(actions);
  const progress=node('div','device-vacuum-progress'),fill=node('span','device-vacuum-progress-fill');fill.style.width=(view.progress ?? 0)+'%';
  const time=node('div','device-vacuum-time');time.append(node('span','',spanish?'Tiempo de limpieza':'Cleaning time'),node('strong','',view.elapsed));
  progress.append(fill,node('strong','device-vacuum-percent',view.progress===null?'--%':view.progress+'%'),time);
  card.append(progress);
}
