import {badgeView, previewIcon} from "./preview.js?v=0.1.31";
import {entityField} from "./entity-picker.js?v=0.1.31";

const OPERATORS = {gt: "Por encima de (>)", lt: "Por debajo de (<)",
  gte: "Igual o superior a (≥)", lte: "Igual o inferior a (≤)", eq: "Igual a (=)", ne: "Distinto de (≠)"};
const equality = (op) => op === "eq" || op === "ne";
const textValue = (value, limit) => {
  if (new TextEncoder().encode(value).length > limit) throw Error(`El texto admite como máximo ${limit} bytes.`);
  return value;
};
const numberValue = (value) => {
  if (!value.trim() || !Number.isFinite(Number(value)) || Math.abs(Number(value)) > 3.402823466e38) {
    throw Error("Introduce un número válido.");
  }
  return Number(value);
};
function element(tag, className, text) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
}
function button(text, action, className = "secondary-button") {
  const node = element("button", className, text);
  node.type = "button";
  node.onclick = action;
  return node;
}

export class BadgeSettings {
  constructor(container, {getBadges, getStates, onChange, onError}) {
    Object.assign(this, {container, getBadges, getStates, onChange, onError});
    this.open = new Set();
  }

  commit(change, redraw = false) {
    const badges = structuredClone(this.getBadges());
    change(badges);
    this.onChange(badges);
    if (redraw) this.render();
    else this.refreshSummaries();
  }

  field(title, value, choices, onChange, {number = false, limit} = {}) {
    const label = element("label", "badge-field", title);
    const control = document.createElement(choices ? "select" : "input");
    if (choices) {
      for (const [id, name] of Object.entries(choices)) control.add(new Option(name, id));
      if (!Object.hasOwn(choices, value)) control.add(new Option(value, value));
    } else {
      control.type = number ? "number" : "text";
      if (number) control.step = "any";
      if (limit) control.maxLength = limit;
    }
    control.value = String(value);
    control.onchange = () => {
      try {
        const next = number ? numberValue(control.value) : limit ? textValue(control.value, limit) : control.value;
        onChange(next);
        // Keep the last committed value for a subsequent invalid edit.
        value = next;
      } catch (error) {
        control.value = String(value);
        this.onError(error.message);
      }
    };
    label.append(control);
    return label;
  }

  numericState(index) {
    const state = this.getStates()[this.getBadges()[index].entity]?.state;
    return state?.trim() && Number.isFinite(Number(state)) ? Number(state) : 0;
  }

  conditionFields(condition, update) {
    const fields = element("div", "badge-form-grid");
    fields.append(this.field("Condición", condition.op, OPERATORS, (op) => {
      update({...condition, op, value: equality(op) ? condition.value
        : Number.isFinite(Number(condition.value)) ? Number(condition.value) : 0}, true);
    }));
    if (equality(condition.op)) {
      fields.append(this.field("Comparar como", typeof condition.value, {string: "Estado (texto)", number: "Número"}, (type) => {
        update({...condition, value: type === "string" ? String(condition.value)
          : Number.isFinite(Number(condition.value)) ? Number(condition.value) : 0}, true);
      }));
    }
    fields.append(this.field(typeof condition.value === "number" ? "Umbral" : "Estado de la entidad",
      condition.value, null, (value) => { condition.value = value; update({...condition}); },
      {number: typeof condition.value === "number", limit: typeof condition.value === "string" ? 120 : undefined}));
    return fields;
  }

