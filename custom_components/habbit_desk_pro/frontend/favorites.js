import {BadgeSettings} from "./badges.js?v=1.1.1";
import {favoriteViews} from "./preview.js?v=1.1.1";
import {entityField} from "./entity-picker.js?v=1.1.1";
import {ORIGINAL_ICONS, favoriteSymbol, deviceActive} from "./favorite-icons.js?v=1.1.1";

const ACTIONS = {
  light: ["toggle", "turn_on", "turn_off"], switch: ["toggle", "turn_on", "turn_off"],
  fan: ["toggle", "turn_on", "turn_off"], climate: ["toggle", "turn_on", "turn_off"],
  cover: ["toggle", "open_cover", "close_cover", "stop_cover"],
  media_player: ["media_play_pause", "media_next_track", "media_previous_track", "media_stop", "turn_on", "turn_off", "toggle"],
  scene: ["turn_on"], script: ["turn_on", "turn_off", "toggle"], button: ["press"], input_button: ["press"],
  vacuum:["start","pause","stop","return_to_base"], lock:["lock","unlock"], humidifier:["toggle","turn_on","turn_off"],
  input_boolean: ["toggle", "turn_on", "turn_off"], automation: ["trigger", "toggle", "turn_on", "turn_off"],
};
const NAMES = {toggle: "Alternar", turn_on: "Encender / activar", turn_off: "Apagar / desactivar",
  open_cover: "Abrir", close_cover: "Cerrar", stop_cover: "Detener", media_play_pause: "Reproducir / pausar",
  media_next_track: "Siguiente pista", media_previous_track: "Pista anterior", media_stop: "Detener reproducción",
  press: "Pulsar", trigger: "Ejecutar"};
const SPECIAL_DEVICES = {none: "Ninguno", printer: "Impresora 3D"};
const actions = (entity) => Object.fromEntries((ACTIONS[entity.split(".")[0]] ?? []).map((action) =>
  [entity.split(".")[0] + "." + action, NAMES[action]]));
const node = (tag, className, text) => {
  const element = document.createElement(tag);
  element.className = className;
  if (text !== undefined) element.textContent = text;
  return element;
};
export function legacyFavorites(config) {
  if (!config || config.enabled === false) return [];
  if (config.items) return config.items;
  return [
    {entity: config.light || "", icon: "google:light", action: "light.toggle"},
    {entity: config.cover1 || config.cover2 || "", icon: "google:blinds", action: "habbit.covers"},
    {entity: config.printer || "", icon: "google:deployed_code", action: "habbit.printer"},
    {entity: config.climate || config.fan || "", icon: "habbit:temperature", action: "habbit.temperature"},
  ].filter((item) => item.entity);
}
export function menuDevices(config, states = {}, language = "es") {
  if (!config || config.enabled === false) return [];
  if (Array.isArray(config.devices)) return config.devices;
  const favorites = legacyFavorites(config), spanish = language !== "en";
  // Match DEVICES in the firmware exactly. Home shortcuts are a separate list:
  // they may have friendly names, grouped actions or a dynamic temperature icon.
  const definitions = [["light", "Luz del estudio", "Study light", "google:light", "light.toggle"],
    ["cover1", "Estor 1", "Blind 1", "google:blinds", "habbit.covers"],
    ["cover2", "Estor 2", "Blind 2", "google:blinds", "habbit.covers"],
    ["fan", "Ventilador", "Fan", "google:mode_fan", "fan.toggle"],
    ["climate", "Calefacción", "Heating", "google:mode_heat", "climate.toggle"],
    ["printer", "Impresora 3D", "3D printer", "google:deployed_code", "habbit.printer"]];
  return definitions.filter(([key]) => config[key]).map(([key, es, en, icon, action]) => ({
    entity: config[key], name: spanish ? es : en, icon, action,
    favorite: favorites.some((item) => item.entity === config[key]),
  }));
}

