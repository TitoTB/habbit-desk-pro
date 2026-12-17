import {bindModelHelp, modelPicker, panelLabel, selectedProfile} from "./profiles.js?v=auto";
import {firmwareInstalled, loadEspTool, loadInstallDialog, loadWifiDialog, readChipRevision, restartTab5FromBootloader} from "./usb-device.js?v=wifi-startup";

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
let busy = false;
const serial = isSecureContext ? navigator.serial : undefined;
const detectHelp = "Mantén pulsado el botón de encendido unos dos segundos, suéltalo al parpadear el LED verde y vuelve a conectar.";
const wifiStartupHelp = "La Tab5 no respondió por USB. Apágala y vuelve a encenderla sin mantener pulsado el botón. Espera a que aparezca la pantalla de Wi-Fi y vuelve a intentarlo.";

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

function navigateToWifi(enabled) {
  // The flash and provisioning dialogs register some of the same custom
  // elements. Load them in separate documents, even when reusing this tab.
  const url = new URL(location.href);
  if (panelLabel(panel.value)) url.searchParams.set("panel", panel.value);
  if (enabled) url.searchParams.set("wifi", "1");
  else url.searchParams.delete("wifi");
  location.replace(url.href);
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
configureExisting.addEventListener("click", () => navigateToWifi(true));
wifiBack.addEventListener("click", () => navigateToWifi(false));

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
    await onClose(dialog);
    busy = false;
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
  openDialog(selection, async (dialog) => {
    if (!firmwareInstalled(dialog)) {
      showStage("usb");
      return;
    }
    message("Esperando a que arranque la Tab5…");
    try {
      if (port.connected !== false) await restartTab5FromBootloader(port, await loadEspTool());
    } catch { /* The firmware may already be running, or USB may have reconnected. */ }
    navigateToWifi(true);
  });
});

wifi.addEventListener("click", async () => {
  if (!serial || busy) return;
  busy = true;
  updateControls();
  let port;
  let opened = false;
  let phase = "selection";
  try {
    port = await serial.requestPort({filters: [{usbVendorId: 0x303a}]});
    phase = "assistant";
    message("Cargando el asistente de Wi-Fi…");
    await loadWifiDialog();
    phase = "port";
    await port.open({baudRate: 115200, bufferSize: 8192});
    opened = true;
    const dialog = document.createElement("improv-wifi-serial-provision-dialog");
    dialog.port = port;
    let failedToConnect = false;
    const watchStartup = setInterval(() => {
      // SDK 2.8.1 leaves "Connecting" visible when initialization fails
      // before it assigns a client. Close the spinner and show the error here.
      if (dialog._client) clearInterval(watchStartup);
      else if (dialog._state === "ERROR") {
        const innerDialog = dialog.shadowRoot?.querySelector("md-dialog");
        if (!innerDialog) return;
        failedToConnect = true;
        clearInterval(watchStartup);
        innerDialog.close();
      }
    }, 250);
    dialog.addEventListener("closed", async (event) => {
      clearInterval(watchStartup);
      await closePort(port);
      busy = false;
      if (event.detail?.provisioned) message("La Tab5 ya está conectada al Wi-Fi.");
      else if (failedToConnect || event.detail?.error) message(wifiStartupHelp, true);
      else message("");
      updateControls();
    }, {once: true});
    document.body.append(dialog);
    message("");
  } catch (error) {
    if (opened) await closePort(port);
    busy = false;
    if (phase === "selection" && error.name === "NotFoundError") message("");
    else if (phase === "assistant") message("No se pudo cargar el asistente de Wi-Fi. Comprueba la conexión a Internet y vuelve a intentarlo.", true);
    else if (phase === "port") message("No se pudo abrir el puerto USB. Comprueba el cable y cierra las aplicaciones que puedan estar usando el puerto.", true);
    else message("El navegador no pudo seleccionar el puerto USB. Comprueba los permisos e inténtalo de nuevo.", true);
    updateControls();
  }
});

if (options.get("wifi") === "1") showStage("wifi", "wifi-title");
if (!serial) message("Abre el instalador en Chrome o Edge de escritorio para acceder al USB.", true);
updateControls();
