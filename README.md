# Habbit Desk PRO

![Habbit Desk PRO running on an M5Stack Tab5 in a wooden enclosure](docs/habbit-desk-pro.png)

Habbit Desk PRO turns an M5Stack Tab5 into a customizable tabletop touchscreen for Home Assistant. Control devices, check sensors and upcoming events, and use Assist. The Home Assistant sidebar editor lets you preview and change the layout without writing code or reflashing the Tab5.

## Installation

You'll need Home Assistant **2026.12.2** or later, the **ESPHome** integration enabled in Home Assistant, and a **USB-C data cable** for the initial firmware installation.

<!-- ha-marketplace:exclude-start -->
### Install the Home Assistant integration

[![Open Habbit Desk PRO in the Home Assistant Marketplace](https://my.home-assistant.io/badges/marketplace_repository.svg)](https://my.home-assistant.io/redirect/marketplace_repository/?owner=TitoTB&repository=habbit-desk-pro&category=integration)

1. Use the button above to open Habbit Desk PRO in your Marketplace. If you prefer to add it manually, go to **Settings → Marketplace**, choose **Add from link**, paste `https://github.com/TitoTB/habbit-desk-pro`, and choose **Integration**. Connect GitHub if prompted to add the custom repository.
2. Open **Habbit Desk PRO** in the Marketplace, select **Install**, and restart Home Assistant if prompted.
3. If setup did not open automatically, go to **Settings → Devices & services → Add integration** and select **Habbit Desk PRO**. Open **Habbit Desk PRO** from the sidebar.
<!-- ha-marketplace:exclude-end -->

### Set up your Tab5

1. If your Tab5 still needs the firmware, open the firmware installation wizard from the Habbit Desk PRO sidebar panel. Check the display model on the back of your Tab5, select it, and open the [USB installer](https://titotb.github.io/habbit-desk-pro/) in desktop Chrome or Edge.
2. Connect the Tab5 to your computer with the USB-C data cable. Hold the power button for about two seconds until the green LED flashes. Use the installer's USB detection button, select the Tab5, and follow the flashing instructions. Let it boot normally when installation finishes.
3. Connect the Tab5 to your Wi-Fi. Scan the QR code on the Tab5 with your phone and follow the setup portal, or use the USB installer's Wi-Fi setup option.
4. In Home Assistant, go to **Settings → Devices & services** and add the Tab5 discovered by **ESPHome**. Return to **Habbit Desk PRO** and select the Tab5 to start configuring it.

If Home Assistant already knows the Tab5 through ESPHome and it is missing from Habbit Desk PRO, open its ESPHome entry under **Settings → Devices & services**, choose **Reconfigure** from the three-dot menu, confirm the existing address and port, and reopen Habbit Desk PRO.

See the [Aguacatec walkthrough (Spanish)](https://aguacatec.es/integrar-el-habbit-desk-pro-en-ha-2/) for screenshots and setup examples.

## Themes

Open **Habbit Desk PRO → Themes**, select a Tab5, and import a `.habbit-theme` file. Preview it with your saved design, then apply it to the device. Themes can include backgrounds, colors, fonts, and mascot animations. Mascot and font changes remain in the preview until you choose **Apply to Tab5**. Choose **Original** to return to the default appearance.

The selected theme is stored on the Tab5 and survives restarts. Theme packs are distributed separately and are **not included in this repository or its releases**.

### Firmware updates

Update the integration and the Tab5 firmware when adding features. If a feature needs newer firmware, the editor opens an update dialog offering Wi-Fi OTA when available, or the [USB installer](https://titotb.github.io/habbit-desk-pro/). Firmware updates preserve the saved design and theme when using OTA or a USB update without erasing the device. Do not select an erase/reset option if you want to retain them.

Tab5 units running older firmware without OTA support need one USB update first. Supported devices then check their public firmware manifest for subsequent updates.

## Hardware

Habbit Desk PRO has been tested on the M5Stack Tab5 with the original **ILI9881C display and GT911 touch controller** and with the newer **ST7121 display**. A battery is optional when using USB power. See the [compatibility notes](docs/compatibilidad.md) for panel and chip revisions.

Buy the M5Stack Tab5 from [AliExpress](https://s.click.aliexpress.com/e/_c3Oqowm1), [M5Stack](https://shop.m5stack.com/products/m5stack-tab5-iot-development-kit-esp32-p4?ref=epuuxemo), or [Domadoo](https://www.domadoo.fr/es/productos-de-domotica/9825-m5stack-kit-de-desarrollo-iot-m5stack-tab5-esp32-p4.html?domid=157). Aguacatec also shares a [3D-printable Tab5 stand](https://aguacatec.es/disenos-3d/soporte-m5stack-tab-5/).

## What you can customize

- The clock, mascot, weather, and sensor badges with history and critical thresholds.
- Widgets for calendar events, media, goals, levels, 3D printers, and robot vacuums.
- Device controls, home-screen favorites, and device groups.
- Brightness, volume, the screensaver, and Home Assistant Assist with wake words.

## Community

Request new features or improvements, suggest widgets, themes, or mascots, and share feedback with the Aguacatec community on Telegram.

- [English community](https://t.me/aguacatec_en)
- [Spanish community](https://t.me/aguacatec_es)

## Development and licensing

- [Development and testing](docs/desarrollo.md)
- [Contributing](CONTRIBUTING.md) and [security](SECURITY.md)
- [Changelog](CHANGELOG.md) and [resources](docs/recursos.md)

Project code is available under the [MIT License](LICENSE). See the [third-party notices](THIRD_PARTY_NOTICES.md) for the licensing of bundled dependencies and assets. Habbit Desk PRO is an independent community project.
