export class AgendaPreview {
  constructor(request, changed, clock=()=>Date.now()) { this.request=request;this.changed=changed;this.clock=clock;this.cache=new Map(); }
  read(sources, active, states, zone) {
    const snapshot=(ids)=>ids.map((entity)=>({entity,attrs:states[entity]?.attributes || {}})).map(({entity,attrs})=>({entity,source:attrs.friendly_name || entity,
      start:Date.parse(attrs.start_time)/1000,end:Date.parse(attrs.end_time)/1000,title:String(attrs.message || "").replace(/[\p{Extended_Pictographic}\uFE0F\u200D]/gu,""),
      description:"",location:"",all_day:!!attrs.all_day})).filter((event)=>Number.isFinite(event.start)&&event.end>this.clock()/1000).sort((a,b)=>a.start-b.start).slice(0,20);
    const entities=[...new Set(sources.filter((id)=>id.startsWith("calendar.")))];
    const extras=snapshot(sources.filter((id)=>!id.startsWith("calendar.")));
    const fallback=snapshot(sources);
    const key=JSON.stringify([entities,extras,new Date(this.clock()).toLocaleDateString("en-CA",{timeZone:zone})]);this.key=key;this.active=active;
    if (!entities.length) return {status:sources.length?"ready":"unconfigured",events:fallback,snapshot:true};
    let entry=this.cache.get(key);
    if(active && !this.disposed && (!entry || entry.status!=="loading" && this.clock()>=entry.expires)) {
      entry={status:"loading",events:[],expires:Infinity};this.cache.set(key,entry);
      Promise.resolve().then(()=>this.request(entities)).then((result)=>{
        if(!Array.isArray(result?.events))throw Error("Respuesta de agenda incompatible.");
        const events=[...result.events];
        for(const event of extras)if(!events.some((other)=>other.start===event.start && other.end===event.end && other.title===event.title))events.push(event);
        Object.assign(entry,{status:"ready",events:events.sort((a,b)=>a.start-b.start).slice(0,20),expires:this.clock()+300000});
      }).catch((error)=>Object.assign(entry,{status:fallback.length?"ready":"error",events:fallback,snapshot:true,message:error.message || "No se pudo consultar la agenda",expires:this.clock()+60000}))
        .finally(()=>{if(!this.disposed&&this.active&&this.key===key)this.changed();});
    }
    return entry || {status:"idle",events:[]};
  }
  dispose(){this.disposed=true;this.cache.clear();}
}
