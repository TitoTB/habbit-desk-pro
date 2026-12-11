// HA resolves registry metadata; keep its result separate from the editable draft.
export function withVacuumBindings(config, bindings={}) {
  if(!config)return config;
  const enrich=item=>{
    if(item.printer)return item;
    const robot=(item.entities?.length?item.entities:[item.entity]).find(entity=>entity?.startsWith('vacuum.'));
    if(!bindings[robot])return item;
    const vacuum={...item.vacuum};
    for(const [role,entity] of Object.entries(bindings[robot]))if(!vacuum[role])vacuum[role]=entity;
    return {...item,vacuum};
  };
  return {...config,...(config.devices?{devices:config.devices.map(enrich)}:{}),...(config.items?{items:config.items.map(enrich)}:{})};
}
export const vacuumBindingsPending=(config,bindings)=>JSON.stringify(config)!==JSON.stringify(withVacuumBindings(config,bindings));
