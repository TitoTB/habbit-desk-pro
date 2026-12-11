import assert from 'node:assert/strict';
globalThis.FontFace=class {};
globalThis.document={fonts:{add(){}}};
const {screensaverContent,screensaverEventStart}=await import('../custom_components/habbit_desk_pro/frontend/screensaver.js');
assert.equal(screensaverEventStart(Date.parse('2026-12-11T23:00:00Z'),'Europe/Madrid'),'Sáb, 12 Dic - 00:00h');
assert.equal(screensaverEventStart(Date.parse('2026-07-04T22:00:00Z'),'Europe/Madrid'),'Dom, 05 Jul - 00:00h');
const now=Date.parse('2026-12-10T12:00:00Z'),origin='http://ha.local:8123';
const layout={header:{language:'es'},settings:{screensaver_show_event:true,screensaver_show_media:true},widgets:{calendar:{sources:['calendar.late','calendar.next']},multimedia:{entity:'media_player.room'}}};
const event=(title,start,end)=>({state:'off',attributes:{message:title,start_time:start,end_time:end}});
const states={'calendar.late':event('Más tarde','2026-12-10T16:00:00Z','2026-12-10T17:00:00Z'),
  'calendar.next':event('Reunión','2026-12-10T13:00:00Z','2026-12-10T14:00:00Z'),
  'media_player.room':{state:'playing',attributes:{media_title:'Canción',media_artist:'Artista',entity_picture:'/api/media_player_proxy/room'}}};
const view=()=>screensaverContent(layout,states,now,'Europe/Madrid',origin);
assert.equal(view().event,'Reunión · Jue, 10 Dic - 14:00h');assert.equal(view().media,'Artista · Canción');
assert.equal(view().artwork,origin+'/api/media_player_proxy/room');
for(const state of ['paused','off','idle','unavailable']){states['media_player.room'].state=state;assert.equal(view().media,'');assert.equal(view().artwork,'');}
states['media_player.room'].state='playing';states['media_player.room'].attributes.entity_picture='javascript:alert(1)';assert.equal(view().artwork,'');
layout.settings.screensaver_show_event=layout.settings.screensaver_show_media=false;
assert.deepEqual(view(),{event:'',media:'',artwork:''});
layout.settings.screensaver_show_event=true;states['calendar.next'].state=states['calendar.late'].state='unavailable';assert.equal(view().event,'');
console.log('PASS salvapantallas: evento combinado, opciones independientes, reproducción y fin, imagen válida y datos ausentes');
