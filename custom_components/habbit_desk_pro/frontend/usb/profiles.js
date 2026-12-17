export const INSTALLER_URL = "https://titotb.github.io/habbit-desk-pro/";

const PANELS = [
  ["st7121", "ST7121"],
  ["ili9881c", "ILI9881C / GT911"],
];

export const profileFields = `
  <label>Modelo de pantalla
    <select name="panel" required>
      <option value="">Selecciona el modelo</option>
      ${PANELS.map(([id, name]) => `<option value="${id}">${name}</option>`).join("")}
    </select>
  </label>
  <label>Revisión del ESP32-P4
    <select name="silicon" required>
      <option value="">Selecciona la revisión</option>
      <option value="es">Anterior a 3.0 (por ejemplo, 1.0 o 1.3)</option>
      <option value="production">3.0 o posterior</option>
    </select>
  </label>
`;

export function selectedProfile(panel, silicon) {
  const model = PANELS.find(([id]) => id === panel);
  if (!model || !["es", "production"].includes(silicon)) return null;
  return {
    id: silicon === "es" ? `${panel}-es` : panel,
    panel,
    silicon,
    label: model[1],
  };
}
