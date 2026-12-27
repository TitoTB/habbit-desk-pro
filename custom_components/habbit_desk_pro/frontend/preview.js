import {ORIGINAL_ICONS, originalFanSelected, deviceActive} from "./favorite-icons.js?v=1.1.1";
import {widgetOrder, progressActive} from "./widget-policy.js?v=1.1.1";
import {reserveView} from "./reserve-widget.js?v=1.1.1";
import {resolveDeviceWidget} from './device-widgets.js?v=1.1.1';
const ASSETS = new URL("./", import.meta.url);
const FONT_FILES = {
  "Habbit Clock Outfit": "Clock-Outfit-Medium.ttf",
  "Habbit Clock Figtree": "Clock-Figtree-Regular.ttf",
  "Habbit Clock Space Grotesk": "Clock-SpaceGrotesk-Medium.ttf",
  "Habbit Clock Rajdhani": "Clock-Rajdhani-Medium.ttf",
  "Habbit Text Outfit": "preview/Badge-Outfit-Medium.ttf",
  "Habbit Text Figtree": "preview/Badge-Figtree-Regular.ttf",
  "Habbit Text Space Grotesk": "preview/Badge-SpaceGrotesk-Medium.ttf",
  "Habbit Text Rajdhani": "preview/Badge-Rajdhani-Medium.ttf",
  "Habbit Roboto": "preview/Roboto.ttf",
  "Habbit Roboto Bold": "preview/Roboto-Bold.ttf",
  "Habbit Weather": "preview/Weather-Symbols-Rounded.ttf",
};
for (const [family, file] of Object.entries(FONT_FILES)) {
  document.fonts.add(new FontFace(family, `url("${new URL(file, ASSETS)}")`, {display: "swap"}));
}

const WEATHER = {
  sunny: [0xf157, "#ffd166"], "clear-night": [0xf159, "#b8b4ff"], partlycloudy: [0xf172, "#f2d48a"],
  cloudy: [0xf15c, "#b8c5d6"], rainy: [0xf176, "#64b5f6"], pouring: [0xf61f, "#42a5f5"],
  snowy: [0xe2cd, "#e0f7fa"], "snowy-rainy": [0xf61d, "#9ddef0"], fog: [0xe818, "#a7b3c2"],
  hail: [0xf67f, "#b3d5f6"], lightning: [0xebdb, "#ce93d8"], "lightning-rainy": [0xebdb, "#b388ff"],
  windy: [0xefd8, "#80cbc4"], "windy-variant": [0xefd8, "#80cbc4"], exceptional: [0xf083, "#ff8a80"],
};

export function weatherGlyph(state) {
  const [code, color] = WEATHER[state] ?? [0xf083, "#94a3b8"];
  return [String.fromCodePoint(code), color];
}

function valid(value) {
  return value != null && !["", "unknown", "unavailable", "None", "none", "null"].includes(value);
}

function numeric(value) {
  return valid(value) && ["string", "number"].includes(typeof value) &&
    /^[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:e[+-]?\d+)?$/i.test(value) && Number.isFinite(Number(value))
    ? Number(value) : undefined;
}

function formatted(value, decimals, spanish, grouping = false) {
  const rounded = new Intl.NumberFormat(spanish ? "es-ES" : "en-US", {
    minimumFractionDigits: decimals, maximumFractionDigits: decimals, useGrouping: grouping ? "always" : false,
  }).format(Math.abs(value) < 0.5 * 10 ** -decimals ? 0 : value);
  return rounded;
}

function matches(rule, state) {
  if (!rule) return false;
  const value = typeof rule.value === "number" ? numeric(state) : state;
  if (value === undefined) return false;
  switch (rule.op) {
    case "eq": return value === rule.value;
    case "ne": return value !== rule.value;
    case "lt": return value < rule.value;
    case "lte": return value <= rule.value;
    case "gt": return value > rule.value;
    case "gte": return value >= rule.value;
    default: return false;
  }
}

