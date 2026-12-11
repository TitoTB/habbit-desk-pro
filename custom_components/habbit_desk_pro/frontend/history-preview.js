export const HISTORY_PERIODS = ["today", "yesterday", "week", "month"];
export function historySource(layout, widgetKind) {
  if (["goal", "reserve"].includes(widgetKind)) {
    const config = layout.widgets?.[widgetKind];
    return config?.entity ? {entity:config.entity, history_entity:config.entity,
      icon:config.icon || (widgetKind === "reserve" ? "mdi:cpu-64-bit" : "mdi:chart-line")} : undefined;
  }
  return layout.clock_area?.badge?.[0];
}
export class BadgeHistory {
  constructor(request, changed, clock = () => Date.now()) {
    this.request = request; this.changed = changed; this.clock = clock; this.cache = new Map();
  }
  read(entity, period, active, zone) {
    const key = JSON.stringify([entity, period, new Date(this.clock()).toLocaleDateString("en-CA", {timeZone: zone})]);
    this.key = key; this.active = active;
    if (!entity) return {status:"unconfigured", points:[], period};
    let entry = this.cache.get(key);
    if (active && !this.disposed && (!entry || entry.status !== "loading" && this.clock() >= entry.expires)) {
      entry = {status:"loading", points:[], period, expires:Infinity}; this.cache.set(key, entry);
      Promise.resolve().then(() => this.request(entity, period)).then((result) => {
        if (result?.entity_id !== entity || result.period !== period || !Array.isArray(result.points)) throw Error("Respuesta de histórico incompatible.");
        Object.assign(entry, result, {status:"ready", expires:this.clock() + 300000});
      }).catch((error) => Object.assign(entry, {status:"error", message:error.message || "No se pudo consultar el histórico", expires:this.clock()+60000}))
        .finally(() => { if (!this.disposed && this.active && this.key === key) this.changed(); });
    }
    return entry || {status:"idle", points:[], period};
  }
  dispose() { this.disposed = true; this.cache.clear(); }
}

export function historyGeometry(data) {
  const points = data.points.filter(([stamp, value]) => Number.isFinite(stamp) && Number.isFinite(value) && stamp >= data.start && stamp < data.end)
    .sort((a,b) => a[0]-b[0]).filter((point,index,all) => !index || point[0] !== all[index-1][0]).slice(0,300);
  if (!points.length || !(data.end > data.start)) return null;
  const values = points.map((point) => point[1]);
  const low = Math.min(...values), high = Math.max(...values);
  const padding = high > low ? (high-low)*.12 : Math.max(.02,Math.abs(low)*.025);
  const min = low-padding, max = high+padding;
  const x = (stamp) => 128 + (stamp-data.start)*990/(data.end-data.start);
  const y = (value) => 30 + (max-value)*400/(max-min);
  const step = {today:300,yesterday:300,week:3600,month:86400}[data.period];
  const groups = [[]];
  for (const point of points) {
    if (groups.at(-1).length && point[0]-groups.at(-1).at(-1)[0] > step*1.5) groups.push([]);
    groups.at(-1).push(point);
  }
  const tangent = (a,b) => a*b <= 0 ? 0 : 2*a*b/(a+b);
  const paths = groups.filter((group)=>group.length>1).map((group) => {
    const slope = (i) => (group[i+1][1]-group[i][1])/(x(group[i+1][0])-x(group[i][0]));
    let path = `M ${x(group[0][0])} ${y(group[0][1])}`;
    for (let i=0;i<group.length-1;i++) {
      const a=group[i], b=group[i+1], dx=x(b[0])-x(a[0]), secant=slope(i);
      const first=i ? tangent(slope(i-1),secant) : secant;
      const last=i+2<group.length ? tangent(secant,slope(i+1)) : secant;
      // Monotone cubic Hermite controls follow the native curve without overshooting extrema.
      const c1=Math.max(Math.min(a[1],b[1]),Math.min(Math.max(a[1],b[1]),a[1]+first*dx/3));
      const c2=Math.max(Math.min(a[1],b[1]),Math.min(Math.max(a[1],b[1]),b[1]-last*dx/3));
      path += ` C ${x(a[0])+dx/3} ${y(c1)} ${x(b[0])-dx/3} ${y(c2)} ${x(b[0])} ${y(b[1])}`;
    }
    return path;
  });
  return {min,max,paths,dots:groups.filter((group)=>group.length===1).map(([point])=>[x(point[0]),y(point[1])])};
}
