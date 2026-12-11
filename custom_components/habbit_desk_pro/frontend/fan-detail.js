import {favoriteSymbol} from './favorite-icons.js?v=0.1.31';

export function fanDetailView(state={state:'unavailable',attributes:{}}){
  const attrs=state.attributes || {},features=Number(attrs.supported_features)||0;
  const available=!['unknown','unavailable'].includes(state.state),on=available && state.state==='on',winter=attrs.direction==='reverse';
  const raw=attrs.percentage,valid=raw!==null && raw!==undefined && String(raw).trim()!=='' && Number.isFinite(Number(raw));
  return {available,on,winter,speed:on && valid?Math.max(0,Math.min(100,Math.round(Number(raw)))):0,
    canSpeed:available && !!(features&1),canDirection:available && !!(features&4),color:'#f1f7fa'};
}
const node=(tag,cls,text)=>{const n=document.createElement(tag);n.className=cls;if(text!==undefined)n.textContent=text;return n;};
export function renderFanDetail(card,heading,state,spanish,cache,entity){
  card.classList.add('device-fan-card');
  const snapshot=JSON.stringify([state.state,state.attributes?.percentage,state.attributes?.direction,state.attributes?.supported_features]);
  let view=cache.get(entity);if(view?.fanSnapshot!==snapshot){view={...fanDetailView(state),fanSnapshot:snapshot,lastSpeed:Number(state.attributes?.percentage)||66};cache.set(entity,view);}
  const power=node('button','device-fan-power');power.type='button';power.append(favoriteSymbol('mdi:fan'));
  const controls=node('div','device-fan-controls'),value=node('output','device-fan-percent');value.setAttribute('aria-hidden','true');
  const slider=node('input','device-fan-speed');slider.type='range';slider.min=0;slider.max=100;slider.step=1;slider.setAttribute('aria-label',(spanish?'Velocidad de ':'Speed of ')+(state.attributes?.friendly_name || entity));
  controls.append(slider,value);card.append(power,controls);
  const render=()=>{
    heading.firstElementChild.textContent=view.on?(spanish?'Encendido':'On'):(spanish?'Apagado':'Off');
    card.dataset.fanOn=String(view.on);card.dataset.fanWinter=String(view.winter);
    card.style.setProperty('--fan-color','#f1f7fa');card.style.setProperty('--fan-duration',(4000-view.speed*31)+'ms');
    power.disabled=!view.available;power.style.opacity=!view.available?64/255:view.on?1:115/255;power.setAttribute('aria-pressed',String(view.on));power.setAttribute('aria-label',spanish?(view.on?'Apagar ventilador':'Encender ventilador'):(view.on?'Turn fan off':'Turn fan on'));
    slider.disabled=!view.canSpeed;slider.value=view.speed;value.textContent=view.speed+' %';slider.setAttribute('aria-valuetext',value.textContent);
    controls.style.setProperty('--fan-fill',view.speed+'%');controls.classList.toggle('is-disabled',!view.canSpeed);
  };
  power.onclick=()=>{view.on=!view.on;if(view.on)view.speed=view.lastSpeed;else{view.lastSpeed=view.speed||view.lastSpeed;view.speed=0;}render();};
  slider.oninput=()=>{view.speed=Number(slider.value);view.on=view.speed>0;if(view.on)view.lastSpeed=view.speed;render();};
  render();
}