export function badgeView(badge, entity, spanish) {
  const state = entity?.state;
  const available = valid(state);
  const number = numeric(state);
  const unit = entity?.attributes.unit_of_measurement;
  let text = "--";
  let color = available ? "#f1f5f9" : "#94a3b8";
  if (badge.display) {
    if (available) {
      const rule = badge.display.rules.find((candidate) => matches(candidate, state));
      text = rule?.text ?? badge.display.default;
      if (rule?.color) color = rule.color;
    }
  } else {
    if (available) text = number === undefined ? state : formatted(number, badge.decimals ?? 0, spanish);
    if (valid(unit)) text += " " + unit;
  }
  const criticalRules = badge.critical ? badge.critical.any ?? [badge.critical] : [];
  return {icon: badge.icon, text, color, critical: available && criticalRules.some((rule) => matches(rule, state))};
}

export function previewIcon(glyph) {
  const icon = document.createElement("ha-icon");
  icon.setAttribute("icon", glyph);
  icon.setAttribute("aria-hidden", "true");
  return icon;
}

export class BadgeCarousel {
  constructor(element) {
    this.element = element;
    this.reset();
  }

  reset() {
    this.element.getAnimations({subtree: true}).forEach((animation) => animation.cancel());
    this.index = 0;
    this.nextAt = 0;
    this.animating = false;
    this.signature = null;
    this.element.classList.remove("sliding");
  }

  update(badges, interval, now) {
    if (this.animating) return;
    const signature = JSON.stringify(badges);
    const rotating = badges.length > 2;
    if (!rotating) this.nextAt = 0;
    if (rotating && !this.nextAt) this.nextAt = now + interval;
    if (rotating && now >= this.nextAt) {
      this.nextAt = now + interval;
      this.slide(badges);
    } else if (this.signature !== signature) {
      this.draw(badges);
    }
    this.signature = signature;
  }

  draw(badges, includeIncoming = false) {
    const count = Math.min(badges.length, includeIncoming ? 3 : 2);
    const pills = Array.from({length: count}, (_, slot) => {
      const badge = badges[(this.index + slot) % badges.length];
      const pill = document.createElement("span");
      pill.className = "badge-pill";
      pill.classList.toggle("critical", badge.critical);
      const text = document.createElement("span");
      text.textContent = badge.text;
      text.style.color = badge.color;
      pill.append(previewIcon(badge.icon), text);
      return pill;
    });
    this.element.classList.remove("sliding");
    this.element.replaceChildren(...pills);
    return pills;
  }

  slide(badges) {
    if (matchMedia("(prefers-reduced-motion: reduce)").matches) {
      this.index = (this.index + 1) % badges.length;
      this.draw(badges);
      return;
    }
    const pills = this.draw(badges, true);
    const width = this.element.getBoundingClientRect().width;
    if (!width) {
      this.draw(badges);
      return;
    }
    const gap = width * 12 / 480;
    // Measure the natural flex widths before positioning the pills. Absolute
    // positioning would let the browser resize them as their left edge changes.
    const widths = pills.map((pill) => pill.getBoundingClientRect().width);
    const [first, second, third] = widths;
    const start = (width - first - second - gap) / 2;
    const next = (width - second - third - gap) / 2;
    const shift = next - start - first - gap;
    const left = [start, start + first + gap, start + first + second + 2 * gap];
    const shadow = width * 12 / 480;
    const viewportClip = (edge) => `inset(${-shadow}px ${edge - shadow}px)`;
    const timing = {duration: 1300, easing: "cubic-bezier(.333333, 0, .666667, 1)", fill: "both"};
    this.animating = true;
    this.element.classList.add("sliding");
    const clipping = this.element.animate([
      {clipPath: viewportClip(start)}, {clipPath: viewportClip(next)},
    ], timing);
    const animations = pills.map((pill, slot) => {
      pill.style.width = widths[slot] + "px";
      pill.style.left = left[slot] + "px";
      return pill.animate([
        {transform: "translateX(0)", opacity: slot === 2 ? 0 : 1},
        {transform: `translateX(${shift}px)`, opacity: slot === 0 ? 0 : 1},
      ], timing);
    });
    Promise.all([clipping, ...animations].map((animation) => animation.finished)).then(() => {
      clipping.cancel();
      this.index = (this.index + 1) % badges.length;
      this.animating = false;
      this.draw(badges);
    }).catch(() => {});
  }
}

