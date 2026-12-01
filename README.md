# ESPHome Aldes USB gateway

[English](README.md) · [Français](README.fr.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md)

<sub>This project is not affiliated with, endorsed by, or sponsored by Aldes.</sub>

**An independent USB gateway connecting supported Aldes equipment to Home Assistant locally, using an ESP32-S3 and ESPHome. Read temperatures and energy consumption, and control your installation without the Aldes cloud.**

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

See also the [changelog](CHANGELOG.md), [documentation index](docs/README.md) and earlier projects: [homeassistant-aldes](https://github.com/guix77/homeassistant-aldes) and [esphome-aldes-tone](https://github.com/guix77/esphome-aldes-tone).

## Acknowledgements

This project builds on several years of community research and development around Aldes equipment.

Many thanks to:

- **[Alexandre (kikisarem)](https://github.com/kikisarem/aldes-pilot-community)**, whose work on the T.One USB gateway and local control provides an essential foundation for this ESPHome implementation.
- **[tiagfernandes](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/505)**, for his reference USB captures and early identification of thermostat data.
- **[djtef](https://github.com/djtef/toug)**, for his reverse engineering of the T.One USB and Modbus protocols.
- **[RD13](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/619)**, for his research on scheduling reports, technical measurements and energy consumption.
- **[Yann Doublet](https://github.com/YannDoublet/Open-connect-box)**, for his pioneering work on USB communication and T.Flow decoding.
- **[Neuvidor](https://github.com/Neuvidor/Open-connect-box)**, who initiated community research on the T.Flow, for his many further discoveries about its protocol.
- **[saniho](https://github.com/saniho/aldes-bridge)**, for his work on exchanges with Aldes infrastructure and operating mode correspondences.
- **[Yanis (arreus)](https://github.com/kikisarem/aldes-pilot-community/pull/2)**, for extending support to zones K5 and K6.

Thanks also to everyone on the [HACF forum](https://forum.hacf.fr/) who has shared observations, experiments and knowledge over the years.

Contributions and their sources are detailed in the [research sources](research/sources.md).

Original work: MIT, Copyright (c) 2026 Guillaume Duveau. Aldes Pilot Community adaptations retain Apache-2.0 and Open-connect-box adaptations retain MIT; compiled firmware includes the GPLv3 ESPHome runtime and dependency licenses. See [LICENSE](LICENSE), [NOTICE](NOTICE) and [third-party licenses](licenses/).

## Contribute to the project

### Test your equipment

Own an Aldes device? Help validate existing features and extend compatibility to new models.

[See what needs validation](research/validation/community-validation.md)

### Take part in the research

Several technical challenges remain open: USB connectivity, report acquisition, protocol decoding and exploration of new equipment.

[Explore ongoing research](TODO.md#open-protocol-research)

### A question, an observation or a result to share?

Join the community on GitHub to discuss your installations, share your experiences and advance the research.

[Join the discussions](https://github.com/guix77/esphome-aldes-usb-gateway/discussions)

See the [contribution guide](CONTRIBUTING.md) for ways to participate, including code contributions.

### Support my work

I spend a great deal of time developing, testing hardware and maintaining this gateway. If you would like to support my work and contribute to future development, you can buy me a coffee.

<div align="center">

[![Buy Me a Coffee](https://img.shields.io/badge/Buy_Me_a_Coffee-FFDD00?logo=buymeacoffee&logoColor=000000)](https://buymeacoffee.com/guix77)

</div>
