import {bindModelHelp, modelPicker, panelLabel, selectedProfile} from "./profiles.js?v=auto";
import {firmwareInstalled, loadEspTool, loadInstallDialog, readChipRevision} from "./usb-device.js?v=0.1.34";

const form = document.getElementById("profile");
const summary = document.getElementById("selected-model");
const editModel = document.getElementById("edit-model");
const status = document.getElementById("status");
const connect = document.getElementById("connect");
const install = document.getElementById("install");
const retry = document.getElementById("retry");
const wifi = document.getElementById("wifi");
const stages = [...document.querySelectorAll("[data-stage]")];
const progress = [...document.querySelectorAll("[data-progress]")];
form.innerHTML = modelPicker("./tab5-model.jpg");
bindModelHelp(form);
const {panel} = form.elements;
const initialPanel = new URLSearchParams(location.search).get("panel");
if (panelLabel(initialPanel)) {
  panel.value = initialPanel;
  document.getElementById("model-name").textContent = panelLabel(initialPanel);
  form.hidden = true;
  summary.hidden = false;
}

let ready = null;
let installed = null;
let busy = false;
const serial = isSecureContext ? navigator.serial : undefined;
const detectHelp = "Mantén pulsado el botón de encendido unos dos segundos, suéltalo al parpadear el LED verde y vuelve a conectar.";

function message(text, error = false) {
  status.textContent = text;
  status.toggleAttribute("data-error", error);
}

function updateControls() {
  panel.disabled = busy;
  editModel.disabled = busy;
  connect.disabled = !serial || !panelLabel(panel.value) || busy;
  install.disabled = !ready || busy;
  retry.disabled = busy;
  wifi.disabled = !installed || busy;
}

function showStage(stage, focusId) {
  stages.forEach((section) => { section.hidden = section.dataset.stage !== stage; });
  const active = progress.findIndex((step) => step.dataset.progress === stage);
  progress.forEach((step, index) => {
    step.classList.toggle("done", index < active);
    if (index === active) step.setAttribute("aria-current", "step");
    else step.removeAttribute("aria-current");
    step.firstElementChild.textContent = index < active ? "✓" : index + 1;
  });
  if (focusId) document.getElementById(focusId).focus({preventScroll: true});
}

async function closePort(port) {
  if (port?.readable || port?.writable) {
    try { await port.close(); } catch { /* The browser may already have closed a disconnected port. */ }
  }
}

async function resetSelection() {
  const previous = ready;
  ready = null;
  busy = true;
  updateControls();
  await closePort(previous?.port);
  busy = false;
  message("");
  showStage("usb");
  updateControls();
}

form.addEventListener("submit", (event) => event.preventDefault());
panel.addEventListener("change", resetSelection);
retry.addEventListener("click", resetSelection);
editModel.addEventListener("click", async () => {
  await resetSelection();
  summary.hidden = true;
  form.hidden = false;
  panel.focus();
});