function timestamp(value, zone) {
  if (!valid(value) || typeof value !== "string") return NaN;
  const wall = value.replace(" ", "T");
  if (/T.*(?:Z|[+-]\d\d:\d\d)$/i.test(wall)) return Date.parse(wall);
  const utc = Date.parse((wall.length === 10 ? wall + "T00:00:00" : wall) + "Z");
  if (!Number.isFinite(utc)) return NaN;
  const date = new Intl.DateTimeFormat("sv-SE", {
    timeZone: zone, year: "numeric", month: "2-digit", day: "2-digit",
    hour: "2-digit", minute: "2-digit", second: "2-digit",
  });
  const asWallTime = (time) => Date.parse(date.format(time).replace(" ", "T") + "Z");
  const guess = utc + (utc - asWallTime(utc));
  return guess + (utc - asWallTime(guess));
}

export function calendarView(sources, states, now, zone, spanish, hour12) {
  let available = false;
  const events = [];
  for (const source of sources) {
    const entity = states[source];
    if (!valid(entity?.state)) continue;
    const attrs = entity.attributes;
    if (!Object.hasOwn(attrs, "start_time") || !Object.hasOwn(attrs, "end_time")) continue;
    available = true;
    const start = timestamp(attrs.start_time, zone);
    const end = timestamp(attrs.end_time, zone);
    if (start < end && end > now) events.push({start, end, attrs});
  }
  const event = events.sort((a, b) => a.start - b.start)[0];
  const view = {kind: "calendar", icon: "mdi:calendar", title: spanish ? "Calendario" : "Calendar", muted: true};
  if (!event) {
    view.detail = available ? (spanish ? "Sin próximos eventos" : "No upcoming events")
      : (spanish ? "Esperando eventos" : "Waiting for events");
    return view;
  }
  view.nextStart = event.start;
  const locale = spanish ? "es-ES" : "en-US";
  const date = new Intl.DateTimeFormat(locale, {timeZone: zone, year: "2-digit", month: "2-digit", day: "2-digit"});
  const day = new Intl.DateTimeFormat(locale, {timeZone: zone, weekday: "short"});
  const time = new Intl.DateTimeFormat("en-GB", {timeZone: zone, hour: "2-digit", minute: "2-digit", hourCycle: hour12 ? "h12" : "h23"});
  const firstDay = date.format(event.start);
  const lastDay = date.format(event.end);
  const running = event.start <= now;
  const allDay = [true, "True", "true", "1"].includes(event.attrs.all_day) || event.attrs.start_time.length === 10;
  const weekday = day.format(event.start).replace(".", "");
  const prefix = weekday[0].toUpperCase() + weekday.slice(1) + " " + firstDay + " · ";
  view.title = valid(event.attrs.message) ? String(event.attrs.message).replace(/[\r\n]/g, " ")
    : spanish ? "Sin título" : "Untitled event";
  view.detail = prefix + (allDay ? (spanish ? "Todo el día" : "All day")
    : time.format(event.start).toUpperCase() + " - " +
      (firstDay === lastDay ? "" : lastDay + " ") + time.format(event.end).toUpperCase());
  view.muted = !running && firstDay !== date.format(now);
  if (running) view.progress = (now - event.start) / (event.end - event.start);
  return view;
}

