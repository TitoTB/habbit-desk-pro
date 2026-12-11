// Read-only forecast cache: no device action or design save is performed here.
export class WeatherForecast {
  constructor(request, changed, clock = () => Date.now()) {
    this.request = request; this.changed = changed; this.clock = clock; this.cache = new Map();
  }
  read(entity, active = true) {
    this.entity = entity; this.active = active;
    if (!entity) return {status: "unconfigured", forecast: []};
    let entry = this.cache.get(entity);
    if (active && !this.disposed && (!entry || entry.status !== "loading" && this.clock() >= entry.expires)) {
      entry = {status: "loading", forecast: [], expires: Infinity}; this.cache.set(entity, entry);
      Promise.resolve().then(() => this.request(entity)).then((result) => {
        if (result?.entity_id !== entity || !Array.isArray(result.forecast)) throw Error("Respuesta de previsión incompatible.");
        Object.assign(entry, {status: "ready", forecast: result.forecast, expires: this.clock() + 300000});
      }).catch((error) => {
        Object.assign(entry, {status: "error", forecast: [], message: error.message || "No se pudo obtener la previsión diaria.", expires: this.clock() + 60000});
      }).finally(() => { if (!this.disposed && this.active && this.entity === entity) this.changed(); });
    }
    return entry || {status: "idle", forecast: []};
  }
  dispose() { this.disposed = true; this.cache.clear(); }
}

export function forecastDays(forecast, zone, now = Date.now()) {
  const formatter = new Intl.DateTimeFormat("en-CA", {timeZone: zone, year:"numeric", month:"2-digit", day:"2-digit"});
  const key = (date) => {
    const parts = Object.fromEntries(formatter.formatToParts(date).map(({type,value}) => [type,value]));
    return parts.year + "-" + parts.month + "-" + parts.day;
  };
  const today = key(new Date(now)), unique = new Map();
  for (const row of forecast || []) {
    if (typeof row?.datetime !== "string") continue;
    const calendarDate = row.datetime.slice(0,10);
    if (!/^\d{4}-\d{2}-\d{2}$/.test(calendarDate)) continue;
    const calendarCheck = new Date(calendarDate + "T12:00:00Z");
    if (!Number.isFinite(calendarCheck.getTime()) || calendarCheck.toISOString().slice(0,10) !== calendarDate) continue;
    const dateOnly = row.datetime.length === 10;
    const date = new Date(dateOnly ? row.datetime + "T12:00:00Z" : row.datetime.replace(" ", "T"));
    if (!Number.isFinite(date.getTime())) continue;
    const day = dateOnly ? row.datetime : key(date);
    if (day < today || unique.has(day)) continue;
    // Use UTC for date-only labels, preserving the date even across extreme timezones.
    unique.set(day, {...row, day, date, labelZone: dateOnly ? "UTC" : zone, today: day === today});
  }
  return [...unique.values()].sort((a,b) => a.day.localeCompare(b.day)).slice(0,7);
}

export function forecastTemperature(value, sourceUnit, selectedUnit) {
  const suffix = selectedUnit === "fahrenheit" ? " °F" : " °C";
  if (value === null || value === "" || value === undefined) return "--" + suffix;
  let number = Number(value);
  if (sourceUnit === "°F") number = (number - 32) * 5 / 9;
  else if (sourceUnit === "K") number -= 273.15;
  else if (sourceUnit !== "°C") return "--" + suffix;
  if (selectedUnit === "fahrenheit") number = number * 9 / 5 + 32;
  if (!Number.isFinite(number) || Math.abs(number) > 1000) return "--" + suffix;
  // Match C++ lround, including negative halfway values.
  return (Math.sign(number) * Math.round(Math.abs(number))) + suffix;
}
