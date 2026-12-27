import {BadgeCarousel, badgeView, favoriteViews, previewIcon, weatherGlyph, widgetViews} from "./preview.js?v=1.1.1";
import {BadgeSettings} from "./badges.js?v=1.1.1";
import {FavoriteSettings, legacyFavorites, menuDevices, homeFavoritesFromMenu, normalizedDevice} from "./favorites.js?v=1.1.1";
import {WidgetSettings} from "./widgets.js?v=1.1.1";
import {linkedWidgetDevice} from './device-widgets.js?v=1.1.1';
import {withVacuumBindings,vacuumBindingsPending} from './vacuum-bindings.js?v=1.1.1';
import {entityField} from "./entity-picker.js?v=1.1.1";
import {WIDGET_TITLES, DEFAULT_WIDGET_ORDER, activeWidgets} from "./widget-policy.js?v=1.1.1";

import {AgendaPreview} from "./agenda-preview.js?v=1.1.1";
import {BadgeHistory, historySource} from "./history-preview.js?v=1.1.1";
import {WeatherForecast} from "./weather-preview.js?v=1.1.1";
import {renderDetailPreview} from "./detail-preview.js?v=1.1.1";
import {supportsDeviceDetail} from "./device-detail-preview.js?v=1.1.1";
import {ScreenSettings, liveScreenLevels, liveScreenAssistant, liveSpeechEnd} from "./settings.js?v=1.1.1";
import {INSTALLER_URL, modelOptions, panelLabel} from "./usb/profiles.js?v=1.1.1";
import {FirmwareDialog} from "./firmware-dialog.js?v=1.1.1";
import {ThemePreview, styleTheme, themeLabel} from "./theme-preview.js?v=1.1.1";

const DOMAIN = "habbit_desk_pro";
const ASSETS = new URL("./", import.meta.url);
const UI_VERSION = "1.1.1";
const FONTS = {outfit: "Outfit", figtree: "Figtree", space_grotesk: "Space Grotesk", rajdhani: "Rajdhani"};
const MASCOTS = {habbit_avocado: "Aguacatec", homie: "Homie"};
const MASCOT_POSES = {
  habbit_avocado: ["desk-active.png", "desk-idle.png"],
  homie: ["preview/homie-active.png", "preview/homie-idle.png"],
};
const FIELDS = {
  header: [
    ["weather_entity", "Entidad del clima", "", "weather"],
    ["language", "Idioma de la Tab5", "es", {es: "Español", en: "English"}],
    ["date_format", "Formato de la fecha", "long", {long: "Día de la semana, D de Mes", short: "DD/MM/AAAA", iso: "AAAA-MM-DD"}],
    ["temperature_unit", "Temperatura exterior", "celsius", {celsius: "Celsius (°C)", fahrenheit: "Fahrenheit (°F)"}],
    ["show_battery_percentage", "Mostrar indicador de alimentación", true, "checkbox"],
  ],
  clock_area: [
    ["time_format", "Formato de hora", "24h", {"24h": "24 horas", "12h": "12 horas"}],
    ["font", "Tipografía", "outfit", FONTS],
    ["mascot", "Mascota", "habbit_avocado", MASCOTS],
  ],
};
const ZONES = {
  header: ["Cabecera", "Clima, formato de fecha y batería."],
  clock_area: ["Reloj y mascota", "Formato de hora, tipografía y mascota."],
  badges: ["Badges de sensores", "Entidades, iconos, valores críticos y textos según el estado."],
  widgets: ["Widgets", "Contenido y prioridad en pantalla."],
  favorites: ["Accesos rápidos", "Dispositivo, icono y acción."],
  settings: ["Ajustes", "Brillo, volumen, salvapantallas y apagado por inactividad."],
  themes: ["Temas", "Importa un tema y pruébalo sobre tu diseño."],
};
const TAB_SECTIONS = {home: "clock_area", widgets: "widgets", devices: "favorites", settings: "settings", themes: "themes"};

function dateText(now, language, format, timeZone) {
  const locale = language === "es" ? "es-ES" : "en-GB";
  const date = new Intl.DateTimeFormat("en-GB", {timeZone, year: "numeric", month: "2-digit", day: "2-digit"});
  const parts = Object.fromEntries(date.formatToParts(now).map(({type, value}) => [type, value]));
  if (format === "iso") return [parts.year, parts.month, parts.day].join("-");
  if (format === "short") return [parts.day, parts.month, parts.year].join("/");
  const title = (field) => {
    const value = new Intl.DateTimeFormat(locale, {timeZone, [field]: "long"}).format(now);
    return value[0].toUpperCase() + value.slice(1);
  };
  return title("weekday") + ", " + Number(parts.day) + (language === "es" ? " de " : " ") + title("month");
}

function temperatureText(weather, unit, systemUnit) {
  let value = weather?.attributes.temperature;
  const source = weather?.attributes.temperature_unit ?? systemUnit;
  const symbol = unit === "fahrenheit" ? "°F" : "°C";
  if (!Number.isFinite(value) || !["°F", "°C", "K"].includes(source)) return "— " + symbol;
  if (source === "°F") value = (value - 32) * 5 / 9;
  if (source === "K") value -= 273.15;
  if (unit === "fahrenheit") value = value * 9 / 5 + 32;
  return Math.round(value) + " " + symbol;
}

class HabbitDeskProEditor extends HTMLElement {
  constructor() {
    super();
    this.root = this.attachShadow({mode: "open"});
    this.section = "clock_area";
    this.zoneInfoOpen = false;
    this.changes = {};
    this.detailPage = "devices";
    this.historyPeriod = "today";
    this.devicePreviewPage = 0;
  }

  set hass(hass) {
    const first = !this._hass;
    this._hass = hass;
    if (typeof hass.themes?.darkMode === "boolean") this.dataset.theme = hass.themes.darkMode ? "dark" : "light";
    if (!this.isConnected || !this.$("device")) return;
    if (first) this.start();
    this.syncActiveTheme();
    this.refreshPreview();
  }

