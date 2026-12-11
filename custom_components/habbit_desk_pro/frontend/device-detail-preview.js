import {favoriteSymbol} from "./favorite-icons.js?v=0.1.31";
import {deviceMembers, deviceDetailIcon} from "./favorites.js?v=0.1.31";
import {humidifierTankView} from "./humidifier-tank.js?v=0.1.31";
import {renderVacuumDetail} from "./vacuum-detail.js?v=0.1.31";
import {renderFanDetail} from "./fan-detail.js?v=0.1.31";

const node=(tag,cls,text)=>{const n=document.createElement(tag);n.className=cls;if(text!==undefined)n.textContent=text;return n;};
export const supportsDeviceDetail=item=>!!item && ["light","switch","input_boolean","automation","fan","climate","humidifier","media_player","vacuum","cover","lock","scene","script","button","input_button"].includes(item.entity.split('.')[0]);
export function lightCapabilities(attributes={}) {
  const modes=attributes.supported_color_modes || [],legacy=Number(attributes.supported_features)||0;
  const color=modes.some(mode=>["hs","xy","rgb","rgbw","rgbww"].includes(mode)) || !modes.length && !!(legacy&16);
  const white=modes.includes("color_temp") || !modes.length && !!(legacy&2);
  return {color,white,brightness:color || white || modes.some(mode=>["brightness","white"].includes(mode)) || !modes.length && !!(legacy&1)};
}
export function wheelValue(x,y,size){const dx=x-size/2,dy=y-size/2;return {hue:(Math.atan2(dy,dx)*180/Math.PI+450)%360,saturation:Math.min(100,Math.hypot(dx,dy)/(size/2)*100)};}
export function wheelPoint(hue,saturation,size){const angle=(hue-90)*Math.PI/180,radius=size/2*saturation/100;return {x:size/2+Math.cos(angle)*radius,y:size/2+Math.sin(angle)*radius};}
export function lightTint(hue,saturation){const s=Math.max(0,Math.min(100,saturation));return `hsl(${hue} ${s/(200-s)*100}% ${100-s/2}%)`;}
export function whitePosition(kelvin,min,max){return max>min?Math.max(0,Math.min(1,(kelvin-min)/(max-min))):0;}
export function relativeChange(value,spanish=true,now=Date.now()){
  const stamp=Date.parse(value);if(!Number.isFinite(stamp))return spanish?"Último cambio no disponible":"Last change unavailable";
  const seconds=Math.max(0,Math.floor((now-stamp)/1000));if(seconds<60)return spanish?"Hace unos segundos":"A few seconds ago";
  const unit=seconds<3600?"minute":seconds<86400?"hour":"day",n=Math.floor(seconds/(unit==="minute"?60:unit==="hour"?3600:86400));
  const formatted=new Intl.RelativeTimeFormat(spanish?"es":"en",{numeric:"always"}).format(-n,unit);
  return formatted[0].toLocaleUpperCase()+formatted.slice(1);
}
function button(text){const b=node('button','device-detail-button',text);b.type='button';return b;}
function range(value,min,max,label){const r=node('input','device-detail-range');r.type='range';r.min=min;r.max=max;r.value=value;r.setAttribute('aria-label',label);return r;}
export function coverPosition(value){return value===null || value===undefined || value==='' || !Number.isFinite(Number(value))?null:Math.max(0,Math.min(100,Number(value)));}
export function deviceState(state,spanish=true){return spanish?({on:'Encendido',off:'Apagado',open:'Abierto',closed:'Cerrado',opening:'Abriendo',closing:'Cerrando',locked:'Cerrado',unlocked:'Abierto',docked:'En la base',cleaning:'Limpiando',playing:'Reproduciendo',paused:'En pausa',heat:'Calefacción',cool:'Refrigeración',auto:'Automático',heating:'Calentando',cooling:'Enfriando',idle:'En espera',unavailable:'Sin datos',unknown:'Sin datos'})[state] || state:state;}
export function climateTarget(value,attrs={}){const low=Number(attrs.min_temp ?? 7),high=Number(attrs.max_temp ?? 35),step=Number(attrs.target_temp_step ?? .5);if(!Number.isFinite(value) || !Number.isFinite(low) || !Number.isFinite(high) || high<=low || !Number.isFinite(step) || step<=0)return null;return Math.max(low,Math.min(low+Math.floor((high-low)/step+1e-6)*step,Number((low+Math.round((value-low)/step)*step).toFixed(4))));}
export function climateModes(attrs,type='auto'){
  const supported=attrs.hvac_modes || [],primary=type==='heating'?'heat':type==='cooling'?'cool':supported.includes('cool')?'cool':'heat';
  return [primary,'auto','off'].filter(mode=>supported.includes(mode));
}
export function humidifierModes(attrs={}){const automatic=(Array.isArray(attrs.available_modes)?attrs.available_modes:[]).find(mode=>['auto','automatic'].includes(String(mode).toLowerCase()));return ['on',...(automatic?[automatic]:[]),'off'];}
export function humidifierDialAttributes(attrs={}){return {...attrs,min_temp:Math.ceil(Math.max(0,Math.min(100,Number(attrs.min_humidity ?? 0)))),max_temp:Math.floor(Math.max(0,Math.min(100,Number(attrs.max_humidity ?? 100)))),target_temp_step:1,temperature:attrs.humidity,temperature_unit:'%',supported_features:1};}
export function climateAppearance(attrs,mode,previous=null,type='auto'){
  if(type==='humidifier')return {cooling:true,color:'#67acd9'};
  const modes=attrs.hvac_modes || [];let cooling=previous;
  if(mode==='cool')cooling=true;
  else if(mode==='heat')cooling=false;
  else if(attrs.hvac_action==='cooling')cooling=true;
  else if(attrs.hvac_action==='heating')cooling=false;
  else if(type==='cooling')cooling=true;
  else if(type==='heating')cooling=false;
  else if(modes.includes('cool'))cooling=true;
  else if(modes.includes('heat'))cooling=false;
  return {cooling,color:cooling===null?'#abc5ce':cooling?'#67acd9':'#dd6462'};
}
export function climateSecondaryReading(attrs,type='auto',spanish=true){
  const valid=value=>value!==null && value!==undefined && !['','None','unknown','unavailable'].includes(String(value));
  const hasFan=attrs.fan_modes?.length || valid(attrs.fan_mode),hasHumidity=valid(attrs.current_humidity) && Number.isFinite(Number(attrs.current_humidity));
  const airConditioner=type==='cooling' || type==='auto' && (attrs.hvac_modes || []).includes('cool');
  if(hasFan && (airConditioner || !hasHumidity)){
    const names=spanish?{LOW:'Baja',MEDIUM:'Media',HIGH:'Alta',AUTO:'Auto',QUIET:'Silencioso',SILENT:'Silencioso',TURBO:'Turbo'}:{LOW:'Low',MEDIUM:'Medium',HIGH:'High',AUTO:'Auto',QUIET:'Quiet',SILENT:'Silent',TURBO:'Turbo'};
    return {kind:'fan',caption:airConditioner?(spanish?'Velocidad':'Speed'):(spanish?'Ventilador':'Fan'),text:valid(attrs.fan_mode)?names[String(attrs.fan_mode).toUpperCase()] || String(attrs.fan_mode):'—'};
  }
  return {kind:'humidity',caption:spanish?'Humedad':'Humidity',text:hasHumidity?new Intl.NumberFormat(spanish?'es':'en',{maximumFractionDigits:1}).format(Number(attrs.current_humidity))+'%':'—'};
}
function renderClimate(card,heading,state,attrs,spanish,type='auto',tankBinding=null,states={}){
  const humidity=type==='humidifier';if(humidity){attrs=humidifierDialAttributes(attrs);card.classList.add('device-humidifier-card');}
  card.classList.add('device-climate-card');heading.hidden=true;const group=node('div','device-climate-dial-group'),dial=node('div','device-climate-dial');
  const svg=document.createElementNS('http://www.w3.org/2000/svg','svg');svg.setAttribute('viewBox','0 0 330 330');svg.setAttribute('role','slider');svg.setAttribute('aria-label',humidity?(spanish?'Humedad objetivo':'Target humidity'):(spanish?'Temperatura objetivo':'Target temperature'));svg.tabIndex=0;
  const make=(tag,attributes)=>{const n=document.createElementNS(svg.namespaceURI,tag);for(const [k,v] of Object.entries(attributes))n.setAttribute(k,v);svg.append(n);return n;};
  const point=(q,r=153)=>{const a=(135+270*q)*Math.PI/180;return [165+r*Math.cos(a),165+r*Math.sin(a)];},path=(q,r=153)=>Array.from({length:61},(_,i)=>(i?'L':'M')+point(q*i/60,r).join(',')).join(' ');
  make('path',{d:path(1),fill:'none',stroke:'#314a54','stroke-width':18,'stroke-linecap':'round'});
  const fill=make('path',{fill:'none',stroke:'#dd6462','stroke-width':24,'stroke-linecap':'round'}),upperFill=make('path',{fill:'none',stroke:'#8ab9e7','stroke-width':12,'stroke-linecap':'round'}),knob=make('circle',{r:12,fill:'#f1f7fa','stroke-width':5}),upperKnob=make('circle',{r:9,fill:'#8ab9e7','data-upper':'true'});
  const value=node('strong','device-climate-target'),whole=node('span','device-climate-whole'),fraction=node('span','device-climate-fraction'),unit=node('span','device-climate-unit');const deviceName=node('span','device-climate-device-name',attrs.friendly_name || card.dataset.entity);dial.append(deviceName);value.append(whole,fraction,unit);dial.append(svg,value);group.append(dial);
  const steps=node('div','device-detail-actions device-climate-steps'),minus=button('−'),plus=button('+');minus.setAttribute('aria-label',humidity?(spanish?'Bajar humedad':'Decrease humidity'):(spanish?'Bajar temperatura':'Decrease temperature'));plus.setAttribute('aria-label',humidity?(spanish?'Subir humedad':'Increase humidity'):(spanish?'Subir temperatura':'Increase temperature'));steps.append(minus,plus);group.append(steps);card.append(group);
  const controls=node('div','device-climate-controls'),readings=node('div','device-climate-readings'),number=v=>v===null || v===undefined || !Number.isFinite(Number(v))?'—':new Intl.NumberFormat(spanish?'es':'en',{maximumFractionDigits:1}).format(Number(v)),suffix=attrs.temperature_unit || '°';
  const tank=humidifierTankView(tankBinding,states,spanish);
  const secondary=climateSecondaryReading(attrs,type,spanish),readingValues=humidity?[[spanish?'Humedad':'Humidity',number(attrs.current_humidity)+(number(attrs.current_humidity)==='—'?'':'%')],[spanish?'Depósito':'Tank',tank.status]]:[[spanish?'Temperatura':'Temperature',number(attrs.current_temperature)+(number(attrs.current_temperature)==='—'?'':suffix)],[secondary.caption,secondary.text]];for(const [caption,text] of readingValues){const reading=node('div','');reading.append(node('span','',caption),node('strong','',text));readings.append(reading);}controls.append(readings);
  const modes=node('div','device-detail-actions device-climate-modes'),names=spanish?{off:'Apagado',heat:'Calefacción',cool:'Refrigeración',heat_cool:'Calor / frío',auto:'Automático',dry:'Deshumidificar',fan_only:'Ventilación'}:{off:'Off',heat:'Heating',cool:'Cooling',heat_cool:'Heat / cool',auto:'Auto',dry:'Dry',fan_only:'Fan'};
  const buttonNames=spanish?{off:'Apagar',heat:'Calor',cool:'Frío',heat_cool:'Calor / frío',auto:'Auto',dry:'Seco',fan_only:'Ventilador'}:names;
  const automatic=humidity?humidifierModes(attrs).find(mode=>!['on','off'].includes(mode)):null;
  let cooling=null,mode=humidity && state.state==='on' && automatic && attrs.mode===automatic?automatic:state.state,target=climateTarget(Number(attrs[mode==='heat_cool'?'target_temp_low':'temperature']),attrs),upper=climateTarget(Number(attrs.target_temp_high),attrs);if(attrs[mode==='heat_cool'?'target_temp_low':'temperature']==null)target=null;if(attrs.target_temp_high==null)upper=null;
  const available=!['unknown','unavailable'].includes(state.state),low=Number(attrs.min_temp ?? 7),high=Number(attrs.max_temp ?? 35),step=Number(attrs.target_temp_step ?? .5),tabs=[];
  const render=()=>{const ranged=mode==='heat_cool',canSet=available && !!((Number(attrs.supported_features)||0)&(ranged?2:1) || attrs.supported_features===undefined && !ranged && target!==null),appearance=climateAppearance(attrs,mode,cooling,type),color=appearance.color,q=target===null?0:(target-low)/(high-low),p=point(q);cooling=appearance.cooling;card.style.setProperty('--climate-color',color);fill.setAttribute('stroke',color);fill.setAttribute('d',path(q));svg.style.opacity=mode==='off'?'.45':'1';knob.setAttribute('cx',p[0]);knob.setAttribute('cy',p[1]);knob.setAttribute('stroke',color);upperFill.style.display=upperKnob.style.display=ranged && upper!==null?'':'none';if(ranged && upper!==null){upperFill.setAttribute('d',path((upper-low)/(high-low),126));const p=point((upper-low)/(high-low),126);upperKnob.setAttribute('cx',p[0]);upperKnob.setAttribute('cy',p[1]);}value.classList.toggle('is-range',ranged);if(target===null){whole.textContent='—';fraction.textContent=unit.textContent='';}else if(humidity){whole.textContent=String(Math.round(target));fraction.textContent='';unit.textContent='%';}else if(ranged){whole.textContent=number(target)+(upper!==null?'–'+number(upper):'')+suffix;fraction.textContent=unit.textContent='';}else{const parts=target.toFixed(1).split('.');whole.textContent=parts[0];fraction.textContent=(spanish?',':'.')+parts[1];unit.textContent=suffix;}svg.setAttribute('aria-disabled',String(!canSet || target===null));svg.setAttribute('aria-valuemin',low);svg.setAttribute('aria-valuemax',high);if(target!==null)svg.setAttribute('aria-valuenow',target);minus.disabled=plus.disabled=!canSet || target===null;for(const tab of tabs)tab.setAttribute('aria-pressed',String(tab.dataset.mode===mode));};
  const setTarget=(v,isUpper=false)=>{const next=climateTarget(v,attrs);if(next===null)return;if(isUpper)upper=Math.max(target ?? low,next);else target=mode==='heat_cool' && upper!==null?Math.min(next,upper):next;render();};
  minus.onclick=()=>setTarget(target-step);plus.onclick=()=>setTarget(target+step);
  let dragging=false,dragUpper=false;const pick=e=>{const box=svg.getBoundingClientRect(),a=(Math.atan2(e.clientY-box.top-box.height/2,e.clientX-box.left-box.width/2)*180/Math.PI-135+360)%360,q=a<=270?a/270:a<315?1:0;setTarget(low+q*(high-low),dragUpper);};
  svg.onpointerdown=e=>{if(svg.getAttribute('aria-disabled')==='true')return;dragging=true;dragUpper=e.target===upperKnob;svg.setPointerCapture(e.pointerId);pick(e);};svg.onpointermove=e=>{if(dragging)pick(e);};svg.onpointerup=()=>{dragging=false;};svg.onpointercancel=()=>{dragging=false;};svg.onkeydown=e=>{if(svg.getAttribute('aria-disabled')==='true' || !['ArrowUp','ArrowDown','ArrowLeft','ArrowRight'].includes(e.key))return;e.preventDefault();setTarget(target+(['ArrowUp','ArrowRight'].includes(e.key)?step:-step));};
  for(const m of humidity?humidifierModes(attrs):climateModes(attrs,type)){const b=button(''),caption=humidity?(m==='on'?(spanish?'Encender':'On'):m==='off'?(spanish?'Apagar':'Off'):'Auto'):buttonNames[m] || m;b.append(favoriteSymbol(humidity?(m==='on'?'mdi:water-percent':m==='off'?'mdi:power':'mdi:autorenew'):({heat:'mdi:fire',cool:'mdi:snowflake',auto:'mdi:autorenew',off:'mdi:power'})[m]));b.setAttribute('aria-label',caption);b.title=caption;b.dataset.mode=m;b.disabled=!available;b.onclick=()=>{mode=m;render();};tabs.push(b);modes.append(b);}controls.append(modes);
  card.append(controls);render();
  if(humidity){
    const content=node('div','device-humidifier-content');
    content.append(deviceName,value);dial.append(content);
  }
}
export function printerActive(raw){const state=String(raw || '').trim().toLowerCase();return ['printing','paused','pausing','resuming','busy','on'].includes(state) || state.startsWith('printing ');}
export function printerRemaining(raw,unit='',now=Date.now()){
  if(raw===null || raw===undefined || !String(raw).trim() || ['unknown','unavailable','None'].includes(String(raw)))return '—';
  let seconds=null;
  if(/^\d{4}-\d{2}-\d{2}[T ]/.test(String(raw))){const finish=Date.parse(raw);if(Number.isFinite(finish))seconds=(finish-now)/1000;}
  else{const value=Number(raw),factor=({s:1,sec:1,seconds:1,min:60,minutes:60,h:3600,hours:3600})[unit];if(Number.isFinite(value) && factor)seconds=value*factor;}
  if(seconds===null)return '—';const minutes=Math.ceil(Math.max(0,seconds)/60);return minutes>=60?Math.floor(minutes/60)+' h '+minutes%60+' min':minutes+' min';
}
export function printerHeader(item,power,operation,spanish=true){
  const stateKey=String(operation || '').trim().toLowerCase();
  const poweredOff=power==='off' || power!=='on' && ['off','apagada','apagado'].includes(stateKey);
  const poweredOn=power==='on' || !poweredOff && (['on','encendida','encendido','printing','paused','pausing','resuming','busy','idle','ready','operational','complete','completed','finished'].includes(stateKey) || stateKey.startsWith('printing '));
  return {name:item.printer_name || (spanish?'Impresora 3D':'3D printer'),poweredOff,
    status:poweredOff?(spanish?'Apagada':'Off'):poweredOn?(spanish?'Encendida':'On'):(spanish?'Sin datos':'No data')};
}
function renderPrinterDetail(card,heading,item,layout,states,entity,spanish){
  card.classList.add('device-printer-card');heading.hidden=true;
  const widget=layout.widgets?.printer || {},config={state_entity:widget.entity,power_entity:['switch','input_boolean'].includes(entity.split('.')[0])?entity:'',...widget,...item.printer},valid=state=>state && !['unknown','unavailable','None'].includes(state.state),source=key=>states[config[key]],field=key=>valid(source(key))?source(key).state:'';
  const operation=field('state_entity'),raw=operation || field('connection_entity') || states[entity]?.state || 'unknown';
  const header=printerHeader(item,field('power_entity'),raw,spanish),poweredOff=header.poweredOff;
  const status=node('div','device-printer-status',header.status);
  card.classList.toggle('is-powered-off',poweredOff);
  card.append(node('div','device-printer-name',header.name),status);
  const connection=field('connection_entity');if(connection && connection!==raw)card.append(node('div','device-printer-connection',({on:spanish?'Conectada':'Connected',off:spanish?'Sin conexión':'Offline'})[connection] || connection));
  const image=node('img','device-printer-picture');image.src=new URL('./preview/printer-detail.png',import.meta.url);image.alt=spanish?'Impresora 3D':'3D printer';card.append(image);
  const readings=node('div','device-printer-temperatures');
  for(const [key,caption,icon] of [['bed_temperature_entity',spanish?'Tª Cama':'Bed temp.','mdi:square'],['nozzle_temperature_entity',spanish?'Tª Extrusor':'Nozzle temp.','mdi:printer-3d-nozzle']]){
    const reading=node('div',''),raw=String(field(key)),value=raw.trim()!=='' && Number.isFinite(Number(raw))?raw:'0';
    const unit=source(key)?.attributes?.unit_of_measurement,unitText=unit && !['unknown','unavailable','None','null'].includes(unit)?unit:'°C';
    reading.append(node('span','',caption),node('strong','',value+' '+unitText),favoriteSymbol(icon));readings.append(reading);
  }card.append(readings);
  const actions=node('div','device-detail-actions device-printer-actions');
  for(const [caption,key,icon] of [[spanish?'Alimentación':'Power','power_entity','mdi:power'],[spanish?'Pausar':'Pause','pause_entity','mdi:pause-circle-outline'],[spanish?'Reanudar':'Resume','resume_entity','mdi:play-circle-outline'],[spanish?'Detener':'Stop','stop_entity','mdi:stop-circle-outline']]){const control=button('');control.append(favoriteSymbol(icon));control.title=caption;control.setAttribute('aria-label',caption);control.disabled=!source(key) || source(key).state==='unavailable' || key==='power_entity' && !['on','off'].includes(source(key).state);if(key==='power_entity')control.classList.toggle('is-off',source(key)?.state==='off');control.dataset.printerAction=key;actions.append(control);}card.append(actions);
  const value=field('progress_entity'),numeric=value!=='' && Number.isFinite(Number(value)),percent=numeric?Math.round(Math.max(0,Math.min(100,Number(value)))):0;
  const active=!poweredOff && printerActive(raw) && (String(raw).trim().toLowerCase()!=='on' || !!operation);
  const progress=node('div','device-printer-progress'),fill=node('span','device-printer-progress-fill');fill.style.width=percent+'%';progress.classList.toggle('no-print',!active);
  const time=node('div','device-printer-remaining');
  if(active)time.append(node('span','',spanish?'Tiempo restante':'Time remaining'));
  time.append(node('strong','',active?printerRemaining(field('finish_entity'),source('finish_entity')?.attributes?.unit_of_measurement):spanish?'Ninguna impresión en curso':'No print in progress'));
  progress.append(fill,node('strong','device-printer-percent',numeric?percent+'%':'—%'),time);card.append(progress);
  card.classList.toggle('has-printer-file',!!field('file_entity'));
  if(field('file_entity'))card.append(node('span','device-printer-file',field('file_entity')));
}
export function renderDeviceDetail(body,item,layout,states,spanish=true,cache=new Map(),tankBindings={}) {
  body.classList.add('device-detail-preview');
  const grouped=deviceMembers(item).length>1;
  body.classList.toggle('device-detail-grouped',grouped);
  body.classList.toggle('device-detail-covers',deviceMembers(item).every(entity=>entity.startsWith('cover.')));
  for(const entity of deviceMembers(item)) {
    const state=states[entity] || {state:'unavailable',attributes:{}},attrs=state.attributes || {},domain=entity.split('.')[0];
    const card=node('section','device-control-card');card.dataset.entity=entity;body.append(card);
    let heading;
    if(domain!=='light'){
      heading=node('div','device-state-heading');heading.append(node('div','device-light-status',deviceState(state.state,spanish)),node('div','device-light-changed',attrs.friendly_name || entity));card.append(heading);
    }
    if(domain==='light' && !item.printer && entity!==layout.favorites?.printer && entity!==layout.widgets?.printer?.device_entity) {
      card.classList.add('device-light-card');
      const signature=JSON.stringify([state.state,attrs.brightness,attrs.hs_color,attrs.color_temp_kelvin,attrs.color_mode]);
      const original=cache.get(entity),stateView=original?.signature===signature?original:{signature,mode:original?.mode ?? 'power',on:state.state==='on',brightness:Math.round((attrs.brightness ?? 255)*100/255),hue:attrs.hs_color?.[0] ?? 0,saturation:attrs.hs_color?.[1] ?? 100,kelvin:attrs.color_temp_kelvin ?? 3000,colorMode:attrs.color_mode};cache.set(entity,stateView);
      const caps=lightCapabilities(attrs),status=node('div','device-light-status'),changed=node('div','device-light-changed',attrs.friendly_name || entity);
      card.append(status,changed);
      const area=node('div','device-light-area');card.append(area);
      const icon=deviceDetailIcon(item,entity),power=button('');power.className=icon?'device-light-power':'device-switch-toggle device-light-toggle';power.setAttribute('aria-label',spanish?'Alternar luz':'Toggle light');
      if(icon)power.append(favoriteSymbol(icon,layout.favorites,states));else{power.setAttribute('role','switch');const thumb=node('span','device-switch-thumb'),mark=node('span','device-switch-mark');thumb.append(mark);power.append(thumb);}area.append(power);
      const dimmer=node('div','device-light-dimmer'),fill=node('div','device-light-fill'),value=node('span','device-light-value'),slider=range(stateView.brightness,0,100,spanish?'Brillo':'Brightness');
      dimmer.append(fill,value,slider);area.append(dimmer);
      const colors=node('div','device-light-colors'),wheel=node('div','device-light-wheel'),point=node('span','device-light-point');wheel.setAttribute('role','slider');wheel.setAttribute('aria-label',spanish?'Color de la luz':'Light color');wheel.setAttribute('aria-valuemin','0');wheel.setAttribute('aria-valuemax','360');wheel.tabIndex=0;wheel.append(point);
      const whites=node('div','device-light-whites'),whiteTrack=node('div','device-light-white-track'),whiteHandle=node('span','device-light-white-handle'),whiteGrip=node('span','device-light-white-grip');
      whiteHandle.setAttribute('aria-hidden','true');whiteHandle.append(whiteGrip);whiteTrack.append(whiteHandle);
      const kelvin=range(stateView.kelvin,attrs.min_color_temp_kelvin ?? 2000,attrs.max_color_temp_kelvin ?? 6500,spanish?'Temperatura de blanco':'White temperature');kelvin.step=1;whites.append(whiteTrack,kelvin);colors.append(wheel,whites);area.append(colors);
      const modes=node('div','device-light-modes');modes.setAttribute('role','group');modes.setAttribute('aria-label',spanish?'Tipo de control':'Control type');card.append(modes);
      const tabs=[];
      for(const [mode,icon,label,visible] of [['power','mdi:power',spanish?'Encendido':'Power',true],['brightness','mdi:brightness-6',spanish?'Brillo':'Brightness',caps.brightness],['color','mdi:palette',spanish?'Color':'Color',caps.color],['white',null,spanish?'Temperatura de blanco':'White temperature',caps.white]]) {
        if(!visible)continue;const tab=button('');tab.dataset.mode=mode;tab.setAttribute('aria-label',label);const symbol=node('span','device-light-mode-icon');symbol.setAttribute('aria-hidden','true');symbol.append(icon?favoriteSymbol(icon):node('span','device-light-white-icon'));tab.append(symbol);tab.onclick=()=>{stateView.mode=mode;render();};modes.append(tab);tabs.push(tab);
      }
      const render=()=>{
        if(!tabs.some(tab=>tab.dataset.mode===stateView.mode))stateView.mode='power';
        const whiteMode=!caps.color || stateView.colorMode==='color_temp';
        const tint=whiteMode?lightTint(40,Math.max(5,Math.min(80,(6500-stateView.kelvin)*65/4500))):lightTint(stateView.hue,stateView.saturation);card.style.setProperty('--light-color',tint);
        status.textContent=['unknown','unavailable'].includes(state.state)?(spanish?'Sin conexión':'Unavailable'):stateView.on?(spanish?'Encendido':'On'):(spanish?'Apagado':'Off');
        power.hidden=stateView.mode!=='power';dimmer.hidden=stateView.mode!=='brightness';colors.hidden=!['color','white'].includes(stateView.mode);wheel.hidden=stateView.mode!=='color';whites.hidden=stateView.mode!=='white';
        power.disabled=['unavailable','unknown'].includes(state.state);power.style.opacity=icon?(stateView.on?1:115/255):1;power.setAttribute('aria-checked',String(stateView.on));power.style.color=stateView.on?tint:'#f1f7fa';power.setAttribute('aria-pressed',String(stateView.on));fill.style.height=(stateView.on?stateView.brightness:0)+'%';value.textContent=stateView.on?stateView.brightness+'%':'';
        tabs.forEach(tab=>tab.setAttribute('aria-pressed',String(tab.dataset.mode===stateView.mode)));
        const p=wheelPoint(stateView.hue,stateView.saturation,100);point.style.left=p.x+'%';point.style.top=p.y+'%';wheel.setAttribute('aria-valuenow',String(Math.round(stateView.hue)));wheel.setAttribute('aria-valuetext',`${Math.round(stateView.hue)}°, ${Math.round(stateView.saturation)}%`);
        whiteHandle.style.top=whitePosition(stateView.kelvin,Number(kelvin.min),Number(kelvin.max))*100+'%';kelvin.setAttribute('aria-valuetext',stateView.kelvin+' K');
      };
      power.onclick=()=>{stateView.on=!stateView.on;render();};slider.oninput=()=>{stateView.brightness=Number(slider.value);stateView.on=stateView.brightness>0;render();};
      let dragging=false;const pick=event=>{const box=wheel.getBoundingClientRect(),value=wheelValue(event.clientX-box.left,event.clientY-box.top,box.width);Object.assign(stateView,value,{on:true,colorMode:'hs'});render();};
      wheel.onpointerdown=event=>{const box=wheel.getBoundingClientRect();if(Math.hypot(event.clientX-box.left-box.width/2,event.clientY-box.top-box.height/2)>box.width/2)return;dragging=true;wheel.setPointerCapture(event.pointerId);pick(event);};wheel.onpointermove=event=>{if(dragging)pick(event);};wheel.onpointerup=event=>{if(dragging)pick(event);dragging=false;};wheel.onpointercancel=()=>{dragging=false;};
      wheel.onkeydown=event=>{if(!['ArrowLeft','ArrowRight','ArrowUp','ArrowDown'].includes(event.key))return;event.preventDefault();stateView.on=true;stateView.colorMode='hs';if(event.key==='ArrowLeft')stateView.hue=(stateView.hue+355)%360;if(event.key==='ArrowRight')stateView.hue=(stateView.hue+5)%360;if(event.key==='ArrowUp')stateView.saturation=Math.min(100,stateView.saturation+5);if(event.key==='ArrowDown')stateView.saturation=Math.max(0,stateView.saturation-5);render();};
      kelvin.oninput=()=>{stateView.kelvin=Number(kelvin.value);stateView.on=true;stateView.colorMode='color_temp';render();};render();
    } else if(item.printer || entity===layout.favorites?.printer || entity===layout.widgets?.printer?.device_entity) {
      renderPrinterDetail(card,heading,item,layout,states,entity,spanish);
    } else if(domain==='vacuum') {
      renderVacuumDetail(card,heading,item,layout,states,entity,spanish,cache);
    } else if(domain==='fan') {
      renderFanDetail(card,heading,state,spanish,cache,entity);
    } else if(domain==='cover') {
      card.classList.add('device-cover-card');
      let percent=coverPosition(attrs.current_position);const features=Number(attrs.supported_features)||0,available=!['unknown','unavailable'].includes(state.state);
      const shutter=node('div','device-cover-shutter'),fill=node('div','device-cover-fill'),handle=node('span','device-cover-handle'),slider=range(percent ?? 0,0,100,spanish?'Apertura':'Opening');slider.classList.add('device-cover-range');slider.disabled=!available || !(features&4) || percent===null;slider.step=1;
      const update=()=>{fill.style.height=(percent ?? 0)+'%';handle.style.bottom=`calc(6 * var(--px) + (100% - 12 * var(--px)) * ${(percent ?? 0)/100})`;heading.firstElementChild.textContent=deviceState(state.state,spanish)+(percent===null?'':' · '+Math.round(percent)+'%');};
      slider.oninput=()=>{percent=Number(slider.value);update();};shutter.append(fill,handle,slider);card.append(shutter);
      update();
    } else if(domain==='climate' || domain==='humidifier') {
      renderClimate(card,heading,state,attrs,spanish,domain==='humidifier'?'humidifier':item.climate_types?.[entity] || 'auto',tankBindings[entity],states);
    } else if(domain==='switch' || domain==='input_boolean') {
      card.classList.add('device-switch-card');
      const original=cache.get(entity),view=original?.switchSnapshot===state.state?original:{switchSnapshot:state.state,on:state.state==='on'};cache.set(entity,view);
      const available=['on','off'].includes(state.state),icon=deviceDetailIcon(item,entity),toggle=button(''),thumb=node('span','device-switch-thumb'),mark=node('span','device-switch-mark');
      toggle.className=icon?'device-switch-icon device-light-power':'device-switch-toggle';toggle.setAttribute('role','switch');toggle.disabled=!available;if(icon)toggle.append(favoriteSymbol(icon,layout.favorites,states));else{thumb.setAttribute('aria-hidden','true');thumb.append(mark);toggle.append(thumb);}card.append(toggle);
      const render=()=>{if(icon){toggle.style.opacity=!available?64/255:view.on?1:115/255;toggle.style.color='#f1f7fa';}toggle.setAttribute('aria-checked',String(view.on));toggle.setAttribute('aria-label',(spanish?(view.on?'Apagar ':'Encender '):(view.on?'Turn off ':'Turn on '))+(attrs.friendly_name || entity));heading.firstElementChild.textContent=available?deviceState(view.on?'on':'off',spanish):deviceState(state.state,spanish);};
      toggle.onclick=()=>{view.on=!view.on;render();};render();
    } else {
      card.classList.add('device-generic-card');const actions=node('div','device-detail-actions');
      const captions=domain==='vacuum'?(spanish?['Limpiar','Pausa','Base','Parar']:['Start','Pause','Dock','Stop']):domain==='media_player'?['|<','Play / pausa','>|']:domain==='lock'?(spanish?['Cerrar','Abrir']:['Lock','Unlock']):[spanish?'Encender / apagar':'Toggle'];for(const caption of captions)actions.append(button(caption));card.append(actions);
      const field=({fan:'percentage',humidifier:'humidity',media_player:'volume_level'})[domain];if(field && attrs[field]!==undefined)card.append(range(domain==='media_player'?attrs[field]*100:attrs[field],0,100,field));
    }
  }
}
