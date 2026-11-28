# ESPHome Aldes USB Gateway

[English](README.md) · [Français](README.fr.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md)

An independent USB gateway for local interoperability between supported Aldes equipment and Home Assistant, using an ESP32-S3 and ESPHome. Read temperatures and energy consumption, and optionally control your installation without the Aldes cloud. This project is not affiliated with, endorsed by, or sponsored by Aldes.

[![Buy Me a Coffee](https://img.shields.io/badge/Buy_Me_a_Coffee-Support-FFDD00?logo=buymeacoffee&logoColor=000000)](https://buymeacoffee.com/guix77)

## Hardware and compatibility

You need an **[ESP32-S3 DevKitC-1 with a WROOM-1 N16R8 module](https://www.amazon.fr/dp/B0DMN5T1GQ?tag=guix77-21)** (affiliate link) (16 MB flash, 8 MB octal PSRAM), a USB data cable, and ESPHome Device Builder or CLI. The reference ESPHome version is **2026.11.0**. Identify the board’s two connectors: **USB/UART for initial installation**, **native USB/OTG for the PAC**. Check the power arrangement in the installation guide.

- **T.One AIR:** validated on one installation with three thermostats, K1–K3, within the documented scenarios.
- **T.One AquaAIR:** experimental; no equivalent hardware validation. Cooling and K4–K6 also lack equivalent qualification.
- **Other Aldes equipment, including T.Flow:** no control support claimed. Advanced users can explore its USB interface with Discovery.

Check the [compatibility and validation limits](docs/compatibility.md) before connecting your equipment.

## Installation

1. Choose the [AIR configuration](examples/air.yaml) or the experimental [AquaAIR configuration](examples/aquaair.yaml).
2. Set your device name, thermostat count/names and timezone; keep Wi-Fi credentials and a unique API key in local `secrets.yaml`.
3. Follow the [installation guide](docs/installation.md) for Device Builder or CLI, the first USB/UART installation and subsequent network updates.

The examples use version-pinned remote packages. The public tag must exist before they resolve; local checkout examples are available for development. Start read-only: settings writes are disabled by default. Updates use the same local YAML: change the package release tag, validate, compile and install.

## Everyday features

- Zone thermostats and temperatures, global Air mode, individual OFF and restoration of a confirmed target.
- Energy acquisition every 15 minutes, equipment cost estimates, read-only weekly schedules and supported vacation information/actions.
- On-demand technical readings, with explicit permissions where a temporary K1 change is needed to return to normal operation.

Features depend on the selected model and hardware evidence. Costs can be recalculated after tariff changes; they are not historical bills. Physical damper position is not inferred. See [configuration](docs/configuration.md), [entities](docs/entities.md) and [safe acquisition behaviour](docs/automatic-acquisition.md).

## Advanced use, Discovery and development

**Discovery** captures raw received USB payloads and USB diagnostics, with application transmission prohibited. It does not implement T.Flow or another application protocol. Use the [Discovery guide](docs/discovery.md) and [Discovery configuration](examples/discovery.yaml); each device keeps a single local YAML and selects one profile.

For protocol research, start with [protocol analysis](docs/protocol-analysis.md), the exhaustive report maps and anonymized captures. For local code changes, complete examples and automated tests, see [development](docs/development.md) and [architecture](docs/architecture.md).

## Contributing and license

Contributions and observations are welcome in all languages. Use Issues for reproducible bugs and technical proposals, Discussions when enabled for research, and community forums for general installation help. Shared technical documentation and code are in English. No guaranteed response time or individual support commitment. See [contributing](CONTRIBUTING.md), [changelog](CHANGELOG.md) and the [documentation index](docs/README.md).

Original work: MIT, Copyright (c) 2026 Guillaume Duveau. Upstream-derived Apache-2.0 material retains its license and attribution. See [LICENSE](LICENSE), [NOTICE](NOTICE) and [provenance](docs/references.md).