  connectedCallback() {
    this.root.innerHTML = `
      <link rel="stylesheet" href="${new URL("editor.css?v=" + UI_VERSION, ASSETS)}">
      <link rel="stylesheet" href="${new URL("firmware-dialog.css?v=1.1.1", ASSETS)}">
      <link rel="stylesheet" href="${new URL("usb/setup-theme.css", ASSETS)}">
      <header>
        <div class="brand">
          <ha-menu-button></ha-menu-button>
          <img src="/habbit_desk_pro_brand_icon.png" alt="" width="34" height="34">
          <strong>Habbit Desk PRO</strong>
        </div>
        <nav id="studio-tabs" class="studio-tabs" role="tablist" aria-label="Apartados" hidden>
          <button type="button" role="tab" data-tab="home">Home</button>
          <button type="button" role="tab" data-tab="widgets">Widgets</button>
          <button type="button" role="tab" data-tab="devices">Dispositivos</button>
          <button type="button" role="tab" data-tab="themes">Temas</button>
          <button type="button" role="tab" data-tab="settings">Ajustes</button>
        </nav>
        <div class="target" id="device-controls" hidden>
          <button id="install-another" class="icon-button" type="button" aria-label="Instalar una Tab5 por USB" title="Instalar una Tab5 por USB"><ha-icon icon="mdi:usb" aria-hidden="true"></ha-icon></button>
          <select id="device" aria-label="Pantalla de destino"><option value="">Buscando pantallas…</option></select>
          <button id="refresh" class="icon-button" type="button" aria-label="Buscar pantallas" title="Buscar pantallas"><ha-icon icon="mdi:refresh" aria-hidden="true"></ha-icon></button>
        </div>
      </header>
      <main>
        <section id="welcome" class="setup-card welcome">
          <span class="setup-icon" aria-hidden="true"><ha-icon icon="mdi:tablet-dashboard"></ha-icon></span>
          <h1 id="welcome-title">Añade tu Tab5</h1>
          <p id="welcome-copy">Configura tu Tab5 para empezar.</p>
          <div class="setup-actions" id="welcome-actions">
            <button type="button" class="setup-primary" id="install-first">Instalar firmware <span aria-hidden="true">→</span></button>
            <button type="button" class="setup-text" id="link-first">Añadir mi Tab5</button>
          </div>
        </section>
        <section id="usb-setup" class="setup-card setup-inline" aria-labelledby="usb-title" hidden>
          <form id="usb-profile">
            <div class="setup-model-heading">
              <div>
                <button type="button" class="setup-text setup-back" id="close-usb">‹ Volver</button>
                <h2 id="usb-title" tabindex="-1">Instalar por USB</h2>
                <p>Busca el modelo en la parte trasera.</p>
              </div>
              <img src="${new URL("usb/tab5-model-back.png", ASSETS)}" alt="Parte trasera de la Tab5 con el modelo ILI9881C señalado" width="307" height="201">
            </div>
            <label for="setup-panel-model">Modelo de pantalla</label>
            <div class="setup-model-controls">
              <select id="setup-panel-model" name="panel" required>${modelOptions()}</select>
              <button type="submit" class="setup-primary" aria-label="Abrir instalador USB en otra pestaña">Abrir instalador USB <span aria-hidden="true">↗</span></button>
            </div>
          </form>
        </section>
        <section id="usb-handoff" class="setup-card setup-inline" aria-labelledby="usb-handoff-title" hidden>
          <button type="button" class="setup-text setup-back" id="back-to-model">‹ Volver</button>
          <h2 id="usb-handoff-title" tabindex="-1">Continúa en el instalador USB</h2>
          <p>Instala el firmware y configura el Wi-Fi en la otra pestaña. Luego vuelve aquí para vincular tu Tab5.</p>
          <div class="setup-actions">
            <button type="button" class="setup-primary" id="installed-usb">Ya instalé el firmware <span aria-hidden="true">→</span></button>
            <a class="setup-text" id="reopen-usb" target="_blank" rel="noopener noreferrer">Volver a abrir el instalador ↗</a>
          </div>
        </section>
        <section id="usb-link" class="setup-card setup-inline" aria-labelledby="usb-link-title" hidden>
          <button type="button" class="setup-text setup-back" id="close-link">‹ Volver</button>
          <h2 id="usb-link-title" tabindex="-1">Añadir mi Tab5</h2>
          <ol class="setup-link-steps" role="list">
            <li class="setup-row">
              <span class="setup-icon" aria-hidden="true"><ha-icon icon="mdi:wifi"></ha-icon></span>
              <div><strong><span>1.</span> Conecta tu Tab5 al Wi-Fi</strong><p>Escanea el QR que aparece en tu Tab5 y elige tu red en el portal. También puedes <a class="setup-text setup-wifi-link" href="${INSTALLER_URL}?wifi=1" target="_blank" rel="noopener noreferrer">configurar el Wi-Fi por USB</a>.</p></div>
            </li>
            <li class="setup-row">
              <span class="setup-icon" aria-hidden="true"><img src="https://cdn.jsdelivr.net/gh/homarr-labs/dashboard-icons/svg/esphome.svg" alt="" loading="lazy" referrerpolicy="no-referrer"></span>
              <div><strong><span>2.</span> Vincúlala con ESPHome</strong><p>En <strong>Configuración → Dispositivos y servicios</strong>, busca la Tab5 descubierta y pulsa <strong>Añadir</strong>.</p></div>
            </li>
          </ol>
        </section>
        <div id="intro" class="intro" hidden>
          <div><h1 id="studio-title">Diseña tu pantalla</h1><p id="preview-source">Pulsa una zona para editarla</p></div>
          <nav id="home-sections" class="home-sections" aria-label="Ajustes del Home" hidden>
          <button type="button" data-section="header">Cabecera</button>
          <button type="button" data-section="clock_area">Reloj y mascota</button>
          <button type="button" data-section="badges">Badges</button>
          </nav>
        </div>
        <section id="workspace" aria-label="Vista previa interactiva de la Tab5" hidden>
          <div class="preview-pair">
          <figure><figcaption id="home-caption">Home</figcaption>
          <div id="preview-stage" class="preview-stage">
            <div class="screen">
              <button type="button" data-section="header" class="hotspot top-strip" aria-label="Editar cabecera">
                <span class="weather">
                  <strong id="preview-temperature"></strong><span id="preview-weather" aria-hidden="true"></span><span id="preview-date"></span>
                </span>
                <span class="quick-status"><ha-icon icon="mdi:microphone"></ha-icon><ha-icon icon="mdi:wifi-strength-4"></ha-icon><ha-icon icon="mdi:volume-high"></ha-icon><ha-icon id="preview-power" icon="mdi:power-plug"></ha-icon><span id="preview-battery"></span><ha-icon icon="mdi:cog"></ha-icon></span>
              </button>
              <button type="button" data-section="clock_area" class="hotspot clock-area" aria-label="Editar reloj y mascota">
                <span class="clock"><span id="preview-clock"></span><small id="preview-period"></small></span>
                <img id="preview-mascot" alt="" src="${new URL("desk-active.png", ASSETS)}">
                <img id="preview-mascot-overlay" alt="" hidden>
              </button>
              <button type="button" data-section="badges" class="hotspot badges" aria-label="Ver zona de badges">
                <span id="preview-badges" class="badge-items"></span><span class="area-empty">Badges de sensores</span>
              </button>
              <div data-section="widgets" class="hotspot widgets" tabindex="0" role="group" aria-label="Editar widgets">
                <span id="preview-widgets" class="widget-items"></span><span class="area-empty">Widgets</span>
              </div>
              <button type="button" data-section="favorites" class="hotspot favorites" aria-label="Ver zona de accesos rápidos">
                <span id="preview-favorites" class="favorite-items"></span><span class="area-empty">Accesos rápidos</span>
              </button>
            </div>
            <aside id="zone-info" class="zone-info" aria-label="Opciones de la zona seleccionada">
              <div class="zone-head">
                <div><span class="kicker">Zona seleccionada</span><strong id="zone-title"></strong></div>
                <button id="close-zone" class="icon-button" type="button" aria-label="Cerrar información de la zona"><ha-icon icon="mdi:close" aria-hidden="true"></ha-icon></button>
              </div>
              <p id="zone-summary"></p>
              <button id="jump-to-options" class="text-button" type="button">Ver ajustes <ha-icon icon="mdi:arrow-down" aria-hidden="true"></ha-icon></button>
            </aside>
          </div>
          </figure>
          <figure id="detail-figure"><figcaption id="detail-caption">Dispositivos</figcaption><div id="detail-preview" class="screen detail-screen" aria-label="Vista previa de la página secundaria"></div></figure>
          </div>
        </section>
        <section class="settings" aria-label="Ajustes de la zona seleccionada">
          <div id="section-options" hidden>
            <div class="section-heading">
              <div><span class="kicker">Configuración</span><h2 id="section-title" tabindex="-1"></h2></div>
            </div>
            <div id="fields"></div>
            <p id="zone-pending" hidden>Esta zona se puede consultar en la vista previa. Sus ajustes aún están pendientes.</p>
          </div>
          <div class="settings-footer">
            <p id="status" role="status" aria-live="polite"></p>
            <div id="actions" class="actions" hidden>
              <button id="reset" class="secondary-button" type="button">Descartar</button>
              <button id="save" type="button">Aplicar a la Tab5 <ha-icon icon="mdi:arrow-right" aria-hidden="true"></ha-icon></button>
            </div>
          </div>
        </section>
        <details id="import" hidden>
          <summary>Recuperar una copia anterior</summary>
          <p>Si quieres conservar el diseño que ya tiene esta Tab5, puedes cargar una copia que coincida con su revisión.</p>
          <label>Archivo de diseño <input id="file" type="file" accept=".json,application/json"></label>
        </details>
      </main>`;
    this.badgeCarousel = new BadgeCarousel(this.$("preview-badges"));
    this.firmwareDialog = new FirmwareDialog(this.root, {
      request: (command, data) => this.request(command, data),
      target: () => this.target,
      state: (entityId) => this._hass?.states?.[entityId],
    });
    this.themePreview = new ThemePreview((command, data) => this.request(command, data),
      () => this.refreshPreview(), () => this.syncActiveTheme(true),
      (error, node, origin) => this.firmwareDialog.show(error, node, origin));
    this.agendaClient = new AgendaPreview((entities) => this.request("agenda", {entities}), () => this.refreshPreview());
    this.historyClient = new BadgeHistory((entity, period) => this.request("history", {entity_id: entity, period}), () => this.refreshPreview());
    this.forecastClient = new WeatherForecast((entity) => this.request("forecast", {entity_id: entity}), () => this.refreshPreview());
    this.$("refresh").onclick = () => this.loadDevices();
    const usbForm = this.$("usb-profile");
    const model = usbForm.elements.panel;
    const submit = usbForm.querySelector("button[type=submit]");
    const validateModel = () => { submit.disabled = !panelLabel(model.value); };
    model.onchange = validateModel;
    validateModel();
    this.$("install-first").onclick = this.$("install-another").onclick = () => this.showSetup("usb-setup", "usb-title");
    this.$("link-first").onclick = this.$("installed-usb").onclick = () => this.showSetup("usb-link", "usb-link-title");
    this.$("close-usb").onclick = this.$("close-link").onclick = () => this.showSetup();
    this.$("back-to-model").onclick = () => this.showSetup("usb-setup", "usb-title");
    usbForm.onsubmit = (event) => {
      event.preventDefault();
      const {panel} = usbForm.elements;
      if (!panelLabel(panel.value)) return;
      const url = new URL(INSTALLER_URL);
      url.search = new URLSearchParams({panel: panel.value});
      this.$("reopen-usb").href = url.href;
      window.open(url.href, "_blank", "noopener,noreferrer");
      this.showSetup("usb-handoff", "usb-handoff-title");
    };
    this.$("device").onchange = (event) => this.loadDevice(event.target.value);
    this.$("file").onchange = (event) => this.importBackup(event.target.files[0]);
    this.$("save").onclick = () => this.save();
    this.$("reset").onclick = () => {
      this.changes = {};
      this.message("");
      this.renderFields();
      this.updateControls();
    };
    for (const button of this.root.querySelectorAll("[data-section]")) {
      button.onclick = () => {
        this.selectSection(button.dataset.section);
      };
    }
    for (const button of this.root.querySelectorAll("[data-tab]")) button.onclick = () => {
      this.selectSection(TAB_SECTIONS[button.dataset.tab]);
    };
    const detailPreview = this.$("detail-preview");
    const editDevices = () => {
      if (this.detailPage === "devices" && this.section !== "favorites") this.selectSection("favorites");
    };
    detailPreview.onclick = (event) => {
      if (!event.target.closest("button")) editDevices();
    };
    detailPreview.onkeydown = (event) => {
      if (event.target === detailPreview && this.detailPage === "devices" && ["Enter", " "].includes(event.key)) {
        event.preventDefault();
        editDevices();
      }
    };
    this.$("close-zone").onclick = () => this.closeZoneInfo();
    this.$("preview-stage").onkeydown = (event) => {
      if (event.key === "Escape" && this.zoneInfoOpen) {
        event.stopPropagation();
        this.closeZoneInfo();
      }
    };
    this.$("jump-to-options").onclick = () => {
      const firstField = this.$("fields").querySelector("select, input, button");
      (firstField ?? this.$("section-title")).focus({preventScroll: true});
      this.$("section-title").scrollIntoView({
        block: "start",
        behavior: matchMedia("(prefers-reduced-motion: reduce)").matches ? "instant" : "smooth",
      });
    };
    this.narrow = this._narrow;
    if (this._hass) this.start();
    this.timer = setInterval(() => this.refreshPreview(), 1000);
    document.fonts.ready.then(() => { if (this.isConnected) { this.badgeCarousel.reset(); this.refreshPreview(); } });
    this.screenResize = new ResizeObserver(() => { this.badgeCarousel.reset(); this.refreshPreview(); });
    this.screenResize.observe(this.$("preview-stage"));
  }

