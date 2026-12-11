import {calendarView} from './preview.js?v=0.1.31';

export function screensaverEventStart(timestamp,zone,spanish=true){
  const parts=new Intl.DateTimeFormat(spanish?'es-ES':'en-GB',{timeZone:zone,weekday:'short',day:'2-digit',month:'short',hour:'2-digit',minute:'2-digit',hourCycle:'h23'}).formatToParts(timestamp);
  const part=key=>parts.find(value=>value.type===key)?.value || '';
  const title=value=>(value[0].toUpperCase()+value.slice(1)).replace(/\./g,'').slice(0,3);
  return `${title(part('weekday'))}, ${part('day')} ${title(part('month'))} - ${part('hour')}:${part('minute')}h`;
}

export function screensaverContent(layout,states,now,zone,origin){
  const settings=layout.settings || {},spanish=layout.header?.language!=='en';
  let event='',media='',artwork='';
  if(settings.screensaver_show_event){
    const view=calendarView(layout.widgets?.calendar?.sources || [],states,now,zone,spanish,layout.clock_area?.time_format==='12h');
    if(view.nextStart!==undefined)event=view.title+' · '+screensaverEventStart(view.nextStart,zone,spanish);
  }
  const player=states[layout.widgets?.multimedia?.entity];
  if(settings.screensaver_show_media && player?.state==='playing'){
    const attrs=player.attributes || {};
    media=[attrs.media_artist,attrs.media_title].filter(value=>value && !['unknown','unavailable','None'].includes(value)).join(' · ');
    try {const url=new URL(attrs.entity_picture,origin);if(attrs.entity_picture && ['http:','https:'].includes(url.protocol))artwork=url.href;}catch{}
  }
  return {event,media,artwork};
}
