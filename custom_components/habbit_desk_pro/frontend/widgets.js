import {BadgeSettings} from "./badges.js?v=0.1.31";
import {entityField, entityMatches} from "./entity-picker.js?v=0.1.31";
import {WIDGET_TITLES as TITLES, widgetOrder} from "./widget-policy.js?v=0.1.31";
import {compatibleWidgetDevices,linkedWidgetDevice,resolveDeviceWidget} from './device-widgets.js?v=0.1.31';

const make = (tag, className, text) => {
  const node = document.createElement(tag);
  node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
};

export class WidgetSettings extends BadgeSettings {
  constructor(container, options) {
    super(container, options);
    Object.assign(this, options);
  }

  config() {
    return structuredClone(this.getWidget(this.kind) ?? (this.kind === "calendar" ? {sources: []}
      : this.kind === "goal" ? {entity: "", target: 100} : this.kind === "reserve" ? {entity:"",capacity:100,segments:24} : {entity: ""}));
  }

  set(key, value, redraw = false) {
    const config = this.config();
    config[key] = value;
    this.onChange(this.kind, config);
    this.refreshCatalogue();
    if (redraw) this.render();
  }

  checkbox(title, key, fallback = false) {
    const label = make("label", "checkbox", title);
    const input = document.createElement("input");
    input.type = "checkbox";
    input.checked = this.config()[key] ?? fallback;
    input.onchange = () => this.set(key, input.checked);
    label.append(input); return label;
  }

  priorities() {
    const panel = make("section", "widget-priorities");
    panel.append(make("h3", "widget-settings-title", "Widgets disponibles"),
      make("p", "badge-help", "Se muestran como máximo tres widgets activos, según su prioridad y condiciones. Desactivarlos conserva su configuración."));
    const columns = make("div", "widget-columns");
    const order = widgetOrder(this.getOrder()), enabled = this.getActive();
    const allowed=kind=>!['printer','vacuum'].includes(kind) || !!linkedWidgetDevice(kind,this.getWidget(kind),this.getDevices?.() || []);
    const active = order.filter((kind) => enabled.includes(kind) && allowed(kind));
    const inactive = order.filter((kind) => !active.includes(kind));
    const move = (kind, target) => {
      const next = [...active], from = next.indexOf(kind);
      if (from < 0 || target < 0 || target >= next.length) return;
      next.splice(from,1); next.splice(target,0,kind);
      this.onOrderChange([...next, ...inactive]);
    };
    for (const [isActive, kinds] of [[true,active],[false,inactive]]) {
      const column = make("section", "widget-column" + (isActive ? "" : " widget-inactive"));
      column.dataset.widgetGroup = isActive ? "active" : "inactive";
      column.append(make("h4", "", isActive ? "Activos" : "Inactivos"));
      const list = make("ol", "widget-priority-list");
      column.ondragover = (event) => event.preventDefault();
      column.ondrop = (event) => {
        event.preventDefault();
        const kind = event.dataTransfer.getData("text/plain");
        if (!Object.hasOwn(TITLES,kind)) return;
        if (isActive && !allowed(kind)) {this.onError('Selecciona un dispositivo vinculado antes de activar este widget.');return;}
        if (isActive && !active.includes(kind)) this.onActiveChange([...active,kind]);
        else if (!isActive && active.includes(kind)) this.onActiveChange(active.filter((value)=>value!==kind));
      };
      kinds.forEach((kind,index) => {
        const row = make("li", "widget-priority-row"); row.dataset.kind = kind;
        row.draggable = isActive;
        row.ondragstart = (event) => event.dataTransfer.setData("text/plain",kind);
        if (isActive) {
          row.ondragover = (event) => event.preventDefault();
          row.ondrop = (event) => { event.preventDefault(); event.stopPropagation(); move(event.dataTransfer.getData("text/plain"),index); };
        }
        const copy = make("div", "widget-catalogue-copy");
        copy.append(make("strong", "", TITLES[kind]));
        if (!this.getWidget(kind)) copy.append(make("small", "", "Sin configurar"));
        else if(!allowed(kind))copy.append(make('small','','Selecciona un dispositivo vinculado'));
        const controls = make("div", "widget-catalogue-actions");
        const edit = make("button", "text-button", "Editar"); edit.type="button";edit.dataset.action="edit-widget";
        edit.setAttribute("aria-label","Editar " + TITLES[kind]); edit.onclick=()=>this.onSelect(kind);
        controls.append(edit);
        if (isActive) for (const [direction,caption,delta] of [["up","↑",-1],["down","↓",1]]) {
          const button=make("button","secondary-button",caption);button.type="button";button.dataset.move=direction;
          button.setAttribute("aria-label",(delta<0?"Subir prioridad de ":"Bajar prioridad de ")+TITLES[kind]);
          button.disabled=index+delta<0||index+delta>=kinds.length;button.onclick=()=>move(kind,index+delta);controls.append(button);
        }
        const toggle=make("button","secondary-button",isActive?"Desactivar":"Activar");toggle.type="button";toggle.dataset.action="toggle-widget";
        toggle.setAttribute("aria-label",(isActive?"Desactivar ":"Activar ")+TITLES[kind]);
        toggle.disabled=!isActive && !allowed(kind);
        toggle.onclick=()=>this.onActiveChange(isActive?active.filter((value)=>value!==kind):[...active,kind]);
        controls.append(toggle);row.append(copy,controls);list.append(row);
      });
      if (!kinds.length) column.append(make("p","badge-help",isActive?"No hay widgets activos.":"Todos los widgets están activos."));
      column.append(list);columns.append(column);
    }
    panel.append(columns);return panel;
  }