  disconnectedCallback() {
    clearInterval(this.timer);
    clearTimeout(this.mascotPreview?.timer);
    this.mascotPreview = null;
    this.screenResize?.disconnect();
    this.forecastClient?.dispose();
    this.historyClient?.dispose();
    this.agendaClient?.dispose();
    this.badgeCarousel.reset();
  }

  set narrow(value) {
    this._narrow = value;
    const menu = this.root.querySelector("ha-menu-button");
    if (menu) menu.narrow = value;
  }

  $(id) {
    return this.root.getElementById(id);
  }

  request(command, data = {}) {
    return this._hass.callWS({type: DOMAIN + "/" + command, ...data});
  }

  async syncActiveTheme(force = false) {
    const active = this.activeTheme;
    if (!active || active.node !== this.target?.node || active.customizing) return;
    const status = this._hass.states[active.entity]?.state;
    if (!force && (!active.entity || status === active.observedStatus ||
                   !(status === "original" || status?.startsWith("active:") || status?.startsWith("error:")))) return;
    active.observedStatus = status;
    const request = active.request = (active.request ?? 0) + 1;
    try {
      const result = await this.request("themes/active", {node: active.node});
      if (this.activeTheme !== active || request !== active.request) return;
      this.updateActiveTheme(active, result);
    } catch {
      if (this.activeTheme === active && request === active.request) delete active.observedStatus;
    }
  }

  updateActiveTheme(active, result) {
    const changed = active.theme !== result.theme || active.customizable !== result.customizable;
    Object.assign(active, result);
    active.observedStatus = result.status;
    if (changed && this.section === "clock_area" && this.layout) this.renderFields();
    else this.refreshPreview();
  }

  themeClockField(key, title, choices, active) {
    const {theme, defaults, customizable} = active;
    const selected = this.changes.theme?.[key] ?? theme.overrides?.[key] ?? "";
    const inheritedFont = defaults?.font ?? theme.appearance.typography?.family ?? "outfit";
    const inherited = key === "font" ? choices[inheritedFont] : "Mascota de " + theme.name;
    const label = document.createElement("label");
    label.textContent = title;
    const select = document.createElement("select");
    select.dataset.themeField = key;
    select.add(new Option(selected ? "Usar el valor del tema" : inherited + " · Del tema", ""));
    for (const [value, name] of Object.entries(choices)) {
      if (key === "font" && value === inheritedFont && value !== selected) continue;
      select.add(new Option(value === selected ? name + " · Personalizado" : name, value));
    }
    select.value = selected;
    select.disabled = !customizable;
    select.onchange = () => this.stageThemeChange(active, key, select.value);
    label.append(select);
    return label;
  }

  stageThemeChange(active, key, value) {
    if (this.isBusy || active !== this.activeTheme || !active.customizable) return;
    const {status, ...pending} = this.changes.theme ?? {status: active.status};
    if (value === (active.theme.overrides?.[key] ?? "")) delete pending[key];
    else pending[key] = value;
    if (Object.keys(pending).length) this.changes.theme = {status, ...pending};
    else delete this.changes.theme;
    this.message(this.dirty() ? "Cambios pendientes de aplicar." : "");
    this.renderFields();
    this.root.querySelector(`[data-theme-field="${key}"]`)?.focus({preventScroll: true});
    this.updateControls();
  }