export function menuDeviceState(item, states, language = "es") {
  const spanish=language!=="en", members=deviceMembers(item);
  const available=members.map((entity)=>states[entity]).filter((entity)=>entity?.state && !["unknown","unavailable"].includes(entity.state));
  if(!available.length)return {text:spanish?"Sin datos":"No data",opacity:64/255,active:false};
  const active=members.some(entity=>states[entity] && !['unknown','unavailable'].includes(states[entity].state) && deviceActive(entity,states[entity].state));
  let text;
  if(members.every(entity=>entity.startsWith("cover."))) {
    const positions=available.map((entity)=>entity.attributes?.current_position)
      .filter((value)=>value!==undefined && value!==null && String(value).trim()!=="" && Number.isFinite(Number(value)) && Number(value)>=0 && Number(value)<=100).map(Number);
    text=positions.length?Math.round(positions.reduce((total,value)=>total+value,0)/positions.length)+"%":(spanish?"Sin datos":"No data");
  } else text=active?(spanish?"Activo":"On"):(spanish?"Apagado":"Off");
  return {text,opacity:active?1:115/255,active};
}

export function deviceAction(item) { return item.action === "detail" || ["habbit.covers","habbit.printer"].includes(item.action) ? "detail" : "toggle"; }
export function deviceMembers(item) { return item.entities?.length ? item.entities : [item.entity]; }
export function canCombineDeviceEntities(item,entity,items=[]) {
  const members=deviceMembers(item);
  if(members.includes(entity))return true;
  const owner=items.find(other=>other.entity!==item.entity && deviceMembers(other).includes(entity));
  return new Set([...members,...(owner?deviceMembers(owner):[entity])]).size<=2;
}
export function deviceDetailIcon(item, entity) { return Object.hasOwn(item.entity_icons ?? {},entity) ? item.entity_icons[entity] : entity===item.entity ? item.icon || "" : ""; }
export function memberIcons(item) { return Object.fromEntries(deviceMembers(item).map(entity=>[entity,deviceDetailIcon(item,entity)])); }
const validIcon=value=>!value || /^mdi:[a-z0-9]+(?:-[a-z0-9]+)*$/.test(value) || Object.hasOwn(ORIGINAL_ICONS,value) || value==='habbit:temperature';
export function orderedDeviceSettings(items, config) {
  const home = homeFavoritesFromMenu(items, config);
  const rank = new Map(home.map((item, index) => [item.entity, index]));
  return items.map((item, index) => ({item, index})).sort((a, b) => {
    const position = ({item, index}) => item.favorite ? (rank.get(item.entity) ?? home.length + index) : home.length + items.length + index;
    return position(a) - position(b);
  });
}
export function normalizedDevice(item) {
  const value={...item,action:deviceAction(item)};
  if(value.entities?.length===1)delete value.entities;
  return value;
}
export function homeFavoritesFromMenu(items, config, preferredOrder) {
  const originalMenu = menuDevices(config), originalHome = legacyFavorites(config);
  const candidates = items.filter((item) => item.favorite).map((item) => {
    const before = originalMenu.find((entry) => entry.entity === item.entity);
    const home = originalHome.find((entry) => entry.entity === item.entity);
    // Merely changing a menu name or a favourite flag must not replace the
    // existing grouped/dynamic Home action with the menu's direct action.
    if (home && before && !["toggle","detail"].includes(item.action) && item.icon === before.icon && item.action === before.action) return {...home};
    return {entity:item.entity, icon:item.icon, action:item.action, ...(item.entity_icons ? {entity_icons:{...item.entity_icons}} : {}), ...(item.climate_types ? {climate_types:{...item.climate_types}} : {}), ...(item.entities?.length>1 ? {entities:[...item.entities]} : {})};
  });
  const ordered = [], used = new Set();
  for (const home of preferredOrder ?? originalHome) {
    const index = candidates.findIndex((item, index) => !used.has(index) && item.entity === home.entity);
    if (index >= 0) { ordered.push(candidates[index]); used.add(index); }
    else if (!originalMenu.some((item) => item.entity === home.entity) &&
             originalHome.some((item) => item.entity === home.entity)) ordered.push({...home});
  }
  candidates.forEach((item,index) => { if (!used.has(index)) ordered.push(item); });
  return ordered;
}
export class FavoriteSettings extends BadgeSettings {
  constructor(container, options) { super(container, options); Object.assign(this, options); }
  openDevice(entity) {
    const index=this.getBadges().findIndex(item=>deviceMembers(item).includes(entity));
    if(index<0)return false;
    this.open=new Set([index]);
    for(const card of this.container.querySelectorAll('details.favorite-card'))
      card.open=Number(card.dataset.index)===index;
    return true;
  }
  render() {
    const root = node("div", "badge-settings");
    const items = this.getBadges();
    const entities = Object.fromEntries(Object.entries(this.getStates()).filter(([id]) => ACTIONS[id.split(".")[0]])
      .sort(([a], [b]) => a.localeCompare(b)).map(([id, state]) => [id, (state.attributes.friendly_name || id) + " · " + id]));
    const toolbar = node("div", "badge-toolbar");
    toolbar.append(node("p", "badge-help", this.menu ? `${items.length} dispositivos · ${Math.ceil(items.length/9)} páginas · ${items.filter((item) => item.favorite).length} de 4 favoritos en Home` : `${items.length} de 4 accesos. El acceso a Dispositivos se mantiene al final.`));
    const add = node("button", "secondary-button", this.menu ? "Añadir dispositivo" : "Añadir acceso");
    add.type = "button";
    add.disabled = (!this.menu && items.length >= 4) || !Object.keys(entities).some((entity)=>!items.some((item)=>deviceMembers(item).includes(entity)));
    add.dataset.action = "add-favorite";
    add.onclick = () => {
      const entity = Object.keys(entities).find((entity)=>!items.some((item)=>deviceMembers(item).includes(entity)));
      if(!entity)return;
      this.open = new Set([items.length]);
      this.commit((values) => values.push({entity, icon: "mdi:power", action: this.menu ? "toggle" : Object.keys(actions(entity))[0], ...(this.menu ? {name: this.getStates()[entity]?.attributes.friendly_name || entity, favorite: false} : {})}), true);
    };
    toolbar.append(add); root.append(toolbar);
    if (!items.length) root.append(node("p", "badge-empty", this.menu ? "Añade el primer dispositivo al menú. Márcalo como favorito si también quieres verlo en Home." : "Añade dispositivos, escenas o scripts a tus accesos rápidos."));
    const ordered = this.menu ? orderedDeviceSettings(items, this.getConfig?.() ?? {}) : items.map((item, index) => ({item, index}));
    const homeOrder = ordered.filter(({item}) => item.favorite).map(({item}) => item.entity);
    ordered.forEach(({item, index}) => {
      const card = node("details", "favorite-card badge-card");
      card.dataset.index = index;
      card.open = this.open.has(index);
      let notified=false;
      const notifyEdit=()=>{if(!notified){notified=true;this.onEdit?.(this.getBadges()[index]);}};
      card.ontoggle = () => { if (card.isConnected) { if (card.open) { this.open.add(index);notifyEdit(); } else {this.open.delete(index);notified=false;} } };
      const summary = node("summary", "badge-summary");
      const symbol = node("span", "favorite-settings-symbol");
      symbol.append(favoriteSymbol(item.icon, this.getConfig?.() ?? {}, this.getStates()));
      const copy=node("span","favorite-settings-copy");
      copy.append(node("strong","badge-name",this.menu ? item.name || item.entity : this.getStates()[item.entity]?.attributes.friendly_name || item.entity));
      if(this.menu) {
        const identifiers = node("span", "favorite-entities");
        for (const entity of deviceMembers(item)) identifiers.append(node("small", "favorite-entity", entity));
        copy.append(identifiers);
      }
      const controls = node("span", "favorite-card-actions");
      const iconButton = (icon, label, action) => {
        const button = node("button", "icon-button"); button.type = "button";
        button.title = label; button.setAttribute("aria-label", label);
        const image = node("ha-icon", ""); image.setAttribute("icon", icon); image.setAttribute("aria-hidden", "true"); button.append(image);
        button.onclick = (event) => { event.preventDefault(); event.stopPropagation(); action(); };
        return button;
      };
      if (this.menu) {
        if (item.favorite && this.onReorderFavorite) {
          const position = homeOrder.indexOf(item.entity);
          const name = item.name || item.entity;
          for (const [direction, offset, icon, description] of [
            ["up", -1, "mdi:arrow-up", "Adelantar en Home"],
            ["down", 1, "mdi:arrow-down", "Retrasar en Home"],
          ]) {
            const neighbor = homeOrder[position + offset];
            const action = "move-favorite-" + direction;
            const button = iconButton(icon, `${description}: ${name}`, () => {
              if (!neighbor) return;
              this.onReorderFavorite(item.entity, neighbor);
              this.render();
              const moved = this.container.querySelector(`.favorite-card[data-index="${index}"]`);
              (moved?.querySelector(`[data-action="${action}"]:not(:disabled)`) ??
                moved?.querySelector('[data-action^="move-favorite-"]:not(:disabled)'))?.focus({preventScroll: true});
            });
            button.dataset.action = action;
            button.disabled = neighbor === undefined;
            controls.append(button);
          }
        }
        const favorite = iconButton(item.favorite ? "mdi:heart" : "mdi:heart-outline",
          item.favorite ? "Quitar de favoritos" : "Marcar como favorito", () => {
            this.commit((values) => {
              if (!values[index].favorite && values.filter((device) => device.favorite).length >= 4) return;
              values[index].favorite = !values[index].favorite;
            }, true);
          });
        favorite.dataset.action = "toggle-favorite";
        favorite.setAttribute("aria-pressed", String(!!item.favorite));
        favorite.classList.toggle("is-favorite", !!item.favorite);
        favorite.disabled = !item.favorite && items.filter((device) => device.favorite).length >= 4;
        if (favorite.disabled) favorite.title = "Puedes marcar un máximo de 4 favoritos";
        controls.append(favorite);
      }
      const edit = iconButton("mdi:pencil", "Editar dispositivo", () => {
        card.open = !card.open;
        if (card.open) { this.open.add(index);notifyEdit(); } else {this.open.delete(index);notified=false;}
      });
      edit.dataset.action = "edit-favorite";
      controls.append(edit); summary.append(symbol, copy, controls);
      const body = node("div", "badge-card-body");
      const fields = node("div", "badge-form-grid");
      body.append(fields);
      const set = (key, value, redraw = false) => this.commit((values) => { values[index][key] = value; }, redraw);
      fields.append(entityField(this.menu && deviceMembers(item).length > 1 ? "Entidad principal" : "Entidad", item.entity, Object.fromEntries(Object.entries(entities).filter(([entity])=>entity===item.entity || !items.some((other,i)=>i!==index && deviceMembers(other).includes(entity)))), (entity) => this.commit((values) => {
        if (values[index].entity === entity) return;
        if (this.menu && (!values[index].name || values[index].name === values[index].entity ||
            values[index].name === this.getStates()[values[index].entity]?.attributes.friendly_name))
          values[index].name = this.getStates()[entity]?.attributes.friendly_name || entity;
        values[index].entity = entity;
        values[index].action = this.menu ? "toggle" : Object.keys(actions(entity))[0];
        delete values[index].entities;delete values[index].entity_icons;delete values[index].climate_types;
        if(!entity.startsWith("vacuum."))delete values[index].vacuum;
      }, true), {onError: this.onError}), this.field(this.menu && deviceMembers(item).length>1?"Icono del grupo":"Icono", deviceMembers(item).length===1?deviceDetailIcon(item,item.entity):item.icon, null, (value) => {
        if (!validIcon(value)) {
          throw Error("Introduce un icono mdi:… o conserva el identificador original de Google.");
        }
        this.commit(values=>{const target=values[index],icons=deviceMembers(target).length>1?memberIcons(target):null;target.icon=value;if(icons)target.entity_icons=icons;else delete target.entity_icons;},true);
      }), this.field("Acción al pulsar", this.menu?deviceAction(item):item.action,
        this.menu?{toggle:"Toggle",detail:"Detalle"}:{...actions(item.entity)}, (value) => set("action", value)));
      if (this.menu) {
        fields.prepend(this.field(deviceMembers(item).length>1?"Nombre del grupo":"Nombre del dispositivo", item.name || "", null, (value) => set("name", value, true), {limit: 80}));
        const members=deviceMembers(item);
        const climateMembers=members.filter(entity=>entity.startsWith('climate.'));
        if(climateMembers.length){
          const climateFields=node('fieldset','device-climate-options');climateFields.append(node('legend','','Tipo de climatización'));
          for(const entity of climateMembers){const field=this.field(this.getStates()[entity]?.attributes?.friendly_name || entity,item.climate_types?.[entity] || 'auto',{auto:'Automático',heating:'Calefacción',cooling:'Aire acondicionado'},value=>this.commit(values=>{values[index].climate_types={...values[index].climate_types,[entity]:value};},true));field.querySelector('select').dataset.climateType=entity;climateFields.append(field);}
          climateFields.append(node('p','badge-help','En reposo o Auto se usa el tipo elegido. Cuando el equipo indica que calienta o enfría, el color sigue su modo real.'));
          body.append(climateFields);
        }
        body.append(node("p","badge-help",members.length>1?"El icono del grupo se usa en Home. Puedes elegir otro para cada entidad en su detalle; vacío muestra un interruptor en luces e interruptores.":"En luces e interruptores, deja el icono vacío para mostrar un interruptor en el detalle. El acceso de Home conserva un símbolo de encendido."));
        const specialField=this.field("Dispositivos especiales",item.printer?"printer":"none",SPECIAL_DEVICES,(type)=>this.commit(values=>{
          if(type==="printer"){values[index].printer ??={};delete values[index].vacuum;values[index].action="detail";}
          else {delete values[index].printer;delete values[index].printer_model;delete values[index].printer_name;}
        },true));
        const specialSelect=specialField.querySelector("select");specialSelect.classList.add("device-special-type");specialSelect.disabled=members.length>1;
        if(members.length>1)specialField.append(node("small","badge-help","Disponible para dispositivos individuales."));
        fields.append(specialField);
        if(!item.printer && members.some(entity=>entity.startsWith("vacuum."))) {
          const vacuumFields=node("fieldset","device-printer-fields device-vacuum-fields");
          vacuumFields.append(node("legend","","Sensores del robot aspirador"));
          const bindings=[
            ["Batería (%)","battery_entity",["sensor"]],
            ["Depósito de agua (activo = sin agua)","water_entity",["binary_sensor"]],
          ];
          for(const [title,key,domains] of bindings)vacuumFields.append(entityField(title,item.vacuum?.[key] || "",
            Object.fromEntries(Object.entries(this.getStates()).filter(([id])=>domains.includes(id.split(".")[0])).map(([id,state])=>[id,(state.attributes?.friendly_name || id)+" · "+id])),
            value=>this.commit(values=>{values[index].vacuum={...values[index].vacuum,[key]:value};}),{allowEmpty:true,onError:this.onError}));
          vacuumFields.append(node("p","badge-help","El progreso, la habitación, el tiempo y los errores se vinculan a los sensores del mismo dispositivo; si no existen, se usan sus atributos disponibles. La batería usa su atributo si no seleccionas un sensor. Para el depósito selecciona el sensor de escasez de agua: activo significa sin agua. En grupos, estos sensores corresponden al primer aspirador."));
          body.append(vacuumFields);
        }
        if(item.printer) {
          const printerFields=node("fieldset","device-printer-fields");printerFields.append(node("legend","","Sensores y controles de la impresora"));
          const printerName=this.field("Nombre de la impresora",item.printer_name || "",null,
            value=>this.commit(values=>{if(value)values[index].printer_name=value;else delete values[index].printer_name;}),{limit:80});
          printerName.querySelector("input").placeholder="Impresora 3D";
          printerFields.append(printerName);
          const bindings=[
            ["Estado de impresión","state_entity",["sensor","binary_sensor","select","input_select"]],
            ["Progreso (%)","progress_entity",["sensor","number","input_number"]],
            ["Archivo","file_entity",["sensor"]],["Tiempo restante o finalización estimada","finish_entity",["sensor"]],
            ["Temperatura de la cama","bed_temperature_entity",["sensor"]],["Temperatura del extrusor","nozzle_temperature_entity",["sensor"]],
            ["Conexión / Octoprint","connection_entity",["binary_sensor","sensor","switch"]],
            ["Alimentación","power_entity",["switch","input_boolean"]],
            ["Pausar impresión","pause_entity",["button","input_button","script"]],
            ["Reanudar impresión","resume_entity",["button","input_button","script"]],
            ["Detener impresión","stop_entity",["button","input_button","script"]],
          ];
          for(const [title,key,domains] of bindings)printerFields.append(entityField(title,item.printer[key] || "",
            Object.fromEntries(Object.entries(this.getStates()).filter(([id])=>domains.includes(id.split(".")[0])).map(([id,state])=>[id,(state.attributes?.friendly_name || id)+" · "+id])),
            value=>this.commit(values=>{values[index].printer[key]=value;}),{allowEmpty:true,onError:this.onError}));
          body.append(printerFields);
        }
        if (members.length > 1) {
          const breakdown = node("div", "device-member-breakdown");
          breakdown.append(node("strong", "", "Entidades agrupadas"));
          const list = node("ul", "device-member-list");
          for (const entity of members) {
            const row = node("li", "");
            const name = this.getStates()[entity]?.attributes?.friendly_name;
            if (name && name !== entity) row.append(node("span", "", name));
            row.append(node("small", "favorite-entity", entity));
            const iconField=this.field("Icono de la entidad (opcional)",deviceDetailIcon(item,entity),null,value=>{
              if(!validIcon(value))throw Error("Introduce un icono mdi:… válido o deja el campo vacío.");
              this.commit(values=>{values[index].entity_icons={...memberIcons(values[index]),[entity]:value};},true);
            });
            const input=iconField.querySelector('input');input.dataset.entityIcon=entity;input.placeholder='Sin icono · interruptor';row.append(iconField);list.append(row);
          }
          breakdown.append(list); fields.append(breakdown);
        }
        const group=node("details","device-group-options");group.append(node("summary","","Agrupar entidades"));
        group.append(node("p","badge-help","Máximo 2 entidades por pantalla, también de distintos dominios. Toggle actúa sobre ambas y Detalle muestra sus controles uno al lado del otro."));
        const search=document.createElement("input");search.type="search";search.placeholder="Buscar por nombre o entidad de cualquier dominio compatible";group.append(search);
        const list=node("div","device-group-list");group.append(list);
        const possible={...entities};
        for(const member of members)if(!possible[member])possible[member]=member;
        for(const [entity,name] of Object.entries(possible)) {
          const label=node("label","checkbox",name),check=document.createElement("input");check.type="checkbox";check.value=entity;check.checked=members.includes(entity);check.disabled=entity===item.entity || !!item.printer || items.some(other=>other.printer && deviceMembers(other).includes(entity)) || !canCombineDeviceEntities(item,entity,items);
          check.onchange=()=>{
            if(check.checked && !canCombineDeviceEntities(this.getBadges()[index],entity,this.getBadges())){
              check.checked=false;this.onError("Se pueden combinar como máximo 2 entidades por pantalla.");return;
            }
            const current=structuredClone(this.getBadges()),target=current[index],icons=memberIcons(target),types={...target.climate_types};
            let selected=check.checked?[...deviceMembers(target),entity]:deviceMembers(target).filter((value)=>value!==entity);
            if(check.checked)for(let i=current.length-1;i>=0;i--)if(i!==index && deviceMembers(current[i]).includes(entity)) {
              Object.assign(icons,memberIcons(current[i]));Object.assign(types,current[i].climate_types);if(!target.vacuum && current[i].vacuum)target.vacuum=structuredClone(current[i].vacuum);selected.push(...deviceMembers(current[i]));target.favorite=target.favorite || current[i].favorite;current.splice(i,1);
            }
            target.entities=[...new Set(selected)];target.entity_icons=Object.fromEntries(target.entities.map(id=>[id,icons[id] ?? ""]));target.action=deviceAction(target);target.climate_types=Object.fromEntries(Object.entries(types).filter(([id])=>target.entities.includes(id)));if(!Object.keys(target.climate_types).length)delete target.climate_types;
            if(!target.entities.some(id=>id.startsWith("vacuum.")))delete target.vacuum;
            if(target.entities.length===1){target.icon=target.entity_icons[target.entity];delete target.entities;delete target.entity_icons;}
            this.onChange(current);this.open=new Set([current.indexOf(target)]);this.render();
          };
          label.append(check);list.append(label);
        }
        search.oninput=()=>{for(const label of list.children)label.hidden=!label.textContent.toLowerCase().includes(search.value.toLowerCase());};
        body.append(group);
        if(members.length>1) {
          const split=node("button","text-button","Desagrupar");split.type="button";
          split.onclick=()=>this.commit((values)=>{
            const icons=memberIcons(values[index]),types={...values[index].climate_types};
            delete values[index].entities;delete values[index].entity_icons;values[index].icon=icons[item.entity];delete values[index].climate_types;if(types[item.entity])values[index].climate_types={[item.entity]:types[item.entity]};
            for(const entity of members.slice(1))values.push({...values[index],climate_types:types[entity]?{[entity]:types[entity]}:{},entity,icon:icons[entity],name:this.getStates()[entity]?.attributes.friendly_name || entity,favorite:false});
            for(const value of values)if(!deviceMembers(value).some(id=>id.startsWith("vacuum.")))delete value.vacuum;
          },true);body.append(split);
        }

      }
      const remove = node("button", "text-button badge-remove", this.menu ? "Eliminar dispositivo" : "Eliminar acceso");
      remove.type = "button"; remove.dataset.action = "remove-favorite";
      remove.onclick = () => {
        this.open = new Set([...this.open].filter((i) => i !== index).map((i) => i > index ? i - 1 : i));
        this.commit((values) => values.splice(index, 1), true);
      };
      if (Object.hasOwn(ORIGINAL_ICONS, item.icon) || item.icon === "habbit:temperature") {
        body.append(node("p", "badge-help", "Se conserva el icono original de la Tab5. Puedes sustituirlo escribiendo un identificador mdi:…"));
      }
      body.append(remove); card.append(summary, body); root.append(card);
    });
    const fixed = node("div", "favorite-fixed");
    fixed.append(favoriteSymbol("habbit:devices"), node("span", "", "Dispositivos · acceso fijo al final"));
    root.append(fixed);
    this.container.replaceChildren(root);
    this.refreshSummaries();
  }
  refreshSummaries() {
    const config = this.getConfig?.() ?? {};
    const views = favoriteViews({...config, enabled: true, items: this.getBadges()}, this.getStates());
    this.container.querySelectorAll(".favorite-card").forEach((card) => {
      const index = Number(card.dataset.index);
      const item = this.getBadges()[index];
      if (!item) return;
      card.querySelector(".favorite-settings-symbol").replaceChildren(favoriteSymbol(item.icon, this.getConfig?.() ?? {}, this.getStates()));
      card.querySelector(".favorite-settings-symbol").style.opacity = views[index]?.[1] ?? 1;
    });
  }
}
