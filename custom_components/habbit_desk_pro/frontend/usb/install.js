import {profileFields, selectedProfile} from "./profiles.js";

const form = document.getElementById("profile");
const status = document.getElementById("status");
const installer = document.getElementById("installer");
form.innerHTML = profileFields;
form.addEventListener("submit", (event) => event.preventDefault());
const {panel, silicon} = form.elements;
const query = new URLSearchParams(location.search);
const initialProfile = selectedProfile(query.get("panel"), query.get("silicon"));
if (initialProfile) {
  panel.value = initialProfile.panel;
  silicon.value = initialProfile.silicon;
}

let pending;
let tools;
async function updateInstaller() {
  pending?.abort();
  installer.hidden = true;
  installer.removeAttribute("manifest");
  if (!isSecureContext || !navigator.serial) {
    status.textContent = "Abre esta página en Chrome o Edge de escritorio para acceder al USB.";
    return;
  }
  const profile = selectedProfile(panel.value, silicon.value);
  if (!profile) {
    status.textContent = "Selecciona la pantalla y la revisión del chip para continuar.";
    return;
  }
  const request = new AbortController();
  pending = request;
  status.textContent = "Comprobando que el firmware esté disponible…";
  const url = new URL(`./firmware/${profile.id}/manifest.json`, location.href);
  try {
    const response = await fetch(url, {cache: "no-store", signal: request.signal});
    if (response.status === 503 && !request.signal.aborted) {
      status.textContent = "El firmware de prueba está pendiente. El botón aparecerá cuando esté disponible.";
      setTimeout(() => {
        if (pending === request && !request.signal.aborted) updateInstaller();
      }, 10000);
      return;
    }
    if (!response.ok) throw new Error("Firmware unavailable");
    const manifest = await response.json();
    if (manifest.builds?.[0]?.chipFamily !== "ESP32-P4") throw new Error("Invalid manifest");
    tools ??= import("https://unpkg.com/esp-web-tools@10.5.2/dist/web/install-button.js?module")
      .catch((error) => { tools = null; throw error; });
    await tools;
    if (request.signal.aborted) return;
    installer.setAttribute("manifest", url.href);
    installer.hidden = false;
    status.textContent = `Firmware listo para ${profile.label} (${manifest.version}).`;
  } catch {
    if (!request.signal.aborted) {
      status.textContent = "No se pudo cargar el instalador para este perfil. Comprueba la conexión o vuelve a intentarlo más tarde.";
    }
  }
}

form.addEventListener("change", updateInstaller);
updateInstaller();