  draftTheme() {
    const {theme, defaults} = this.activeTheme ?? {};
    const pending = this.changes.theme;
    if (!theme || !pending) return theme;
    const cached = this.themeDraftPreview;
    if (cached?.theme === theme && cached.pending === pending) return cached.result;
    const {status, ...choices} = pending;
    const appearance = {...theme.appearance};
    let images = theme.images;
    const overrides = {...theme.overrides, ...choices};
    if (Object.hasOwn(choices, "font"))
      appearance.typography = {source: "built_in", family: choices.font || defaults?.font || "outfit"};
    if (Object.hasOwn(choices, "mascot")) {
      if (choices.mascot) {
        const [primary, secondary] = MASCOT_POSES[choices.mascot];
        appearance.mascot = {primary: "mascot_primary", secondary: "mascot_secondary"};
        images = {...images, mascot_primary: new URL(primary, ASSETS).href,
          mascot_secondary: new URL(secondary, ASSETS).href};
      } else if (defaults?.mascot) {
        appearance.mascot = defaults.mascot;
        images = {...images, ...defaults.images};
      }
    }
    for (const key of Object.keys(overrides)) if (!overrides[key]) delete overrides[key];
    const result = {...theme, appearance, images, overrides: Object.keys(overrides).length ? overrides : undefined};
    this.themeDraftPreview = {theme, pending, result};
    return result;
  }

  message(text, error = false) {
    this.$("status").textContent = text;
    this.$("status").classList.toggle("error", error);
  }

  error(error) {
    this.message(error.message || "No se pudo completar la operación.", true);
  }

  closeZoneInfo() {
    this.zoneInfoOpen = false;
    this.$("zone-info").hidden = true;
    this.root.querySelector(`[data-section="${this.section}"]`)?.focus({preventScroll: true});
  }

  dirty() {
    return Object.values(this.changes).some((options) => Object.keys(options).length > 0);
  }

  deviceBindingsPending() {
    return !!this.layout && vacuumBindingsPending({...this.layout.favorites,...this.changes.favorites},this.target?.vacuum_bindings);
  }

  confirmDiscard() {
    return !this.dirty() || window.confirm("¿Descartar los cambios sin aplicar?");
  }

  busy(value) {
    this.isBusy = value;
    this.updateControls();
  }

  updateControls() {
    for (const id of ["device", "refresh", "file"]) this.$(id).disabled = this.isBusy;
    this.$("fields").inert = this.isBusy;
    this.$("studio-tabs").inert = this.isBusy;
    this.$("home-sections").inert = this.isBusy;
    this.$("reset").disabled = this.isBusy || !this.dirty();
    this.$("save").disabled = this.isBusy || !this.target || (!this.creating && !this.dirty() && !this.deviceBindingsPending());
    this.$("import").hidden = !this.target || !!this.target.layout;
    this.$("status").dataset.hint = this.target ? "" : "Selecciona una pantalla para aplicar el diseño.";
  }

  async start() {
    this.busy(true);
    try {
      this.starter = await this.request("starter");

      await this.loadDevices();
    } catch (error) {
      this.error(error);
    } finally {
      this.busy(false);
    }
  }

  async loadDevices() {
    if (!this.starter) return this.start();
    if (!this.creating && !this.confirmDiscard()) return;
    this.busy(true);
    this.message("Buscando pantallas…");
    try {
      const devices = await this.request("devices");
      this.$("device-controls").hidden = !devices.length;
      let remembered = "";
      try { remembered = localStorage.getItem("habbit-desk-pro-target") || ""; } catch { /* Storage can be disabled. */ }
      const selected = this.$("device").value || remembered;
      const options = devices.map(({name, action, revision, diagnostics_missing}) => {
        const suffix = diagnostics_missing ? " · pendiente de ESPHome" : " · sin conexión";
        const option = new Option(revision ? name : name + suffix, action);
        option.disabled = !revision;
        return option;
      });
      const online = devices.filter((device) => device.revision);
      this.$("device").replaceChildren(new Option(online.length ? "Selecciona una Tab5" : "Sin pantalla conectada", ""), ...options);
      this.$("device").value = online.some(({action}) => action === selected) ? selected : online[0]?.action || "";
      await this.loadDevice(this.$("device").value, true);
      if (devices.some(device => device.diagnostics_missing)) {
        this.message("ESPHome ha detectado una Tab5, pero falta completar su registro. En Dispositivos y servicios → ESPHome, abre el menú de esa Tab5 y elige Reconfigurar. Confirma la dirección y el puerto actuales, y vuelve a buscar pantallas.");
      } else if (!online.length) {
        this.message(devices.length ? "Tu pantalla no está conectada. Comprueba su conexión con ESPHome." : "");
      }
    } catch (error) {
      this.error(error);
    } finally {
      this.busy(false);
    }
  }

  async loadDevice(node, confirmed = false) {
    if (!confirmed && !this.creating && !this.confirmDiscard()) {
      this.$("device").value = this.target?.node ?? "";
      return;
    }
    this.target = null;
    this.activeTheme = null;
    if (!node) {
      this.layout = null; this.changes = {}; this.showWorkspace(false);
      this.message("");
      this.updateControls();
      return;
    }
    this.busy(true);
    try {
      const result = await this.request("load", {node});
      this.target = {...result, node, name: this.$("device").selectedOptions[0].textContent};
      this.activeTheme = {node};
      this.syncActiveTheme(true);
      try { localStorage.setItem("habbit-desk-pro-target", node); } catch { /* Storage can be disabled. */ }
      if (result.layout) {
        const keepDraft = this.creating && this.dirty() && (
          confirmed || !window.confirm(
            "¿Cargar el diseño activo de «" + this.target.name + "»? Se descartarán los cambios sin aplicar del borrador."
          )
        );
        if (keepDraft) {
          this.message("Tu borrador sigue abierto. Pulsa «Cargar diseño guardado» para ver el diseño activo.");
        } else {
          this.showDraft(result.layout, false, result.revision);
          this.message(this.deviceBindingsPending()?"Sensores del robot detectados. Pulsa «Aplicar a la Tab5» para vincularlos.":"Diseño activo cargado.");
        }
      } else {
        this.layout = null; this.changes = {}; this.showWorkspace(false);
        this.$("welcome-title").textContent = "Pantalla conectada";
        this.$("welcome-copy").textContent = "No tenemos una copia de su diseño. Recupera una copia anterior que coincida con su revisión.";
        this.message("Home Assistant no tiene una copia del diseño activo de esta pantalla.");
      }
    } catch (error) {
      this.error(error);
    } finally {
      this.busy(false);
    }
  }

  showDraft(layout, creating, revision = null) {
    this.layout = layout;
    this.showWorkspace(true);
    this.creating = creating;
    this.revision = revision;
    this.changes = {};
    this.badgeCarousel.reset();
    this.message("");
    this.renderFields();
    this.updateControls();
  }

  async importBackup(file) {
    if (!file) return;
    if (!this.confirmDiscard()) {
      this.$("file").value = "";
      return;
    }
    this.busy(true);
    try {
      if (file.size > 65536) throw new Error("El archivo es demasiado grande.");
      const result = await this.request("import", {node: this.target.node, backup: await file.text()});
      this.target = {...this.target, ...result};
      this.showDraft(result.layout, false, result.revision);
      this.message("Diseño verificado y listo para editar.");
    } catch (error) {
      this.error(error);
    } finally {
      this.$("file").value = "";
      this.busy(false);
    }
  }

