// Device settings are the only source of sensor bindings for these widgets.
export function compatibleWidgetDevices(kind,devices=[]){
 return devices.filter(item=>kind==='printer' ? !!item.printer || item.action==='habbit.printer'
  : !item.printer && (item.entities?.length?item.entities:[item.entity]).some(id=>id?.startsWith('vacuum.')));
}
export function linkedWidgetDevice(kind,config,devices=[]){
 if(!config)return null;
 const candidates=compatibleWidgetDevices(kind,devices),members=item=>item.entities?.length?item.entities:[item.entity];
 const matches=config.device_entity ? candidates.filter(item=>item.entity===config.device_entity || members(item).includes(config.device_entity))
  : Object.hasOwn(config,'device_entity') ? [] : candidates.filter(item=>members(item).includes(config.entity) || kind==='printer' && item.printer?.state_entity===config.entity);
 return matches.length===1?matches[0]:null;
}
export function resolveDeviceWidget(kind,config,devices=[]){
 const device=linkedWidgetDevice(kind,config,devices);if(!device)return null;
 const members=device.entities?.length?device.entities:[device.entity],bindings={...(device[kind] || {})};
 if(config.entity){
  for(const key of kind==='vacuum'?['progress_entity','room_entity','elapsed_entity']:['progress_entity','file_entity','finish_entity'])if(!Object.hasOwn(bindings,key) && config[key])bindings[key]=config[key];
  if(kind==='printer' && !Object.hasOwn(bindings,'state_entity'))bindings.state_entity=config.entity;
 }
 const result={device_entity:device.entity,title:config.title || device.name || '',hide_when_idle:config.hide_when_idle ?? true,
  entity:kind==='vacuum'?members.find(id=>id.startsWith('vacuum.')):bindings.state_entity || '',progress_entity:bindings.progress_entity || ''};
 for(const key of kind==='vacuum'?['room_entity','elapsed_entity']:['file_entity','finish_entity'])result[key]=bindings[key] || '';
 result.power_entity=kind==='printer'?(bindings.power_entity || (['switch','input_boolean'].includes(device.entity.split('.')[0])?device.entity:'')):'';
 return result;
}
