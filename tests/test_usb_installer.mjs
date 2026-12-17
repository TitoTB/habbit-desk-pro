import assert from "node:assert/strict";
import {selectedProfile} from "../custom_components/habbit_desk_pro/frontend/usb/profiles.js";
import {firmwareInstalled, readChipRevision, restartTab5FromBootloader} from "../custom_components/habbit_desk_pro/frontend/usb/usb-device.js";

assert.equal(firmwareInstalled({}), false);
assert.equal(firmwareInstalled({_installState: {state: "error"}}), false);
assert.equal(firmwareInstalled({_installState: {state: "writing"}}), false);
assert.equal(firmwareInstalled({_installState: {state: "finished"}}), true);

for (const panel of ["st7121", "ili9881c"]) {
  for (const [revision, suffix, text] of [[100, "-es", "1.0"], [103, "-es", "1.3"], [300, "", "3.0"], [302, "", "3.2"]]) {
    const profile = selectedProfile(panel, revision);
    assert.equal(profile.id, panel + suffix);
    assert.equal(profile.revision, text);
  }
}
assert.equal(selectedProfile("st7123", 103), null);
assert.equal(selectedProfile("st7121", null), null);
assert.equal(selectedProfile("st7121", 3.1), null);

function fakeUsb(chip, error) {
  const calls = [];
  const port = {readable: null, writable: null};
  const tools = {
    Transport: class {
      constructor(selectedPort) { assert.equal(selectedPort, port); }
      async disconnect() {
        calls.push("close");
        port.readable = port.writable = null;
      }
    },
    ESPLoader: class {
      async detectChip(mode, attempts) {
        calls.push("detect");
        assert.equal(mode, "no_reset");
        assert.equal(attempts, 2);
        port.readable = port.writable = {};
        if (error) throw error;
        this.chip = {
          CHIP_NAME: chip,
          getChipRevision: async (loader) => {
            assert.equal(loader, this);
            calls.push("read");
            return 103;
          },
          watchdogReset: async (loader) => {
            assert.equal(loader, this);
            calls.push("restart");
          },
        };
      }
    },
  };
  return {calls, port, tools};
}

for (const [chip, value, calls] of [
  ["ESP32-P4", 103, ["detect", "read", "close"]],
  ["ESP32-S3", null, ["detect", "close"]],
]) {
  const usb = fakeUsb(chip);
  assert.equal(await readChipRevision(usb.port, usb.tools), value);
  assert.deepEqual(usb.calls, calls);
}
const failed = fakeUsb(null, new Error("No response"));
await assert.rejects(readChipRevision(failed.port, failed.tools), /No response/);
assert.deepEqual(failed.calls, ["detect", "close"]);

for (const [chip, calls] of [
  ["ESP32-P4", ["detect", "restart", "close"]],
  ["ESP32-S3", ["detect", "close"]],
]) {
  const usb = fakeUsb(chip);
  await restartTab5FromBootloader(usb.port, usb.tools);
  assert.deepEqual(usb.calls, calls);
}
console.log("PASS USB revision routing, bounded P4 restart and port cleanup without writing flash");
