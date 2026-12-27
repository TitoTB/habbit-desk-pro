import {menuDevices, menuDeviceState} from "./favorites.js?v=1.1.1";
import {previewIcon, weatherGlyph, widgetViews} from "./preview.js?v=1.1.1";

import {HISTORY_PERIODS, historyGeometry} from "./history-preview.js?v=1.1.1";
import {forecastDays, forecastTemperature} from "./weather-preview.js?v=1.1.1";
import {renderDeviceDetail} from "./device-detail-preview.js?v=1.1.1";
import {humidifierTankBinding} from "./humidifier-tank.js?v=1.1.1";
import {screensaverContent} from "./screensaver.js?v=1.1.1";

const ASSETS = new URL("./", import.meta.url);
const names = {settings: "Configuración", screensaver: "Salvapantallas", history: "Histórico", devices: "Dispositivos", weather: "Clima", calendar: "Calendario", multimedia: "Multimedia", goal: "Objetivo", vacuum: "Robot aspirador", printer: "Impresora 3D"};
const element = (tag, className, text) => {
  const result = document.createElement(tag); result.className = className;
  if (text !== undefined) result.textContent = text;
  return result;
};
const stateText = (state) => ({on:"Encendido", off:"Apagado", open:"Abierto", closed:"Cerrado", opening:"Abriendo", closing:"Cerrando", playing:"Reproduciendo", paused:"En pausa", idle:"En reposo", unavailable:"Sin datos", unknown:"Sin datos"}[state] || state || "Sin datos");
export function renderDetailPreview(container, page, layout, states, zone, forecast = {status: "idle", forecast: []}, history = {status:"idle", points:[], period:"today"}, onHistoryPeriod = () => {}, agenda = {status:"idle", events:[]}, deviceView = {page:0,onPage:()=>{}}) {
  const spanish = layout.header?.language !== "en";
  let device=page==='device_detail'?menuDevices(layout.favorites,states,layout.header?.language).find(item=>item.entity===deviceView.entity):null;
  if(page==='vacuum') {
    const entity=layout.widgets?.vacuum?.device_entity || layout.widgets?.vacuum?.entity;
    device=entity ? menuDevices(layout.favorites,states,layout.header?.language).find(item=>(item.entities || [item.entity]).includes(entity))
      || (entity.startsWith('vacuum.')?{entity,icon:'mdi:robot-vacuum',action:'detail',name:states[entity]?.attributes?.friendly_name}:null):null;
    if(device)page='device_detail';
  }
  if(device && device.entity===layout.widgets?.multimedia?.entity && (!device.entities || device.entities.length===1)){page='multimedia';device=null;}
  const tanks={};for(const entity of device?.entities || (device?[device.entity]:[]))if(entity.startsWith('humidifier.'))tanks[entity]=humidifierTankBinding(deviceView.registry,entity,states);
  const title = device ? device.name || device.entity : page === "history" && !spanish ? "History" : page === "weather" && !spanish ? "Weather" : names[page] || "Dispositivos";
  const ids = new Set(menuDevices(layout.favorites, states, layout.header?.language).flatMap((item) => item.entities?.length ? item.entities : [item.entity]));
  ids.add(layout.header?.weather_entity);
  for(const binding of Object.values(tanks))if(binding)ids.add(binding.entity_id);
  for(const item of menuDevices(layout.favorites,states,layout.header?.language))for(const id of Object.values(item.printer || {}))if(id)ids.add(id);
  for(const item of menuDevices(layout.favorites,states,layout.header?.language))for(const id of Object.values(item.vacuum || {}))if(id)ids.add(id);
  for (const config of Object.values(layout.widgets || {})) if (config && !Array.isArray(config)) {
    for (const key of ["entity", "progress_entity", "room_entity", "elapsed_entity", "file_entity", "finish_entity"]) if (config[key]) ids.add(config[key]);
    for (const key of ["sources", "agenda_sources"]) for (const id of config[key] || []) ids.add(id);
  }
  container.classList.toggle("is-screensaver", page === "screensaver");
  const signature = JSON.stringify([page, deviceView.entity, deviceView.historyBadge, deviceView.assistant, tanks, layout, [...ids].map((id) => states[id]), page === "weather" ? forecast : null, page === "history" ? history : null, page === "calendar" ? agenda : null, page === "devices" ? deviceView.page : null, ["multimedia", "screensaver"].includes(page) ? Math.floor(Date.now()/1000) : null, page === "weather" ? new Date().toLocaleDateString("en-CA", {timeZone: zone}) : null, page === "device_detail" && device && (device.printer || device.entity===layout.favorites?.printer || device.entity===layout.widgets?.printer?.device_entity) ? Math.floor(Date.now()/60000) : null]);
  if (container.dataset.signature === signature) return title;
  container.dataset.signature = signature;
  const heading = element("strong", "detail-title", title);
  const close = element("span", "detail-close"); close.append(previewIcon("mdi:close-thick"));
  const body = element("div", "detail-body");
  container.replaceChildren(heading, close, body);
  if(page === 'screensaver'){
    body.classList.add('detail-screensaver');
    const content=screensaverContent(layout,states,Date.now(),zone,location.origin);
    if(content.artwork){
      const picture = element('img', 'screensaver-artwork');
      const shade = element('div', 'screensaver-shade');
      picture.alt = '';
      picture.hidden = shade.hidden = true;
      picture.onload = () => { picture.hidden = shade.hidden = false; };
      picture.onerror = () => { picture.hidden = shade.hidden = true; };
      body.append(picture, shade);
      picture.src = content.artwork;
      if (picture.complete && picture.naturalWidth) picture.hidden = shade.hidden = false;
    }
    const line=(text,icon,cls)=>{const row=element('div',cls);row.append(previewIcon(icon),element('span','',text));body.append(row);};
    if(content.media)line(content.media,'mdi:music','screensaver-media');
    const format12=layout.clock_area?.time_format==='12h';
    const parts=new Intl.DateTimeFormat(spanish?'es-ES':'en-GB',{timeZone:zone,hour:'2-digit',minute:'2-digit',hourCycle:format12?'h12':'h23'}).formatToParts(new Date());
    const clock=element('div','screensaver-clock',parts.filter(part=>['hour','minute','literal'].includes(part.type)).map(part=>part.value).join('').trim());
    const families={outfit:'Outfit',figtree:'Figtree',space_grotesk:'Space Grotesk',rajdhani:'Rajdhani'};
    clock.style.fontFamily=`"Habbit Clock ${families[layout.clock_area?.font] || 'Outfit'}", sans-serif`;
    body.append(clock,element('span','screensaver-period',format12?(parts.find(part=>part.type==='dayPeriod')?.value || ''):''));
    if(content.event)line(content.event,'mdi:calendar','screensaver-event');
  } else if(page === 'settings'){
    body.classList.add('detail-screen-settings');
    for(const [key,caption,icon,fallback] of [['brightness',spanish?'Brillo':'Brightness','mdi:brightness-6',100],['volume',spanish?'Volumen':'Volume','mdi:volume-high',80]]){
      const card=element('div','detail-setting-card');const heading=element('div','detail-setting-heading');
      heading.append(previewIcon(icon),element('span','',caption),element('span','detail-setting-value',(layout.settings?.[key] ?? fallback)+'%'));
      const track=element('div','detail-setting-track'),fill=element('span','');fill.style.width=(layout.settings?.[key] ?? fallback)+'%';track.append(fill);card.append(heading,track);body.append(card);
    }
    for(const [key,caption,icon,fallback] of [['screensaver_seconds',spanish?'Salvapantallas':'Screensaver','mdi:monitor-shimmer',60],['screen_off_seconds',spanish?'Apagado':'Screen off','mdi:monitor-off',300]]){
      const seconds=layout.settings?.[key] || 0,delay=seconds || fallback,minutes=delay>=60 && delay%60===0;
      const card=element('div','detail-setting-card detail-idle-card'),heading=element('div','detail-setting-heading detail-idle-heading');
      const toggle=element('span','detail-idle-toggle'+(seconds?' is-enabled':''));toggle.setAttribute('role','switch');toggle.setAttribute('aria-checked',String(!!seconds));toggle.setAttribute('aria-label',caption);
      heading.append(previewIcon(icon),element('span','',caption),toggle);
      const controls=element('div','detail-idle-controls'+(seconds?'':' is-disabled'));
      controls.append(element('span','detail-idle-step','−'),element('strong','detail-idle-value',String(delay/(minutes?60:1))),element('span','detail-idle-step','+'),element('span','detail-idle-unit',minutes?(spanish?'Minutos':'Minutes'):(spanish?'Segundos':'Seconds')));
      card.append(heading,controls);body.append(card);
    }
  } else if(page==='device_detail' && device){
    container._deviceDetailState ??= new Map();
    renderDeviceDetail(body,device,layout,states,spanish,container._deviceDetailState,tanks);
  } else if(page==='vacuum') {
    body.append(element('p','detail-empty',spanish?'Selecciona un robot aspirador para ver su detalle':'Select a robot vacuum to view its detail'));
  } else if (page === "history") {
    body.classList.add("detail-history");
    const badge = Object.hasOwn(deviceView, "historyBadge") ? deviceView.historyBadge : layout.clock_area?.badge?.[0];
    const card = element("div", "detail-history-card"); body.append(card);
    if (!badge) card.append(element("p", "detail-empty", spanish ? "Selecciona una entidad para consultar su histórico" : "Select an entity to view its history"));
    else {
      const entity = badge.history_entity || badge.entity;
      const caption = element("div", "detail-history-caption"); caption.append(previewIcon(badge.icon));
      const label = history.name || states[entity]?.attributes.friendly_name || entity;
      const unit = history.unit ?? states[entity]?.attributes.unit_of_measurement ?? "";
      caption.append(element("span", "", label + (unit ? " · " + unit : ""))); body.append(caption);
      const periods = element("div", "detail-history-periods");
      const captions = spanish ? ["Hoy", "Ayer", "Esta semana", "Este mes"] : ["Today", "Yesterday", "This week", "This month"];
      HISTORY_PERIODS.forEach((period, index) => {
        const button = element("button", "", captions[index]); button.type = "button";
        button.dataset.period = period; button.setAttribute("aria-pressed", String(period === history.period));
        button.onclick = () => onHistoryPeriod(period); periods.append(button);
      });
      body.append(periods);
      const geometry = history.status === "ready" ? historyGeometry(history) : null;
      if (!geometry) {
        const message = history.status === "error" ? (spanish ? history.message : "Could not load history")
          : history.status === "ready" ? (spanish ? "Sin estadísticas numéricas para este periodo" : "No numeric statistics for this period")
          : (spanish ? "Consultando el histórico…" : "Loading history…");
        card.append(element("p", "detail-empty", message));
      } else {
        const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
        svg.setAttribute("viewBox", "0 0 1184 496"); svg.setAttribute("role", "img");
        svg.setAttribute("aria-label", (spanish ? "Histórico de " : "History of ") + label);
        const add = (tag, attributes, text) => {
          const node = document.createElementNS(svg.namespaceURI, tag);
          for (const [key,value] of Object.entries(attributes)) node.setAttribute(key, value);
          if (text !== undefined) node.textContent = text;
          svg.append(node); return node;
        };
        const range = geometry.max - geometry.min;
        const decimals = Math.min(4, Math.max(0, 1-Math.floor(Math.log10(range/4))));
        for (let i=0;i<=4;i++) {
          add("line", {x1:128,y1:30+i*100,x2:1118,y2:30+i*100,class:"history-grid"});
          if (i<4) add("text", {x:110,y:30+i*100,"text-anchor":"end","dominant-baseline":"middle"},
            (geometry.max-range*i/4).toLocaleString(spanish ? "es-ES" : "en-GB", {maximumFractionDigits:decimals}));
          if (i>0) {
            const date = new Date((history.start+(history.end-history.start)*i/4)*1000);
            const format = ["today","yesterday"].includes(history.period) ? {hour:"2-digit",minute:"2-digit",hourCycle:"h23"} : {day:"numeric",month:"2-digit"};
            add("text", {x:128+990*i/4,y:465,"text-anchor":"middle"}, new Intl.DateTimeFormat(spanish ? "es-ES" : "en-GB", {...format,timeZone:zone}).format(date));
          }
        }
        for (const path of geometry.paths) add("path", {d:path,class:"history-curve"});
        for (const [cx,cy] of geometry.dots) add("circle", {cx,cy,r:3,fill:"#c9f8f2"});
        card.append(svg);
      }
    }
  } else if (page === "devices" || !names[page]) {
    body.classList.add("detail-device-grid");
    const devices=menuDevices(layout.favorites,states,layout.header?.language);
    const pages=Math.max(1,Math.ceil(devices.length/9)),pageIndex=Math.max(0,Math.min(deviceView.page || 0,pages-1));
    for (const item of devices.slice(pageIndex*9,pageIndex*9+9)) {
      const card = element("button", "detail-device"); card.type = "button";
      card.onclick = () => deviceView.onDevice?.(item);
      const view=menuDeviceState(item,states,layout.header?.language);
      card.classList.toggle("is-active",view.active);
      const status = element("span", "", view.text); status.style.opacity=view.opacity;
      card.append(element("strong", "", item.name || item.entity), status);
      body.append(card);
    }
    if (!body.children.length) body.append(element("p", "detail-empty", "Añade tu primer dispositivo al menú"));
    const pager=element("div","detail-device-pages");
    const previous=element("button","","‹"),next=element("button","","›");previous.type=next.type="button";
    previous.disabled=pageIndex===0;next.disabled=pageIndex+1>=pages;
    previous.setAttribute("aria-label","Página anterior");next.setAttribute("aria-label","Página siguiente");
    previous.onclick=()=>deviceView.onPage(pageIndex-1);next.onclick=()=>deviceView.onPage(pageIndex+1);
    pager.append(previous,element("span","",`${pageIndex+1} / ${pages}`),next);
    if(pages>1)container.append(pager);
  } else if (page === "weather") {
    body.classList.add("detail-weather");
    const attrs = states[layout.header?.weather_entity]?.attributes || {};
    const days = forecastDays(forecast.forecast, zone);
    if (forecast.status !== "ready" || !days.length) {
      const messages = spanish ? {
        unconfigured: "Configura una entidad meteorológica", idle: "Consultando la previsión…", loading: "Consultando la previsión…",
        error: forecast.message || "No se pudo obtener la previsión diaria", ready: "No hay previsión diaria disponible",
      } : {unconfigured:"Configure a weather entity", idle:"Loading the forecast…", loading:"Loading the forecast…",
        error:"Could not load the daily forecast", ready:"No daily forecast available"};
      body.append(element("p", "detail-empty", messages[forecast.status] || messages.error));
    } else {
      const strip = element("div", "detail-days");
      strip.style.width = `calc(${days.length * 163 - 13} * var(--px))`;
      for (const day of days) {
        const column = element("div", "detail-day");
        const weekday = new Intl.DateTimeFormat(spanish ? "es-ES" : "en-GB", {weekday:"short", timeZone:day.labelZone}).format(day.date);
        const name = element("strong", "detail-weekday", weekday[0].toUpperCase() + weekday.slice(1).replace(".", "").slice(0,2));
        const [glyph, color] = weatherGlyph(day.condition);
        const symbol = element("span", "detail-weather-icon", glyph); symbol.style.color = color;
        const key = ({pouring:"rainy", "snowy-rainy":"snowy", lightning:"storm", "lightning-rainy":"storm", "windy-variant":"windy"})[day.condition] || day.condition;
        const pack = new Set(["sunny", "clear-night", "partlycloudy", "cloudy", "rainy", "snowy", "fog", "hail", "storm", "windy"]);
        if (pack.has(key)) {
          const image = element("img", "detail-weather-image"); image.alt = "";
          image.src = new URL("preview/weather-icons.local/" + key + ".png", ASSETS).href;
          image.onerror = () => image.replaceWith(symbol);
          column.append(image);
        } else column.append(symbol);
        const high = forecastTemperature(day.temperature, attrs.temperature_unit, layout.header?.temperature_unit);
        const low = forecastTemperature(day.templow, attrs.temperature_unit, layout.header?.temperature_unit);
        column.append(name, element("span", "detail-high", high), element("span", "detail-low", low));
        const probability = day.precipitation_probability;
        if (probability !== null && probability !== "" && probability !== undefined && Number.isFinite(Number(probability)) && probability >= 0 && probability <= 100)
          column.append(element("small", "detail-rain", (spanish ? "Lluvia " : "Rain ") + Math.round(probability) + "%"));
        strip.append(column);
      }
      body.append(strip);
    }
  } else if (page === "calendar") {
    body.classList.add("detail-agenda");
    const config=layout.widgets?.calendar || {};
    const sources=[...new Set([...(config.agenda_sources || []),...(config.sources || [])])];
    const palette=["#7ce3de","#ffd166","#f4a9c6","#c6b6ff","#a9e58e","#ffaa83","#98c4ff","#f6c5ee"];
    if(agenda.status!=="ready" || !agenda.events.length) {
      const message=agenda.status==="error" ? (spanish?agenda.message:"Could not load the agenda")
        : agenda.status==="unconfigured" ? (spanish?"Selecciona calendarios para mostrar su agenda":"Select calendars to view events")
        : agenda.status==="ready" ? (spanish?"Sin eventos en los próximos 14 días":"No events in the next 14 days")
        : (spanish?"Consultando la agenda…":"Loading the agenda…");
      body.append(element("p","detail-empty",message));
    }
    for (const event of agenda.events) {
      const row = element("div", "detail-event" + (event.description?" with-description":""));
      row.style.setProperty("--calendar-color",config.agenda_colors?.[event.entity] || palette[Math.max(0,sources.indexOf(event.entity))%palette.length]);
      const date=new Date(event.start*1000),end=new Date(event.end*1000);
      const ongoing=event.start<=Date.now()/1000;
      const day=element("div","agenda-event-date");
      day.append(element("strong","",new Intl.DateTimeFormat("en-GB",{day:"2-digit",timeZone:zone}).format(date)),
        element("span","",new Intl.DateTimeFormat(spanish?"es-ES":"en-GB",{month:"short",timeZone:zone}).format(date).replace(".","")));
      if(ongoing)day.style.color="#9de7e4";
      const title=element("strong","agenda-event-title",event.title || (spanish?"Sin título":"Untitled event"));
      const timeFormat={timeZone:zone,hour:"2-digit",minute:"2-digit",hourCycle:layout.clock_area?.time_format==="12h"?"h12":"h23"};
      let detail=event.all_day?(spanish?"Todo el día":"All day")
        : new Intl.DateTimeFormat(spanish?"es-ES":"en-GB",timeFormat).format(date)+" - "+new Intl.DateTimeFormat(spanish?"es-ES":"en-GB",timeFormat).format(end);
      if(ongoing)detail=(spanish?"En curso · ":"In progress · ")+detail;
      for(const value of [event.source,event.location])if(value)detail+=" · "+value;
      const subtitle=element("span","agenda-event-detail",detail);if(ongoing)subtitle.style.color="#9de7e4";
      row.append(day,element("span","agenda-event-divider"),title,subtitle);
      if(event.description)row.append(element("span","agenda-event-description",event.description));body.append(row);
    }
  } else {
    const config = layout.widgets?.[page];
    if (!config?.entity) body.append(element("p", "detail-empty", "Selecciona una entidad para este widget"));
    else {
      const view = widgetViews({[page]:{...config, hide_when_idle:false}}, states, Date.now(), zone, layout.header?.language !== "en", layout.clock_area?.time_format === "12h")[0];
      const card = element("div", "detail-feature");
      if (page === "multimedia") {
        body.classList.add("detail-media");card.classList.add("detail-media-card");
        const entity=states[config.entity],attrs=entity?.attributes || {};
        const active=["playing","buffering","paused"].includes(entity?.state);
        let artwork;
        try { const url=new URL(attrs.entity_picture,location.origin);if(active && attrs.entity_picture && ["http:","https:"].includes(url.protocol))artwork=url.href; } catch { /* No valid artwork. */ }
        if(artwork) {
          const backdrop=element("img","detail-media-backdrop");backdrop.src=artwork;backdrop.alt="";backdrop.onerror=()=>backdrop.remove();card.append(backdrop);
        }
        const cover=element("div","detail-media-art");cover.append(previewIcon("mdi:music-note"));
        if(artwork){const image=element("img","");image.src=artwork;image.alt="";image.onerror=()=>image.remove();cover.append(image);}card.append(cover);
        const copy=element("div","detail-media-copy");
        const status=entity?.state==="paused"?(spanish?"En pausa":"Paused"):["playing","buffering"].includes(entity?.state)?(spanish?"En reproducción":"Playing")
          :!entity || ["unknown","unavailable"].includes(entity.state)?(spanish?"Reproductor no disponible":"Player unavailable"):(spanish?"Sin reproducción":"Nothing playing");
        copy.append(element("span","detail-media-status",attrs.friendly_name?attrs.friendly_name+" · "+status:status),
          element("strong","detail-media-title",active && attrs.media_title || status),
          element("span","detail-media-artist",active && attrs.media_artist || ""),element("span","detail-media-album",active && attrs.media_album_name || ""));
        const duration=Number(attrs.media_duration),progress=view?.progress || 0;
        const known=active && duration>0 && duration<31536000 && attrs.media_position!=null && Number.isFinite(Number(attrs.media_position));
        const format=(value)=>Number.isFinite(value)&&value>=0?Math.floor(value/60)+":"+String(Math.floor(value%60)).padStart(2,"0"):"--:--";
        const times=element("div","detail-media-times");times.append(element("span","",format(known?duration*progress:NaN)),element("span","",format(known?duration:NaN)));copy.append(times);
        const track=element("div","detail-media-progress"),fill=element("span","");fill.style.width=progress*100+"%";track.append(fill);copy.append(track);
        const controls=element("div","detail-media-controls");
        for(const [icon,enabled] of view?.controls || []) {const control=element("span",enabled?"":"inactive");control.append(previewIcon(icon));controls.append(control);}copy.append(controls);
        const hasVolume=!!(Number(attrs.supported_features)&4) && attrs.volume_level!=null && Number.isFinite(Number(attrs.volume_level)) && entity && !["unknown","unavailable"].includes(entity.state);
        const volume=element("div","detail-media-volume"+(hasVolume?"":" inactive"));volume.append(element("span","",spanish?"Volumen":"Volume"));
        const slider=document.createElement("input");slider.type="range";slider.min=0;slider.max=100;slider.value=Math.round((attrs.volume_level || 0)*100);slider.disabled=true;
        slider.setAttribute("aria-label",spanish?"Volumen del reproductor (vista previa)":"Player volume (preview)");
        volume.append(slider,element("span","",!hasVolume?"--":Math.round(attrs.volume_level*100)+"%"));copy.append(volume);card.append(copy);
      } else card.append(previewIcon(view?.icon || "mdi:chart-line"), element("strong", "", view?.title || config.title || title), element("span", "", view?.detail || stateText(states[config.entity]?.state)), element("strong", "", view?.percent || ""));
      body.append(card);
    }
  }
  return title;
}
