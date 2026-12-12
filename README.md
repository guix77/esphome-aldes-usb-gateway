# ESPHome Aldes USB gateway

[English](README.md) · [Français](README.fr.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md)

<sub>This project is not affiliated with, endorsed by, or sponsored by Aldes.</sub>

**An independent USB gateway connecting supported Aldes equipment to Home Assistant locally, using an ESP32-S3 and ESPHome. Read temperatures and energy consumption, and control your installation without the Aldes cloud.**

## Hardware and compatibility

You need an **[ESP32-S3 DevKitC-1 with a WROOM-1 N16R8 module](https://www.amazon.fr/dp/B0DMN5T1GQ?tag=guix77-21)** (affiliate link), with 16 MB flash and 8 MB PSRAM, and a USB data cable.

- **T.One AIR:** validated on installations with three and six thermostats, up to K6. See the [hardware validation record](research/validation/validation.md#first-community-hardware-validation-hugz-six-zone-reading--4-december-2026).
- **T.One AquaAIR:** standard support; partial field validation and contributions from [five-zone](research/validation/validation.md#aquaair-field-feedback--6-december-2026) and [six-zone](research/validation/validation.md#aquaair-ecs-and-navigation-handoff-10-december-2026) installations, with feature-specific limits.
- **T.Flow Hygro+ with integrated VMC:** Benjamin reports stable USB and working Auto/Boost/Comfort/Vacation and 50–65 °C setpoint changes on a B200-FAN with v0.5.0. Web installation, adoption and OTA are available. Nano and Hygro+ without VMC remain experimental packages only. See the [T.Flow guide](docs/tflow.md).
- **InspirAIR Top:** experimental read-only candidate; USB role and compatibility unverified. Local ESPHome package only; see the [InspirAIR guide](docs/inspirair.md).
- **Other Aldes equipment:** use Discovery for generic passive exploration; it does not establish model compatibility.

Discovery has received frames and reported diagnostics on the reference AIR; other models remain to be explored.

See the [hardware validation record](research/validation/validation.md).

## Installation

### Web installation (recommended)

Install the gateway directly from your browser, without ESPHome Device Builder or the command line.

**[Open the Web installer](https://guix77.github.io/esphome-aldes-usb-gateway/)**

### Installation and customization with ESPHome

- [Adopt a gateway installed from the Web](docs/installation.md#adoption-into-esphome)
- [Install directly with ESPHome packages](docs/installation.md#esphome-packages-installation)

## Use and updates

For T.One, web firmware provides user controls, zone temperatures, Air mode, vacation information and cancellation, plus PAC-provided energy and cost readings. Energy readings are requested every hour. Costs are PAC estimates, not historical bills.

AquaAIR also exposes domestic hot water mode and level. Both models are available in the Web installer.

T.Flow Hygro+ with integrated VMC provides hot water readings, Auto/Boost/Comfort/Vacation and a 50–65 °C target control. Other T.Flow variants and InspirAIR remain outside Web distribution.

Controls are enabled with the controller’s safety checks. Web firmware includes no developer tools, advanced technical acquisitions or automatic temporary K1 changes.

Firmware updates are offered in Home Assistant.

See the [usage guide](docs/usage.md) for daily controls and readings.

## Advanced use and development

Customize your device and explore additional features, including experimental ones, with the [configuration options](docs/configuration.md) and [entity catalogue](docs/entities.md).

**[Discovery](docs/discovery.md)** observes raw USB data from other Aldes equipment without application transmission. To contribute protocol knowledge or code, see [protocol analysis](research/reports/README.md) and the [development guide](docs/development.md).

See also the [changelog](CHANGELOG.md), [documentation index](docs/README.md) and earlier projects: [homeassistant-aldes](https://github.com/guix77/homeassistant-aldes) and [esphome-aldes-tone](https://github.com/guix77/esphome-aldes-tone).

## Acknowledgements

This integration builds on historical community research and earlier projects around Aldes equipment.

These earlier contributions helped make this ESPHome implementation possible:

- **[Alexandre (kikisarem)](https://github.com/kikisarem/aldes-pilot-community)**, whose work on the T.One USB gateway and local control provides an essential foundation for this ESPHome implementation.
- **[tiagfernandes](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/505)**, for his reference USB captures and early identification of thermostat data.
- **[djtef](https://github.com/djtef/toug)**, for his analysis of the T.One USB and Modbus protocols.
- **[RD13](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/619)**, for his research on scheduling reports, technical measurements and energy consumption.
- **[Yann Doublet](https://github.com/YannDoublet/Open-connect-box)**, for his pioneering work on USB communication and T.Flow decoding.
- **[Neuvidor](https://github.com/Neuvidor/Open-connect-box)**, who initiated community research on the T.Flow, for his many further discoveries about its protocol.
- **[benjaminsavoie33](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/2#discussioncomment-20299712)**, for the first positive community T.Flow hardware feedback.
- **[saniho](https://github.com/saniho/aldes-bridge)**, for his work on exchanges with Aldes infrastructure and operating mode correspondences.
- **[Yanis (arreus)](https://github.com/kikisarem/aldes-pilot-community/pull/2)**, for extending support to zones K5 and K6.

Thanks to all past and current contributors, on the [HACF forum](https://forum.hacf.fr/) and in this project, for their research, development, hardware testing, captures, feedback and maintenance contributions.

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
