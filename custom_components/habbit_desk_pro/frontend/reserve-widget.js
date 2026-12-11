export const RESERVE_COLORS={green:'#91cfa3',orange:'#e4ae72',red:'#d9827b'};
export function reserveColor(ratio){return ratio>.5+1e-12?RESERVE_COLORS.green:ratio>=.2-1e-12?RESERVE_COLORS.orange:RESERVE_COLORS.red;}
export function reserveSlots(ratio,count=24,width=546){
  const gap=4,inside=width-gap*(count-1);
  return Array.from({length:count},(_,index)=>{const slotWidth=Math.floor((index+1)*inside/count)-Math.floor(index*inside/count);return {width:slotWidth,fill:Math.round(slotWidth*Math.max(0,Math.min(1,ratio*count-index)))};});
}
export function reserveView(config,entity,spanish=true){
  const raw=entity?.state,parsed=raw!==null && raw!==undefined && String(raw).trim()!==''?Number(raw):NaN;
  const available=Number.isFinite(parsed),capacity=config.capacity ?? 100;
  const ratio=available?Math.max(0,Math.min(1,parsed/capacity)):0;
  const percent=Math.round(ratio*10000)/100;
  return {kind:'reserve',icon:config.icon || 'mdi:cpu-64-bit',title:config.title || (spanish?'Nivel':'Level'),
    detail:'',
    percent:available?new Intl.NumberFormat(spanish?'es-ES':'en-GB',{maximumFractionDigits:2}).format(percent)+'%':'--',
    progress:ratio,slotColor:available?reserveColor(ratio):null,slots:reserveSlots(ratio,config.segments ?? 24),unavailable:!available};
}
