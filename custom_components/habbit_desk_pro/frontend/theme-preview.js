const MAX_FILE = 2 * 1024 * 1024;
const FONTS = {outfit: "Outfit", figtree: "Figtree", space_grotesk: "Space Grotesk", rajdhani: "Rajdhani"};
const PALETTE = {
  clock: ["foreground"],
  header: ["foreground", "background", "background_opacity"],
  badges: ["foreground", "background", "background_opacity"],
  widgets: ["foreground", "background", "background_opacity", "progress"],
  favorites: ["foreground", "inactive_opacity"],
};

export function themeLabel(theme) {
  return theme.overrides ? theme.name + " · Personalizado" : theme.name;
}

function packageContents(file) {
  return new Promise((resolve, reject) => {
    const reader = new FileReader();
    reader.onload = () => resolve(reader.result.split(",", 2)[1]);
    reader.onerror = () => reject(new Error("No se pudo leer el archivo."));
    reader.readAsDataURL(file);
  });
}

export class ThemePreview {
  constructor(request, onChange, onApply, onFirmwareRequired) {
    this.request = request;
    this.onChange = onChange;
    this.onApply = onApply;
    this.onFirmwareRequired = onFirmwareRequired;
    this.catalog = null;
    this.node = "";
    this.element = document.createElement("div");
    this.element.className = "theme-library";
    this.element.innerHTML = `
      <label>Tema de la vista previa<select aria-label="Tema de la vista previa"></select></label>
      <input type="file" accept=".habbit-theme,application/zip" hidden>
      <button type="button" class="secondary-button" data-import><ha-icon icon="mdi:upload-outline" aria-hidden="true"></ha-icon> Importar tema</button>
      <button type="button" class="theme-apply" data-apply>Aplicar tema</button>
      <p class="theme-assignment"></p>
      <p class="theme-message" role="status"></p>`;
    this.select = this.element.querySelector("select");
    this.file = this.element.querySelector("input");
    this.button = this.element.querySelector("[data-import]");
    this.applyButton = this.element.querySelector("[data-apply]");
    this.assignmentLabel = this.element.querySelector(".theme-assignment");
    this.message = this.element.querySelector(".theme-message");
    this.select.onchange = () => this.choose(this.select.value);
    this.button.onclick = () => this.file.click();
    this.applyButton.onclick = () => this.apply();
    this.file.onchange = () => {
      const file = this.file.files[0];
      this.file.value = "";
      if (file) this.import(file);
    };
    this.options();
  }

  show(container, node) {
    if (this.element.parentElement !== container) container.replaceChildren(this.element);
    this.node = node;
    if (this.loadedNode !== node && !this.busy) this.load();
  }

  options() {
    this.select.replaceChildren(new Option("Original", ""), ...(this.catalog ?? []).map(
      ({name, id}) => new Option(name, id)));
    this.select.value = this.theme?.id ?? "";
    this.applyButton.textContent = this.theme?.overrides ? "Aplicar tema sin personalizar"
      : this.theme ? "Aplicar tema" : "Volver a Original";
    const assignment = this.assignment;
    this.applyButton.disabled = this.busy || !(assignment?.supported || assignment?.firmware_required);
    const savedLabel = assignment?.on_device ? "Guardado en la Tab5" : "Guardado para esta Tab5";
    this.assignmentLabel.textContent = assignment?.supported
      ? assignment.saved ? savedLabel + " · " + (assignment.theme ? themeLabel(assignment.theme) : "Original")
        : "Sin tema guardado para esta Tab5"
      : assignment ? "Esta Tab5 todavía no admite aplicar temas." : "";
  }

  async run(action, firmwareNode) {
    if (this.busy) return;
    this.busy = this.select.disabled = this.button.disabled = this.applyButton.disabled = true;
    this.message.textContent = "";
    try {
      await action();
    } catch (error) {
      const offeredUpdate = firmwareNode && this.onFirmwareRequired?.(error, firmwareNode, this.applyButton);
      this.message.textContent = offeredUpdate ? "" : error.message || "No se pudo cargar el tema.";
    } finally {
      this.busy = this.select.disabled = this.button.disabled = false;
      this.options();
      if (this.loadedNode !== this.node) this.load();
    }
  }

  async load() {
    const node = this.loadedNode = this.node;
    this.assignment = null;
    await this.run(async () => {
      if (this.catalog === null) this.catalog = await this.request("themes/list");
      const state = node ? await this.request("themes/state", {node}) : null;
      if (this.node !== node) return;
      this.assignment = state;
      const id = state?.theme?.id;
      const selected = state?.theme?.overrides
        ? (await this.request("themes/active", {node})).theme
        : id ? await this.request("themes/get", {theme_id: id}) : null;
      if (this.node === node) await this.activate(selected);
    });
  }

