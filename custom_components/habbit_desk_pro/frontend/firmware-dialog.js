import {INSTALLER_URL, modelOptions, panelLabel} from "./usb/profiles.js?v=1.1.1";

export class FirmwareDialog {
  constructor(root, {request, target, state}) {
    this.request = request;
    this.target = target;
    this.state = state;
    this.dialog = document.createElement("dialog");
    this.dialog.className = "firmware-dialog";
    this.dialog.setAttribute("aria-labelledby", "firmware-dialog-title");
    this.dialog.setAttribute("aria-describedby", "firmware-dialog-copy");
    this.dialog.innerHTML = `
      <button class="firmware-close" type="button" aria-label="Cerrar"><ha-icon icon="mdi:close"></ha-icon></button>
      <div class="firmware-icon" aria-hidden="true"><ha-icon icon="mdi:download"></ha-icon></div>
      <h2 id="firmware-dialog-title">Actualiza el firmware de tu Tab5</h2>
      <p id="firmware-dialog-copy">Flashea tu dispositivo con la última versión compatible del firmware para utilizar esta función.</p>
      <div class="firmware-methods" hidden>
        <button class="firmware-method" type="button" data-ota hidden>
          <ha-icon icon="mdi:wifi" aria-hidden="true"></ha-icon>
          <span><strong>Actualizar por Wi-Fi</strong><small data-ota-version></small></span>
        </button>
        <form class="firmware-usb">
          <label data-model>Modelo de pantalla <select name="panel">${modelOptions()}</select></label>
          <button class="firmware-method" type="submit">
            <ha-icon icon="mdi:usb" aria-hidden="true"></ha-icon>
            <span><strong>Instalar por USB</strong><small>En el instalador, deja «Borrar dispositivo» desmarcado para conservar tu diseño.</small></span>
          </button>
        </form>
      </div>
      <p class="firmware-status" role="status" hidden></p>
      <div class="firmware-actions">
        <button type="button" data-back>Ahora no</button>
        <button class="firmware-primary" type="button" data-next>Actualizar firmware</button>
      </div>`;
    root.append(this.dialog);
    this.title = this.dialog.querySelector("h2");
    this.copy = this.dialog.querySelector("#firmware-dialog-copy");
    this.methods = this.dialog.querySelector(".firmware-methods");
    this.usb = this.dialog.querySelector(".firmware-usb");
    this.panel = this.usb.elements.panel;
    this.ota = this.dialog.querySelector("[data-ota]");
    this.next = this.dialog.querySelector("[data-next]");
    this.back = this.dialog.querySelector("[data-back]");
    this.status = this.dialog.querySelector(".firmware-status");
    this.next.onclick = () => this.chooseMethod();
    this.back.onclick = () => this.methods.hidden ? this.dialog.close() : this.showNotice();
    this.ota.onclick = () => this.installWifi();
    this.usb.onsubmit = (event) => {
      event.preventDefault();
      if (!panelLabel(this.panel.value)) {
        this.panel.focus();
        return;
      }
      const url = new URL(INSTALLER_URL);
      url.search = new URLSearchParams({panel: this.panel.value});
      window.open(url.href, "_blank", "noopener,noreferrer");
      this.announce("El instalador USB se ha abierto. Cuando la Tab5 vuelva a conectarse, puedes reintentar la acción.");
    };
    this.dialog.querySelector(".firmware-close").onclick = () => this.dialog.close();
    this.dialog.addEventListener("close", () => {
      this.opening = null;
      clearInterval(this.watcher);
      if (this.origin?.isConnected && !this.origin.disabled) this.origin.focus();
    });
  }

  show(error, node, origin) {
    if (error?.code !== "firmware_required" || !node || this.target()?.node !== node) return false;
    this.opening = {node, feature: error.feature || ""};
    this.origin = origin;
    clearInterval(this.watcher);
    this.showNotice();
    if (!this.dialog.open) this.dialog.showModal();
    this.next.focus();
    return true;
  }

  announce(text) {
    this.status.textContent = text;
    this.status.hidden = !text;
  }

  showNotice() {
    this.title.textContent = "Actualiza el firmware de tu Tab5";
    this.copy.textContent = "Flashea tu dispositivo con la última versión compatible del firmware para utilizar esta función.";
    this.next.disabled = false;
    this.methods.hidden = true;
    this.next.hidden = false;
    this.back.textContent = "Ahora no";
    this.announce("");
    if (this.dialog.open) this.next.focus();
  }

  async chooseMethod() {
    const opening = this.opening;
    this.next.disabled = true;
    this.announce("Buscando métodos de actualización…");
    let offer;
    try {
      offer = await this.request("firmware/options", {node: opening.node, feature: opening.feature});
    } catch (error) {
      if (this.opening === opening) {
        this.announce(error.message || "No se pudo consultar la Tab5.");
        this.next.disabled = false;
      }
      return;
    }
    if (this.opening !== opening) return;
    opening.offer = offer;
    const knownPanel = panelLabel(offer.panel);
    this.panel.value = knownPanel ? offer.panel : "";
    this.dialog.querySelector("[data-model]").hidden = Boolean(knownPanel);
    this.ota.hidden = !offer.version;
    this.ota.disabled = false;
    this.ota.querySelector("[data-ota-version]").textContent = offer.version || "";
    this.usb.querySelector("button").disabled = offer.in_progress;
    this.title.textContent = "Cómo actualizar tu Tab5";
    this.copy.textContent = offer.name;
    this.back.textContent = "Volver";
    this.methods.hidden = false;
    this.next.hidden = true;
    this.announce(offer.in_progress ? "Ya hay una actualización en curso en esta Tab5." : "");
    (offer.version ? this.ota : knownPanel ? this.usb.querySelector("button") : this.panel).focus();
  }

  async installWifi() {
    const opening = this.opening;
    const {node, feature, offer} = opening;
    if (this.target()?.node !== node || !offer.version) return;
    const usbButton = this.usb.querySelector("button");
    this.ota.disabled = usbButton.disabled = true;
    this.announce("Enviando la actualización a la Tab5…");
    try {
      await this.request("firmware/install", {node, feature, version: offer.version});
    } catch (error) {
      if (this.opening === opening) {
        this.announce(error.message || "No se pudo iniciar la actualización por Wi-Fi.");
        this.ota.disabled = usbButton.disabled = false;
      }
      return;
    }
    if (this.opening !== opening) return;
    this.announce("La Tab5 se reiniciará al terminar. Puedes cerrar este aviso mientras se actualiza.");
    const deadline = Date.now() + 180000;
    clearInterval(this.watcher);
    this.watcher = setInterval(() => {
      const update = this.state(offer.update_entity);
      if (update?.attributes?.installed_version === offer.version && !update.attributes.in_progress && update.state === "off") {
        clearInterval(this.watcher);
        this.announce("Firmware actualizado. Ya puedes volver a intentar la acción.");
      } else if (Date.now() >= deadline) {
        clearInterval(this.watcher);
        this.announce("Home Assistant todavía no ha confirmado la actualización. Comprueba el estado de la Tab5 antes de reintentar.");
      }
    }, 1000);
  }
}
