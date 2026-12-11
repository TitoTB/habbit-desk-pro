export const WIDGET_TITLES = {vacuum: "Robot aspirador", printer: "Impresora 3D", calendar: "Calendario", multimedia: "Multimedia", goal: "Objetivo", reserve: "Nivel"};
export const DEFAULT_WIDGET_ORDER = Object.keys(WIDGET_TITLES);
export function widgetOrder(order) {
  return [...new Set([...(Array.isArray(order) ? order : []), ...DEFAULT_WIDGET_ORDER])].filter((kind) => Object.hasOwn(WIDGET_TITLES, kind));
}
export function progressActive(kind, state) {
  const value = String(state ?? "").trim().toLowerCase();
  return kind === "vacuum" ? ["cleaning", "paused", "returning"].includes(value)
    : ["printing", "paused", "pausing", "resuming", "on", "busy"].includes(value) || value.startsWith("printing ");
}

export function activeWidgets(widgets) {
  return Array.isArray(widgets?.active) ? widgets.active.filter((kind)=>Object.hasOwn(WIDGET_TITLES,kind))
    : DEFAULT_WIDGET_ORDER.filter((kind)=>widgets?.[kind] != null);
}
