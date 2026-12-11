export function humidifierTankBinding(registry,entity,states={}){
  const entries=Array.isArray(registry)?registry:Object.entries(registry || {}).map(([id,value])=>({...value,entity_id:value.entity_id || id}));
  const source=entries.find(entry=>entry.entity_id===entity);if(!source?.device_id)return null;
  const deviceClass=states[entity]?.attributes?.device_class || source.original_device_class;
  const preferred=deviceClass==='dehumidifier'?'full':deviceClass==='humidifier'?'empty':null,candidates=[];
  for(const entry of entries){
    if(entry.device_id!==source.device_id || entry.disabled || entry.disabled_by)continue;
    const name=[entry.entity_id,entry.original_name,entry.name].filter(Boolean).join(' ').toLowerCase().normalize('NFKD').replace(/[\u0300-\u036f]/g,'');
    const words=new Set(name.match(/[a-z0-9]+/g) || []);
    if(!words.has('tank') && !words.has('deposito') && !name.includes('water_level'))continue;
    let kind=null;
    if(entry.entity_id.startsWith('binary_sensor.'))kind=words.has('full') || words.has('lleno')?'full':words.has('empty') || words.has('vacio')?'empty':null;
    else if(entry.entity_id.startsWith('sensor.') && states[entry.entity_id]?.attributes?.unit_of_measurement==='%')kind='level';
    if(kind)candidates.push({score:kind===preferred?3:kind==='level'?1:2,entity_id:entry.entity_id,kind});
  }
  if(!candidates.length)return null;const score=Math.max(...candidates.map(entry=>entry.score)),selected=candidates.filter(entry=>entry.score===score);
  return selected.length===1?{entity_id:selected[0].entity_id,kind:selected[0].kind}:null;
}

export function humidifierTankView(binding,states={},spanish=true){
  const unknown={text:spanish?'Depósito: --':'Tank: --',icon:'mdi:help-circle-outline',available:false,alarm:false,status:'--'};
  const value=states[binding?.entity_id]?.state;if(value===undefined || value===null || !String(value).trim() || ['unknown','unavailable','None'].includes(String(value)))return unknown;
  if(['full','empty'].includes(binding?.kind) && ['on','off'].includes(value)){
    const alarm=value==='on';return {text:alarm?(binding.kind==='full'?(spanish?'Depósito lleno':'Tank full'):(spanish?'Depósito vacío':'Tank empty')):(spanish?'Depósito OK':'Tank OK'),icon:alarm?'mdi:water-alert-outline':'mdi:cup-water',available:true,alarm,status:alarm?(binding.kind==='full'?(spanish?'Lleno':'Full'):(spanish?'Vacío':'Empty')):'OK'};
  }
  const level=Number(value);
  if(binding?.kind==='level' && Number.isFinite(level) && level>=0 && level<=100)return {text:(spanish?'Depósito ':'Tank ')+new Intl.NumberFormat(spanish?'es':'en',{maximumFractionDigits:1}).format(level)+'%',icon:'mdi:cup-water',available:true,alarm:false,status:level>=100?(spanish?'Lleno':'Full'):'OK'};
  return unknown;
}