  refreshCatalogue() {
    this.container.querySelector(".widget-priorities")?.replaceWith(this.priorities());
  }

  entities(domains) {
    return Object.fromEntries(Object.entries(this.getStates())
      .filter(([id]) => domains.includes(id.split(".")[0]))
      .sort(([a], [b]) => a.localeCompare(b)).map(([id, state]) => [id,
        state.attributes.friendly_name ? state.attributes.friendly_name + " · " + id : id]));
  }

  calendarList(key, title) {
    const config = this.config();
    const chosen = config[key] ?? [];
    const group = make("fieldset", "widget-calendar-list");
    group.append(make("legend", "", title));
    const entities = this.entities(["calendar"]);
    for (const id of chosen) if (!Object.hasOwn(entities, id)) entities[id] = id;
    const searchLabel = make("label", "", "Buscar calendario");
    const search = document.createElement("input");
    search.type = "search";
    search.placeholder = "Nombre o entity_id…";
    searchLabel.append(search); group.append(searchLabel);
    const empty = make("p", "badge-help", "No hay calendarios que coincidan.");
    empty.hidden = true;
    search.oninput = () => {
      let visible = 0;
      for (const row of group.querySelectorAll("label.checkbox")) {
        const id = row.querySelector("input").value;
        row.hidden = !entityMatches(id, entities[id], search.value);
        if (!row.hidden) visible++;
      }
      empty.hidden = visible > 0;
    };
    if (!Object.keys(entities).length) group.append(make("p", "badge-help", "No hay entidades de calendario disponibles."));
    for (const [id, name] of Object.entries(entities)) {
      const label = make("label", "checkbox", name);
      const input = document.createElement("input");
      input.type = "checkbox";
      input.value = id;
      input.checked = chosen.includes(id);
      input.onchange = () => {
        const current = this.config();
        const next = input.checked ? [...(current[key] ?? []), id] : (current[key] ?? []).filter((entity) => entity !== id);
        current[key] = next;
        // Keep colours only for sources that remain in either calendar view.
        if (current.agenda_colors) {
          const active = [...(current.sources ?? []), ...(current.agenda_sources ?? [])];
          current.agenda_colors = Object.fromEntries(Object.entries(current.agenda_colors).filter(([entity]) => active.includes(entity)));
        }
        this.onChange(this.kind, current);
        this.refreshCatalogue();
      };
      label.append(input); group.append(label);
    }
    group.append(empty);
    return group;
  }

