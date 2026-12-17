export const INSTALLER_URL = "https://titotb.github.io/habbit-desk-pro/";

const PANELS = [
  ["st7121", "ST7121"],
  ["ili9881c", "ILI9881C / GT911"],
];

export function modelOptions() {
  return `<option value="">Selecciona el modelo</option>
    ${PANELS.map(([id, name]) => `<option value="${id}">${name}</option>`).join("")}`;
}

export function modelPicker(photo) {
  return `
    <label class="usb-model-label" for="usb-model-select">Modelo de pantalla</label>
    <div class="usb-model-row">
      <select id="usb-model-select" name="panel" required>
        ${modelOptions()}
      </select>
      <div class="usb-model-help">
        <button type="button" class="usb-help-button" aria-label="Dónde consultar el modelo" aria-describedby="usb-model-help" aria-expanded="false">?</button>
        <span id="usb-model-help" class="usb-model-tip" role="tooltip" hidden>
          <strong>Busca el código junto a «5″ IPS-LCD»</strong>
          <img src="${photo}" width="1834" height="1014" loading="lazy" alt="La etiqueta ST7121 está marcada con un recuadro verde en la parte trasera de la Tab5">
        </span>
      </div>
    </div>`;
}

export function bindModelHelp(root) {
  const help = root.querySelector(".usb-model-help");
  const button = help.querySelector("button");
  const tip = help.querySelector("[role=tooltip]");
  const show = (visible) => {
    tip.hidden = !visible;
    button.setAttribute("aria-expanded", String(visible));
    if (visible) {
      const {right, bottom, top} = button.getBoundingClientRect();
      const {width, height} = tip.getBoundingClientRect();
      const viewport = button.ownerDocument.documentElement;
      tip.style.left = `${Math.max(8, Math.min(right - width, viewport.clientWidth - width - 8))}px`;
      tip.style.top = `${bottom + height <= viewport.clientHeight - 8 ? bottom : Math.max(8, top - height)}px`;
    }
  };
  help.addEventListener("pointerenter", (event) => {
    if (event.pointerType === "mouse") show(true);
  });
  help.addEventListener("pointerleave", (event) => {
    if (event.pointerType === "mouse" && !button.matches(":focus-visible")) show(false);
  });
  button.addEventListener("focus", () => { if (button.matches(":focus-visible")) show(true); });
  button.addEventListener("blur", () => show(false));
  button.addEventListener("click", (event) => {
    show(event.pointerType === "mouse" || event.detail === 0 || tip.hidden);
  });
  help.addEventListener("keydown", (event) => {
    if (event.key === "Escape" && !tip.hidden) {
      event.preventDefault();
      event.stopPropagation();
      show(false);
    }
  });
  return () => show(false);
}

export function panelLabel(panel) {
  return PANELS.find(([id]) => id === panel)?.[1];
}

export function selectedProfile(panel, revision) {
  const label = panelLabel(panel);
  if (!label || !Number.isSafeInteger(revision) || revision < 0 || revision % 100 > 15) return null;
  const major = Math.floor(revision / 100);
  return {
    id: major < 3 ? `${panel}-es` : panel,
    label,
    revision: `${major}.${revision % 100}`,
  };
}
