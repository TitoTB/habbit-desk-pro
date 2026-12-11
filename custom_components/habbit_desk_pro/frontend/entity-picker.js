let nextId = 0;
export const searchText = (text) => String(text).normalize("NFD").replace(/\p{M}/gu, "").toLocaleLowerCase().trim();
export const entityMatches = (id, name, query) => {
  const haystack = searchText(id + " " + name);
  return searchText(query).split(/\s+/).every((word) => haystack.includes(word));
};

export function entityField(title, value, entities, onChange, {allowEmpty = false, onError = () => {}} = {}) {
  const root = document.createElement("div");
  root.className = "entity-picker badge-field";
  const label = document.createElement("label");
  const input = document.createElement("input");
  input.id = `habbit-entity-${++nextId}`;
  input.type = "search";
  input.autocomplete = "off";
  input.spellcheck = false;
  input.placeholder = "Buscar por nombre o entity_id…";
  input.setAttribute("role", "combobox");
  input.setAttribute("aria-autocomplete", "list");
  input.setAttribute("aria-expanded", "false");
  label.htmlFor = input.id;
  label.textContent = title;
  const results = document.createElement("div");
  results.className = "entity-results";
  results.id = input.id + "-results";
  results.setAttribute("role", "listbox");
  input.setAttribute("aria-controls", results.id);
  results.hidden = true;
  const candidates = {...entities};
  delete candidates[""];
  if (value && !Object.hasOwn(candidates, value)) candidates[value] = value;
  let selected = value || "", active = -1;
  const restore = () => { input.value = selected ? candidates[selected] : ""; };
  const close = () => {
    results.hidden = true;
    input.setAttribute("aria-expanded", "false");
    input.removeAttribute("aria-activedescendant");
    active = -1;
  };
  const choose = (id) => {
    try {
      onChange(id);
      selected = id;
      restore(); close();
    } catch (error) { onError(error.message); restore(); close(); }
  };
  const highlight = (index) => {
    const options = [...results.querySelectorAll('[role="option"]')];
    if (!options.length) return;
    active = (index + options.length) % options.length;
    options.forEach((option, i) => option.classList.toggle("active", i === active));
    input.setAttribute("aria-activedescendant", options[active].id);
    options[active].scrollIntoView({block: "nearest"});
  };
  const draw = (query) => {
    results.replaceChildren(); active = -1;
    input.removeAttribute("aria-activedescendant");
    const matches = Object.entries(candidates).filter(([id, name]) => entityMatches(id, name, query));
    const shown = matches.slice(0, 30);
    if (allowEmpty && !query.trim()) shown.unshift(["", "Sin asignar"]);
    for (const [id, name] of shown) {
      const option = document.createElement("button");
      option.type = "button";
      option.tabIndex = -1;
      option.id = results.id + "-" + results.children.length;
      option.dataset.entity = id;
      option.setAttribute("role", "option");
      option.setAttribute("aria-selected", String(selected === id));
      const copy = document.createElement("strong");
      copy.textContent = name.endsWith(" · " + id) ? name.slice(0, -id.length - 3) : name;
      const identifier = document.createElement("small");
      identifier.textContent = id;
      option.append(copy, identifier);
      option.onpointerdown = (event) => event.preventDefault();
      option.onclick = () => choose(id);
      results.append(option);
    }
    if (!shown.length || matches.length > 30) {
      const hint = document.createElement("p");
      hint.className = "badge-help";
      hint.textContent = !shown.length ? "No hay entidades que coincidan." : `${matches.length} coincidencias. Escribe más para acotar la búsqueda.`;
      hint.setAttribute("role", "status");
      results.append(hint);
    }
    results.hidden = false;
    input.setAttribute("aria-expanded", "true");
  };
  input.onfocus = () => { input.select(); draw(""); };
  input.oninput = () => draw(input.value);
  input.onblur = () => { close(); restore(); };
  input.onkeydown = (event) => {
    if (event.key === "ArrowDown" || event.key === "ArrowUp") {
      event.preventDefault();
      if (results.hidden) draw("");
      highlight(active < 0 ? (event.key === "ArrowDown" ? 0 : -1) : active + (event.key === "ArrowDown" ? 1 : -1));
    } else if (event.key === "Enter" && !results.hidden) {
      event.preventDefault(); event.stopPropagation();
      const options = [...results.querySelectorAll('[role="option"]')];
      const option = active >= 0 ? options[active] : options.find((item) => item.dataset.entity === selected && input.value === candidates[selected])
        ?? options.find((item) => item.dataset.entity === input.value) ?? options[0];
      if (option) choose(option.dataset.entity);
      else if (Object.hasOwn(candidates, input.value)) choose(input.value);
    } else if (event.key === "Escape") {
      event.preventDefault(); event.stopPropagation(); close(); restore();
    }
  };
  restore();
  root.append(label, input, results);
  return root;
}