  render() {
    const badges = this.getBadges();
    const states = this.getStates();
    const root = element("div", "badge-settings");
    const toolbar = element("div", "badge-toolbar");
    toolbar.append(element("p", "badge-help", `${badges.length} de 8 badges · Con más de dos, se muestran en carrusel.`));
    const add = button("Añadir badge", () => {
      const entity = Object.keys(this.getStates()).filter((id) => id.startsWith("sensor.")).sort()[0];
      if (!entity || this.getBadges().length >= 8) return;
      this.open = new Set([this.getBadges().length]);
      const deviceClass = this.getStates()[entity]?.attributes.device_class;
      const icon = {temperature: "mdi:thermometer", humidity: "mdi:water-percent", carbon_dioxide: "mdi:molecule-co2"}[deviceClass] ?? "mdi:gauge";
      this.commit((items) => items.push({entity, icon, decimals: 0}), true);
      this.container.querySelector("details[open] select")?.focus({preventScroll: true});
    });
    add.dataset.action = "add-badge";
    add.disabled = badges.length >= 8 || !Object.keys(states).some((id) => id.startsWith("sensor."));
    toolbar.append(add);
    root.append(toolbar);
    if (!badges.length) root.append(element("p", "badge-empty", "Aún no hay badges. Añade un sensor para mostrarlo debajo de la mascota."));
    if (!Object.keys(states).some((id) => id.startsWith("sensor."))) {
      root.append(element("p", "badge-help", "No hay entidades sensor disponibles en Home Assistant."));
    }
    badges.forEach((badge, index) => root.append(this.card(badge, index)));
    this.container.replaceChildren(root);
    this.refreshSummaries();
  }

  refreshSummaries() {
    this.container.querySelectorAll(".badge-card").forEach((card, index) => {
      const badge = this.getBadges()[index];
      if (!badge) return;
      const state = this.getStates()[badge.entity];
      const view = badgeView(badge, state, true);
      card.querySelector(".badge-name").textContent = state?.attributes.friendly_name || badge.entity;
      card.querySelector(".badge-entity-id").textContent = badge.entity;
      const sample = card.querySelector(".badge-sample");
      sample.replaceChildren(previewIcon(badge.icon), document.createTextNode(view.text));
      sample.classList.toggle("critical", view.critical);
    });
  }

