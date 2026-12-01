# ESPHome Aldes USB gateway

[English](README.md) · [Français](README.fr.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md)

<sub>This project is not affiliated with, endorsed by, or sponsored by Aldes.</sub>

**An independent USB gateway connecting supported Aldes equipment to Home Assistant locally, using an ESP32-S3 and ESPHome.** Read temperatures and energy consumption, and control your installation without the Aldes cloud.

I have devoted hundreds of hours of work and invested in hardware for this project and its predecessors<sup>[1](https://github.com/guix77/homeassistant-aldes),[2](https://github.com/guix77/esphome-aldes-tone)</sup>. If you would like to support my work and contribute to future development, you can buy me a coffee.

<div align="center">

[![Buy Me a Coffee](https://img.shields.io/badge/Buy_Me_a_Coffee-FFDD00?logo=buymeacoffee&logoColor=000000)](https://buymeacoffee.com/guix77)

</div>

## Hardware and compatibility

You need an **[ESP32-S3 DevKitC-1 with a WROOM-1 N16R8 module](https://www.amazon.fr/dp/B0DMN5T1GQ?tag=guix77-21)** (affiliate link), with 16 MB flash and 8 MB PSRAM, and a USB data cable.

- **T.One AIR:** validated on one installation with three thermostats, K1–K3.
- **T.One AquaAIR:** experimental. Cooling and K4–K6 also lack equivalent hardware validation.
- **T.Flow:** an experimental, read-only profile is available from a repository checkout. It exposes community-decoded temperatures, power, operating indicators and energy counters; it has not been tested on hardware, so compatibility with any T.Flow model or firmware, including Nano, is unestablished. It is not available in the Web installer. See the [T.Flow guide](docs/tflow.md) for installation and limitations.
- **Other Aldes equipment:** use Discovery for generic passive exploration; it does not establish model compatibility.

Discovery has received frames and reported diagnostics on the reference AIR; other models remain to be explored.

See the [hardware validation record](research/validation/validation.md).

## Installation

[Web installation guide](docs/installation.md#web-installation) · [Adopt into ESPHome](docs/installation.md#adoption-into-esphome) · [Install with ESPHome packages](docs/installation.md#esphome-packages-installation)

For Web installation, use a computer with Chrome or Edge; ESPHome Device Builder and command-line tools are not required. Home Assistant 2026.11 or newer is required.

1. Leave the PAC disconnected from the board. Connect your computer to the recommended board’s **COM** port (USB/UART).
2. Open the [Web installer](https://guix77.github.io/esphome-aldes-usb-gateway/), select AIR or AquaAIR and the number of configured thermostats.
3. Click **Connect**, select the board’s serial port, then install the firmware.
4. Enter your Wi-Fi network credentials in the installer.
5. In Home Assistant, add the discovered ESPHome device. An individual encryption key is configured automatically; the timezone also comes from Home Assistant.
6. For T.One AIR and AquaAIR, **switch off the PAC’s electrical supply and wait 5 minutes**. Disconnect the computer, connect the board’s **USB** port (native USB/OTG) to the PAC’s USB port with the data cable, then **restore power to the PAC**. Wait for connection and check temperatures before controlling the equipment.

This is currently the only known procedure that ensures a correct initial state of the PAC’s USB host. Subsequent firmware updates use OTA from Home Assistant; switching off the PAC and repeating this procedure are not necessary.

Do not combine power supplies without checking the wiring. See the [power precautions](docs/troubleshooting.md#usb-connections-and-power). For troubleshooting or reinstallation, see the [detailed Web guide](docs/installation.md#web-installation).

## Use and updates

Web firmware provides user controls, zone temperatures, Air mode, vacation information and cancellation, plus PAC-provided energy and cost readings. Energy readings are requested every hour. Costs are PAC estimates, not historical bills.

AquaAIR also exposes domestic hot water mode and level; its support remains experimental.

Controls are enabled with the controller’s safety checks. Web firmware includes no developer tools, advanced technical acquisitions or automatic temporary K1 changes.

Install offered updates through the **Firmware update** entity in Home Assistant. They preserve model, zone count, Wi-Fi and API key. The updater does not check for an ongoing operation; wait until commands and acquisitions are complete before updating. To change model or zone count, use the Web installer again.

See the [usage guide](docs/usage.md) for daily controls and readings.

## Advanced use and development

For device customisation and additional features, including experimental features, see [YAML installation](docs/installation.md). [Configuration options](docs/configuration.md) and the [entity catalogue](docs/entities.md) provide the technical reference.

**[Discovery](docs/discovery.md)** observes raw USB data from other Aldes equipment without application transmission. To contribute protocol knowledge or code, see [protocol analysis](research/reports/README.md) and the [development guide](docs/development.md).

## Contributions and license

Contributions and observations are welcome. See [contributing](CONTRIBUTING.md), the [changelog](CHANGELOG.md) and the [documentation index](docs/README.md).

Original work: MIT, Copyright (c) 2026 Guillaume Duveau. Material derived from Apache-2.0 work retains its license and attribution: [LICENSE](LICENSE), [NOTICE](NOTICE), [credits and references](research/sources.md).