function mediaView(entity, now, zone, spanish) {
  const state = entity?.state;
  const attrs = entity?.attributes ?? {};
  const playing = state === "playing" || state === "buffering";
  const active = playing || state === "paused";
  const title = active && valid(attrs.media_title) ? String(attrs.media_title) : "";
  const status = state === "paused" ? (spanish ? "En pausa" : "Paused")
    : playing ? (spanish ? "En reproducción" : "Playing")
    : valid(state) ? (spanish ? "Sin reproducción" : "Nothing playing")
    : (spanish ? "Reproductor no disponible" : "Player unavailable");
  const duration = numeric(attrs.media_duration);
  let position = numeric(attrs.media_position);
  const updated = timestamp(attrs.media_position_updated_at, zone);
  if (position !== undefined && state === "playing" && Number.isFinite(updated)) position += Math.max(0, (now - updated) / 1000);
  const features = Number(attrs.supported_features) || 0;
  return {
    kind: "media", icon: "mdi:music", title: title ? title.replace(/^([^\p{L}]*)(\p{L})/u, (_, prefix, letter) => prefix + letter.toUpperCase())
      : spanish ? "Multimedia" : "Media",
    detail: active && valid(attrs.media_artist) ? String(attrs.media_artist) : status,
    art: active && typeof attrs.entity_picture === "string" ? attrs.entity_picture : "",
    progress: active && duration > 0 && duration < 31536000 && position !== undefined ? Math.max(0, Math.min(1, position / duration)) : 0,
    controls: [
      ["mdi:skip-previous", Boolean(features & 16)],
      [playing ? "mdi:pause" : "mdi:play", Boolean(features & (playing ? 1 : 16384))],
      ["mdi:skip-next", Boolean(features & 32)],
    ],
  };
}

function goalView(config, entity, spanish) {
  const value = numeric(entity?.state);
  const target = config.target ?? 100;
  const progress = value === undefined ? 0 : Math.max(0, Math.min(1, value / target));
  const format = (amount) => formatted(amount, config.decimals ?? 0, spanish, true);
  const unit = config.unit || entity?.attributes.unit_of_measurement;
  return {
    kind: "goal", icon: config.icon ?? "mdi:chart-line", title: config.title || (spanish ? "Objetivo" : "Goal"),
    detail: (value === undefined ? "--" : format(value)) + " / " + format(target) + (valid(unit) ? " " + unit : ""),
    progress, progressColor: config.color, percent: value === undefined ? "--" : Math.floor(progress * 100) + "%",
    unavailable: value === undefined,
  };
}

export function widgetViews(widgets, states, now, zone, spanish, hour12, devices) {
  const views = {};
  if (widgets?.calendar?.sources?.length) {
    const view = calendarView(widgets.calendar.sources, states, now, zone, spanish, hour12);
    if (!widgets.calendar.hide_without_events || Number.isFinite(view.nextStart) && view.nextStart < now + 7 * 86400000) views.calendar = view;
  }
  if (widgets?.multimedia?.entity && (!widgets.multimedia.hide_when_idle || ["playing", "buffering"].includes(states[widgets.multimedia.entity]?.state))) {
    views.multimedia = mediaView(states[widgets.multimedia.entity], now, zone, spanish);
  }
  if (widgets?.goal?.entity) views.goal = goalView(widgets.goal, states[widgets.goal.entity], spanish);
  if (widgets?.reserve?.entity) views.reserve = reserveView(widgets.reserve,states[widgets.reserve.entity],spanish);
  for (const kind of ["vacuum", "printer"]) {
    const config = devices ? resolveDeviceWidget(kind,widgets?.[kind],devices) : widgets?.[kind];
    if (!config) continue;
    const state = states[config.entity]?.state;
    const active = progressActive(kind, state) && states[config.power_entity]?.state!=='off';
    if ((config.hide_when_idle ?? true) && !active) continue;
    const value = numeric(config.progress_entity?states[config.progress_entity]?.state:kind==='vacuum'?states[config.entity]?.attributes?.cleaning_progress:undefined);
    const progress = value === undefined ? 0 : Math.max(0, Math.min(1, value / 100));
    const status = state === "paused" || state === "Paused" ? (spanish ? "En pausa" : "Paused")
      : active ? (spanish ? (kind === "vacuum" ? "Limpiando" : "Imprimiendo") : (kind === "vacuum" ? "Cleaning" : "Printing"))
      : valid(state) ? (spanish ? "En reposo" : "Idle") : (spanish ? "Sin datos" : "No data");
    const parts = [status];
    if (kind === "vacuum") {
      const room = config.room_entity?states[config.room_entity]?.state:states[config.entity]?.attributes?.current_room;
      if (valid(room)) parts.push(room);
      const elapsed = config.elapsed_entity?states[config.elapsed_entity]:{state:states[config.entity]?.attributes?.cleaning_time,attributes:{unit_of_measurement:'min'}};
      let minutes = numeric(elapsed?.state);
      if (minutes !== undefined) {
        if (["s", "sec", "seconds"].includes(elapsed.attributes.unit_of_measurement)) minutes /= 60;
        if (["h", "hours"].includes(elapsed.attributes.unit_of_measurement)) minutes *= 60;
        if (minutes >= 0) parts.push(Math.floor(minutes) + " min");
      }
    } else {
      const file = states[config.file_entity]?.state;
      if (valid(file)) parts.push(file);
      const remaining=states[config.finish_entity],raw=remaining?.state;
      const end = typeof raw==='string' && /^\d{4}-\d{2}-\d{2}[T ]/.test(raw)?timestamp(raw, zone):NaN;
      const quantity=numeric(raw),factor=({s:1/60,sec:1/60,seconds:1/60,min:1,minutes:1,h:60,hours:60})[remaining?.attributes?.unit_of_measurement];
      const minutes=end>now?Math.ceil((end-now)/60000):quantity!==undefined && quantity>=0 && factor?Math.ceil(quantity*factor):undefined;
      if (active && minutes!==undefined) parts.push((spanish ? "Termina en " : "Ends in ") + minutes + " min");
    }
    views[kind] = {kind, icon: kind === "vacuum" ? "mdi:robot-vacuum" : "mdi:printer-3d-nozzle",
      title: config.title || (spanish ? (kind === "vacuum" ? "Robot aspirador" : "Impresora 3D") : (kind === "vacuum" ? "Robot vacuum" : "3D printer")),
      detail: parts.join(" · "), progress, percent: value === undefined ? "--" : Math.round(progress * 100) + "%", muted: !active};
  }
  return widgetOrder(widgets?.order).filter((kind) => views[kind] && (!Array.isArray(widgets.active) || widgets.active.includes(kind))).slice(0, 3).map((kind) => views[kind]);
}