  async save() {
    if (!this.target || (!this.creating && !this.dirty() && !this.deviceBindingsPending()) || this.isBusy) return;
    if (this.creating && !window.confirm(
      "¿Aplicar este diseño a «" + this.target.name + "»? Sustituirá el diseño activo. " +
      "Se aplicarán los contenidos configurados en este borrador."
    )) return;
    const {theme: pendingTheme, ...layoutChanges} = this.changes;
    const active = this.activeTheme;
    const saveLayout = this.creating || this.deviceBindingsPending() ||
      Object.values(layoutChanges).some(options => Object.keys(options).length);
    let layoutSaved = false;
    this.busy(true);
    this.message("Esperando confirmación de la Tab5…");
    try {
      if (saveLayout) {
        const result = await this.request("save", {
          node: this.target.node,
          revision: this.creating ? this.target.revision : this.revision,
          changes: layoutChanges,
          replace: this.creating,
        });
        this.target = {...this.target, ...result};
        this.showDraft(result.layout, false, result.revision);
        if (pendingTheme) this.changes.theme = pendingTheme;
        layoutSaved = true;
      }
      if (pendingTheme) {
        const {status, ...changes} = pendingTheme;
        active.customizing = true;
        active.request = (active.request ?? 0) + 1;
        const result = await this.request("themes/customize", {node: active.node, status, changes});
        delete this.changes.theme;
        this.updateActiveTheme(active, result);
        this.themePreview.loadedNode = null;
      }
      this.message(layoutSaved ? "Diseño aplicado y guardado en la Tab5." :
        themeLabel(active.theme) + " guardado en la Tab5.");
    } catch (error) {
      if (this.firmwareDialog.show(error, this.target?.node, this.$("save"))) {
        this.message(layoutSaved ? "El diseño se guardó. La personalización sigue pendiente." : "");
      } else if (layoutSaved && pendingTheme) {
        this.renderFields();
        this.message("El diseño se guardó. " + (error.message || "La personalización sigue pendiente."), true);
      } else this.error(error);
    } finally {
      if (active?.customizing) active.customizing = false;
      this.busy(false);
    }
  }

  value(section, key, fallback, withDraft = true) {
    const original = this.layout[section];
    if (withDraft && Object.hasOwn(this.changes[section] ?? {}, key)) return this.changes[section][key];
    return original?.[key] ?? fallback;
  }

  showWorkspace(visible) {
    if (visible || this.target) this.showSetup();
    this.$("welcome").hidden = visible;
    this.$("welcome-actions").hidden = !!this.target;
    for (const id of ["intro", "workspace", "section-options", "actions", "studio-tabs"])
      this.$(id).hidden = !visible;
    this.$("home-sections").hidden = !visible || ["favorites", "widgets", "settings", "themes"].includes(this.section);
    if (!visible && !this.target) {
      this.$("welcome-title").textContent = "Añade tu Tab5";
      this.$("welcome-copy").textContent = "Configura tu Tab5 para empezar.";
    }
    this.badgeCarousel.reset();
  }

  showSetup(section, heading) {
    this.root.querySelector("main").toggleAttribute("data-setup-open", Boolean(section));
    for (const id of ["usb-setup", "usb-handoff", "usb-link"]) this.$(id).hidden = id !== section;
    if (heading) this.$(heading).focus({preventScroll: true});
  }

  selectSection(section) {
    this.section = section; this.zoneInfoOpen = false;
    if (section === "badges") { this.historyPeriod = "today"; this.historyWidget = null; }
    if (section === "favorites") this.devicePreviewPage = 0;
    if(section === "favorites")this.selectedDeviceEntity=null;
    if (section === "widgets") this.selectedWidget = null;
    if (!["clock_area", "widgets", "themes"].includes(section))
      this.detailPage = section === "header" ? "weather" : section === "badges" ? "history" : section === "settings" ? "settings" : "devices";
    this.renderFields();
  }

  editWidget(kind) {
    this.section="widgets";this.selectedWidget=kind;this.zoneInfoOpen=false;
    if (["goal","reserve"].includes(kind)) {
      this.detailPage="history";this.historyWidget=kind;this.historyPeriod="today";
    } else if (kind) this.detailPage=kind;
    this.renderFields();
  }

  updateHomeFavorites(items) {
    const draft = this.changes.favorites ??= {};
    if (!Object.hasOwn(draft, "devices") && JSON.stringify(items) === JSON.stringify(legacyFavorites(this.layout.favorites))) {
      delete draft.items;
    } else {
      draft.items = items;
    }
    this.message(this.dirty() ? "Cambios pendientes de aplicar." : "");
    this.updateControls();
    this.refreshPreview();
  }