connect.addEventListener("click", async () => {
  const model = panel.value;
  if (!serial || !panelLabel(model) || busy) return;
  let port;
  let phase = "permission";
  busy = true;
  updateControls();
  message("Selecciona el puerto USB de la Tab5.");
  try {
    port = await serial.requestPort({filters: [{usbVendorId: 0x303a}]});
    phase = "revision";
    message("Leyendo la revisión del ESP32-P4…");
    const revision = await readChipRevision(port, await loadEspTool());
    const profile = selectedProfile(model, revision);
    if (!profile) {
      message("El puerto seleccionado no ha identificado un ESP32-P4 compatible. " + detectHelp, true);
      return;
    }

    phase = "manifest";
    message(`${profile.label} · ESP32-P4 rev. ${profile.revision}. Comprobando el firmware…`);
    const manifestPath = new URL(`./firmware/${profile.id}/manifest.json`, location.href).href;
    const response = await fetch(manifestPath, {cache: "no-store"});
    if (!response.ok) throw new Error("Firmware unavailable");
    const manifest = await response.json();
    if (manifest.builds?.[0]?.chipFamily !== "ESP32-P4" || manifest.name !== `Habbit Desk PRO (${profile.id})`) {
      throw new Error("Unexpected firmware");
    }
    await loadInstallDialog();

    // Keep this exact port open until confirmation. A disconnected device
    // must pass detection again before any installation is available.
    phase = "open";
    await port.open({baudRate: 115200, bufferSize: 8192});
    ready = {port, manifestPath};
    document.getElementById("detected-model").textContent = profile.label;
    document.getElementById("detected-revision").textContent = `ESP32-P4 · rev. ${profile.revision}`;
    message("");
    showStage("firmware", "firmware-title");
  } catch (error) {
    if (phase === "permission" && error.name === "NotFoundError") {
      message("No se seleccionó ningún puerto USB. " + detectHelp, true);
    } else if (phase === "manifest") {
      message("No se pudo cargar el firmware de esta revisión. Comprueba la conexión e inténtalo de nuevo.", true);
    } else {
      message("No hemos podido comunicarnos con la Tab5. " + detectHelp, true);
    }
  } finally {
    if (!ready) await closePort(port);
    busy = false;
    updateControls();
  }
});

serial?.addEventListener("disconnect", (event) => {
  if (ready?.port !== (event.port ?? event.target)) return;
  ready = null;
  showStage("usb");
  message("La Tab5 se ha desconectado. Vuelve a detectar su revisión antes de instalar.", true);
  updateControls();
});

function openDialog({port, manifestPath}, onClose) {
  const dialog = document.createElement("ewt-install-dialog");
  dialog.port = port;
  dialog.manifestPath = manifestPath;
  dialog.style.setProperty("--md-sys-color-primary", "var(--accent)");
  dialog.style.setProperty("--md-sys-color-on-primary", "var(--dialog-accent-text)");
  dialog.style.setProperty("--md-sys-color-on-surface", "var(--ink)");
  dialog.style.setProperty("--md-sys-color-on-surface-variant", "var(--dialog-muted)");
  for (const suffix of ["", "-container", "-container-high", "-container-highest"]) {
    dialog.style.setProperty("--md-sys-color-surface" + suffix, "var(--dialog-surface)");
  }
  dialog.style.setProperty("--mdc-theme-surface", "var(--dialog-surface)");
  dialog.style.setProperty("--mdc-theme-on-surface", "var(--ink)");
  dialog.style.setProperty("--text-color", "var(--dialog-muted)");
  dialog.addEventListener("closed", async () => {
    await closePort(port);
    busy = false;
    onClose(dialog);
    updateControls();
  }, {once: true});
  document.body.append(dialog);
}

install.addEventListener("click", () => {
  if (!ready || busy) return;
  const selection = ready;
  ready = null;
  const {port} = selection;
  if (!port.readable && !port.writable) {
    showStage("usb");
    message("El puerto se ha cerrado. Vuelve a detectar la Tab5 antes de instalar.", true);
    updateControls();
    return;
  }
  busy = true;
  updateControls();
  openDialog(selection, (dialog) => {
    if (firmwareInstalled(dialog)) {
      installed = selection;
      showStage("wifi", "wifi-title");
    } else {
      showStage("usb");
    }
  });
});

wifi.addEventListener("click", async () => {
  if (!installed || busy) return;
  busy = true;
  updateControls();
  const {port} = installed;
  try {
    if (port.connected === false) throw new Error("USB disconnected");
    await port.open({baudRate: 115200, bufferSize: 8192});
    message("Elige «Connect to Wi-Fi» o «Change Wi-Fi» en el asistente.");
    openDialog(installed, () => message(""));
  } catch {
    await closePort(port);
    busy = false;
    message("No se pudo abrir el puerto de la Tab5. Vuelve a conectarla al mismo USB e inténtalo de nuevo.", true);
    updateControls();
  }
});

if (!serial) message("Abre el instalador en Chrome o Edge de escritorio para acceder al USB.", true);
updateControls();
