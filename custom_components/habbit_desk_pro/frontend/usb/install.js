import {bindModelHelp, modelPicker, panelLabel, selectedProfile} from "./profiles.js?v=auto";
import {firmwareInstalled, loadEspTool, loadInstallDialog, loadWifiDialog, readChipRevision} from "./usb-device.js?v=0.1.36";

const form = document.getElementById("profile");
const summary = document.getElementById("selected-model");
const editModel = document.getElementById("edit-model");
const status = document.getElementById("status");
const connect = document.getElementById("connect");
const install = document.getElementById("install");
const retry = document.getElementById("retry");
const wifi = document.getElementById("wifi");
const configureExisting = document.getElementById("configure-existing");
const wifiBack = document.getElementById("wifi-back");
const stages = [...document.querySelectorAll("[data-stage]")];
const progress = [...document.querySelectorAll("[data-progress]")];
form.innerHTML = modelPicker("./tab5-model.jpg");
bindModelHelp(form);
const {panel} = form.elements;
const options = new URLSearchParams(location.search);
const initialPanel = options.get("panel");
if (panelLabel(initialPanel)) {
  panel.value = initialPanel;
  document.getElementById("model-name").textContent = panelLabel(initialPanel);
  form.hidden = true;
  summary.hidden = false;
}

let ready = null;
let verifiedPort = null;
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
  wifi.disabled = !serial || busy;
  configureExisting.disabled = busy;
  wifiBack.disabled = busy;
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
configureExisting.addEventListener("click", () => {
  message("");
  showStage("wifi", "wifi-title");
});
wifiBack.addEventListener("click", () => {
  message("");
  verifiedPort = null;
  showStage("usb", "configure-existing");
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
  const port = event.port ?? event.target;
  if (verifiedPort === port) verifiedPort = null;
  if (ready?.port !== port) return;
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
      verifiedPort = selection.port.connected === false ? null : selection.port;
      showStage("wifi", "wifi-title");
    } else {
      showStage("usb");
    }
  });
});

wifi.addEventListener("click", async () => {
  if (!serial || busy) return;
  busy = true;
  updateControls();
  let port = verifiedPort;
  try {
    if (!port || port.connected === false) {
      port = await serial.requestPort({filters: [{usbVendorId: 0x303a}]});
    }
    message("Conectando con la Tab5 por USB…");
    await loadWifiDialog();
    await port.open({baudRate: 115200, bufferSize: 8192});
    verifiedPort = port;
    const dialog = document.createElement("improv-wifi-serial-provision-dialog");
    dialog.port = port;
    dialog.addEventListener("closed", async (event) => {
      await closePort(port);
      busy = false;
      if (event.detail?.provisioned) message("La Tab5 ya está conectada al Wi-Fi.");
      else if (event.detail?.error) message("Enciende la Tab5 normalmente, espera a que aparezca la pantalla de Wi-Fi y vuelve a intentarlo.", true);
      else message("");
      updateControls();
    }, {once: true});
    document.body.append(dialog);
    message("");
  } catch (error) {
    await closePort(port);
    verifiedPort = null;
    busy = false;
    if (error.name === "NotFoundError") message("");
    else message("No se pudo iniciar la configuración. Cierra otras aplicaciones que usen el puerto USB e inténtalo de nuevo.", true);
    updateControls();
  }
});

if (options.get("wifi") === "1") showStage("wifi");
if (!serial) message("Abre el instalador en Chrome o Edge de escritorio para acceder al USB.", true);
updateControls();