  render() {
    const root = make("div", "widget-settings badge-settings");
    root.append(this.priorities());
    if (!this.kind) {
      root.append(make("p", "badge-help", "Pulsa Editar o un widget de la previsualización para abrir sus ajustes."));
      this.container.replaceChildren(root); return;
    }
    const heading=make("div","widget-editor-heading");heading.append(make("h3","widget-settings-title",TITLES[this.kind]));
    const close=make("button","text-button","Cerrar edición");close.type="button";close.onclick=()=>this.onSelect(null);heading.append(close);
    root.append(heading);
    const config = this.config();
    if (this.kind === "calendar") {
      root.append(make("p", "badge-help", "Combina los calendarios que quieras. El widget muestra el próximo evento entre todas las fuentes seleccionadas."),
        this.calendarList("sources", "Calendarios del widget"));
      const details = make("details", "widget-agenda-options");
      details.append(make("summary", "", "Calendarios de la página ampliada"),
        make("p", "badge-help", "Si no seleccionas ninguno aquí, la página ampliada utilizará las fuentes del widget."),
        this.calendarList("agenda_sources", "Calendarios de la agenda"));
      root.append(details);
      root.append(this.checkbox("Ocultar cuando no haya eventos en los próximos siete días", "hide_without_events"));
    } else if (["vacuum", "printer"].includes(this.kind)) {
      const fields = make("div", "badge-form-grid");
      const entries=this.getDevices?.() || [],compatible=compatibleWidgetDevices(this.kind,entries),linked=linkedWidgetDevice(this.kind,config,entries),resolved=resolveDeviceWidget(this.kind,config,entries),devices={'':'Selecciona un dispositivo'};
      for(const device of compatible)devices[device.entity]=device.name || device.entity;
      if(config.device_entity && !devices[config.device_entity])devices[config.device_entity]='Dispositivo no disponible · '+config.device_entity;
      fields.append(entityField('Dispositivo vinculado',linked?.entity || config.device_entity || '',devices,value=>{
        this.onChange(this.kind,{device_entity:value,title:config.title || '',hide_when_idle:config.hide_when_idle ?? true});this.render();
      },{allowEmpty:true,onError:this.onError}),this.field('Título',config.title ?? '',null,value=>this.set('title',value),{limit:120}));
      root.append(fields);
      const summary=make('div','badge-help');
      if(resolved){
        summary.append(make('p','','Las entidades se toman de Dispositivos. Modifícalas allí para actualizar también este widget.'));
        const captions={entity:'Estado',progress_entity:'Progreso',room_entity:'Habitación',elapsed_entity:'Tiempo de limpieza',file_entity:'Archivo',finish_entity:'Finalización estimada'};
        for(const [key,caption] of Object.entries(captions))if(key in resolved){const id=resolved[key],name=this.getStates()[id]?.attributes?.friendly_name;summary.append(make('p','',caption+': '+(id?(name && name!==id?name+' · '+id:id):this.kind==='vacuum'?'Atributo del robot':'Sin asignar en el dispositivo')));}
      }else summary.append(make('p','',compatible.length?'Vincula un dispositivo para poder activar este widget.':'Añade primero un dispositivo compatible en Dispositivos para poder activar este widget.'));
      root.append(summary,
        this.checkbox("Ocultar cuando no haya una tarea en curso", "hide_when_idle", true));
    } else if(this.kind === "reserve") {
      const fields=make("div","badge-form-grid");
      fields.append(entityField("Entidad con la cantidad restante",config.entity || "",this.entities(["sensor","number","input_number","counter"]),value=>{if(!value){this.onChange(this.kind,null);this.render();}else this.set("entity",value);},{allowEmpty:true,onError:this.onError}),
        this.field("Título",config.title ?? "",null,value=>this.set("title",value),{limit:120}),
        this.field("Capacidad total",config.capacity ?? 100,null,value=>{if(!Number.isFinite(value) || value<=0 || value>1e30)throw Error("Indica una capacidad total positiva.");this.set("capacity",value);},{number:true}),
        this.field("Icono MDI",config.icon || "mdi:cpu-64-bit",null,value=>{if(!/^mdi:[a-z0-9]+(?:-[a-z0-9]+)*$/.test(value))throw Error("Introduce un icono mdi:… válido.");this.set("icon",value);}),
        this.field("Número de slots",config.segments ?? 24,null,value=>{if(!Number.isInteger(value) || value<10 || value>32)throw Error("Indica entre 10 y 32 slots.");this.set("segments",value);},{number:true}));
      root.append(fields,
        make("p","badge-help","Selecciona la entidad que indica la cantidad disponible. Para una batería en porcentaje utiliza capacidad total 100. Verde por encima del 50 %, naranja entre el 20 y el 50 %, rojo por debajo del 20 %."));
    } else {
      const fields = make("div", "badge-form-grid");
      const entities = this.entities(this.kind === "multimedia" ? ["media_player"] : ["sensor", "number", "input_number", "counter"]);
      fields.append(entityField(this.kind === "multimedia" ? "Reproductor multimedia" : "Entidad del objetivo",
        config.entity, {"": "Sin asignar", ...entities}, (entity) => {
          if (!entity) { this.onChange(this.kind, null); this.render(); }
          else this.set("entity", entity);
        }, {allowEmpty: true, onError: this.onError}));
      if (this.kind === "goal") {
        fields.append(this.field("Título", config.title ?? "", null, (value) => this.set("title", value), {limit: 120}),
          this.field("Meta", config.target, null, (value) => {
            if (value <= 0) throw Error("La meta debe ser mayor que cero.");
            this.set("target", value);
          }, {number: true}),
          this.field("Unidad (vacío: unidad del sensor)", config.unit ?? "", null, (value) => this.set("unit", value), {limit: 28}),
          this.field("Decimales", config.decimals ?? 0, {0: "Sin decimales", 1: "1 decimal", 2: "2 decimales", 3: "3 decimales", 4: "4 decimales"},
            (value) => this.set("decimals", Number(value))));
      } else root.append(make("p", "badge-help", "Se utilizarán la canción, artista, carátula, progreso y controles del reproductor seleccionado."),
        this.checkbox("Ocultar cuando no haya una reproducción en curso", "hide_when_idle"));
      root.append(fields);
    }
    this.container.replaceChildren(root);
  }
}