  renderFields() {
    if (!this.layout) return;
    const section = this.section;
    const group = Object.keys(TAB_SECTIONS).find((tab) => TAB_SECTIONS[tab] === section) ?? "home";
    const themes = section === "themes";
    for (const tab of this.root.querySelectorAll("[data-tab]")) tab.setAttribute("aria-selected", String(tab.dataset.tab === group));
    this.$("home-sections").hidden = group !== "home";
    this.$("workspace").toggleAttribute("data-theme-section", themes);
    this.$("preview-stage").querySelector(".screen").inert = themes;
    this.$("detail-preview").inert = themes;
    this.$("actions").hidden = themes;
    this.$("studio-title").textContent = themes ? "Prueba un tema" : "Diseña tu pantalla";
    this.$("preview-source").textContent = themes ? "Previsualiza el tema antes de aplicarlo" : "Pulsa una zona para editarla";
    for (const button of this.root.querySelectorAll("[data-section]")) {
      button.setAttribute("aria-pressed", String(button.dataset.section === section));
    }
    const widgetTitles = WIDGET_TITLES;
    const [title, summary] = section === "widgets" ? [this.selectedWidget ? "Widget · " + widgetTitles[this.selectedWidget] : "Widgets", "Selecciona sus entidades y revisa los cambios en la vista previa."] : section === "favorites" ? ["Dispositivos", "Añade dispositivos al menú y marca los favoritos del Home."] : ZONES[section];
    this.$("preview-stage").dataset.area = section;
    this.$("zone-title").textContent = title;
    this.$("zone-summary").textContent = summary;
    this.$("section-title").textContent = title;
    this.$("zone-info").hidden = !this.zoneInfoOpen;
    this.$("zone-pending").hidden = Boolean(FIELDS[section]) || ["badges", "favorites", "widgets", "settings", "themes"].includes(section);
    this.badgeSettings = null;
    this.favoriteSettings = null;
    this.screenSettings = null;
    if (themes) {
      this.themePreview.show(this.$("fields"), this.target?.node ?? "");
      this.refreshPreview();
      return;
    }
    if(section === "settings"){
      this.screenSettings=new ScreenSettings(this.$("fields"),{
        getSettings:()=>({...this.layout.settings,...this.changes.settings}),getDraft:()=>this.changes.settings ?? {},getLive:()=>liveScreenLevels(this.target,this._hass.states),
        getAssistant:()=>liveScreenAssistant(this.target,this._hass.states),getAssistantDraft:()=>this.changes.assistant?.option,
        getSpeechEnd:()=>liveSpeechEnd(this.target,this._hass.states),getSpeechEndDraft:()=>this.changes.speech_end?.option,
        getVoiceStatus:()=>this._hass.states[this.target?.voice_status_entity]?.state,
        resolveWakeModel:model_id=>this.request('voice_model_info',{model_id}),
        onSpeechEndChange:option=>{if(option===liveSpeechEnd(this.target,this._hass.states).current)delete this.changes.speech_end;else this.changes.speech_end={option};this.message(this.dirty()?"Cambios pendientes de aplicar.":"");this.updateControls();},
        onAssistantChange:option=>{if(option===liveScreenAssistant(this.target,this._hass.states).current)delete this.changes.assistant;else this.changes.assistant={option};this.message(this.dirty()?"Cambios pendientes de aplicar.":"");this.updateControls();this.refreshPreview();},
        onChange:(key,value)=>{const draft=this.changes.settings ??= {},live=liveScreenLevels(this.target,this._hass.states),baseline=this.layout.settings?.[key] ?? (key.endsWith('_seconds')?0:undefined);if(value===baseline && (!(key in live) || value===live[key]))delete draft[key];else draft[key]=value;this.message(this.dirty()?"Cambios pendientes de aplicar.":"");this.updateControls();this.refreshPreview();},
        onPreview:()=>{this.detailPage="screensaver";this.refreshPreview();},onError:text=>this.message(text,true)
      });this.screenSettings.render();this.refreshPreview();return;
    }
    if (section === "widgets") {
      const settings = new WidgetSettings(this.$("fields"), {
        kind: this.selectedWidget,
        getActive: () => activeWidgets({...this.layout.widgets, ...this.changes.widgets}).filter(kind=>!['printer','vacuum'].includes(kind) || linkedWidgetDevice(kind,this.value('widgets',kind,null),this.value('favorites','devices',menuDevices(this.layout.favorites)))),
        onActiveChange: (active) => {
          if(active.some(kind=>['printer','vacuum'].includes(kind) && !linkedWidgetDevice(kind,this.value('widgets',kind,null),this.value('favorites','devices',menuDevices(this.layout.favorites))))){this.message('Vincula un dispositivo compatible antes de activar el widget.',true);return;}
          this.changes.widgets ??= {};
          const original = activeWidgets(this.layout.widgets);
          if (JSON.stringify(active) === JSON.stringify(original)) delete this.changes.widgets.active;
          else this.changes.widgets.active = active;
          if (this.selectedWidget && !active.includes(this.selectedWidget)) this.selectedWidget = null;
          this.message(this.dirty() ? "Cambios pendientes de aplicar." : "");
          this.updateControls(); this.renderFields();
        },
        getWidget: (kind) => this.value("widgets", kind, null),
        getDevices: () => this.value("favorites","devices",menuDevices(this.layout.favorites,this._hass.states,this.value("header","language","es"))),
        getOrder: () => this.value("widgets", "order", DEFAULT_WIDGET_ORDER),
        onOrderChange: (order) => {
          const draft = this.changes.widgets ??= {};
          if (JSON.stringify(order) === JSON.stringify(this.value("widgets", "order", DEFAULT_WIDGET_ORDER, false))) delete draft.order;
          else draft.order = order;
          this.message(this.dirty() ? "Cambios pendientes de aplicar." : "");
          this.updateControls(); this.renderFields();
        },
        getStates: () => this._hass.states,
        onSelect: (kind) => this.editWidget(kind),
        onChange: (kind, config) => {
          const before = {...this.layout.widgets, ...this.changes.widgets};
          const draft = this.changes.widgets ??= {};
          if (config && !Array.isArray(before.active) && !activeWidgets(before).includes(kind)) draft.active = activeWidgets(before);
          if (JSON.stringify(config) === JSON.stringify(this.value("widgets", kind, null, false))) delete draft[kind];
          else draft[kind] = config;
          this.message(this.dirty() ? "Cambios pendientes de aplicar." : "");
          this.updateControls(); this.refreshPreview();
        },
        onError: (text) => this.message(text, true),
      });
      settings.render(); this.refreshPreview(); return;
    }
    if (section === "favorites") {
      const settings = new FavoriteSettings(this.$("fields"), {
        menu: true,
        getConfig: () => ({...this.layout.favorites, ...this.changes.favorites}),
        getBadges: () => this.value("favorites", "devices", menuDevices(this.layout.favorites, this._hass.states, this.value("header", "language", "es"))),
        getStates: () => this._hass.states,
        onEdit: (item) => this.openDevicePreview(item, {editSettings:false}),
        onReorderFavorite: (entity, neighbor) => {
          const items = [...this.value("favorites", "items", legacyFavorites(this.layout.favorites))];
          const position = items.findIndex((item) => item.entity === entity);
          const next = items.findIndex((item) => item.entity === neighbor);
          if (position < 0 || next < 0) return;
          [items[position], items[next]] = [items[next], items[position]];
          this.updateHomeFavorites(items);
        },
        onChange: (items) => {
          items = items.map(normalizedDevice);
          const draft = this.changes.favorites ??= {};
          const baseline = menuDevices(this.layout.favorites, this._hass.states, this.value("header", "language", "es"));
          if (JSON.stringify(items) === JSON.stringify(baseline)) delete draft.devices;
          else draft.devices = items;
          this.updateHomeFavorites(homeFavoritesFromMenu(items, this.layout.favorites, draft.items));
        },
        onError: (text) => this.message(text, true),
      });
      this.favoriteSettings = settings;
      settings.render(); this.refreshPreview(); return;
    }
    if (section === "badges") {
      this.badgeSettings = new BadgeSettings(this.$("fields"), {
        getBadges: () => this.value("clock_area", "badge", []),
        getStates: () => this._hass.states,
        onChange: (badges) => {
          const draft = this.changes.clock_area ??= {};
          if (JSON.stringify(badges) === JSON.stringify(this.value("clock_area", "badge", [], false))) delete draft.badge;
          else draft.badge = badges;
          this.badgeCarousel.reset();
          this.message(this.dirty() ? "Cambios pendientes de aplicar." : "");
          this.updateControls();
          this.refreshPreview();
        },
        onError: (text) => this.message(text, true),
      });
      this.badgeSettings.render();
      this.refreshPreview();
      return;
    }
    const fields = (FIELDS[section] ?? []).map(([key, title, fallback, kind]) => {
      if (section === "clock_area" && ["font", "mascot"].includes(key) && this.activeTheme?.theme) {
        return this.themeClockField(key, title, kind, this.activeTheme);
      }
      const value = this.value(section, key, fallback);
      if (typeof kind === "string" && !["checkbox", "number"].includes(kind)) {
        const candidates = Object.fromEntries(Object.entries(this._hass.states)
          .filter(([id]) => id.startsWith(kind + ".")).sort(([a], [b]) => a.localeCompare(b))
          .map(([id, state]) => [id, state.attributes.friendly_name ? state.attributes.friendly_name + " · " + id : id]));
        return entityField(title, value, candidates, (next) => {
          const draft = this.changes[section] ??= {};
          if (next === this.value(section, key, fallback, false)) delete draft[key];
          else draft[key] = next;
          this.message(this.dirty() ? "Cambios pendientes de aplicar." : "");
          this.updateControls(); this.refreshPreview();
        }, {allowEmpty: true, onError: (text) => this.message(text, true)});
      }
      const label = document.createElement("label");
      label.textContent = title;
      let control;
      if (kind === "checkbox" || kind === "number") {
        control = document.createElement("input");
        control.type = kind;
        if (kind === "checkbox") {
          label.classList.add("checkbox");
          control.checked = value;
        } else {
          control.min = "2";
          control.max = "3600";
          control.value = value;
        }
      } else {
        control = document.createElement("select");
        for (const [id, name] of Object.entries(kind)) control.add(new Option(name, id));
        control.value = value;
      }
      control.onchange = () => {
        if (!control.checkValidity() || (kind === "number" && control.value === "")) {
          control.value = this.value(section, key, fallback);
          this.message("El intervalo debe estar entre 2 y 3600 segundos.", true);
          return;
        }
        const next = kind === "checkbox" ? control.checked : kind === "number" ? control.valueAsNumber : control.value;
        const draft = this.changes[section] ??= {};
        if (next === this.value(section, key, fallback, false)) delete draft[key];
        else draft[key] = next;
        this.message(this.dirty() ? "Cambios pendientes de aplicar." : "");
        this.updateControls();
        this.refreshPreview();
      };
      label.append(control);
      return label;
    });
    this.$("fields").replaceChildren(...fields);
    this.refreshPreview();
  }

  openDevicePreview(item, {editSettings=true} = {}) {
    if (!supportsDeviceDetail(item)) return;
    const preview = this.$("detail-preview");
    for (const entity of item.entities?.length ? item.entities : [item.entity]) preview._deviceDetailState?.delete(entity);
    delete preview.dataset.signature;
    this.selectedDeviceEntity = item.entity;
    this.detailPage = "device_detail";
    if(editSettings) {
      if(this.section!=="favorites") {
        this.section="favorites";
        this.zoneInfoOpen=false;
        this.renderFields();
      }
      this.favoriteSettings?.openDevice(item.entity);
    }
    this.refreshPreview();
  }