export function favoriteViews(config, states) {
  if (!config || config.enabled === false) return [];
  if (Array.isArray(config.items)) return [...config.items.map((item) => {
    const fan = originalFanSelected(config, states);
    const entity = item.action === "habbit.temperature" ? (fan ? config.fan : config.climate) : item.entity;
    const available = (item.entities?.length ? item.entities : item.action === "habbit.covers" ? [config.cover1, config.cover2] : [entity])
      .map((id) => states[id]?.state).filter(valid);
    const members=item.entities?.length?item.entities:item.action==='habbit.covers'?[config.cover1,config.cover2]:[entity];
    const active = members.some((id) => {
      const state = states[id]?.state;
      if (!valid(state)) return false;
      if (id.startsWith("vacuum.")) return state === "cleaning" || state === "returning";
      return deviceActive(id, state);
    });
    const opacity = !available.length ? 64 / 255 : active ? 1 : 115 / 255;
    const file = item.icon === "habbit:temperature" ? (fan ? "favorite-fan.svg" : "favorite-heat.svg") : ORIGINAL_ICONS[item.icon];
    return [file ?? null, opacity, file ? null : item.icon || "mdi:power", true];
  }), ["homeassistant.svg", 115 / 255, null, true]];
  const opacity = (...entities) => {
    const available = entities.map((id) => states[id]?.state).filter(valid);
    if (!available.length) return 64 / 255;
    return available.some((state) => !["off", "closed", "idle", "standby"].includes(state)) ? 1 : 115 / 255;
  };
  const temperature = states[config.temperature];
  let celsius = numeric(temperature?.state);
  if (celsius !== undefined && ["°F", "F"].includes(temperature.attributes.unit_of_measurement)) celsius = (celsius - 32) * 5 / 9;
  const fan = config.fan && celsius >= (config.fan_threshold ?? 23);
  return [
    ["favorite-light.svg", opacity(config.light)], ["favorite-cover.svg", opacity(config.cover1, config.cover2)],
    ["favorite-printer.svg", opacity(config.printer)], [fan ? "favorite-fan.svg" : "favorite-heat.svg", opacity(fan ? config.fan : config.climate)],
    ["homeassistant.svg", 115 / 255],
  ];
}