  card(badge, index) {
    // Field handlers keep their own editable copy; the loaded layout stays immutable.
    badge = structuredClone(badge);
    const card = element("details", "badge-card");
    card.open = this.open.has(index);
    card.ontoggle = () => {
      // Ignore toggle events queued by a render that already replaced this card.
      if (!card.isConnected) return;
      if (card.open) this.open.add(index);
      else this.open.delete(index);
    };
    const summary = element("summary", "badge-summary");
    const copy = element("span", "badge-summary-copy");
    copy.append(element("strong", "badge-name"), element("span", "badge-entity-id"));
    summary.append(element("span", "badge-sample"), copy, element("span", "badge-edit-label", "Editar"));
    card.append(summary);
    const body = element("div", "badge-card-body");
    const main = element("div", "badge-form-grid");
    const entities = Object.fromEntries(Object.entries(this.getStates()).filter(([id]) => id.startsWith("sensor."))
      .sort(([a], [b]) => a.localeCompare(b)).map(([id, state]) => [id, state.attributes.friendly_name ? state.attributes.friendly_name + " · " + id : id]));
    const set = (key, value, redraw = false) => this.commit((items) => {
      if (value === undefined) delete items[index][key];
      else items[index][key] = value;
    }, redraw);
    main.append(entityField("Entidad", badge.entity, entities, (value) => set("entity", value), {onError: this.onError}),
      this.field("Icono MDI (ej. mdi:thermometer)", badge.icon, null, (value) => {
        if (!/^mdi:[a-z0-9]+(?:-[a-z0-9]+)*$/.test(value)) throw Error("Introduce un icono MDI, por ejemplo mdi:thermometer.");
        set("icon", value);
      }),
      this.field("Valor mostrado", badge.display ? "dynamic" : "direct", {direct: "Valor de la entidad", dynamic: "Texto según el estado"}, (mode) => {
        set("display", mode === "direct" ? undefined : {default: "OK", rules: [{op: "eq",
          value: "poor", text: "KO"}]}, true);
      }));
    if (!badge.display) main.append(this.field("Decimales", badge.decimals ?? 0,
      {0: "Sin decimales", 1: "1 decimal", 2: "2 decimales", 3: "3 decimales", 4: "4 decimales"}, (value) => set("decimals", Number(value))));
    body.append(main, element("p", "badge-help", "Introduce el identificador MDI completo. Los iconos libres requieren el firmware actualizado. Los números usan la unidad del sensor."));
    const critical = element("section", "badge-conditions");
    critical.append(element("h3", "", "Valores críticos"));
    critical.append(this.field("Resaltar este badge", badge.critical ? "yes" : "no", {no: "Nunca", yes: "Cuando se cumpla alguna condición"}, (value) => {
      set("critical", value === "no" ? undefined : {op: "gt", value: this.numericState(index)}, true);
    }));
    if (badge.critical) {
      const rules = badge.critical.any ?? [badge.critical];
      const updateRules = (change, redraw = false) => this.commit((items) => {
        const current = items[index].critical;
        const conditions = current ? current.any ?? [current] : [];
        change(conditions);
        if (!conditions.length) delete items[index].critical;
        else items[index].critical = conditions.length === 1 ? conditions[0] : {any: conditions};
      }, redraw);
      critical.append(element("p", "badge-help", "El badge será crítico si se cumple cualquiera de estas condiciones. Se compara el estado original del sensor; el texto conserva su color."));
      rules.forEach((rule, ruleIndex) => {
        const row = element("div", "badge-rule");
        const heading = element("div", "badge-rule-heading");
        heading.append(element("strong", "", `Condición ${ruleIndex + 1}`), button("Eliminar condición", () => {
          updateRules((values) => values.splice(ruleIndex, 1), true);
        }, "text-button"));
        row.append(heading, this.conditionFields(rule, (next, redraw) => {
          updateRules((values) => { values[ruleIndex] = next; }, redraw);
        }));
        critical.append(row);
      });
      const add = button("Añadir condición crítica", () => updateRules((values) => {
        values.push({op: "gt", value: this.numericState(index)});
      }, true));
      add.dataset.action = "add-critical-rule";
      add.disabled = rules.length >= 8;
      critical.append(add);
    }
    body.append(critical);
    if (badge.display) body.append(this.displayFields(badge.display, index));
    const remove = button("Eliminar badge", () => {
      this.open = new Set([...this.open].filter((value) => value !== index).map((value) => value > index ? value - 1 : value));
      this.commit((items) => items.splice(index, 1), true);
    }, "text-button badge-remove");
    remove.dataset.action = "remove-badge";
    body.append(remove);
    card.append(body);
    return card;
  }

  displayFields(display, index) {
    const section = element("section", "badge-conditions");
    section.append(element("h3", "", "Textos según el estado"),
      element("p", "badge-help", "Se muestra el texto de la primera regla que coincida. Si no hay datos, se mantiene «--»."));
    const setDisplay = (change, redraw = false) => this.commit((items) => change(items[index].display), redraw);
    display.rules.forEach((rule, ruleIndex) => {
      const row = element("div", "badge-rule");
      const heading = element("div", "badge-rule-heading");
      heading.append(element("strong", "", `Regla ${ruleIndex + 1}`), button("Eliminar regla", () => {
        setDisplay((value) => value.rules.splice(ruleIndex, 1), true);
      }, "text-button"));
      row.append(heading, this.conditionFields(rule, (next, redraw) => {
        setDisplay((value) => { value.rules[ruleIndex] = next; }, redraw);
      }), this.field("Texto que se mostrará", rule.text, null, (value) => {
        rule.text = value;
        setDisplay((display) => { display.rules[ruleIndex].text = value; });
      }, {limit: 80}));
      section.append(row);
    });
    const addRule = button("Añadir regla", () => setDisplay((value) => {
      value.rules.push({op: "eq", value: "", text: ""});
    }, true));
    addRule.disabled = display.rules.length >= 8;
    addRule.dataset.action = "add-rule";
    section.append(addRule, this.field("Texto para el resto de estados", display.default, null, (value) => {
      setDisplay((display) => { display.default = value; });
    }, {limit: 80}));
    return section;
  }
}
