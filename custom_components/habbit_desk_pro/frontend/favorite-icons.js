const ASSETS = new URL("./preview/", import.meta.url);
export function deviceActive(entity,state){const domain=entity.split('.')[0];if(['scene','button','input_button'].includes(domain))return false;return domain==='media_player'?['playing','buffering'].includes(state):!['off','closed','idle','standby','locked','docked'].includes(state);}
export const ORIGINAL_ICONS = {
  "google:light": "favorite-light.svg", "google:blinds": "favorite-cover.svg",
  "google:deployed_code": "favorite-printer.svg", "google:mode_heat": "favorite-heat.svg",
  "google:mode_fan": "favorite-fan.svg",
};
export function originalFanSelected(config, states) {
  const state = states[config.temperature];
  let temperature = Number(state?.state);
  if (!state?.state?.trim() || !Number.isFinite(temperature)) return false;
  if (["°F", "F"].includes(state.attributes.unit_of_measurement)) temperature = (temperature - 32) * 5 / 9;
  return Boolean(config.fan && temperature >= (config.fan_threshold ?? 23));
}
export function favoriteSymbol(icon, config = {}, states = {}) {
  icon ||= "mdi:power";
  const file = icon === "habbit:temperature" ? (originalFanSelected(config, states) ? "favorite-fan.svg" : "favorite-heat.svg")
    : icon === "habbit:devices" ? "homeassistant.svg" : ORIGINAL_ICONS[icon];
  if (!file) {
    const symbol = document.createElement("ha-icon");
    symbol.setAttribute("icon", icon); symbol.setAttribute("aria-hidden", "true");
    return symbol;
  }
  const symbol = document.createElement("span");
  symbol.className = "favorite-original-symbol";
  symbol.style.maskImage = `url("${new URL(file, ASSETS)}")`;
  symbol.setAttribute("aria-hidden", "true");
  return symbol;
}
