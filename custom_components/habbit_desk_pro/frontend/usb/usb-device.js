// Pinned releases keep the ESP Web Tools dialog and esptool-js port APIs reproducible.
const ESPTOOL = "https://unpkg.com/esptool-js@0.7.1/bundle.js";
const INSTALL_DIALOG = "https://unpkg.com/esp-web-tools@10.5.2/dist/web/install-dialog-ChRWE6GU.js";
const WIFI_DIALOG = "https://unpkg.com/improv-wifi-serial-sdk@2.8.1/dist/web/serial-provision-dialog-B6Ce_aXv.js";

async function withTab5Bootloader(port, {Transport, ESPLoader}, action) {
  const transport = new Transport(port);
  const loader = new ESPLoader({transport, baudrate: 115200});
  try {
    // The Tab5 is already in download mode. detectChip uses the ROM loader
    // to identify the chip without uploading a stub or writing to flash.
    await loader.detectChip("no_reset", 2);
    if (loader.chip?.CHIP_NAME !== "ESP32-P4") return null;
    return await action(loader);
  } finally {
    if (port.readable || port.writable) await transport.disconnect();
  }
}

export function readChipRevision(port, espTool) {
  return withTab5Bootloader(port, espTool, (loader) => loader.chip.getChipRevision(loader));
}

export function restartTab5FromBootloader(port, espTool) {
  // The Tab5 USB Serial/JTAG port can stay in download mode after an RTS
  // reset. The P4 watchdog reset starts the firmware without writing flash.
  return withTab5Bootloader(port, espTool, (loader) => loader.chip.watchdogReset(loader));
}

export function loadEspTool() {
  return import(ESPTOOL);
}

export function loadInstallDialog() {
  return import(INSTALL_DIALOG);
}

export function loadWifiDialog() {
  return import(WIFI_DIALOG);
}

export function firmwareInstalled(dialog) {
  // The pinned dialog's "closed" event also fires on cancel and failure.
  return dialog._installState?.state === "finished";
}