  async apply() {
    const node = this.node;
    const theme = this.theme;
    if (!(this.assignment?.supported || this.assignment?.firmware_required)) return;
    await this.run(async () => {
      this.message.textContent = theme ? "Enviando " + theme.name + " a la Tab5…" : "Restaurando Original…";
      const result = await this.request("themes/apply", {node, theme_id: theme?.id ?? ""});
      if (this.node !== node) return;
      this.assignment = result;
      if (theme?.overrides) await this.activate(await this.request("themes/get", {theme_id: theme.id}));
      this.onApply?.();
      this.message.textContent = (result.theme?.name ?? "Original") +
        (result.on_device ? " guardado en la Tab5." : " aplicado y guardado.");
    }, node);
  }

  async choose(id) {
    await this.run(async () => this.activate(id ? await this.request("themes/get", {theme_id: id}) : null));
  }

  async import(file) {
    await this.run(async () => {
      if (!/\.habbit-theme$/i.test(file.name)) throw new Error("Selecciona un archivo .habbit-theme.");
      if (file.size > MAX_FILE) throw new Error("El archivo supera el límite de 2 MB.");
      const theme = await this.request("themes/import", {package: await packageContents(file)});
      const {id, name, version} = theme;
      this.catalog = [...(this.catalog ?? []).filter((item) => item.id !== id), {id, name, version}]
        .sort((a, b) => a.name.localeCompare(b.name));
      await this.activate(theme);
      this.message.textContent = name + " se ha importado.";
    });
  }

  async activate(theme) {
    if (theme) {
      try {
        await Promise.all(Object.entries(theme.images).filter(([key]) => key !== "preview").map(async ([, src]) => {
          const image = new Image();
          image.src = src;
          await image.decode();
        }));
      } catch {
        throw new Error("No se pudo abrir una imagen del tema.");
      }
    }
    this.theme = theme;
    this.onChange();
  }
}

export function styleTheme(screen, theme) {
  if (screen.previewTheme === theme) return;
  screen.previewTheme = theme;
  const appearance = theme?.appearance;
  screen.toggleAttribute("data-theme-projection", appearance?.mascot?.animation === "projection");
  screen.toggleAttribute("data-preview-theme", Boolean(theme));
  screen.toggleAttribute("data-theme-favorite-opacity", appearance?.favorites?.inactive_opacity !== undefined);
  const background = theme?.images[appearance.background];
  if (screen.classList.contains("detail-screen")) {
    if (background) screen.style.setProperty("--theme-wallpaper", `url("${background}")`);
    else screen.style.removeProperty("--theme-wallpaper");
  } else {
    screen.style.backgroundImage = background ? `url("${background}")` : "";
  }
  for (const [section, keys] of Object.entries(PALETTE)) {
    for (const key of keys) {
      const property = `--theme-${section}-${key.replace("_", "-")}`;
      const value = appearance?.[section]?.[key];
      if (value === undefined) screen.style.removeProperty(property);
      else screen.style.setProperty(property, key === "background_opacity" ? value * 100 + "%" : value);
    }
  }
  const progressCards = appearance?.progress_cards;
  for (const [key, property, asPercentage] of [
    ["background_opacity", "--theme-progress-card-background-opacity", true],
    [progressCards?.fill_scale === undefined ? "fill_opacity" : "", "--theme-progress-card-fill-opacity", false],
    ["fill_scale", "--theme-progress-card-fill-scale", false],
  ]) {
    const value = progressCards?.[key];
    if (value === undefined) screen.style.removeProperty(property);
    else screen.style.setProperty(property, asPercentage ? `${value * 100}%` : value);
  }
  for (const [property, value] of [
    ["--theme-device-active-foreground", appearance?.devices?.active_foreground],
    ["--theme-screensaver-foreground", appearance?.screensaver?.foreground],
  ]) {
    if (value === undefined) screen.style.removeProperty(property);
    else screen.style.setProperty(property, value);
  }
  screen.toggleAttribute("data-theme-screensaver-foreground", appearance?.screensaver?.foreground !== undefined);
  const family = FONTS[appearance?.typography?.family];
  screen.toggleAttribute("data-theme-type", Boolean(family));
  if (family) screen.style.setProperty("--theme-text-font", `"Habbit Text ${family}", "Habbit Roboto", sans-serif`);
  else screen.style.removeProperty("--theme-text-font");
}