  updateMascotPreview(theme, mascot) {
    const image = this.$("preview-mascot");
    const layer = this.$("preview-mascot-overlay");
    const themed = theme?.appearance?.mascot;
    image.classList.toggle("homie-size", themed ? theme.overrides?.mascot === "homie" : mascot === "homie");
    const fade = themed?.animation === "crossfade";
    const projection = themed?.animation === "projection";
    image.classList.toggle("crossfade", fade);
    image.classList.toggle("projection", projection);
    layer.classList.toggle("projection", projection);
    if (!projection && this.projectionPreview) {
      for (const frame of this.projectionPreview.frames) frame.remove();
      layer.onanimationiteration = null;
      this.projectionPreview = null;
    }
    if (fade || projection) {
      clearTimeout(this.mascotPreview?.timer);
      this.mascotPreview = null;
      image.classList.remove("floating", "homie");
      const base = theme.images[themed.primary];
      const overlay = theme.images[themed.secondary];
      if (image.getAttribute("src") !== base) image.src = base;
      if (layer.getAttribute("src") !== overlay) layer.src = overlay;
      const {x, y, width, height} = themed.overlay;
      const top = projection ? 169 : 146;
      const geometry = [top, x, y, width, height].join(",");
      if (layer.dataset.geometry !== geometry) {
        layer.dataset.geometry = geometry;
        layer.style.left = `calc(${48 + x} * var(--px))`;
        layer.style.top = `calc(${top + y} * var(--px))`;
        layer.style.width = `calc(${width} * var(--px))`;
        layer.style.height = `calc(${height} * var(--px))`;
      }
      if (projection && this.projectionPreview?.theme !== theme) {
        for (const frame of this.projectionPreview?.frames ?? []) frame.remove();
        const bounds = themed.frame_bounds;
        const frames = [1, 2, 3].map(index => {
          const frame = new Image();
          frame.alt = "";
          frame.className = "preview-projection-frame";
          frame.src = theme.images[`mascot_frame_${index}`];
          frame.style.left = `calc(${48 + bounds.x} * var(--px))`;
          frame.style.top = `calc(${169 + bounds.y} * var(--px))`;
          frame.style.width = `calc(${bounds.width} * var(--px))`;
          frame.style.height = `calc(${bounds.height} * var(--px))`;
          layer.before(frame);
          return frame;
        });
        const shuffle = () => {
          const order = [...frames];
          for (let i = order.length - 1; i > 0; i--) {
            const j = Math.floor(Math.random() * (i + 1));
            [order[i], order[j]] = [order[j], order[i]];
          }
          order.forEach((frame, index) => frame.style.animationDelay = `${index * 225}ms`);
        };
        shuffle();
        layer.onanimationiteration = shuffle;
        this.projectionPreview = {theme, frames};
      }
      layer.hidden = false;
      return;
    }
    if (!layer.hidden) {
      layer.hidden = true;
      layer.removeAttribute("src");
    }
    const poses = MASCOT_POSES[mascot] ?? MASCOT_POSES.habbit_avocado;
    const sources = poses.map((pose, index) =>
      theme?.images[themed?.[index ? "secondary" : "primary"]] ?? new URL(pose, ASSETS).href);
    const durations = themed || poses === MASCOT_POSES.habbit_avocado ? [5000, 1000] : [10000, 10000];
    image.classList.add("floating");
    image.classList.toggle("homie", !themed && mascot === "homie");
    const previous = this.mascotPreview;
    if (previous?.sources[0] === sources[0] && previous.sources[1] === sources[1] &&
        previous.durations[0] === durations[0]) return;
    clearTimeout(previous?.timer);
    const state = this.mascotPreview = {sources, durations};
    const preload = new Image();
    preload.src = sources[1];
    const show = (pose) => {
      if (this.mascotPreview !== state || !this.isConnected) return;
      image.src = sources[pose];
      state.timer = setTimeout(() => show(1 - pose), durations[pose]);
    };
    show(0);
  }

  refreshPreview() {
    if (!this.layout || !this.$("preview-clock")) return;
    const themes = this.section === "themes";
    const theme = themes ? this.themePreview.theme : this.draftTheme();
    const appearance = theme?.appearance;
    const changes = themes ? {} : this.changes;
    styleTheme(this.$("preview-stage").querySelector(".screen"), theme ?? null);
    const caption = theme ? "Home · " + themeLabel(theme) : themes ? "Home · Original" : "Home";
    if (this.$("home-caption").textContent !== caption) this.$("home-caption").textContent = caption;
    const now = new Date();
    const timeZone = this._hass.config.time_zone;
    const states = this._hass.states;
    const header = (key, fallback) => this.value("header", key, fallback, !themes);
    const clock = (key, fallback) => this.value("clock_area", key, fallback, !themes);
    const weather = states[header("weather_entity", "")];
    this.$("preview-temperature").textContent = temperatureText(weather, header("temperature_unit", "celsius"), this._hass.config.unit_system?.temperature);
    const [weatherIcon, weatherColor] = weatherGlyph(weather?.state);
    this.$("preview-weather").textContent = weatherIcon;
    this.$("preview-weather").style.color = weatherColor;
    this.$("preview-date").textContent = dateText(now, header("language", "es"), header("date_format", "long"), timeZone);
    const batteryState = states[this.target?.battery_entity]?.state;
    const level = batteryState?.trim() ? Number(batteryState) : NaN;
    const charge = level >= 0 && level <= 100 ? Math.round(level) : null;
    const showPower = header("show_battery_percentage", true);
    const powerIcon = this.$("preview-power");
    powerIcon.hidden = !showPower;
    powerIcon.setAttribute("icon", charge === null ? "mdi:power-plug" : charge === 100 ? "mdi:battery"
      : charge < 10 ? "mdi:battery-outline" : "mdi:battery-" + Math.floor(charge / 10) * 10);
    this.$("preview-battery").textContent = showPower && charge !== null ? charge + "%" : "";
    const hour12 = clock("time_format", "24h") === "12h";
    const time = new Intl.DateTimeFormat("en-GB", {timeZone, hour: hour12 ? "numeric" : "2-digit", minute: "2-digit", hourCycle: hour12 ? "h12" : "h23"});
    const parts = Object.fromEntries(time.formatToParts(now).map(({type, value}) => [type, value]));
    this.$("preview-clock").textContent = parts.hour + ":" + parts.minute;
    this.$("preview-period").textContent = parts.dayPeriod?.toUpperCase() ?? "";
    const clockFont = appearance?.typography?.family ?? clock("font", "outfit");
    this.$("preview-clock").style.fontFamily = '"Habbit Clock ' + (FONTS[clockFont] ?? "Outfit") + '"';
    this.$("preview-clock").parentElement.classList.toggle("hour12", hour12);
    this.updateMascotPreview(theme, clock("mascot", "habbit_avocado"));
    const spanish = header("language", "es") === "es";
    const badges = clock("badge", []);
    const clockArea = this.$("preview-clock").closest(".clock-area");
    clockArea.classList.toggle("without-badges", !badges.length);
    const badgeFont = appearance?.typography?.family ?? this.layout.clock_area?.badge_font ?? "space_grotesk";
    this.$("preview-badges").style.fontFamily = badgeFont === "roboto" ? '"Habbit Roboto"'
      : '"Habbit Text ' + (FONTS[badgeFont] ?? "Space Grotesk") + '"';
    this.badgeCarousel.update(badges.map((badge) => badgeView(badge, states[badge.entity], spanish)),
      1000 * (this.layout.clock_area?.badge_interval_seconds ?? 10), now.getTime());
    const deviceFavorites=withVacuumBindings({...this.layout.favorites,...changes.favorites},this.target?.vacuum_bindings);
    this.renderWidgets(widgetViews({...this.layout.widgets, ...changes.widgets}, states, now.getTime(), timeZone, spanish, hour12,
      menuDevices(deviceFavorites,states,header('language','es'))));
    const favorites = Object.hasOwn(changes.favorites ?? {}, "items")
      ? {...this.layout.favorites, enabled: true, items: changes.favorites.items} : this.layout.favorites;
    this.renderFavorites(favoriteViews(favorites, states));
    const effective = {...this.layout, header: {...this.layout.header, ...changes.header},
      clock_area: {...this.layout.clock_area, ...changes.clock_area},
      favorites: deviceFavorites, widgets: {...this.layout.widgets, ...changes.widgets},settings:{...this.layout.settings,...changes.settings}};
    if(this.section==='settings'){
      const live=liveScreenLevels(this.target,states);
      for(const key of ['brightness','volume'])if(!Object.hasOwn(this.changes.settings ?? {},key) && live[key]!==null)effective.settings[key]=live[key];
    }
    const detailPreview = this.$("detail-preview");
    const historyBadge = historySource(effective, this.historyWidget);
    const assistant = liveScreenAssistant(this.target, states);
    if(changes.assistant?.option)assistant.current=changes.assistant.option;
    styleTheme(detailPreview, theme ?? null);
    detailPreview.dataset.page = this.detailPage;
    detailPreview.tabIndex = this.detailPage === "devices" ? 0 : -1;
    detailPreview.setAttribute("role", "group");
    detailPreview.setAttribute("aria-label", this.detailPage === "devices"
      ? "Vista previa de Dispositivos. Pulsa un dispositivo para ver su detalle."
      : "Vista previa de la página secundaria");
    this.$("detail-caption").textContent = renderDetailPreview(this.$("detail-preview"), this.detailPage, effective, states, timeZone, this.forecastClient.read(header("weather_entity", ""), this.detailPage === "weather"),
      this.historyClient.read(historyBadge?.history_entity || historyBadge?.entity, this.historyPeriod, this.detailPage === "history", timeZone),
      (period) => { this.historyPeriod = period; this.refreshPreview(); },
      this.agendaClient.read(effective.widgets?.calendar?.agenda_sources?.length ? effective.widgets.calendar.agenda_sources : effective.widgets?.calendar?.sources || [],
        this.detailPage === "calendar", states, timeZone),
      {page:this.devicePreviewPage,entity:this.selectedDeviceEntity,registry:this._hass.entities,historyBadge,assistant,onDevice:(item)=>this.openDevicePreview(item),onPage:(page)=>{this.devicePreviewPage=page;this.refreshPreview();}});
    this.badgeSettings?.refreshSummaries();
    this.favoriteSettings?.refreshSummaries();
    this.screenSettings?.refreshLive();
  }

  renderWidgets(widgets) {
    const container = this.$("preview-widgets");
    const signature = JSON.stringify(widgets.map(({progress, ...widget}) => widget));
    if (container.dataset.items !== signature) {
      container.dataset.items = signature;
      container.replaceChildren(...widgets.map((widget) => this.widgetCard(widget)));
    }
    widgets.forEach((widget, index) => {
      container.children[index].style.top = `calc(${index * 148} * var(--px))`;
      let progress=widget.progress ?? 0;
      if(widget.kind==='media'){
        const {progress:ignored,...identity}=widget,signature=JSON.stringify(identity),now=Date.now();
        if(!this.mediaProgressPreview || this.mediaProgressPreview.identity!==signature || now-this.mediaProgressPreview.at>=5000)
          this.mediaProgressPreview={identity:signature,at:now,progress};
        progress=this.mediaProgressPreview.progress;
      }
      container.children[index].style.setProperty("--progress", progress * 100 + "%");
    });
  }

  widgetCard(widget) {
    const card = document.createElement("button");
    card.type = "button";
    const kind = widget.kind === "media" ? "multimedia" : widget.kind;
    card.dataset.widget = kind;
    card.setAttribute("aria-label", "Configurar widget " + WIDGET_TITLES[kind]);
    card.onclick = (event) => {
      event.stopPropagation();
      this.editWidget(kind);
    };
    card.className = "preview-widget " + widget.kind;
    card.classList.toggle("dimmed", Boolean(widget.muted));
    card.classList.toggle("unavailable", Boolean(widget.unavailable));
    if (widget.progressColor) card.style.setProperty("--progress-color", widget.progressColor);
    const art = document.createElement("span");
    art.className = "widget-art";
    art.append(previewIcon(widget.icon));
    if (widget.art) {
      let url;
      try { url = new URL(widget.art, location.origin); } catch { /* No usable artwork. */ }
      if (url && ["http:", "https:"].includes(url.protocol)) {
        for (const [parent, name] of [[card, "widget-backdrop"], [art, "widget-cover"]]) {
          const image = document.createElement("img");
          image.className = name;
          image.alt = "";
          image.addEventListener("error", () => image.remove(), {once: true});
          image.src = url.href;
          parent.append(image);
        }
      }
    }
    const progress = document.createElement("span");
    progress.className = "widget-progress";
    const copy = document.createElement("span");
    copy.className = "widget-copy";
    const title = document.createElement("strong");
    const detail = document.createElement("span");
    title.textContent = widget.title;
    detail.textContent = widget.detail;
    copy.append(title);
    if(widget.kind !== "reserve")copy.append(detail);
    card.append(progress, art, copy);
    if(widget.kind === "reserve"){
      card.classList.toggle("reserve-normal", !widget.unavailable && widget.progress > .5);
      if(widget.slotColor)card.style.setProperty("--slot-color",widget.slotColor);
      const track=document.createElement("span");track.className="reserve-track";track.setAttribute("role","meter");track.setAttribute("aria-label",widget.title);track.setAttribute("aria-valuemin","0");track.setAttribute("aria-valuemax","100");
      if(!widget.unavailable)track.setAttribute("aria-valuenow",widget.progress*100);track.setAttribute("aria-valuetext",widget.unavailable?"Sin datos":widget.percent);
      for(const segment of widget.slots){const slot=document.createElement("span"),fill=document.createElement("span");slot.className="reserve-slot";fill.className="reserve-slot-fill";slot.style.width=`calc(${segment.width} * var(--px))`;fill.style.width=`calc(${segment.fill} * var(--px))`;slot.append(fill);track.append(slot);}
      card.append(track);
    }
    if (widget.percent !== undefined) {
      const percent = document.createElement("strong");
      percent.className = "widget-percent";
      percent.textContent = widget.percent;
      card.append(percent);
    }
    if (widget.controls) {
      const controls = document.createElement("span");
      controls.className = "widget-controls";
      for (const [glyph, enabled] of widget.controls) {
        const control = document.createElement("span");
        control.classList.toggle("inactive", !enabled);
        control.append(previewIcon(glyph));
        controls.append(control);
      }
      card.append(controls);
    }
    return card;
  }

  renderFavorites(favorites) {
    const container = this.$("preview-favorites");
    const signature = JSON.stringify(favorites);
    if (container.dataset.items === signature) return;
    container.dataset.items = signature;
    const custom = favorites.some((item) => item[2] || item[3]);
    container.classList.toggle("custom-favorites", custom);
    container.style.gridTemplateColumns = "";
    container.replaceChildren(...favorites.map(([file, opacity, mdi], index) => {
      const item = document.createElement("span");
      item.setAttribute("aria-hidden", "true");
      item.style.gridColumn = String(6 - favorites.length + index);
      if (mdi) { item.className = "mdi-favorite"; item.append(previewIcon(mdi)); }
      else item.style.maskImage = `url("${new URL("preview/" + file, ASSETS)}")`;
      item.style.opacity = opacity;
      item.classList.toggle("favorite-unavailable", opacity < .3);
      item.classList.toggle("favorite-inactive", opacity >= .3 && opacity < 1);
      return item;
    }));
  }
}

if (!customElements.get("habbit-desk-pro-editor")) customElements.define("habbit-desk-pro-editor", HabbitDeskProEditor);
